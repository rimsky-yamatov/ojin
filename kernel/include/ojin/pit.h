#pragma once
#include "ojin/types.h"
namespace pit {
    void init(u32 frequency_hz);
    u64 ticks();
    u32 frequency();
    using tick_callback_t = void (*)();
    void set_tick_callback(tick_callback_t cb);
}
