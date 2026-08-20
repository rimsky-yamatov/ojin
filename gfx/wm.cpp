#include "wm.h"
#include "framebuffer.h"
#include "font8x16.h"
#include "ojin/keyboard.h"
#include "ojin/mouse.h"
#include "ojin/heap.h"
#include "ojin/fs.h"
#include "ojin/process.h"
#include "liteclib.h"

namespace {
    constexpr int MAX_WINDOWS = 16;
    constexpr i32 TITLEBAR_H = 22, TASKBAR_H = 30;
