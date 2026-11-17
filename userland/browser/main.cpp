#include "ojin.h"
using namespace ojin;

namespace {
    constexpr int WIN_W = 700, WIN_H = 480, PAD = 8, LINE_H = 15;
    i32 g_win;
    char g_addr[128] = "10.0.2.2:80/";
    bool g_editing_addr = false;
    int g_addr_len = 0;
    constexpr int MAX_LINES = 400, LINE_CAP = 100;
