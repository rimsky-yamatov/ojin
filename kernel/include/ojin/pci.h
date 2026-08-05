#pragma once
#include "ojin/types.h"

struct PciDevice {
    u8 bus, slot, func;
    u16 vendor_id, device_id;
    u8 class_code, subclass, prog_if;
    u32 bar[6];
};

