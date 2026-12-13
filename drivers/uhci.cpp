#include "ojin/uhci.h"
#include "ojin/pci.h"
#include "ojin/pmm.h"
#include "ojin/pit.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    constexpr u16 REG_CMD = 0x00, REG_STS = 0x02, REG_INTR = 0x04, REG_FRNUM = 0x06,
                   REG_FRBASEADD = 0x08, REG_SOFMOD = 0x0C, REG_PORTSC1 = 0x10, REG_PORTSC2 = 0x12;
    constexpr u16 CMD_RS = 1 << 0, CMD_HCRESET = 1 << 1, CMD_GRESET = 1 << 2;
    constexpr u16 PORTSC_CCS = 1 << 0, PORTSC_CSC = 1 << 1, PORTSC_PE = 1 << 2, PORTSC_LSDA = 1 << 8, PORTSC_PR = 1 << 9;

    u16 g_io_base = 0;
    bool g_present = false;
    u32* g_frame_list = nullptr;

    void delay_ms(u32 ms) {
        u64 start = pit::ticks();
        u64 target_ticks = (u64)ms * pit::frequency() / 1000;
        if (target_ticks == 0) target_ticks = 1;
        while (pit::ticks() - start < target_ticks) asm volatile("hlt");
    }
}

namespace uhci {
bool init() {
    PciDevice dev;
    if (!pci::find_by_class(0x0C, 0x03, 0x00, dev)) { serial::printf("[ojin] uhci: no controller found\n"); return false; }
    pci::enable_bus_mastering(dev);
    g_io_base = (u16)(dev.bar[4] & ~0x3u);
    if (g_io_base == 0) { serial::printf("[ojin] uhci: BAR4 not an I/O BAR\n"); return false; }
    serial::printf("[ojin] uhci: found at %d:%d.%d io_base=%x\n", dev.bus, dev.slot, dev.func, g_io_base);

    outw(g_io_base + REG_CMD, CMD_GRESET);
    delay_ms(50);
    outw(g_io_base + REG_CMD, 0);

    outw(g_io_base + REG_CMD, CMD_HCRESET);
    for (int i = 0; i < 1000; i++) { if (!(inw(g_io_base + REG_CMD) & CMD_HCRESET)) break; delay_ms(1); }

    u32 frame_list_phys = pmm::alloc_frame();
    if (!frame_list_phys) { serial::printf("[ojin] uhci: OOM frame list\n"); return false; }
    g_frame_list = (u32*)frame_list_phys;
    for (int i = 0; i < 1024; i++) g_frame_list[i] = 1; // terminate bit set -- no transfers scheduled, detection-only

    outw(g_io_base + REG_FRNUM, 0);
    outl(g_io_base + REG_FRBASEADD, frame_list_phys);
    outw(g_io_base + REG_SOFMOD, 64);
    outw(g_io_base + REG_INTR, 0);
    outw(g_io_base + REG_STS, 0xFFFF);
    outw(g_io_base + REG_CMD, CMD_RS);

    g_present = true;
    serial::printf("[ojin] uhci: controller running\n");
    for (int p = 0; p < 2; p++) {
        u16 reg = (p == 0) ? REG_PORTSC1 : REG_PORTSC2;
        u16 v = inw(g_io_base + reg);
        outw(g_io_base + reg, (u16)(v | PORTSC_PR));
        delay_ms(50);
        v = inw(g_io_base + reg);
        outw(g_io_base + reg, (u16)(v & ~PORTSC_PR));
        delay_ms(10);
        v = inw(g_io_base + reg);
        outw(g_io_base + reg, (u16)(v | PORTSC_CSC));
        v = inw(g_io_base + reg);
        if (v & PORTSC_CCS) serial::printf("[ojin] uhci: port %d - device present (%s speed)\n", p + 1, (v & PORTSC_LSDA) ? "low" : "full");
        else serial::printf("[ojin] uhci: port %d - no device\n", p + 1);
    }
    return true;
}
PortStatus port_status(int port) {
    PortStatus s{false, false};
    if (!g_present || port < 0 || port > 1) return s;
    u16 v = inw(g_io_base + (port == 0 ? REG_PORTSC1 : REG_PORTSC2));
    s.connected = v & PORTSC_CCS;
    s.low_speed = v & PORTSC_LSDA;
    return s;
}
int port_count() { return g_present ? 2 : 0; }
}
