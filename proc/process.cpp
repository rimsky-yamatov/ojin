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
                g_current_idx = idx;
                g_processes[idx].state = ProcState::RUNNING;
                gdt::set_kernel_stack(g_processes[idx].kernel_stack_top);
                paging::switch_address_space(g_processes[idx].page_dir_phys);
                return g_processes[idx].saved_esp;
            }
        }
        return 0;
    }
    extern "C" u32 schedule_hook(u32 current_esp) {
        if (!g_scheduling_enabled || g_scheduling_pause_depth > 0) return current_esp;
        if (g_current_idx >= 0 && g_processes[g_current_idx].state == ProcState::RUNNING) {
            g_processes[g_current_idx].saved_esp = current_esp;
            g_processes[g_current_idx].state = ProcState::READY;
        }
        u32 next = pick_next();
        return next ? next : current_esp;
    }
}

extern "C" void enter_first_process(u32 esp);

namespace process {
void init() {
    memset(g_processes, 0, sizeof(g_processes));
    idt_set_schedule_hook(schedule_hook);
    serial::printf("[ojin] process: scheduler hook installed\n");
}
i32 spawn(const void* elf_data, u32 elf_size, const char* name, const char* arg) {
    int slot = -1;
    for (int i = 0; i < MAX_PROCESSES; i++) if (g_processes[i].state == ProcState::UNUSED) { slot = i; break; }
    if (slot < 0) { serial::printf("[ojin] process: table full\n"); return -1; }

    LoadedElf le = elf::load(elf_data, elf_size);
    if (!le.ok) { serial::printf("[ojin] process: elf load failed for %s\n", name); return -1; }

    u32 stack_bottom = USER_STACK_TOP - USER_STACK_SIZE;
    for (u32 va = stack_bottom; va < USER_STACK_TOP; va += pmm::FRAME_SIZE) {
        u32 frame = pmm::alloc_frame();
        if (!frame) { serial::printf("[ojin] process: OOM user stack\n"); return -1; }
        memset((void*)frame, 0, pmm::FRAME_SIZE);
        paging::map_page(le.page_dir_phys, va, frame, paging::PTE_USER | paging::PTE_WRITABLE);
    }
    {
        u32 frame = pmm::alloc_frame();
        if (!frame) { serial::printf("[ojin] process: OOM arg page\n"); return -1; }
        memset((void*)frame, 0, pmm::FRAME_SIZE);
        if (arg) {
            u32 n = (u32)strlen(arg);
            if (n > pmm::FRAME_SIZE - 1) n = pmm::FRAME_SIZE - 1;
            memcpy((void*)frame, arg, n);
        }
        paging::map_page(le.page_dir_phys, ARG_PAGE_ADDR, frame, paging::PTE_USER);
    }

    void* kstack = heap::kmalloc(KERNEL_STACK_SIZE);
    if (!kstack) { serial::printf("[ojin] process: OOM kernel stack\n"); return -1; }
    u32 kstack_top = (u32)kstack + KERNEL_STACK_SIZE;

    Registers* regs = (Registers*)(kstack_top - sizeof(Registers));
    memset(regs, 0, sizeof(Registers));
    regs->ds = SEL_USER_DATA;
    regs->eip = le.entry_point;
    regs->cs = SEL_USER_CODE;
    regs->eflags = 0x202;
    regs->useresp = USER_STACK_TOP;
    regs->ss = SEL_USER_DATA;

    Process& p = g_processes[slot];
    p.pid = g_next_pid++;
    p.state = ProcState::READY;
    p.page_dir_phys = le.page_dir_phys;
    p.kernel_stack_top = kstack_top;
    p.saved_esp = (u32)regs;
    strncpy(p.name, name, sizeof(p.name) - 1); p.name[sizeof(p.name) - 1] = 0;

    serial::printf("[ojin] process: spawned '%s' pid=%d entry=%x\n", name, p.pid, le.entry_point);
    return (i32)p.pid;
}
Process* current() { return g_current_idx < 0 ? nullptr : &g_processes[g_current_idx]; }
Process* by_pid(i32 pid) {
    for (int i = 0; i < MAX_PROCESSES; i++)
        if (g_processes[i].state != ProcState::UNUSED && (i32)g_processes[i].pid == pid) return &g_processes[i];
    return nullptr;
}
u32 yield(u32 current_esp) {
    if (g_current_idx >= 0) { g_processes[g_current_idx].saved_esp = current_esp; g_processes[g_current_idx].state = ProcState::READY; }
    u32 next = pick_next();
    return next ? next : current_esp;
}
u32 exit_current(u32 current_esp) {
    if (g_current_idx >= 0) {
        serial::printf("[ojin] process: pid=%d ('%s') exited\n", g_processes[g_current_idx].pid, g_processes[g_current_idx].name);
        g_processes[g_current_idx].state = ProcState::UNUSED;
        g_current_idx = -1;
    }
    u32 next = pick_next();
    if (next) return next;
    serial::printf("[ojin] process: all processes exited - halting\n");
    asm volatile("cli"); for (;;) asm volatile("hlt");
}
[[noreturn]] void start() {
    g_scheduling_enabled = true;
    u32 esp = pick_next();
    if (esp && g_current_idx >= 0) {
        serial::printf("[ojin] process: entering pid=%d ('%s')\n", g_processes[g_current_idx].pid, g_processes[g_current_idx].name);
        enter_first_process(esp);
    }
    serial::printf("[ojin] process: no processes to start!\n");
    for (;;) asm volatile("hlt");
}
void pause_scheduling() { g_scheduling_pause_depth++; }
bool resume_scheduling() { if (g_scheduling_pause_depth > 0) g_scheduling_pause_depth--; return g_scheduling_pause_depth == 0; }
}
