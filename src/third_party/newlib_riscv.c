/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * machine/riscv/memcpy.c and strcpy.c:
 */
/* Copyright (c) 2017  SiFive Inc. All rights reserved.

   This copyrighted material is made available to anyone wishing to use,
   modify, copy, or redistribute it subject to the terms and conditions
   of the FreeBSD License.   This program is distributed in the hope that
   it will be useful, but WITHOUT ANY WARRANTY expressed or implied,
   including the implied warranties of MERCHANTABILITY or FITNESS FOR
   A PARTICULAR PURPOSE.  A copy of this license is available at
   http://www.opensource.org/licenses.
*/

/*
 * string/strrchr.c. These have no notice of their own, so newlib's general one applies:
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
 * string/strlcat.c:
 */
/*
 * Copyright (c) 1998 Todd C. Miller <Todd.Miller@courtesan.com>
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
 * 3. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY
 * AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL
 * THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <stddef.h>
#include <stdint.h>

#define unlikely(X) __builtin_expect(!!(X), 0)
#define DETECTNULL(X) (((((X) & 0x7f7f7f7fUL) + 0x7f7f7f7fUL) | (X) | 0x7f7f7f7fUL) != 0xffffffffUL)

void *memcpy(void *restrict aa, const void *restrict bb, size_t n)
{
#define COPY_BODY(a, b, t) { \
    t tt = *(b); \
    (a)++, (b)++; \
    *((a) - 1) = tt; \
}

    char *a = (char *)aa;
    const char *b = (const char *)bb;
    char *end = a + n;
    uintptr_t msk = sizeof(long) - 1;
    if (unlikely((((uintptr_t)a & msk) != ((uintptr_t)b & msk)) || n < sizeof(long))) {
small:
        if (__builtin_expect(a < end, 1)) {
            while (a < end) {
                COPY_BODY(a, b, char);
            }
        }
        return aa;
    }

    if (unlikely(((uintptr_t)a & msk) != 0)) {
        while ((uintptr_t)a & msk) {
            COPY_BODY(a, b, char);
        }
    }

    long *la = (long *)a;
    const long *lb = (const long *)b;
    long *lend = (long *)((uintptr_t)end & ~msk);

    if (unlikely(lend - la > 8)) {
        while (lend - la > 8) {
            long b0 = *lb++;
            long b1 = *lb++;
            long b2 = *lb++;
            long b3 = *lb++;
            long b4 = *lb++;
            long b5 = *lb++;
            long b6 = *lb++;
            long b7 = *lb++;
            long b8 = *lb++;
            *la++ = b0;
            *la++ = b1;
            *la++ = b2;
            *la++ = b3;
            *la++ = b4;
            *la++ = b5;
            *la++ = b6;
            *la++ = b7;
            *la++ = b8;
        }
    }

    while (la < lend) {
        COPY_BODY(la, lb, long);
    }

    a = (char *)la;
    b = (const char *)lb;
    if (unlikely(a < end)) {
        goto small;
    }
    return aa;
#undef COPY_BODY
}

char *strcpy(char *dst, const char *src)
{
    char *dst0 = dst;
    int misaligned = ((uintptr_t)dst | (uintptr_t)src) & (sizeof(long) - 1);
    if (__builtin_expect(!misaligned, 1)) {
        long *ldst = (long *)dst;
        const long *lsrc = (const long *)src;

        while (!DETECTNULL((unsigned long)*lsrc)) {
            *ldst++ = *lsrc++;
        }

        dst = (char *)ldst;
        src = (const char *)lsrc;

        char c0 = src[0];
        char c1 = src[1];
        char c2 = src[2];
        if (!(*dst++ = c0)) {
            return dst0;
        }
        if (!(*dst++ = c1)) {
            return dst0;
        }
        if (!(*dst++ = c2)) {
            return dst0;
        }
        *dst++ = 0;
        return dst0;
    }

    char ch;
    do {
        ch = *src;
        src++;
        dst++;
        *(dst - 1) = ch;
    } while (ch);

    return dst0;
}

#include "rom_ext.h"

char *strrchr(const char *s, int i)
{
    const char *last = (void *)0;

    if (i) {
        while ((s = strchr(s, i))) {
            last = s;
            s++;
        }
    } else {
        last = strchr(s, i);
    }
    return (char *)last;
}

size_t strlcat(char *dst, const char *src, size_t siz)
{
    char *d = dst;
    const char *s = src;
    size_t n = siz;
    size_t dlen;

    while (n-- != 0 && *d != '\0') {
        d++;
    }
    dlen = (size_t)(d - dst);
    n = siz - dlen;
    if (n == 0) {
        return dlen + __builtin_strlen(s);
    }
    while (*s != '\0') {
        if (n != 1) {
            *d++ = *s;
            n--;
        }
        s++;
    }
    *d = '\0';
    return dlen + (size_t)(s - src);
}
