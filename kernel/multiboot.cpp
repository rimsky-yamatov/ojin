#include "ojin/multiboot.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
struct __attribute__((packed)) TagHeader { u32 type; u32 size; };
struct __attribute__((packed)) MmapEntry { u64 base_addr; u64 length; u32 type; u32 reserved; };
MultibootData g_data;
}

