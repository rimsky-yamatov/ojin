#pragma once
#include "ojin/types.h"
enum : u8 { KEY_NONE=0, KEY_ENTER, KEY_BACKSPACE, KEY_TAB, KEY_ESCAPE, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_DELETE, KEY_HOME, KEY_END };
struct KeyEvent { char ascii; u8 special; bool pressed; bool shift, ctrl, alt; };
namespace keyboard {
    void init();
    bool poll_event(KeyEvent& out);
}
