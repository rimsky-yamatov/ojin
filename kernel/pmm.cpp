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
