#include "ojin/gdt.h"
#include "liteclib.h"

namespace {
struct __attribute__((packed)) GDTEntry { u16 limit_low; u16 base_low; u8 base_mid; u8 access; u8 granularity; u8 base_high; };
struct __attribute__((packed)) GDTPtr { u16 limit; u32 base; };
GDTEntry g_gdt[6];
