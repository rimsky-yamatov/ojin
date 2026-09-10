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
