/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -O2 */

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

div_t div(int num, int denom)
{
    div_t r;
    r.quot = num / denom;
    r.rem = num % denom;
    if (num >= 0 && r.rem < 0) {
        r.quot++;
        r.rem -= denom;
    } else if (num < 0 && r.rem > 0) {
        r.quot--;
        r.rem += denom;
    }
    return r;
}

ldiv_t ldiv(long num, long denom)
{
    ldiv_t r;
    r.quot = num / denom;
    r.rem = num % denom;
    if (num >= 0 && r.rem < 0) {
        r.quot++;
        r.rem -= denom;
    } else if (num < 0 && r.rem > 0) {
        r.quot--;
        r.rem += denom;
    }
    return r;
}
