"""Forecast of the other teams' road stays.

Every morning the server shows each opponent's cars. Each moving opponent's day is planned from those cars by short
HEXA4U and M3 runs; their stays are today's traffic of the others. Yesterday's share is yesterday's simulation scaled
per cell to match the statuses seen today. Later days repeat today's load scaled by the day's steps. A team whose
cars have not moved since yesterday is idle.
"""
from __future__ import annotations

import math
import sys
from concurrent.futures import ThreadPoolExecutor

from . import engines
from .local_cpu import shares
from .rules import Game

LOAD = 0.95         # share of the simulated stays that counts for today
MAX_TEAMS = 14      # more moving opponents than this: no simulation
SECONDS = 2.8       # forecast budget of a day (at most SHARE of the day's budget)
SHARE = 0.15


def teams_of(others, n: int) -> list[list[tuple]]:
    """[(pos, kind, fuel)] of every opponent with `n` cars."""
    out = []
    for team in others or []:
        cars = [(int(a["pos"]), int(a.get("kind") or 0), a.get("fuel")) for a in team.get("agents") or []
                if a.get("pos") is not None]
        if len(cars) == n:
            out.append(cars)
    return out


def _fuels(game: Game, fuels) -> list[int]:
    return [game.fuel_limit if f is None else int(f) for f in fuels]


def _by_hexa4u(game, cfg, day, cars, statuses, seconds, threads, seed) -> dict[int, float]:
    pos, kinds, fuels = zip(*cars)
    text = engines.build_input(game, mode=0, day=day, types=kinds, positions=pos, fuels=_fuels(game, fuels),
                               statuses=statuses, our_prev={}, others=[{}], history_brands=set(), seconds=seconds,
                               threads=threads, seed=seed, window=1)
    res = engines.run(engines.HEXA4U, text, len(pos), timeout=seconds + 0.5)
    return game.server_stays(pos, res["actions"], statuses, game.day_steps[day])


def _by_m3(game, cfg, day, cars, statuses, seconds, threads, seed) -> dict[int, float]:
    pos, kinds, fuels = zip(*cars)
    acts = engines.run_m3(cfg, game, day, kinds, pos, _fuels(game, fuels), statuses, seconds, threads, seed)
    return game.server_stays(pos, acts, statuses, game.day_steps[day])


def simulate(game: Game, cfg: dict, day: int, teams, before, statuses, seconds: float, threads: int, seed: int,
             hexa: int, m3: int = 1):
    """Summed road stays of every opponent's predicted day, or None. A moving team gets `hexa` HEXA4U runs and `m3`
    M3 runs at once; each planner's runs weigh half (all of it when the other planner's runs all fail)."""
    if not teams:
        return None
    steps = game.day_steps[day]
    idle = [bool(before) and i < len(before) and [c[0] for c in t] == list(before[i]) for i, t in enumerate(teams)]
    moving = [t for t, z in zip(teams, idle) if not z]
    if len(moving) > MAX_TEAMS:
        return None
    total: dict[int, float] = {}

    def put(stays, w=1.0):
        for c, v in stays.items():
            total[c] = total.get(c, 0.0) + w * v

    for t, z in zip(teams, idle):
        if z:
            put(game.server_stays([c[0] for c in t], [[-steps]] * len(t), statuses, steps))
    if moving:
        jobs = [(i, who, k) for i in range(len(moving)) for who, n in (("h", hexa), ("m", m3)) for k in range(n)]
        par = min(len(jobs), max(1, threads))
        slots = shares(threads, par) if len(jobs) <= threads else [1] * len(jobs)
        secs = seconds / math.ceil(len(jobs) / par)

        def one(job, thr):
            i, who, k = job
            try:
                return (_by_hexa4u if who == "h" else _by_m3)(game, cfg, day, moving[i], statuses, secs, thr,
                                                              seed * 100 + 10 * i + k)
            except Exception:
                return None

        with ThreadPoolExecutor(par) as ex:
            res = dict(zip(jobs, ex.map(one, jobs, slots)))
        for i in range(len(moving)):
            sets = [[r for (a, b, _), r in res.items() if a == i and b == who and r is not None] for who in "hm"]
            sets = [s for s in sets if s]
            if not sets:
                raise RuntimeError("no run finished for an opponent")
            for s in sets:
                for r in s:
                    put(r, 1.0 / (len(sets) * len(s)))
    return total


def fitted_yesterday(game: Game, day: int, statuses, ours1, ours2, sim1, sim2) -> dict[int, float]:
    """Yesterday's simulated stays of the others, scaled per cell so that ours + theirs over the last two days give
    today's status."""
    p, out = game.players, {}
    for c in game.roads:
        bounds = ((0.0, game.busy * p), (game.busy * p, game.jammed * p), (game.jammed * p, math.inf))
        lo, hi = bounds[statuses.get(c, 0)]
        mine = ours1.get(c, 0.0) + ours2.get(c, 0.0)
        a, b = sim1.get(c, 0.0), sim2.get(c, 0.0)
        two = min(max(a + b, lo - mine, 0.0), max(0.0, hi - mine - 1e-6))
        v = two * (a / (a + b) if a + b > 0 else (0.5 if day > 1 else 1.0))
        if v > 0:
            out[c] = v
    return out


class Forecaster:
    def __init__(self, cfg: dict, game: Game, n_agents: int, threads: int, seed: int):
        self.cfg, self.game, self.n, self.threads, self.seed = cfg, game, n_agents, threads, seed
        self.sims: dict[int, dict] = {}
        self.cells = None

    def crowd(self, obs: dict, own: dict[int, dict], budget: float) -> dict[int, dict[int, float]]:
        """{day: others' stays} for yesterday, today and every later day. `own`: our stays by day."""
        g, d = self.game, obs["day"]
        st = {r["pos"]: r["status"] for r in obs["traffics"]}
        teams = teams_of(obs.get("others"), self.n)
        before, self.cells = self.cells, [[c[0] for c in t] for t in teams]
        if d + 1 < g.days and teams and g.players > 1:
            try:
                total = simulate(g, self.cfg, d, teams, before, st, min(SECONDS, SHARE * budget), self.threads,
                                 self.seed + d, hexa=1 if len(teams) > 4 else 2)
                if total is not None:
                    self.sims[d] = total
            except Exception as exc:
                print("opponent forecast failed", repr(exc)[:120], file=sys.stderr)
        today = {c: LOAD * v for c, v in self.sims.get(d, {}).items()}
        crowd = {d: today}
        crowd[d - 1] = fitted_yesterday(g, d, st, own.get(d - 1, {}), own.get(d - 2, {}), self.sims.get(d - 1, {}),
                                        self.sims.get(d - 2, {})) if d > 0 else {}
        for k in range(d + 1, g.days):
            s = g.day_steps[k] / g.day_steps[d]
            crowd[k] = {c: v * s for c, v in today.items()}
        return crowd
