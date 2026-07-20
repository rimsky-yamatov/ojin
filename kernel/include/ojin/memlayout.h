#pragma once
#include "ojin/types.h"
namespace memlayout {
    constexpr u32 KERNEL_HEAP_START = 0x00400000;
    constexpr u32 KERNEL_HEAP_SIZE  = 0x01000000;
    constexpr u32 KERNEL_HEAP_END   = KERNEL_HEAP_START + KERNEL_HEAP_SIZE;
}
