"""Offline diagnostics tests using a temporary snapshot and loopback only."""
import http.client
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/social_dashboard"))
sys.dont_write_bytecode = True
import serve

SAMPLE = dict(v=1, seq=1, state="armed", remaining=0, requested=1, played=1,
              blocked=0, events=[["played", 480, 625]])


class DashboardTests(unittest.TestCase):
    def test_firmware_to_viewer(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "trace"
            subprocess.run([os.environ.get("CXX", "g++"), "-std=c++14", "-Wall", "-Wextra",
                            "-Werror", "-I", ROOT, Path(__file__).with_name("test_diagnostics.cpp"),
                            "-o", binary], check=True)
            result = subprocess.check_output([binary], cwd=tmp, timeout=5)
        first, full, fresh = map(serve.validate, result.splitlines())
        self.assertEqual(first["events"], [["unconfirmed", 470, 0], ["played", 520, 640], ["direction", 0, 0]])
        self.assertEqual((first["played"], first["requested"]), (1, 2))
        self.assertEqual(full["events"], [["short", 0, 0]] * 8)
        self.assertEqual(full["blocked"], 13)
        self.assertEqual(fresh["events"], [])
        self.assertEqual(fresh["requested"], 0)

    def test_revocation_before_transport(self):
        with tempfile.TemporaryDirectory() as tmp:
            flag = Path(tmp) / "consent"
            (Path(tmp) / "snapshot").write_bytes(b"private\n")
            command = serve.READ.replace("/tmp/wally-social.json", "snapshot").replace(
                "/data/data/com.anki.victor/persistent/wally/social_diagnostics", "consent"
            ).replace("sleep 1", "break")
            def read():
                return subprocess.check_output(["sh", "-c", command], cwd=tmp, timeout=2)
            self.assertEqual(read(), b"off\n")
            for value in (b"", b"0", b"1\n", b"1\x00", b"01", b"1"):
                flag.write_bytes(value)
                self.assertEqual(read(), b"private\n" if value == b"1" else b"off\n")
            flag.rename(flag.with_name("target"))
            flag.symlink_to("target")
            self.assertEqual(read(), b"off\n")
            flag.unlink()
            self.assertEqual(read(), b"off\n")

    def test_schema(self):
        for change in ({"v": True}, {"name": "unexpected"}, {"events": [["audio", 0, 0]]},
                       {"events": [["played", 540, 440]]}, {"events": [["short", 0, 0]] * 9},
                       {"state": "<html>"}, {"state": []}, {"seq": -1}):
            self.assertIsNone(serve.validate(json.dumps({**SAMPLE, **change})))
        for value in [b"bad", b"x" * 1025, b"null", b"\xff"]:
            self.assertIsNone(serve.validate(value))

    def test_heartbeat(self):
        feed = serve.Feed()
        def update(seq):
            feed.update(json.dumps(dict(SAMPLE, seq=seq)).encode())
        with patch.object(serve.time, "monotonic", return_value=10) as clock:
            update(1)
            update(1)
            self.assertEqual(feed.get()["status"], "waiting")
            update(2)
            self.assertEqual(feed.get()["played"], 1)
            clock.return_value = 14
            update(2)
            self.assertEqual(feed.get()["status"], "stale_feed")
            update(3)
            update(4)
            feed.update(b"off")
            self.assertEqual(feed.get(), {"status": "off"})
            feed.read(io.BytesIO())
            self.assertEqual(feed.get(), {"status": "offline"})

    def test_loopback(self):
        with serve.ThreadingHTTPServer(("127.0.0.1", 0), serve.Handler) as server:
            server.feed = serve.Feed()
            server.feed.update(json.dumps(SAMPLE).encode())
            server.feed.update(json.dumps(dict(SAMPLE, seq=2)).encode())
            threading.Thread(target=server.serve_forever, daemon=True).start()
            try:
                def get(path, **headers):
                    conn = http.client.HTTPConnection(*server.server_address, timeout=2)
                    conn.request("GET", path, headers=headers)
                    res = conn.getresponse()
                    data = res.read()
                    conn.close()
                    return res, data
                headers = {"X-Wally-View": "1"}
                self.assertEqual(get("/")[1], serve.PAGE)
                self.assertEqual(get("/state")[0].status, 404)
                self.assertEqual(get("/state", **headers, Host="example.test")[0].status, 403)
                self.assertEqual(get("/state", **headers, Origin="https://example.test")[0].status, 403)
                res, body = get("/state", **headers)
                self.assertEqual(res.getheader("Cache-Control"), "no-store")
                self.assertEqual(json.loads(body)["events"], SAMPLE["events"])
            finally:
                server.shutdown()


if __name__ == "__main__":
    unittest.main(verbosity=2)
