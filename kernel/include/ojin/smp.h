#pragma once
#include "ojin/types.h"

// SMP support is deliberately scoped: we parse ACPI to find the LAPIC IDs
// of all cores, bring the Application Processors (APs) up via the
// INIT-SIPI-SIPI sequence into 32-bit protected mode, and have each one
// prove it's alive with a heartbeat counter. APs are NOT integrated into
// the scheduler (that would need a locking retrofit through the PMM, heap,
// filesystem, and process table) -- they just prove real multicore bring-up
// works. See smp.cpp for details.
namespace smp {
    void init();
    u32  cpu_count();
    u32  heartbeat(u32 cpu_index);
}
