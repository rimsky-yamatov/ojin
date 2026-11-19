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

struct __attribute__((packed)) EthHdr { u8 dst[6]; u8 src[6]; u16 ethertype; };
struct __attribute__((packed)) ArpPkt { u16 htype,ptype; u8 hlen,plen; u16 oper; u8 sha[6]; u32 spa; u8 tha[6]; u32 tpa; };
struct __attribute__((packed)) Ipv4Hdr { u8 ver_ihl; u8 tos; u16 total_len; u16 id; u16 flags_frag; u8 ttl; u8 proto; u16 checksum; u32 src; u32 dst; };
struct __attribute__((packed)) IcmpHdr { u8 type, code; u16 checksum; u16 id, seq; };
struct __attribute__((packed)) UdpHdr { u16 src_port, dst_port, length, checksum; };
struct __attribute__((packed)) TcpHdr { u16 src_port, dst_port; u32 seq, ack; u8 doff; u8 flags; u16 window; u16 checksum; u16 urgent; };
constexpr u8 TCP_FIN=0x01, TCP_SYN=0x02, TCP_RST=0x04, TCP_PSH=0x08, TCP_ACK=0x10;

u16 checksum16(const void* data, u32 len, u32 seed = 0) {
    const u8* p = (const u8*)data;
    u32 sum = seed;
    while (len > 1) { sum += ((u32)p[0] << 8) | p[1]; p += 2; len -= 2; }
    if (len) sum += (u32)p[0] << 8;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (u16)~sum;
}

struct ArpEntry { u32 ip; u8 mac[6]; bool valid; };
constexpr int ARP_CACHE_SIZE = 16;
ArpEntry g_arp_cache[ARP_CACHE_SIZE];

void send_eth(const u8 dst_mac[6], u16 ethertype, const void* payload, u16 len) {
    static u8 buf[1600];
    EthHdr* eh = (EthHdr*)buf;
    memcpy(eh->dst, dst_mac, 6); memcpy(eh->src, g_my_mac, 6); eh->ethertype = htons(ethertype);
    memcpy(buf + sizeof(EthHdr), payload, len);
    rtl8139::send(buf, (u16)(sizeof(EthHdr) + len));
}
void send_arp_request(u32 target_ip) {
    ArpPkt arp{}; arp.htype = htons(1); arp.ptype = htons(0x0800); arp.hlen = 6; arp.plen = 4; arp.oper = htons(1);
    memcpy(arp.sha, g_my_mac, 6); arp.spa = htonl(g_my_ip);
    memset(arp.tha, 0, 6); arp.tpa = htonl(target_ip);
    send_eth(BCAST_MAC, 0x0806, &arp, sizeof(arp));
}
bool arp_lookup(u32 ip, u8 out_mac[6]) {
    for (int i = 0; i < ARP_CACHE_SIZE; i++) if (g_arp_cache[i].valid && g_arp_cache[i].ip == ip) { memcpy(out_mac, g_arp_cache[i].mac, 6); return true; }
    return false;
}
void arp_store(u32 ip, const u8 mac[6]) {
    for (int i = 0; i < ARP_CACHE_SIZE; i++) if (g_arp_cache[i].valid && g_arp_cache[i].ip == ip) { memcpy(g_arp_cache[i].mac, mac, 6); return; }
    for (int i = 0; i < ARP_CACHE_SIZE; i++) if (!g_arp_cache[i].valid) { g_arp_cache[i] = {ip, {}, true}; memcpy(g_arp_cache[i].mac, mac, 6); return; }
    g_arp_cache[0] = {ip, {}, true}; memcpy(g_arp_cache[0].mac, mac, 6);
}
bool resolve_mac(u32 ip, u8 out_mac[6], u32 timeout_ticks) {
    u32 route_ip = ((ip & g_netmask) == (g_my_ip & g_netmask)) ? ip : g_gateway_ip;
    if (arp_lookup(route_ip, out_mac)) return true;
    send_arp_request(route_ip);
    SchedulingPauseGuard guard;
    u64 start = pit::ticks();
    while (pit::ticks() - start < timeout_ticks) {
        rtl8139::poll();
        if (arp_lookup(route_ip, out_mac)) return true;
        asm volatile("hlt");
    }
    return false;
}

// -- ICMP echo reply tracking (for ping) --
volatile bool g_ping_got_reply = false;
u32 g_ping_from_ip = 0;

// -- UDP listener --
udp_callback_t g_udp_cb = nullptr;
u16 g_udp_listen_port = 0;

// -- minimal single-connection TCP state --
enum class TcpState { CLOSED, SYN_SENT, ESTABLISHED, FIN_WAIT, CLOSING };
struct TcpConnState {
    TcpState state = TcpState::CLOSED;
    u32 remote_ip; u16 remote_port; u16 local_port;
    u32 seq, ack;
    u8 remote_mac[6];
    static constexpr u32 RXBUF_CAP = 16384;
    u8 rxbuf[RXBUF_CAP]; u32 rx_len = 0;
};
TcpConnState g_tcp;
u16 g_next_ephemeral_port = 49152;

void send_ip(u32 dst_ip, u8 proto, const void* payload, u16 len) {
    u8 mac[6];
    if (!resolve_mac(dst_ip, mac, 300)) { serial::printf("[ojin] net: ARP resolve failed for send\n"); return; }
    static u8 buf[1600];
    Ipv4Hdr* ip = (Ipv4Hdr*)buf;
    ip->ver_ihl = 0x45; ip->tos = 0; ip->total_len = htons((u16)(sizeof(Ipv4Hdr) + len));
    ip->id = htons(0); ip->flags_frag = htons(0x4000); ip->ttl = 64; ip->proto = proto; ip->checksum = 0;
    ip->src = htonl(g_my_ip); ip->dst = htonl(dst_ip);
    ip->checksum = htons(checksum16(ip, sizeof(Ipv4Hdr)));
    memcpy(buf + sizeof(Ipv4Hdr), payload, len);
    send_eth(mac, 0x0800, buf, (u16)(sizeof(Ipv4Hdr) + len));
}
u16 tcp_udp_checksum(u32 src_ip, u32 dst_ip, u8 proto, const void* seg, u16 seg_len) {
    static u8 pseudo[1600];
    u32 s = htonl(src_ip), d = htonl(dst_ip);
    memcpy(pseudo, &s, 4); memcpy(pseudo + 4, &d, 4);
    pseudo[8] = 0; pseudo[9] = proto;
    u16 l = htons(seg_len); memcpy(pseudo + 10, &l, 2);
    memcpy(pseudo + 12, seg, seg_len);
    return checksum16(pseudo, 12 + seg_len);
}
void tcp_send_segment(u32 seq, u32 ack, u8 flags, const void* data, u16 data_len) {
    static u8 buf[1600];
    TcpHdr* th = (TcpHdr*)buf;
    th->src_port = htons(g_tcp.local_port); th->dst_port = htons(g_tcp.remote_port);
    th->seq = htonl(seq); th->ack = htonl(ack);
    th->doff = (5 << 4); th->flags = flags; th->window = htons(8192); th->checksum = 0; th->urgent = 0;
    if (data_len) memcpy(buf + sizeof(TcpHdr), data, data_len);
    th->checksum = htons(tcp_udp_checksum(g_my_ip, g_tcp.remote_ip, 6, buf, (u16)(sizeof(TcpHdr) + data_len)));
    send_ip(g_tcp.remote_ip, 6, buf, (u16)(sizeof(TcpHdr) + data_len));
}

void handle_tcp(u32 src_ip, const u8* seg, u16 seg_len) {
    if (seg_len < sizeof(TcpHdr)) return;
    const TcpHdr* th = (const TcpHdr*)seg;
    u16 src_port = htons(th->src_port), dst_port = htons(th->dst_port);
    if (g_tcp.state == TcpState::CLOSED) return;
    if (src_ip != g_tcp.remote_ip || src_port != g_tcp.remote_port || dst_port != g_tcp.local_port) return;
    u32 rseq = htonl(th->seq), rack = htonl(th->ack);
    u8 hlen = (u8)((th->doff >> 4) * 4);
    const u8* payload = seg + hlen;
    u16 payload_len = (u16)(seg_len - hlen);

    if (g_tcp.state == TcpState::SYN_SENT && (th->flags & TCP_SYN) && (th->flags & TCP_ACK)) {
        g_tcp.ack = rseq + 1; g_tcp.seq = rack;
        tcp_send_segment(g_tcp.seq, g_tcp.ack, TCP_ACK, nullptr, 0);
        g_tcp.state = TcpState::ESTABLISHED;
        return;
    }
    if (g_tcp.state == TcpState::ESTABLISHED) {
        if (th->flags & TCP_RST) { g_tcp.state = TcpState::CLOSED; return; }
        if (payload_len > 0 && rseq == g_tcp.ack) {
            u32 room = TcpConnState::RXBUF_CAP - g_tcp.rx_len;
            u32 n = payload_len < room ? payload_len : room;
            memcpy(g_tcp.rxbuf + g_tcp.rx_len, payload, n);
            g_tcp.rx_len += n;
            g_tcp.ack += payload_len;
            tcp_send_segment(g_tcp.seq, g_tcp.ack, TCP_ACK, nullptr, 0);
        }
        if (th->flags & TCP_FIN) {
            g_tcp.ack += 1;
            tcp_send_segment(g_tcp.seq, g_tcp.ack, TCP_ACK, nullptr, 0);
            g_tcp.state = TcpState::CLOSING;
        }
    }
}

void handle_udp(u32 src_ip, const u8* seg, u16 seg_len) {
    if (seg_len < sizeof(UdpHdr)) return;
    const UdpHdr* uh = (const UdpHdr*)seg;
    u16 dst_port = htons(uh->dst_port), src_port = htons(uh->src_port);
    if (g_udp_cb && dst_port == g_udp_listen_port) g_udp_cb(src_ip, src_port, seg + sizeof(UdpHdr), (u16)(seg_len - sizeof(UdpHdr)));
}
void handle_icmp(u32 src_ip, const u8* seg, u16 seg_len) {
    if (seg_len < sizeof(IcmpHdr)) return;
    const IcmpHdr* ih = (const IcmpHdr*)seg;
    if (ih->type == 8) {
        static u8 buf[1600];
        u16 total = seg_len;
        memcpy(buf, seg, total);
        IcmpHdr* reply = (IcmpHdr*)buf;
        reply->type = 0; reply->checksum = 0;
        reply->checksum = htons(checksum16(buf, total));
        send_ip(src_ip, 1, buf, total);
    } else if (ih->type == 0) {
        g_ping_got_reply = true; g_ping_from_ip = src_ip;
    }
}
void handle_ip(const u8* pkt, u16 len) {
    if (len < sizeof(Ipv4Hdr)) return;
    const Ipv4Hdr* ip = (const Ipv4Hdr*)pkt;
    u8 ihl = (u8)((ip->ver_ihl & 0x0F) * 4);
    u16 total_len = htons(ip->total_len);
    if (total_len > len) return;
    u32 src_ip = htonl(ip->src);
    const u8* seg = pkt + ihl;
    u16 seg_len = (u16)(total_len - ihl);
    if (ip->proto == 1) handle_icmp(src_ip, seg, seg_len);
    else if (ip->proto == 17) handle_udp(src_ip, seg, seg_len);
    else if (ip->proto == 6) handle_tcp(src_ip, seg, seg_len);
}
void on_frame(const u8* frame, u16 len) {
    if (len < sizeof(EthHdr)) return;
    const EthHdr* eh = (const EthHdr*)frame;
    u16 ethertype = htons(eh->ethertype);
    const u8* payload = frame + sizeof(EthHdr);
    u16 payload_len = (u16)(len - sizeof(EthHdr));
    if (ethertype == 0x0806) {
        if (payload_len < sizeof(ArpPkt)) return;
        const ArpPkt* arp = (const ArpPkt*)payload;
        u32 spa = htonl(arp->spa), tpa = htonl(arp->tpa);
        u16 oper = htons(arp->oper);
        arp_store(spa, arp->sha);
        if (oper == 1 && tpa == g_my_ip) {
            ArpPkt reply{}; reply.htype = htons(1); reply.ptype = htons(0x0800); reply.hlen = 6; reply.plen = 4; reply.oper = htons(2);
            memcpy(reply.sha, g_my_mac, 6); reply.spa = htonl(g_my_ip);
            memcpy(reply.tha, arp->sha, 6); reply.tpa = arp->spa;
            send_eth(arp->sha, 0x0806, &reply, sizeof(reply));
        }
    } else if (ethertype == 0x0800) {
        handle_ip(payload, payload_len);
    }
}

} // namespace

void init() {
    if (!rtl8139::init()) { serial::printf("[ojin] net: no NIC, networking disabled\n"); return; }
    rtl8139::get_mac(g_my_mac);
    rtl8139::set_rx_callback(on_frame);
    g_my_ip = (10u << 24) | (0u << 16) | (2u << 8) | 15u;
    g_gateway_ip = (10u << 24) | (0u << 16) | (2u << 8) | 2u;
    g_netmask = 0xFFFFFF00u;
    memset(g_arp_cache, 0, sizeof(g_arp_cache));
    char ipstr[16]; format_ipv4(g_my_ip, ipstr);
    serial::printf("[ojin] net: ip=%s (static, matches QEMU usermode networking)\n", ipstr);
}
void poll() { rtl8139::poll(); }
u32 my_ip() { return g_my_ip; }

bool ping(u32 dst_ip, u32 timeout_ticks) {
    g_ping_got_reply = false; g_ping_from_ip = 0;
    IcmpHdr icmp{}; icmp.type = 8; icmp.code = 0; icmp.id = htons(1); icmp.seq = htons(1); icmp.checksum = 0;
    icmp.checksum = htons(checksum16(&icmp, sizeof(icmp)));
    send_ip(dst_ip, 1, &icmp, sizeof(icmp));
    SchedulingPauseGuard guard;
    u64 start = pit::ticks();
    while (pit::ticks() - start < timeout_ticks) {
        rtl8139::poll();
        if (g_ping_got_reply && g_ping_from_ip == dst_ip) return true;
        asm volatile("hlt");
    }
    return false;
}

bool udp_send(u32 dst_ip, u16 dst_port, u16 src_port, const void* data, u16 len) {
    static u8 buf[1600];
    UdpHdr* uh = (UdpHdr*)buf;
    uh->src_port = htons(src_port); uh->dst_port = htons(dst_port); uh->length = htons((u16)(sizeof(UdpHdr) + len)); uh->checksum = 0;
    memcpy(buf + sizeof(UdpHdr), data, len);
    send_ip(dst_ip, 17, buf, (u16)(sizeof(UdpHdr) + len));
    return true;
}
void udp_listen(u16 port, udp_callback_t cb) { g_udp_listen_port = port; g_udp_cb = cb; }

TcpConn* tcp_connect(u32 dst_ip, u16 dst_port, u32 timeout_ticks) {
    if (g_tcp.state != TcpState::CLOSED) g_tcp.state = TcpState::CLOSED;
    g_tcp = TcpConnState{};
    g_tcp.remote_ip = dst_ip; g_tcp.remote_port = dst_port; g_tcp.local_port = g_next_ephemeral_port++;
    if (g_next_ephemeral_port == 0) g_next_ephemeral_port = 49152;
    g_tcp.seq = 0x1000; g_tcp.ack = 0;
    g_tcp.state = TcpState::SYN_SENT;
    tcp_send_segment(g_tcp.seq, 0, TCP_SYN, nullptr, 0);
    g_tcp.seq += 1;
    SchedulingPauseGuard guard;
    u64 start = pit::ticks();
    while (pit::ticks() - start < timeout_ticks) {
        rtl8139::poll();
        if (g_tcp.state == TcpState::ESTABLISHED) return (TcpConn*)&g_tcp;
        if (g_tcp.state == TcpState::CLOSED) return nullptr;
        asm volatile("hlt");
    }
    g_tcp.state = TcpState::CLOSED;
    return nullptr;
}
i32 tcp_send(TcpConn* c, const void* data, u32 len) {
    TcpConnState* s = (TcpConnState*)c;
    if (s->state != TcpState::ESTABLISHED) return -1;
    SchedulingPauseGuard guard;
    constexpr u32 MSS = 1400;
    u32 sent = 0;
    const u8* p = (const u8*)data;
    while (sent < len) {
        u16 chunk = (u16)((len - sent) > MSS ? MSS : (len - sent));
        tcp_send_segment(s->seq, s->ack, TCP_PSH | TCP_ACK, p + sent, chunk);
        s->seq += chunk; sent += chunk;
        rtl8139::poll();
    }
    return (i32)sent;
}
i32 tcp_recv(TcpConn* c, void* buf, u32 maxlen, u32 timeout_ticks) {
    TcpConnState* s = (TcpConnState*)c;
    SchedulingPauseGuard guard;
    u64 start = pit::ticks();
    while (s->rx_len == 0 && s->state == TcpState::ESTABLISHED && pit::ticks() - start < timeout_ticks) {
        rtl8139::poll();
        asm volatile("hlt");
    }
    if (s->rx_len == 0) return (s->state == TcpState::ESTABLISHED) ? 0 : -1;
    u32 n = s->rx_len < maxlen ? s->rx_len : maxlen;
    memcpy(buf, s->rxbuf, n);
    memmove(s->rxbuf, s->rxbuf + n, s->rx_len - n);
    s->rx_len -= n;
    return (i32)n;
}
void tcp_close(TcpConn* c) {
    TcpConnState* s = (TcpConnState*)c;
    if (s->state == TcpState::ESTABLISHED || s->state == TcpState::CLOSING) {
        tcp_send_segment(s->seq, s->ack, TCP_FIN | TCP_ACK, nullptr, 0);
        s->seq += 1;
    }
    s->state = TcpState::CLOSED;
}

u32 parse_ipv4(const char* s) {
    u32 parts[4] = {0,0,0,0};
    int idx = 0;
    while (*s && idx < 4) {
        u32 v = 0;
        while (*s >= '0' && *s <= '9') v = v * 10 + (u32)(*s++ - '0');
        parts[idx++] = v;
        if (*s == '.') s++;
    }
    return (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
}
void format_ipv4(u32 ip, char* out) {
    ksnprintf(out, 16, "%d.%d.%d.%d", (ip >> 24) & 0xFF, (ip >> 16) & 0xFF, (ip >> 8) & 0xFF, ip & 0xFF);
}

i32 http_get(u32 dst_ip, u16 port, const char* path, char* buf, u32 buf_size) {
    TcpConn* c = tcp_connect(dst_ip, port, 500);
    if (!c) return -1;
    char req[512];
    char ipstr[16]; format_ipv4(dst_ip, ipstr);
    int req_len = ksnprintf(req, sizeof(req), "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", path, ipstr);
    tcp_send(c, req, (u32)req_len);
    u32 total = 0;
    for (;;) {
        if (total >= buf_size) break;
        i32 n = tcp_recv(c, buf + total, buf_size - total, 300);
        if (n <= 0) break;
        total += (u32)n;
    }
    tcp_close(c);
    return (i32)total;
}

}
