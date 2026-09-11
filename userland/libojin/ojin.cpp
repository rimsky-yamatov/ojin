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

