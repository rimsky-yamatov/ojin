#include "ojin/process.h"
#include "ojin/elf.h"
#include "ojin/paging.h"
#include "ojin/pmm.h"
#include "ojin/gdt.h"
#include "ojin/idt.h"
#include "ojin/heap.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    constexpr u32 KERNEL_STACK_SIZE = 16 * 1024;
    Process g_processes[MAX_PROCESSES];
