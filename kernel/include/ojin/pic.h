#pragma once
#include "ojin/types.h"
namespace pic {
    void init();
    void send_eoi(u8 irq);
    void set_mask(u8 irq);
    void clear_mask(u8 irq);
}
