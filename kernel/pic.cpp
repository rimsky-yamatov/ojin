#include "ojin/pic.h"
namespace {
    constexpr u16 PIC1_CMD = 0x20, PIC1_DATA = 0x21;
    constexpr u16 PIC2_CMD = 0xA0, PIC2_DATA = 0xA1;
}
namespace pic {
