#pragma once
#include "ojin/types.h"
namespace serial {
    void init();
    void putc(char c);
    void puts(const char* s);
    void printf(const char* fmt, ...);
}
