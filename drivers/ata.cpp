#include "ojin/ata.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    constexpr u16 IO = 0x1F0, CTRL = 0x3F6;
    constexpr u16 REG_DATA=IO+0, REG_ERROR=IO+1, REG_SECCOUNT=IO+2, REG_LBA_LO=IO+3, REG_LBA_MID=IO+4, REG_LBA_HI=IO+5, REG_DRIVE=IO+6, REG_STATUS=IO+7, REG_COMMAND=IO+7;
