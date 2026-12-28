"""Single-host live solver and head-to-head benchmark."""
import argparse
import csv
import json
import os
import re
import select
import subprocess
import sys
import time
from contextlib import ExitStack
from pathlib import Path

from . import client, fleet
from .horizon import Planner
from .local_cpu import exclusive
from .match import Match
from .remote import Workers
from .rules import Game

ROOT = Path(__file__).resolve().parents[1]
C013 = ROOT.parent / 'akashi/src/solver/distributed-candidates/c013-scheduled-submission/target/release/distributed-solver'
ARMS = ('fuel', 'hz', 'c013', 'duo', 'orbit')


class Akashi:
    def __init__(self, stack, folder, threads, seed):
        if not 2 <= threads <= 80:
            raise ValueError('C013 parallel requires 2..80 logical CPUs')
        log = stack.enter_context((folder/'c013.log').open('w'))
        cmd = ['bwrap','--unshare-all','--die-with-parent','--ro-bind','/usr','/usr',
               '--symlink','usr/lib','/lib','--symlink','usr/lib64','/lib64','--proc','/proc',
               '--dev','/dev','--ro-bind',str(C013),'/solver','/solver','--mode','parallel',
               '--threads',str(threads),'--seed',str(seed)]
        self.proc = stack.enter_context(subprocess.Popen(cmd, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=log, text=True))

    def ask(self, i, seconds, **data):
        req = dict(protocolVersion=1, requestId=i, phase='plan' if i else 'select',
                   timeLimitMs=int(1000*seconds), **data)
        print(json.dumps(req), file=self.proc.stdin, flush=True)
        if not select.select([self.proc.stdout], [], [], seconds+1)[0]:
            self.proc.kill()
            raise TimeoutError('C013 stalled')
        result = json.loads(self.proc.stdout.readline())
        if result['requestId'] != i:
            raise RuntimeError('C013 request mismatch')
        return result['answer']


class Orbit(Akashi):
    """Same request/answer clock and lifecycle as the local C013 arm."""
    def __init__(self, stack, folder, threads, seed, config):
        binary = ROOT.parent / 'orbit/build/orbit'
        cmd = [str(binary), '--threads', str(threads), '--seed', str(seed)]
        if config:
            cmd += ['--config', str(config)]
        log = stack.enter_context((folder/'orbit.log').open('w'))
        env = os.environ.copy()
        env.pop('PROCON_TOKEN', None)
        self.proc = stack.enter_context(subprocess.Popen(cmd, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=log, text=True, env=env))


class Team:
    def __init__(self, arm, stack, folder, cfg, g, n, seed, config=None):
        self.arm, self.folder, self.cfg, self.g = arm, folder, cfg, g
        self.n, self.seed, self.history = n, seed, []
        folder.mkdir()
        if arm == 'c013':
            self.rpc = Akashi(stack, folder, n, seed)
        if arm == 'orbit':
            self.rpc = Orbit(stack, folder, n, seed, config)
        if arm == 'duo':
            sys.path.insert(0, str(ROOT.parent/'hexthi'))
            import japan
            self.solve = japan.solve

    def choose(self, seconds):
        if self.arm in ('c013', 'orbit'):
            return self.rpc.ask(0, seconds, problem=self.cfg)
        with (self.folder/'fleet.log').open('w') as log:
            kinds = fleet.choose(self.g, seconds-client.FLEET_RESERVE, self.n, self.seed, log)
        if self.arm != 'duo':
            self.planner = Planner(self.cfg, self.g, kinds, Workers(self.n), self.seed,
                                   self.folder, fuel=self.arm == 'fuel')
        return kinds

    def plan(self, obs, seconds):
        d = obs['day']
        if self.arm in ('c013', 'orbit'):
            return self.rpc.ask(d+1, seconds, state=dict(obs, endsAt=0),
                                   steps=self.g.day_steps[d], previousAccepted=True)
        budget = seconds-client.DAY_RESERVE
        if self.arm == 'duo':
            actions, _ = self.solve(self.cfg, obs, self.history, self.folder, budget, self.n, self.seed)
            self.history.append(dict(day=d, day_data=obs, actions=actions))
        else:
            actions = self.planner.day(obs, self.history, budget)
            self.history.append(dict(day=d, obs=obs, actions=actions))
        return actions


def timed(teams, method, inputs, limit):
    results, wall = [], []
    for team, data in zip(teams, inputs):
        start = time.monotonic()
        result = getattr(team, method)(*data, limit)
        elapsed = time.monotonic()-start
        if elapsed > limit or not result:
            raise RuntimeError(f'{team.arm} {method} invalid or late ({elapsed:.3f}/{limit}s)')
        results.append(result)
        wall.append(round(elapsed, 4))
    return results, wall


def match(path, args, n):
    folder = args.out/path.stem
    if folder.exists():
        if not args.resume:
            raise FileExistsError(folder)
        replay = folder/'replay.json'
        if replay.exists():
            saved = json.loads(replay.read_text())
            if len(saved['days']) == len(json.loads(path.read_text())['problem']['daySteps']):
                return [tuple(s) for s in saved['days'][-1]['scores']]
        folder.rename(folder.with_name(f'{folder.name}.partial-{time.time_ns()}'))
    folder.mkdir()
    data = json.loads(path.read_text())
    p = data['problem']
    g = Game.from_config(data)
    g.players = 2
    selection = args.test_seconds or client.SELECTION[g.width]
    cfg = dict(map={k:p[k] for k in ('height','width','cells')}, agents=g.agents,
               players=2, startsAt=0, agent_selection_time_limit=selection,
               **{k:p[k] for k in ('spots','daySeconds','daySteps','fuelLimits','busyThreshold','jammedThreshold')})
    report = dict(map=path.name, arms=args.arms, seed=args.seed, threads=n, cpus=sorted(os.sched_getaffinity(0)),
                  selection=selection, test_seconds=args.test_seconds, days=[])
    with ExitStack() as stack:
        teams = [Team(a, stack, folder/a, cfg, g, n, args.seed, args.orbit_config) for a in args.arms]
        fleets, times = timed(teams, 'choose', [(), ()], selection)
        report.update(fleets=fleets, selection_times=times)
        game = Match(g, fleets)
        for day in range(g.days):
            obs = [game.obs(i) for i in range(2)]
            limit = args.test_seconds or int(g.day_seconds[day])
            plans, times = timed(teams, 'plan', [(o,) for o in obs], limit)
            carry = {}
            for team in teams:
                if team.arm in ('hz','fuel') and day:
                    log = (team.folder/f'day{day}.log').read_text()
                    dropped = re.search(r'incumbent dropped at day (\d+) (.*)', log)
                    carry[team.arm] = dict(day=int(dropped[1]), error=dropped[2]) if dropped else None
            game.advance(plans)
            scores = [game.score(i) for i in range(2)]
            report['days'].append(dict(obs=obs, plans=plans, seconds=times, limit=limit, scores=scores, carry_drop=carry))
            tmp = folder/'replay.tmp'
            tmp.write_text(json.dumps(report))
            tmp.replace(folder/'replay.json')
            print(path.stem, day+1, scores, times, flush=True)
    return scores


def run(args, n):
    if args.mode == 'live':
        token = os.environ.get('PROCON_TOKEN')
        if not token:
            raise SystemExit('Set PROCON_TOKEN')
        client.play(args.url, token, args.out, n, args.seed, None, 180, Workers(n), fuel=args.planner=='fuel')
        return
    if args.arms[0] == args.arms[1]:
        raise SystemExit('Choose two distinct solvers')
    paths = sorted((ROOT/'maps').glob('*.json'))
    if args.map:
        paths = [path for path in paths if path.stem in args.map]
        if len(paths) != len(set(args.map)):
            raise SystemExit('Unknown map')
    settings = dict(arms=args.arms, threads=n, seed=args.seed, test_seconds=args.test_seconds,
                    maps=[p.name for p in paths])
    if 'orbit' in args.arms:
        import hashlib
        binary = ROOT.parent/'orbit/build/orbit'
        settings['orbit_sha256'] = hashlib.sha256(binary.read_bytes()).hexdigest()
        settings['orbit_config'] = json.loads(args.orbit_config.read_text()) if args.orbit_config else {}
    manifest = args.out/'settings.json'
    if args.resume:
        if json.loads(manifest.read_text()) != settings:
            raise ValueError('Resume requires identical solvers, threads, seed, time and maps')
    else:
        args.out.mkdir(parents=True)
        manifest.write_text(json.dumps(settings, indent=2))
    with (args.out/'scores.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['map', *(f'{a}_TC{i}' for a in args.arms for i in (1,2,3)), 'winner'])
        for path in paths:
            a,b = match(path, args, n)
            winner = 'tie' if a == b else args.arms[int(b>a)]
            writer.writerow([path.stem,*a,*b,winner])
            f.flush()


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='mode', required=True)
    live = sub.add_parser('live')
    live.add_argument('--url', required=True)
    live.add_argument('--planner', choices=('fuel','hz'), default='hz')
    bench = sub.add_parser('bench')
    bench.add_argument('--arms', choices=ARMS, nargs=2, default=['fuel','hz'])
    bench.add_argument('--orbit-config', type=Path)
    bench.add_argument('--resume', action='store_true')
    bench.add_argument('--map', nargs='+')
    bench.add_argument('--test-seconds', type=int, choices=range(6,60), metavar='6..59')
    for parser in (bench,live):
        parser.add_argument('--seed', type=int, default=0)
        parser.add_argument('--out', type=Path, required=True)
    args = ap.parse_args()
    with exclusive() as n:
        run(args, n)


if __name__ == '__main__':
    main()
