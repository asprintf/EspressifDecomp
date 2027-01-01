/* CFLAGS: -O2 */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * ctype/isascii.c and toascii.c, stdlib/abs.c, labs.c, atoi.c and atol.c (Andy Wilson), string/bzero.c and
 * strcoll.c. These have no notice of their own, so newlib's general one applies:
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
 * string/explicit_bzero.c:
 */
/*
 * Public domain.
 * Written by Ted Unangst
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int isascii(int c)
{
    return (unsigned int)c < 128u;
}

int toascii(int c)
{
    return c & 127;
}

int atoi(const char *s)
{
    return (int)strtol(s, NULL, 10);
}

long atol(const char *s)
{
    return strtol(s, NULL, 10);
}

void bzero(void *s, size_t n)
{
    memset(s, 0, n);
}

int abs(int x)
{
    return x < 0 ? -x : x;
}

long labs(long x)
{
    return x < 0 ? -x : x;
}

int strcoll(const char *s1, const char *s2)
{
    return strcmp(s1, s2);
}

int _atoi_r(struct _reent *ptr, const char *s)
{
    return (int)_strtol_r(ptr, s, NULL, 10);
}

long _atol_r(struct _reent *ptr, const char *s)
{
    return _strtol_r(ptr, s, NULL, 10);
}

void explicit_bzero(void *s, size_t n)
{
    bzero(s, n);
}
