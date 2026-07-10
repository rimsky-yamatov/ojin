#include "ojin/serial.h"
#include "liteclib.h"
namespace {
    constexpr u16 COM1 = 0x3F8;
    bool tx_empty() { return inb(COM1 + 5) & 0x20; }
}
namespace serial {
void init() {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x03);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
}
void putc(char c) {
    if (c == '\n') putc('\r');
    while (!tx_empty()) {}
    outb(COM1, (u8)c);
}
void puts(const char* s) { while (*s) putc(*s++); }
void printf(const char* fmt, ...) {
    char buf[512];
    __builtin_va_list args;
    __builtin_va_start(args, fmt);
    kvsnprintf(buf, sizeof(buf), fmt, args);
    __builtin_va_end(args);
    puts(buf);
}
    // TODO: finish this
