"""Full-match horizon planner.

A beam over the remaining days. Every node is expanded by short single-thread HEXA4U runs; every child is replayed
exactly and its next day's statuses come from our stays plus the forecast of the others. The best full chain by
(TC1, TC2, TC3) wins: today's plan is its first day, the rest is kept as the incumbent for tomorrow.
"""
from __future__ import annotations

import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

from . import engines
from .forecast import Forecaster
from .remote import Workers
from .reserve import FuelRisk
from .rules import Game, InvalidPlan, simulate_day

CANDIDATE_SECONDS = 1.85    # target length of one HEXA4U run
MAX_SECONDS = 5.0


@dataclass
class Node:
    pos: list
    fuel: list
    roads: dict          # statuses of the day this node plans next
    own_prev: dict       # our stays of the previous day
    tot_prev: dict       # ours + the others' forecast of the previous day
    brands: set
    value: int
    serv: int
    plans: list
    scores: list
    warm: object = None
    estimate: float = 0
    parent: int = 0

    def key(self):
        return len(self.brands), self.value, self.serv


def add(a: dict, b: dict) -> dict:
    out = dict(a)
    for c, v in b.items():
        out[c] = out.get(c, 0.0) + v
    return out


def settings_for(t: int) -> dict:
    """HEXA4U settings of candidate t: a fixed mix of search styles."""
    env = dict(HEXA4U_EPOCHS="2", HEXA4U_OPOLIT="3500", HEXA4U_INIT_FRAC="0.08", HEXA4U_P1="0.45",
               HEXA4U_TFUEL=str([.7, 1.4, 2.5, 4][t % 4]), HEXA4U_POSVSTOP="2", HEXA4U_ROLL="0")
    if t % 3 == 1:
        env["HEXA4U_PATH"] = "0.25"
    if t % 5 == 3:
        env["HEXA4U_TFP1"] = "4"
    if t % 4 == 3:
        env["HEXA4U_P1"] = "0.25"
        env["HEXA4U_POSV"] = "1.3"
    if t % 7 == 0:
        env["HEXA4U_OPOLIT"] = "9500"
    return env


def expand(g: Game, kinds, node: Node, day: int, actions, warm, pred: int, par: int, crowd: dict) -> Node:
    r = simulate_day(g, day, node.pos, node.fuel, kinds, node.roads, actions)
    own = {int(c): float(v) for c, v in r["road_stay"].items()}
    tot = add(own, crowd.get(day, {}))
    roads = g.statuses_from_stays(tot, node.tot_prev)
    nb = len(r["brands"])
    u = Node(r["positions"], r["fuels"], roads, own, tot, node.brands | set(r["brands"]), node.value + nb,
             node.serv + r["servings"], node.plans + [actions], node.scores + [(nb, r["servings"])], warm, parent=par)
    if day + 1 < g.days:
        fv = sum(min(68, f) + .4 * min(28, f) for k, f in zip(kinds, u.fuel) if not k)
        u.estimate = (u.value + .38 * pred + fv * .007 - .003 * sum(roads.values()) + .003 * u.serv
                      + .1 * len(u.brands))
    return u


def candidate(g, day, kinds, node, seed, seconds, t, par, crowd, workers, slot) -> Node:
    text = engines.build_input(g, mode=0, day=day, types=kinds, positions=node.pos, fuels=node.fuel,
                               statuses=node.roads, our_prev=node.own_prev,
                               others=[crowd.get(day - 1, {}), crowd.get(day, {})], history_brands=node.brands,
                               seconds=seconds + .25, threads=1, seed=seed, warm=node.warm)
    res = workers.run(slot, text, settings_for(t), seconds, len(kinds))
    pred = res["days"][1]["brands"] if len(res["days"]) > 1 else 0
    return expand(g, kinds, node, day, res["actions"], engines.warm_from_routes(res["routes"]), pred, par, crowd)


def search(g, day, kinds, root, deadline, workers, seed, log, crowd, carry=None, on_first=None, risk=None) -> Node | None:
    beam, retained, count = [root], (root if carry else None), 0
    W = workers.n
    with ThreadPoolExecutor(max_workers=W) as pool:
        for d in range(day, g.days):
            allotted = (deadline - time.monotonic()) / (g.days - d)
            if allotted < .42:
                return None
            batches = max(1, round(allotted / CANDIDATE_SECONDS))
            collection = []
            for j in range(batches):
                left = (deadline - time.monotonic()) / (batches - j)
                seconds = min(MAX_SECONDS, allotted / batches - .09, left - .18)
                if seconds < .23:
                    break
                jobs = []
                for i in range(W):
                    idx = (i + j * W) % len(beam)
                    t = count
                    count += 1
                    jobs.append(pool.submit(candidate, g, d, kinds, beam[idx], seed + count * 7919, seconds, t, idx,
                                            crowd, workers, i))
                for job in jobs:
                    try:
                        collection.append(job.result())
                    except Exception as exc:
                        print("candidate rejected", repr(exc)[:160], file=log, flush=True)
            if retained is not None:
                try:
                    retained = expand(g, kinds, retained, d, carry[d - day], None, 0, -1, crowd)
                    collection.append(retained)
                except (InvalidPlan, IndexError) as exc:
                    print("incumbent dropped at day", d, repr(exc)[:100], file=log, flush=True)
                    retained = None
            if d == day and on_first and collection:
                try:
                    on_first(max(collection, key=lambda n: (n.value, n.serv)).plans[0])
                except Exception as exc:
                    print("early answer failed", repr(exc)[:120], file=log, flush=True)
            if not collection:
                return None
            if d + 1 == g.days:
                return max(collection, key=Node.key)
            if risk is not None:
                penalties = [risk.penalty(node) for node in collection]
                for node, penalty in zip(collection, penalties):
                    node.estimate -= penalty
                print("fuel risk", d, "affected", sum(x > 0 for x in penalties),
                      "max", round(max(penalties), 3), file=log)
            collection.sort(key=lambda x: x.estimate, reverse=True)
            keep = max(2, W - 2)
            beam, used = [], set()
            leaders = sorted(collection, key=lambda n: (n.value, n.estimate), reverse=True)
            for node in leaders[:max(2, keep // 4)] + collection:
                k = (tuple(node.pos), tuple(node.fuel), node.value)
                if k not in used:
                    beam.append(node)
                    used.add(k)
                if len(beam) >= keep:
                    break
            if retained is not None and retained not in beam:
                beam.insert(0, retained)
            print("beam", d + 1, len(collection), [(n.value, round(n.estimate, 1)) for n in beam[:5]],
                  beam[0].scores, round(deadline - time.monotonic(), 2), file=log, flush=True)
    return None


class Planner:
    def __init__(self, cfg: dict, game: Game, kinds: list[int], workers: Workers, seed: int, folder: Path, *, fuel=False):
        self.game, self.kinds, self.seed, self.workers = game, kinds, seed, workers
        self.risk = FuelRisk(game, kinds) if fuel else None
        self.forecaster = Forecaster(cfg, game, len(kinds), self.workers.local, seed)
        self.folder = Path(folder)
        self.carry, self.own = None, {}

    def day(self, obs: dict, history: list[dict], budget: float, on_first=None) -> list[list[int]]:
        """Today's actions. `history`: [{"day", "obs", "actions"}] of our accepted plans."""
        t0 = time.monotonic()
        g, d = self.game, obs["day"]
        brands = set()
        for h in history:
            o = h["obs"]
            r = simulate_day(g, h["day"], [a["pos"] for a in o["agents"]], [a["fuel"] for a in o["agents"]],
                             [a["kind"] for a in o["agents"]], {t["pos"]: t["status"] for t in o["traffics"]},
                             h["actions"])
            self.own[h["day"]] = {int(c): float(v) for c, v in r["road_stay"].items()}
            brands |= set(r["brands"])
        with open(self.folder / f"day{d}.log", "w") as log:
            print("workers", self.workers.local, "local +", self.workers.remote, "remote", file=log, flush=True)
            crowd = self.forecaster.crowd(obs, self.own, budget) if d + 1 < g.days else {d - 1: {}, d: {}}
            st = {r["pos"]: r["status"] for r in obs["traffics"]}
            own1 = self.own.get(d - 1, {})
            root = Node([a["pos"] for a in obs["agents"]], [a["fuel"] for a in obs["agents"]], st, own1,
                        add(own1, crowd.get(d - 1, {})), brands, 0, 0, [], [])
            best = search(g, d, self.kinds, root, t0 + budget - 0.4, self.workers, self.seed + 100019 * d, log, crowd,
                          self.carry, on_first, self.risk)
            print("pick", None if best is None else (best.scores, best.key()),
                  "elapsed", round(time.monotonic() - t0, 2), file=log, flush=True)
        if best is None:
            self.carry = None
            raise RuntimeError("horizon search found no plan")
        self.carry = best.plans[1:]
        return best.plans[0]
