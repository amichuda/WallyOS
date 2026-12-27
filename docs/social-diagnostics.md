# Greeting monitor

This is a development tool. The dashboard is read-only. It cannot enable the microphone, change settings, enroll faces, move the robot or install firmware.

## Try it without a robot

Open [index.html](../tools/social_dashboard/index.html) from a local checkout in a browser. A file opened from disk automatically uses synthetic examples and makes no requests. The amber Demo badge stays visible. Choose a scenario or filter the recent decisions. Opening the source on GitHub only displays code.

## Live use after firmware validation

Use a trusted, single-user computer with Python 3.9+ and OpenSSH. Use an existing SSH alias for the robot that has a verified host key and a personal login key. The account must be able to read the engine's owner-only temporary file. Do not enable a shared administrator key or loosen the snapshot permissions. This tool requires no change to Wire-Pod.

1. Build and validate the engine and animation process together. Confirm the system uses volatile storage for `/tmp` on this build. Keep diagnostics off until needed.
2. On the test robot, create `/data/data/com.anki.victor/persistent/wally/social_diagnostics` containing exactly the single ASCII byte `1` with no newline. The separate [greeting setting](social-listening.md) is optional. Leaving greetings off should show “Greetings off”.
3. On the computer, substitute your existing host alias for `vector-test` below.

```sh
python3 tools/social_dashboard/serve.py --ssh vector-test
```

4. Open [the local viewer](http://127.0.0.1:18081/) on that computer. To use another port, add `--port 18082` and open the matching loopback address. The viewer waits for two distinct heartbeats. If the connection ends, stop the viewer and restart it after restoring SSH.
5. Remove the diagnostics flag on the robot when finished. Confirm the view clears, then stop the viewer with Ctrl+C. Stopping the viewer alone leaves the persistent robot flag unchanged.

## Reading the display

- **Current state** shows the latest reason the detector is waiting. It can change more quickly than the roughly one-second screen refresh. A missing flag, unreadable snapshot or behavior outside its active scope can all make the live feed unavailable.
- **Played** counts actions for which the speech system signaled playback. A request without that signal is marked unconfirmed. **Skipped** counts observed rejections, including interrupted candidates. Multiple interruptions within one engine tick can coalesce. Sounds while the detector is already blocked are not individually counted. Neither count measures recognition accuracy.
- **Decision** runs from the engine receiving the last qualifying sound peak until the behavior requests a reply. **Speech prep** runs from that request to the playback signal. Their sum excludes microphone delivery time and physical speaker delay. “Last reply” only looks at the eight most recent decisions.
- **Recent decisions** are newest first. A closed reply window means activation did not happen in time. Lighting, other behaviors and tread state can contribute. The monitor cannot identify the exact dispatcher condition, any words or a person.

## Privacy and failure cases

The flag survives restart. While enabled, the engine replaces `/tmp/wally-social.json` at most twice per second with counts, state, a heartbeat counter, cooldown and up to eight reason codes and durations. It stores no speech, images, text transcripts, identities, directions, levels or calendar timestamps. The codes can still reveal activity in the room. Counts reset when diagnostics turn off, the behavior leaves scope or the engine restarts. If the engine crashes the last snapshot can remain until cleanup or restart. The SSH reader checks consent on each poll. Revocation is subject to the polling interval.

An existing SSH session carries these readings to the viewer computer. The HTTP listener binds to IPv4 loopback only. Other local users and processes on that computer may still access it. Do not proxy or share this port. The viewer has no export, external assets or persistent history. If the heartbeat stops advancing the display hides old values after about three seconds plus polling time. Other firmware and Wire-Pod features retain their own separate logging and network policies.

## Checks

```sh
python3 tests/social/test_local.py
python3 tests/social/test_dashboard.py
node tests/social/test_dashboard_ui.js
```

The C++14 tests use synthetic samples. The server tests use temporary files, simulated SSH output and a local HTTP listener. Node exercises the page script with a minimal DOM. Check actual browser layout, CPU load, permissions, temporary storage, mute and consent revocation, SSH interruption, and playback timing on a supervised test rig before relying on the readings.
