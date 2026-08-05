#pragma once
#include "ojin/types.h"
#include "ojin/multiboot.h"

namespace fb {
    void init(const FramebufferInfo& info);
    u32  width();
