.set MB2_MAGIC, 0xE85250D6
.set MB2_ARCH_I386, 0
.set FB_WIDTH, 1024
.set FB_HEIGHT, 768
.set FB_DEPTH, 32

.section .multiboot, "a"
.align 8
mb2_header_start:
    .long MB2_MAGIC
    .long MB2_ARCH_I386
    .long mb2_header_end - mb2_header_start
    .long -(MB2_MAGIC + MB2_ARCH_I386 + (mb2_header_end - mb2_header_start))

    .align 8
fb_tag_start:
    .short 5
    .short 0
    .long fb_tag_end - fb_tag_start
    .long FB_WIDTH
    .long FB_HEIGHT
    .long FB_DEPTH
fb_tag_end:

    .align 8
info_tag_start:
    .short 1
    .short 0
    .long info_tag_end - info_tag_start
    .long 6
    .long 8
info_tag_end:

    .align 8
    .short 0
    .short 0
    .long 8
mb2_header_end:

.section .bss
.align 16
stack_bottom:
    .skip 65536
stack_top:

.section .text
.global _start
.type _start, @function
_start:
    cli
    mov $stack_top, %esp
    mov %esp, %ebp
    push %ebx
    push %eax
    call kmain
    cli
.hang:
    hlt
    jmp .hang

.section .note.GNU-stack,"",@progbits
