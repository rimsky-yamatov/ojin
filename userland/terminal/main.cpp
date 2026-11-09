#include "ojin.h"
using namespace ojin;

namespace {
    constexpr int WIN_W = 760, WIN_H = 460, PAD = 8, LINE_H = 16, MAX_LINES = 400, LINE_CAP = 108;
    char g_lines[MAX_LINES][LINE_CAP]; int g_line_count = 0;
    char g_input[LINE_CAP]; int g_input_len = 0;
    char g_cwd[OJIN_MAX_PATH] = "/";
    i32 g_win;

    void push_line(const char* s) {
        int len = (int)strlen(s), pos = 0;
        do {
            if (g_line_count >= MAX_LINES) { for (int i = 1; i < MAX_LINES; i++) strcpy(g_lines[i-1], g_lines[i]); g_line_count = MAX_LINES - 1; }
            int chunk = len - pos; if (chunk > LINE_CAP - 1) chunk = LINE_CAP - 1;
            strncpy(g_lines[g_line_count], s + pos, (u32)chunk);
            g_lines[g_line_count][chunk] = 0;
            g_line_count++; pos += chunk;
        } while (pos < len);
        if (len == 0) { strcpy(g_lines[g_line_count], ""); g_line_count++; }
    }
    void push_linef(const char* fmt, ...) {
        char buf[LINE_CAP * 2];
        __builtin_va_list args; __builtin_va_start(args, fmt);
        kvsnprintf(buf, sizeof(buf), fmt, args);
        __builtin_va_end(args);
        push_line(buf);
    }
    void join_path(const char* cwd, const char* arg, char* out, u32 outsize) {
        if (arg[0] == '/') { strncpy(out, arg, outsize-1); out[outsize-1]=0; return; }
        if (strcmp(arg, ".") == 0) { strncpy(out, cwd, outsize-1); out[outsize-1]=0; return; }
        if (strcmp(arg, "..") == 0) {
            strncpy(out, cwd, outsize-1); out[outsize-1]=0;
            u32 len = (u32)strlen(out);
            while (len > 1 && out[len-1] != '/') len--;
            if (len > 1) len--;
            out[len] = 0;
            if (out[0] == 0) { out[0]='/'; out[1]=0; }
            return;
        }
        if (strcmp(cwd, "/") == 0) { out[0]='/'; strncpy(out+1, arg, outsize-2); out[outsize-1]=0; }
        else ksnprintf(out, outsize, "%s/%s", cwd, arg);
    }
    void redraw() {
        win_clear(g_win, rgb(18,20,28));
        int visible_rows = (WIN_H - PAD*2 - LINE_H) / LINE_H;
        int start = g_line_count > visible_rows ? g_line_count - visible_rows : 0;
        int y = PAD;
        for (int i = start; i < g_line_count; i++) { win_draw_text(g_win, PAD, y, g_lines[i], rgb(200,220,200)); y += LINE_H; }
        char prompt[LINE_CAP+40];
        ksnprintf(prompt, sizeof(prompt), "%s $ %s_", g_cwd, g_input);
        win_draw_text(g_win, PAD, WIN_H-PAD-LINE_H, prompt, rgb(255,224,130));
        win_present(g_win);
    }
    void cmd_ls(const char* arg) {
        char path[OJIN_MAX_PATH];
        if (arg && arg[0]) join_path(g_cwd, arg, path, sizeof(path)); else strcpy(path, g_cwd);
        u32 type, size;
        if (!fs_stat(path, type, size) || type != OJIN_TYPE_DIR) { push_linef("ls: not a directory: %s", path); return; }
        u32 idx = 0; SysDirEntry de; int count = 0;
        while (fs_readdir(path, idx, de)) { push_linef("  %s%s", de.name, de.type == OJIN_TYPE_DIR ? "/" : ""); idx++; count++; }
        if (count == 0) push_line("  (empty)");
    }
    void cmd_cat(const char* arg) {
        if (!arg || !arg[0]) { push_line("usage: cat <path>"); return; }
        char path[OJIN_MAX_PATH]; join_path(g_cwd, arg, path, sizeof(path));
        int fd = fs_open(path, false);
        if (fd < 0) { push_linef("cat: cannot open %s", path); return; }
        char buf[256]; u32 n;
        while ((n = fs_read(fd, buf, sizeof(buf)-1)) > 0) {
            buf[n] = 0;
            char* line_start = buf;
            for (char* p = buf; *p; p++) if (*p == '\n') { *p = 0; push_line(line_start); line_start = p+1; }
            if (*line_start) push_line(line_start);
            if (n < sizeof(buf)-1) break;
        }
        fs_close(fd);
    }
    void cmd_write(char* arg) {
        if (!arg || !arg[0]) { push_line("usage: write <path> <text...>"); return; }
        char* sp = arg; while (*sp && *sp != ' ') sp++;
        bool had_text = (*sp == ' '); if (had_text) *sp++ = 0;
        char path[OJIN_MAX_PATH]; join_path(g_cwd, arg, path, sizeof(path));
        int fd = fs_open(path, true);
        if (fd < 0) { push_linef("write: cannot create %s", path); return; }
        const char* text = had_text ? sp : "";
        fs_write(fd, text, (u32)strlen(text)); fs_write(fd, "\n", 1); fs_close(fd);
        push_linef("wrote %s", path);
    }
    void run_command(char* line) {
        while (*line == ' ') line++;
        if (!*line) return;
        push_linef("%s $ %s", g_cwd, line);
        char* sp = line; while (*sp && *sp != ' ') sp++;
        bool has_arg = (*sp == ' '); if (has_arg) *sp++ = 0;
        while (*sp == ' ') sp++;
        const char* cmd = line;
        char* arg = has_arg ? sp : nullptr;

        if (strcmp(cmd, "help") == 0) push_line("ls cd pwd cat write mkdir rm run cc edit myip ping wget clear echo touch");
        else if (strcmp(cmd, "clear") == 0) g_line_count = 0;
        else if (strcmp(cmd, "pwd") == 0) push_line(g_cwd);
        else if (strcmp(cmd, "echo") == 0) push_line(arg ? arg : "");
        else if (strcmp(cmd, "cd") == 0) {
            char path[OJIN_MAX_PATH]; join_path(g_cwd, arg && arg[0] ? arg : "/", path, sizeof(path));
            u32 type, size;
            if (fs_stat(path, type, size) && type == OJIN_TYPE_DIR) strcpy(g_cwd, path);
            else push_linef("cd: no such directory: %s", path);
        } else if (strcmp(cmd, "ls") == 0) cmd_ls(arg);
        else if (strcmp(cmd, "cat") == 0) cmd_cat(arg);
        else if (strcmp(cmd, "write") == 0) cmd_write(arg);
        else if (strcmp(cmd, "touch") == 0) {
            if (!arg) push_line("usage: touch <path>");
            else { char path[OJIN_MAX_PATH]; join_path(g_cwd, arg, path, sizeof(path)); push_linef(fs_open(path, true) >= 0 ? "created %s" : "failed: %s", path); }
        } else if (strcmp(cmd, "mkdir") == 0) {
            if (!arg) push_line("usage: mkdir <path>");
            else { char path[OJIN_MAX_PATH]; join_path(g_cwd, arg, path, sizeof(path)); push_linef(fs_mkdir(path) ? "created %s" : "mkdir failed: %s", path); }
        } else if (strcmp(cmd, "rm") == 0) {
            if (!arg) push_line("usage: rm <path>");
            else { char path[OJIN_MAX_PATH]; join_path(g_cwd, arg, path, sizeof(path)); push_linef(fs_remove(path) ? "removed %s" : "rm failed: %s", path); }
        } else if (strcmp(cmd, "run") == 0 || strcmp(cmd, "exec") == 0) {
            if (!arg) push_line("usage: run <path>");
            else {
                char path[OJIN_MAX_PATH]; join_path(g_cwd, arg, path, sizeof(path));
                i32 pid = exec(path);
                if (pid >= 0) push_linef("launched pid %d", pid); else push_line("failed to launch");
            }
        } else if (strcmp(cmd, "cc") == 0) {
            if (!arg) { push_line("usage: cc <src.c> <out.elf>"); }
            else {
                char* sp2 = arg; while (*sp2 && *sp2 != ' ') sp2++;
                if (*sp2 == ' ') {
                    *sp2 = 0;
                    char srcpath[OJIN_MAX_PATH], dstpath[OJIN_MAX_PATH], full_arg[300];
                    join_path(g_cwd, arg, srcpath, sizeof(srcpath));
                    join_path(g_cwd, sp2 + 1, dstpath, sizeof(dstpath));
                    ksnprintf(full_arg, sizeof(full_arg), "%s %s", srcpath, dstpath);
                    exec("/bin/cc.elf", full_arg);
                    push_line("compiling...");
                } else push_line("usage: cc <src.c> <out.elf>");
            }
        } else if (strcmp(cmd, "edit") == 0) {
            if (!arg) push_line("usage: edit <path>");
            else { char path[OJIN_MAX_PATH]; join_path(g_cwd, arg, path, sizeof(path)); exec("/bin/edit.elf", path); }
        } else if (strcmp(cmd, "myip") == 0) {
            char ip[16]; net_myip(ip); push_line(ip);
        } else if (strcmp(cmd, "ping") == 0) {
            if (!arg) push_line("usage: ping <ip>");
            else push_linef(net_ping(arg) ? "%s is alive" : "%s: no reply", arg);
        } else if (strcmp(cmd, "wget") == 0) {
            char* sp2 = arg; if (sp2) { while (*sp2 && *sp2 != ' ') sp2++; }
            char* sp3 = (sp2 && *sp2) ? sp2 + 1 : nullptr; if (sp3) { while (*sp3 && *sp3 != ' ') sp3++; }
            if (!arg || !sp2 || !*sp2 || !sp3 || !*sp3) { push_line("usage: wget <ip> <path> <outfile>"); }
            else {
                *sp2 = 0; char* path_arg = sp2 + 1; *sp3 = 0; char* out_arg = sp3 + 1;
                static char respbuf[16384];
                push_line("connecting...");
                i32 n = net_http_get(arg, 80, path_arg, respbuf, sizeof(respbuf));
                if (n <= 0) push_line("wget: request failed");
                else {
                    const char* body = respbuf;
                    for (i32 i = 0; i < n - 3; i++) if (respbuf[i]=='\r'&&respbuf[i+1]=='\n'&&respbuf[i+2]=='\r'&&respbuf[i+3]=='\n') { body = respbuf + i + 4; break; }
                    char outpath[OJIN_MAX_PATH]; join_path(g_cwd, out_arg, outpath, sizeof(outpath));
                    int fd = fs_open(outpath, true);
                    if (fd >= 0) { fs_write(fd, body, (u32)(n - (body - respbuf))); fs_close(fd); push_linef("saved %d bytes to %s", n, outpath); }
                }
            }
        } else push_linef("unknown command: %s (try 'help')", cmd);
    }
}

int main() {
    g_win = win_create(60, 60, WIN_W, WIN_H, "Terminal");
    int fd = fs_open("/home/ojin/.bashrc", false);
    if (fd >= 0) {
        char buf[512]; u32 n; char line[LINE_CAP]; int lp = 0;
        while ((n = fs_read(fd, buf, sizeof(buf))) > 0) {
            for (u32 i = 0; i < n; i++) {
                if (buf[i] == '\n') { line[lp] = 0; if (lp > 0) run_command(line); lp = 0; }
                else if (lp < LINE_CAP - 1) line[lp++] = buf[i];
            }
        }
        fs_close(fd);
    } else push_line("Ojin terminal - type 'help' for commands.");
    redraw();

    for (;;) {
        SysEvent ev; bool any = false;
        while (win_poll_event(g_win, ev)) {
            any = true;
            if (ev.kind == EVT_KEY && ev.key_pressed) {
                if (ev.key_special == OJIN_KEY_ENTER) {
                    char line[LINE_CAP]; strcpy(line, g_input);
                    g_input_len = 0; g_input[0] = 0;
                    run_command(line);
                } else if (ev.key_special == OJIN_KEY_BACKSPACE) {
                    if (g_input_len > 0) g_input[--g_input_len] = 0;
                } else if (ev.key_ascii >= 32 && ev.key_ascii < 127 && g_input_len < LINE_CAP - 1) {
                    g_input[g_input_len++] = ev.key_ascii; g_input[g_input_len] = 0;
                }
            }
        }
        if (any) redraw();
        yield();
    }
}
