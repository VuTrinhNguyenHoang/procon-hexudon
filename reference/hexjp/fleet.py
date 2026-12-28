"""Fleet choice (which start cells get a refueler), FLEET3 arm h3.

Every candidate fleet plays whole games with HEXA5 in a world of our own traffic only, all fleets of a round on the
same seeds:
- A: no refueler and every single-refueler fleet;
- B: two refuelers grown from the best single (and B2: three from the best pair while two beat one);
- C: the best two fleets of the leading refueler count and the best of the counts next to it, with new seeds.
`decide` prefers fewer refuelers while TC1 is not lower and TC2 and TC3 are within DELTA of the leader's.
"""
from __future__ import annotations

import dataclasses
import math
import time
from concurrent.futures import ThreadPoolExecutor

from . import engines
from .local_cpu import shares
from .rules import Game, simulate_day

RESERVE = 0.40      # seconds kept free before the deadline
DAY_MIN = 0.30      # least seconds per replayed day
OVERHEAD = 0.08     # seconds per replayed day outside the core's search
CORE_MARGIN = 0.25  # the core stops searching this long before its time limit
Q_FINAL = 4.0       # least CPU seconds per replayed day before a round adds seeds
K_MAX = 6           # most seeds per fleet in a round
DELTA = 0.02
H3_MIN = 6.0        # least seconds for h3; below it HEXA5's own type search decides


def play(game: Game, types, seconds: float, threads: int, seed: int, days: int, deadline: float) -> tuple:
    """(TC1, TC2, TC3) of `days` days with fixed types; our own stays are the only traffic."""
    n = len(game.agents)
    positions, fuels = list(game.agents), [game.fuel_limit] * n
    stays, history, warm, tc2, tc3 = [], set(), None, 0, 0
    for day in range(min(days, game.days)):
        left = deadline - time.perf_counter()
        if left <= 0:
            raise TimeoutError(f"day {day} would start after the deadline")
        prev1 = stays[day - 1] if day >= 1 else {}
        prev2 = stays[day - 2] if day >= 2 else {}
        statuses = game.statuses_from_stays(prev1, prev2)
        text = engines.build_input(game, mode=0, day=day, types=types, positions=positions, fuels=fuels,
                                   statuses=statuses, our_prev=prev1, others=[], history_brands=history,
                                   seconds=seconds, threads=threads, seed=seed + day, warm=warm)
        res = engines.run(engines.HEXA5, text, n, timeout=min(seconds + engines.GRACE, left + 2))
        out = simulate_day(game, day, positions, fuels, types, statuses, res["actions"])
        stays.append({int(c): float(v) for c, v in
                      game.server_stays(positions, res["actions"], statuses, game.day_steps[day]).items()})
        positions, fuels = out["positions"], out["fuels"]
        history |= set(out["brands"])
        warm = engines.warm_from_routes(res["routes"])
        tc2 += len(out["brands"])
        tc3 += out["servings"]
    return len(history), tc2, tc3


def decide(means: dict, delta: float = DELTA) -> tuple:
    order = sorted(means, key=lambda t: means[t], reverse=True)
    pick = order[0]
    while True:
        f = next((t for t in order if sum(t) < sum(pick)), None)
        if (f is None or means[f][0] < means[pick][0] or means[f][1] < (1.0 - delta) * means[pick][1]
                or means[f][2] < (1.0 - delta) * means[pick][2]):
            return pick
        pick = f


def grow(base: tuple) -> list[tuple]:
    """`base` with one more refueler, in every way."""
    return [tuple(1 if (j == i or base[j]) else 0 for j in range(len(base))) for i in range(len(base)) if not base[i]]


def _fit(fleets: int, until: float, days: int, threads: int):
    """(seeds, seconds per day, threads per replay) for `fleets` fleets ending by `until`, or None."""
    avail = 0.95 * (until - time.perf_counter()) - 0.2
    if avail <= 0 or fleets <= 0:
        return None

    def plan(k):
        jobs = fleets * k
        tpf, waves = (threads // jobs, 1) if jobs <= threads else (1, math.ceil(jobs / threads))
        return k, avail / (days * waves), tpf

    for k in range(K_MAX, 0, -1):
        _, per_day, tpf = plan(k)
        if per_day >= DAY_MIN and tpf * per_day >= Q_FINAL:
            return plan(k)
    k, per_day, tpf = plan(1)
    return (k, per_day, tpf) if per_day >= DAY_MIN else None


def choose_h3(game: Game, seconds: float, threads: int, seed: int, log) -> list[int] | None:
    start = time.perf_counter()
    end = start + seconds - RESERVE
    budget = end - start
    n = len(game.agents)
    world = dataclasses.replace(game, players=1)
    zero = tuple([0] * n)

    def name(t) -> str:
        return "".join(map(str, t))

    def ranked(means):
        return sorted(means, key=lambda t: means[t], reverse=True)

    def whole_round(stage: str, fleets, until: float, seed_base: int):
        fleets = list(dict.fromkeys(fleets))
        fit = _fit(len(fleets), until, game.days, threads)
        if fit is None:
            print(f"fleet {stage}: no time", file=log, flush=True)
            return None
        k, per_day, tpf = fit
        jobs = [(t, seed_base + 1000 * j) for t in fleets for j in range(k)]

        slots = shares(threads, len(jobs)) if len(jobs) <= threads else [1] * len(jobs)

        def one(job, count):
            try:
                return play(world, job[0], per_day - OVERHEAD + CORE_MARGIN, count, job[1], game.days,
                            end - 0.5 * per_day)
            except Exception as exc:
                print(f"fleet {stage} {name(job[0])} failed: {exc!r}", file=log, flush=True)
                return None

        with ThreadPoolExecutor(max_workers=min(len(jobs), threads)) as ex:
            res = list(ex.map(one, jobs, slots))
        scores: dict[tuple, list] = {}
        for (t, _), sc in zip(jobs, res):
            if sc is not None:
                scores.setdefault(t, []).append(sc)
        means = {t: tuple(sum(s[i] for s in v) / len(v) for i in range(3)) for t, v in scores.items()}
        for t in ranked(means):
            print(f"fleet {stage} {name(t)} tc {' '.join(f'{x:.2f}' for x in means[t])} "
                  f"({per_day:.2f}s/day, {k} seeds, {min(slots)}-{max(slots)} threads)", file=log, flush=True)
        return means or None

    singles = [tuple(1 if j == i else 0 for j in range(n)) for i in range(n)]
    ma = whole_round("A", [zero] + singles, start + 0.40 * budget, seed + 7919)
    if not ma:
        return None
    score = dict(ma)
    tops = {r: [t for t in ranked(ma) if sum(t) == r] for r in (0, 1)}
    if n // 2 >= 2 and tops[1]:
        mb = whole_round("B", grow(tops[1][0]), start + 0.60 * budget, seed + 9001)
        if mb:
            score.update(mb)
            tops[2] = ranked(mb)
            if n // 2 >= 3 and sum(decide({tops[1][0]: ma[tops[1][0]], tops[2][0]: mb[tops[2][0]]})) == 2:
                mb2 = whole_round("B2", grow(tops[2][0]), start + 0.75 * budget, seed + 9101)
                if mb2:
                    score.update(mb2)
                    tops[3] = ranked(mb2)
    tops = {r: v for r, v in tops.items() if v}
    lead = sum(decide({v[0]: score[v[0]] for v in tops.values()}))
    finals = tops[lead][:2] + [tops[r][0] for r in (lead - 1, lead + 1) if r in tops]
    means = whole_round("C", finals, end, seed + 15837) or {v[0]: score[v[0]] for v in tops.values()}
    pick = decide(means)
    print(f"fleet pick {name(pick)} ({time.perf_counter() - start:.1f}s)", file=log, flush=True)
    return list(pick)


def choose(game: Game, seconds: float, threads: int, seed: int, log) -> list[int]:
    """Agent kinds (0 patrol, 1 refueler). Falls back to HEXA5's own 3-day type search, then to all patrols."""
    n = len(game.agents)
    t0 = time.perf_counter()
    if n >= 2 and seconds >= H3_MIN:
        try:
            pick = choose_h3(game, seconds, threads, seed, log)
            if pick is not None:
                return pick
        except Exception as exc:
            print(f"fleet h3 failed: {exc!r}", file=log, flush=True)
    try:
        left = max(1.0, seconds - (time.perf_counter() - t0))
        text = engines.build_input(game, mode=1, day=0, types=[0] * n, positions=list(game.agents),
                                   fuels=[game.fuel_limit] * n, statuses={}, our_prev={}, others=[],
                                   history_brands=set(), seconds=left, threads=threads, seed=seed)
        return engines.run(engines.HEXA5, text, n, timeout=left + engines.GRACE)["types"]
    except Exception as exc:
        print(f"fleet type search failed: {exc!r}", file=log, flush=True)
        return [0] * n
