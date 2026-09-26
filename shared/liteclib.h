#pragma once
#include <stdint.h>
#include <stddef.h>

extern "C" {
    void* memcpy(void* dst, const void* src, size_t n);
    void* memset(void* dst, int val, size_t n);
    void* memmove(void* dst, const void* src, size_t n);
    int   memcmp(const void* a, const void* b, size_t n);
    size_t strlen(const char* s);
    int    strcmp(const char* a, const char* b);
    int    strncmp(const char* a, const char* b, size_t n);
    char*  strcpy(char* dst, const char* src);
    char*  strncpy(char* dst, const char* src, size_t n);
    char*  strcat(char* dst, const char* src);
    const char* strchr(const char* s, int c);
    const char* strrchr(const char* s, int c);
    void itoa(int value, char* buf, int base);
    void utoa(unsigned int value, char* buf, int base);
}

int kvsnprintf(char* out, size_t out_size, const char* fmt, __builtin_va_list args);
int ksnprintf(char* out, size_t out_size, const char* fmt, ...);
