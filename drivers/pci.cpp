#include "ojin/pci.h"

namespace {
    constexpr u16 CONFIG_ADDRESS = 0xCF8, CONFIG_DATA = 0xCFC;
    void fill_device(u8 bus, u8 slot, u8 func, PciDevice& dev) {
        dev.bus = bus; dev.slot = slot; dev.func = func;
        u32 id = pci::config_read32(bus, slot, func, 0x00);
