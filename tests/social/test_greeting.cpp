#include "engine/components/mics/socialGreeting.h"
#include "engine/components/mics/wallyMicFlags.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <limits>

using namespace Anki::Vector;

struct Trace {
  SocialGreeting gate;
  uint32_t t = 1000;
  bool eligible = true;

  // Ten millisecond audio blocks, with robot state updates at 30 ms.
  void send(int count, float power = 1, int vad = 1, unsigned direction = 0, bool speaker = false) {
    for (int i = 0; i < count; ++i) {
      if ((t - 1000) % 30 == 0) { gate.Allow(t, t, eligible); }
      gate.Observe(t, t, vad, direction, speaker, power, 1);
      t += 10;
    }
  }
  bool ready() const { return gate.Ready(t-10, t-10); }
  void greet() { send(21, 1, 0); send(30, 15); }
};

int main() {
  for (unsigned d : {0u, 1u, 11u}) {
    Trace t;
    t.send(21, 1, 0);
    t.send(30, 15, 1, d);
    t.send(44, 1, 1, 12); // wake detector still active in the quiet tail
    assert(!t.ready());
    t.send(1);
    assert(t.ready());
    assert(!t.gate.Ready(t.t+100, t.t));
    assert(!t.gate.Ready(t.t, t.t+100));
    t.send(25);
    assert(t.ready());
    t.send(1);
    assert(!t.ready());
  }
  for (int blocks : {1, 2, 12, 13, 121, 122, 200}) {
    Trace t;
    t.send(21);
    t.send(blocks, 15);
    for (int i = 1; i <= 100; ++i) {
      t.send(1);
      assert(t.ready() == (blocks >= 13 && blocks <= 121 && i >= 45 && i <= 70));
    }
  }
  for (int failure = 0; failure < 12; ++failure) {
    Trace t;
    t.greet();
    t.send(22);
    switch (failure) {
      case 0: t.send(1, 15, 1, 12); break;
      case 1: t.send(1, 15, 1, 6); break;
      case 2: t.send(1, 1, 1, 0, true); break;
      case 3: t.send(1, 15, 0); break;
      case 4: t.eligible = false; t.send(4); t.eligible = true; break;
      case 5: t.t += 150; break;
      case 6: t.gate.Observe(t.t, t.t-10, 0, 0, false, 1, 1); break;
      case 7: t.send(1, std::numeric_limits<float>::quiet_NaN()); break;
      case 8: t.gate.Observe(t.t, t.t, 1, 0, false, 2, 0); break;
      case 9: t.send(1, 15); break; // brief blip between state updates
      case 10: t.send(1, 1, 2); break;
      case 11: t.gate.Reset(); break;
    }
    for (int i = 0; i < 80; ++i) { t.send(1); assert(!t.ready()); }
  }
  Trace disabled;
  disabled.eligible = false;
  disabled.greet();
  disabled.send(50);
  assert(!disabled.ready());
  Trace repeat;
  repeat.greet();
  repeat.send(23);
  repeat.send(24, 20);
  repeat.send(44);
  assert(!repeat.ready());
  repeat.send(1);
  assert(repeat.ready());
  repeat.gate.Allow(repeat.t, repeat.t, false);
  assert(!repeat.ready());

  // This binary runs inside a temporary directory.
  using WallyMicFlags::FlagIs;
  assert(!FlagIs("missing", '0'));
  for (const char* value : {"", "0", "1", "0\n", "00", "1 ", "X"}) {
    std::ofstream("flag") << value;
    assert(FlagIs("flag", '0') == (std::string(value) == "0"));
    assert(FlagIs("flag", '1') == (std::string(value) == "1"));
  }
  std::ofstream("flag") << "0";
  assert(symlink("flag", "link") == 0 && !FlagIs("link", '0'));
  assert(mkfifo("fifo", 0600) == 0 && !FlagIs("fifo", '0'));
  assert(!FlagIs(".", '0'));
  std::puts("Social greeting tests passed. Synthetic eligibility at 450 ms after last loud block.");
}
