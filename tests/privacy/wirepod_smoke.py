"""Ephemeral Linux dashboard test. Never pass this script a live data directory."""
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request

COMMIT = "d9b1f3afea4a94ce6e040b17001a5c79d7073adf"
REPO = "https://github.com/bornaradusin/wire-pod"
HASHES = {
    "x86_64": ("amd64", "784b193d9c293843a282b312dcecb63c118a1cba679e65e256519f05348de268"),
    "aarch64": ("arm64", "cacae7b7cbe94c6007d5111fb030abd80b1b72a83278965e448767164bd12666"),
}


def probe():
    # Only called in the private network namespace.
    import socket
    if {name for _, name in socket.if_nameindex()} != {"lo"}:
        raise RuntimeError("Refusing to start with a non-loopback interface")
    env = dict(PATH="/usr/bin:/bin", HOME="/tmp", WEBSERVER_PORT="18080",
               DISABLE_MDNS="true", JDOCS_PINGER_ENABLED="false", NO8084="true",
               STT_SERVICE="whisper", WHISPER_URL="http://127.0.0.1:1/disabled",
               KNOWLEDGE_ENABLED="false", WEATHERAPI_ENABLED="false")
    http = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    def read(path):
        with http.open("http://127.0.0.1:18080" + path, timeout=1) as response:
            return response.read()
    with subprocess.Popen(["./chipper-whisper"], env=env) as process:
        try:
            for _ in range(100):
                if process.poll() is not None:
                    raise RuntimeError("Wire-Pod stopped before the dashboard was ready")
                try:
                    config = json.loads(read("/api/get_config"))
                    break
                except OSError:
                    time.sleep(0.1)
            else:
                raise RuntimeError("Dashboard did not start")
            if config["knowledge"]["enable"] or config["weather"]["enable"] or config["pastinitialsetup"]:
                raise RuntimeError("Expected a clean, unpaired instance")
            if config["STT"]["provider"] != "whisper" or b"<html" not in read("/").lower():
                raise RuntimeError("Unexpected speech provider or dashboard page")
            print("PASS: isolated dashboard and configuration on port 18080")
        finally:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()


def run():
    if sys.platform != "linux" or os.geteuid() == 0:
        raise SystemExit("Use an unprivileged Linux account")
    for cmd in ("git", "bwrap"):
        if not shutil.which(cmd):
            raise SystemExit("Missing " + cmd + ". No unisolated fallback.")
    if platform.machine() not in HASHES:
        raise SystemExit("The companion release requires 64-bit x86 or ARM")
    arch, digest = HASHES[platform.machine()]
    sandbox = ["bwrap", "--unshare-all", "--die-with-parent", "--new-session",
               "--clearenv", "--setenv", "PATH", "/usr/bin:/bin",
               "--ro-bind", "/usr", "/usr", "--proc", "/proc", "--dev", "/dev",
               "--tmpfs", "/tmp", "--dir", "/run", "--dir", "/etc"]
    for path in ("/bin", "/lib", "/lib64", "/etc/ld.so.cache"):
        if Path(path).exists():
            sandbox.extend(["--ro-bind", path, path])
    check = subprocess.run(sandbox + ["/usr/bin/python3", "-I", "-c", "import socket, ssl"])
    if check.returncode:
        raise SystemExit("Sandbox preflight failed. No downloads or Wire-Pod startup.")
    with tempfile.TemporaryDirectory(prefix="wirepod-smoke-") as tmp:
        root = Path(tmp)
        checkout = root / "src"
        subprocess.run(["git", "clone", "--quiet", "--depth=1", "--branch", "v1.2.8",
                        "--no-checkout", REPO + ".git", checkout], check=True)
        git = ["git", "-C", str(checkout)]
        if subprocess.check_output(git + ["rev-parse", "HEAD"], text=True).strip() != COMMIT:
            raise RuntimeError("Release tag moved")
        subprocess.run(git + ["checkout", COMMIT, "--", "chipper/webroot",
                              "chipper/intent-data", "chipper/weather-map.json"], check=True)
        work = checkout / "chipper"
        for folder in ("jdocs", "session-certs"):
            (work / folder).mkdir()
        binary = work / "chipper-whisper"
        url = REPO + "/releases/download/v1.2.8/chipper-whisper-linux-" + arch
        sha = hashlib.sha256()
        with urllib.request.urlopen(url, timeout=60) as response, binary.open("xb") as out:
            while True:
                block = response.read(1024 * 512)
                if not block:
                    break
                sha.update(block)
                out.write(block)
        if sha.hexdigest() != digest:
            raise RuntimeError("Unexpected release digest")
        binary.chmod(0o700)
        dest = "/run/test/wire-pod/chipper"
        # Only the throwaway working tree is writable. Never mount host home or /run.
        subprocess.run(sandbox + ["--bind", str(work), dest, "--chdir", dest,
                                  "--ro-bind", str(Path(__file__).resolve()), "/probe.py",
                                  "/usr/bin/python3", "-I", "/probe.py", "--isolated"],
                       check=True, timeout=30)


if __name__ == "__main__":
    if sys.argv[1:] == ["--isolated"] and os.getcwd() == "/run/test/wire-pod/chipper":
        probe()
    elif not sys.argv[1:]:
        run()
    else:
        raise SystemExit("No arguments expected")
