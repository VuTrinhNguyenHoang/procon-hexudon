"""python3 -m hexjp {live|solo|worker} ..."""
from __future__ import annotations

import argparse
import json
import os
import sys
import time
from pathlib import Path

from . import client, fleet
from .horizon import Planner
from .match import Match
from .remote import Workers, serve
from .rules import Game


def solo(args) -> None:
    """One team alone on a map file, as in practice: fleet choice then the horizon every day."""
    cfg = json.loads(Path(args.map).read_text())
    game = Game.from_config(cfg)
    game.players = 1
    folder = Path(args.out)
    folder.mkdir(parents=True, exist_ok=False)
    selection = args.selection or client.SELECTION.get(game.width, 60)
    with open(folder / "fleet.log", "w") as log:
        kinds = fleet.choose(game, selection - client.FLEET_RESERVE, args.threads, args.seed, log)
    print("fleet", "".join(map(str, kinds)), flush=True)
    match = Match(game, [kinds])
    planner = Planner(cfg, game, kinds, Workers(args.threads), args.seed, folder)
    history = []
    for day in range(game.days):
        obs = match.obs()
        actions = planner.day(obs, history, (args.seconds or game.day_seconds[day]) - 1.5)
        r, = match.advance([actions])
        history.append(dict(day=day, obs=obs, actions=actions))
        print(f"day {day + 1}: brands {len(r['brands'])} servings {r['servings']} TC {match.score()}", flush=True)
    (folder / "result.json").write_text(json.dumps(dict(map=args.map, types=kinds, score=match.score(),
                                                        days=[h["actions"] for h in history])))


def main() -> int:
    ap = argparse.ArgumentParser(prog="hexjp")
    sub = ap.add_subparsers(dest="cmd", required=True)
    live = sub.add_parser("live", help="play a match on the server")
    live.add_argument("--url", default="http://127.0.0.1:8080")
    live.add_argument("--threads", type=int, default=os.cpu_count() or 1)
    live.add_argument("--seed", type=int, default=1)
    live.add_argument("--selection", type=float, help="fleet selection seconds (default by map width)")
    live.add_argument("--timeout", type=float, default=180, help="seconds to wait for the match to appear")
    live.add_argument("--out", default="live-" + time.strftime("%Y%m%d-%H%M%S"))
    live.add_argument("--remote", default="", help="second machine, http://IP:PORT")
    live.add_argument("--remote-key", default="")
    live.add_argument("--remote-workers", type=int, default=0)
    so = sub.add_parser("solo", help="one team alone on a map file")
    so.add_argument("--map", default=str(Path(__file__).resolve().parent.parent / "maps" / "final.json"))
    so.add_argument("--threads", type=int, default=os.cpu_count() or 1)
    so.add_argument("--seed", type=int, default=1)
    so.add_argument("--selection", type=float)
    so.add_argument("--seconds", type=float, help="seconds per day (default: the map's)")
    so.add_argument("--out", default="solo-" + time.strftime("%Y%m%d-%H%M%S"))
    wk = sub.add_parser("worker", help="serve HEXA4U runs to the main machine")
    wk.add_argument("--key", required=True)
    wk.add_argument("--port", type=int, default=8765)
    wk.add_argument("--bind", default="0.0.0.0")
    args = ap.parse_args()
    if args.cmd == "live":
        token = os.environ.get("PROCON_TOKEN")
        if not token:
            ap.error("set PROCON_TOKEN")
        workers = Workers(args.threads, args.remote, args.remote_key, args.remote_workers)
        client.play(args.url, token, Path(args.out), args.threads, args.seed, args.selection, args.timeout, workers)
    elif args.cmd == "solo":
        solo(args)
    else:
        serve(args.key, args.port, args.bind)
    return 0


if __name__ == "__main__":
    sys.exit(main())
