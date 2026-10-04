#include "wm.h"
#include "framebuffer.h"
#include "font8x16.h"
#include "ojin/keyboard.h"
#include "ojin/mouse.h"
#include "ojin/heap.h"
#include "ojin/fs.h"
#include "ojin/process.h"
#include "liteclib.h"

namespace {
    constexpr int MAX_WINDOWS = 16;
    constexpr i32 TITLEBAR_H = 22, TASKBAR_H = 30;
    constexpr u32 COL_DESKTOP = 0x2c2530, COL_TITLEBAR = 0x4a3a4a, COL_TITLEBAR_TEXT = 0xf0eef2;
    constexpr u32 COL_BORDER = 0x1a151a, COL_TASKBAR = 0x1f1a22, COL_TASKBAR_ITEM = 0x40334a, COL_ACCENT = 0xE95420;
    constexpr i32 MENU_BTN_W = 110;

    struct LauncherEntry { const char* label; const char* path; };
    constexpr LauncherEntry LAUNCHER[] = {
        {"Terminal", "/bin/terminal.elf"},
        {"File Manager", "/bin/filemanager.elf"},
        {"Text Editor", "/bin/edit.elf"},
        {"Calculator", "/bin/calculator.elf"},
        {"Browser", "/bin/browser.elf"},
    };
    constexpr int LAUNCHER_COUNT = sizeof(LAUNCHER) / sizeof(LAUNCHER[0]);
    constexpr i32 MENU_ITEM_H = 26;
    bool g_menu_open = false;

    void launch_app(const char* path) {
        u32 type, size;
        if (!fs::stat(path, type, size) || type != fs::TYPE_FILE) return;
        void* buf = heap::kmalloc(size ? size : 1);
        if (!buf) return;
        int fd = fs::open(path, false);
        if (fd >= 0) {
            fs::read(fd, buf, size);
            fs::close(fd);
            const char* name = strrchr(path, '/');
            process::spawn(buf, size, name ? name + 1 : path);
        }
        heap::kfree(buf);
    }

    struct Window {
        bool valid;
        i32 x, y, w, h;
        char title[32];
        u32 owner_pid;
        u32* pixels;
        static constexpr int EVQ_CAP = 32;
        SysEvent evq[EVQ_CAP];
        int evq_head, evq_tail;
    };

    Window g_windows[MAX_WINDOWS];
    i32 g_z_order[MAX_WINDOWS];
    int g_z_count = 0;
    i32 g_drag_win = -1;
    i32 g_drag_off_x = 0, g_drag_off_y = 0;
    bool g_prev_left = false;
    i32 g_prev_mouse_x = 0, g_prev_mouse_y = 0;

    bool valid_id(i32 id) {
        return id >= 0 && id < MAX_WINDOWS && g_windows[id].valid;
    }

    void push_event(Window& win, const SysEvent& ev) {
        int next = (win.evq_tail + 1) % Window::EVQ_CAP;
        if (next == win.evq_head) return;
        win.evq[win.evq_tail] = ev;
        win.evq_tail = next;
    }

    i32 window_at(i32 x, i32 y, bool& on_titlebar) {
        for (int i = g_z_count - 1; i >= 0; i--) {
            i32 idx = g_z_order[i];
            Window& win = g_windows[idx];
            if (!win.valid) continue;

            if (x >= win.x &&
                x < win.x + win.w &&
                y >= win.y - TITLEBAR_H &&
                y < win.y + win.h) {
                on_titlebar = (y < win.y);
                return idx;
            }
        }
        return -1;
    }

    void raise_window(i32 idx) {
        int pos = -1;
        for (int i = 0; i < g_z_count; i++) {
            if (g_z_order[i] == idx) {
                pos = i;
                break;
            }
        }

        if (pos < 0) return;

        for (int i = pos; i < g_z_count - 1; i++)
            g_z_order[i] = g_z_order[i + 1];

        g_z_order[g_z_count - 1] = idx;
    }

    void composite() {
        fb::begin_frame(COL_DESKTOP);

        for (int i = 0; i < g_z_count; i++) {
            Window& win = g_windows[g_z_order[i]];
            if (!win.valid) continue;

            fb::fill_rect(
                win.x,
                win.y - TITLEBAR_H,
                win.w,
                TITLEBAR_H,
                COL_TITLEBAR
            );

            fb::draw_text(
                win.x + 6,
                win.y - TITLEBAR_H + 3,
                win.title,
                COL_TITLEBAR_TEXT,
                0,
                false
            );

            fb::draw_rect(
                win.x - 1,
                win.y - TITLEBAR_H - 1,
                win.w + 2,
                win.h + TITLEBAR_H + 2,
                COL_BORDER
            );

            fb::blit(
                win.x,
                win.y,
                win.w,
                win.h,
                win.pixels
            );
        }

        i32 sh = (i32)fb::height();

        fb::fill_rect(
            0,
            sh - TASKBAR_H,
            (i32)fb::width(),
            TASKBAR_H,
            COL_TASKBAR
        );

        fb::fill_rect(
            0,
            sh - TASKBAR_H,
            MENU_BTN_W,
            TASKBAR_H,
            g_menu_open ? COL_ACCENT : 0x2a2230
        );

        fb::draw_text(
            10,
            sh - TASKBAR_H + 7,
            "Applications",
            g_menu_open ? 0x1a151a : COL_ACCENT,
            0,
            false
        );

        i32 tx = MENU_BTN_W + 6;

        for (int i = 0; i < g_z_count; i++) {
            Window& win = g_windows[g_z_order[i]];
            if (!win.valid) continue;

            i32 tw = 130;

            fb::fill_rect(
                tx,
                sh - TASKBAR_H + 3,
                tw,
                TASKBAR_H - 6,
                COL_TASKBAR_ITEM
            );

            fb::draw_text(
                tx + 5,
                sh - TASKBAR_H + 7,
                win.title,
                COL_TITLEBAR_TEXT,
                0,
                false
            );

            tx += tw + 5;
        }

        if (g_menu_open) {
            i32 menu_h = LAUNCHER_COUNT * MENU_ITEM_H;
            i32 menu_y = sh - TASKBAR_H - menu_h;

            fb::fill_rect(
                0,
                menu_y,
                MENU_BTN_W + 40,
                menu_h,
                0x241d28
            );

            fb::draw_rect(
                0,
                menu_y,
                MENU_BTN_W + 40,
                menu_h,
                COL_ACCENT
            );

            for (int i = 0; i < LAUNCHER_COUNT; i++) {
                fb::draw_text(
                    10,
                    menu_y + i * MENU_ITEM_H + 6,
                    LAUNCHER[i].label,
                    0xf0eef2,
                    0,
                    false
                );
            }
        }

        MouseState m = mouse::get_state();

        fb::fill_rect(
            m.x,
            m.y,
            2,
            12,
            0xffffff
        );

        fb::fill_rect(
            m.x,
            m.y,
            12,
            2,
            0xffffff
        );

        fb::end_frame();
    }
}

namespace wm {

void init() {
    memset(g_windows, 0, sizeof(g_windows));
    g_z_count = 0;
    composite();
}

void tick() {
    KeyEvent kev;

    while (keyboard::poll_event(kev)) {
        if (g_z_count > 0) {
            Window& win = g_windows[g_z_order[g_z_count - 1]];

            if (win.valid) {
                SysEvent ev{};
                ev.kind = EVT_KEY;
                ev.key_ascii = kev.ascii;
                ev.key_special = kev.special;
                ev.key_pressed = kev.pressed;
                ev.key_shift = kev.shift;
                ev.key_ctrl = kev.ctrl;
                ev.key_alt = kev.alt;
                push_event(win, ev);
            }
        }
    }

    MouseState m = mouse::get_state();
    bool moved = (m.x != g_prev_mouse_x || m.y != g_prev_mouse_y);
    i32 sh = (i32)fb::height();

    if (m.left && !g_prev_left) {
        if (m.y >= sh - TASKBAR_H && m.x < MENU_BTN_W) {
            g_menu_open = !g_menu_open;
            g_prev_left = m.left;
            g_prev_mouse_x = m.x;
            g_prev_mouse_y = m.y;
            composite();
            return;
        }

        if (g_menu_open) {
            i32 menu_h = LAUNCHER_COUNT * MENU_ITEM_H;
            i32 menu_y = sh - TASKBAR_H - menu_h;

            if (m.x < MENU_BTN_W + 40 &&
                m.y >= menu_y &&
                m.y < menu_y + menu_h) {
                int idx = (m.y - menu_y) / MENU_ITEM_H;

                if (idx >= 0 && idx < LAUNCHER_COUNT)
                    launch_app(LAUNCHER[idx].path);

                g_menu_open = false;
                g_prev_left = m.left;
                g_prev_mouse_x = m.x;
                g_prev_mouse_y = m.y;
                composite();
                return;
            }

            g_menu_open = false;
        }
    }

    if (m.left && !g_prev_left) {
        bool on_title = false;
        i32 idx = window_at(m.x, m.y, on_title);

        if (idx >= 0) {
            raise_window(idx);

            if (on_title) {
                g_drag_win = idx;
                g_drag_off_x = m.x - g_windows[idx].x;
                g_drag_off_y = m.y - g_windows[idx].y;
            } else {
                Window& win = g_windows[idx];

                SysEvent ev{};
                ev.kind = EVT_MOUSE;
                ev.mouse_x = m.x - win.x;
                ev.mouse_y = m.y - win.y;
                ev.mouse_left = 1;
                ev.mouse_right = m.right;
                ev.mouse_middle = m.middle;

                push_event(win, ev);
            }
        }
    } else if (!m.left && g_prev_left) {
        g_drag_win = -1;
    } else if (m.left && g_drag_win >= 0) {
        Window& win = g_windows[g_drag_win];

        win.x = m.x - g_drag_off_x;
        win.y = m.y - g_drag_off_y;

        if (win.y - TITLEBAR_H < 0)
            win.y = TITLEBAR_H;

        if (win.x < 0)
            win.x = 0;
    } else if (moved && g_z_count > 0) {
        bool on_title = false;
        i32 idx = window_at(m.x, m.y, on_title);

        if (idx >= 0 && !on_title) {
            Window& win = g_windows[idx];

            SysEvent ev{};
            ev.kind = EVT_MOUSE;
            ev.mouse_x = m.x - win.x;
            ev.mouse_y = m.y - win.y;
            ev.mouse_left = m.left;
            ev.mouse_right = m.right;
            ev.mouse_middle = m.middle;

            push_event(win, ev);
        }
    }

    g_prev_left = m.left;
    g_prev_mouse_x = m.x;
    g_prev_mouse_y = m.y;

    composite();
}

i32 create_window(
    u32 owner_pid,
    i32 x,
    i32 y,
    i32 w,
    i32 h,
    const char* title
) {
    for (int i = 0; i < MAX_WINDOWS; i++) {
        if (!g_windows[i].valid) {
            Window& win = g_windows[i];

            if (w < 16) w = 16;
            if (h < 16) h = 16;

            win.pixels = (u32*)heap::kmalloc(
                (u32)(w * h) * sizeof(u32)
            );

            if (!win.pixels)
                return -1;

            memset(
                win.pixels,
                0,
                (u32)(w * h) * sizeof(u32)
            );

            win.valid = true;
            win.x = x;
            win.y = (y < TITLEBAR_H) ? TITLEBAR_H : y;
            win.w = w;
            win.h = h;
            win.owner_pid = owner_pid;

            strncpy(
                win.title,
                title,
                sizeof(win.title) - 1
            );

            win.title[sizeof(win.title) - 1] = 0;
            win.evq_head = win.evq_tail = 0;

            g_z_order[g_z_count++] = i;

            composite();
            return i;
        }
    }

    return -1;
}

void close_window(i32 win_id) {
    if (!valid_id(win_id))
        return;

    heap::kfree(g_windows[win_id].pixels);
    g_windows[win_id].valid = false;

    for (int i = 0; i < g_z_count; i++) {
        if (g_z_order[i] == win_id) {
            for (int j = i; j < g_z_count - 1; j++)
                g_z_order[j] = g_z_order[j + 1];

            g_z_count--;
            break;
        }
    }

    if (g_drag_win == win_id)
        g_drag_win = -1;

    composite();
}

void close_all_owned_by(u32 pid) {
    for (int i = 0; i < MAX_WINDOWS; i++) {
        if (g_windows[i].valid &&
            g_windows[i].owner_pid == pid) {
            close_window(i);
        }
    }
}

void win_clear(i32 win_id, u32 color) {
    if (!valid_id(win_id))
        return;

    Window& win = g_windows[win_id];

    for (i32 i = 0; i < win.w * win.h; i++)
        win.pixels[i] = color;
}

void win_draw_rect(
    i32 win_id,
    i32 x,
    i32 y,
    i32 w,
    i32 h,
    u32 color
) {
    if (!valid_id(win_id))
        return;

    Window& win = g_windows[win_id];

    i32 x0 = x < 0 ? 0 : x;
    i32 y0 = y < 0 ? 0 : y;
    i32 x1 = x + w;
    i32 y1 = y + h;

    if (x1 > win.w)
        x1 = win.w;

    if (y1 > win.h)
        y1 = win.h;

    for (i32 yy = y0; yy < y1; yy++)
        for (i32 xx = x0; xx < x1; xx++)
            win.pixels[yy * win.w + xx] = color;
}

void win_draw_text(
    i32 win_id,
    i32 x,
    i32 y,
    const char* text,
    u32 color
) {
    if (!valid_id(win_id))
        return;

    Window& win = g_windows[win_id];
    i32 cx = x;

    while (*text) {
        if (*text == '\n') {
            cx = x;
            y += fb::char_height();
            text++;
            continue;
        }

        if (*text >= FONT_FIRST_CHAR &&
            *text <= FONT_LAST_CHAR) {
            const u8* glyph =
                font8x16[(int)*text - FONT_FIRST_CHAR];

            for (int row = 0; row < FONT_HEIGHT; row++) {
                i32 py = y + row;

                if (py < 0 || py >= win.h)
                    continue;

                u8 bits = glyph[row];

                for (int col = 0; col < FONT_WIDTH; col++) {
                    i32 px = cx + col;

                    if (px < 0 || px >= win.w)
                        continue;

                    if (bits & (0x80 >> col))
                        win.pixels[py * win.w + px] = color;
                }
            }
        }

        cx += FONT_WIDTH;
        text++;
    }
}

void win_draw_line(
    i32 win_id,
    i32 x0,
    i32 y0,
    i32 x1,
    i32 y1,
    u32 color
) {
    if (!valid_id(win_id))
        return;

    Window& win = g_windows[win_id];

    i32 dx = x1 > x0 ? x1 - x0 : x0 - x1;
    i32 dy = y1 > y0 ? y1 - y0 : y0 - y1;
    i32 sx = x0 < x1 ? 1 : -1;
    i32 sy = y0 < y1 ? 1 : -1;
    i32 err = dx - dy;

    for (;;) {
        if (x0 >= 0 &&
            x0 < win.w &&
            y0 >= 0 &&
            y0 < win.h) {
            win.pixels[y0 * win.w + x0] = color;
        }

        if (x0 == x1 && y0 == y1)
            break;

        i32 e2 = 2 * err;

        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }

        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void win_present(i32 win_id) {
    if (!valid_id(win_id))
        return;

    composite();
}

bool poll_event(i32 win_id, SysEvent& out) {
    if (!valid_id(win_id))
        return false;

    Window& win = g_windows[win_id];

    if (win.evq_head == win.evq_tail)
        return false;

    out = win.evq[win.evq_head];
    win.evq_head =
        (win.evq_head + 1) % Window::EVQ_CAP;

    return true;
}
    // FIXME
