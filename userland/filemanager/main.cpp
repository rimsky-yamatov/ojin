#include "ojin.h"
using namespace ojin;

namespace {
    constexpr int WIN_W = 420, WIN_H = 480, ROW_H = 22, PAD = 10;
    i32 g_win;
    char g_path[OJIN_MAX_PATH] = "/";
