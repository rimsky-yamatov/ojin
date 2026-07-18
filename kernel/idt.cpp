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

extern "C" {
void isr0();void isr1();void isr2();void isr3();void isr4();void isr5();void isr6();void isr7();void isr8();void isr9();
void isr10();void isr11();void isr12();void isr13();void isr14();void isr15();void isr16();void isr17();void isr18();void isr19();
void isr20();void isr21();void isr22();void isr23();void isr24();void isr25();void isr26();void isr27();void isr28();void isr29();
void isr30();void isr31();
void isr128();
void irq0();void irq1();void irq2();void irq3();void irq4();void irq5();void irq6();void irq7();
void irq8();void irq9();void irq10();void irq11();void irq12();void irq13();void irq14();void irq15();
u32 syscall_dispatch(Registers* regs);
}

namespace idt {
void init() {
    g_idt_ptr.limit = sizeof(g_idt) - 1;
    g_idt_ptr.base = (u32)&g_idt;
    memset(&g_idt, 0, sizeof(g_idt));
    void (*isr_table[32])() = { isr0,isr1,isr2,isr3,isr4,isr5,isr6,isr7,isr8,isr9,isr10,isr11,isr12,isr13,isr14,isr15,
                                 isr16,isr17,isr18,isr19,isr20,isr21,isr22,isr23,isr24,isr25,isr26,isr27,isr28,isr29,isr30,isr31 };
    for (int i = 0; i < 32; i++) set_gate(i, (u32)isr_table[i], SEL_KERNEL_CODE, 0x8E);
    void (*irq_table[16])() = { irq0,irq1,irq2,irq3,irq4,irq5,irq6,irq7,irq8,irq9,irq10,irq11,irq12,irq13,irq14,irq15 };
    for (int i = 0; i < 16; i++) set_gate(32 + i, (u32)irq_table[i], SEL_KERNEL_CODE, 0x8E);
    set_gate(128, (u32)isr128, SEL_KERNEL_CODE, 0xEE);
    asm volatile("lidt (%0)" : : "r"(&g_idt_ptr));
}
void set_irq_handler(int irq, isr_handler_t handler) { if (irq >= 0 && irq < 16) g_irq_handlers[irq] = handler; }
}

void idt_set_schedule_hook(schedule_hook_t hook) { g_schedule_hook = hook; }

extern "C" u32 isr_handler_dispatch(Registers* regs) {
    if (regs->int_no == 128) return syscall_dispatch(regs);
    if (regs->int_no < 32) {
        serial::printf("\n[ojin] !!! PANIC: CPU exception %d (%s)\n", regs->int_no, exception_name(regs->int_no));
        serial::printf("[ojin]   err=%x eip=%x cs=%x eflags=%x\n", regs->err_code, regs->eip, regs->cs, regs->eflags);
        serial::printf("[ojin]   eax=%x ebx=%x ecx=%x edx=%x\n", regs->eax, regs->ebx, regs->ecx, regs->edx);
        serial::printf("[ojin]   esi=%x edi=%x ebp=%x\n", regs->esi, regs->edi, regs->ebp);
        if (regs->int_no == 14) {
            u32 cr2; asm volatile("mov %%cr2, %0" : "=r"(cr2));
            serial::printf("[ojin]   page fault addr (cr2)=%x [%s%s%s]\n", cr2,
                (regs->err_code & 1) ? "present " : "not-present ",
                (regs->err_code & 2) ? "write " : "read ",
                (regs->err_code & 4) ? "user" : "supervisor");
        }
        serial::printf("[ojin] KERNEL_PANIC_HALT\n");
        asm volatile("cli");
        for (;;) asm volatile("hlt");
    }
    return (u32)regs;
}

extern "C" u32 irq_handler_dispatch(Registers* regs) {
    u32 irq = regs->int_no - 32;
    if (irq < 16 && g_irq_handlers[irq]) g_irq_handlers[irq](regs);
    pic::send_eoi((u8)irq);
    if (irq == 0 && g_schedule_hook) return g_schedule_hook((u32)regs);
    return (u32)regs;
}
