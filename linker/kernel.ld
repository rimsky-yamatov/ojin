ENTRY(_start)

KERNEL_VMA = 0x00100000;

PHDRS
{
    text   PT_LOAD FLAGS(5);
    rodata PT_LOAD FLAGS(4);
    data   PT_LOAD FLAGS(6);
}

SECTIONS
{
    . = KERNEL_VMA;
    _kernel_start = .;

    .multiboot ALIGN(8) : { *(.multiboot) } :text
    .text ALIGN(4K) : { *(.text*) } :text
    .rodata ALIGN(4K) : { *(.rodata*) } :rodata
    .data ALIGN(4K) : { *(.data*) } :data
    .bss ALIGN(4K) : {
        _bss_start = .;
        *(COMMON)
        *(.bss*)
        _bss_end = .;
    } :data

    . = ALIGN(4K);
    _kernel_end = .;

    /DISCARD/ : { *(.comment) *(.eh_frame*) *(.note*) }
}
