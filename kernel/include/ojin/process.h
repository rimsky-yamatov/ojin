#pragma once
#include "ojin/types.h"

enum class ProcState : u8 { UNUSED, READY, RUNNING, ZOMBIE };
constexpr int MAX_PROCESSES = 16;
constexpr u32 USER_STACK_TOP = 0x48000000;
constexpr u32 USER_STACK_SIZE = 256 * 1024;
constexpr u32 ARG_PAGE_ADDR = 0x47000000;

struct Process {
    u32 pid;
    ProcState state;
    u32 page_dir_phys;
    u32 kernel_stack_top;
    u32 saved_esp;
    char name[32];
};

namespace process {
    void init();
    i32 spawn(const void* elf_data, u32 elf_size, const char* name, const char* arg = nullptr);
    Process* current();
    Process* by_pid(i32 pid);
    u32 yield(u32 current_esp);
    u32 exit_current(u32 current_esp);
    [[noreturn]] void start();
    // Lets IRQs fire (and simple handlers like the PIT tick counter or NIC
    // polling run) during a blocking syscall, WITHOUT letting the scheduler
    // actually switch processes -- a nested mid-syscall switch would corrupt
    // the outer ISR stub's own stack-frame handoff. Caller must re-enable
    // interrupts themselves (sti) after pausing, and should restore them
    // (cli) before unpausing.
    void pause_scheduling();
    // Returns true once the pause depth has returned to zero (i.e. this was
    // the outermost pause) -- callers use this to know when it's actually
    // safe to cli again, since a nested caller's own guard must not disable
    // interrupts out from under an enclosing guard that still expects them on.
    bool resume_scheduling();
}
