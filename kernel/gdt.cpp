#include "ojin/gdt.h"
#include "liteclib.h"

namespace {
struct __attribute__((packed)) GDTEntry { u16 limit_low; u16 base_low; u8 base_mid; u8 access; u8 granularity; u8 base_high; };
struct __attribute__((packed)) GDTPtr { u16 limit; u32 base; };
GDTEntry g_gdt[6];
GDTPtr g_gdt_ptr;
TSS g_tss;
void set_entry(int i, u32 base, u32 limit, u8 access, u8 gran) {
    g_gdt[i].base_low = base & 0xFFFF;
    g_gdt[i].base_mid = (base >> 16) & 0xFF;
    g_gdt[i].base_high = (base >> 24) & 0xFF;
    g_gdt[i].limit_low = limit & 0xFFFF;
    g_gdt[i].granularity = (gran & 0xF0) | ((limit >> 16) & 0x0F);
    g_gdt[i].access = access;
}
}

extern "C" void gdt_flush(u32 gdtr_addr);
extern "C" void tss_flush();

namespace gdt {
void init() {
    g_gdt_ptr.limit = sizeof(g_gdt) - 1;
    g_gdt_ptr.base = (u32)&g_gdt;
    set_entry(0, 0, 0, 0, 0);
    set_entry(1, 0, 0xFFFFFFFF, 0x9A, 0xC0);
    set_entry(2, 0, 0xFFFFFFFF, 0x92, 0xC0);
    set_entry(3, 0, 0xFFFFFFFF, 0xFA, 0xC0);
    set_entry(4, 0, 0xFFFFFFFF, 0xF2, 0xC0);

    memset(&g_tss, 0, sizeof(g_tss));
    g_tss.ss0 = SEL_KERNEL_DATA;
    g_tss.esp0 = 0;
    g_tss.iomap_base = sizeof(TSS);
    g_tss.cs = SEL_KERNEL_CODE;
    g_tss.ss = g_tss.ds = g_tss.es = g_tss.fs = g_tss.gs = SEL_KERNEL_DATA;

    u32 tss_base = (u32)&g_tss;
    u32 tss_limit = tss_base + sizeof(TSS);
    set_entry(5, tss_base, tss_limit, 0xE9, 0x00);

    gdt_flush((u32)&g_gdt_ptr);
    tss_flush();
}
void set_kernel_stack(u32 esp0) { g_tss.esp0 = esp0; }
}
