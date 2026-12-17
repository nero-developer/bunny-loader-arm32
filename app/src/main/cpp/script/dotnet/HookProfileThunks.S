#if defined(__aarch64__)

    .text

.macro BL_HP_COMMON name, pre
    .p2align 2
    .globl  \name
    .hidden \name
    .type   \name, %function
\name:
    .cfi_startproc
    sub     sp, sp, #352
    .cfi_def_cfa_offset 352
    stp     x29, x30, [sp, #128]
    .cfi_offset w29, -224
    .cfi_offset w30, -216
    add     x29, sp, #128
    .cfi_def_cfa w29, 224
    stp     x0, x1, [sp, #144]
    stp     x2, x3, [sp, #160]
    stp     x4, x5, [sp, #176]
    stp     x6, x7, [sp, #192]
    stp     x8, x17, [sp, #208]
    stp     d0, d1, [sp, #224]
    stp     d2, d3, [sp, #240]
    stp     d4, d5, [sp, #256]
    stp     d6, d7, [sp, #272]
    add     x9, sp, #352
    ldp     x10, x11, [x9, #0]
    stp     x10, x11, [sp, #0]
    ldp     x10, x11, [x9, #16]
    stp     x10, x11, [sp, #16]
    ldp     x10, x11, [x9, #32]
    stp     x10, x11, [sp, #32]
    ldp     x10, x11, [x9, #48]
    stp     x10, x11, [sp, #48]
    ldp     x10, x11, [x9, #64]
    stp     x10, x11, [sp, #64]
    ldp     x10, x11, [x9, #80]
    stp     x10, x11, [sp, #80]
    ldp     x10, x11, [x9, #96]
    stp     x10, x11, [sp, #96]
    ldp     x10, x11, [x9, #112]
    stp     x10, x11, [sp, #112]
    mov     x0, x17
    add     x1, sp, #336
    add     x2, sp, #352
    bl      \pre
    mov     x9, x0
    ldp     x0, x1, [sp, #144]
    ldp     x2, x3, [sp, #160]
    ldp     x4, x5, [sp, #176]
    ldp     x6, x7, [sp, #192]
    ldr     x8, [sp, #208]
    ldp     d0, d1, [sp, #224]
    ldp     d2, d3, [sp, #240]
    ldp     d4, d5, [sp, #256]
    ldp     d6, d7, [sp, #272]
    blr     x9
    stp     x0, x1, [sp, #288]
    stp     d0, d1, [sp, #304]
    stp     d2, d3, [sp, #320]
    ldr     x0, [sp, #336]
    bl      bl_hp_post
    ldp     x0, x1, [sp, #288]
    ldp     d0, d1, [sp, #304]
    ldp     d2, d3, [sp, #320]
    ldp     x29, x30, [sp, #128]
    add     sp, sp, #352
    ret
    .cfi_endproc
    .size   \name, . - \name
.endm

BL_HP_COMMON bl_hp_enter_common, bl_hp_enter_pre
BL_HP_COMMON bl_hp_orig_common, bl_hp_orig_pre

    .p2align 3
    .globl  bl_hp_enter_thunks
    .hidden bl_hp_enter_thunks
    .type   bl_hp_enter_thunks, %function
bl_hp_enter_thunks:
    .rept 2048
    adr     x17, .
    b       bl_hp_enter_common
    .endr
    .size   bl_hp_enter_thunks, . - bl_hp_enter_thunks

    .p2align 3
    .globl  bl_hp_orig_thunks
    .hidden bl_hp_orig_thunks
    .type   bl_hp_orig_thunks, %function
bl_hp_orig_thunks:
    .rept 2048
    adr     x17, .
    b       bl_hp_orig_common
    .endr
    .size   bl_hp_orig_thunks, . - bl_hp_orig_thunks

#endif

#if defined(__arm__)

    .syntax unified
    .arm
    .text

.macro BL_HP_ARM_COMMON name, pre
    .p2align 2
    .globl  \name
    .hidden \name
    .type   \name, %function
\name:
    .cfi_startproc
    stmdb   sp!, {r4-r7, lr}
    .cfi_def_cfa_offset 20
    .cfi_offset r4, -20
    .cfi_offset r5, -16
    .cfi_offset r6, -12
    .cfi_offset r7, -8
    .cfi_offset lr, -4
    sub     sp, sp, #260
    .cfi_def_cfa_offset 280
    mov     r4, sp
    add     r5, r4, #128
    stmia   r5, {r0-r3}
    str     r12, [r4, #144]
    add     r5, r4, #280
    mov     r6, r4
    mov     r7, #32
.Lhp_copy_args\@:
    ldr     r0, [r5], #4
    str     r0, [r6], #4
    subs    r7, r7, #1
    bne     .Lhp_copy_args\@
    mov     r0, r12
    add     r1, r4, #152
    add     r2, r4, #280
    bl      \pre
    mov     r4, sp
    str     r0, [r4, #148]
    add     r5, r4, #128
    ldmia   r5, {r0-r3}
    ldr     r12, [r4, #148]
    blx     r12
    mov     r4, sp
    str     r0, [r4, #192]
    str     r1, [r4, #196]
    str     r2, [r4, #200]
    str     r3, [r4, #204]
    vstr    d0, [r4, #160]
    vstr    d1, [r4, #168]
    vstr    d2, [r4, #176]
    vstr    d3, [r4, #184]
    ldr     r0, [r4, #152]
    ldr     r1, [r4, #156]
    bl      bl_hp_post
    mov     r4, sp
    ldr     r0, [r4, #192]
    ldr     r1, [r4, #196]
    ldr     r2, [r4, #200]
    ldr     r3, [r4, #204]
    vldr    d0, [r4, #160]
    vldr    d1, [r4, #168]
    vldr    d2, [r4, #176]
    vldr    d3, [r4, #184]
    add     sp, r4, #280
    .cfi_def_cfa sp, 0
    add     r12, r4, #260
    ldmia   r12, {r4-r7, lr}
    .cfi_restore r4
    .cfi_restore r5
    .cfi_restore r6
    .cfi_restore r7
    .cfi_restore lr
    bx      lr
    .cfi_endproc
    .size   \name, . - \name
.endm

BL_HP_ARM_COMMON bl_hp_enter_common, bl_hp_enter_pre
BL_HP_ARM_COMMON bl_hp_orig_common, bl_hp_orig_pre

    .p2align 3
    .globl  bl_hp_enter_thunks
    .hidden bl_hp_enter_thunks
    .type   bl_hp_enter_thunks, %function
bl_hp_enter_thunks:
    .rept 2048
    adr     r12, .
    b       bl_hp_enter_common
    .endr
    .size   bl_hp_enter_thunks, . - bl_hp_enter_thunks

    .p2align 3
    .globl  bl_hp_orig_thunks
    .hidden bl_hp_orig_thunks
    .type   bl_hp_orig_thunks, %function
bl_hp_orig_thunks:
    .rept 2048
    adr     r12, .
    b       bl_hp_orig_common
    .endr
    .size   bl_hp_orig_thunks, . - bl_hp_orig_thunks

#endif

    .section .note.GNU-stack, "", %progbits
