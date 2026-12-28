from .rules import Game, simulate_day
SELECTION = {16: 60, 24: 90, 32: 120}   # fleet selection seconds by map width
FLEET_RESERVE = 2.5                     # seconds of the selection window kept for POST /agent
DAY_RESERVE = 1.1                       # seconds before the day's deadline when planning stops
SEND_GUARD = 0.4                        # no POST later than this before the deadline


def replay(game: Game, obs: dict, actions) -> dict:
    a = obs["agents"]
    return simulate_day(game, obs["day"], [x["pos"] for x in a], [x["fuel"] for x in a], [x["kind"] for x in a],
                        {t["pos"]: t["status"] for t in obs["traffics"]}, actions)


