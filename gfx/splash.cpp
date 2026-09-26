#include "splash.h"
#include "framebuffer.h"
#include "logo_bitmap.h"
#include "ojin/pit.h"

namespace {
    void draw_bitmap_scaled(i32 x, i32 y, const u8* bits, int w, int h, int stride, u32 color, int scale) {
        for (int row = 0; row < h; row++) {
            const u8* rowptr = bits + row * stride;
            for (int col = 0; col < w; col++) {
                u8 byte = rowptr[col / 8];
                if (byte & (0x80 >> (col % 8))) fb::fill_rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
