"""Live match: fleet choice, then every day the horizon planner, with a single HEXA4U run as fallback."""
from __future__ import annotations

import json
import time
from pathlib import Path
from urllib.error import HTTPError

from . import engines, fleet
from .api import MatchAPI
from .horizon import Planner
from .remote import Workers
from .rules import Game, InvalidPlan, simulate_day

SELECTION = {16: 60, 24: 90, 32: 120}   # fleet selection seconds by map width
FLEET_RESERVE = 2.5                     # seconds of the selection window kept for POST /agent
DAY_RESERVE = 1.1                       # seconds before the day's deadline when planning stops
SEND_GUARD = 0.4                        # no POST later than this before the deadline


def replay(game: Game, obs: dict, actions) -> dict:
    a = obs["agents"]
    return simulate_day(game, obs["day"], [x["pos"] for x in a], [x["fuel"] for x in a], [x["kind"] for x in a],
                        {t["pos"]: t["status"] for t in obs["traffics"]}, actions)


def fallback_plan(game: Game, obs: dict, own_prev: dict, brands: set, seconds: float, threads: int,
                  seed: int) -> list[list[int]]:
    a = obs["agents"]
    text = engines.build_input(game, mode=0, day=obs["day"], types=[x["kind"] for x in a],
                               positions=[x["pos"] for x in a], fuels=[x["fuel"] for x in a],
                               statuses={t["pos"]: t["status"] for t in obs["traffics"]}, our_prev=own_prev,
                               others=[], history_brands=brands, seconds=seconds, threads=threads, seed=seed)
    return engines.run(engines.HEXA4U, text, len(a), timeout=seconds + 0.5)["actions"]


def play(url: str, token: str, folder: Path, threads: int, seed: int, selection: float | None, timeout: float,
         workers: Workers, *, fuel=False) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    api = MatchAPI(url, token)
    cfg = api.wait(timeout=timeout)
    start = time.time()
    selection = selection or SELECTION.get(cfg["map"]["width"], 5)
    if cfg.get("startsAt", 0) > 0:
        selection = min(selection, cfg["startsAt"] - start)
    cfg["agent_selection_time_limit"] = selection
    game = Game.from_config(cfg)
    report = dict(config=cfg, threads=threads, seed=seed, days=[])
    if selection - FLEET_RESERVE > 0.5:
        with open(folder / "fleet.log", "w") as log:
            kinds = fleet.choose(game, selection - FLEET_RESERVE, threads, seed, log)
        try:
            api.select(kinds)
        except HTTPError as exc:
            if exc.code != 403:
                raise
            print("selection closed, using the kinds the server shows", flush=True)
    planner, history, brands, own_prev, tc2, tc3, expected = None, [], set(), {}, 0, 0, None
    for day, limit in enumerate(game.day_seconds):
        try:
            obs = api.wait(day, max(timeout, selection + 10) if day == 0 else max(game.day_seconds) + 10)
        except RuntimeError as exc:
            print(f"day {day}: {exc}", flush=True)
            if "missed" in str(exc):
                continue
            break
        kinds = [a["kind"] for a in obs["agents"]]
        report.setdefault("types", kinds)
        if expected and (expected["positions"] != [a["pos"] for a in obs["agents"]]
                         or expected["fuels"] != [a["fuel"] for a in obs["agents"]]):
            print(f"day {day}: server state differs from the last accepted plan", flush=True)
        deadline = obs["endsAt"]
        accepted, attempts, used = {}, [], "horizon"

        def send(plan):
            if accepted.get("actions") == plan or time.time() + SEND_GUARD >= deadline:
                return
            replay(game, obs, plan)
            try:
                rev = api.submit(plan)
            except Exception as exc:
                print(f"day {day}: submit failed ({exc!r})", flush=True)
                return
            attempts.append(dict(revision=rev, elapsed=round(time.time() - deadline + limit, 3)))
            if rev > accepted.get("revision", -1):
                accepted.update(actions=plan, revision=rev)

        budget = deadline - time.time() - DAY_RESERVE
        if budget > 1.5:
            try:
                if planner is None:
                    planner = Planner(cfg, game, kinds, workers, seed, folder, fuel=fuel)
                send(planner.day(obs, history, budget, on_first=send))
            except Exception as exc:
                print(f"day {day}: horizon failed ({exc!r}), HEXA4U fallback", flush=True)
        budget = deadline - time.time() - DAY_RESERVE
        if not accepted and budget > 1.0:
            used = "fallback"
            try:
                send(fallback_plan(game, obs, own_prev, brands, budget - 0.5, threads, seed + day))
            except (RuntimeError, InvalidPlan) as exc:
                print(f"day {day}: fallback failed ({exc!r})", flush=True)
        if not accepted:
            used = "wait"
            send([[-game.day_steps[day]] for _ in kinds])
        if not accepted:
            print(f"day {day}: no accepted plan", flush=True)
            continue
        expected = replay(game, obs, accepted["actions"])
        own_prev = {int(c): float(v) for c, v in expected["road_stay"].items()}
        brands |= set(expected["brands"])
        tc2 += len(expected["brands"])
        tc3 += expected["servings"]
        history.append(dict(day=day, obs=obs, actions=accepted["actions"]))
        report["days"].append(dict(day=day, observation=obs, actions=accepted["actions"], revision=accepted["revision"],
                                   planner=used, attempts=attempts, brands=expected["brands"],
                                   servings=expected["servings"], score=[len(brands), tc2, tc3]))
        (folder / "replay.json").write_text(json.dumps(report, indent=1))
        print(f"day {day + 1}: revision {accepted['revision']}, TC1/TC2/TC3 {len(brands)}/{tc2}/{tc3} ({used})",
              flush=True)
