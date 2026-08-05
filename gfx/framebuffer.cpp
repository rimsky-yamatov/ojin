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
