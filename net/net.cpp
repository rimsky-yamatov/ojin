#include "ojin/net.h"
#include "ojin/rtl8139.h"
#include "ojin/pit.h"
#include "ojin/process.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace net {
namespace {

inline u16 htons(u16 v) { return (u16)((v << 8) | (v >> 8)); }
inline u32 htonl(u32 v) { return ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) | ((v >> 8) & 0xFF00) | ((v >> 24) & 0xFF); }

// RAII guard for blocking wait loops: lets timer/NIC interrupts fire (so
// ticks advance and rtl8139::poll's caller can process RX) but keeps the
// scheduler from switching processes mid-syscall, which would corrupt the
// ISR stub's stack-frame handoff. Nesting-safe (send_ip -> resolve_mac can
// each hold their own guard).
struct SchedulingPauseGuard {
    SchedulingPauseGuard() { process::pause_scheduling(); asm volatile("sti"); }
    ~SchedulingPauseGuard() { if (process::resume_scheduling()) asm volatile("cli"); }
};

constexpr u8 BCAST_MAC[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
u8 g_my_mac[6];
u32 g_my_ip, g_gateway_ip, g_netmask;
