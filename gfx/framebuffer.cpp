#include "framebuffer.h"
#include "font8x16.h"
#include "ojin/heap.h"

namespace {
    u32* g_fb = nullptr;
    u32* g_backbuffer = nullptr;
    u32 g_pitch_px = 0;
    u32 g_width = 0;
    u32 g_height = 0;
}

namespace fb {

void init(const FramebufferInfo& info) {
    g_fb = (u32*)(u32)info.addr;
    g_pitch_px = info.pitch / 4;
    g_width = info.width;
    g_height = info.height;
    g_backbuffer = (u32*)heap::kmalloc(g_width * g_height * sizeof(u32));
}

u32 width() {
    return g_width;
}

u32 height() {
    return g_height;
}

u32 rgb(u8 r, u8 g, u8 b) {
    return ((u32)r << 16) | ((u32)g << 8) | (u32)b;
}

void put_pixel(i32 x, i32 y, u32 color) {
    if (!g_backbuffer) return;
    if (x < 0 || y < 0) return;
    if ((u32)x >= g_width || (u32)y >= g_height) return;

    g_backbuffer[(u32)y * g_width + (u32)x] = color;
}

void fill_rect(i32 x, i32 y, i32 w, i32 h, u32 color) {
    if (!g_backbuffer) return;
    if (w <= 0 || h <= 0) return;

    i32 x0 = x < 0 ? 0 : x;
    i32 y0 = y < 0 ? 0 : y;
    i32 x1 = x + w;
    i32 y1 = y + h;

    if (x1 > (i32)g_width) x1 = (i32)g_width;
    if (y1 > (i32)g_height) y1 = (i32)g_height;

    if (x0 >= x1 || y0 >= y1) return;

    for (i32 yy = y0; yy < y1; yy++) {
        u32* row = g_backbuffer + (u32)yy * g_width;

        for (i32 xx = x0; xx < x1; xx++) {
            row[xx] = color;
        }
    }
}

void draw_rect(i32 x, i32 y, i32 w, i32 h, u32 color) {
    if (w <= 0 || h <= 0) return;

    fill_rect(x, y, w, 1, color);
    fill_rect(x, y + h - 1, w, 1, color);
    fill_rect(x, y, 1, h, color);
    fill_rect(x + w - 1, y, 1, h, color);
}

void draw_line(i32 x0, i32 y0, i32 x1, i32 y1, u32 color) {
    i32 dx = x1 > x0 ? x1 - x0 : x0 - x1;
    i32 dy = y1 > y0 ? y1 - y0 : y0 - y1;
    i32 sx = x0 < x1 ? 1 : -1;
    i32 sy = y0 < y1 ? 1 : -1;
    i32 err = dx - dy;

    for (;;) {
        put_pixel(x0, y0, color);

        if (x0 == x1 && y0 == y1) break;

        i32 e2 = 2 * err;

        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }

        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void clear(u32 color) {
    if (!g_backbuffer) return;

    for (u32 y = 0; y < g_height; y++) {
        u32* row = g_backbuffer + y * g_width;

        for (u32 x = 0; x < g_width; x++) {
            row[x] = color;
        }
    }
}

void blit(i32 x, i32 y, i32 w, i32 h, const u32* src) {
    if (!g_backbuffer || !src) return;
    if (w <= 0 || h <= 0) return;

    i32 sx0 = 0;
    i32 sy0 = 0;
    i32 dx0 = x;
    i32 dy0 = y;
    i32 dx1 = x + w;
    i32 dy1 = y + h;

    if (dx0 < 0) {
        sx0 -= dx0;
        dx0 = 0;
    }

    if (dy0 < 0) {
        sy0 -= dy0;
        dy0 = 0;
    }

    if (dx1 > (i32)g_width) {
        dx1 = (i32)g_width;
    }

    if (dy1 > (i32)g_height) {
        dy1 = (i32)g_height;
    }

    if (dx0 >= dx1 || dy0 >= dy1) return;

    i32 row_len = dx1 - dx0;

    for (i32 yy = dy0; yy < dy1; yy++) {
        const u32* srow =
            src + (u32)(sy0 + (yy - dy0)) * (u32)w + (u32)sx0;

        u32* drow =
            g_backbuffer + (u32)yy * g_width + (u32)dx0;

        for (i32 i = 0; i < row_len; i++) {
            drow[i] = srow[i];
        }
    }
}

void begin_frame(u32 color) {
    clear(color);
}

void end_frame() {
    if (!g_fb || !g_backbuffer) return;

    for (u32 y = 0; y < g_height; y++) {
        u32* dst = g_fb + y * g_pitch_px;
        u32* src = g_backbuffer + y * g_width;

        for (u32 x = 0; x < g_width; x++) {
            dst[x] = src[x];
        }
    }
}

void draw_char(i32 x, i32 y, char c, u32 fgc, u32 bg, bool opaque_bg) {
    const u8* glyph;
    static const u8 blank[16] = {0};

    if (c >= FONT_FIRST_CHAR && c <= FONT_LAST_CHAR) {
        glyph = font8x16[(int)c - FONT_FIRST_CHAR];
    } else {
        glyph = blank;
    }

    for (int row = 0; row < FONT_HEIGHT; row++) {
        u8 bits = glyph[row];

        for (int col = 0; col < FONT_WIDTH; col++) {
            bool on = bits & (0x80 >> col);

            if (on) {
                put_pixel(x + col, y + row, fgc);
            } else if (opaque_bg) {
                put_pixel(x + col, y + row, bg);
            }
        }
    }
}

void draw_text(i32 x, i32 y, const char* s, u32 fgc, u32 bg, bool opaque_bg) {
    i32 cx = x;

    while (*s) {
        if (*s == '\n') {
            cx = x;
            y += FONT_HEIGHT;
            s++;
            continue;
        }

        draw_char(cx, y, *s, fgc, bg, opaque_bg);
        cx += FONT_WIDTH;
        s++;
    }
}

int char_width() {
    return FONT_WIDTH;
}

int char_height() {
    return FONT_HEIGHT;
}

void draw_bitmap_1bpp(
    i32 x,
    i32 y,
    const u8* bits,
    int w,
    int h,
    int stride,
    u32 fgc
) {
    if (!bits) return;

    for (int row = 0; row < h; row++) {
        const u8* rowptr = bits + row * stride;

        for (int col = 0; col < w; col++) {
            u8 byte = rowptr[col / 8];

            if (byte & (0x80 >> (col % 8))) {
                put_pixel(x + col, y + row, fgc);
            }
        }
    }
}

}