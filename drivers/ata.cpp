#include "ojin/ata.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    constexpr u16 IO = 0x1F0, CTRL = 0x3F6;
    constexpr u16 REG_DATA=IO+0, REG_ERROR=IO+1, REG_SECCOUNT=IO+2, REG_LBA_LO=IO+3, REG_LBA_MID=IO+4, REG_LBA_HI=IO+5, REG_DRIVE=IO+6, REG_STATUS=IO+7, REG_COMMAND=IO+7;
    constexpr u8 STATUS_ERR=0x01, STATUS_DRQ=0x08, STATUS_BSY=0x80;
    bool g_present = false;
    u32 g_total_sectors = 0;
    void small_delay() { for (int i = 0; i < 4; i++) inb(CTRL); }
    bool wait_not_busy() { for (u32 i = 0; i < 1000000; i++) if (!(inb(REG_STATUS) & STATUS_BSY)) return true; return false; }
    bool wait_drq() { for (u32 i = 0; i < 1000000; i++) { u8 st = inb(REG_STATUS); if (st & STATUS_ERR) return false; if (st & STATUS_DRQ) return true; } return false; }
    void select_lba28(u32 lba, u8 sector_count) {
        outb(REG_DRIVE, 0xE0 | ((lba >> 24) & 0x0F)); small_delay();
        outb(REG_SECCOUNT, sector_count);
        outb(REG_LBA_LO, (u8)(lba & 0xFF));
        outb(REG_LBA_MID, (u8)((lba >> 8) & 0xFF));
        outb(REG_LBA_HI, (u8)((lba >> 16) & 0xFF));
    }
}
namespace ata {
bool init() {
    outb(REG_DRIVE, 0xE0); small_delay();
    outb(REG_SECCOUNT, 0); outb(REG_LBA_LO, 0); outb(REG_LBA_MID, 0); outb(REG_LBA_HI, 0);
    outb(REG_COMMAND, 0xEC);
    u8 status = inb(REG_STATUS);
    if (status == 0) { serial::printf("[ojin] ata: no primary master present\n"); return false; }
    if (!wait_not_busy()) { serial::printf("[ojin] ata: identify timed out\n"); return false; }
    u8 mid = inb(REG_LBA_MID), hi = inb(REG_LBA_HI);
    if (mid != 0 || hi != 0) { serial::printf("[ojin] ata: not a plain ATA disk\n"); return false; }
    if (!wait_drq()) { serial::printf("[ojin] ata: identify DRQ never set\n"); return false; }
    u16 id[256];
    for (int i = 0; i < 256; i++) id[i] = inw(REG_DATA);
    g_total_sectors = ((u32)id[61] << 16) | id[60];
    g_present = true;
    serial::printf("[ojin] ata: primary master OK, %d sectors (%d MB)\n", g_total_sectors, g_total_sectors / 2048);
    return true;
}
bool read_sectors(u32 lba, u32 count, void* buf) {
    if (!g_present) return false;
    u8* p = (u8*)buf;
    while (count > 0) {
        u8 chunk = (count > 255) ? 255 : (u8)count;
        select_lba28(lba, chunk);
        outb(REG_COMMAND, 0x20);
        for (u8 s = 0; s < chunk; s++) {
            if (!wait_not_busy() || !wait_drq()) { serial::printf("[ojin] ata: read error at lba=%d\n", lba); return false; }
            for (int i = 0; i < 256; i++) { u16 w = inw(REG_DATA); p[i*2] = (u8)(w & 0xFF); p[i*2+1] = (u8)(w >> 8); }
            p += SECTOR_SIZE;
        }
        lba += chunk; count -= chunk;
    }
    return true;
}
bool write_sectors(u32 lba, u32 count, const void* buf) {
    if (!g_present) return false;
    const u8* p = (const u8*)buf;
    while (count > 0) {
        u8 chunk = (count > 255) ? 255 : (u8)count;
        select_lba28(lba, chunk);
        outb(REG_COMMAND, 0x30);
        for (u8 s = 0; s < chunk; s++) {
            if (!wait_not_busy() || !wait_drq()) { serial::printf("[ojin] ata: write error at lba=%d\n", lba); return false; }
            for (int i = 0; i < 256; i++) { u16 w = (u16)p[i*2] | ((u16)p[i*2+1] << 8); outw(REG_DATA, w); }
            p += SECTOR_SIZE;
        }
        lba += chunk; count -= chunk;
    }
    wait_not_busy();
    outb(REG_COMMAND, 0xE7);
    wait_not_busy();
    return true;
}
u32 total_sectors() { return g_total_sectors; }
}
