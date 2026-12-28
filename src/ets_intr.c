/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_regs.h"

extern void intr_handler_set(int int_no, void (*fn)(void *), void *arg);
extern void esprv_intc_int_disable(int int_no);
extern void esprv_intc_int_enable(int int_no);

void ets_intr_lock(void)
{
    uint32_t tmp;
    __asm__ volatile ("csrrci %0, mstatus, 8" : "=r"(tmp));
    (*(volatile uint32_t *)G_INTR_LOCK_NEST_ADDR)++;
}

void ets_intr_unlock(void)
{
    if (--(*(volatile uint32_t *)G_INTR_LOCK_NEST_ADDR) == 0) {
        uint32_t tmp;
        __asm__ volatile ("csrrsi %0, mstatus, 8" : "=r"(tmp));
    }
}

void ets_waiti0(void)
{
    __asm__ volatile ("wfi");
    ets_intr_unlock();
}

void ets_isr_attach(int intr, void (*handler)(void *), void *arg)
{
    intr_handler_set(intr, handler, arg);
}

void ets_isr_mask(uint32_t mask)
{
    esprv_intc_int_disable((int)mask);
}

void ets_isr_unmask(uint32_t mask)
{
    esprv_intc_int_enable((int)mask);
}

void intr_matrix_set(int cpu_no, uint32_t model_num, uint32_t intr_num)
{
    (void)cpu_no;
    REG_WRITE(INTERRUPT_CORE0_BASE + (model_num * 4u), intr_num);
}
