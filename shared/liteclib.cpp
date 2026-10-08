#include "liteclib.h"

extern "C" {

void* memcpy(void* dst, const void* src, size_t n) {
    uint8_t* d = (uint8_t*)dst; const uint8_t* s = (const uint8_t*)src;
    while (n >= 4 && (((uintptr_t)d | (uintptr_t)s) & 3) == 0) { *(uint32_t*)d = *(const uint32_t*)s; d += 4; s += 4; n -= 4; }
    while (n--) *d++ = *s++;
    return dst;
}
void* memset(void* dst, int val, size_t n) {
    uint8_t* d = (uint8_t*)dst; uint8_t v = (uint8_t)val;
    uint32_t v4 = (uint32_t)v | ((uint32_t)v << 8) | ((uint32_t)v << 16) | ((uint32_t)v << 24);
    while (n >= 4 && ((uintptr_t)d & 3) == 0) { *(uint32_t*)d = v4; d += 4; n -= 4; }
    while (n--) *d++ = v;
    return dst;
}
void* memmove(void* dst, const void* src, size_t n) {
    uint8_t* d = (uint8_t*)dst; const uint8_t* s = (const uint8_t*)src;
    if (d == s || n == 0) return dst;
    if (d < s) { while (n--) *d++ = *s++; }
    else { d += n; s += n; while (n--) *--d = *--s; }
    return dst;
}
int memcmp(const void* a, const void* b, size_t n) {
    const uint8_t* pa = (const uint8_t*)a; const uint8_t* pb = (const uint8_t*)b;
    for (size_t i = 0; i < n; i++) if (pa[i] != pb[i]) return (int)pa[i] - (int)pb[i];
    return 0;
}
size_t strlen(const char* s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char* a, const char* b) { while (*a && (*a == *b)) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
int strncmp(const char* a, const char* b, size_t n) {
    while (n && *a && (*a == *b)) { a++; b++; n--; }
    if (n == 0) return 0;
    return (unsigned char)*a - (unsigned char)*b;
}
char* strcpy(char* dst, const char* src) { char* orig = dst; while ((*dst++ = *src++)) {} return orig; }
char* strncpy(char* dst, const char* src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i]; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = 0;
    return dst;
}
char* strcat(char* dst, const char* src) { strcpy(dst + strlen(dst), src); return dst; }
const char* strchr(const char* s, int c) { while (*s) { if (*s == (char)c) return s; s++; } return (c == 0) ? s : nullptr; }
const char* strrchr(const char* s, int c) {
    const char* last = nullptr;
    while (*s) { if (*s == (char)c) last = s; s++; }
    if (c == 0) return s;
    return last;
}
void utoa(unsigned int value, char* buf, int base) {
    static const char digits[] = "0123456789abcdef";
    char tmp[32]; int i = 0;
    if (value == 0) { buf[0] = '0'; buf[1] = 0; return; }
    while (value) { tmp[i++] = digits[value % base]; value /= base; }
    int j = 0; while (i > 0) buf[j++] = tmp[--i];
    buf[j] = 0;
}
void itoa(int value, char* buf, int base) {
    if (value < 0 && base == 10) { buf[0] = '-'; utoa((unsigned int)(-value), buf + 1, base); }
    else utoa((unsigned int)value, buf, base);
}

}

static void out_putc(char* out, size_t out_size, size_t& pos, char c) { if (pos + 1 < out_size) out[pos] = c; pos++; }
static void out_puts(char* out, size_t out_size, size_t& pos, const char* s) { while (*s) out_putc(out, out_size, pos, *s++); }

int kvsnprintf(char* out, size_t out_size, const char* fmt, __builtin_va_list args) {
    size_t pos = 0;
    for (const char* p = fmt; *p; p++) {
        if (*p != '%') { out_putc(out, out_size, pos, *p); continue; }
        p++;
        if (!*p) break;
        int zero_pad = 0, width = 0;
        if (*p == '0') { zero_pad = 1; p++; }
        while (*p >= '0' && *p <= '9') { width = width * 10 + (*p - '0'); p++; }
        char numbuf[32];
        switch (*p) {
            case 's': { const char* s = __builtin_va_arg(args, const char*); if (!s) s = "(null)"; out_puts(out, out_size, pos, s); break; }
            case 'c': { char c = (char)__builtin_va_arg(args, int); out_putc(out, out_size, pos, c); break; }
            case 'd': {
                int v = __builtin_va_arg(args, int);
                itoa(v, numbuf, 10);
                int len = (int)strlen(numbuf);
                int pad = width - len;
                int neg = (numbuf[0] == '-');
                if (neg && zero_pad) out_putc(out, out_size, pos, '-');
                for (int i = 0; i < pad; i++) out_putc(out, out_size, pos, zero_pad ? '0' : ' ');
                out_puts(out, out_size, pos, neg && zero_pad ? numbuf + 1 : numbuf);
                break;
            }
            case 'u': {
                unsigned v = __builtin_va_arg(args, unsigned);
                utoa(v, numbuf, 10);
                int len = (int)strlen(numbuf);
                for (int i = 0; i < width - len; i++) out_putc(out, out_size, pos, zero_pad ? '0' : ' ');
                out_puts(out, out_size, pos, numbuf);
                break;
            }
            case 'x': {
                unsigned v = __builtin_va_arg(args, unsigned);
                utoa(v, numbuf, 16);
                int len = (int)strlen(numbuf);
                for (int i = 0; i < width - len; i++) out_putc(out, out_size, pos, zero_pad ? '0' : ' ');
                out_puts(out, out_size, pos, numbuf);
                break;
            }
            case 'p': { unsigned v = __builtin_va_arg(args, unsigned); out_puts(out, out_size, pos, "0x"); utoa(v, numbuf, 16); out_puts(out, out_size, pos, numbuf); break; }
            case '%': out_putc(out, out_size, pos, '%'); break;
            default: out_putc(out, out_size, pos, '%'); out_putc(out, out_size, pos, *p);
        }
    }
    if (out_size > 0) out[pos < out_size ? pos : out_size - 1] = 0;
    return (int)pos;
}

int ksnprintf(char* out, size_t out_size, const char* fmt, ...) {
    __builtin_va_list args;
    __builtin_va_start(args, fmt);
    int r = kvsnprintf(out, out_size, fmt, args);
    __builtin_va_end(args);
    return r;
}
