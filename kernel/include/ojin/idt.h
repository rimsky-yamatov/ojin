#pragma once
#include "ojin/types.h"

struct __attribute__((packed)) Registers {
    u32 ds;
    u32 edi, esi, ebp, esp_dummy, ebx, edx, ecx, eax;
    u32 int_no, err_code;
    u32 eip, cs, eflags, useresp, ss;
};

using isr_handler_t = void (*)(Registers*);

namespace idt {
    void init();
    void set_irq_handler(int irq, isr_handler_t handler);
}
