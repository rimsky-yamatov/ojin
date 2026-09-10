#include "ojin.h"
extern int main();
extern "C" void _start() {
    int code = main();
    (void)code;
    ojin::exit();
}
