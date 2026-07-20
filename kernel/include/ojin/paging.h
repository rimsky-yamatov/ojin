#pragma once
#include "ojin/types.h"
#include "ojin/multiboot.h"

namespace paging {
    constexpr u32 PTE_PRESENT  = 1u << 0;
    constexpr u32 PTE_WRITABLE = 1u << 1;
    constexpr u32 PTE_USER     = 1u << 2;

