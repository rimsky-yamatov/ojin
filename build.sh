#!/bin/bash
set -e
cd "$(dirname "$0")"
CXX="g++"
CC="gcc"
CXXFLAGS="-m32 -ffreestanding -fno-pie -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -mgeneral-regs-only -std=c++17 -Wall -Wextra -Wno-unused-parameter -O2 -Ikernel/include -Ishared -Ifs -Iproc -Igfx"
ASFLAGS="-m32"
mkdir -p build/obj
OBJS=()
compile_cpp() {
    local src="$1"
    local obj="build/obj/$(echo "$src" | tr '/' '_').o"
    echo "  cxx: $src"
    $CXX $CXXFLAGS -c "$src" -o "$obj"
    OBJS+=("$obj")
}
compile_asm() {
    local src="$1"
    local obj="build/obj/$(echo "$src" | tr '/' '_').o"
    echo "  asm: $src"
    $CC $ASFLAGS -c "$src" -o "$obj"
    OBJS+=("$obj")
}
echo "== assembling =="
for f in boot/*.S kernel/*.S drivers/*.S gfx/*.S fs/*.S proc/*.S; do
    [ -e "$f" ] || continue
    [ "$f" = "boot/ap_trampoline.S" ] && continue
    compile_asm "$f"
done
echo "== compiling kernel C++ =="
for f in kernel/*.cpp drivers/*.cpp gfx/*.cpp fs/*.cpp proc/*.cpp net/*.cpp shared/*.cpp; do
    [ -e "$f" ] || continue
    compile_cpp "$f"
done
echo "== linking kernel.elf =="
if [ ! -f build/initrd_embed.o ]; then
    printf '\x00' > build/initrd.bin
    (cd build && objcopy -I binary -O elf32-i386 -B i386 initrd.bin initrd_embed.o)
fi
$CXX -m32 -ffreestanding -nostdlib -static -T linker/kernel.ld -o build/kernel.elf \
    "${OBJS[@]}" build/initrd_embed.o -lgcc
echo "== build OK: $(du -h build/kernel.elf | cut -f1) =="
grub-file --is-x86-multiboot2 build/kernel.elf && echo "MULTIBOOT2: OK" || { echo "MULTIBOOT2: FAIL"; exit 1; }
