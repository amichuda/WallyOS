"""Read-only, loopback-only viewer for the opt-in Vector greeting diagnostics."""
import argparse
import json
import re
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PAGE = Path(__file__).with_name("index.html").read_bytes()
STATES = set("disabled muted unavailable cooldown asleep moving command no_face stale ready burst pause "
             "armed settling replying".split())
KINDS = set("pending played unconfirmed short long direction echo noise expired gap".split())
KINDS.update("no_face asleep moving command unavailable cooldown muted disabled".split())
# A single SSH channel. No interpolated shell arguments or writes on the robot.
READ = """f=/tmp/wally-social.json
flag=/data/data/com.anki.victor/persistent/wally/social_diagnostics
while :; do
  if [ -f "$flag" ] && [ ! -L "$flag" ] && [ "$(wc -c < "$flag")" -eq 1 ] &&
     [ "$(head -c 1 "$flag")" = 1 ] &&
     [ -f "$f" ] && [ ! -L "$f" ] && [ -r "$f" ]; then
    head -c 1024 "$f"
  else
    echo off
  fi
  sleep 1
done"""


def validate(line):
    """Return only the bounded numeric schema. Never proxy arbitrary SSH output."""
    def integer(n, limit=4294967295):
        return type(n) is int and 0 <= n <= limit
    try:
        if len(line) > 1024:
            return None
        data = json.loads(line)
        if type(data) is not dict or set(data) != {
                "v", "seq", "state", "remaining", "requested", "played", "blocked", "events"}:
            return None
        if any(not integer(data[k]) for k in ("v", "seq", "remaining", "requested", "played", "blocked")):
            return None
        if data["v"] != 1 or data["state"] not in STATES or data["played"] > data["requested"]:
            return None
        if type(data["events"]) is not list or len(data["events"]) > 8:
            return None
        for event in data["events"]:
            if type(event) is not list or len(event) != 3 or event[0] not in KINDS:
                return None
            kind, decision, playback = event
            if not integer(decision, 2000) or not integer(playback, 7000):
                return None
            if kind in ("pending", "played", "unconfirmed"):
                if decision < 1 or (playback < decision if kind == "played" else playback != 0):
                    return None
            elif decision or playback:
                return None
        return data
    except (ValueError, TypeError, RecursionError):
        return None


class Feed:
    def __init__(self):
        self.lock = threading.Lock()
        self.value = None
        self.last_change = 0
        self.last_seq = None
        self.status = "connecting"

    def update(self, line):
        data = validate(line)
        with self.lock:
            if data is None:
                self.value = self.last_seq = None
                self.status = "off" if line.strip() == b"off" else "invalid"
                return
            if self.last_seq == data["seq"]:
                return
            # Require a heartbeat change before displaying even the first sample.
            if self.last_seq is not None:
                self.value = data
                self.last_change = time.monotonic()
            self.last_seq = data["seq"]
            self.status = "waiting"

    def get(self):
        with self.lock:
            if self.value is not None:
                if time.monotonic() - self.last_change <= 3:
                    return self.value
                self.value = self.last_seq = None
                self.status = "stale_feed"
            return {"status": self.status}

    def read(self, stream):
        while True:
            line = stream.readline(1025)
            if not line or len(line) > 1024:
                with self.lock:
                    self.value = self.last_seq = None
                    self.status = "offline"
                return
            self.update(line)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        host = "127.0.0.1:%d" % self.server.server_port
        if self.headers.get("Host") != host or self.headers.get("Origin", "http://" + host) != "http://" + host:
            return self.send_error(403)
        if self.path == "/":
            body, mime = PAGE, "text/html"
        elif self.path == "/state" and self.headers.get("X-Wally-View") == "1":
            body, mime = json.dumps(self.server.feed.get()).encode(), "application/json"
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header("Content-Type", mime + "; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Content-Security-Policy", "default-src 'none'; style-src 'unsafe-inline'; "
                         "script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'")
        self.end_headers()
        self.wfile.write(body)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ssh", required=True, help="Existing trusted OpenSSH host alias")
    parser.add_argument("--port", type=int, default=18081)
    args = parser.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,126}", args.ssh) or not 1 <= args.port <= 65535:
        parser.error("Expected a host alias and a valid port.")
    cmd = ["ssh", "-T", "-a", "-x", "-oBatchMode=yes", "-oClearAllForwardings=yes",
           "-oStrictHostKeyChecking=yes", "-oConnectTimeout=6", "-oServerAliveInterval=5",
           "-oServerAliveCountMax=2", args.ssh, READ]
    with ThreadingHTTPServer(("127.0.0.1", args.port), Handler) as server:
        server.feed = Feed()
        with subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE) as proc:
            threading.Thread(target=server.feed.read, args=(proc.stdout,), daemon=True).start()
            print("Open http://127.0.0.1:%d/  •  Ctrl+C to stop" % args.port, flush=True)
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                proc.terminate()
                try:
                    proc.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    proc.kill()


if __name__ == "__main__":
    main()
