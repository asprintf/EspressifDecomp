/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-strict-aliasing */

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

/*
 * %[-][0][width][.precision][l|ll](c|d|u|x|X|p|s|%). The converted text and its length are
 * kept between conversions, so "%%" and unknown conversions print what is left of the last one.
 */
int ets_vprintf(void (*putc_fn)(char c), const char *fmt, va_list ap)
{
    char buf[32];
    const char *str = buf;
    int length = 0;
    long long val = 0;
    int res = 0;

    while (*fmt != '\0') {
        unsigned char c = *fmt;
        if (c == '%') {

        int left = 0;
        int zero_pad = 0;
        int width = 0;
        int is_long_long = 0;
        int sign = 0;

        c = fmt[1];
        if (c == '-') {
            left = 1;
            c = fmt[2];
            fmt += 3;
        } else {
            fmt += 2;
        }
        if (c == '0') {
            zero_pad = 1;
            c = *fmt++;
        }
        while ((unsigned char)(c - '0') <= 9) {
            width = width * 10 + c - '0';
            c = *fmt++;
        }
        if (c == '.') {
            zero_pad++;
            c = *fmt++;
            while ((unsigned char)(c - '0') <= 9) {
                c = *fmt++;
            }
        }
        if (c == 'l') {
            c = *fmt++;
            if (c == 'l') {
                c = *fmt++;
                is_long_long = 1;
            }
        }

        if (c == 'd' || c == 'D' || c == 'u' || c == 'U' || c == 'x' || c == 'X' || c == 'p') {
            if (is_long_long) {
                val = va_arg(ap, long long);
            } else {
                val = va_arg(ap, long);
            }
            if ((c & 0xDF) == 'D') {
                if (val < 0) {
                    val = -val;
                    sign = '-';
                }
            } else if (!is_long_long) {
                val = (uint32_t)val;
            }
        }

        switch (c) {
        case 'c':
        case 'C':
            putc_fn((unsigned char)va_arg(ap, int));
            res++;
            continue;
        case '%':
            putc_fn('%');
            break;
        case 's':
        case 'S':
            str = va_arg(ap, const char *);
            if (str == NULL) {
                str = "<null>";
            }
            for (length = 0; str[length] != '\0'; length++) {
            }
            break;
        case 'p':
            putc_fn('0');
            putc_fn('x');
            zero_pad = 1;
            width = 8;
            length = _cvt(val, buf, 16, "0123456789abcdef");
            str = buf;
            break;
        case 'd':
        case 'D':
        case 'u':
        case 'U':
            length = _cvt(val, buf, 10, "0123456789");
            str = buf;
            break;
        case 'x':
            length = _cvt(val, buf, 16, "0123456789abcdef");
            str = buf;
            break;
        case 'X':
            length = _cvt(val, buf, 16, "0123456789ABCDEF");
            str = buf;
            break;
        default:
            putc_fn('%');
            putc_fn(c);
            res += 2;
            break;
        }

        width -= length;
        if (sign) {
            width--;
        }
        int pad = ' ';
        if (zero_pad) {
            if (sign) {
                putc_fn(sign);
                res++;
            }
            pad = '0';
        }
        if (!left) {
            while (width-- > 0) {
                putc_fn(pad);
                res++;
            }
        }
        if (sign && !zero_pad) {
            putc_fn(sign);
            res++;
        }
        while (length-- > 0) {
            putc_fn(*str++);
            res++;
        }
        if (left) {
            while (width-- > 0) {
                putc_fn(' ');
                res++;
            }
        }
        } else {
            fmt++;
            putc_fn(c);
            res++;
        }
    }
    return res;
}