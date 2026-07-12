#pragma once
#include "ojin/types.h"

enum : u16 {
    SEL_KERNEL_CODE = 0x08,
    SEL_KERNEL_DATA = 0x10,
    SEL_USER_CODE   = 0x18 | 3,
    SEL_USER_DATA   = 0x20 | 3,
    SEL_TSS         = 0x28,
};

struct __attribute__((packed)) TSS {
    u32 prev_task;
    u32 esp0;
    u32 ss0;
    u32 esp1, ss1, esp2, ss2;
    u32 cr3, eip, eflags;
    u32 eax, ecx, edx, ebx, esp, ebp, esi, edi;
    u32 es, cs, ss, ds, fs, gs;
    u32 ldt;
    u16 trap;
    u16 iomap_base;
};

namespace gdt {
    void init();
    void set_kernel_stack(u32 esp0);
}
