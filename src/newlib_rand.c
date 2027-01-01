/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <reent.h>
#include <stdlib.h>

void srand(unsigned int seed)
{
    struct _reent *reent = _REENT;

/* The assertion below prints the path the C library was built from */
#line 66 "/builds/idf/crosstool-NG/.build/riscv32-esp-elf/src/newlib/newlib/libc/stdlib/rand.c"
    _REENT_CHECK_RAND48(reent);
    _REENT_RAND_NEXT(reent) = seed;
}

int rand(void)
{
    struct _reent *reent = _REENT;

#line 78 "/builds/idf/crosstool-NG/.build/riscv32-esp-elf/src/newlib/newlib/libc/stdlib/rand.c"
    _REENT_CHECK_RAND48(reent);
    _REENT_RAND_NEXT(reent) =
        _REENT_RAND_NEXT(reent) * __extension__ 6364136223846793005LL + 1;
    return (int)((_REENT_RAND_NEXT(reent) >> 32) & RAND_MAX);
}
