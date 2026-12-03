// Support routines for programs compiled by Ojin's `cc` that #include
// <stdio.h>. This file is compiled standalone (own tiny syscall stubs,
// own copy of the printf-style formatter -- no dependency on crt0 or
// libojin, since this isn't linked in the normal sense: cc extracts the
// resulting machine code as a flat blob and splices it into the front of
// every compiled program's code section, then calls into it directly by
// address. See tools/build_cc_runtime.sh.
#include "../shared/syscall_defs.h"
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

extern "C" {

static inline uint32_t ojin_sc(uint32_t num, uint32_t a1 = 0, uint32_t a2 = 0, uint32_t a3 = 0, uint32_t a4 = 0) {
    uint32_t ret;
    asm volatile("int $0x80" : "=a"(ret) : "a"(num), "b"(a1), "c"(a2), "d"(a3), "S"(a4) : "memory");
    return ret;
}

static size_t rt_strlen(const char* s) { size_t n = 0; while (s[n]) n++; return n; }
static void rt_itoa(int value, char* buf, int base) {
    unsigned int v; int neg = 0; char tmp[32]; int i = 0;
    if (value < 0 && base == 10) { neg = 1; v = (unsigned int)(-value); } else v = (unsigned int)value;
    if (v == 0) tmp[i++] = '0';
    while (v) { int d = (int)(v % (unsigned)base); tmp[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= (unsigned)base; }
    int j = 0;
    if (neg) buf[j++] = '-';
    while (i > 0) buf[j++] = tmp[--i];
    buf[j] = 0;
}

// A self-contained printf: formats into a local buffer using a real
// va_list (this file IS compiled by a real, fully-conformant compiler),
// then writes the result out via the debug-print syscall (the console).
void printf(const char* fmt, ...) {
    char out[1024]; size_t pos = 0;
    va_list args; va_start(args, fmt);
    for (const char* p = fmt; *p && pos < sizeof(out) - 1; p++) {
        if (*p != '%') { out[pos++] = *p; continue; }
        p++;
        if (!*p) break;
        char numbuf[32];
        switch (*p) {
            case 'd': case 'i': { int v = va_arg(args, int); rt_itoa(v, numbuf, 10); for (char* q = numbuf; *q && pos < sizeof(out)-1; q++) out[pos++] = *q; break; }
            case 'u': { unsigned v = va_arg(args, unsigned); rt_itoa((int)v, numbuf, 10); for (char* q = numbuf; *q && pos < sizeof(out)-1; q++) out[pos++] = *q; break; }
            case 'x': { unsigned v = va_arg(args, unsigned); rt_itoa((int)v, numbuf, 16); for (char* q = numbuf; *q && pos < sizeof(out)-1; q++) out[pos++] = *q; break; }
            case 'c': { char c = (char)va_arg(args, int); out[pos++] = c; break; }
            case 's': { const char* s = va_arg(args, const char*); if (!s) s = "(null)"; for (const char* q = s; *q && pos < sizeof(out)-1; q++) out[pos++] = *q; break; }
            case '%': out[pos++] = '%'; break;
            default: out[pos++] = '%'; if (pos < sizeof(out)-1) out[pos++] = *p;
        }
    }
    va_end(args);
    out[pos] = 0;
    ojin_sc(SYS_DEBUG_PRINT, (uint32_t)out);
}
void putchar(int c) { char buf[2] = { (char)c, 0 }; ojin_sc(SYS_DEBUG_PRINT, (uint32_t)buf); }
void puts(const char* s) {
    ojin_sc(SYS_DEBUG_PRINT, (uint32_t)s);
    char nl[2] = {'\n', 0};
    ojin_sc(SYS_DEBUG_PRINT, (uint32_t)nl);
}

// Tiny FILE abstraction over Ojin's fs syscalls -- "FILE*" here is just the
// fd (cast through a pointer) plus 1, so nullptr reliably means failure.
int fopen(const char* path, const char* mode) {
    int create = (mode && (mode[0] == 'w' || mode[0] == 'a')) ? 1 : 0;
    int fd = (int)(int32_t)ojin_sc(SYS_FS_OPEN, (uint32_t)path, (uint32_t)create);
    if (fd < 0) return 0;
    return fd + 1;
}
void fclose(int f) { if (f > 0) ojin_sc(SYS_FS_CLOSE, (uint32_t)(f - 1)); }
int fread(void* buf, int size, int count, int f) {
    if (f <= 0) return 0;
    uint32_t n = ojin_sc(SYS_FS_READ, (uint32_t)(f - 1), (uint32_t)buf, (uint32_t)(size * count));
    return (int)(n / (uint32_t)(size > 0 ? size : 1));
}
int fwrite(const void* buf, int size, int count, int f) {
    if (f <= 0) return 0;
    uint32_t n = ojin_sc(SYS_FS_WRITE, (uint32_t)(f - 1), (uint32_t)buf, (uint32_t)(size * count));
    return (int)(n / (uint32_t)(size > 0 ? size : 1));
}
char* fgets(char* buf, int cap, int f) {
    if (f <= 0 || cap <= 0) return 0;
    int i = 0;
    while (i < cap - 1) {
        char c;
        uint32_t n = ojin_sc(SYS_FS_READ, (uint32_t)(f - 1), (uint32_t)&c, 1);
        if (n == 0) break;
        buf[i++] = c;
        if (c == '\n') break;
    }
    buf[i] = 0;
    return i > 0 ? buf : 0;
}
void fputs(const char* s, int f) {
    if (f <= 0) return;
    ojin_sc(SYS_FS_WRITE, (uint32_t)(f - 1), (uint32_t)s, (uint32_t)rt_strlen(s));
}

// ---- stdlib.h: a simple bump allocator (free() is a documented no-op --
// keeping this genuinely simple was chosen over a free-list to minimize
// bugs). The arena's own first 4 bytes double as the bump cursor; giving
// them a non-zero initializer forces the whole array into .data (an
// all-zero array would land in .bss, which isn't part of the extracted
// blob -- see build_cc_runtime.sh).
static uint8_t g_heap_arena[8192] = { 4, 0, 0, 0 };
void* malloc(unsigned int size) {
    uint32_t* next = (uint32_t*)g_heap_arena;
    uint32_t aligned = (size + 7u) & ~7u;
    if (*next + aligned > sizeof(g_heap_arena)) return 0;
    void* result = g_heap_arena + *next;
    *next += aligned;
    return result;
}
void free(void* ptr) { (void)ptr; }
int atoi(const char* s) {
    int i = 0, sign = 1, v = 0;
    while (s[i] == ' ' || s[i] == '\t') i++;
    if (s[i] == '-') { sign = -1; i++; } else if (s[i] == '+') i++;
    while (s[i] >= '0' && s[i] <= '9') { v = v * 10 + (s[i] - '0'); i++; }
    return v * sign;
}
int abs(int x) { return x < 0 ? -x : x; }

} // extern "C"
