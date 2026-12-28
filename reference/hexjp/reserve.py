"""Fuel risk for intermediate Horizon nodes only."""
import heapq
from functools import lru_cache
from .rules import POND


class FuelRisk:
    def __init__(self, game, kinds):
        self.suppliers = [i for i, k in enumerate(kinds) if k == 1]
        self.cars = [i for i, k in enumerate(kinds) if k == 0]
        self.cap = game.fuel_limit
        # Reverse arcs retain the cost of LEAVING the original cell.
        incoming = [[] for _ in game.cells]
        self.exit_cost = [0] * game.n_cells
        for src, terrain in enumerate(game.cells):
            if terrain == POND:
                continue
            cost = game.move_cost(src, {})[1]
            self.exit_cost[src] = cost
            for d in range(6):
                dst = game.neighbor(src, d)
                if dst >= 0 and game.cells[dst] != POND:
                    incoming[dst].append((src, cost))

        @lru_cache(maxsize=256)
        def distances(target):
            dist = [float('inf')] * game.n_cells
            dist[target] = 0
            q = [(0, target)]
            while q:
                v, pos = heapq.heappop(q)
                if v != dist[pos]:
                    continue
                for prev, cost in incoming[pos]:
                    if v + cost < dist[prev]:
                        dist[prev] = v + cost
                        heapq.heappush(q, (v + cost, prev))
            return dist
        self.distances = distances

    def penalty(self, node):
        if not self.suppliers:
            return 0.0
        fields = [self.distances(node.pos[i]) for i in self.suppliers]
        result = 0.0
        for i in self.cars:
            pos, fuel = node.pos[i], node.fuel[i]
            needed = min(field[pos] for field in fields)
            if needed > 0:
                result += 0.01 * min(self.cap, max(0, needed - fuel))
                if fuel < self.exit_cost[pos]:
                    result += 1600 / 1500
        return result
