.section .text
.global enter_first_process
.type enter_first_process, @function
enter_first_process:
    mov 4(%esp), %eax
    mov %eax, %esp
