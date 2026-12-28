"""Build an offline viewer from Final orders. No new searches or network calls."""
import json
import sys
from pathlib import Path
from collections import Counter
from dataclasses import replace

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT/'benchmark'))
from final import configuration, spec, Match
from orbit_trace import read_trace
from hexjp.rules import simulate_day, ROAD


def expand(game, day, obs, orders, status, thorough):
    """A move stays at the source until its last tick. Record real fuel gains only."""
    n = game.day_steps[day]
    start = obs['agents']
    kinds = [a['kind'] for a in start]
    pos = [a['pos'] for a in start]
    fuel = [a['fuel'] for a in start]
    moves, prefixes = [], []
    for p, kind, actions in zip(pos, kinds, orders, strict=True):
        track, partial, done = [], [[]], []
        for a in actions:
            dt, cost = (-a, 0) if a < 0 else game.move_cost(p, status)
            assert dt > 0
            for offset in range(1, dt):
                track.append((p, 0))
                # Equivalent for the simulator up to this tick, even during travel.
                partial.append(done + [-offset])
            if a >= 0:
                p = game.neighbor(p, a)
            track.append((p, 0 if kind else cost))
            done.append(a)
            partial.append(done.copy())
        assert len(track) == n
        moves.append(track)
        prefixes.append(partial)

    stocks = {s['pos']:s['stocks'] for s in game.spots}
    shops = {s['pos']:s['brand'] for s in game.spots}
    visits = [set() for _ in start]
    stays, labels = Counter(), set()
    servings = 0
    frames = [[pos.copy(), fuel.copy(), []]]
    for t in range(1,n+1):
        events = []
        for i,track in enumerate(moves):
            p, cost = track[t-1]
            pos[i] = p
            fuel[i] -= cost
            assert fuel[i] >= 0
            if game.cells[p] == ROAD:
                stays[p] += 1
        suppliers = {pos[i] for i,k in enumerate(kinds) if k}
        for i,p in enumerate(pos):
            if kinds[i]:
                continue
            if p in shops and p not in visits[i]:
                visits[i].add(p)
                if stocks[p]:
                    stocks[p] -= 1
                    servings += 1
                    events.append(['shop', i, shops[p]])
                    labels.add(shops[p])
            if p in suppliers and fuel[i] < game.fuel_limit:
                events.append(['fuel', i, game.fuel_limit-fuel[i]])
                fuel[i] = game.fuel_limit
        frames.append([pos.copy(), fuel.copy(), events])
        if thorough or t == n:
            steps = game.day_steps.copy()
            steps[day] = t
            ref = simulate_day(replace(game,day_steps=steps), day, frames[0][0], frames[0][1],
                               kinds,status,[seq[t] for seq in prefixes])
            assert ref == dict(positions=pos, fuels=fuel, brands=sorted(labels),
                               servings=servings, road_stay=dict(stays)), (day,t)
    return frames


def collect(thorough):
    data = {}
    for seed in (901,906):
        _,game,_ = configuration(spec(seed))
        replay = json.loads((ROOT/f'results/multi-anchor/{seed}.json').read_text())
        assert replay['arms'] == ['orbit','hz'] and replay['variant']=='MA'
        assert replay['fleets'] == [[0,0,0,0,1,0,0]]*2
        match = Match(game,replay['fleets'])
        days = []
        assert len(replay['days'])==7
        for d,h in enumerate(replay['days']):
            assert h['obs'] == [match.obs(i) for i in range(2)]
            status = match.roads.copy()
            frames = [expand(game,d,o,a,status,thorough)
                      for o,a in zip(h['obs'],h['plans'],strict=True)]
            match.advance(h['plans'])
            assert [list(match.score(i)) for i in range(2)] == h['scores']
            days.append(dict(frames=frames,traffic=[status.get(p,0) for p in range(game.n_cells)],
                             scores=h['scores']))
        data[seed] = days
    return dict(cells=game.cells, shops=game.spots, matches=data, traces={s:read_trace(s,d) for s,d in data.items()})


def main():
    if not __debug__:
        raise SystemExit('Run Python without -O to enable replay checks')
    payload = json.dumps(collect('--quick' not in sys.argv), separators=(',',':'))
    html = (HERE/'layout.html').read_text().replace('/*STYLE*/',(HERE/'style.css').read_text())
    html = html.replace('/*DATA*/',payload).replace('/*APP*/',(HERE/'viewer.js').read_text())
    html = html.replace('/*LAB*/',(HERE/'lab.js').read_text())
    path = HERE/'index.html'
    if '--check' in sys.argv:
        assert path.read_text()==html, 'Rebuild index.html'
    else:
        path.write_text(html)
    print('OK 14 days, 28 team scores,',len(html.encode()),'bytes')


if __name__ == '__main__':
    main()
