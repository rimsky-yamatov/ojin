// Support routines for programs compiled by Ojin's `cc` that #include
// <stdio.h>. This file is compiled standalone (own tiny syscall stubs,
// own copy of the printf-style formatter -- no dependency on crt0 or
// libojin, since this isn't linked in the normal sense: cc extracts the
// resulting machine code as a flat blob and splices it into the front of
// every compiled program's code section, then calls into it directly by
// address. See tools/build_cc_runtime.sh.
#include "../shared/syscall_defs.h"
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

extern "C" {
