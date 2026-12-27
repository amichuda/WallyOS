#pragma once

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Anki {
namespace Vector {
namespace WallyMicFlags {

inline bool FlagIs(const char* path, char expected)
{
  const int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
  if (fd < 0) { return false; }
  struct stat st{};
  char bytes[2];
  const bool ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size == 1 &&
                  read(fd, bytes, sizeof(bytes)) == 1 && bytes[0] == expected;
  close(fd);
  return ok;
}

inline bool Unmuted() { return FlagIs("/tmp/wally_mic_muted", '0'); }

inline bool GreetingOptIn()
{
  return FlagIs("/data/data/com.anki.victor/persistent/wally/social_greeting", '1');
}

inline bool SocialEnabled() { return GreetingOptIn() && Unmuted(); }

} // namespace WallyMicFlags
} // namespace Vector
} // namespace Anki
