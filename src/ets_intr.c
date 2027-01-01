/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "ets_intr.h"
#include "rom_regs.h"

uint32_t ets_intr_count;

void ets_intr_lock(void)
{
    uint32_t tmp;
    __asm__ volatile ("csrrci %0, mstatus, 8" : "=r"(tmp));
    ets_intr_count++;
}

void ets_intr_unlock(void)
{
    if (--ets_intr_count == 0) {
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
    REG_WRITE((model_num << 2) + INTERRUPT_CORE0_BASE, intr_num);
}
