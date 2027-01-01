/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * stdlib/utoa.c, itoa.c and rand_r.c. These have no notice of their own, so newlib's general one applies:
 */
/*
 * Copyright (c) 1994-2009  Red Hat, Inc. All rights reserved.
 *
 * This copyrighted material is made available to anyone wishing to use,
 * modify, copy, or redistribute it subject to the terms and conditions
 * of the BSD License.   This program is distributed in the hope that
 * it will be useful, but WITHOUT ANY WARRANTY expressed or implied,
 * including the implied warranties of MERCHANTABILITY or FITNESS FOR
 * A PARTICULAR PURPOSE.  A copy of this license is available at
 * http://www.opensource.org/licenses. Any Red Hat trademarks that are
 * incorporated in the source code or documentation are not subject to
 * the BSD License and may only be used or replicated with the express
 * permission of Red Hat, Inc.
 */

/*
 * string/strtok_r.c:
 */
/*
 * Copyright (c) 1988 Regents of the University of California.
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
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

/*
 * string/strsep.c:
 */
/* Copyright 2002, Red Hat Inc. */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

char *__utoa(unsigned value, char *str, int base)
{
    const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    int i;
    int j;
    unsigned remainder;
    char c;

    if ((base < 2) || (base > 36)) {
        str[0] = '\0';
        return NULL;
    }

    i = 0;
    do {
        remainder = value % (unsigned)base;
        str[i++] = digits[remainder];
        value = value / (unsigned)base;
    } while (value != 0);
    str[i] = '\0';

    for (j = 0, i--; j < i; j++, i--) {
        c = str[j];
        str[j] = str[i];
        str[i] = c;
    }
    return str;
}

char *utoa(unsigned value, char *str, int base)
{
    return __utoa(value, str, base);
}

char *__itoa(int value, char *str, int base)
{
    unsigned uvalue;
    int i = 0;

    if ((base < 2) || (base > 36)) {
        str[0] = '\0';
        return NULL;
    }

    if ((base == 10) && (value < 0)) {
        str[i++] = '-';
        uvalue = (unsigned)-value;
    } else {
        uvalue = (unsigned)value;
    }

    __utoa(uvalue, &str[i], base);
    return str;
}

char *itoa(int value, char *str, int base)
{
    return __itoa(value, str, base);
}

int rand_r(unsigned int *seed)
{
    long k;
    long s = (long)(*seed);
    if (s == 0) {
        s = 0x12345987;
    }
    k = s / 127773;
    s = 16807 * (s - k * 127773) - 2836 * k;
    if (s < 0) {
        s += 2147483647;
    }
    *seed = (unsigned int)s;
    return (int)(s & RAND_MAX);
}

char *__strtok_r(char *s, const char *delim, char **lasts, int skip_leading_delim)
{
    char *spanp;
    int c;
    int sc;
    char *tok;

    if (s == NULL && (s = *lasts) == NULL) {
        return NULL;
    }

cont:
    c = *s++;
    for (spanp = (char *)delim; (sc = *spanp++) != 0;) {
        if (c == sc) {
            if (skip_leading_delim) {
                goto cont;
            } else {
                *lasts = s;
                s[-1] = 0;
                return s - 1;
            }
        }
    }

    if (c == 0) {
        *lasts = NULL;
        return NULL;
    }
    tok = s - 1;

    for (;;) {
        c = *s++;
        spanp = (char *)delim;
        do {
            if ((sc = *spanp++) == c) {
                if (c == 0) {
                    s = NULL;
                } else {
                    s[-1] = 0;
                }
                *lasts = s;
                return tok;
            }
        } while (sc != 0);
    }
}

char *strsep(char **source_ptr, const char *delim)
{
    return __strtok_r(*source_ptr, delim, source_ptr, 0);
}

char *strtok_r(char *s, const char *delim, char **lasts)
{
    return __strtok_r(s, delim, lasts, 1);
}
