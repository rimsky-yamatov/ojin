# Ojin (応神) — a self-made OS

[![build](https://github.com/rimsky-yamatov/ojin/actions/workflows/build.yml/badge.svg)](https://github.com/rimsky-yamatov/ojin/actions/workflows/build.yml)

## Quick start
Run the prebuilt ISO in QEMU (or import into VirtualBox/VMware as a CD):

    qemu-system-i386 -cdrom ojin.iso -m 128M -vga std

Click "Applications" (bottom-left) to launch apps, or use the Terminal
(commands: help, ls, cd, pwd, cat, write, mkdir, rm, run, cc, edit, ...).
A sample program is at Documents/hello.c — try:

    cc Documents/hello.c hello.elf
    run hello.elf

To get a persistent disk (files survive reboots), add a second drive:

    qemu-system-i386 -cdrom ojin.iso -m 128M -vga std \
      -drive file=disk.img,if=ide,index=0,media=disk,format=raw
    # (create disk.img first: qemu-img create -f raw disk.img 32M)

## Rebuilding from source
Requires: gcc-multilib/g++-multilib, grub-pc-bin, xorriso, mtools.

    ./build_all.sh   # produces build/ojin.iso

Every push to `main` is built by GitHub Actions (`.github/workflows/build.yml`);
the ISO, `kernel.elf` and checksums are attached to each run as artifacts, and
pushing a `v*` tag publishes them as a GitHub release.

## What's inside
- i386 protected-mode kernel in freestanding C++17: GDT/IDT/PIC/PIT,
  physical/virtual memory management (paging), a heap allocator
- Drivers: PS/2 keyboard + mouse, ATA (PIO) disk, PCI enumeration,
  RTL8139 NIC, UHCI USB controller
- OjinFS: a custom block filesystem (superblock/bitmap/inodes, direct +
  indirect blocks), formats itself on first boot
- ELF32 loader, preemptive round-robin process scheduler, syscall ABI
  via int 0x80
- Networking: ARP/IPv4/ICMP/UDP/a minimal blocking TCP, plus an HTTP/1.0
  GET client (`wget`/`ping`/`myip` in the terminal, and a Browser app).
  Static IP 10.0.2.15, matching QEMU's default usermode networking —
  boot with `-netdev user,id=n1 -device rtl8139,netdev=n1` to use it
- SMP: parses ACPI/MADT to find all CPU cores and brings up the extra
  ones (APs) via the LAPIC INIT-SIPI-SIPI sequence and a real-mode
  trampoline; each proves it's alive with a heartbeat, then halts (not
  integrated into the scheduler — see kernel/smp.cpp for why)
- USB: UHCI controller reset + per-port reset with device presence/speed
  detection (`-usb -device usb-tablet` to see it detect something)
- A kernel-space GUI compositor (window manager) with an Ubuntu-styled
  desktop and taskbar
- Userland: Terminal (shell), File Manager, Text Editor, Calculator,
  Browser, and `cc` — a small hand-written C compiler (preprocessor,
  lexer/parser/x86 codegen/ELF writer) that compiles a useful subset of
  C directly to native Ojin executables, including pointer-typed
  declarations (`int* p`). Has real macros (object- and function-like),
  `#ifdef`/`#ifndef`/`#else`/`#endif`, and `#include <stdio.h>` /
  `<string.h>` / `<stdlib.h>` for a genuine variadic
  `printf`/`putchar`/`puts`, `fopen`/`fclose`/`fread`/`fwrite`/`fgets`/
  `fputs`, `malloc`/`free` (a simple bump allocator — `free` is a
  documented no-op), `atoi`/`abs`, and `strlen`/`strcmp`/`strncmp`/
  `strcpy`/`strncpy`/`strcat`/`strchr`/`strrchr`/`memcpy`/`memset`/
  `memmove`/`memcmp` (the stdio/string/stdlib runtime is compiled
  separately with a real compiler and spliced into cc's output as
  machine code — see userland/cc_runtime/)
- An animated 応神 boot splash
