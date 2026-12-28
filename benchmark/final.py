"""Final, fixed supplier 5. Replay is offline. Only play starts a match."""
import argparse
import csv
import hashlib
import json
import os
import subprocess
import sys
import time
from contextlib import ExitStack
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'reference'))
from hexjp import single
from hexjp.local_cpu import exclusive
from hexjp.match import Match
from hexjp.rules import Game
THREADS = 20
MAPS = ROOT/'reference/maps'
def need(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, data):
    tmp = path.with_suffix('.tmp')
    tmp.write_text(json.dumps(data, ensure_ascii=False) + '\n')
    tmp.replace(path)

def problem(path, players):
    p = json.loads(path.read_text())['problem']
    return dict(map={k: p[k] for k in ('width','height','cells')}, agents=p['agentStarts'],
                players=players, startsAt=0, **{k:p[k] for k in (
                    'daySteps','daySeconds','spots','fuelLimits','busyThreshold','jammedThreshold')})

def configuration(job):
    cfg = problem(MAPS/(job['map']+'.json'), 2)
    cfg['agent_selection_time_limit'] = 0
    g = Game.from_config(cfg)
    supplier = int(job['mirror_supplier_1based'])-1
    kinds = [int(i==supplier) for i in range(len(g.agents))]
    return cfg,g,kinds


class FixedOrbit(single.Akashi):
    """Both versions read the actual fleet from every morning observation."""
    def __init__(self, stack, folder, seed, cfg, files):
        binary, config = files
        log = stack.enter_context((folder/'orbit.log').open('w'))
        env = os.environ.copy()
        env.pop('PROCON_TOKEN', None)
        cmd = [str(binary),'--threads',str(THREADS),'--seed',str(seed),'--config',str(config)]
        self.proc = stack.enter_context(subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                                       stderr=log, text=True, env=env))
        # Construct Planner, ignoring the answer. One ms is below select's 20ms gate.
        self.ask(0, .001, problem=cfg)
        need(len(list(Path(f'/proc/{self.proc.pid}/task').iterdir()))==THREADS, 'bad ORBIT pool size')

    def plan(self, obs, seconds, steps):
        return self.ask(obs['day']+1,seconds,state=dict(obs,endsAt=0),steps=steps,previousAccepted=True)


def timed_day(planners, obs, first, seconds):
    plans, times = [None,None], [0.,0.]
    for i in ([0,1] if first=='orbit' else [1,0]):
        start = time.monotonic()
        plans[i] = planners[i](obs[i],seconds)
        elapsed = time.monotonic()-start
        need(0<elapsed<=seconds and plans[i], f'late/empty order team={i} {elapsed:.6f}/{seconds}')
        times[i] = round(elapsed,6)
    return plans,times


def play(job, folder, smoke):
    name, arm = job['map'], job['arm']
    seed = int(job['seed'])
    cfg,g,kinds = configuration(job)
    fleets = [job['ours'],kinds.copy()]
    game = Match(g,fleets)
    seconds = 12 if smoke else 60
    report = dict(map=name+'.json', arms=['orbit','hz'], variant=arm, seed=seed,
                  cpus=sorted(os.sched_getaffinity(0)), threads=THREADS, selection=0,
                  selection_times=[0,0], test_seconds=seconds if smoke else None,
                  called_first=job['called_first'], fleets=fleets, days=[])
    folder.mkdir(parents=True)
    write(folder/"inputs.json",job["stamp"])
    (folder/'orbit').mkdir()
    with ExitStack() as stack:
        ours = FixedOrbit(stack,folder/'orbit',seed,cfg,job['files'])
        hz = single.Team('hz',stack,folder/'hz',cfg,g,THREADS,seed)
        hz.planner = single.Planner(cfg,g,kinds,single.Workers(THREADS),seed,folder/'hz',fuel=False)
        for d,steps in enumerate(g.day_steps):
            obs = [game.obs(0), game.obs(1)]
            plans,times = timed_day((lambda o,s: ours.plan(o,s,steps),hz.plan),obs,job['called_first'],seconds)
            game.advance(plans)
            scores = [game.score(0),game.score(1)]
            report['days'].append(dict(obs=obs, plans=plans, seconds=times, limit=seconds, scores=scores))
            write(folder/'replay.json',report)
            print(arm,name,'day',d+1,'/',g.days,scores,times)
    need(ours.proc.returncode==0, f'ORBIT exited {ours.proc.returncode}')
    write(folder/'completed',dict(replay=sha(folder/'replay.json')))



def spec(seed):
    k = seed - 901
    return dict(arm='MA', map='final', seed=seed, mirror_supplier_1based=5,
                ours=[0,0,0,0,1,0,0], called_first='hz' if (k+k//4)%2 else 'orbit')


def verify(path, job, seconds=60):
    r = json.loads(path.read_text())
    _, g, kinds = configuration(job)
    need(r['seed']==job['seed'] and r['called_first']==job['called_first']
         and r['variant']=='MA' and r['map']=='final.json' and r['selection']==0
         and r['threads']==20 and r['arms']==['orbit','hz'] and r['fleets']==[kinds,kinds]
         and len(r['days'])==g.days==7, 'protocol mismatch')
    game = Match(g,r['fleets'])
    for d, h in enumerate(r['days'],1):
        need(h['obs']==[game.obs(0),game.obs(1)], f'observation day {d}')
        need(h['limit']==seconds and len(h['seconds'])==2 and
             all(0<t<=seconds for t in h['seconds']), f'clock day {d}')
        need(len(h['plans'])==2 and all(h['plans']), 'missing orders')
        game.advance(h['plans'])
        scores = [list(game.score(i)) for i in range(2)]
        need(h['scores']==scores, f'score day {d}')
    print(job['seed'],scores)
    return scores[0]+scores[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode',choices=['verify','play','smoke'])
    parser.add_argument('--seed',type=int,choices=range(901,909),default=901)
    args = parser.parse_args()
    if args.mode=='verify':
        base = ROOT/'results/multi-anchor'
        with (base/'scores.csv').open() as f:
            rows = {int(x['seed']):x for x in csv.DictReader(f) if x['tag']=='MA'}
        for seed in range(901,909):
            scores = verify(base/f'{seed}.json',spec(seed))
            need(scores==[int(rows[seed][k]) for k in 'tc1 tc2 tc3 hz1 hz2 hz3'.split()], 'CSV mismatch')
        return
    files = [ROOT/'build/orbit', ROOT/'configs/MA.json']
    smoke = args.mode=='smoke'
    job = spec(args.seed)
    folder = ROOT/'runs'/args.mode/str(args.seed)
    with exclusive() as n:
        need(n==20,'Use exactly 20 logical CPUs')
        need(not folder.exists(),'Output exists. Move it before rerunning.')
        subprocess.run(['bash','engines/build.sh'], cwd=ROOT/'reference', check=True)
        job.update(stamp=dict(**job, files=list(map(sha,files)), smoke=smoke), files=files)
        play(job,folder,smoke)
        verify(folder/'replay.json',job,12 if smoke else 60)
        for d in range(7):
            need('workers 20 local + 0 remote' in (folder/'hz'/f'day{d}.log').read_text(),'HZ pool mismatch')
        write(folder/'verified.json',dict(replay=sha(folder/'replay.json')))


if __name__=='__main__':
    main()
