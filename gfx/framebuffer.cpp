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

