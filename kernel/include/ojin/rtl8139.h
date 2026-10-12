#pragma once
#include "ojin/types.h"

namespace rtl8139 {
    bool init();
    void get_mac(u8 mac[6]);
    bool send(const void* data, u16 len);
