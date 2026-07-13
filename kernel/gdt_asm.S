.section .text
.global gdt_flush
.type gdt_flush, @function
gdt_flush:
    mov 4(%esp), %eax
    lgdt (%eax)
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss
    ljmp $0x08, $.flush_cs
.flush_cs:
    ret

.global tss_flush
.type tss_flush, @function
tss_flush:
    mov $0x28, %ax
    ltr %ax
    ret

.section .note.GNU-stack,"",@progbits
