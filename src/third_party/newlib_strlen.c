/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * machine/riscv/strlen.c:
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

#include <stddef.h>
#include <stdint.h>

#define DETECTNULL(X) (((((X) & 0x7f7f7f7fUL) + 0x7f7f7f7fUL) | (X) | 0x7f7f7f7fUL) != 0xffffffffUL)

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
    unsigned long w;
    do {
        w = *ls++;
    } while (!DETECTNULL(w));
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
