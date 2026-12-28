"""One injected fault per match against a loopback server that keeps the organizer's timing.

Days end by the clock, a second plan on the same day replaces the first, and a day without a
plan is spent waiting. Every scenario must finish the match with the server's own score.
"""
from concurrent.futures import ThreadPoolExecutor
from email.utils import formatdate
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import inspect
import json
from pathlib import Path
import sys
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT/"btc"))
from hexjp.api import MatchAPI
from hexjp.match import Match
from hexjp.rules import Game
from live import play

SECONDS = 2.6

# A deterministic child: walk between the two shops. Options name the fault it plays.
CHILD = r'''
import json, os, sys
mode, mark = sys.argv[1], sys.argv[2]
def once():
    if os.path.exists(mark): return False
    open(mark, "w").close(); return True
for line in sys.stdin:
    r = json.loads(line)
    if r["phase"] == "select":
        assert max(s["brand"] for s in r["problem"]["spots"]) < 64
        answer = [0, 1]
    else:
        s = r["state"]
        with open(mark+".log", "a") as f: f.write(json.dumps([s["day"], s["brands"], s["tc2"], r["previousAccepted"], r["timeLimitMs"]])+"\n")
        if mode == "crash" and s["day"] == 1 and once(): sys.exit(3)
        if mode == "reject" and s["day"] == 1 and once():
            print(json.dumps(dict(valid=False)), flush=True); continue
        answer = [[2] if s["agents"][0]["pos"] == 0 else [5], [-2]]
    print(json.dumps(dict(requestId=r["requestId"], answer=answer)), flush=True)
    if mode == "leave" and r["phase"] == "plan" and s["day"] == 0 and once(): sys.exit(0)
'''


class Server:
    def __init__(self, fault=None, delay=.5, skew=0., days=3, brands=(2, 3)):
        self.cfg = dict(map=dict(height=1, width=3, cells=[[0, 0, 0]]), agents=[0, 2], players=1, startsAt=0,
                        spots=[dict(pos=p, brand=b, stocks=1) for p, b in enumerate(brands)], fuelLimits=10,
                        daySteps=[2]*days, daySeconds=[3]*days, busyThreshold=1, jammedThreshold=2)
        self.fault, self.skew, self.mu = fault, skew, threading.Lock()
        self.kinds, self.game, self.plan, self.revision = [0, 0], None, None, 0
        self.start, self.seen, self.applied, self.posts = time.time()+delay, {}, [], []
        owner = self

        class Handler(BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def date_time_string(self, timestamp=None):
                return formatdate(time.time()+owner.skew, usegmt=True)

            def reply(self, code, data):
                body = json.dumps(data).encode()
                self.send_response(code)
                self.send_header('Content-Length', str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def broken(self, kind, answer):
                if kind == 'drop':
                    self.connection.close()
                elif kind == 'slow':
                    time.sleep(1.3)
                    self.reply(*answer())
                elif kind == '500':
                    self.reply(500, {})
                elif kind == 'cut':
                    self.wfile.write(b'HTTP/1.0 200 OK\r\nContent-Length: 500\r\n\r\n{"day"')
                elif kind == 'garbage':
                    self.wfile.write(b'HTTP/1.0 200 OK\r\n\r\n<html>')
                elif kind == 'status':
                    self.wfile.write(b'nonsense\r\n\r\n')
                elif kind == 'lost':        # processed, but the answer never arrives
                    answer()
                    self.connection.close()

            def handle_request_(self, method):
                size = int(self.headers.get('Content-Length') or 0)
                body = json.loads(self.rfile.read(size)) if size else None
                with owner.mu:
                    day = owner.tick()
                    key = (method, self.path, day)
                    count = owner.seen[key] = owner.seen.get(key, 0)+1
                    kind = owner.fault and owner.fault(method, self.path, day, count)
                try:
                    if kind:
                        self.broken(kind, lambda: owner.answer(method, self.path, body))
                    else:
                        self.reply(*owner.answer(method, self.path, body))
                except OSError:
                    pass

            def do_GET(self):
                self.handle_request_('GET')

            def do_POST(self):
                self.handle_request_('POST')

        class Quiet(ThreadingHTTPServer):
            daemon_threads = True

            def handle_error(self, request, client_address):
                pass

        self.http = Quiet(('127.0.0.1', 0), Handler)
        threading.Thread(target=self.http.serve_forever, daemon=True).start()
        self.url = f'http://127.0.0.1:{self.http.server_port}'

    def tick(self):
        """Current day, -1 before the start and -2 after the end."""
        now, days = time.time(), len(self.cfg['daySteps'])
        if now < self.start:
            return -1
        if self.game is None:
            self.game = Match(Game.from_config(self.cfg), [self.kinds])
        while self.game.day < days and now >= self.start+SECONDS*(self.game.day+1):
            self.applied.append(self.plan)
            self.game.advance([self.plan])
            self.plan = None
        return self.game.day if self.game.day < days else -2

    def answer(self, method, path, body):
        with self.mu:
            day = self.tick()
            if path == '/setting':
                return 200, dict(self.cfg, startsAt=int(self.start+self.skew) if day != -1 else 0)
            if path == '/agent':
                if day != -1:
                    return 403, dict(message='selection closed')
                self.kinds = body
                return 200, None
            if day < 0:
                return 403, dict(message='match has ended' if day == -2 else 'match has not started')
            if method == 'GET':
                return 200, dict(self.game.obs(), endsAt=self.start+SECONDS*(day+1)+self.skew)
            self.posts.append((day, body))
            self.plan, self.revision = body, self.revision+1
            return 200, dict(revision=self.revision)

    def finish(self):
        while True:
            with self.mu:
                if self.tick() == -2:
                    break
            time.sleep(.05)
        self.http.shutdown()
        self.http.server_close()
        return list(self.game.score())


def match(fault=None, child='ok', timeout=4., selection=1.6, resume=None, **kw):
    server = Server(fault, **kw)
    tmp = Path(tempfile.mkdtemp(prefix='orbit-faults-'))
    script = tmp/'child.py'
    script.write_text(CHILD)
    out = tmp/'match'
    cmd = [sys.executable, '-B', str(script), child, str(tmp/'mark')]
    api = MatchAPI(server.url, 'key', interval=.01)
    report = play(api, cmd, out, 1, 0, selection=selection, timeout=timeout)
    score = server.finish()
    assert json.loads((out/'replay.json').read_text()) == report
    log = tmp/'mark.log'
    asked = [json.loads(x) for x in log.read_text().splitlines()] if log.exists() else []
    return server, report, score, asked


def only(method, path, day, kind, times=1):
    return lambda m, p, d, n: kind if (m, p, d) == (method, path, day) and n <= times else None


def full(result, moves=3):
    """The match was played to the end, and the client knows its real score."""
    server, report, score, asked = result
    assert [d['day'] for d in report['days']] == list(range(len(server.cfg['daySteps']))), report['days']
    assert report['days'][-1]['score'] == score, (report['days'][-1]['score'], score)
    assert sum(p is not None and p[0] != [-2] for p in server.applied) == moves, server.applied
    return server, report, score, asked


def test_clean():
    server, *_ = full(match(delay=1.2))
    assert server.kinds == [0, 1]


def test_select_slow(): assert full(match(only('POST', '/agent', -1, 'slow'), delay=2.5, selection=3.))[0].kinds == [0, 1]
def test_select_drop(): assert full(match(only('POST', '/agent', -1, 'drop'), delay=1.2))[0].kinds == [0, 1]
def test_get_500(): full(match(only('GET', '/', 1, '500')))
def test_get_drop(): full(match(only('GET', '/', 1, 'drop')))
def test_get_cut(): full(match(only('GET', '/', 1, 'cut')))
def test_get_garbage(): full(match(only('GET', '/', 1, 'garbage')))
def test_setting_500(): full(match(only('GET', '/setting', -1, '500'), delay=1.2))
def test_post_status(): full(match(only('POST', '/', 1, 'status')))
def test_post_drop(): full(match(only('POST', '/', 1, 'drop')))
def test_post_500(): full(match(only('POST', '/', 1, '500')))


def test_post_reply_lost():
    """Every reply of day 1 is lost although the plan counts. The next morning shows it."""
    *_, asked = full(match(only('POST', '/', 1, 'lost', 10**9)))
    assert asked[-1][0] == 2 and asked[-1][3] is True, asked


def test_post_never_arrives():
    *_, asked = full(match(only('POST', '/', 1, 'drop', 10**9)), moves=2)
    assert asked[-1][0] == 2 and asked[-1][3] is False, asked


def test_child_leaves(): full(match(child='leave'))
def test_child_crash(): full(match(child='crash'))
def test_child_reject(): full(match(child='reject'))


def test_day_missed():
    """No request of day 1 gets through. Days 0 and 2 still count."""
    _, report, *_ = full(match(lambda m, p, d, n: 'drop' if d == 1 else None), moves=2)
    assert report['days'][1]['planner'] == 'missed'


def test_late_start(): full(match(delay=3.5, timeout=1.))
def test_server_ahead():
    """Trusting endsAt as local time would let the solver think past the real end of the day."""
    *_, asked = full(match(skew=2., delay=1.2))
    assert all(a[4] < SECONDS*1000 for a in asked), asked
def test_server_behind(): full(match(skew=-2.))
def test_large_brands(): full(match(brands=(70, 900)))


def test_resume():
    """The client dies after day 0 and a second one takes over with --resume."""
    server = Server(days=4)
    tmp = Path(tempfile.mkdtemp(prefix='orbit-faults-'))
    (tmp/'child.py').write_text(CHILD)
    cmd = [sys.executable, '-B', str(tmp/'child.py'), 'ok', str(tmp/'mark')]

    class Dies(MatchAPI):
        def wait(self, day=None, timeout=10):
            if day == 1:
                raise KeyboardInterrupt
            return super().wait(day, timeout)

    try:
        play(Dies(server.url, 'key', interval=.01), cmd, tmp/'match', 1, 0, selection=1.6, timeout=4)
        raise AssertionError('first client should have died')
    except KeyboardInterrupt:
        pass
    report = play(MatchAPI(server.url, 'key', interval=.01), cmd, tmp/'match', 1, 0, selection=1.6, timeout=4, resume=True)
    asked = [json.loads(x) for x in (tmp/'mark.log').read_text().splitlines()]
    full((server, report, server.finish(), asked), moves=4)
    assert asked[1][0] == 1 and asked[1][1] and asked[1][2] > 0, asked


def main():
    tests = {k: f for k, f in globals().items() if k.startswith('test_') and inspect.isfunction(f)}
    names = sys.argv[1:] or list(tests)

    def run(name):
        try:
            tests[name]()
        except BaseException as e:
            return f'{type(e).__name__}: {str(e)[:220]}'

    # Matches mostly sleep, so they overlap without loading the machine.
    with ThreadPoolExecutor(8) as pool:
        results = dict(zip(names, pool.map(run, names)))
    for name, error in results.items():
        print('FAIL' if error else 'ok  ', name, error or '')
    if any(results.values()):
        sys.exit(1)
    print('live faults OK', len(results))


if __name__ == '__main__':
    main()
