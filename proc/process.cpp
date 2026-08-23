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
    i32 g_current_idx = -1;
    u32 g_next_pid = 1;
    bool g_scheduling_enabled = false; // only true once start() runs -- see process.h notes
    int g_scheduling_pause_depth = 0;

    u32 pick_next() {
        int start = (g_current_idx + 1 >= 0) ? (g_current_idx + 1) % MAX_PROCESSES : 0;
        for (int tries = 0; tries < MAX_PROCESSES; tries++) {
            int idx = (start + tries) % MAX_PROCESSES;
            if (g_processes[idx].state == ProcState::READY) {
