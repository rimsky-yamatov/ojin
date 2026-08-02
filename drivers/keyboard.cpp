#include "ojin/keyboard.h"
#include "ojin/idt.h"

namespace {
    constexpr u16 KBD_DATA = 0x60;
    const char unshifted[0x54] = {
        0,27,'1','2','3','4','5','6','7','8','9','0','-','=',0,0,
        'q','w','e','r','t','y','u','i','o','p','[',']',0,0,'a','s',
        'd','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v',
        'b','n','m',',','.','/',0,'*',0,' ',0,
        0,0,0,0,0,0,0,0,0,0,0,0,
        '7','8','9','-','4','5','6','+','1','2','3','0','.'
    };
    const char shifted[0x54] = {
        0,27,'!','@','#','$','%','^','&','*','(',')','_','+',0,0,
        'Q','W','E','R','T','Y','U','I','O','P','{','}',0,0,'A','S',
        'D','F','G','H','J','K','L',':','"','~',0,'|','Z','X','C','V',
        'B','N','M','<','>','?',0,'*',0,' ',0,
        0,0,0,0,0,0,0,0,0,0,0,0,
        '7','8','9','-','4','5','6','+','1','2','3','0','.'
    };
    constexpr int QUEUE_CAP = 64;
    KeyEvent g_queue[QUEUE_CAP];
    int g_head = 0, g_tail = 0;
    bool g_shift = false, g_ctrl = false, g_alt = false;
    bool g_extended = false;

    void push(const KeyEvent& ev) {
        int next = (g_tail + 1) % QUEUE_CAP;
        if (next == g_head) return;
        g_queue[g_tail] = ev; g_tail = next;
    }
    void handle_extended(u8 code, bool released) {
        KeyEvent ev{}; ev.pressed = !released; ev.shift = g_shift; ev.ctrl = g_ctrl; ev.alt = g_alt;
        switch (code) {
            case 0x48: ev.special = KEY_UP; break;
            case 0x50: ev.special = KEY_DOWN; break;
            case 0x4B: ev.special = KEY_LEFT; break;
            case 0x4D: ev.special = KEY_RIGHT; break;
            case 0x53: ev.special = KEY_DELETE; break;
            case 0x47: ev.special = KEY_HOME; break;
            case 0x4F: ev.special = KEY_END; break;
            case 0x1D: g_ctrl = !released; return;
            case 0x38: g_alt = !released; return;
            default: return;
        }
        push(ev);
    }
    void on_irq1(Registers*) {
        u8 code = inb(KBD_DATA);
        if (code == 0xE0) { g_extended = true; return; }
        if (g_extended) { g_extended = false; handle_extended(code & 0x7F, code & 0x80); return; }
        bool released = code & 0x80;
        u8 make = code & 0x7F;
        if (make == 0x2A || make == 0x36) { g_shift = !released; return; }
        if (make == 0x1D) { g_ctrl = !released; return; }
        if (make == 0x38) { g_alt = !released; return; }
        KeyEvent ev{}; ev.pressed = !released; ev.shift = g_shift; ev.ctrl = g_ctrl; ev.alt = g_alt;
        switch (make) {
            case 0x0E: ev.special = KEY_BACKSPACE; break;
            case 0x0F: ev.special = KEY_TAB; break;
            case 0x1C: ev.special = KEY_ENTER; break;
            case 0x01: ev.special = KEY_ESCAPE; break;
            default: if (make < sizeof(unshifted)) ev.ascii = g_shift ? shifted[make] : unshifted[make];
        }
        if (ev.ascii == 0 && ev.special == KEY_NONE) return;
        push(ev);
    }
}
namespace keyboard {
void init() { idt::set_irq_handler(1, on_irq1); }
bool poll_event(KeyEvent& out) {
    if (g_head == g_tail) return false;
    out = g_queue[g_head]; g_head = (g_head + 1) % QUEUE_CAP;
    return true;
}
}
