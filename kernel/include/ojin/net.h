#pragma once
#include "ojin/types.h"

namespace net {
    void init();
    void poll();
    u32  my_ip();
    bool ping(u32 dst_ip, u32 timeout_ticks);

