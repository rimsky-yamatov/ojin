#pragma once
#include "ojin/types.h"

struct __attribute__((packed)) Registers {
    u32 ds;
    u32 edi, esi, ebp, esp_dummy, ebx, edx, ecx, eax;
