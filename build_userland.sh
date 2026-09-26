#!/bin/bash
set -e
cd "$(dirname "$0")"
NAME="$1"
SRC_DIR="$2"
shift 2 || true
EXTRA="$@"
CXX="g++"
CXXFLAGS="-m32 -ffreestanding -fno-pie -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -mgeneral-regs-only -std=c++17 -Wall -Wextra -Wno-unused-parameter -O2 -Iuserland/libojin -Ishared"
mkdir -p build/userland/obj/$NAME
OBJS=()
for f in "$SRC_DIR"/*.cpp userland/libojin/ojin.cpp userland/libojin/crt0.cpp shared/liteclib.cpp $EXTRA; do
    [ -e "$f" ] || continue
    obj="build/userland/obj/$NAME/$(echo "$f" | tr '/' '_').o"
    echo "  cxx: $f -> $obj"
    $CXX $CXXFLAGS -c "$f" -o "$obj"
    OBJS+=("$obj")
done
echo "  link: build/userland/$NAME.elf"
$CXX -m32 -ffreestanding -nostdlib -static -T linker/user.ld -o "build/userland/$NAME.elf" "${OBJS[@]}" -lgcc
file "build/userland/$NAME.elf"
