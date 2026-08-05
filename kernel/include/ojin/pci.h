#pragma once
#include "ojin/types.h"

struct PciDevice {
    u8 bus, slot, func;
    u16 vendor_id, device_id;
    u8 class_code, subclass, prog_if;
    u32 bar[6];
};

namespace pci {
    u32 config_read32(u8 bus, u8 slot, u8 func, u8 offset);
    void config_write32(u8 bus, u8 slot, u8 func, u8 offset, u32 value);
    bool find_device(u16 vendor_id, u16 device_id, PciDevice& out);
