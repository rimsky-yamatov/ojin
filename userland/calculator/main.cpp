#include "ojin.h"
using namespace ojin;

namespace {
    constexpr i64 SCALE = 10000;
    constexpr int WIN_W = 260, WIN_H = 340;
    i32 g_win;
    char g_display[32] = "0";
    i64 g_acc = 0; char g_pending_op = 0; bool g_fresh = true;
    bool g_has_dot = false;

