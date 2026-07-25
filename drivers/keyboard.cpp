#include "ojin/keyboard.h"
#include "ojin/idt.h"

namespace {
    constexpr u16 KBD_DATA = 0x60;
    const char unshifted[0x54] = {
        0,27,'1','2','3','4','5','6','7','8','9','0','-','=',0,0,
