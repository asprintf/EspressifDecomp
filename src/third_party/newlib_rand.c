/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * stdlib/rand.c. These have no notice of their own, so newlib's general one applies:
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
