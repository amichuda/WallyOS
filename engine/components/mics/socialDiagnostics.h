#pragma once

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <unistd.h>

namespace Anki {
namespace Vector {

// No identifiers, audio, levels, images, text or wall-clock times. One session
// contains counts and at most eight decisions, newest first on the wire.
class SocialDiagnostics {
public:
  enum class Context { Open, Disabled, Muted, Unavailable, Cooldown, Asleep, Moving, Command, NoFace };

  void Enable(bool enabled) {
    if (!enabled) {
      if (_enabled) { *this = SocialDiagnostics{}; }
      return;
    }
    _enabled = true;
  }
  bool Enabled() const { return _enabled; }

  // A reason is an internal fixed literal. No user or recognizer input.
  void Blocked(const char* reason) {
    if (!_enabled || !reason) { return; }
    Add(reason, 0);
    ++_blocked;
  }

  // This marker belongs only to this action. A late callback cannot touch
  // a newer greeting or retain the behavior after cancellation.
  std::shared_ptr<uint32_t> Start(uint32_t decisionMs, uint32_t engineMs) {
    if (!_enabled) { return {}; }
    Add("pending", decisionMs);
    ++_requested;
    _start = engineMs;
    _playing = std::make_shared<uint32_t>(0);
    return _playing;
  }

  void CheckPlayback() {
    if (!_playing || !*_playing) { return; }
    auto& event = _events[_head];
    const uint32_t delay = *_playing - _start;
    if (delay <= 5000) {
      event.playback = event.decision + delay;
      event.kind = "played";
      ++_played;
    } else {
      event.kind = "unconfirmed";
    }
    _playing.reset();
  }

  void Finish() {
    CheckPlayback();
    if (_playing) {
      _events[_head].kind = "unconfirmed";
      _playing.reset();
    }
  }

  std::string Snapshot(const char* state, uint32_t remaining) {
    if (!_enabled) { return {}; }
    CheckPlayback();
    std::string json = "{\"v\":1,\"seq\":" + std::to_string(++_seq) +
      ",\"state\":\"" + state + "\",\"remaining\":" + std::to_string(remaining) +
      ",\"requested\":" + std::to_string(_requested) + ",\"played\":" + std::to_string(_played) +
      ",\"blocked\":" + std::to_string(_blocked) + ",\"events\":[";
    for (size_t n = 0; n < _count; ++n) {
      const auto& event = _events[(_head + _events.size() - n) % _events.size()];
      if (n) { json += ","; }
      json += "[\"" + std::string(event.kind) + "\"," + std::to_string(event.decision) +
              "," + std::to_string(event.playback) + "]";
    }
    return json + "]}\n";
  }

  static const char* Name(Context state) {
    switch (state) {
      case Context::Open: return "open";
      case Context::Disabled: return "disabled";
      case Context::Muted: return "muted";
      case Context::Cooldown: return "cooldown";
      case Context::Asleep: return "asleep";
      case Context::Moving: return "moving";
      case Context::Command: return "command";
      case Context::NoFace: return "no_face";
      default: return "unavailable";
    }
  }

private:
  struct Event { const char* kind; uint32_t decision, playback; };
  void Add(const char* kind, uint32_t decision) {
    Finish();
    _head = (_head + 1) % _events.size();
    _events[_head] = {kind, decision, 0};
    if (_count < _events.size()) { ++_count; }
  }
  bool _enabled = false;
  std::array<Event, 8> _events{};
  size_t _head = 0, _count = 0;
  uint32_t _requested = 0, _played = 0, _blocked = 0, _seq = 0, _start = 0;
  std::shared_ptr<uint32_t> _playing;
};

// Atomic owner-only snapshot in temporary storage. No log append or socket.
inline bool PublishSocialSnapshot(const std::string& data,
                                  const std::string& path = "/tmp/wally-social.json") {
  if (data.empty()) { return unlink(path.c_str()) == 0 || errno == ENOENT; }
  std::string temp = path + ".XXXXXX";
  const int fd = mkstemp(&temp[0]);
  if (fd < 0) { return false; }
  const bool ok = write(fd, data.data(), data.size()) == static_cast<ssize_t>(data.size());
  if (close(fd) == 0 && ok && std::rename(temp.c_str(), path.c_str()) == 0) { return true; }
  unlink(temp.c_str());
  return false;
}

// Clean up after an earlier engine crash and retry a failed unlink.
class SocialSnapshot {
public:
  void Write(const std::string& data, const std::string& path = "/tmp/wally-social.json") {
    if (data.empty() && !_cleanup) { return; }
    const bool ok = PublishSocialSnapshot(data, path);
    _cleanup = !ok || !data.empty();
  }
private:
  bool _cleanup = true;
};

} // namespace Vector
} // namespace Anki
