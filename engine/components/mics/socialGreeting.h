#pragma once

#include <cmath>
#include <cstdint>

namespace Anki {
namespace Vector {

// Called entirely on the engine thread. Robot time measures sound durations.
// Engine time bounds how long a state update can authorize new samples.
class SocialGreeting {
public:
  void Reset() {
    const char* pending = _outcome;
    *this = SocialGreeting{};
    _outcome = pending;
  }

  const char* TakeOutcome() {
    const char* pending = _outcome;
    _outcome = nullptr;
    return pending;
  }

  uint32_t DecisionMs(uint32_t engineMs) const { return engineMs - _lastLoudReceived; }
  bool HasCandidate() const { return _phase == Phase::Speaking || _phase == Phase::Pause; }

  const char* State(uint32_t now, uint32_t robotMs) const {
    if (!_last || !Allowed(now) || !Fresh(_last, robotMs) || now - _received > 100) { return "stale"; }
    if (Ready(now, robotMs)) { return "ready"; }
    if (_phase == Phase::Speaking) { return "burst"; }
    if (_phase == Phase::Pause) { return "pause"; }
    return _phase == Phase::Armed ? "armed" : "settling";
  }

  void Allow(uint32_t engineMs, uint32_t robotMs, bool eligible) {
    if (!eligible || !robotMs) { Reset(); return; }
    if (!Allowed(engineMs) || robotMs < _stateMs) { Reset(); }
    _stateMs = robotMs;
    _tick = engineMs;
  }

  void Observe(uint32_t engineMs, uint32_t stamp, int activity, unsigned direction,
               bool speaker, float power, float floor) {
    if (!Allowed(engineMs)) { return; }
    if (!Fresh(stamp, _stateMs) || speaker || (activity != 0 && activity != 1) ||
        !std::isfinite(power) || !std::isfinite(floor) || power < 0 || floor <= 0 ||
        (_last && (stamp <= _last || stamp - _last > 60))) {
      if (_phase == Phase::Speaking || _phase == Phase::Pause) { _outcome = speaker ? "echo" : "gap"; }
      Reset();
      return;
    }
    _last = stamp;
    _received = engineMs;
    // The wake detector stretches activeState by a second. Use current power
    // (10 dB above ambient) to reject the tail. Allow 60 ms between peaks.
    const bool loud = power >= 10.f * floor;
    if (loud) {
      // Twelve sectors clockwise from the front. Unknown direction is 12.
      if (activity != 1 || !(direction == 0 || direction == 1 || direction == 11)) {
        if (_phase != Phase::Waiting) { _outcome = activity == 1 ? "direction" : "noise"; }
        Reset();
        return;
      }
      if (_phase == Phase::Armed || _phase == Phase::Pause) {
        _start = stamp;
        _phase = Phase::Speaking;
      }
      if (_phase == Phase::Speaking && stamp - _start > 1200) {
        _outcome = "long";
        _phase = Phase::Waiting;
      }
      _lastLoud = stamp;
      _lastLoudReceived = engineMs;
      _quiet = 0;
      return;
    }

    if (!_quiet) { _quiet = stamp; }
    if (_phase == Phase::Speaking && stamp - _lastLoud > 60) {
      _phase = _lastLoud - _start >= 120 ? Phase::Pause : Phase::Waiting;
      if (_phase == Phase::Waiting) { _outcome = "short"; }
    }
    if ((_phase == Phase::Waiting && stamp - _quiet >= 150) ||
        (_phase == Phase::Pause && stamp - _lastLoud > 700)) {
      if (_phase == Phase::Pause) { _outcome = "expired"; }
      _phase = Phase::Armed;
    }
  }

  bool Ready(uint32_t engineMs, uint32_t robotMs) const {
    return Allowed(engineMs) && engineMs >= _received && engineMs - _received <= 100 &&
           Fresh(_last, robotMs) && _phase == Phase::Pause &&
           _last - _lastLoud >= 450 && _last - _lastLoud <= 700;
  }

private:
  bool Allowed(uint32_t now) const {
    return _stateMs && now >= _tick && now - _tick <= 125;
  }

  // Mic packets can be a few ticks ahead of the last state packet.
  static bool Fresh(uint32_t stamp, uint32_t state) {
    return stamp && state && (state >= stamp ? state - stamp <= 100 : stamp - state <= 100);
  }

  enum class Phase { Waiting, Armed, Speaking, Pause };
  const char* _outcome = nullptr;
  Phase _phase = Phase::Waiting;
  uint32_t _tick = 0, _received = 0, _stateMs = 0;
  uint32_t _lastLoudReceived = 0;
  uint32_t _last = 0, _start = 0, _quiet = 0, _lastLoud = 0;
};

} // namespace Vector
} // namespace Anki
