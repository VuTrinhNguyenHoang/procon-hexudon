"""Procon 37 match server API (GET /setting, POST /agent, GET /, POST /). A POST is never retried."""
from __future__ import annotations

import json
import time
from urllib.error import HTTPError
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener


class _NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


class MatchAPI:
    def __init__(self, url: str, token: str, interval: float = 0.21):
        self.url, self.token, self.interval = url.rstrip("/"), token, interval
        self.last = 0.0
        self.opener = build_opener(ProxyHandler({}), _NoRedirect())

    def request(self, path: str, body=None, timeout: float = 1.0):
        wait = self.last + self.interval - time.monotonic()
        if wait > 0:
            time.sleep(wait)
        self.last = time.monotonic()
        req = Request(self.url + path, data=None if body is None else json.dumps(body).encode(),
                      headers={"Procon-Token": self.token, "Content-Type": "application/json"})
        with self.opener.open(req, timeout=timeout) as resp:
            raw = resp.read()
        return json.loads(raw) if raw.strip() else None

    def select(self, kinds: list[int]) -> None:
        self.request("/agent", kinds)

    def submit(self, actions: list[list[int]]) -> int:
        obj = self.request("/", actions)
        if not isinstance(obj, dict) or type(obj.get("revision")) is not int:
            raise ValueError("answer without an integer revision")
        return obj["revision"]

    def wait(self, day: int | None = None, timeout: float = 10) -> dict:
        """GET /setting (day None) or the state of `day`, polling until it is available."""
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            try:
                obj = self.request("/setting" if day is None else "/")
                if day is None or obj["day"] == day:
                    return obj
                if obj["day"] > day:
                    raise RuntimeError(f"missed day {day}")
            except HTTPError as exc:
                if exc.code != 403:
                    raise
                if b"match has ended" in exc.read():
                    raise RuntimeError("match ended") from exc
            except OSError:
                pass
            time.sleep(.04)
        raise TimeoutError(f"waiting for {'setting' if day is None else f'day {day}'}")
