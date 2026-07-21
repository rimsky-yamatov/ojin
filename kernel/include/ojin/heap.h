#pragma once
#include "ojin/types.h"
namespace heap {
    void init();
    void* kmalloc(u32 size);
    void  kfree(void* ptr);
