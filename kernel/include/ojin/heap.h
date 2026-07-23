#pragma once
#include "ojin/types.h"
namespace heap {
    void init();
    void* kmalloc(u32 size);
    void  kfree(void* ptr);
    u32   bytes_free();
    u32   bytes_total();
}
void* operator new(size_t size);
void* operator new[](size_t size);
void operator delete(void* p) noexcept;
void operator delete[](void* p) noexcept;
void operator delete(void* p, size_t) noexcept;
void operator delete[](void* p, size_t) noexcept;
