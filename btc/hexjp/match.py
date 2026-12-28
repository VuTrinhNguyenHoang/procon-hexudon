"""Local stand-in for the match server: every team on the same map, one day at a time."""
from __future__ import annotations

from .rules import Game, simulate_day


class Match:
    def __init__(self, game: Game, fleets: list[list[int]]):
        if len(fleets) != game.players or any(len(f) != len(game.agents) for f in fleets):
            raise ValueError("one fleet per team, one kind per start cell")
        self.game = game
        self.cars = [[dict(pos=p, kind=k, fuel=game.fuel_limit) for p, k in zip(game.agents, f)] for f in fleets]
        self.day, self.prev = 0, {}
        self.roads = {c: 0 for c in game.roads}
        self.scores = [[set(), 0, 0] for _ in fleets]

    def obs(self, team: int = 0) -> dict:
        return dict(day=self.day, agents=self.cars[team],
                    others=[dict(id=j, agents=c) for j, c in enumerate(self.cars) if j != team],
                    traffics=[dict(pos=c, status=s) for c, s in self.roads.items()])

    def advance(self, plans: list) -> list[dict]:
        """Plays every team's plan (None: wait all day) and moves to the next day."""
        g, total, results = self.game, {}, []
        for team, plan in enumerate(plans):
            cars = self.cars[team]
            plan = plan or [[-g.day_steps[self.day]] for _ in cars]
            r = simulate_day(g, self.day, [c["pos"] for c in cars], [c["fuel"] for c in cars],
                             [c["kind"] for c in cars], self.roads, plan)
            for c, v in r["road_stay"].items():
                total[c] = total.get(c, 0) + v
            self.cars[team] = [dict(pos=p, kind=c["kind"], fuel=f) for p, f, c in zip(r["positions"], r["fuels"], cars)]
            s = self.scores[team]
            s[0] |= set(r["brands"])
            s[1] += len(r["brands"])
            s[2] += r["servings"]
            results.append(r)
        self.roads = g.statuses_from_stays(total, self.prev)
        self.prev = total
        self.day += 1
        return results

    def score(self, team: int = 0) -> tuple[int, int, int]:
        s = self.scores[team]
        return len(s[0]), s[1], s[2]
