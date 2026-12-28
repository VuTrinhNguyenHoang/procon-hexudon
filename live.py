"""ORBIT local, one process per match. Only the HTTP adapter receives PROCON_TOKEN."""
import argparse
import json
import os
from pathlib import Path
import select
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT/'btc'))
from hexjp.api import FAILURES, MatchAPI, MatchEnded, temporary
from hexjp.client import SELECTION, DAY_RESERVE, SEND_GUARD, replay
from hexjp.local_cpu import exclusive
from hexjp.rules import Game, InvalidPlan


class Solver:
    def __init__(self, cmd, log):
        self.cmd, self.log = cmd, log
        self.proc = None
        self.serial = 0

    def close(self):
        if self.proc:
            p, self.proc = self.proc, None
            if p.poll() is None:
                p.kill()
            p.wait()
            for pipe in (p.stdin, p.stdout):
                try:
                    pipe.close()
                except OSError:
                    pass    # closing flushes a request that the dead child never read

    def reseed(self):
        """The same seed could fail the same way again."""
        if '--seed' in self.cmd:
            i = self.cmd.index('--seed')+1
            self.cmd = self.cmd[:i]+[str(int(self.cmd[i])+1)]+self.cmd[i+1:]

    def ask(self, phase, deadline, budget=None, **fields):
        """`budget` caps the thinking time told to the child, `deadline` is when we stop listening."""
        if phase == 'select':
            self.close()
            env = dict(os.environ)
            env.pop('PROCON_TOKEN', None)
            self.proc = subprocess.Popen(self.cmd, env=env, stdin=subprocess.PIPE,
                                         stdout=subprocess.PIPE, stderr=self.log)
        self.serial += 1
        left = deadline-time.time()
        req = dict(protocolVersion=1, requestId=self.serial, phase=phase,
                   timeLimitMs=max(1, int(min(left, budget or left)*1000)), **fields)
        p = self.proc
        p.stdin.write(json.dumps(req).encode()+b'\n')
        p.stdin.flush()
        line = bytearray()
        while not line.endswith(b'\n'):
            limit = deadline-time.time()
            if limit <= 0 or not select.select([p.stdout], [], [], limit)[0]:
                raise TimeoutError('solver deadline exceeded')
            chunk = os.read(p.stdout.fileno(), 65536)
            if not chunk or len(line) > 1_000_000:
                raise RuntimeError('missing solver response')
            line.extend(chunk)
        response = json.loads(line)
        if response.get('requestId') != self.serial:
            raise ValueError('bad solver request ID')
        return response['answer']


def persist(call, end, stray=None):
    """Repeats an idempotent request until it is answered or `end`. Returns (answer, error).
    Failed attempts are added to `stray`: the server may still act on them later."""
    error = None
    while (left := end-time.time()) > 0:
        try:
            # Leave room for a second attempt when the first one hangs.
            return call(timeout=max(.25, min(1., left*.6))), None
        except FAILURES as e:
            error = e
            if not temporary(e):
                break
            if stray is not None:
                stray.append(repr(e))
    return None, error or TimeoutError('no time left')


class Labels:
    """The solver keeps brands in a 64-bit mask, so it sees them renumbered from 0."""
    def __init__(self, cfg):
        self.index = {b: i for i, b in enumerate(sorted({s['brand'] for s in cfg['spots']}))}
        self.problem = dict(cfg, spots=[dict(s, brand=self.index[s['brand']]) for s in cfg['spots']])

    def __call__(self, brands):
        return sorted(self.index[b] for b in brands)


def idle(g, day):
    return [[-g.day_steps[day]] for _ in g.agents]


def settle(g, days, obs):
    """Uses this morning's positions and fuel to decide which plan the server really ran last."""
    past = [r for r in days if 'observation' in r]
    if not past or past[-1]['day'] >= obs['day']:
        return
    last = past[-1]
    kinds = [a['kind'] for a in obs['agents']]

    def morning(result):
        state = [dict(pos=p, fuel=f, kind=k) for p, f, k in zip(result['positions'], result['fuels'], kinds)]
        for d in range(last['day']+1, obs['day']):      # days without any plan of ours
            r = replay(g, dict(day=d, agents=state, traffics=[]), idle(g, d))
            state = [dict(pos=p, fuel=f, kind=k) for p, f, k in zip(r['positions'], r['fuels'], kinds)]
        return [(a['pos'], a['kind'] or a['fuel']) for a in state]

    real = [(a['pos'], a['kind'] or a['fuel']) for a in obs['agents']]
    options = [(last['actions'], last['planner'])]
    if 'attempted' in last:
        options.append((last['attempted'], last['source']))
    options.append((idle(g, last['day']), 'wait'))
    for plan, source in options:
        try:
            result = replay(g, last['observation'], plan)
            if morning(result) != real:
                continue
        except InvalidPlan:
            continue
        if plan != last['actions']:
            last['settled'] = f"{last['planner']} -> {source}"
        last.update(actions=plan, planner=source, brands=result['brands'], servings=result['servings'])
        return
    last['settled'] = 'no known plan matches the next morning'


def tally(days):
    brands, tc2, tc3 = set(), 0, 0
    for r in days:
        brands.update(r['brands'])
        tc2 += len(r['brands'])
        tc3 += r['servings']
        r['score'] = [len(brands), tc2, tc3]
    return brands, tc2, tc3


def choose_fleet(api, solver, labels, g, report, end):
    """Sends a safe fleet first. The server keeps the last one, so the real choice replaces it."""
    kinds = [int(i == 0 and len(g.agents) > 1) for i in range(len(g.agents))]

    stray = []

    def send(fleet, until):
        _, error = persist(lambda timeout: api.select(fleet, timeout), until, stray)
        if error is None:
            report['requested_types'] = fleet
        else:
            report['selection_error'] = repr(error)
        return error is None

    sent = send(kinds, min(end-SEND_GUARD, time.time()+3))
    if end-time.time() > DAY_RESERVE:
        try:
            chosen = solver.ask('select', end-DAY_RESERVE, problem=labels.problem)
            if len(chosen) != len(kinds) or any(type(x) is not int or x not in (0, 1) for x in chosen):
                raise ValueError('invalid roles')
            if sent and chosen == kinds:
                return
            kinds = chosen
        except Exception as e:
            solver.close()
            report['selection_error'] = repr(e)
            if sent:
                return
    if send(kinds, end-SEND_GUARD):
        report.pop('selection_error', None)
        if stray and end-SEND_GUARD-time.time() > 1.2:
            time.sleep(1)       # a delayed request for the safe fleet could land after this one
            send(kinds, end-SEND_GUARD)


def think(solver, labels, g, obs, days, deadline, record):
    """The solver's plan, or None. A failure early in the day leaves time to ask a fresh child again."""
    brands, tc2, tc3 = tally(days)
    state = dict(obs, brands=labels(brands), tc2=tc2, tc3=tc3)
    accepted = not days or days[-1]['planner'] == 'orbit'
    for attempt in range(3):
        if deadline-time.time() < (.05 if not attempt else .5):
            break
        try:
            if solver.proc is None:
                solver.ask('select', min(deadline, time.time()+5), budget=.1, problem=labels.problem)
            plan = solver.ask('plan', deadline, state=state, steps=g.day_steps[obs['day']],
                              previousAccepted=accepted)
            replay(g, obs, plan)
            return plan
        except Exception as e:
            solver.close()
            solver.reseed()
            record.setdefault('solver_error', []).append(repr(e))
    return None


def play(api, cmd, out, threads, seed, selection=None, timeout=180, resume=False):
    saved = None
    if resume:
        saved = json.loads((out/'replay.json').read_text())
    else:
        out.mkdir(parents=True)
    cfg = api.wait(timeout=timeout)
    begun = time.time()
    g = Game.from_config(cfg)
    labels = Labels(cfg)
    selection = selection or SELECTION.get(g.width, 60)
    report = dict(config=cfg, threads=threads, seed=seed, selection=selection, days=[])
    if saved:
        def same(c):
            return {k: v for k, v in c.items() if k != 'startsAt'}
        if same(saved['config']) != same(cfg):
            raise ValueError(f'{out} belongs to another match')
        report = saved
    days = report['days']

    def save():
        try:
            tmp = out/'replay.tmp'
            tmp.write_text(json.dumps(report))
            tmp.replace(out/'replay.json')
        except OSError as e:        # a full disk must not end the match
            print('replay not saved:', e, file=sys.stderr, flush=True)

    with (out/'solver.log').open('a') as log:
        solver = Solver(cmd, log)
        try:
            running = False
            try:
                running = api.peek() is not None
            except FAILURES as e:
                if not temporary(e):
                    raise
            if not running:
                end = begun+selection
                if cfg.get('startsAt', 0) > 0:
                    end = min(end, cfg['startsAt']-api.skew)
                choose_fleet(api, solver, labels, g, report, end)
            save()
            d = days[-1]['day']+1 if days else 0
            if days and days[-1]['revision'] < 0 and 'observation' in days[-1]:
                d -= 1      # the previous client may have died before sending this day
            over = None     # local time when the match must have ended
            while d < g.days:
                if over is None:
                    obs = first_morning(api, d, timeout)
                else:
                    try:
                        obs = api.wait(d, max(.1, over-time.time()))
                    except FAILURES as e:
                        if time.time() < over:      # even an odd refusal is no reason to leave a match
                            time.sleep(.5)
                            continue
                        report['ended_early'] = repr(e)
                        break
                if days and days[-1]['day'] == obs['day']:
                    days.pop()
                d = obs['day']
                report.setdefault('types', [a['kind'] for a in obs['agents']])
                settle(g, days, obs)
                known = bool(days)
                for m in range(days[-1]['day']+1 if days else 0, d):
                    # Without a plan every car waits, so this morning's cells are the ones it waited on.
                    # Before our first record nothing is known, not even whether another client played.
                    r = replay(g, dict(obs, day=m, traffics=[]), idle(g, m)) if known else dict(brands=[], servings=0)
                    days.append(dict(day=m, actions=idle(g, m), revision=-1, planner='missed',
                                     brands=r['brands'], servings=r['servings']))
                end = obs['endsAt']-api.skew
                over = end+sum(g.day_seconds[d+1:])+30
                record = dict(day=d, observation=obs)
                plan, source = think(solver, labels, g, obs, days, end-DAY_RESERVE, record), 'orbit'
                record['previousAccepted'] = not days or days[-1]['planner'] == 'orbit'
                if plan is None:
                    plan, source = idle(g, d), 'wait'
                record.update(actions=plan, revision=-1, planner=source, attempted=plan, source=source,
                              brands=[], servings=0)
                days.append(record)
                save()              # a client that takes over must know what may have been sent
                revision, error = persist(lambda timeout: api.submit(plan, timeout), end-SEND_GUARD)
                if revision is not None and revision < 0 and source != 'wait':
                    plan, source = idle(g, d), 'wait'
                    revision, error = persist(lambda timeout: api.submit(plan, timeout), end-SEND_GUARD)
                if error is not None:
                    record['submit_error'] = repr(error)
                if revision is None or revision < 0:
                    # Unknown until the next morning, see settle().
                    revision, plan, source = -1, idle(g, d), 'unconfirmed'
                result = replay(g, obs, plan)
                record.update(actions=plan, revision=revision, planner=source, brands=result['brands'],
                              servings=result['servings'])
                if revision >= 0:
                    del record['attempted'], record['source']
                tally(days)
                save()
                print('day', d+1, source, 'revision', revision, 'score', record['score'], flush=True)
                d += 1
            tally(days)
            save()
        except MatchEnded:
            report['ended_early'] = 'match ended'
            tally(days)
            save()
        finally:
            solver.close()
    return report


def first_morning(api, day, timeout):
    """Waits for the start however late it is. The start time may be announced only after selection."""
    while True:
        try:
            return api.wait(day, max(1, min(timeout, 10)))
        except TimeoutError:
            pass
        start = api.wait(timeout=timeout).get('startsAt', 0)
        if start > 0 and time.time() > start-api.skew+timeout+10:
            raise TimeoutError(f'the match started but day {day} never arrived')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--url', required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--seed', type=int, default=0)
    ap.add_argument('--selection', type=float)
    ap.add_argument('--timeout', type=float, default=180)
    ap.add_argument('--resume', action='store_true',
                    help='take over a running match from the replay already in --out')
    args = ap.parse_args()
    token = os.environ.get('PROCON_TOKEN')
    if not token:
        ap.error('set PROCON_TOKEN')
    binary = ROOT/'build'/'orbit'
    args.config = ROOT/'configs'/'MA.json'
    if not os.access(binary, os.X_OK):
        ap.error('build ORBIT first using make')
    with exclusive() as threads:
        cmd = [str(binary),'--threads',str(threads),'--seed',str(args.seed)]
        if args.config:
            cmd.extend(['--config',str(args.config)])
        play(MatchAPI(args.url, token), cmd, args.out, threads, args.seed, args.selection, args.timeout,
             args.resume)


if __name__ == '__main__':
    main()
