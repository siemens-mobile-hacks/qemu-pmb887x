/* SPDX-License-Identifier: GPL-2.0-or-later */
.syntax unified
.arch armv7-a
.arch_extension sec
.arm
.equ GICD_CTLR, 0x08000000
.equ GICD_SGIR, 0x08000f00
.equ GICC_CTLR, 0x08010000
.equ GICC_PMR, 4
.equ GICC_ENABLE_GROUP0_FIQ, 9
.equ GICD_SGI_TO_SELF, (2 << 24)
.equ SCR_NS_FIQ, 5
.equ SVC_MODE_IRQ_FIQ_MASKED, 0xd3
.equ SYS_EXIT_EXTENDED, 0x20

.global _start
_start:
    ldr r0, =vectors
    mcr p15, 0, r0, c12, c0, 1
    ldr r0, =GICD_CTLR
    mov r1, #1
    str r1, [r0]
    ldr r0, =GICC_CTLR
    mov r1, #255
    str r1, [r0, #GICC_PMR]
    mov r1, #GICC_ENABLE_GROUP0_FIQ
    str r1, [r0]
    mov r5, #0
    adr r4, destination
    smc #0

.balign 32
vectors:
    b fail
    b fail
    b monitor
    b fail
    b fail
    b fail
    b fail
    b fiq

monitor:
    mrc p15, 0, r0, c1, c1, 0
    orr r0, r0, #SCR_NS_FIQ
    mcr p15, 0, r0, c1, c1, 0
    isb
    msr spsr_cxsf, #SVC_MODE_IRQ_FIQ_MASKED
    /* Warm the return target before raising the FIQ on the second visit. */
    cmp r5, #0
    beq return_to_guest
    ldr r0, =GICD_SGIR
    mov r1, #GICD_SGI_TO_SELF
    str r1, [r0]
    dsb sy
return_to_guest:
    ldm r4, {pc}^
destination:
    .word guest

guest:
    add r5, r5, #1
    cmp r5, #1
    beq request
    b fail
request:
    smc #0
    b fail

fiq:
    cmp r5, #1
    bne fail
    adr r1, success
    b done
fail:
    adr r1, failure
done:
    mov r0, #SYS_EXIT_EXTENDED
    svc #0x123456
    b .
success: .word 0x20026, 0
failure: .word 0x20026, 1
