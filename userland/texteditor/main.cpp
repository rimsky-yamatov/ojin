#include "ojin.h"
using namespace ojin;

namespace {
    constexpr int WIN_W = 640, WIN_H = 480, PAD = 8, LINE_H = 16;
    constexpr int MAX_LINES = 500, LINE_CAP = 100;
    char g_lines[MAX_LINES][LINE_CAP];
