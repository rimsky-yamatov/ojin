// A minimal C compiler for Ojin. int/char, functions with int params,
// locals, if/else, while, for, return, arithmetic/comparison/logical
// ops, pointers (&, *, indexing), string literals, recursion. Has a real
// text preprocessor (#define object/function-like macros, #undef,
// #ifdef/#ifndef/#else/#endif, #include). #include <stdio.h>,
// <string.h>, or <stdlib.h> all link in the same small runtime
// (compiled separately by a real compiler, spliced in as a machine-code
// blob -- see userland/cc_runtime/), providing: a genuine variadic
// printf, putchar/puts, fopen/fclose/fread/fwrite/fgets/fputs,
// malloc/free (a simple bump allocator -- free() is a documented no-op),
