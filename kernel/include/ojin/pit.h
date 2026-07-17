#pragma once
#include "ojin/types.h"
namespace pit {
    void init(u32 frequency_hz);
    u64 ticks();
    u32 frequency();
