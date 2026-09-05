#pragma once
#include <stdint.h>

constexpr int OJIN_MAX_PATH = 256;
enum : uint32_t { OJIN_TYPE_FILE = 1, OJIN_TYPE_DIR = 2 };

enum SyscallNo : uint32_t {
    SYS_EXIT = 0, SYS_DEBUG_PRINT = 1, SYS_YIELD = 2, SYS_GET_TICKS = 3,
    SYS_WIN_CREATE = 10, SYS_WIN_CLEAR = 11, SYS_WIN_DRAW_RECT = 12, SYS_WIN_DRAW_TEXT = 13,
    SYS_WIN_PRESENT = 14, SYS_WIN_POLL_EVENT = 15, SYS_WIN_CLOSE = 16, SYS_WIN_DRAW_LINE = 17,
    SYS_FS_OPEN = 20, SYS_FS_READ = 21, SYS_FS_WRITE = 22, SYS_FS_CLOSE = 23, SYS_FS_SEEK = 24,
    SYS_FS_READDIR = 25, SYS_FS_MKDIR = 26, SYS_FS_REMOVE = 27, SYS_FS_STAT = 28, SYS_FS_EXISTS = 29,
    SYS_EXEC = 30,
    SYS_NET_PING = 40, SYS_NET_MYIP = 41, SYS_NET_HTTP_GET = 42,
};

struct SysDirEntry { char name[28]; uint32_t type; };
struct SysEvent {
    uint32_t kind;
    char key_ascii; uint8_t key_special; uint8_t key_pressed;
    uint8_t key_shift, key_ctrl, key_alt;
    int32_t mouse_x, mouse_y;
    uint8_t mouse_left, mouse_right, mouse_middle;
};
enum { EVT_NONE = 0, EVT_KEY = 1, EVT_MOUSE = 2 };
enum : uint8_t { OJIN_KEY_NONE=0, OJIN_KEY_ENTER, OJIN_KEY_BACKSPACE, OJIN_KEY_TAB, OJIN_KEY_ESCAPE,
    OJIN_KEY_UP, OJIN_KEY_DOWN, OJIN_KEY_LEFT, OJIN_KEY_RIGHT, OJIN_KEY_DELETE, OJIN_KEY_HOME, OJIN_KEY_END };
