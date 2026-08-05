#include "framebuffer.h"
#include "font8x16.h"
#include "ojin/heap.h"

namespace {
    u32* g_fb = nullptr;
    u32* g_backbuffer = nullptr;
