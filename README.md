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

