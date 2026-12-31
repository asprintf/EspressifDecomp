/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdarg.h>
#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"
#include "rom_data.h"

/* Format val in the given radix into buf, and return the number of characters written. */
int _cvt(unsigned long long val, char *buf, long radix, const char *digits)
{
    char temp[32];
    char *cp = temp;
    int length = 0;

    if (val == 0) {
        *cp++ = '0';
    } else {
        while (val) {
            *cp++ = digits[val % radix];
            val /= radix;
        }
    }
    while (cp != temp) {
        *buf++ = *--cp;
        length++;
    }
    *buf = '\0';
    return length;
}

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
    ets_printf_lock = lock;
    ets_printf_unlock = unlock;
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

uint32_t ets_get_printf_channel(void)
{
    return *(const uint8_t *)G_PRINTF_CHANNEL_ADDR;
}

int ets_printf(const char *fmt, ...)
{
    if (*(const uint32_t *)G_PUTC1_ADDR == 0u && *(const uint32_t *)G_PUTC2_ADDR == 0u) {
        return 0;
    }
    va_list ap;
    va_start(ap, fmt);
    void (*lock)(void) = *(void (*volatile *)(void))G_LOCK_FN_ADDR;
    if (lock) {
        lock();
    }
    int ret = ets_vprintf(ets_write_char, fmt, ap);
    void (*unlock)(void) = *(void (*volatile *)(void))G_UNLOCK_FN_ADDR;
    if (unlock) {
        unlock();
    }
    va_end(ap);
    return ret;
}
