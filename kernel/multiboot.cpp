#include "ojin/multiboot.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
struct __attribute__((packed)) TagHeader { u32 type; u32 size; };
struct __attribute__((packed)) MmapEntry { u64 base_addr; u64 length; u32 type; u32 reserved; };
MultibootData g_data;
}

namespace multiboot {
const MultibootData& parse(u32 mb_info_addr) {
    memset(&g_data, 0, sizeof(g_data));
    u32 total_size = *(u32*)mb_info_addr;
    u8* ptr = (u8*)(mb_info_addr + 8);
    u8* end = (u8*)(mb_info_addr + total_size);
    while (ptr < end) {
        TagHeader* tag = (TagHeader*)ptr;
        if (tag->type == 0) break;
        if (tag->type == 6) {
            u32 entry_size = *(u32*)(ptr + 8);
            u8* entries_start = ptr + 16;
            u8* entries_end = ptr + tag->size;
            for (u8* e = entries_start; e + entry_size <= entries_end && g_data.region_count < MultibootData::MAX_REGIONS; e += entry_size) {
                MmapEntry* me = (MmapEntry*)e;
                MemRegion& r = g_data.regions[g_data.region_count++];
                r.base = me->base_addr; r.length = me->length; r.usable = (me->type == 1);
                if (r.usable && r.base + r.length > g_data.highest_usable_addr) g_data.highest_usable_addr = r.base + r.length;
            }
        } else if (tag->type == 8) {
            u8* p = ptr + 8;
            g_data.fb.addr = *(u64*)(p + 0);
            g_data.fb.pitch = *(u32*)(p + 8);
            g_data.fb.width = *(u32*)(p + 12);
            g_data.fb.height = *(u32*)(p + 16);
            g_data.fb.bpp = *(u8*)(p + 20);
            u8 fb_type = *(u8*)(p + 21);
            g_data.fb.valid = (fb_type == 1 && g_data.fb.bpp == 32);
        }
        u32 advance = (tag->size + 7) & ~7u;
        ptr += advance;
    }
    serial::printf("[ojin] multiboot: %d usable regions, highest=%x, fb=%d (%dx%d@%d pitch=%d addr=%x)\n",
        g_data.region_count, (u32)g_data.highest_usable_addr, g_data.fb.valid,
        g_data.fb.width, g_data.fb.height, g_data.fb.bpp, g_data.fb.pitch, (u32)g_data.fb.addr);
    return g_data;
}
const MultibootData& get() { return g_data; }
}
