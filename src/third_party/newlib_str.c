/* CFLAGS: -Os -msave-restore */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * string/strcat.c, strchr.c, strcspn.c, strspn.c, strncat.c, strncmp.c, strncpy.c, strnlen.c, strlwr.c, strupr.c,
 * strcasecmp.c and strncasecmp.c. These have no notice of their own, so newlib's general one applies:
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
 * string/strstr.c:
 */
/* Optimized strstr function.
   Copyright (c) 2018 Arm Ltd.  All rights reserved.

   SPDX-License-Identifier: BSD-3-Clause

   Redistribution and use in source and binary forms, with or without
   modification, are permitted provided that the following conditions
   are met:
   1. Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.
   2. Redistributions in binary form must reproduce the above copyright
      notice, this list of conditions and the following disclaimer in the
      documentation and/or other materials provided with the distribution.
   3. The name of the company may not be used to endorse or promote
      products derived from this software without specific prior written
      permission.

   THIS SOFTWARE IS PROVIDED BY ARM LTD ``AS IS'' AND ANY EXPRESS OR IMPLIED
   WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
   MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
   IN NO EVENT SHALL ARM LTD BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
   SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED
   TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
   PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
   LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
   NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
   SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. */

/*
 * string/strlcpy.c:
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

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"

char *strcat(char *s1, const char *s2)
{
    char *s = s1;
    while (*s1) {
        s1++;
    }
    while ((*s1++ = *s2++)) {
    }
    return s;
}

char *strchr(const char *s1, int i)
{
    const unsigned char *s = (const unsigned char *)s1;
    unsigned char c = (unsigned char)i;

    while (*s && *s != c) {
        s++;
    }
    if (*s == c) {
        return (char *)s;
    }
    return NULL;
}

size_t strcspn(const char *s1, const char *s2)
{
    const char *s = s1;
    const char *c;

    while (*s1) {
        for (c = s2; *c; c++) {
            if (*s1 == *c) {
                break;
            }
        }
        if (*c) {
            break;
        }
        s1++;
    }
    return (size_t)(s1 - s);
}

size_t strspn(const char *s1, const char *s2)
{
    const char *s = s1;
    const char *c;

    while (*s1) {
        for (c = s2; *c; c++) {
            if (*s1 == *c) {
                break;
            }
        }
        if (*c == '\0') {
            break;
        }
        s1++;
    }
    return (size_t)(s1 - s);
}

char *strncat(char *s1, const char *s2, size_t n)
{
    char *s = s1;
    while (*s1) {
        s1++;
    }
    while (n-- != 0 && (*s1++ = *s2++)) {
        if (n == 0) {
            *s1 = '\0';
        }
    }
    return s;
}

int strncmp(const char *s1, const char *s2, size_t n)
{
    if (n == 0) {
        return 0;
    }
    while (n-- != 0 && *s1 == *s2) {
        if (n == 0 || *s1 == '\0') {
            break;
        }
        s1++;
        s2++;
    }
    return (*(const unsigned char *)s1) - (*(const unsigned char *)s2);
}

char *strncpy(char *dst0, const char *src0, size_t count)
{
    char *dscan = dst0;
    const char *sscan = src0;

    while (count > 0) {
        --count;
        if ((*dscan++ = *sscan++) == '\0') {
            break;
        }
    }
    while (count-- > 0) {
        *dscan++ = '\0';
    }
    return dst0;
}

size_t strnlen(const char *str, size_t n)
{
    const char *start = str;
    while (n-- > 0 && *str) {
        str++;
    }
    return (size_t)(str - start);
}

char *strstr(const char *hs, const char *ne)
{
    size_t i;
    int c = ne[0];

    if (c == 0) {
        return (char *)hs;
    }

    for (; hs[0] != '\0'; hs++) {
        if (hs[0] != c) {
            continue;
        }
        for (i = 1; ne[i] != 0; i++) {
            if (hs[i] != ne[i]) {
                break;
            }
        }
        if (ne[i] == '\0') {
            return (char *)hs;
        }
    }
    return NULL;
}

size_t strlcpy(char *dst, const char *src, size_t siz)
{
    char *d = dst;
    const char *s = src;
    size_t n = siz;

    if (n != 0 && --n != 0) {
        do {
            if ((*d++ = *s++) == 0) {
                break;
            }
        } while (--n != 0);
    }
    if (n == 0) {
        if (siz != 0) {
            *d = '\0';
        }
        while (*s++) {
        }
    }
    return (size_t)(s - src - 1);
}

char *strlwr(char *s)
{
    unsigned char *ucs = (unsigned char *)s;
    for (; *ucs != '\0'; ucs++) {
        *ucs = (unsigned char)tolower(*ucs);
    }
    return s;
}

char *strupr(char *s)
{
    unsigned char *ucs = (unsigned char *)s;
    for (; *ucs != '\0'; ucs++) {
        *ucs = (unsigned char)toupper(*ucs);
    }
    return s;
}

int strcasecmp(const char *s1, const char *s2)
{
    int d = 0;
    for (;;) {
        const int c1 = tolower((unsigned char)*s1++);
        const int c2 = tolower((unsigned char)*s2++);
        if (((d = c1 - c2) != 0) || (c2 == '\0')) {
            break;
        }
    }
    return d;
}

int strncasecmp(const char *s1, const char *s2, size_t n)
{
    int d = 0;
    for (; n != 0; n--) {
        const int c1 = tolower((unsigned char)*s1++);
        const int c2 = tolower((unsigned char)*s2++);
        if (((d = c1 - c2) != 0) || (c2 == '\0')) {
            break;
        }
    }
    return d;
}
