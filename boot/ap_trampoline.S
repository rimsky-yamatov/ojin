.code16
.section .text
.global ap_trampoline_start
ap_trampoline_start:
    cli
    cld
    ljmp $0x0000, $(1f - ap_trampoline_start + 0x8000)
1:
    xor %ax, %ax
    mov %ax, %ds

    lgdt (gdt_ptr_field - ap_trampoline_start + 0x8000)

    mov %cr0, %eax
    or $1, %eax
    mov %eax, %cr0

    ljmp $0x08, $(pmode_entry - ap_trampoline_start + 0x8000)

.align 4
gdt_ptr_field:
    .word 0
    .long 0
entry_point_field:
    .long 0
next_stack_index_field:
    .long 0
stack_array_base_field:
    .long 0

.code32
pmode_entry:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss

    mov $1, %eax
    lock xadd %eax, (next_stack_index_field - ap_trampoline_start + 0x8000)
    # eax now holds this AP's unique 0-based index; each stack slot is 4
    # bytes holding that AP's stack-top physical address (filled in by the BSP).
    mov (stack_array_base_field - ap_trampoline_start + 0x8000), %ebx
    mov (%ebx, %eax, 4), %esp
    push %eax
    # ap_entry(u32 cpu_index)
    mov (entry_point_field - ap_trampoline_start + 0x8000), %ecx
    call *%ecx
.hang:
    hlt
    jmp .hang

.global ap_trampoline_end
ap_trampoline_end:

.section .note.GNU-stack,"",@progbits
