#pragma once
#include "ojin/types.h"

struct MemRegion { u64 base; u64 length; bool usable; };
struct FramebufferInfo { u64 addr; u32 pitch; u32 width; u32 height; u8 bpp; bool valid; };
struct MultibootData {
    static constexpr int MAX_REGIONS = 32;
    MemRegion regions[MAX_REGIONS];
    int region_count;
    FramebufferInfo fb;
    u64 highest_usable_addr;
};

namespace multiboot {
    const MultibootData& parse(u32 mb_info_addr);
    const MultibootData& get();
}
