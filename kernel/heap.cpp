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
    void* block_data(BlockHeader* b) { return (void*)((u8*)b + sizeof(BlockHeader)); }
    BlockHeader* data_block(void* p) { return (BlockHeader*)((u8*)p - sizeof(BlockHeader)); }
    void split_block(BlockHeader* b, u32 needed_total) {
        u32 remainder = b->size - needed_total;
        if (remainder <= sizeof(BlockHeader) + ALIGN) return;
        BlockHeader* nb = (BlockHeader*)((u8*)b + needed_total);
        nb->magic = MAGIC; nb->size = remainder; nb->free = true;
        nb->next = b->next; nb->prev = b;
        if (b->next) b->next->prev = nb;
        b->next = nb;
        b->size = needed_total;
    }
}

namespace heap {
void init() {
    g_head = (BlockHeader*)memlayout::KERNEL_HEAP_START;
    g_head->magic = MAGIC; g_head->size = memlayout::KERNEL_HEAP_SIZE; g_head->free = true;
    g_head->next = nullptr; g_head->prev = nullptr;
    g_bytes_total = memlayout::KERNEL_HEAP_SIZE;
    g_bytes_free = memlayout::KERNEL_HEAP_SIZE;
    serial::printf("[ojin] heap: arena [%x-%x) (%d MB)\n", memlayout::KERNEL_HEAP_START, memlayout::KERNEL_HEAP_END, memlayout::KERNEL_HEAP_SIZE/(1024*1024));
}
void* kmalloc(u32 size) {
    if (size == 0) return nullptr;
    u32 needed = align_up(sizeof(BlockHeader) + size, ALIGN);
    for (BlockHeader* b = g_head; b; b = b->next) {
        if (b->magic != MAGIC) {
            serial::printf("[ojin] PANIC: heap corruption at %x\n", (u32)b);
            asm volatile("cli"); for (;;) asm volatile("hlt");
        }
        if (b->free && b->size >= needed) {
            split_block(b, needed);
            b->free = false;
            g_bytes_free -= b->size;
            return block_data(b);
        }
    }
    serial::printf("[ojin] heap: OOM requesting %d bytes (free=%d)\n", size, g_bytes_free);
    return nullptr;
}
void kfree(void* ptr) {
    if (!ptr) return;
    BlockHeader* b = data_block(ptr);
    if (b->magic != MAGIC) {
        serial::printf("[ojin] PANIC: kfree on bad pointer %x\n", (u32)ptr);
        asm volatile("cli"); for (;;) asm volatile("hlt");
    }
    if (b->free) return;
    b->free = true;
    g_bytes_free += b->size;
    if (b->next && b->next->free) {
        BlockHeader* n = b->next;
        b->size += n->size; b->next = n->next;
        if (n->next) n->next->prev = b;
    }
    if (b->prev && b->prev->free) {
        BlockHeader* p = b->prev;
        p->size += b->size; p->next = b->next;
        if (b->next) b->next->prev = p;
    }
}
u32 bytes_free() { return g_bytes_free; }
u32 bytes_total() { return g_bytes_total; }
}

void* operator new(size_t size) { return heap::kmalloc((u32)size); }
void* operator new[](size_t size) { return heap::kmalloc((u32)size); }
void operator delete(void* p) noexcept { heap::kfree(p); }
void operator delete[](void* p) noexcept { heap::kfree(p); }
void operator delete(void* p, size_t) noexcept { heap::kfree(p); }
void operator delete[](void* p, size_t) noexcept { heap::kfree(p); }
