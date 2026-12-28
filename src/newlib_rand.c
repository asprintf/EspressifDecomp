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

#line 66
    _REENT_CHECK_RAND48(reent);
    _REENT_RAND_NEXT(reent) = seed;
}

int rand(void)
{
    struct _reent *reent = _REENT;

#line 78
    _REENT_CHECK_RAND48(reent);
    _REENT_RAND_NEXT(reent) =
        _REENT_RAND_NEXT(reent) * __extension__ 6364136223846793005LL + 1;
    return (int)((_REENT_RAND_NEXT(reent) >> 32) & RAND_MAX);
}
