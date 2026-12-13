#!/bin/bash
set -e
cd "$(dirname "$0")/.."
mkdir -p build
gcc -m32 -c boot/ap_trampoline.S -o build/ap_trampoline.o
ld -m elf_i386 -T linker/ap_trampoline.ld -o build/ap_trampoline.elf build/ap_trampoline.o
objcopy -O binary build/ap_trampoline.elf build/ap_trampoline.bin
SIZE=$(stat -c%s build/ap_trampoline.bin)
echo "AP trampoline: $SIZE bytes"
python3 - "$SIZE" <<'PYEOF'
import sys, subprocess
size = int(sys.argv[1])
with open("build/ap_trampoline.bin", "rb") as f:
    data = f.read()
syms = {}
out = subprocess.check_output(["nm", "build/ap_trampoline.elf"]).decode()
for line in out.splitlines():
    parts = line.split()
    if len(parts) == 3:
        addr, _, name = parts
