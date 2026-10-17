#include "ojin.h"
using namespace ojin;

namespace {
    constexpr int WIN_W = 420, WIN_H = 480, ROW_H = 22, PAD = 10;
    i32 g_win;
    char g_path[OJIN_MAX_PATH] = "/";
    constexpr int MAX_ROWS = 64;
    struct Row { char name[28]; u32 type; };
    Row g_rows[MAX_ROWS]; int g_row_count = 0;

    void load_dir() {
        g_row_count = 0;
        SysDirEntry de; u32 idx = 0;
        while (g_row_count < MAX_ROWS && fs_readdir(g_path, idx, de)) {
            strcpy(g_rows[g_row_count].name, de.name);
            g_rows[g_row_count].type = de.type;
            g_row_count++; idx++;
        }
    }
    void go_up() {
        if (strcmp(g_path, "/") == 0) return;
        u32 len = (u32)strlen(g_path);
        while (len > 1 && g_path[len-1] != '/') len--;
        if (len > 1) len--;
        g_path[len] = 0;
        if (g_path[0] == 0) { g_path[0]='/'; g_path[1]=0; }
        load_dir();
    }
    void enter(const char* name) {
        char newpath[OJIN_MAX_PATH];
        if (strcmp(g_path, "/") == 0) ksnprintf(newpath, sizeof(newpath), "/%s", name);
        else ksnprintf(newpath, sizeof(newpath), "%s/%s", g_path, name);
        strcpy(g_path, newpath);
        load_dir();
    }
    void redraw() {
        win_clear(g_win, rgb(24,26,34));
        win_draw_rect(g_win, 0, 0, WIN_W, 28, rgb(40,44,58));
        win_draw_text(g_win, PAD, 6, g_path, rgb(230,230,235));
        int y = 34;
        win_draw_text(g_win, PAD, y, "[..]  (up a level)", rgb(160,190,230));
        y += ROW_H;
        for (int i = 0; i < g_row_count; i++) {
            u32 color = g_rows[i].type == OJIN_TYPE_DIR ? rgb(140,190,255) : rgb(215,215,200);
            char label[40];
            ksnprintf(label, sizeof(label), "%s%s %s", g_rows[i].type == OJIN_TYPE_DIR ? "[D] " : "[F] ", g_rows[i].name, g_rows[i].type == OJIN_TYPE_DIR ? "/" : "");
            win_draw_rect(g_win, PAD-2, y-2, WIN_W-PAD*2+4, ROW_H, rgb(32,35,46));
            win_draw_text(g_win, PAD, y, label, color);
            y += ROW_H;
        }
        if (g_row_count == 0) win_draw_text(g_win, PAD, y, "(empty)", rgb(120,120,130));
        win_present(g_win);
    }
}

int main() {
    g_win = win_create(520, 60, WIN_W, WIN_H, "File Manager");
    load_dir(); redraw();
    for (;;) {
        SysEvent ev; bool any = false;
        while (win_poll_event(g_win, ev)) {
            any = true;
            if (ev.kind == EVT_MOUSE && ev.mouse_left) {
                int row = (ev.mouse_y - 34) / ROW_H;
                if (row == 0) go_up();
                else if (row >= 1 && row - 1 < g_row_count) {
                    Row& r = g_rows[row - 1];
                    if (r.type == OJIN_TYPE_DIR) enter(r.name);
                    else {
                        char full[OJIN_MAX_PATH];
                        if (strcmp(g_path, "/") == 0) ksnprintf(full, sizeof(full), "/%s", r.name);
                        else ksnprintf(full, sizeof(full), "%s/%s", g_path, r.name);
                        const char* dot = strrchr(r.name, '.');
                        if (dot && (strcmp(dot, ".c") == 0 || strcmp(dot, ".txt") == 0 || strcmp(dot, ".md") == 0))
                            exec("/bin/edit.elf", full);
                        else
                            exec(full);
                    }
                }
            }
        }
        if (any) redraw();
        yield();
    }
}
