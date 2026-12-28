"""Game rules of KOSEN Procon 37 "Hexa Udon" (Japanese format): map, traffic and the day simulator."""
from __future__ import annotations

from dataclasses import dataclass, field

PLAIN, ROAD, MOUNTAIN, POND = 0, 1, 2, 3
ROAD_STEPS = (1, 2, 4)                      # smooth, busy, jammed
MOVE = {PLAIN: (2, 1), MOUNTAIN: (3, 2)}    # terrain -> (steps, fuel)
ROAD_FUEL = 2
EVEN = ((-1, 0), (-1, 1), (0, 1), (1, 1), (1, 0), (0, -1))
ODD = ((-1, -1), (-1, 0), (0, 1), (1, 0), (1, -1), (0, -1))


class InvalidPlan(ValueError):
    """A plan that the server would reject."""


@dataclass
class Game:
    height: int
    width: int
    cells: list[int]
    spots: list[dict]
    agents: list[int]
    day_steps: list[int]
    day_seconds: list[float]
    fuel_limit: int
    players: int
    busy: float
    jammed: float
    roads: list[int] = field(default_factory=list)

    def __post_init__(self) -> None:
        self.roads = [c for c, t in enumerate(self.cells) if t == ROAD]

    @property
    def n_cells(self) -> int:
        return self.height * self.width

    @property
    def days(self) -> int:
        return len(self.day_steps)

    @classmethod
    def from_config(cls, cfg: dict) -> "Game":
        """Accepts the server's GET /setting and the organizer's match file ({"problem", "teams"})."""
        if "problem" in cfg:
            p = cfg["problem"]
            cfg = dict(p, map={k: p[k] for k in ("height", "width", "cells")}, agents=p["agentStarts"],
                       players=len(cfg["teams"]))
        m = cfg["map"]
        return cls(height=int(m["height"]), width=int(m["width"]), cells=[int(v) for row in m["cells"] for v in row],
                   spots=[{"brand": int(s["brand"]), "pos": int(s["pos"]), "stocks": int(s["stocks"])}
                          for s in cfg["spots"]],
                   agents=[int(a["pos"]) if isinstance(a, dict) else int(a) for a in cfg["agents"]],
                   day_steps=[int(x) for x in cfg["daySteps"]],
                   day_seconds=[float(x) for x in cfg["daySeconds"]],
                   fuel_limit=int(cfg["fuelLimits"]), players=max(1, int(cfg.get("players") or 1)),
                   busy=float(cfg["busyThreshold"]), jammed=float(cfg["jammedThreshold"]))

    def neighbor(self, pos: int, direction: int) -> int:
        """Neighbouring cell, or -1 outside the map."""
        row, col = divmod(pos, self.width)
        dr, dc = (EVEN if row % 2 == 0 else ODD)[direction]
        row, col = row + dr, col + dc
        if not (0 <= row < self.height and 0 <= col < self.width):
            return -1
        return row * self.width + col

    def move_cost(self, pos: int, statuses: dict[int, int]) -> tuple[int, int]:
        """(steps, fuel) of a move that starts on `pos`."""
        terrain = self.cells[pos]
        if terrain == ROAD:
            return ROAD_STEPS[statuses.get(pos, 0)], ROAD_FUEL
        if terrain == POND:
            raise InvalidPlan(f"move from pond {pos}")
        return MOVE[terrain]

    def server_stays(self, positions, actions, statuses: dict[int, int], steps: int) -> dict[int, int]:
        """Road stays of a valid plan, counted after every step as the server does."""
        stays: dict[int, int] = {}
        for pos, acts in zip(positions, actions):
            track = []
            for a in acts:
                if a < 0:
                    track += [pos] * -a
                    continue
                dur = self.move_cost(pos, statuses)[0]
                nxt = self.neighbor(pos, a)
                track += [pos] * (dur - 1) + [nxt]
                pos = nxt
            track += [pos] * max(0, steps - len(track))
            for cell in track[:steps]:
                if self.cells[cell] == ROAD:
                    stays[cell] = stays.get(cell, 0) + 1
        return stays

    def statuses_from_stays(self, prev1: dict[int, float] | None, prev2: dict[int, float] | None) -> dict[int, int]:
        """Road status of every road cell from all teams' stays of the two previous days."""
        out = {}
        for c in self.roads:
            traffic = ((prev1 or {}).get(c, 0.0) + (prev2 or {}).get(c, 0.0)) / self.players
            out[c] = 0 if traffic < self.busy else (1 if traffic < self.jammed else 2)
        return out


def simulate_day(game: Game, day: int, positions, fuels, kinds, statuses: dict[int, int], actions) -> dict:
    """Replays one day of one team exactly as the server does (Q6/Q22/Q26/Q27): moves end at step boundaries, fuel
    is paid on arrival at the source cell's cost, then patrols are served, then refuelers refill patrols on their
    cell. Raises InvalidPlan for anything the server would reject."""
    n = len(positions)
    if not isinstance(actions, list) or len(actions) != n or not all(isinstance(r, list) for r in actions):
        raise InvalidPlan("expected one action list per agent")
    pos, fuel, kinds = list(positions), list(fuels), list(kinds)
    for i, k in enumerate(kinds):
        if k == 1:
            fuel[i] = game.fuel_limit
    shops = {s["pos"]: s for s in game.spots}
    stock = {s["pos"]: s["stocks"] for s in game.spots}
    nxt_action = [0] * n
    remaining, target, cost = [0] * n, [None] * n, [0] * n
    visited = [set() for _ in range(n)]
    brands, servings, road_stay = set(), 0, {}

    def start(i: int, step: int) -> None:
        if nxt_action[i] >= len(actions[i]):
            raise InvalidPlan(f"agent {i}: actions end at step {step + 1}")
        a = actions[i][nxt_action[i]]
        nxt_action[i] += 1
        if type(a) is not int or a > 5:
            raise InvalidPlan(f"agent {i}: bad action {a!r}")
        if a < 0:
            remaining[i], target[i] = -a, None
            return
        steps, f = game.move_cost(pos[i], statuses)
        to = game.neighbor(pos[i], a)
        if to < 0 or game.cells[to] == POND:
            raise InvalidPlan(f"agent {i}: move {a} from {pos[i]} leaves the map or enters a pond")
        if kinds[i] == 0:
            cost[i] = f
        remaining[i], target[i] = steps, to

    for step in range(game.day_steps[day]):
        for i in range(n):
            if remaining[i] <= 0:
                start(i, step)
        for i in range(n):
            remaining[i] -= 1
            if remaining[i] == 0 and target[i] is not None:
                if fuel[i] < cost[i]:
                    raise InvalidPlan(f"agent {i}: out of fuel at step {step + 1}")
                fuel[i] -= cost[i]
                cost[i] = 0
                pos[i] = target[i]
        for i in range(n):
            if kinds[i] != 0 or pos[i] not in shops or pos[i] in visited[i]:
                continue
            visited[i].add(pos[i])
            if stock[pos[i]] > 0:
                stock[pos[i]] -= 1
                servings += 1
                brands.add(shops[pos[i]]["brand"])
        depots = {pos[i] for i in range(n) if kinds[i] == 1}
        for i in range(n):
            if kinds[i] == 0 and pos[i] in depots:
                fuel[i] = game.fuel_limit
        for p in pos:
            if game.cells[p] == ROAD:
                road_stay[p] = road_stay.get(p, 0) + 1
    for i in range(n):
        if remaining[i] != 0 or nxt_action[i] != len(actions[i]):
            raise InvalidPlan(f"agent {i}: plan does not end exactly at the day's last step")
    return dict(positions=pos, fuels=fuel, brands=sorted(brands), servings=servings, road_stay=road_stay)
