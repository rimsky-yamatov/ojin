#pragma once
#include "ojin/types.h"

// SMP support is deliberately scoped: we parse ACPI to find the LAPIC IDs
// of all cores, bring the Application Processors (APs) up via the
// INIT-SIPI-SIPI sequence into 32-bit protected mode, and have each one
