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
    void win_draw_rect(i32 win_id, i32 x, i32 y, i32 w, i32 h, u32 color);
    void win_draw_text(i32 win_id, i32 x, i32 y, const char* text, u32 color);
    void win_draw_line(i32 win_id, i32 x0, i32 y0, i32 x1, i32 y1, u32 color);
    void win_present(i32 win_id);
    bool poll_event(i32 win_id, SysEvent& out);
}
