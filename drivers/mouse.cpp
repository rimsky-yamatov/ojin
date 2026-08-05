#include "ojin/mouse.h"
#include "ojin/idt.h"

namespace {
    constexpr u16 PS2_DATA = 0x60, PS2_STATUS = 0x64, PS2_CMD = 0x64;
    void wait_write() { for (int i = 0; i < 100000; i++) if (!(inb(PS2_STATUS) & 0x02)) return; }
    void wait_read() { for (int i = 0; i < 100000; i++) if (inb(PS2_STATUS) & 0x01) return; }
    void mouse_write(u8 val) { wait_write(); outb(PS2_CMD, 0xD4); wait_write(); outb(PS2_DATA, val); }
    u8 mouse_read() { wait_read(); return inb(PS2_DATA); }

    u8 g_packet[3]; int g_packet_idx = 0;
    MouseState g_state;
    i32 g_screen_w = 1024, g_screen_h = 768;

    void on_irq12(Registers*) {
        u8 data = inb(PS2_DATA);
        if (g_packet_idx == 0 && !(data & 0x08)) return;
        g_packet[g_packet_idx++] = data;
        if (g_packet_idx < 3) return;
        g_packet_idx = 0;
        u8 flags = g_packet[0];
        i32 dx = g_packet[1], dy = g_packet[2];
        if (flags & 0x10) dx -= 256;
        if (flags & 0x20) dy -= 256;
        dy = -dy;
        g_state.x += dx; g_state.y += dy;
        if (g_state.x < 0) g_state.x = 0;
        if (g_state.y < 0) g_state.y = 0;
        if (g_state.x >= g_screen_w) g_state.x = g_screen_w - 1;
        if (g_state.y >= g_screen_h) g_state.y = g_screen_h - 1;
        g_state.left = flags & 0x01; g_state.right = flags & 0x02; g_state.middle = flags & 0x04;
    }
}
namespace mouse {
void init(i32 screen_w, i32 screen_h) {
    g_screen_w = screen_w; g_screen_h = screen_h;
    g_state.x = screen_w / 2; g_state.y = screen_h / 2;
    wait_write(); outb(PS2_CMD, 0xA8);
    wait_write(); outb(PS2_CMD, 0x20);
    u8 status = mouse_read();
    status |= 0x02; status &= ~0x20u;
    wait_write(); outb(PS2_CMD, 0x60);
    wait_write(); outb(PS2_DATA, status);
    mouse_write(0xF6); mouse_read();
    mouse_write(0xF4); mouse_read();
    idt::set_irq_handler(12, on_irq12);
}
MouseState get_state() { return g_state; }
}
