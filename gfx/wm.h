#pragma once
#include "ojin/types.h"
#include "syscall_defs.h"
namespace wm {
    void init();
    void tick();
    i32  create_window(u32 owner_pid, i32 x, i32 y, i32 w, i32 h, const char* title);
    void close_window(i32 win_id);
    void close_all_owned_by(u32 pid);
    void win_clear(i32 win_id, u32 color);
