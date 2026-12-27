"""Host-only checks. Run with python3 tests/social/test_local.py."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
TREE = ROOT / "resources/config/engine/behaviorComponent/behaviors/victorBehaviorTree"
BEHAVIORS = ROOT / "engine/aiComponent/behaviorComponent/behaviors"


class SocialTests(unittest.TestCase):
    def test_trace_and_flags(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "test"
            subprocess.run([os.environ.get("CXX", "g++"), "-std=c++14", "-Wall", "-Wextra",
                            "-Werror", "-I", ROOT, Path(__file__).with_name("test_greeting.cpp"),
                            "-o", binary], check=True)
            subprocess.run([binary], cwd=tmp, check=True, timeout=5)

    def test_dispatch(self):
        cfg = json.loads((TREE / "reactions/wallySocialGreeting.json").read_text())
        identity = cfg["behaviorID"]
        self.assertEqual(identity, "WallySocialGreeting")
        self.assertEqual(cfg["behaviorClass"], "WallyReaction")
        self.assertEqual(cfg["trigger"], "social")
        self.assertEqual(cfg["texts"], ["Hi!", "Hello!"])
        self.assertEqual(cfg["cooldown_s"], 45)
        ids = ROOT / "clad/src/clad/types/behaviorComponent/behaviorIDs.clad"
        self.assertEqual(ids.read_text().count(identity + ","), 1)
        order = (TREE / "globalInterruptions.json").read_text()
        self.assertEqual(order.count(identity), 1)
        for higher in ("MandatoryPhysicalReactions", "SDKLock", "TriggerWordDetected", "VoiceFeatures"):
            self.assertLess(order.index(higher), order.index(identity))
        self.assertIn("BEHAVIOR_ID(WallySocialGreeting)",
                      (BEHAVIORS / "reactions/behaviorReactToSound.cpp").read_text())

    def test_privacy_wiring(self):
        reaction = (BEHAVIORS / "wally/behaviorWallyReaction.cpp").read_text()
        for guard in ("IsAsleep", "IsMoving", "IsTriggerWordPending", "IsCloudStreamOpen",
                      "IsAnyUserIntentActive", "IsAnyUserIntentPending", "GetLastObservedFace",
                      "SocialEnabled", "GetLastVoiceCommandTime", "CancelDelegates(false)"):
            self.assertIn(guard, reaction)
        for forbidden in ("StartWakeWordlessStreaming", "StartRecording", "CreateStreamJob"):
            self.assertNotIn(forbidden, reaction)
        for path in ("wally/behaviorWallyNotify.cpp", "animationWrappers/behaviorAnimSequence.cpp"):
            self.assertIn("!WallyMicFlags::Unmuted()", (BEHAVIORS / path).read_text())
        mic = (ROOT / "animProcess/src/cozmoAnim/micData/micDataSystem.cpp").read_text()
        self.assertIn("PublishMicMute(false)", mic)
        self.assertIn("PublishMicMute(_micMuted)", mic)


if __name__ == "__main__":
    unittest.main()
