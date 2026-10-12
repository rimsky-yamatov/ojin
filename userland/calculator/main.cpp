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
