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

namespace pci {
u32 config_read32(u8 bus, u8 slot, u8 func, u8 offset) {
    u32 address = (1u << 31) | ((u32)bus << 16) | ((u32)slot << 11) | ((u32)func << 8) | (offset & 0xFC);
    outl(CONFIG_ADDRESS, address);
    return inl(CONFIG_DATA);
}
void config_write32(u8 bus, u8 slot, u8 func, u8 offset, u32 value) {
    u32 address = (1u << 31) | ((u32)bus << 16) | ((u32)slot << 11) | ((u32)func << 8) | (offset & 0xFC);
    outl(CONFIG_ADDRESS, address);
    outl(CONFIG_DATA, value);
}
bool find_device(u16 vendor_id, u16 device_id, PciDevice& out) {
    for (u32 bus = 0; bus < 256; bus++) {
        for (u32 slot = 0; slot < 32; slot++) {
            u32 id = config_read32((u8)bus, (u8)slot, 0, 0x00);
            u16 vid = id & 0xFFFF;
            if (vid == 0xFFFF) continue;
            u8 header = (config_read32((u8)bus, (u8)slot, 0, 0x0C) >> 16) & 0xFF;
            u8 max_func = (header & 0x80) ? 8 : 1;
            for (u32 func = 0; func < max_func; func++) {
                u32 id2 = config_read32((u8)bus, (u8)slot, (u8)func, 0x00);
                if ((id2 & 0xFFFF) == 0xFFFF) continue;
                if ((id2 & 0xFFFF) == vendor_id && ((id2 >> 16) & 0xFFFF) == device_id) {
                    fill_device((u8)bus, (u8)slot, (u8)func, out);
                    return true;
                }
            }
        }
    }
    return false;
}
bool find_by_class(u8 class_code, u8 subclass, u8 prog_if, PciDevice& out) {
    for (u32 bus = 0; bus < 256; bus++) {
        for (u32 slot = 0; slot < 32; slot++) {
            u32 id = config_read32((u8)bus, (u8)slot, 0, 0x00);
            if ((id & 0xFFFF) == 0xFFFF) continue;
            u8 header = (config_read32((u8)bus, (u8)slot, 0, 0x0C) >> 16) & 0xFF;
            u8 max_func = (header & 0x80) ? 8 : 1;
            for (u32 func = 0; func < max_func; func++) {
                u32 id2 = config_read32((u8)bus, (u8)slot, (u8)func, 0x00);
                if ((id2 & 0xFFFF) == 0xFFFF) continue;
                u32 classreg = config_read32((u8)bus, (u8)slot, (u8)func, 0x08);
                u8 pif = (classreg >> 8) & 0xFF, sub = (classreg >> 16) & 0xFF, cls = (classreg >> 24) & 0xFF;
                if (cls == class_code && sub == subclass && (prog_if == 0xFF || pif == prog_if)) {
                    fill_device((u8)bus, (u8)slot, (u8)func, out);
                    return true;
                }
            }
        }
    }
    return false;
}
void enable_bus_mastering(const PciDevice& dev) {
    u32 cmd = config_read32(dev.bus, dev.slot, dev.func, 0x04);
    cmd |= 0x04 | 0x01;
    config_write32(dev.bus, dev.slot, dev.func, 0x04, cmd);
}
}
