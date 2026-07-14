#include "ojin/idt.h"
#include "ojin/gdt.h"
#include "ojin/pic.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
struct __attribute__((packed)) IDTEntry { u16 base_low; u16 sel; u8 always0; u8 flags; u16 base_high; };
struct __attribute__((packed)) IDTPtr { u16 limit; u32 base; };
IDTEntry g_idt[256];
IDTPtr g_idt_ptr;
isr_handler_t g_irq_handlers[16] = {};
schedule_hook_t g_schedule_hook = nullptr;

void set_gate(int n, u32 base, u16 sel, u8 flags) {
    g_idt[n].base_low = base & 0xFFFF;
    g_idt[n].base_high = (base >> 16) & 0xFFFF;
    g_idt[n].sel = sel;
    g_idt[n].always0 = 0;
    g_idt[n].flags = flags;
}
const char* exception_name(u32 n) {
    static const char* names[] = {
        "Divide-by-zero","Debug","NMI","Breakpoint","Overflow","Bound range exceeded",
        "Invalid opcode","Device not available","Double fault","Coprocessor segment overrun",
        "Invalid TSS","Segment not present","Stack-segment fault","General protection fault",
        "Page fault","Reserved","x87 FP exception","Alignment check","Machine check",
        "SIMD FP exception","Virtualization exception","Control protection exception"
    };
    if (n < sizeof(names)/sizeof(names[0])) return names[n];
    return "Unknown exception";
}
}

