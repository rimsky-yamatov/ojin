#include "ojin/heap.h"
#include "ojin/memlayout.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    constexpr u32 MAGIC = 0x4F4A4B48;
    constexpr u32 ALIGN = 16;
    struct BlockHeader { u32 magic; u32 size; bool free; BlockHeader* next; BlockHeader* prev; };
    BlockHeader* g_head = nullptr;
    u32 g_bytes_free = 0;
    u32 g_bytes_total = 0;
    inline u32 align_up(u32 n, u32 a) { return (n + a - 1) & ~(a - 1); }
