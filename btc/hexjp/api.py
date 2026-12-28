"""Procon 37 match server API (GET /setting, POST /agent, GET /, POST /).

The server keeps the last valid submission of a day, so repeating the same POST is safe.
"""
from __future__ import annotations

from email.utils import parsedate_to_datetime
from http.client import HTTPException
import json
import time
from urllib.error import HTTPError
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener

# URLError, timeouts and HTTPError are OSErrors. Broken JSON is a ValueError.
FAILURES = (OSError, HTTPException, ValueError)


class MatchEnded(RuntimeError):
    pass


class _NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def temporary(exc: Exception) -> bool:
    """Whether the same request may succeed a moment later. 403 depends on the caller."""
    return not isinstance(exc, HTTPError) or exc.code >= 500 or exc.code in (408, 429)


class MatchAPI:
    def __init__(self, url: str, token: str, interval: float = 0.21):
        self.url, self.token, self.interval = url.rstrip("/"), token, interval
        self.last = 0.0
        self.early, self.late = float("-inf"), float("inf")
        self.opener = build_opener(ProxyHandler({}), _NoRedirect())

    @property
    def skew(self) -> float:
        """Server clock minus ours, in seconds. The Date header has whole seconds, so each answer
        gives an interval. Zero unless every answer rules it out, then the closest consistent value."""
        if self.early > self.late:      # inconsistent, e.g. our clock was stepped
            return 0.0
        return min(max(0.0, self.early), self.late)

    def _observe(self, headers, sent: float) -> None:
        try:
            date = parsedate_to_datetime(headers["Date"]).timestamp()
        except (TypeError, ValueError, OverflowError):
            return
        early, late = date-time.time(), date+1-sent
        if early > self.late or late < self.early:
            self.early, self.late = early, late
        else:
            self.early, self.late = max(self.early, early), min(self.late, late)

    def request(self, path: str, body=None, timeout: float = 1.0):
        wait = self.last + self.interval - time.monotonic()
        if wait > 0:
            time.sleep(wait)
        self.last = time.monotonic()
        req = Request(self.url + path, data=None if body is None else json.dumps(body).encode(),
                      headers={"Procon-Token": self.token, "Content-Type": "application/json"})
        sent = time.time()
        with self.opener.open(req, timeout=timeout) as resp:
            self._observe(resp.headers, sent)
            raw = resp.read()
        return json.loads(raw) if raw.strip() else None

    def select(self, kinds: list[int], timeout: float = 1.0) -> None:
        self.request("/agent", kinds, timeout)

    def submit(self, actions: list[list[int]], timeout: float = 1.0) -> int:
        obj = self.request("/", actions, timeout)
        if not isinstance(obj, dict) or type(obj.get("revision")) is not int:
            raise ValueError("answer without an integer revision")
        return obj["revision"]

    def peek(self) -> dict | None:
        """The current morning, or None when the match has not started."""
        try:
            obj = self.request("/")
        except HTTPError as exc:
            if exc.code != 403:
                raise
            if b"match has ended" in exc.read():
                raise MatchEnded("match ended") from exc
            return None
        if not isinstance(obj, dict) or not {"day", "endsAt", "agents", "traffics"} <= obj.keys():
            raise ValueError("incomplete state")
        return obj

    def wait(self, day: int | None = None, timeout: float = 10) -> dict:
        """GET /setting (day None), or the first state of `day` or later. Polls through temporary failures."""
        end = time.monotonic() + timeout
        error = None
        while time.monotonic() < end:
            try:
                if day is None:
                    obj = self.request("/setting")
                    if isinstance(obj, dict) and "map" in obj:
                        return obj
                    raise ValueError("incomplete setting")
                obj = self.peek()
                if obj is not None and obj["day"] >= day:
                    return obj
                error = None
            except FAILURES as exc:
                if not temporary(exc) and getattr(exc, "code", None) != 403:
                    raise
                error = exc
            time.sleep(.04)
        raise TimeoutError(f"waiting for {'setting' if day is None else f'day {day}'}") from error
