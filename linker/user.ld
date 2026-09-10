ENTRY(_start)
USER_VMA = 0x40000000;
SECTIONS
{
    . = USER_VMA;
    .text ALIGN(4K) : { *(.text*) }
    .rodata ALIGN(4K) : { *(.rodata*) }
