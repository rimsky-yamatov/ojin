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
    void draw_progress_bar(i32 x, i32 y, i32 w, i32 h, u32 track_col, u32 seg_col, i32 phase) {
        fb::fill_rect(x, y, w, h, track_col);
        fb::draw_rect(x - 1, y - 1, w + 2, h + 2, seg_col);
        i32 seg_w = w / 5, travel = w - seg_w;
        i32 t = phase % (travel * 2);
        i32 pos = (t < travel) ? t : (travel * 2 - t);
        for (int i = 0; i < 3; i++) {
            i32 sx = x + pos + i * (seg_w / 2);
            if (sx + seg_w / 3 > x && sx < x + w) {
                i32 draw_x = sx < x ? x : sx;
                i32 draw_w = seg_w / 3;
                if (draw_x + draw_w > x + w) draw_w = x + w - draw_x;
                if (draw_w > 0) fb::fill_rect(draw_x, y, draw_w, h, seg_col);
            }
        }
    }
}
namespace splash {
void show() {
    const u32 bg = fb::rgb(8, 10, 18), accent = fb::rgb(224, 172, 62), dim = fb::rgb(120, 128, 145), line = fb::rgb(50, 56, 74);
    const u32 bar_track = fb::rgb(30, 33, 44), bar_seg = fb::rgb(224, 172, 62);
    fb::clear(bg);
    int scale = 3, logo_gap = 18;
    int total_w = LOGO_OU_W * scale + logo_gap + LOGO_SHIN_W * scale;
    int total_h = LOGO_OU_H * scale;
    i32 cx = (i32)fb::width() / 2, cy = (i32)fb::height() / 2 - 40;
    i32 lx = cx - total_w / 2, ly = cy - total_h / 2;
    draw_bitmap_scaled(lx, ly, LOGO_OU_BITS, LOGO_OU_W, LOGO_OU_H, LOGO_OU_STRIDE, accent, scale);
    draw_bitmap_scaled(lx + LOGO_OU_W * scale + logo_gap, ly, LOGO_SHIN_BITS, LOGO_SHIN_W, LOGO_SHIN_H, LOGO_SHIN_STRIDE, accent, scale);
    const char* subtitle = "O J I N";
    int sub_w = (int)(8 * fb::char_width()) - fb::char_width();
    fb::draw_text(cx - sub_w / 2, ly + total_h + 24, subtitle, dim, bg, false);
    int line_w = 220;
    fb::fill_rect(cx - line_w / 2, ly + total_h + 56, line_w, 1, line);
    const char* tag = "a self-made operating system";
    int tag_w = 29 * fb::char_width();
    fb::draw_text(cx - tag_w / 2, ly + total_h + 70, tag, line, bg, false);
    i32 bar_w = 200, bar_h = 8, bar_x = cx - bar_w / 2, bar_y = ly + total_h + 104;
    u64 start = pit::ticks(); i32 phase = 0;
    while (pit::ticks() - start < 180) {
        draw_progress_bar(bar_x, bar_y, bar_w, bar_h, bar_track, bar_seg, phase);
        phase += 4;
        u64 frame_start = pit::ticks();
        while (pit::ticks() - frame_start < 3) asm volatile("hlt");
    }
}
}
