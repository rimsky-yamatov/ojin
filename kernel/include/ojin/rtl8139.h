#pragma once
#include "ojin/types.h"

namespace rtl8139 {
    bool init();
    void get_mac(u8 mac[6]);
    bool send(const void* data, u16 len);
    using rx_callback_t = void (*)(const u8* frame, u16 len);
    void set_rx_callback(rx_callback_t cb);
    void poll();
}
