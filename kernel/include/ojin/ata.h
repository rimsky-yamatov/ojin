#pragma once
#include "ojin/types.h"
namespace ata {
    constexpr u32 SECTOR_SIZE = 512;
    bool init();
    bool read_sectors(u32 lba, u32 count, void* buf);
