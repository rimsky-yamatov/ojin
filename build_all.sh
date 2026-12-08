#!/bin/bash
set -e
cd "$(dirname "$0")"
echo "############ userland apps ############"
./build_userland.sh terminal userland/terminal
./build_userland.sh filemanager userland/filemanager
./build_userland.sh texteditor userland/texteditor
./build_userland.sh calculator userland/calculator
./build_userland.sh cc userland/cc
./build_userland.sh browser userland/browser

echo "############ initrd ############"
mkdir -p build
python3 tools/pack_initrd.py build/initrd.bin \
    terminal.elf=build/userland/terminal.elf \
    filemanager.elf=build/userland/filemanager.elf \
    edit.elf=build/userland/texteditor.elf \
    calculator.elf=build/userland/calculator.elf \
    cc.elf=build/userland/cc.elf \
    browser.elf=build/userland/browser.elf

cd build && objcopy -I binary -O elf32-i386 -B i386 initrd.bin initrd_embed.o && cd ..

echo "############ AP trampoline ############"
./tools/build_trampoline.sh

echo "############ kernel ############"
rm -rf build/obj build/kernel.elf
./build.sh

echo "############ final link ############"
g++ -m32 -ffreestanding -nostdlib -static -T linker/kernel.ld -o build/kernel.elf \
    build/obj/*.o build/initrd_embed.o -lgcc
grub-file --is-x86-multiboot2 build/kernel.elf && echo "MULTIBOOT2: OK"

echo "############ iso ############"
cp build/kernel.elf iso/boot/kernel.elf
grub-mkrescue -o build/ojin.iso iso 2>&1 | tail -3
echo "== build_all.sh complete: build/ojin.iso =="
