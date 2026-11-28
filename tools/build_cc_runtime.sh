#!/bin/bash
set -e
cd "$(dirname "$0")/.."
mkdir -p build/cc_runtime_obj
CXXFLAGS="-m32 -ffreestanding -fno-pie -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -mgeneral-regs-only -std=c++17 -O2 -Ishared"
g++ $CXXFLAGS -c userland/cc_runtime/runtime.cpp -o build/cc_runtime_obj/runtime.o
g++ $CXXFLAGS -c shared/liteclib.cpp -o build/cc_runtime_obj/liteclib.o
