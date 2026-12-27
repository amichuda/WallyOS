# Start here for the next Vector work session

**First task: identify the installed Wire-Pod and preserve existing changes.** The user confirmed that the dashboard they use is Wire-Pod on TCP 8080. They recall earlier customization through a local session. We have no verified inventory of that installation. Inspect it read-only before proposing edits. Return findings in the private chat. Keep the live service and robot running as found.

## Establish the right baseline

Work in the [WallyOS fork](https://github.com/amichuda/WallyOS). This repository contains robot firmware. The Linux companion server has a separate codebase. Check the live branch tips and PRs again before starting work.

| Reference | What it contains |
| --- | --- |
| `main` at `6bb1568` | Original fork baseline. The project changes below are on development branches. |
| [Privacy changes](https://github.com/amichuda/WallyOS/commit/0f79c9325d20bac0fd10ac63aec5e22b07104226) | Reduced outbound activity, endpoint restrictions and host checks. See [limits and test commands](local-privacy.md). |
| [PR #1](https://github.com/amichuda/WallyOS/pull/1) merged into `dev/local-privacy` at `40729ea` | [Opt-in local greetings](social-listening.md). Short front-facing sounds plus a recent face can trigger a reply. No word recognition or identity check. Normal wake commands take priority. |
| [PR #2](https://github.com/amichuda/WallyOS/pull/2) on `dev/social-diagnostics` | Draft against `dev/local-privacy`. The [monitor prototype](social-diagnostics.md) and [roadmap](companion-roadmap.md) landed at `db4fe15`. Keep this PR open while reconciling the dashboard design. |

No build, flash, enrollment, device pairing or production deployment was performed in the cloud work recorded here. An earlier Vector Play simulator used port 8765. It does not establish what runs on the server. The standalone diagnostics viewer on 18081 is a development reference. The preferred destination is the **existing Wire-Pod UI**.

## Connect only to the designated companion host

1. Use a new task in the published, private Tailscale-enabled cloud environment. Confirm the user-designated Linux host through its supplied MagicDNS name or tailnet IPv4 address. If it is missing, ask privately for that one identifier. Do not enumerate the tailnet. Keep access limited to this host and the required services, normally TCP 8080 and 22.
2. Check [Codex Cloud private networking](https://learn.chatgpt.com/docs/environments/cloud-environments#private-networking-vpn). At handoff, TCP clients including SSH require HTTP CONNECT via `proxy:8088`. Preserve hostnames for proxy-side DNS. Use the configured VPN path. A local tunnel or alias from a previous laptop session may be absent.
3. Start with a single read of the known dashboard root. Inspect the response status and static version or navigation labels. Avoid following redirects off the designated host. Do not invoke setup, control, camera, audio, activation or update endpoints.
4. SSH requires its own approved authentication and verified server identity. Use an existing least-privilege account with host verification. If unavailable, continue with the dashboard and repository evidence. Report whether the missing piece is routing, host verification or login. Never request credentials in chat, disable host checks, use a shared image key or expose a public port.

The VPN is for administration of the companion. Leave Vector's local service address unchanged. The firmware privacy profile currently accepts `escapepod.local` or private LAN IPv4 addresses and excludes tailnet addresses. SSH to the companion does not imply SSH to the robot.

## Read-only inventory

- Identify the Wire-Pod distribution, version, installation method, service state and active web root. Check whether it is a source checkout, a packaged binary or a container. Distinguish deployed assets from a dormant checkout. Report confidence and unknowns.
- If there is an active checkout, inspect the branch, revision, changed filenames and existing custom dashboard assets. Preserve uncommitted work. Avoid credential-bearing Git URLs, process arguments, full environment dumps, logs, raw configuration, session certificates and user data. Do not fetch, reset, install, restart or write on the host during discovery.
- Check server resource headroom and the names of enabled speech, knowledge and vision backends using only non-sensitive status information. The companion is a low-memory Linux machine. Prior discussion mentioned a cloud provider. Confirm current settings without sending test audio or images. If status cannot establish the data path, mark it unknown.
- Compare the installed UI and backend to [the firmware interface](wirepod-interface.md). The WallyOS companion fork and stock Wire-Pod differ. Check for existing customizations, settings access controls, per-robot routing and support for Wally reports before choosing an integration point.

**Return a short private report** covering the installed version and evidence, existing changes to preserve, current privacy uncertainties, the smallest integration plan, isolated test strategy and rollback. Keep addresses, serials, household details, keys, tokens, media and logs out of this public repository. If the installation is unavailable, report exactly what was verified and what remains unknown.

## Integration decisions for later work

- Reuse one dashboard. Add greeting status, rejection reasons, cooldown and timing under the appropriate robot's page. Preserve the existing dashboard and its authentication. Keep missing or stale data distinct from zero. Make simulated data unmistakable.
- PR #2 reads a bounded, opt-in snapshot **from a robot running the modified firmware**. Its current SSH reader targets the robot, not the Linux server. A connection to Wire-Pod alone cannot supply those metrics. Before a flash, test the UI with synthetic fixtures. Evaluate an authenticated local transport separately. Never expose a robot shell or credentials in browser code.
- Keep the greeting and diagnostics opt-ins separate. Preserve mute, revocation, cleanup and a maximum of eight recent decisions. No raw audio, photos, face identities or transcripts in telemetry. The software playback signal excludes physical speaker delay. Existing Wire-Pod voice features require their own privacy review.
- Develop against a separate instance with disposable configuration, isolated networking, no live pairing or production credentials and no conflict with 8080. The existing [smoke test](../tests/privacy/wirepod_smoke.py) uses 18080 in a private namespace. It tests a pinned reference build, not the installed version. Adapt staging to the actual version. Do not relax isolation if a prerequisite is missing.
- Use focused development branches and draft PRs. After each implementation phase, run independent integration and privacy reviews, fix findings and retest. Keep merges, deployments and flashing separate from review.

## Verification and remaining work

On the diagnostics branch, run these host checks from the repository root. They require Python 3, a C++14 compiler and Node.js. See [local privacy](local-privacy.md) for the separate updater executable, Go tests and companion smoke test.

```sh
python3 tests/social/test_local.py
python3 tests/social/test_dashboard.py
node tests/social/test_dashboard_ui.js
```

Six privacy checks with the host updater, three greeting checks, five diagnostics checks and a minimal-DOM script test passed. Independent source reviewers rechecked their fixes. No full firmware build, browser layout check, real SSH transport, hardware timings or network capture was verified. Go and isolated companion checks still need a suitable host.

**Open security item.** GitGuardian reported a generic high-entropy match on `0f79c93`. The exact flagged line is unknown. Some candidate strings were inherited configuration or public hashes. Obtain the incident path and line privately, without the value. Establish provenance and exposure before disposition. If a real credential was exposed, have its owner revoke or rotate it. Keep the incident open until verified.

**Proposed sequence.** After reconciliation, prototype adult-initiated, parent-confirmed enrollment from intermittent good glances. Discard ambiguous or incomplete sessions and test deletion. Then prototype stationary recognition with a happy sound and head tracking. The proposed first image keeps these capabilities independently disabled by default. Resolve the scanner finding, build and verify the image, check hardware compatibility and recovery, and prepare an isolated baseline before asking for a flash decision. Do not flash in the discovery task.

Start physical testing with an adult. Verify mute, offline behavior, false greetings, latency, network destinations and loss of the local speech backend. Defer wheel-following until recognition and stop conditions are validated. Stuffed-animal games and adaptive play follow later. See the [phase plan](companion-roadmap.md).
