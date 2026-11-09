#include "ojin.h"
using namespace ojin;

namespace {
    constexpr int WIN_W = 640, WIN_H = 480, PAD = 8, LINE_H = 16;
    constexpr int MAX_LINES = 500, LINE_CAP = 100;
    char g_lines[MAX_LINES][LINE_CAP];
    int g_line_count = 1;
    int g_cur_line = 0, g_cur_col = 0;
    char g_path[OJIN_MAX_PATH];
    i32 g_win;
    bool g_dirty = false;

    void load_file() {
        for (int i = 0; i < MAX_LINES; i++) g_lines[i][0] = 0;
        g_line_count = 1; g_cur_line = 0; g_cur_col = 0;
        int fd = fs_open(g_path, true);
        if (fd < 0) return;
        char buf[512]; u32 n; int lp = 0, li = 0;
        while ((n = fs_read(fd, buf, sizeof(buf))) > 0) {
            for (u32 i = 0; i < n; i++) {
                if (buf[i] == '\n') { g_lines[li][lp] = 0; li++; lp = 0; if (li >= MAX_LINES) break; }
                else if (lp < LINE_CAP - 1) g_lines[li][lp++] = buf[i];
            }
            if (li >= MAX_LINES) break;
        }
        g_lines[li][lp] = 0;
        g_line_count = li + 1;
        fs_close(fd);
    }
    void save_file() {
        int fd = fs_open(g_path, true);
        if (fd < 0) return;
        for (int i = 0; i < g_line_count; i++) {
            u32 len = (u32)strlen(g_lines[i]);
            fs_write(fd, g_lines[i], len);
            if (i < g_line_count - 1) fs_write(fd, "\n", 1);
        }
        fs_close(fd);
        g_dirty = false;
    }
    void redraw() {
        win_clear(g_win, rgb(20,22,30));
        char title[64]; ksnprintf(title, sizeof(title), "%s%s - Ctrl+S to save", g_path, g_dirty ? "*" : "");
        win_draw_rect(g_win, 0, 0, WIN_W, 20, rgb(40,44,58));
        win_draw_text(g_win, PAD, 2, title, rgb(230,230,235));
        int visible = (WIN_H - 24) / LINE_H;
        int start = g_cur_line >= visible ? g_cur_line - visible + 1 : 0;
        int y = 24;
        for (int i = start; i < g_line_count && i < start + visible; i++) {
            win_draw_text(g_win, PAD, y, g_lines[i], rgb(220,220,210));
            if (i == g_cur_line) {
                int cx = PAD + g_cur_col * 8;
                win_draw_rect(g_win, cx, y, 2, LINE_H, rgb(255,224,130));
            }
            y += LINE_H;
        }
        win_present(g_win);
    }
}

int main() {
    const char* arg = launch_arg();
    if (arg && arg[0]) strncpy(g_path, arg, sizeof(g_path) - 1);
    else strcpy(g_path, "/home/ojin/Documents/untitled.txt");
    g_win = win_create(140, 100, WIN_W, WIN_H, "Text Editor");
    load_file();
    redraw();
    for (;;) {
        SysEvent ev; bool any = false;
        while (win_poll_event(g_win, ev)) {
            any = true;
            if (ev.kind != EVT_KEY || !ev.key_pressed) continue;
            if (ev.key_ctrl && (ev.key_ascii == 's' || ev.key_ascii == 19)) { save_file(); continue; }
            char* line = g_lines[g_cur_line];
            int len = (int)strlen(line);
            if (ev.key_special == OJIN_KEY_ENTER) {
                if (g_line_count < MAX_LINES) {
                    for (int i = g_line_count; i > g_cur_line + 1; i--) strcpy(g_lines[i], g_lines[i-1]);
                    strcpy(g_lines[g_cur_line + 1], line + g_cur_col);
                    line[g_cur_col] = 0;
                    g_line_count++; g_cur_line++; g_cur_col = 0; g_dirty = true;
                }
            } else if (ev.key_special == OJIN_KEY_BACKSPACE) {
                if (g_cur_col > 0) { for (int i = g_cur_col - 1; i < len; i++) line[i] = line[i+1]; g_cur_col--; g_dirty = true; }
                else if (g_cur_line > 0) {
                    int prev_len = (int)strlen(g_lines[g_cur_line - 1]);
                    if (prev_len + len < LINE_CAP - 1) {
                        strcat(g_lines[g_cur_line - 1], line);
                        for (int i = g_cur_line; i < g_line_count - 1; i++) strcpy(g_lines[i], g_lines[i+1]);
                        g_line_count--; g_cur_line--; g_cur_col = prev_len; g_dirty = true;
                    }
                }
            } else if (ev.key_special == OJIN_KEY_LEFT) { if (g_cur_col > 0) g_cur_col--; else if (g_cur_line > 0) { g_cur_line--; g_cur_col = (int)strlen(g_lines[g_cur_line]); } }
            else if (ev.key_special == OJIN_KEY_RIGHT) { if (g_cur_col < len) g_cur_col++; else if (g_cur_line < g_line_count - 1) { g_cur_line++; g_cur_col = 0; } }
            else if (ev.key_special == OJIN_KEY_UP) { if (g_cur_line > 0) { g_cur_line--; int l2 = (int)strlen(g_lines[g_cur_line]); if (g_cur_col > l2) g_cur_col = l2; } }
            else if (ev.key_special == OJIN_KEY_DOWN) { if (g_cur_line < g_line_count - 1) { g_cur_line++; int l2 = (int)strlen(g_lines[g_cur_line]); if (g_cur_col > l2) g_cur_col = l2; } }
            else if (ev.key_ascii >= 32 && ev.key_ascii < 127 && len < LINE_CAP - 1) {
                for (int i = len + 1; i > g_cur_col; i--) line[i] = line[i-1];
                line[g_cur_col] = ev.key_ascii; g_cur_col++; g_dirty = true;
            }
        }
        if (any) redraw();
        yield();
    }
}
