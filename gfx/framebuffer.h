#pragma once
#include "ojin/types.h"
#include "ojin/multiboot.h"

namespace fb {
    void init(const FramebufferInfo& info);
    u32  width();
    u32  height();
    u32  rgb(u8 r, u8 g, u8 b);
    void put_pixel(i32 x, i32 y, u32 color);
