/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_regs.h"

void uart_ll_update(uint32_t uart_no)
{
    while (REG_READ(UART_ID_REG(uart_no)) & UART_REG_UPDATE) {
    }
    REG_SET_BIT(UART_ID_REG(uart_no), UART_REG_UPDATE);
}

void uart_hal_clr_intsts_mask(uint32_t uart_no, uint32_t mask)
{
    REG_WRITE(UART_INT_CLR_REG(uart_no), mask);
}

void uart_hal_enable_intr_mask(uint32_t uart_no, uint32_t mask)
{
    REG_WRITE(UART_INT_ENA_REG(uart_no), mask | REG_READ(UART_INT_ENA_REG(uart_no)));
}

void uart_hal_disable_intr_mask(uint32_t uart_no, uint32_t mask)
{
    REG_WRITE(UART_INT_ENA_REG(uart_no), (~mask) & REG_READ(UART_INT_ENA_REG(uart_no)));
}

uint32_t uart_hal_get_intsts_mask(uint32_t uart_no, uint32_t mask)
{
    return REG_READ(UART_INT_ST_REG(uart_no)) & mask;
}

void uart_hal_enable_autobaud(uint32_t uart_no)
{
    REG_SET_BIT(UART_CONF0_REG(uart_no), UART_AUTOBAUD_EN);
    uart_ll_update(uart_no);
}

void uart_hal_disable_autobaud(uint32_t uart_no)
{
    REG_CLR_BIT(UART_CONF0_REG(uart_no), UART_AUTOBAUD_EN);
    uart_ll_update(uart_no);
}

uint32_t uart_hal_get_autobaud_sts(uint32_t uart_no)
{
    return REG_READ(UART_CONF0_REG(uart_no)) & UART_AUTOBAUD_EN;
}
