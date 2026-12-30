#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

// The GameCube memory RetroAchievements' conditions read, made from the port's own objects.
//
// The set's conditions are evaluated by rcheevos against the console's addresses. The port keeps
// the game in native structures, so each frame Write lays out, big-endian, the ones the conditions
// go through. Nothing here knows an achievement.
//
// So far only the disc's header is laid out: Supported is false, nothing is evaluated or sent.

namespace PortGuestMemory {

// What the game holds now.
struct Snapshot {};

class Ram {
public:
  static constexpr uint32_t kSize = 0x1800000;

  Ram() : mBytes(kSize) {}

  void SetDisc(const std::array< uint8_t, 8 >& id) { std::memcpy(mBytes.data(), id.data(), id.size()); }
  bool Supported() const { return false; }
  // The first address read that Write has nothing for, 0 for none.
  uint32_t Unknown() const { return 0; }

  // rcheevos' read_memory: physical addresses. How many bytes there are, 0 outside the memory.
  uint32_t Read(uint32_t address, uint8_t* out, uint32_t size) const {
    if (address >= kSize || size > kSize - address) {
      return 0;
    }
    std::memcpy(out, &mBytes[address], size);
    return size;
  }

  void Write(const Snapshot&) {}

private:
  std::vector< uint8_t > mBytes;
};

// Reads the game as it is now. Main thread (port_guest_memory.cpp).
void Capture(Snapshot& out);

} // namespace PortGuestMemory
