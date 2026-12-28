"""Optional second machine: extra HEXA4U workers for the horizon beam over the LAN.

The second machine runs `python3 -m hexjp worker --key KEY`; the main machine passes --remote http://IP:PORT,
--remote-key KEY and --remote-workers N. A failed remote run only loses that candidate.
"""
from __future__ import annotations

import hmac
import http.client
import json
import os
import subprocess
import threading
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from . import engines

KILL_AFTER = 0.5
MAX_BODY = 32 << 20


class Link:
    """One keep-alive connection to a worker server."""

    def __init__(self, url: str, key: str):
        u = urllib.parse.urlsplit(url if "://" in url else "http://" + url)
        self.host, self.port, self.key = u.hostname or "", u.port or 8765, key
        self.conn: http.client.HTTPConnection | None = None

    def call(self, path: str, body: dict | None, timeout: float) -> dict:
        data = None if body is None else json.dumps(body, separators=(",", ":")).encode()
        for attempt in (0, 1):
            if self.conn is None:
                self.conn = http.client.HTTPConnection(self.host, self.port, timeout=timeout)
            elif self.conn.sock is not None:
                self.conn.sock.settimeout(timeout)
            try:
                self.conn.request("GET" if body is None else "POST", path, body=data,
                                  headers={"X-Hex-Key": self.key, "Content-Type": "application/json"})
                resp = self.conn.getresponse()
                raw = resp.read()
                if resp.status != 200:
                    raise RuntimeError(f"worker HTTP {resp.status}")
                return json.loads(raw)
            except (http.client.RemoteDisconnected, BrokenPipeError, ConnectionResetError):
                self.close()
                if attempt:
                    raise
            except Exception:
                self.close()
                raise
        raise RuntimeError("unreachable")

    def close(self) -> None:
        if self.conn is not None:
            self.conn.close()
        self.conn = None


class Workers:
    """`local` subprocess slots, then `remote` slots on the worker server (one connection per thread)."""

    def __init__(self, local: int, url: str = "", key: str = "", remote: int = 0):
        self.local = max(1, local)
        self.url, self.key = url, key
        self.remote = remote if url else 0
        self.tls = threading.local()

    @property
    def n(self) -> int:
        return self.local + self.remote

    def run(self, slot: int, text: str, env: dict, seconds: float, n: int) -> dict:
        if slot < self.local:
            return engines.run(engines.HEXA4U, text, n, timeout=seconds + 1, env=env, strict=True)
        if getattr(self.tls, "link", None) is None:
            self.tls.link = Link(self.url, self.key)
        ans = self.tls.link.call("/hexa4u", {"input": text, "n": n, "seconds": round(seconds, 3), "env": env},
                                 seconds + 2.5)
        if not ans.get("ok"):
            raise RuntimeError("remote candidate failed")
        return ans["res"]


def serve(key: str, port: int, bind: str = "0.0.0.0") -> None:
    def hexa4u(job: dict) -> dict:
        try:
            env = {k: str(v) for k, v in (job.get("env") or {}).items() if str(k).startswith("HEXA4U_")}
            seconds = max(0.2, float(job.get("seconds") or 1.0))
            proc = subprocess.run([str(engines.HEXA4U)], input=str(job["input"]), capture_output=True, text=True,
                                  timeout=seconds + KILL_AFTER, env=dict(os.environ, **env))
            return {"ok": True, "res": engines.parse_output(proc.stdout, int(job["n"]))}
        except Exception as exc:
            return {"ok": False, "error": repr(exc)[:300]}

    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"
        disable_nagle_algorithm = True

        def log_message(self, *args):
            pass

        def send(self, code: int, obj: dict) -> None:
            raw = json.dumps(obj, separators=(",", ":")).encode()
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def authorized(self) -> bool:
            if hmac.compare_digest((self.headers.get("X-Hex-Key") or "").encode(), key.encode()):
                return True
            self.send(403, {"ok": False})
            return False

        def do_GET(self):
            if self.authorized():
                self.send(200, {"ok": True, "time": time.time()} if self.path == "/ping" else {"ok": False})

        def do_POST(self):
            if not self.authorized():
                return
            n = int(self.headers.get("Content-Length") or 0)
            if self.path != "/hexa4u" or not 0 < n <= MAX_BODY:
                return self.send(400, {"ok": False})
            try:
                job = json.loads(self.rfile.read(n))
            except ValueError:
                return self.send(400, {"ok": False})
            self.send(200, hexa4u(job))

    srv = ThreadingHTTPServer((bind, port), Handler)
    srv.daemon_threads = True
    print(f"worker on {bind}:{port}; Ctrl+C to stop", flush=True)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
