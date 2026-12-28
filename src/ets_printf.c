/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

void ets_write_char(char c)
{
    void (*putc1)(char) = *(void (*volatile *)(char))G_PUTC1_ADDR;
    if (putc1) {
        putc1(c);
    }
    void (*putc2)(char) = *(void (*volatile *)(char))G_PUTC2_ADDR;
    if (putc2) {
        putc2(c);
    }
}

void ets_write_char_uart(char c)
{
    if (c == '\n') {
        uart_tx_one_char('\r');
        uart_tx_one_char('\n');
    } else if (c != '\r') {
        uart_tx_one_char((uint8_t)c);
    }
}

void ets_write_char_usb(char c)
{
    if (c == '\n') {
        uart_tx_one_char3('\r');
        uart_tx_one_char3('\n');
    } else if (c != '\r') {
        uart_tx_one_char3((uint8_t)c);
    }
}

void ets_install_lock(void (*lock)(void), void (*unlock)(void))
{
    *(void (*volatile *)(void))G_LOCK_FN_ADDR = lock;
    *(void (*volatile *)(void))G_UNLOCK_FN_ADDR = unlock;
}

void ets_install_putc1(void (*p)(char c))
{
    *(void (*volatile *)(char))G_PUTC1_ADDR = p;
}

void ets_install_putc2(void (*p)(char c))
{
    *(void (*volatile *)(char))G_PUTC2_ADDR = p;
}

void ets_install_uart_printf(void)
{
    *(void (*volatile *)(char))G_PUTC1_ADDR = ets_write_char_uart;
}

void ets_install_usb_printf(void)
{
    *(void (*volatile *)(char))G_PUTC2_ADDR = ets_write_char_usb;
}

void ets_set_printf_channel(uint8_t ch)
{
    *(volatile uint8_t *)G_PRINTF_CHANNEL_ADDR = ch;
}

uint8_t ets_get_printf_channel(void)
{
    return *(volatile uint8_t *)G_PRINTF_CHANNEL_ADDR;
}
