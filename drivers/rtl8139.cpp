#include "ojin/rtl8139.h"
#include "ojin/pci.h"
#include "ojin/pmm.h"
#include "ojin/paging.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    constexpr u16 REG_IDR0 = 0x00, REG_TSD0 = 0x10, REG_TSAD0 = 0x20, REG_RBSTART = 0x30,
                   REG_CAPR = 0x38, REG_CBR = 0x3A, REG_CMD = 0x37, REG_IMR = 0x3C, REG_ISR = 0x3E,
