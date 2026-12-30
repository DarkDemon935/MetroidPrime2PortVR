// The game's objects as port_guest_memory.h lays them out.
#include "port_guest_memory.h"

namespace PortGuestMemory {

void Capture(Snapshot& out) { out = Snapshot(); }

} // namespace PortGuestMemory
