"""Run from the repository root with python3 tests/privacy/test_local.py."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
BIN = ROOT / "platform/config/bin"


class LocalProfile(unittest.TestCase):
    def test_shell_syntax(self):
        for name in ("wally-services", "wally-update", "wally-event", "vic-init"):
            subprocess.run(["sh", "-n", BIN / (name + ".sh")], check=True)

    def test_no_automatic_telemetry_or_opt_out_reset(self):
        services = (BIN / "wally-services.sh").read_text()
        for s in ("robot_count", "workers.dev", "user-do-not-auto-update",
                  "/var/log/messages", "8085", "COUNT_URL", "nc ", "no_update_flag_cleared"):
            self.assertNotIn(s, services)
        self.assertIn("remote_log=off", services)
        self.assertIn("update=blocked:system", services)
        self.assertNotIn("systemctl", (BIN / "wally-update.sh").read_text())

    def test_local_reports(self):
        # Redirect the config path and replace network and device tools with fakes.
        with tempfile.TemporaryDirectory() as directory:
            tmp = Path(directory)
            cfg = tmp / "server_config.json"
            script = (BIN / "wally-event.sh").read_text()
            script = script.replace("/data/data/server_config.json", str(cfg))
            script = script.replace("/bin/emr-cat", "fake-esn")
            for name, cmd in (("curl", 'printf "%s\\n" "$@"'), ("fake-esn", "echo TEST")):
                exe = tmp / name
                exe.write_text("#!/bin/sh\n" + cmd + "\n")
                exe.chmod(0o700)
            def run(arg):
                return subprocess.run(["sh", "-c", script, "event", arg],
                                      env={"PATH": directory + ":/bin:/usr/bin"},
                                      text=True, check=True, capture_output=True).stdout.strip()
            for host in ("escapepod.local", "10.1.0.3", "172.16.255.1", "172.31.3.4", "192.168.1.2"):
                cfg.write_text(json.dumps({"chipper": host + ":443"}))
                self.assertEqual(run("--host"), host)
                self.assertIn("http://" + host + ":8080/api-sdk/wally_event?serial=TEST",
                              run("asleep=off"))
            for host in ("example.org", "10.1.1.1.example", "other.local", "172.32.0.1",
                         "192.168.01.1", "172.15.0.1", "10.256.0.0", "203.0.113.1",
                         "10.1.2.3@evil.local", "[::1]", "10.0.2", "10.0.2.3.4", ""):
                cfg.write_text(json.dumps({"chipper": host + ":443"}))
                self.assertEqual(run("--host"), "", host)
                self.assertEqual(run("asleep=off"), "", host)

    def test_cloud_defaults(self):
        cfg = json.loads((ROOT / "resources/development/config/server_config.json").read_text())
        for name in ("chipper", "jdocs", "tms"):
            self.assertEqual(cfg[name], "escapepod.local:443")
        self.assertEqual(cfg["check"], "escapepod.local/ok")
        self.assertIn("voice.WithSaveAudio(false)", (ROOT / "cloud/cloud/main.go").read_text())

    def test_update_metadata(self):
        engine = (ROOT / "platform/update-engine/update-engine.cpp").read_text()
        for s in ("ro.serialno", "emresn", "append_device_info_to_url", "construct_auto_update_url"):
            self.assertNotIn(s, engine)

    @unittest.skipUnless(os.getenv("PRIVACY_UPDATE_TEST_BIN"), "optional host build")
    def test_automatic_update_exits(self):
        if os.geteuid() == 0:
            self.skipTest("run the host executable as an unprivileged user")
        for args, env in (([], {}), (["auto"], {}), ([], {"UPDATE_ENGINE_URL": "auto"}),
                          ([], {"UPDATE_ENGINE_URL": ""})):
            res = subprocess.run([os.environ["PRIVACY_UPDATE_TEST_BIN"], *args],
                                 env={**env, "PATH": "/nonexistent"}, check=True,
                                 capture_output=True, text=True, timeout=3)
            self.assertIn("Automatic updates disabled", res.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
