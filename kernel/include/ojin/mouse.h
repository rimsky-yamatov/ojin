#pragma once
#include "ojin/types.h"
struct MouseState { i32 x, y; bool left, right, middle; };
namespace mouse {
    void init(i32 screen_w, i32 screen_h);
    MouseState get_state();
}
