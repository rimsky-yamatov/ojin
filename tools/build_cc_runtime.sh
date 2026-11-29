#!/bin/bash
set -e
cd "$(dirname "$0")/.."
mkdir -p build/cc_runtime_obj
CXXFLAGS="-m32 -ffreestanding -fno-pie -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -mgeneral-regs-only -std=c++17 -O2 -Ishared"
g++ $CXXFLAGS -c userland/cc_runtime/runtime.cpp -o build/cc_runtime_obj/runtime.o
g++ $CXXFLAGS -c shared/liteclib.cpp -o build/cc_runtime_obj/liteclib.o
ld -m elf_i386 -Ttext 0x40000054 --oformat elf32-i386 -o build/cc_runtime.elf build/cc_runtime_obj/runtime.o build/cc_runtime_obj/liteclib.o
objcopy -O binary -j .text -j .rodata -j .data build/cc_runtime.elf build/cc_runtime.bin
SIZE=$(stat -c%s build/cc_runtime.bin)
echo "cc runtime blob: $SIZE bytes"
python3 - "$SIZE" <<'PYEOF'
import sys, subprocess
size = int(sys.argv[1])
with open("build/cc_runtime.bin", "rb") as f:
    data = f.read()
out_lines = subprocess.check_output(["nm", "build/cc_runtime.elf"]).decode().splitlines()
syms = {}
for line in out_lines:
    parts = line.split()
    if len(parts) == 3 and parts[1] in ("T", "t"):
        syms[parts[2]] = int(parts[0], 16)
base = 0x40000054
names = ["printf", "putchar", "puts", "fopen", "fclose", "fread", "fwrite", "fgets", "fputs",
         "malloc", "free", "atoi", "abs",
         "strlen", "strcmp", "strncmp", "strcpy", "strncpy", "strcat", "strchr", "strrchr",
         "memcpy", "memset", "memmove", "memcmp"]
missing = [n for n in names if n not in syms]
if missing:
