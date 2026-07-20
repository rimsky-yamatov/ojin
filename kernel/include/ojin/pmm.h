#pragma once
#include "ojin/types.h"
#include "ojin/multiboot.h"

namespace pmm {
    constexpr u32 FRAME_SIZE = 4096;
    void init(const MultibootData& mb);
    u32  alloc_frame();
    void free_frame(u32 phys_addr);
    u32  alloc_frames_contiguous(u32 count);
    u32  free_frame_count();
    u32  total_frame_count();
}
