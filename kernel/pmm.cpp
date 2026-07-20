#include "ojin/pmm.h"
#include "ojin/serial.h"
#include "ojin/memlayout.h"
#include "liteclib.h"

extern "C" u8 _kernel_start[];
extern "C" u8 _kernel_end[];

namespace {
    constexpr u32 MAX_FRAMES = 65536;
    u8 g_bitmap[MAX_FRAMES / 8];
    u32 g_total_frames = 0;
    u32 g_free_frames = 0;
    u32 g_next_hint = 0;
    inline void mark_used(u32 idx) {
        if (idx >= g_total_frames) return;
        if (!(g_bitmap[idx/8] & (1 << (idx%8)))) { g_bitmap[idx/8] |= (1 << (idx%8)); g_free_frames--; }
    }
    inline void mark_free(u32 idx) {
        if (idx >= g_total_frames) return;
        if (g_bitmap[idx/8] & (1 << (idx%8))) { g_bitmap[idx/8] &= (u8)~(1 << (idx%8)); g_free_frames++; }
    }
    inline bool is_used(u32 idx) { return g_bitmap[idx/8] & (1 << (idx%8)); }
}

namespace pmm {
void init(const MultibootData& mb) {
    u64 highest = mb.highest_usable_addr;
    u64 frames64 = highest / FRAME_SIZE;
    g_total_frames = (frames64 > MAX_FRAMES) ? MAX_FRAMES : (u32)frames64;
    memset(g_bitmap, 0xFF, sizeof(g_bitmap));
    g_free_frames = 0;
    for (int i = 0; i < mb.region_count; i++) {
        const MemRegion& r = mb.regions[i];
        if (!r.usable) continue;
        u64 start = (r.base + FRAME_SIZE - 1) & ~(u64)(FRAME_SIZE - 1);
        u64 stop = (r.base + r.length) & ~(u64)(FRAME_SIZE - 1);
        for (u64 addr = start; addr < stop; addr += FRAME_SIZE) {
            u32 idx = (u32)(addr / FRAME_SIZE);
            if (idx < g_total_frames) mark_free(idx);
        }
    }
    for (u32 addr = 0; addr < 0x100000; addr += FRAME_SIZE) mark_used(addr / FRAME_SIZE);
    u32 kstart = (u32)_kernel_start & ~(FRAME_SIZE - 1);
    u32 kend = ((u32)_kernel_end + FRAME_SIZE - 1) & ~(FRAME_SIZE - 1);
    for (u32 addr = kstart; addr < kend; addr += FRAME_SIZE) mark_used(addr / FRAME_SIZE);

    if (kend > memlayout::KERNEL_HEAP_START) {
        serial::printf("[ojin] PANIC: kernel image (end=%x) grew into the heap arena\n", kend);
        asm volatile("cli"); for (;;) asm volatile("hlt");
    }
    for (u32 addr = memlayout::KERNEL_HEAP_START; addr < memlayout::KERNEL_HEAP_END; addr += FRAME_SIZE) mark_used(addr / FRAME_SIZE);

    serial::printf("[ojin] pmm: total_frames=%d free_frames=%d (%d MB free) kernel=[%x-%x]\n",
        g_total_frames, g_free_frames, (g_free_frames * FRAME_SIZE) / (1024*1024), kstart, kend);
}
u32 alloc_frame() {
    for (u32 tries = 0; tries < g_total_frames; tries++) {
        u32 idx = (g_next_hint + tries) % g_total_frames;
        if (!is_used(idx)) { mark_used(idx); g_next_hint = idx + 1; return idx * FRAME_SIZE; }
    }
    return 0;
}
void free_frame(u32 phys_addr) { mark_free(phys_addr / FRAME_SIZE); }
u32 alloc_frames_contiguous(u32 count) {
    if (count == 0) return 0;
    for (u32 start = 0; start + count <= g_total_frames; start++) {
        bool all_free = true;
        for (u32 i = 0; i < count; i++) if (is_used(start + i)) { all_free = false; break; }
        if (all_free) { for (u32 i = 0; i < count; i++) mark_used(start + i); return start * FRAME_SIZE; }
    }
    return 0;
}
u32 free_frame_count() { return g_free_frames; }
u32 total_frame_count() { return g_total_frames; }
}
