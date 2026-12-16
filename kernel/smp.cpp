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
struct __attribute__((packed)) SdtHeader {
    char sig[4]; u32 length; u8 revision; u8 checksum; char oem_id[6];
    char oem_table_id[8]; u32 oem_revision; u32 creator_id; u32 creator_revision;
};

constexpr u32 LAPIC_PHYS = 0xFEE00000;
volatile u32* g_lapic = nullptr;

u32 lapic_read(u32 reg) { return g_lapic[reg / 4]; }
void lapic_write(u32 reg, u32 val) { g_lapic[reg / 4] = val; }

bool checksum_ok(const void* data, u32 len) {
    const u8* p = (const u8*)data;
    u8 sum = 0;
    for (u32 i = 0; i < len; i++) sum = (u8)(sum + p[i]);
    return sum == 0;
}

const Rsdp* find_rsdp() {
    for (u32 addr = 0xE0000; addr < 0x100000; addr += 16) {
        if (memcmp((const void*)addr, "RSD PTR ", 8) == 0 && checksum_ok((const void*)addr, 20)) return (const Rsdp*)addr;
    }
    u16 ebda_seg = *(volatile u16*)0x40E;
    u32 ebda_addr = (u32)ebda_seg << 4;
    if (ebda_addr != 0) {
        for (u32 addr = ebda_addr; addr < ebda_addr + 1024; addr += 16) {
            if (memcmp((const void*)addr, "RSD PTR ", 8) == 0 && checksum_ok((const void*)addr, 20)) return (const Rsdp*)addr;
        }
    }
    return nullptr;
}

constexpr u32 MAX_APIC_IDS = 16;
u8 g_apic_ids[MAX_APIC_IDS];
u32 g_apic_id_count = 0;
u32 g_bsp_apic_id = 0;

void parse_madt(const SdtHeader* madt) {
    const u8* p = (const u8*)madt + sizeof(SdtHeader) + 8; // skip local_apic_address(4) + flags(4)
    const u8* end = (const u8*)madt + madt->length;
    while (p < end) {
        u8 type = p[0], len = p[1];
        if (len == 0) break;
        if (type == 0) { // Processor Local APIC
            u8 apic_id = p[3];
            u32 flags = p[4] | (p[5] << 8) | (p[6] << 16) | (p[7] << 24);
            if ((flags & 1) && g_apic_id_count < MAX_APIC_IDS) g_apic_ids[g_apic_id_count++] = apic_id;
        }
        p += len;
    }
}

constexpr u32 MAX_APS = MAX_APIC_IDS - 1;
volatile u32 g_heartbeats[MAX_APS];
u32 g_ap_stack_tops[MAX_APS];
u32 g_started_aps = 0;

extern "C" void ap_entry(u32 cpu_index) {
    if (cpu_index < MAX_APS) {
        for (int i = 0; i < 50; i++) { g_heartbeats[cpu_index]++; for (volatile int j = 0; j < 20000; j++) {} }
    }
    asm volatile("cli");
    for (;;) asm volatile("hlt"); // proven alive; now halt permanently so we stop contending with the BSP for CPU time
}

void lapic_send_ipi(u8 apic_id, u32 icr_low) {
    lapic_write(0x310, (u32)apic_id << 24);
    lapic_write(0x300, icr_low);
    for (int i = 0; i < 100000; i++) if (!(lapic_read(0x300) & (1 << 12))) break;
}

} // namespace

namespace smp {
void init() {
    const Rsdp* rsdp = find_rsdp();
    if (!rsdp) { serial::printf("[ojin] smp: no ACPI RSDP found, single-core only\n"); return; }
    const SdtHeader* rsdt = (const SdtHeader*)(u32)rsdp->rsdt_addr;
    if (memcmp(rsdt->sig, "RSDT", 4) != 0) { serial::printf("[ojin] smp: RSDT signature mismatch\n"); return; }
    u32 entry_count = (rsdt->length - sizeof(SdtHeader)) / 4;
    const u32* entries = (const u32*)((const u8*)rsdt + sizeof(SdtHeader));
    const SdtHeader* madt = nullptr;
    for (u32 i = 0; i < entry_count; i++) {
        const SdtHeader* t = (const SdtHeader*)(u32)entries[i];
        if (memcmp(t->sig, "APIC", 4) == 0) { madt = t; break; }
    }
    if (!madt) { serial::printf("[ojin] smp: no MADT found, single-core only\n"); return; }
    parse_madt(madt);
    serial::printf("[ojin] smp: found %d logical CPU(s) via ACPI\n", g_apic_id_count);
    if (g_apic_id_count <= 1) return;

    paging::map_page(paging::kernel_address_space(), LAPIC_PHYS, LAPIC_PHYS, paging::PTE_WRITABLE);
    g_lapic = (volatile u32*)LAPIC_PHYS;
    g_bsp_apic_id = lapic_read(0x20) >> 24;

    u32 num_aps = g_apic_id_count - 1; // all entries except the BSP itself
    if (num_aps > MAX_APS) num_aps = MAX_APS;
    u32 ap_idx = 0;
    for (u32 i = 0; i < g_apic_id_count && ap_idx < num_aps; i++) {
        if (g_apic_ids[i] == g_bsp_apic_id) continue;
        u32 stack_phys = pmm::alloc_frames_contiguous(4); // 16KB stack per AP
        if (!stack_phys) continue;
        g_ap_stack_tops[ap_idx] = stack_phys + 4 * pmm::FRAME_SIZE;
        ap_idx++;
    }
    num_aps = ap_idx;
    if (num_aps == 0) { serial::printf("[ojin] smp: no AP stacks allocated\n"); return; }

    void* tramp_dst = (void*)0x8000;
    memcpy(tramp_dst, AP_TRAMPOLINE_BLOB, AP_TRAMPOLINE_SIZE);
    struct __attribute__((packed)) GdtPtr { u16 limit; u32 base; } gdtr;
    asm volatile("sgdt %0" : "=m"(gdtr));
    *(GdtPtr*)((u8*)tramp_dst + AP_TRAMPOLINE_OFF_GDT_PTR) = gdtr;
    *(u32*)((u8*)tramp_dst + AP_TRAMPOLINE_OFF_ENTRY_POINT) = (u32)&ap_entry;
    *(u32*)((u8*)tramp_dst + AP_TRAMPOLINE_OFF_NEXT_STACK_INDEX) = 0;
    *(u32*)((u8*)tramp_dst + AP_TRAMPOLINE_OFF_STACK_ARRAY_BASE) = (u32)g_ap_stack_tops;
    memset((void*)g_heartbeats, 0, sizeof(g_heartbeats));

    for (u32 i = 0; i < g_apic_id_count; i++) {
        u8 id = g_apic_ids[i];
        if (id == g_bsp_apic_id) continue;
        lapic_send_ipi(id, 0x4500); // INIT
    }
    for (volatile u32 i = 0; i < 5000000; i++) {}
    for (int rep = 0; rep < 2; rep++) {
        for (u32 i = 0; i < g_apic_id_count; i++) {
            u8 id = g_apic_ids[i];
            if (id == g_bsp_apic_id) continue;
            lapic_send_ipi(id, 0x4608); // SIPI, vector 0x08 -> physical 0x8000
        }
        for (volatile u32 i = 0; i < 2000000; i++) {}
    }

    for (volatile u32 i = 0; i < 20000000; i++) {}
    u32 alive = 0;
    for (u32 i = 0; i < num_aps; i++) if (g_heartbeats[i] > 0) alive++;
    g_started_aps = alive;
    serial::printf("[ojin] smp: %d/%d application processor(s) alive (heartbeating)\n", alive, num_aps);
}
u32 cpu_count() { return 1 + g_started_aps; }
u32 heartbeat(u32 cpu_index) { return cpu_index < MAX_APS ? g_heartbeats[cpu_index] : 0; }
}
