# Experimental local greeting

Disabled by default. With the feature enabled, a stationary, awake robot that has recently seen a face can answer a short sound from the front with “Hi!” or “Hello!” A sound can be a voice, television or toy. The detector cannot tell which word was spoken or who spoke. It needs no face enrollment.

## Controls

On a test build, the file `/data/data/com.anki.victor/persistent/wally/social_greeting` must contain exactly one ASCII byte, `1`, without a newline. Removing the file disables the feature. No dashboard integration is included. Check the file again after updates because the setting lives in persistent storage.

The mic process publishes its mute state atomically at startup and on toggles. Greetings, animation follow-up prompts and notification read-back prompts require an explicit unmuted flag. A missing or malformed file blocks those starts. An active greeting requests cancellation on the next update after mute or disable. Already played sound cannot be recalled.

## Scope and timing

The greeting uses existing robot mic and face metadata. It creates no audio capture job, transcription, face record, network request or motion action. Its 45-second cooldown lives in memory. The normal WallyOS voice pipeline, other prompts, system logs and Wire-Pod integrations are independent. Review those separately before enabling any cloud services.

The engine checks for a face observed within 400 ms, a stationary robot and no competing voice interaction. Normal behavior priorities and lighting, night and tread conditions apply. After 150 ms of quiet, the detector looks for forward sound at least 10 dB above the noise floor with voice activity. The interval from first to last qualifying peak must be 120–1200 ms, with gaps up to 60 ms. Checking current power avoids counting the wake detector's extra second of activity. A new burst interrupts the pause. The response can start 450–700 ms after the last qualifying peak. Speech synthesis and scheduling add further latency.

## Verification

Run `python3 tests/social/test_local.py` from the repository root. The host test compiles the real gate and flag reader and replays synthetic metadata, including padded activity, short blips, repeat bursts, off-axis sound, speaker echo, missed samples, stale state and loss of eligibility. Other checks inspect the configuration and source connections. These tests do not build or run the full firmware.

Before release, build both the animation process and engine together and check on a supervised test robot.

- Confirm default-off behavior, startup muted and unmuted, mute during synthesis, disable during synthesis, and the absence of a second startle turn.
- Compare a quiet greeting, repeated greetings, non-speech sounds, no face, a face leaving, nearby conversations, speaker playback and ordinary wake commands.
- Measure end-of-sound to audible response and count false greetings. Keep aggregate measurements only. Tune the power and timing thresholds with real room noise.
- Compare network activity against the disabled baseline. Confirm the greeting opens no speech stream or new outbound connection.

See the [optional greeting monitor](social-diagnostics.md) and [companion roadmap](companion-roadmap.md).
