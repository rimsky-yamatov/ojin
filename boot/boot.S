.set MB2_MAGIC, 0xE85250D6
.set MB2_ARCH_I386, 0
.set FB_WIDTH, 1024
.set FB_HEIGHT, 768
.set FB_DEPTH, 32

.section .multiboot, "a"
.align 8
mb2_header_start:
    .long MB2_MAGIC
