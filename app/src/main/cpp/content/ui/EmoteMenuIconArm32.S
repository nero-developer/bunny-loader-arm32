#if defined(__arm__)

    .syntax unified
    .arm
    .text
    .p2align 2
    .globl  blEmoteMenuIconBridge
    .hidden blEmoteMenuIconBridge
    .type   blEmoteMenuIconBridge, %function
blEmoteMenuIconBridge:
    sub     sp, sp, #16
    vpush   {d0-d15}
    stmdb   sp!, {r0-r12, lr}
    add     r12, sp, #200
    str     r12, [sp, #188]
    mrs     r12, apsr
    str     r12, [sp, #184]
    mov     r0, sp
    bl      blEmoteMenuIconStageArm32
    str     r0, [sp, #192]
    ldr     r12, [sp, #184]
    msr     APSR_nzcvq, r12
    add     r12, sp, #56
    vldmia  r12!, {d0-d15}
    ldmia   sp, {r0-r7}
    ldr     r8, [sp, #32]
    ldr     r9, [sp, #36]
    ldr     r10, [sp, #40]
    ldr     r11, [sp, #44]
    ldr     r12, [sp, #48]
    ldr     lr, [sp, #52]
    ldr     r12, [sp, #192]
    add     sp, sp, #200
    bx      r12
    .size   blEmoteMenuIconBridge, . - blEmoteMenuIconBridge

#endif

    .section .note.GNU-stack, "", %progbits
