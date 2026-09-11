#pragma once
#include "types.h"
#include "syscall_defs.h"
#include "liteclib.h"

namespace ojin {
    [[noreturn]] void exit();
    void debug_print(const char* s);
    void yield();
    u32  get_ticks();
    i32  win_create(i32 x, i32 y, i32 w, i32 h, const char* title);
    void win_close(i32 win);
    void win_clear(i32 win, u32 color);
