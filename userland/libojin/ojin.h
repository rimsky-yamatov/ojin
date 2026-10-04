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
    void win_draw_rect(i32 win, i32 x, i32 y, i32 w, i32 h, u32 color);
    void win_draw_text(i32 win, i32 x, i32 y, const char* text, u32 color);
    void win_draw_line(i32 win, i32 x0, i32 y0, i32 x1, i32 y1, u32 color);
    void win_present(i32 win);
    bool win_poll_event(i32 win, SysEvent& out);
    int  fs_open(const char* path, bool create_if_missing);
    u32  fs_read(int fd, void* buf, u32 len);
    u32  fs_write(int fd, const void* buf, u32 len);
    void fs_close(int fd);
    void fs_seek(int fd, u32 offset);
    bool fs_readdir(const char* path, u32 index, SysDirEntry& out);
    bool fs_mkdir(const char* path);
    bool fs_remove(const char* path);
    bool fs_stat(const char* path, u32& type_out, u32& size_out);
    bool fs_exists(const char* path);
    i32 exec(const char* path, const char* arg = nullptr);
    const char* launch_arg();
    u32 rgb(u8 r, u8 g, u8 b);
    bool net_ping(const char* ip);
    void net_myip(char* out16);
    i32 net_http_get(const char* ip, u16 port, const char* path, char* buf, u32 buf_size);
}
