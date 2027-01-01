/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Reset vector and startup */

#define LP_CLKRST_RESET_CAUSE_REG   0x600b0410
#define LP_AON_STORE8_REG           0x600b1020
#define LP_AON_STORE9_REG           0x600b1024
#define RESET_CAUSE_MASK            0x1f
#define RESET_CAUSE_DEEPSLEEP       5

#define PLIC_MXINT_ENABLE_REG       0x20001000
#define PLIC_MXINT_THRESH_REG       0x20001090
#define PLIC_MXINT_CONF_REG         0x200013fc
#define PLIC_UXINT_CONF_REG         0x200017fc

#define CSR_PCER_U                  0x800
#define CSR_PCMR_U                  0x801
#define MSTATUS_UIE_MIE             0x9
#define MTVEC_VECTORED              0x1

    .section .text._start, "ax"
    .globl  _start
    .type   _start, @function
_start:
    .option push
    .option norvc
    j       _init
    .option pop
    .size   _start, .-_start

/* Set up the machine and the C environment, then call main() */
    .section .text._init, "ax"
    .globl  _init
    .type   _init, @function
_init:
    csrw    mstatus, zero

    /* After a deep sleep wake-up, run the stub left in the LP AON registers */
    li      t1, LP_CLKRST_RESET_CAUSE_REG
    lw      t1, 0(t1)
    srli    t1, t1, 0
    andi    t1, t1, RESET_CAUSE_MASK
    li      t2, RESET_CAUSE_DEEPSLEEP
    beq     t1, t2, .Lwake
    j       .Lcold
.Lwake:
    li      t0, LP_AON_STORE9_REG
    lw      t0, 0(t0)
    li      t1, 1
    and     t0, t0, t1
    bne     t0, zero, .Lcold
    li      t1, LP_AON_STORE8_REG
    lw      t1, 0(t1)
    beq     t1, zero, .Lcold
    jalr    ra, 0(t1)

.Lcold:
    csrw    ustatus, zero
    csrw    mie, zero
    csrw    uie, zero
    csrr    a0, mhartid
    li      t0, 1
    li      t1, PLIC_MXINT_CONF_REG
    sw      t0, 0(t1)
    li      t1, PLIC_UXINT_CONF_REG
    sw      t0, 0(t1)
    li      t0, PLIC_MXINT_ENABLE_REG
    sw      zero, 0(t0)
    li      t0, 1
    csrw    CSR_PCER_U, t0
    li      t0, 1
    csrw    CSR_PCMR_U, t0
    li      gp, 0
    la      t0, _vector_table
    ori     t0, t0, MTVEC_VECTORED
    csrw    mtvec, t0
    li      t1, 1
    li      t0, PLIC_MXINT_THRESH_REG
    sw      t1, 0(t0)
    li      t0, MSTATUS_UIE_MIE
    csrw    mstatus, t0
    li      t1, 1
    csrw    ustatus, t1
    la      sp, __stack
    li      t0, 0
    bne     a0, t0, .Lmain

    /* Copy the initialised data: {start, end, load address} per entry */
    la      a1, _data_table_start
    la      a2, _data_table_end
    bge     a1, a2, .Lclear
.Lcopy_entry:
    lw      a3, 0(a1)
    lw      a4, 4(a1)
    lw      a5, 8(a1)
    j       .Lcopy_check
.Lcopy_word:
    lw      t0, 0(a5)
    sw      t0, 0(a3)
    addi    a3, a3, 4
    addi    a5, a5, 4
.Lcopy_check:
    bltu    a3, a4, .Lcopy_word
    addi    a1, a1, 12
    bltu    a1, a2, .Lcopy_entry

    /* Clear the zero-initialised data: {start, end} per entry */
.Lclear:
    la      a1, _bss_table_start
    la      a2, _bss_table_end
    bge     a1, a2, .Lmain
.Lclear_entry:
    lw      a3, 0(a1)
    lw      a4, 4(a1)
    j       .Lclear_check
.Lclear_word:
    sw      zero, 0(a3)
    addi    a3, a3, 4
.Lclear_check:
    bltu    a3, a4, .Lclear_word
    addi    a1, a1, 8
    bltu    a1, a2, .Lclear_entry
.Lmain:
    j       main
    .size   _init, .-_init
