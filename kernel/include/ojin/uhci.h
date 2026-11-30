#pragma once
#include "ojin/types.h"

// Scoped like the original build: enough to prove real USB device
// enumeration works (controller reset, frame list, per-port reset and
// presence/speed detection) -- not a full HID/mass-storage stack.
namespace uhci {
    bool init();
    struct PortStatus { bool connected; bool low_speed; };
    PortStatus port_status(int port);
    int port_count();
}
