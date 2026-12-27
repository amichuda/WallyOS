# Local privacy development branch

This branch starts with WallyOS 1.3.8. It is experimental. No release or robot installation is part of these tests. The upstream README describes the original firmware.

## Firmware changes

- Remove the robot-count job, remote system-log stream and first-run deletion of the previous update opt-out. Local diagnostics remain.
- End automatic checks before download or device metadata collection. Disable dashboard updates. Explicit manual installation URLs still work through the existing installer, without the updater appending device fields. Use trusted, locally staged images only. The base system can still invoke the timer.
- Use the local Escape Pod name for the development fallback. The robot's Go service accepts the same destination for speech, tokens and documents, with a matching connection check. It accepts escapepod.local or a private IPv4 address with a numeric port. Invalid settings can prevent startup. Custom names, IPv6 and tailnet addresses are outside this initial profile.
- Stop requesting retention of streamed speech. This does not control transcription or logging on the server.
- Limit background reports to the same two host formats. Wire-Pod still receives local settings, events and the device serial over HTTP port 8080. The dashboard port in the isolated test does not change these firmware paths.

## Remaining limits

A local server can still forward audio, text or pictures. A private address does not authenticate a host. Keep both devices on a restricted network. Verify the server uses only a trusted local speech backend, including during failures. Disable cloud commands, photo uploads, chat memory and transcript logging. The base image's root access, recovery path, OS services and actual network traffic need independent verification before use. This branch does not change when listening begins, enrollment or movement.

## Tests

Run the following from the repository root on a development computer as a normal user, with Python 3.9+, Go 1.23+, a C++14 compiler and libarchive development headers.

```sh
set -eu
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
c++ -std=c++14 -Wall -Wextra platform/update-engine/update-engine.cpp -larchive -o "$out/updater"
PRIVACY_UPDATE_TEST_BIN="$out/updater" python3 tests/privacy/test_local.py
(cd cloud && go test ./internal/config)
```

### Separate companion server test

On a Linux x86-64 or ARM64 test host with Git, system Python 3, Bubblewrap and unprivileged user namespaces, run the following without sudo.

```sh
python3 tests/privacy/wirepod_smoke.py
```

The preparation step contacts GitHub to obtain the companion v1.2.8 web files and release executable. It verifies the source revision and executable digest. The temporary instance then starts in a private network namespace. The probe reads the dashboard and fresh configuration on port 18080 inside that namespace, then shuts down and discards its files. No host port is published. No production credentials, paired robot, speech recognition or firmware are used. The script stops if isolation is unavailable. A pass verifies server startup only.

Before testing with a real robot, confirm build and recovery for that hardware, isolate the network and measure traffic through boot, idle, games, microphone mute, restart and a missing local speech service. Verify no unapproved outbound connections, including when the transcription service fails.
