#include "ojin/rtl8139.h"
#include "ojin/pci.h"
#include "ojin/pmm.h"
#include "ojin/paging.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    constexpr u16 REG_IDR0 = 0x00, REG_TSD0 = 0x10, REG_TSAD0 = 0x20, REG_RBSTART = 0x30,
                   REG_CAPR = 0x38, REG_CBR = 0x3A, REG_CMD = 0x37, REG_IMR = 0x3C, REG_ISR = 0x3E,
                   REG_TCR = 0x40, REG_RCR = 0x44, REG_CFG9346 = 0x50, REG_CONFIG1 = 0x52;
    constexpr u32 RX_BUF_SIZE = 8192 + 16 + 1500;
    u16 g_io_base = 0;
    u8* g_rx_buf = nullptr;
    u32 g_rx_offset = 0;
    u8* g_tx_bufs[4];
    int g_tx_cur = 0;
    u8 g_mac[6];
    bool g_present = false;
    rtl8139::rx_callback_t g_rx_cb = nullptr;

    u32 alloc_dma_pages(u32 bytes) {
        u32 pages = (bytes + pmm::FRAME_SIZE - 1) / pmm::FRAME_SIZE;
        u32 phys = pmm::alloc_frames_contiguous(pages);
        return phys;
    }
}

namespace rtl8139 {
bool init() {
    PciDevice dev;
    if (!pci::find_device(0x10EC, 0x8139, dev)) { serial::printf("[ojin] rtl8139: not found\n"); return false; }
    pci::enable_bus_mastering(dev);
    g_io_base = (u16)(dev.bar[0] & ~0x3u);
    serial::printf("[ojin] rtl8139: found at %d:%d.%d io_base=%x\n", dev.bus, dev.slot, dev.func, g_io_base);

    outb(g_io_base + REG_CONFIG1, 0x00);
    outb(g_io_base + REG_CMD, 0x10);
    for (int i = 0; i < 1000000 && (inb(g_io_base + REG_CMD) & 0x10); i++) {}

    u32 rx_phys = alloc_dma_pages(RX_BUF_SIZE);
    if (!rx_phys) { serial::printf("[ojin] rtl8139: OOM rx buffer\n"); return false; }
    g_rx_buf = (u8*)rx_phys;
    memset(g_rx_buf, 0, RX_BUF_SIZE);
    outl(g_io_base + REG_RBSTART, rx_phys);

    for (int i = 0; i < 4; i++) {
        u32 phys = alloc_dma_pages(2048);
        g_tx_bufs[i] = (u8*)phys;
    }

    outw(g_io_base + REG_IMR, 0x0005);
    outl(g_io_base + REG_RCR, 0x0000000F | (1 << 7));
    outl(g_io_base + REG_TCR, 0x03000000);
    outb(g_io_base + REG_CMD, 0x0C);

    u32 mac_lo = inl(g_io_base + REG_IDR0);
    u16 mac_hi = inw(g_io_base + REG_IDR0 + 4);
    g_mac[0] = mac_lo & 0xFF; g_mac[1] = (mac_lo >> 8) & 0xFF; g_mac[2] = (mac_lo >> 16) & 0xFF; g_mac[3] = (mac_lo >> 24) & 0xFF;
    g_mac[4] = mac_hi & 0xFF; g_mac[5] = (mac_hi >> 8) & 0xFF;
    serial::printf("[ojin] rtl8139: mac=%x:%x:%x:%x:%x:%x\n", g_mac[0], g_mac[1], g_mac[2], g_mac[3], g_mac[4], g_mac[5]);

    g_present = true;
    g_rx_offset = 0;
    return true;
}
void get_mac(u8 mac[6]) { memcpy(mac, g_mac, 6); }
bool send(const void* data, u16 len) {
    if (!g_present) return false;
    if (len > 1792) return false;
    memcpy(g_tx_bufs[g_tx_cur], data, len);
    u32 phys = (u32)g_tx_bufs[g_tx_cur];
    outl(g_io_base + REG_TSAD0 + g_tx_cur * 4, phys);
    outl(g_io_base + REG_TSD0 + g_tx_cur * 4, len & 0x1FFF);
    for (int i = 0; i < 500000; i++) {
        u32 status = inl(g_io_base + REG_TSD0 + g_tx_cur * 4);
        if (status & 0x8000) break;
    }
    g_tx_cur = (g_tx_cur + 1) % 4;
    return true;
}
void set_rx_callback(rx_callback_t cb) { g_rx_cb = cb; }
void poll() {
    if (!g_present || !g_rx_cb) return;
    while (!(inb(g_io_base + REG_CMD) & 0x01)) {
        u16 flags = *(u16*)(g_rx_buf + g_rx_offset);
        u16 length = *(u16*)(g_rx_buf + g_rx_offset + 2);
        if (!(flags & 0x0001) || length < 14 || length > 1600) break;
        const u8* frame = g_rx_buf + g_rx_offset + 4;
        g_rx_cb(frame, (u16)(length - 4));
        g_rx_offset = (g_rx_offset + length + 4 + 3) & ~3;
        if (g_rx_offset >= 8192) g_rx_offset -= 8192;
        outw(g_io_base + REG_CAPR, (u16)(g_rx_offset - 16));
    }
    outw(g_io_base + REG_ISR, 0xFFFF);
}
}
