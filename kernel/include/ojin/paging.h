#pragma once
#include "ojin/types.h"
#include "ojin/multiboot.h"

namespace paging {
    constexpr u32 PTE_PRESENT  = 1u << 0;
    constexpr u32 PTE_WRITABLE = 1u << 1;
    constexpr u32 PTE_USER     = 1u << 2;

    void init(const MultibootData& mb);
    u32 create_address_space();
    bool map_page(u32 page_dir_phys, u32 virt, u32 phys, u32 flags);
    void unmap_page(u32 page_dir_phys, u32 virt);
    void switch_address_space(u32 page_dir_phys);
    u32  current_address_space();
    u32  kernel_address_space();
}
