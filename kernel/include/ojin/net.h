#pragma once
#include "ojin/types.h"

namespace net {
    void init();
    void poll();
    u32  my_ip();
    bool ping(u32 dst_ip, u32 timeout_ticks);

    // Minimal single-connection blocking TCP (enough for an HTTP/1.0 GET client).
    struct TcpConn;
    TcpConn* tcp_connect(u32 dst_ip, u16 dst_port, u32 timeout_ticks);
    i32 tcp_send(TcpConn* c, const void* data, u32 len);
    i32 tcp_recv(TcpConn* c, void* buf, u32 maxlen, u32 timeout_ticks);
    void tcp_close(TcpConn* c);

    bool udp_send(u32 dst_ip, u16 dst_port, u16 src_port, const void* data, u16 len);
    using udp_callback_t = void (*)(u32 src_ip, u16 src_port, const u8* data, u16 len);
    void udp_listen(u16 port, udp_callback_t cb);

    // Convenience: full HTTP/1.0 GET (connect, send request, drain response, close).
    // Returns bytes written into buf (headers included), or -1 on failure.
    i32 http_get(u32 dst_ip, u16 port, const char* path, char* buf, u32 buf_size);

    u32 parse_ipv4(const char* s);
    void format_ipv4(u32 ip, char* out);
}
