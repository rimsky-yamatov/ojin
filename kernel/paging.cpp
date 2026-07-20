#include "ojin/paging.h"
#include "ojin/pmm.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
    u32 g_kernel_pgdir_phys = 0;
    u32 g_current_pgdir_phys = 0;
    inline u32* pd_ptr(u32 phys) { return (u32*)phys; }
    inline u32* pt_ptr(u32 phys) { return (u32*)phys; }
