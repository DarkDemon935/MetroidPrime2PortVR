// The console memory made for RetroAchievements' conditions.
#include "port_guest_memory.h"
#include "port_test.h"

using namespace PortGuestMemory;

int main() {
  Ram ram;
  ram.SetDisc({'G', '2', 'M', 'E', '0', '1', 0, 0});
  uint8_t id[4] = {};
  REQUIRE(ram.Read(0, id, 4) == 4 && id[0] == 'G' && id[1] == '2' && id[3] == 'E');
  REQUIRE(ram.Read(Ram::kSize, id, 1) == 0 && ram.Read(Ram::kSize - 1, id, 2) == 0 && ram.Read(0x80000000u, id, 1) == 0);
  return 0;
}
