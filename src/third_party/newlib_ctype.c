/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * ctype/is*.c, tolower.c and toupper.c. These have no notice of their own, so newlib's general one applies:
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

#include <stdint.h>
#include "rom_ext.h"

#define CTYPE_U 0x01u
#define CTYPE_L 0x02u
#define CTYPE_N 0x04u
#define CTYPE_S 0x08u
#define CTYPE_P 0x10u
#define CTYPE_C 0x20u
#define CTYPE_X 0x40u
#define CTYPE_B 0x80u

int isalnum(int c)
{
    return _ctype_[c + 1] & (CTYPE_U | CTYPE_L | CTYPE_N);
}

int isalpha(int c)
{
    return _ctype_[c + 1] & (CTYPE_U | CTYPE_L);
}

int isblank(int c)
{
    return ((_ctype_[c + 1] & (int)CTYPE_B) || c == '\t');
}

int iscntrl(int c)
{
    return _ctype_[c + 1] & CTYPE_C;
}

int isdigit(int c)
{
    return _ctype_[c + 1] & CTYPE_N;
}

int islower(int c)
{
    return (_ctype_[c + 1] & (CTYPE_U | CTYPE_L)) == CTYPE_L;
}

int isgraph(int c)
{
    return _ctype_[c + 1] & (CTYPE_P | CTYPE_U | CTYPE_L | CTYPE_N);
}

int isprint(int c)
{
    return _ctype_[c + 1] & (CTYPE_P | CTYPE_U | CTYPE_L | CTYPE_N | CTYPE_B);
}

int ispunct(int c)
{
    return _ctype_[c + 1] & CTYPE_P;
}

int isspace(int c)
{
    return _ctype_[c + 1] & CTYPE_S;
}

int isupper(int c)
{
    return (_ctype_[c + 1] & (CTYPE_U | CTYPE_L)) == CTYPE_U;
}

int tolower(int c)
{
    return ((_ctype_ + 1)[c] & (CTYPE_U | CTYPE_L)) == CTYPE_U ? c + 32 : c;
}

int toupper(int c)
{
    return ((_ctype_ + 1)[c] & (CTYPE_U | CTYPE_L)) == CTYPE_L ? c - 32 : c;
}
