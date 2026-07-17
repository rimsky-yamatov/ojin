#include "ojin/pit.h"
#include "ojin/idt.h"
namespace {
    constexpr u16 PIT_CH0 = 0x40, PIT_CMD = 0x43;
    constexpr u32 PIT_BASE_FREQ = 1193182;
    volatile u64 g_ticks = 0;
