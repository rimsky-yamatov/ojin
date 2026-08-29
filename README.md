# Ojin (応神) — a self-made OS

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

## What's inside
- i386 protected-mode kernel in freestanding C++17: GDT/IDT/PIC/PIT,
  physical/virtual memory management (paging), a heap allocator
- Drivers: PS/2 keyboard + mouse, ATA (PIO) disk, PCI enumeration,
  RTL8139 NIC, UHCI USB controller
- OjinFS: a custom block filesystem (superblock/bitmap/inodes, direct +
  indirect blocks), formats itself on first boot
- ELF32 loader, preemptive round-robin process scheduler, syscall ABI
