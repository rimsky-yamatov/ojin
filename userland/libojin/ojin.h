#pragma once
#include "types.h"
#include "syscall_defs.h"
#include "liteclib.h"

namespace ojin {
    [[noreturn]] void exit();
    void debug_print(const char* s);
    void yield();
    u32  get_ticks();
