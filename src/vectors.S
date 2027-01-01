/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Entry of every interrupt and exception taken through mtvec */

#define INTC_INT_PRI_BASE_REG   0x20001010
#define INTC_INT_THRESH_REG     0x20001090
#define MSTATUS_MIE             0x8

#define FRAME_SIZE              144
#define FRAME_MEPC              0
#define FRAME_RA                4
#define FRAME_SP                8
#define FRAME_GP                12
#define FRAME_TP                16
#define FRAME_T0                20
#define FRAME_MSTATUS           128
#define FRAME_MCAUSE            132
#define FRAME_MTVAL             136
#define FRAME_THRESH            140

    .section .text._interrupt_handler, "ax"
    .globl  _interrupt_handler
    .type   _interrupt_handler, @function
_interrupt_handler:
    addi    sp, sp, -FRAME_SIZE
    sw      ra, FRAME_RA(sp)
    sw      t0, FRAME_T0(sp)
    sw      t1, 24(sp)
    sw      t2, 28(sp)
    sw      s0, 32(sp)
    sw      s1, 36(sp)
    sw      a0, 40(sp)
    sw      a1, 44(sp)
    sw      a2, 48(sp)
    sw      a3, 52(sp)
    sw      a4, 56(sp)
    sw      a5, 60(sp)
    sw      a6, 64(sp)
    sw      a7, 68(sp)
    sw      s2, 72(sp)
    sw      s3, 76(sp)
    sw      s4, 80(sp)
    sw      s5, 84(sp)
    sw      s6, 88(sp)
    sw      s7, 92(sp)
    sw      s8, 96(sp)
    sw      s9, 100(sp)
    sw      s10, 104(sp)
    sw      s11, 108(sp)
    sw      t3, 112(sp)
    sw      t4, 116(sp)
    sw      t5, 120(sp)
    sw      t6, 124(sp)
    addi    s0, sp, FRAME_SIZE
    sw      s0, FRAME_SP(sp)
    csrr    s1, mstatus
    csrr    s2, mepc
    csrr    a1, mcause
    li      t0, INTC_INT_THRESH_REG
    lw      s0, 0(t0)
    la      ra, .Lreturn
    bge     a1, zero, .Lexception

    /* Interrupt: raise the threshold above its priority and allow nesting */
    li      t1, 0x7fffffff
    and     a0, a1, t1
    li      t1, INTC_INT_PRI_BASE_REG
    slli    t2, a0, 2
    add     t1, t1, t2
    lw      s5, 0(t1)
    addi    s5, s5, 1
    sw      s5, 0(t0)
    fence
    li      t0, MSTATUS_MIE
    csrs    mstatus, t0
    j       _global_interrupt_handler

.Lexception:
    sw      s0, FRAME_THRESH(sp)
    sw      s1, FRAME_MSTATUS(sp)
    sw      s2, FRAME_MEPC(sp)
    sw      a1, FRAME_MCAUSE(sp)
    csrr    s4, mtval
    sw      s4, FRAME_MTVAL(sp)
    sw      gp, FRAME_GP(sp)
    sw      tp, FRAME_TP(sp)
    mv      a0, sp
    j       ets_fatal_exception_handler

.Lreturn:
    li      t0, MSTATUS_MIE
    csrc    mstatus, t0
    li      t0, INTC_INT_THRESH_REG
    sw      s0, 0(t0)
    csrw    mstatus, s1
    csrw    mepc, s2
    lw      ra, FRAME_RA(sp)
    lw      t0, FRAME_T0(sp)
    lw      t1, 24(sp)
    lw      t2, 28(sp)
    lw      s0, 32(sp)
    lw      s1, 36(sp)
    lw      a0, 40(sp)
    lw      a1, 44(sp)
    lw      a2, 48(sp)
    lw      a3, 52(sp)
    lw      a4, 56(sp)
    lw      a5, 60(sp)
    lw      a6, 64(sp)
    lw      a7, 68(sp)
    lw      s2, 72(sp)
    lw      s3, 76(sp)
    lw      s4, 80(sp)
    lw      s5, 84(sp)
    lw      s6, 88(sp)
    lw      s7, 92(sp)
    lw      s8, 96(sp)
    lw      s9, 100(sp)
    lw      s10, 104(sp)
    lw      s11, 108(sp)
    lw      t3, 112(sp)
    lw      t4, 116(sp)
    lw      t5, 120(sp)
    lw      t6, 124(sp)
    lw      sp, FRAME_SP(sp)
    mret
    .size   _interrupt_handler, .-_interrupt_handler
