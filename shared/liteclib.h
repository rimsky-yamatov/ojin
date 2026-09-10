#pragma once
#include <stdint.h>
#include <stddef.h>

extern "C" {
    void* memcpy(void* dst, const void* src, size_t n);
    void* memset(void* dst, int val, size_t n);
