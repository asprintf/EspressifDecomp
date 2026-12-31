/*
 * SPDX-FileCopyrightText: 2023-2024 Espressif Systems (Shanghai) CO LTD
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

#define is_digit(c)     (((c) >= '0') && ((c) <= '9'))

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
    if (_putc1 == NULL && _putc2 == NULL) {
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
 *
 * Adapted from lp_core_ets_vprintf() in ESP-IDF (components/ulp/.../lp_core_print.c), which is
 * a port of this ROM function.
 */
int ets_vprintf(void (*putc)(char c), const char *fmt, va_list ap)
{
    char buf[32];
    char c, sign, *cp = buf;
    int left_prec, right_prec, zero_fill, pad, pad_on_right, islong, islonglong;
    long long val = 0;
    int res = 0, length = 0;

    while ((c = *fmt++) != '\0') {
        if (c == '%') {
            c = *fmt++;
            left_prec = right_prec = pad_on_right = islong = islonglong = 0;
            if (c == '-') {
                c = *fmt++;
                pad_on_right++;
            }
            if (c == '0') {
                zero_fill = 1;
                c = *fmt++;
            } else {
                zero_fill = 0;
            }
            while (is_digit(c)) {
                left_prec = (left_prec * 10) + (c - '0');
                c = *fmt++;
            }
            if (c == '.') {
                c = *fmt++;
                zero_fill++;
                while (is_digit(c)) {
                    right_prec = (right_prec * 10) + (c - '0');
                    c = *fmt++;
                }
            } else {
                right_prec = left_prec;
            }
            sign = '\0';
            if (c == 'l') {
                c = *fmt++;
                islong = 1;
                if (c == 'l') {
                    c = *fmt++;
                    islonglong = 1;
                    islong = 0;
                }
            }
            switch (c) {
            case 'p':
                islong = 1;
            case 'd':
            case 'D':
            case 'x':
            case 'X':
            case 'u':
            case 'U':
                if (islonglong) {
                    val = va_arg(ap, long long);
                } else if (islong) {
                    val = (long long)va_arg(ap, long);
                } else {
                    val = (long long)va_arg(ap, int);
                }

                if ((c == 'd') || (c == 'D')) {
                    if (val < 0) {
                        sign = '-';
                        val = -val;
                    }
                } else {
                    if (islonglong) {
                        ;
                    } else if (islong) {
                        val &= ((long long)1 << (sizeof(long) * 8)) - 1;
                    } else {
                        val &= ((long long)1 << (sizeof(int) * 8)) - 1;
                    }
                }
                break;
            default:
                break;
            }

            switch (c) {
            case 'p':
                (*putc)('0');
                (*putc)('x');
                zero_fill = 1;
                left_prec = sizeof(unsigned long) * 2;
            case 'd':
            case 'D':
            case 'u':
            case 'U':
            case 'x':
            case 'X':
                switch (c) {
                case 'd':
                case 'D':
                case 'u':
                case 'U':
                    length = _cvt(val, buf, 10, "0123456789");
                    break;
                case 'p':
                case 'x':
                    length = _cvt(val, buf, 16, "0123456789abcdef");
                    break;
                case 'X':
                    length = _cvt(val, buf, 16, "0123456789ABCDEF");
                    break;
                }
                cp = buf;
                break;
            case 's':
            case 'S':
                cp = (char *)va_arg(ap, const char *);
                if (cp == NULL) {
                    cp = (char *)"<null>";
                }
                length = 0;
                while (cp[length] != '\0') {
                    length++;
                }
                break;
            case 'c':
            case 'C':
                c = va_arg(ap, int /*char*/);
                (*putc)(c);
                res++;
                continue;
            case '%':
                (*putc)('%');
                break;
            default:
                (*putc)('%');
                (*putc)(c);
                res += 2;
            }
            pad = left_prec - length;
            if (sign != '\0') {
                pad--;
            }
            if (zero_fill) {
                c = '0';
                if (sign != '\0') {
                    (*putc)(sign);
                    res++;
                    sign = '\0';
                }
            } else {
                c = ' ';
            }
            if (!pad_on_right) {
                while (pad-- > 0) {
                    (*putc)(c);
                    res++;
                }
            }
            if (sign != '\0') {
                (*putc)(sign);
                res++;
            }
            while (length-- > 0) {
                c = *cp++;
                (*putc)(c);
                res++;
            }
            if (pad_on_right) {
                while (pad-- > 0) {
                    (*putc)(' ');
                    res++;
                }
            }
        } else {
            (*putc)(c);
            res++;
        }
    }
    return (res);
}
