#if defined(__arm__)
.syntax unified
.arm

.section .text.bl_arm32_frame_thunks, "ax", %progbits
.align 5
.global bl_arm32_probe_vfpd32
.hidden bl_arm32_probe_vfpd32
.type bl_arm32_probe_vfpd32, %function
bl_arm32_probe_vfpd32:
    mov r0, #0
    vmov d16, r0, r0
    vmov d31, r0, r0
    bx lr
.size bl_arm32_probe_vfpd32, .-bl_arm32_probe_vfpd32

.align 5
.global bl_arm32_frame_thunks
.hidden bl_arm32_frame_thunks
.type bl_arm32_frame_thunks, %function

.macro ARM32_FRAME_THUNK common
    sub sp, sp, #8
    str r12, [sp]
    adr r12, .
    b \common
.endm

.macro ARM32_FRAME_COMMON common, d16
\common:
    sub sp, sp, #16
    .if \d16
    sub sp, sp, #128
    vpush {d0-d15}
    .else
    vpush {d16-d31}
    vpush {d0-d15}
    .endif
    stmdb sp!, {r0-r12, lr}

    ldr r0, [sp, #48]
    str r0, [sp, #324]
    ldr r0, [sp, #328]
    str r0, [sp, #48]
    adr r2, \common
    sub r2, r2, #4096
    add r12, sp, #336
    str r12, [sp, #316]
    mrs r12, apsr
    str r12, [sp, #312]

    mov r0, sp
    ldr r1, [sp, #324]
    sub r1, r1, r2
    lsr r1, r1, #4
    vmrs r2, fpscr
    str r2, [sp, #324]
    bl blArm32FrameDispatch
    str r0, [sp, #328]
    ldr r2, [sp, #324]
    vmsr fpscr, r2

    ldr r12, [sp, #312]
    msr APSR_nzcvqg, r12

    add r12, sp, #56
    .if \d16
    vldmia r12!, {d0-d15}
    .else
    vldmia r12!, {d0-d15}
    add r12, sp, #184
    vldmia r12!, {d16-d31}
    .endif

    ldmia sp, {r0-r7}
    ldr r8, [sp, #32]
    ldr r9, [sp, #36]
    ldr r10, [sp, #40]
    ldr r11, [sp, #44]
    ldr r12, [sp, #48]
    ldr lr, [sp, #52]

    add sp, sp, #328
    ldr pc, [sp], #8
.endm

.global bl_arm32_frame_thunks
.hidden bl_arm32_frame_thunks
.type bl_arm32_frame_thunks, %function
bl_arm32_frame_thunks:
.rept 256
    ARM32_FRAME_THUNK .Lcommon_d32_start
.endr
.size bl_arm32_frame_thunks, .-bl_arm32_frame_thunks

.type .Lcommon_d32_start, %function
ARM32_FRAME_COMMON .Lcommon_d32_start, 0

.align 5
.global bl_arm32_frame_thunks_d16
.hidden bl_arm32_frame_thunks_d16
.type bl_arm32_frame_thunks_d16, %function
bl_arm32_frame_thunks_d16:
.rept 256
    ARM32_FRAME_THUNK .Lcommon_d16_start
.endr
.size bl_arm32_frame_thunks_d16, .-bl_arm32_frame_thunks_d16

.type .Lcommon_d16_start, %function
ARM32_FRAME_COMMON .Lcommon_d16_start, 1
#endif

.section .note.GNU-stack, "", %progbits
