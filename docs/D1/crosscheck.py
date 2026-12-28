"""Compare both simulators on saved actions. Does not start a search."""
import json
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root/'benchmark'))
from final import configuration, spec, Match


def main():
    commands, expected = [], []
    for seed in range(901, 909):
        cfg, game, kinds = configuration(spec(seed))
        sim = Match(game, [kinds, kinds])
        replay = json.loads((root/f'results/multi-anchor/{seed}.json').read_text())
        def dense(mapping):
            return [mapping.get(i, 0) for i in range(len(game.cells))]
        for day, h in enumerate(replay['days'], 1):
            obs = [sim.obs(i) for i in range(2)]
            if h['obs'] != obs:
                raise ValueError((seed, day, 'morning mismatch'))
            commands.append(json.dumps(dict(phase='simulate', problem=cfg,
                state=dict(obs[0], prev=dense(sim.prev)), plans=h['plans'])))
            result = sim.advance(h['plans'])
            teams = [dict(pos=x['positions'], fuel=x['fuels'], stays=dense(x['road_stay']),
                          brands=x['brands'], servings=x['servings']) for x in result]
            expected.append((seed, day, dict(valid=True, results=teams, traffic=dense(sim.roads))))
    responses = subprocess.check_output([root/'build/orbit','--threads','1'],
        input='\n'.join(commands)+'\n', text=True, timeout=30).splitlines()
    for (seed, day, ref), actual in zip(expected, responses, strict=True):
        if json.loads(actual) != ref:
            raise ValueError((seed, day, 'C++ / Python mismatch'))
    print(f'OK: {len(expected)} days, {2*len(expected)} team-days')


if __name__ == '__main__':
    main()
