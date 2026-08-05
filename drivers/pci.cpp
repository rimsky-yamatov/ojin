#include "ojin/pci.h"

namespace {
    constexpr u16 CONFIG_ADDRESS = 0xCF8, CONFIG_DATA = 0xCFC;
    void fill_device(u8 bus, u8 slot, u8 func, PciDevice& dev) {
        dev.bus = bus; dev.slot = slot; dev.func = func;
        u32 id = pci::config_read32(bus, slot, func, 0x00);
        dev.vendor_id = id & 0xFFFF; dev.device_id = (id >> 16) & 0xFFFF;
        u32 classreg = pci::config_read32(bus, slot, func, 0x08);
        dev.prog_if = (classreg >> 8) & 0xFF; dev.subclass = (classreg >> 16) & 0xFF; dev.class_code = (classreg >> 24) & 0xFF;
        for (int i = 0; i < 6; i++) dev.bar[i] = pci::config_read32(bus, slot, func, 0x10 + i * 4);
    }
}

    // TODO: finish this
