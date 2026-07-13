.section .text

.macro ISR_NOERR num
.global isr\num
isr\num:
    cli
    push $0
    push $\num
    jmp isr_common_stub
.endm
    # TODO
