#include "ojin/pic.h"
namespace {
    constexpr u16 PIC1_CMD = 0x20, PIC1_DATA = 0x21;
    constexpr u16 PIC2_CMD = 0xA0, PIC2_DATA = 0xA1;
}
namespace pic {
void init() {
    u8 mask1 = inb(PIC1_DATA);
    u8 mask2 = inb(PIC2_DATA);
    outb(PIC1_CMD, 0x11); io_wait();
    outb(PIC2_CMD, 0x11); io_wait();
    outb(PIC1_DATA, 32); io_wait();
    outb(PIC2_DATA, 40); io_wait();
    outb(PIC1_DATA, 4); io_wait();
    outb(PIC2_DATA, 2); io_wait();
    outb(PIC1_DATA, 0x01); io_wait();
    outb(PIC2_DATA, 0x01); io_wait();
    outb(PIC1_DATA, mask1);
    outb(PIC2_DATA, mask2);
}
void send_eoi(u8 irq) {
    if (irq >= 8) outb(PIC2_CMD, 0x20);
    outb(PIC1_CMD, 0x20);
}
void set_mask(u8 irq) {
    u16 port = irq < 8 ? PIC1_DATA : PIC2_DATA;
    u8 line = irq < 8 ? irq : irq - 8;
    outb(port, inb(port) | (1 << line));
}
void clear_mask(u8 irq) {
    u16 port = irq < 8 ? PIC1_DATA : PIC2_DATA;
    u8 line = irq < 8 ? irq : irq - 8;
    outb(port, inb(port) & ~(1 << line));
}
}
