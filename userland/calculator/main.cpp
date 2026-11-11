#include "ojin.h"
using namespace ojin;

namespace {
    constexpr i64 SCALE = 10000;
    constexpr int WIN_W = 260, WIN_H = 340;
    i32 g_win;
    char g_display[32] = "0";
    i64 g_acc = 0; char g_pending_op = 0; bool g_fresh = true;
    bool g_has_dot = false;

    void fixed_to_str(i64 v, char* out) {
        bool neg = v < 0; if (neg) v = -v;
        i64 whole = v / SCALE, frac = v % SCALE;
        char tmp[32]; itoa((int)whole, tmp, 10);
        int p = 0;
        if (neg) out[p++] = '-';
        for (int i = 0; tmp[i]; i++) out[p++] = tmp[i];
        if (frac != 0) {
            out[p++] = '.';
            char fb[8]; i64 f = frac;
            for (int i = 0; i < 4; i++) { fb[3-i] = '0' + (char)(f % 10); f /= 10; }
            fb[4] = 0;
            while (strlen(fb) > 1 && fb[strlen(fb)-1] == '0') fb[strlen(fb)-1] = 0;
            for (int i = 0; fb[i]; i++) out[p++] = fb[i];
        }
        out[p] = 0;
    }
    i64 str_to_fixed(const char* s) {
        bool neg = (*s == '-'); if (neg) s++;
        i64 whole = 0; while (*s && *s != '.') whole = whole * 10 + (*s++ - '0');
        i64 frac = 0, mult = SCALE / 10;
        if (*s == '.') { s++; while (*s && mult > 0) { frac += (*s++ - '0') * mult; mult /= 10; } }
        i64 v = whole * SCALE + frac;
        return neg ? -v : v;
    }
    void apply_pending() {
        i64 cur = str_to_fixed(g_display);
        if (g_pending_op == '+') g_acc += cur;
        else if (g_pending_op == '-') g_acc -= cur;
        else if (g_pending_op == '*') g_acc = (g_acc * cur) / SCALE;
        else if (g_pending_op == '/') g_acc = cur != 0 ? (g_acc * SCALE) / cur : 0;
        else g_acc = cur;
    }
    void press_digit(char d) {
        if (g_fresh) { strcpy(g_display, "0"); g_fresh = false; g_has_dot = false; }
        int len = (int)strlen(g_display);
        if (strcmp(g_display, "0") == 0 && d != '.') len = 0;
        if (len < 20) { g_display[len] = d; g_display[len+1] = 0; }
    }
    void press_op(char op) {
        if (!g_fresh) { apply_pending(); fixed_to_str(g_acc, g_display); }
        else if (g_pending_op == 0) g_acc = str_to_fixed(g_display);
        g_pending_op = op; g_fresh = true; g_has_dot = false;
    }
    void press_equals() { apply_pending(); fixed_to_str(g_acc, g_display); g_pending_op = 0; g_fresh = true; }
    void press_clear() { g_acc = 0; g_pending_op = 0; strcpy(g_display, "0"); g_fresh = true; g_has_dot = false; }

    struct Btn { const char* label; i32 x, y, w, h; char key; };
    constexpr int BW = 56, BH = 42, GAP = 6, OX = 10, OY = 90;
    Btn BUTTONS[] = {
        {"7",OX,OY,BW,BH,'7'}, {"8",OX+(BW+GAP),OY,BW,BH,'8'}, {"9",OX+2*(BW+GAP),OY,BW,BH,'9'}, {"/",OX+3*(BW+GAP),OY,BW,BH,'/'},
        {"4",OX,OY+(BH+GAP),BW,BH,'4'}, {"5",OX+(BW+GAP),OY+(BH+GAP),BW,BH,'5'}, {"6",OX+2*(BW+GAP),OY+(BH+GAP),BW,BH,'6'}, {"*",OX+3*(BW+GAP),OY+(BH+GAP),BW,BH,'*'},
        {"1",OX,OY+2*(BH+GAP),BW,BH,'1'}, {"2",OX+(BW+GAP),OY+2*(BH+GAP),BW,BH,'2'}, {"3",OX+2*(BW+GAP),OY+2*(BH+GAP),BW,BH,'3'}, {"-",OX+3*(BW+GAP),OY+2*(BH+GAP),BW,BH,'-'},
        {"0",OX,OY+3*(BH+GAP),BW,BH,'0'}, {".",OX+(BW+GAP),OY+3*(BH+GAP),BW,BH,'.'}, {"=",OX+2*(BW+GAP),OY+3*(BH+GAP),BW,BH,'='}, {"+",OX+3*(BW+GAP),OY+3*(BH+GAP),BW,BH,'+'},
        {"C",OX,OY+4*(BH+GAP),BW*4+GAP*3,BH,'C'},
    };
    constexpr int BTN_COUNT = sizeof(BUTTONS) / sizeof(BUTTONS[0]);

    void redraw() {
        win_clear(g_win, rgb(28,30,38));
        win_draw_rect(g_win, 10, 14, WIN_W - 20, 56, rgb(14,16,22));
        int dlen = (int)strlen(g_display);
        win_draw_text(g_win, WIN_W - 20 - dlen * 8, 40, g_display, rgb(220,240,220));
        for (int i = 0; i < BTN_COUNT; i++) {
            Btn& b = BUTTONS[i];
            bool is_op = (b.key=='+'||b.key=='-'||b.key=='*'||b.key=='/'||b.key=='=');
            win_draw_rect(g_win, b.x, b.y, b.w, b.h, is_op ? rgb(90,70,50) : rgb(50,53,64));
            win_draw_text(g_win, b.x + b.w/2 - 4, b.y + b.h/2 - 8, b.label, rgb(235,235,230));
        }
        win_present(g_win);
    }
}

int main() {
    g_win = win_create(700, 120, WIN_W, WIN_H, "Calculator");
    redraw();
    for (;;) {
        SysEvent ev; bool any = false;
        while (win_poll_event(g_win, ev)) {
            any = true;
            if (ev.kind == EVT_MOUSE && ev.mouse_left) {
                for (int i = 0; i < BTN_COUNT; i++) {
                    Btn& b = BUTTONS[i];
                    if (ev.mouse_x >= b.x && ev.mouse_x < b.x + b.w && ev.mouse_y >= b.y && ev.mouse_y < b.y + b.h) {
                        if (b.key >= '0' && b.key <= '9') press_digit(b.key);
                        else if (b.key == '.') { if (!g_has_dot) { press_digit('.'); g_has_dot = true; } }
                        else if (b.key == '=') press_equals();
                        else if (b.key == 'C') press_clear();
                        else press_op(b.key);
                    }
                }
            }
        }
        if (any) redraw();
        yield();
    }
}
