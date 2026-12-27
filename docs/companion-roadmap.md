# Companion development roadmap

**[Start the next cloud session here](cloud-handoff.md)** to identify the existing Wire-Pod installation before integrating the dashboard.

These milestones describe development order. A merged branch does not imply a validated firmware image.

| Phase | Scope | Evidence still needed |
| --- | --- | --- |
| 0 | [Local privacy and network isolation](local-privacy.md) | Resolve the secret-scanner match. Test the local-only companion configuration in isolation, including missing speech services and cloud forwarding. Review administrator keys, final image provenance and recovery. |
| 1 | [Wake-word-free greetings](social-listening.md) and the [diagnostics viewer](social-diagnostics.md) | Build the full firmware and check actual latency, false responses, mute and network behavior on hardware. This phase detects short front-facing sounds. |
| 2 | Parent-confirmed face enrollment | Prototype an adult-started session that accepts several good glances during play. Pause on ambiguity, discard incomplete sessions and require confirmation before saving. Test cancellation and local deletion. |
| 3 | Personalized greetings and Little Shadow | Start with a stationary response to repeated confident matches. Validate with an adult before adding any supervised slow movement. Stop on a lost or conflicting target, stale sensors, pickup, obstacles, cliffs or low battery. |
| 4 | Stuffed animals and games | Start with a few toys, names and sounds. Evaluate mistakes and keep any external vision service separately opt-in. |
| 5 | Adaptive play | Tune timing and variety from local feedback within fixed safety limits. |

## Proposed first test image

Aim to include the phase 2 prototype and stationary phase 3 recognition behind independent off-by-default switches. Keep following, games and adaptive play for later tests. No movement is required for the first recognition experiment.

Before a first flash, resolve the scanner alert, review the new code, check device compatibility and a recovery route, validate the isolated server, build and verify the image, and prepare restricted networking. Get explicit authorization for the hardware change. The first hardware session should establish a disabled baseline and verify mute, offline operation and actual traffic before enabling social features one at a time.
