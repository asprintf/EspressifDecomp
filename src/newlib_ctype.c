/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -O2 */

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
