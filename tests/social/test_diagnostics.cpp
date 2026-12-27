#include "engine/components/mics/socialDiagnostics.h"
#include "engine/components/mics/socialGreeting.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <sys/stat.h>

using namespace Anki::Vector;

int main() {
  SocialGreeting gate;
  SocialDiagnostics diag;
  SocialSnapshot snapshot;
  const std::string path = "reading.json";
  std::ofstream(path) << "old";
  snapshot.Write({}, path);
  assert(access(path.c_str(), F_OK) != 0);
  assert(!diag.Start(480, 1010));
  assert(diag.Snapshot("armed", 0).empty());
  diag.Enable(true);
  auto sample = [&](uint32_t t, bool loud, unsigned direction = 0) {
    gate.Allow(t, t, true);
    gate.Observe(t, t, 1, direction, false, loud ? 15 : 1, 1);
  };
  for (uint32_t t = 1000; t <= 1200; t += 10) { sample(t, false); }
  sample(1210, true, 6);
  const char* reason = gate.TakeOutcome();
  assert(reason && std::string(reason) == "direction" && !gate.TakeOutcome());
  diag.Blocked(reason);
  for (uint32_t t = 1220; t <= 2200; t += 10) {
    sample(t, t >= 1450 && t <= 1750);
  }
  // A delayed dispatcher tick must count the extra 70 ms.
  assert(gate.Ready(2270, 2270) && gate.DecisionMs(2270) == 520);
  assert(std::string(gate.State(2270, 2270)) == "ready");
  auto mark = diag.Start(gate.DecisionMs(2270), 2270);
  assert(mark);
  *mark = 2390;
  diag.Finish();
  auto old = diag.Start(470, 3000);
  diag.Finish();
  *old = 3200; // stale callback
  diag.CheckPlayback();
  const auto json = diag.Snapshot("cooldown", 44);
  std::cout << json;
  snapshot.Write(json, path);
  struct stat st{};
  assert(stat(path.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600);
  std::string contents;
  std::ifstream in(path);
  std::getline(in, contents);
  assert(contents + "\n" == json);
  for (int i = 0; i < 12; ++i) { diag.Blocked("short"); }
  std::cout << diag.Snapshot("armed", 0);
  diag.Enable(false);
  snapshot.Write(diag.Snapshot("armed", 0), path);
  assert(access(path.c_str(), F_OK) != 0);
  diag.Enable(true);
  std::cout << diag.Snapshot("muted", 0);
}
