/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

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

size_t strlen(const char *str)
{
    const char *start = str;

    if (__builtin_expect((uintptr_t)str & (sizeof(long) - 1), 0)) {
        do {
            char ch = *str;
            str++;
            if (!ch) {
                return (size_t)(str - start - 1);
            }
        } while ((uintptr_t)str & (sizeof(long) - 1));
    }

    unsigned long *ls = (unsigned long *)str;
    while (!DETECTNULL(*ls++)) {
    }
    asm volatile("" : "+r"(ls));

    str = (const char *)ls;
    size_t ret = (size_t)(str - start);
    size_t sl = sizeof(long);

    char c0 = str[0 - sl];
    char c1 = str[1 - sl];
    char c2 = str[2 - sl];
    if (c0 == 0) {
        return ret + 0 - sl;
    }
    if (c1 == 0) {
        return ret + 1 - sl;
    }
    if (c2 == 0) {
        return ret + 2 - sl;
    }
    return ret + 3 - sl;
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
