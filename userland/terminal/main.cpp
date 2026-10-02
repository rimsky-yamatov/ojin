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
