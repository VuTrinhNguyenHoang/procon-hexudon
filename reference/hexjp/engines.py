"""The C++ engines: HEXA4U (day search), HEXA5 (fleet replays) and M3 (day search, opponent forecast)."""
from __future__ import annotations

import json
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

from .rules import Game

BIN = Path(__file__).resolve().parent.parent / "engines" / "bin"
HEXA4U, HEXA5, M3 = BIN / "hexa4u", BIN / "hexa5", BIN / "m3"
GRACE = 1.5         # seconds past a core's time limit before it is killed
DAY_WINDOW = 2      # days a day search looks at: today and tomorrow
TYPES_WINDOW = 3


def window_weights(n: int, types_mode: bool) -> list[int]:
    if n <= 1:
        return [1]
    return ([1, 1, 1] if types_mode else [5, 1])[:n]


def build_input(game: Game, *, mode: int, day: int, types, positions, fuels, statuses: dict[int, int],
                our_prev: dict[int, float], others: list[dict[int, float]], history_brands, seconds: float,
                threads: int, seed: int, warm=None, window: int | None = None, weights: list[int] | None = None) -> str:
    """Text input of HEXA4U and HEXA5. mode 0 plans a day; mode 1 searches agent types."""
    types_mode = mode != 0
    n_window = min(window or (TYPES_WINDOW if types_mode else DAY_WINDOW), game.days - day)
    n = game.n_cells
    out = ["HEXA1", f"{mode} {threads} {seconds:.3f} {seed}", f"{game.height} {game.width}",
           " ".join(map(str, game.cells)), str(len(game.spots))]
    out += [f"{s['brand']} {s['pos']} {s['stocks']}" for s in game.spots]
    out.append(f"{game.fuel_limit} {game.players} {game.busy} {game.jammed}")
    out += [str(len(positions)), " ".join(map(str, types)), " ".join(map(str, positions)), " ".join(map(str, fuels))]
    out += [str(n_window), " ".join(map(str, game.day_steps[day:day + n_window]))]
    out.append(" ".join(map(str, weights or window_weights(n_window, types_mode))))
    out.append(" ".join(str(statuses.get(c, 0)) for c in range(n)))
    out.append(" ".join(f"{our_prev.get(c, 0.0):g}" for c in range(n)))
    for k in range(n_window):
        o = others[k] if k < len(others) else {}
        out.append(" ".join(f"{o.get(c, 0.0):g}" for c in range(n)))
    out.append(" ".join([str(len(history_brands))] + [str(b) for b in sorted(history_brands)]))
    out.append(str(len(warm)) if warm else "0")
    for w in warm or []:
        out.append(" ".join([str(len(w))] + [str(x) for x in w]))
    after = day + n_window
    rest = game.day_steps[after] if after < game.days else 0
    out.append(f"final {int(after >= game.days)} {rest} {sum(game.day_steps[after:])}")
    return "\n".join(out) + "\n"


def parse_output(text: str, n_agents: int) -> dict:
    """The last complete RESULT ... END block (a core cut short may leave half a block after it)."""
    lines = [line.strip() for line in text.splitlines()]
    ends = [k for k, line in enumerate(lines) if line == "END"]
    start = max((k for k, line in enumerate(lines[:ends[-1]]) if line == "RESULT"), default=None) if ends else None
    if start is None:
        raise RuntimeError("engine printed no complete plan")
    lines = lines[start:ends[-1] + 1]
    res: dict = {"days": []}
    i = 1
    while lines[i] != "actions":
        parts = lines[i].split()
        if parts[0] == "types":
            res["types"] = [int(x) for x in parts[1:]]
        elif parts[0] == "day":
            res["days"].append({"brands": int(parts[3]), "servings": int(parts[5])})
        i += 1
    i += 1
    res["actions"] = [[int(x) for x in lines[i + a].split()] for a in range(n_agents)]
    i += n_agents + 1
    res["routes"] = [[tuple(int(v) for v in x.split(":")) for x in lines[i + a].split()[1:]] for a in range(n_agents)]
    return res


def run(binary: Path, text: str, n_agents: int, timeout: float, env: dict | None = None, strict: bool = False) -> dict:
    """Runs a core. Not strict: after a timeout or an error exit the last plan it printed is the answer.
    Strict: a timeout or an error exit raises."""
    proc = subprocess.Popen([str(binary)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL, text=True, env=dict(os.environ, **(env or {})))
    try:
        out, _ = proc.communicate(text, timeout=timeout)
    except subprocess.TimeoutExpired:
        proc.kill()
        out, _ = proc.communicate()
        if strict:
            raise
    if strict and proc.returncode:
        raise RuntimeError(f"{binary.name} exit {proc.returncode}")
    return parse_output(out, n_agents)


def warm_from_routes(routes) -> list[list[int]]:
    """Yesterday's plan for today (the window's visits of day 1 and later) as today's warm start."""
    return [[pos for pos, d in r if d != 0] for r in routes]


def run_m3(cfg: dict, game: Game, day: int, kinds, positions, fuels, statuses: dict[int, int], seconds: float,
           threads: int, seed: int) -> list[list[int]] | None:
    """One stateless M3 day plan, or None."""
    folder = Path(tempfile.mkdtemp(prefix="m3_"))
    try:
        agents = [{"pos": p, "fuel": f, "kind": k} for p, f, k in zip(positions, fuels, kinds)]
        job = {"config": dict(cfg, players=game.players),
               "day": {"day": day, "agents": agents,
                       "traffics": [{"pos": c, "status": s} for c, s in sorted(statuses.items())]},
               "history": {"match_brands": [], "daily_sum": 0, "servings": 0}, "others": []}
        (folder / "in.json").write_text(json.dumps(job))
        cmd = [str(M3), "day", "--input", "in.json", "--output", "out.json", "--time", f"{seconds:.3f}",
               "--threads", str(threads), "--seed", str(seed)]
        try:
            subprocess.run(cmd, timeout=seconds + 0.5, cwd=folder, env=dict(os.environ, ARENA_SEED=str(seed)),
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except subprocess.TimeoutExpired:
            pass
        try:
            return json.loads((folder / "out.json").read_text())["actions"]
        except (OSError, ValueError, KeyError):
            return None
    finally:
        shutil.rmtree(folder, ignore_errors=True)
