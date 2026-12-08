#!/bin/bash
set -e
cd "$(dirname "$0")/.."
mkdir -p build
gcc -m32 -c boot/ap_trampoline.S -o build/ap_trampoline.o
ld -m elf_i386 -T linker/ap_trampoline.ld -o build/ap_trampoline.elf build/ap_trampoline.o
objcopy -O binary build/ap_trampoline.elf build/ap_trampoline.bin
