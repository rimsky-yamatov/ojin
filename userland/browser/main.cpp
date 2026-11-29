#include "ojin.h"
using namespace ojin;

namespace {
    constexpr int WIN_W = 700, WIN_H = 480, PAD = 8, LINE_H = 15;
    i32 g_win;
    char g_addr[128] = "10.0.2.2:80/";
    bool g_editing_addr = false;
    int g_addr_len = 0;
    constexpr int MAX_LINES = 400, LINE_CAP = 100;
    char g_lines[MAX_LINES][LINE_CAP];
    int g_line_count = 0;
    char g_status[80] = "Enter an address (ip:port/path) and press Enter.";
    static char g_respbuf[16384];

    void wrap_and_store(const char* text) {
        g_line_count = 0;
        int col = 0;
        char line[LINE_CAP]; int lp = 0;
        for (const char* p = text; *p && g_line_count < MAX_LINES; p++) {
            if (*p == '\n') { line[lp] = 0; strcpy(g_lines[g_line_count++], line); lp = 0; col = 0; continue; }
            if (lp >= LINE_CAP - 1) { line[lp] = 0; strcpy(g_lines[g_line_count++], line); lp = 0; col = 0; }
            line[lp++] = *p; col++;
        }
        if (lp > 0 && g_line_count < MAX_LINES) { line[lp] = 0; strcpy(g_lines[g_line_count++], line); }
    }

    // Extremely small HTML-to-text: strips tags, decodes a few common entities, collapses whitespace.
    void html_to_text(const char* html, char* out, u32 out_cap) {
        u32 o = 0; bool in_tag = false, in_script = false;
        for (const char* p = html; *p && o < out_cap - 1; p++) {
            if (in_script) {
                if (strncmp(p, "</script>", 9) == 0) { in_script = false; p += 8; }
                continue;
            }
            if (*p == '<') {
                if (strncmp(p, "<script", 7) == 0) in_script = true;
                in_tag = true;
                if ((strncmp(p, "<br", 3) == 0 || strncmp(p, "<p", 2) == 0 || strncmp(p, "<div", 4) == 0 || strncmp(p, "<li", 3) == 0) && o < out_cap - 1) out[o++] = '\n';
                continue;
            }
            if (*p == '>') { in_tag = false; continue; }
            if (in_tag) continue;
            if (*p == '&') {
                if (strncmp(p, "&amp;", 5) == 0) { out[o++] = '&'; p += 4; continue; }
                if (strncmp(p, "&lt;", 4) == 0) { out[o++] = '<'; p += 3; continue; }
                if (strncmp(p, "&gt;", 4) == 0) { out[o++] = '>'; p += 3; continue; }
                if (strncmp(p, "&nbsp;", 6) == 0) { out[o++] = ' '; p += 5; continue; }
                if (strncmp(p, "&quot;", 6) == 0) { out[o++] = '"'; p += 5; continue; }
            }
            if (*p == '\r') continue;
            if (*p == '\t') { out[o++] = ' '; continue; }
            out[o++] = *p;
        }
        out[o] = 0;
    }

    void redraw() {
        win_clear(g_win, rgb(24,26,32));
        win_draw_rect(g_win, 0, 0, WIN_W, 30, rgb(42,46,58));
        char abuf[136]; ksnprintf(abuf, sizeof(abuf), "%s%s_", g_addr, g_editing_addr ? "" : " ");
        win_draw_rect(g_win, PAD, 5, WIN_W - PAD*2, 20, g_editing_addr ? rgb(20,22,28) : rgb(30,33,42));
        win_draw_text(g_win, PAD+4, 8, abuf, rgb(220,230,220));
        win_draw_text(g_win, PAD, 34, g_status, rgb(150,170,220));
        int y = 52;
        for (int i = 0; i < g_line_count && y < WIN_H - LINE_H; i++) { win_draw_text(g_win, PAD, y, g_lines[i], rgb(210,210,205)); y += LINE_H; }
        win_present(g_win);
    }

    void navigate() {
        char host[64] = {0}; u16 port = 80; char path[128] = "/";
        const char* p = g_addr;
        int hi = 0; while (*p && *p != ':' && *p != '/' && hi < 63) host[hi++] = *p++;
        host[hi] = 0;
        if (*p == ':') { p++; port = 0; while (*p >= '0' && *p <= '9') port = (u16)(port * 10 + (*p++ - '0')); }
        if (*p == '/') { strncpy(path, p, sizeof(path) - 1); } else strcpy(path, "/");
        ksnprintf(g_status, sizeof(g_status), "Connecting to %s:%d ...", host, port);
        redraw();
        i32 n = net_http_get(host, port, path, g_respbuf, sizeof(g_respbuf) - 1);
        if (n <= 0) { ksnprintf(g_status, sizeof(g_status), "Failed to load %s", g_addr); g_line_count = 0; redraw(); return; }
        g_respbuf[n] = 0;
        char* body = g_respbuf;
        for (i32 i = 0; i < n - 3; i++) if (g_respbuf[i]=='\r'&&g_respbuf[i+1]=='\n'&&g_respbuf[i+2]=='\r'&&g_respbuf[i+3]=='\n') { body = g_respbuf + i + 4; break; }
        static char text[16384];
        html_to_text(body, text, sizeof(text));
        wrap_and_store(text);
        ksnprintf(g_status, sizeof(g_status), "Loaded %s (%d bytes)", g_addr, n);
        redraw();
    }
}

int main() {
    g_win = win_create(80, 80, WIN_W, WIN_H, "Browser");
    g_addr_len = (int)strlen(g_addr);
    redraw();
    for (;;) {
        SysEvent ev; bool any = false;
        while (win_poll_event(g_win, ev)) {
            any = true;
            if (ev.kind == EVT_MOUSE && ev.mouse_left && ev.mouse_y < 30) { g_editing_addr = true; }
            else if (ev.kind == EVT_KEY && ev.key_pressed && g_editing_addr) {
                if (ev.key_special == OJIN_KEY_ENTER) { g_editing_addr = false; navigate(); }
                else if (ev.key_special == OJIN_KEY_BACKSPACE) { if (g_addr_len > 0) g_addr[--g_addr_len] = 0; }
                else if (ev.key_ascii >= 32 && ev.key_ascii < 127 && g_addr_len < (int)sizeof(g_addr) - 1) { g_addr[g_addr_len++] = ev.key_ascii; g_addr[g_addr_len] = 0; }
            }
        }
        if (any) redraw();
        yield();
    }
}
