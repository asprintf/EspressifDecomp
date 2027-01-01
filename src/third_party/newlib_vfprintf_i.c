/*
 * Copyright (c) 2012-2014 ARM Ltd
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. The name of the company may not be used to endorse or promote
 *    products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY ARM LTD ``AS IS'' AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL ARM LTD BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED
 * TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
/* CFLAGS: -Os */
/* Integer conversions of newlib's nano printf (libc/stdio/nano-vfprintf_i.c). */

#include "newlib_nano_printf.h"

/* Print the padding, sign and prefix that precede a converted field. */
int _printf_common(struct _reent *data, struct _prt_data_t *pdata, int *realsz, FILE *fp, printf_output_t pfunc)
{
    int n;

    /* Compute the actual size: size excludes the decimal precision, realsz includes it. */
    *realsz = pdata->dprec > pdata->size ? pdata->dprec : pdata->size;
    if (pdata->l_buf[0]) {
        (*realsz)++;
    }

    if (pdata->flags & HEXPREFIX) {
        *realsz += 2;
    }

    /* Right-adjusting blank padding. */
    if ((pdata->flags & (LADJUST | ZEROPAD)) == 0) {
        PAD(pdata->width - *realsz, pdata->blank);
    }

    /* Prefix. */
    n = 0;
    if (pdata->l_buf[0]) {
        n++;
    }

    if (pdata->flags & HEXPREFIX) {
        pdata->l_buf[n++] = '0';
        pdata->l_buf[n++] = pdata->l_buf[2];
    }

    PRINT(pdata->l_buf, n);
    n = pdata->width - *realsz;
    if ((pdata->flags & (LADJUST | ZEROPAD)) != ZEROPAD || n < 0) {
        n = 0;
    }

    if (pdata->dprec > pdata->size) {
        n += pdata->dprec - pdata->size;
    }

    PAD(n, pdata->zero);
    return 0;
error:
    return -1;
}

/* Decode and print non-floating point data. */
int _printf_i(struct _reent *data, struct _prt_data_t *pdata, FILE *fp, printf_output_t pfunc, va_list *ap)
{
    /* Field size expanded by dprec. */
    int realsz;
    unsigned long _uquad;
    int base;
    int n;
    char *cp = pdata->buf + BUF;
    char *xdigs = "0123456789ABCDEF";

    /* Decoding the conversion specifier. */
    switch (pdata->code) {
    case 'c':
        *--cp = va_arg(*ap, int);
        pdata->size = 1;
        goto non_number_nosign;
    case 'd':
    case 'i':
        _uquad = SARG(pdata->flags);
        if ((long)_uquad < 0) {
            _uquad = -_uquad;
            pdata->l_buf[0] = '-';
        }
        base = 10;
        goto number;
    case 'u':
    case 'o':
        _uquad = UARG(pdata->flags);
        base = (pdata->code == 'o') ? 8 : 10;
        goto nosign;
    case 'X':
        pdata->l_buf[2] = 'X';
        goto hex;
    case 'p':
        pdata->flags |= HEXPREFIX;
    /* fall through */
    case 'x':
        pdata->l_buf[2] = 'x';
        xdigs = "0123456789abcdef";
hex:
        _uquad = UARG(pdata->flags);
        base = 16;
        if (pdata->flags & ALT) {
            pdata->flags |= HEXPREFIX;
        }

        /* Leading 0x/X only if non-zero. */
        if (_uquad == 0) {
            pdata->flags &= ~HEXPREFIX;
        }

        /* Unsigned conversions. */
nosign:
        pdata->l_buf[0] = '\0';
        /* If a precision is given, the 0 flag is ignored. */
number:
        if ((pdata->dprec = pdata->prec) >= 0) {
            pdata->flags &= ~ZEROPAD;
        }

        /* Converting zero with an explicit precision of zero gives no characters. */
        if (_uquad != 0 || pdata->prec != 0) {
            do {
                *--cp = xdigs[_uquad % base];
                _uquad /= base;
            } while (_uquad);
        }
        /* For 'o', '#' increases the precision to force a leading zero. */
        if (base == 8 && (pdata->flags & ALT) && pdata->prec <= pdata->size) {
            *--cp = '0';
        }

        pdata->size = pdata->buf + BUF - cp;
        break;
    case 'n':
        if (pdata->flags & LONGINT) {
            *va_arg(*ap, long *) = pdata->ret;
        } else if (pdata->flags & SHORTINT) {
            *va_arg(*ap, short *) = pdata->ret;
        } else {
            *va_arg(*ap, int *) = pdata->ret;
        }
    /* fall through */
    case '\0':
        pdata->size = 0;
        break;
    case 's':
        cp = va_arg(*ap, char *);
        /* The string need not be terminated within the precision. */
        char *p = memchr(cp, 0, pdata->prec);

        if (p != NULL) {
            pdata->prec = p - cp;
        }

        pdata->size = pdata->prec;
        goto non_number_nosign;
    default:
        /* "%?" prints ?, as if it were %c. */
        *--cp = pdata->code;
        pdata->size = 1;
non_number_nosign:
        pdata->l_buf[0] = '\0';
        break;
    }

    /* Output. */
    n = _printf_common(data, pdata, &realsz, fp, pfunc);
    if (n == -1) {
        goto error;
    }

    PRINT(cp, pdata->size);
    /* Left-adjusting padding (always blank). */
    if (pdata->flags & LADJUST) {
        PAD(pdata->width - realsz, pdata->blank);
    }

    return (pdata->width > realsz ? pdata->width : realsz);
error:
    return -1;
}
