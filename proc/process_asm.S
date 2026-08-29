.section .text
.global enter_first_process
.type enter_first_process, @function
enter_first_process:
    mov 4(%esp), %eax
    mov %eax, %esp
    pop %eax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    popa
    add $8, %esp
    iret

.section .note.GNU-stack,"",@progbits
