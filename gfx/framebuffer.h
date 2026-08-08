#pragma once
#include "ojin/types.h"
#include "ojin/multiboot.h"

namespace fb {
    void init(const FramebufferInfo& info);
    u32  width();
    u32  height();
    u32  rgb(u8 r, u8 g, u8 b);
    void put_pixel(i32 x, i32 y, u32 color);
    void fill_rect(i32 x, i32 y, i32 w, i32 h, u32 color);
    void draw_rect(i32 x, i32 y, i32 w, i32 h, u32 color);
    void draw_line(i32 x0, i32 y0, i32 x1, i32 y1, u32 color);
    void clear(u32 color);
    void blit(i32 x, i32 y, i32 w, i32 h, const u32* src);
    void draw_char(i32 x, i32 y, char c, u32 fg, u32 bg, bool opaque_bg);
    void draw_text(i32 x, i32 y, const char* s, u32 fg, u32 bg, bool opaque_bg);
    int  char_width();
    int  char_height();
    void draw_bitmap_1bpp(i32 x, i32 y, const u8* bits, int w, int h, int stride, u32 fg);
    void begin_frame(u32 color);
    void end_frame();
}
