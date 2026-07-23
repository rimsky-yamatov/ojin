#include "ojin/paging.h"
#include "ojin/pmm.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    u32 g_kernel_pgdir_phys = 0;
    u32 g_current_pgdir_phys = 0;
    inline u32* pd_ptr(u32 phys) { return (u32*)phys; }
    inline u32* pt_ptr(u32 phys) { return (u32*)phys; }
    u32 alloc_table_frame() {
        u32 f = pmm::alloc_frame();
        if (f) memset((void*)f, 0, pmm::FRAME_SIZE);
        return f;
    }
    bool do_map(u32 pgdir_phys, u32 virt, u32 phys, u32 flags) {
        u32* pd = pd_ptr(pgdir_phys);
        u32 pdi = virt >> 22;
        u32 pti = (virt >> 12) & 0x3FF;
        if (!(pd[pdi] & paging::PTE_PRESENT)) {
            u32 pt_phys = alloc_table_frame();
            if (!pt_phys) return false;
            pd[pdi] = pt_phys | paging::PTE_PRESENT | paging::PTE_WRITABLE | (flags & paging::PTE_USER);
        } else if ((flags & paging::PTE_USER) && !(pd[pdi] & paging::PTE_USER)) {
            pd[pdi] |= paging::PTE_USER;
        }
        u32* pt = pt_ptr(pd[pdi] & ~0xFFFu);
        pt[pti] = (phys & ~0xFFFu) | flags | paging::PTE_PRESENT;
        return true;
    }
}

namespace paging {
void init(const MultibootData& mb) {
    g_kernel_pgdir_phys = alloc_table_frame();
    u32 ram_limit = pmm::total_frame_count() * pmm::FRAME_SIZE;
    u32 ram_limit_aligned = (ram_limit + 0x3FFFFF) & ~0x3FFFFFu;
    for (u32 addr = 0; addr < ram_limit_aligned; addr += pmm::FRAME_SIZE) do_map(g_kernel_pgdir_phys, addr, addr, PTE_WRITABLE);
    if (mb.fb.valid) {
        u32 fb_start = (u32)(mb.fb.addr) & ~0xFFFu;
        u32 fb_bytes = mb.fb.pitch * mb.fb.height;
        u32 fb_end = ((u32)(mb.fb.addr) + fb_bytes + 0xFFF) & ~0xFFFu;
        for (u32 addr = fb_start; addr < fb_end; addr += pmm::FRAME_SIZE) do_map(g_kernel_pgdir_phys, addr, addr, PTE_WRITABLE);
        serial::printf("[ojin] paging: framebuffer mapped [%x-%x)\n", fb_start, fb_end);
    }
    g_current_pgdir_phys = g_kernel_pgdir_phys;
    asm volatile("mov %0, %%cr3" : : "r"(g_kernel_pgdir_phys) : "memory");
    u32 cr0; asm volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000u;
    asm volatile("mov %0, %%cr0" : : "r"(cr0) : "memory");
    serial::printf("[ojin] paging: identity-mapped [0-%x), enabled, cr3=%x\n", ram_limit_aligned, g_kernel_pgdir_phys);
}
u32 create_address_space() {
    u32 new_pd_phys = alloc_table_frame();
    if (!new_pd_phys) return 0;
    memcpy(pd_ptr(new_pd_phys), pd_ptr(g_kernel_pgdir_phys), pmm::FRAME_SIZE);
    return new_pd_phys;
}
bool map_page(u32 page_dir_phys, u32 virt, u32 phys, u32 flags) {
    bool ok = do_map(page_dir_phys, virt, phys, flags);
    if (ok && page_dir_phys == g_current_pgdir_phys) asm volatile("invlpg (%0)" : : "r"(virt) : "memory");
    return ok;
}
void unmap_page(u32 page_dir_phys, u32 virt) {
    u32* pd = pd_ptr(page_dir_phys);
    u32 pdi = virt >> 22;
    if (!(pd[pdi] & PTE_PRESENT)) return;
    u32* pt = pt_ptr(pd[pdi] & ~0xFFFu);
    pt[(virt >> 12) & 0x3FF] = 0;
    if (page_dir_phys == g_current_pgdir_phys) asm volatile("invlpg (%0)" : : "r"(virt) : "memory");
}
void switch_address_space(u32 page_dir_phys) {
    if (page_dir_phys == g_current_pgdir_phys) return;
    g_current_pgdir_phys = page_dir_phys;
    asm volatile("mov %0, %%cr3" : : "r"(page_dir_phys) : "memory");
}
u32 current_address_space() { return g_current_pgdir_phys; }
u32 kernel_address_space() { return g_kernel_pgdir_phys; }
}
