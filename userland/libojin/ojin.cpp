#include "ojin.h"

namespace {
    inline u32 sc(u32 num, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0, u32 a4 = 0) {
        u32 ret;
        asm volatile("int $0x80" : "=a"(ret) : "a"(num), "b"(a1), "c"(a2), "d"(a3), "S"(a4) : "memory");
        return ret;
    }
}

namespace ojin {
[[noreturn]] void exit() { sc(SYS_EXIT); for (;;) {} }
void debug_print(const char* s) { sc(SYS_DEBUG_PRINT, (u32)s); }
void yield() { sc(SYS_YIELD); }
u32 get_ticks() { return sc(SYS_GET_TICKS); }

i32 win_create(i32 x, i32 y, i32 w, i32 h, const char* title) {
    struct Args { i32 x, y, w, h; } args{x, y, w, h};
    return (i32)sc(SYS_WIN_CREATE, (u32)&args, 0, 0, (u32)title);
}
void win_close(i32 win) { sc(SYS_WIN_CLOSE, (u32)win); }
void win_clear(i32 win, u32 color) { sc(SYS_WIN_CLEAR, (u32)win, color); }
void win_draw_rect(i32 win, i32 x, i32 y, i32 w, i32 h, u32 color) {
    struct Args { i32 x, y, w, h; u32 color; } args{x, y, w, h, color};
    sc(SYS_WIN_DRAW_RECT, (u32)win, (u32)&args);
}
void win_draw_text(i32 win, i32 x, i32 y, const char* text, u32 color) {
    struct Args { i32 x, y; u32 color; } args{x, y, color};
    sc(SYS_WIN_DRAW_TEXT, (u32)win, (u32)&args, (u32)text);
}
void win_draw_line(i32 win, i32 x0, i32 y0, i32 x1, i32 y1, u32 color) {
    struct Args { i32 x0, y0, x1, y1; u32 color; } args{x0, y0, x1, y1, color};
    sc(SYS_WIN_DRAW_LINE, (u32)win, (u32)&args);
}
void win_present(i32 win) { sc(SYS_WIN_PRESENT, (u32)win); }
bool win_poll_event(i32 win, SysEvent& out) { return sc(SYS_WIN_POLL_EVENT, (u32)win, (u32)&out) != 0; }

int fs_open(const char* path, bool create_if_missing) { return (int)(i32)sc(SYS_FS_OPEN, (u32)path, create_if_missing ? 1u : 0u); }
u32 fs_read(int fd, void* buf, u32 len) { return sc(SYS_FS_READ, (u32)fd, (u32)buf, len); }
u32 fs_write(int fd, const void* buf, u32 len) { return sc(SYS_FS_WRITE, (u32)fd, (u32)buf, len); }
void fs_close(int fd) { sc(SYS_FS_CLOSE, (u32)fd); }
void fs_seek(int fd, u32 offset) { sc(SYS_FS_SEEK, (u32)fd, offset); }
bool fs_readdir(const char* path, u32 index, SysDirEntry& out) { return sc(SYS_FS_READDIR, (u32)path, index, (u32)&out) != 0; }
bool fs_mkdir(const char* path) { return sc(SYS_FS_MKDIR, (u32)path) != 0; }
bool fs_remove(const char* path) { return sc(SYS_FS_REMOVE, (u32)path) != 0; }
bool fs_stat(const char* path, u32& type_out, u32& size_out) {
    u32 buf[2];
    bool ok = sc(SYS_FS_STAT, (u32)path, (u32)buf) != 0;
    if (ok) { type_out = buf[0]; size_out = buf[1]; }
    return ok;
}
bool fs_exists(const char* path) { return sc(SYS_FS_EXISTS, (u32)path) != 0; }
i32 exec(const char* path, const char* arg) { return (i32)sc(SYS_EXEC, (u32)path, (u32)arg); }
const char* launch_arg() { return (const char*)0x47000000; }
u32 rgb(u8 r, u8 g, u8 b) { return ((u32)r << 16) | ((u32)g << 8) | (u32)b; }
bool net_ping(const char* ip) { return sc(SYS_NET_PING, (u32)ip) != 0; }
void net_myip(char* out16) { sc(SYS_NET_MYIP, (u32)out16); }
i32 net_http_get(const char* ip, u16 port, const char* path, char* buf, u32 buf_size) {
    struct Args { u32 buf; u32 buf_size; } args{(u32)buf, buf_size};
    return (i32)sc(SYS_NET_HTTP_GET, (u32)ip, port, (u32)path, (u32)&args);
}
}
