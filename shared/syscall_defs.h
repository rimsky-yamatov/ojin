#pragma once
#include <stdint.h>

constexpr int OJIN_MAX_PATH = 256;
enum : uint32_t { OJIN_TYPE_FILE = 1, OJIN_TYPE_DIR = 2 };

enum SyscallNo : uint32_t {
    SYS_EXIT = 0, SYS_DEBUG_PRINT = 1, SYS_YIELD = 2, SYS_GET_TICKS = 3,
    SYS_WIN_CREATE = 10, SYS_WIN_CLEAR = 11, SYS_WIN_DRAW_RECT = 12, SYS_WIN_DRAW_TEXT = 13,
    SYS_WIN_PRESENT = 14, SYS_WIN_POLL_EVENT = 15, SYS_WIN_CLOSE = 16, SYS_WIN_DRAW_LINE = 17,
