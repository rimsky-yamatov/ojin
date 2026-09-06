#pragma once
#include "ojin/types.h"
struct LoadedElf { u32 entry_point; u32 page_dir_phys; bool ok; };
namespace elf { LoadedElf load(const void* data, u32 size); }
