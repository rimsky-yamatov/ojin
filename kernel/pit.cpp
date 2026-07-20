#include "ojin/pit.h"
#include "ojin/idt.h"
namespace {
    constexpr u16 PIT_CH0 = 0x40, PIT_CMD = 0x43;
    constexpr u32 PIT_BASE_FREQ = 1193182;
    volatile u64 g_ticks = 0;
    u32 g_freq = 0;
    pit::tick_callback_t g_callback = nullptr;
    void on_tick(Registers*) { g_ticks++; if (g_callback) g_callback(); }
}
namespace pit {
void init(u32 frequency_hz) {
    g_freq = frequency_hz;
    u32 divisor = PIT_BASE_FREQ / frequency_hz;
    if (divisor > 0xFFFF) divisor = 0xFFFF;
    if (divisor == 0) divisor = 1;
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0, divisor & 0xFF);
    outb(PIT_CH0, (divisor >> 8) & 0xFF);
    idt::set_irq_handler(0, on_tick);
}
u64 ticks() { return g_ticks; }
u32 frequency() { return g_freq; }
void set_tick_callback(tick_callback_t cb) { g_callback = cb; }
}
