#include "ojin/smp.h"
#include "ojin/pmm.h"
#include "ojin/paging.h"
#include "ojin/pit.h"
#include "ojin/serial.h"
#include "ojin/ap_trampoline_blob.h"
#include "liteclib.h"

namespace {

struct __attribute__((packed)) Rsdp {
    char sig[8]; u8 checksum; char oem_id[6]; u8 revision; u32 rsdt_addr;
};
