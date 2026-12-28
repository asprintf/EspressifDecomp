/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "ets_intr.h"
#include "rom_regs.h"

typedef struct {
    void (*handler)(void *);
    void *arg;
} intr_handler_item_t;

void intr_handler_set(int int_no, void (*fn)(void *), void *arg)
{
    intr_handler_item_t *table = (intr_handler_item_t *)G_INTR_HANDLER_TBL;
    table[int_no].handler = fn;
    table[int_no].arg = arg;
}

void esprv_intc_int_enable(int int_no)
{
    uint32_t mask = (uint32_t)int_no;
    REG_SET_BIT(INTC_INT_ENABLE_REG, mask);
    uint32_t prev;
    __asm__ volatile ("csrrs %0, mie, %1" : "=r"(prev) : "r"(mask));
    (void)prev;
}

void esprv_intc_int_disable(int int_no)
{
    uint32_t mask = (uint32_t)int_no;
    REG_CLR_BIT(INTC_INT_ENABLE_REG, mask);
    uint32_t prev;
    __asm__ volatile ("csrrc %0, mie, %1" : "=r"(prev) : "r"(mask));
    (void)prev;
}

void esprv_intc_int_set_type(int intr, int type)
{
    uint32_t bit = 1u << intr;
    uint32_t val = REG_READ(INTC_INT_TYPE_REG);
    if (type) {
        val |= bit;
    } else {
        val &= ~bit;
    }
    REG_WRITE(INTC_INT_TYPE_REG, val);
}

void esprv_intc_int_set_priority(int intr, int priority)
{
    REG_WRITE(INTMTX_CORE0_PRIO(intr), (uint32_t)priority);
}

void esprv_intc_int_set_threshold(int threshold)
{
    REG_WRITE(INTC_INT_THRESH_REG, (uint32_t)threshold);
}
