/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

static char *s_utos(unsigned value, char *str, int base)
{
    const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    int i;
    int j;
    unsigned remainder;
    char c;

    if ((base < 2) || (base > 36)) {
        str[0] = '\0';
        return NULL;
    }

    i = 0;
    do {
        remainder = value % (unsigned)base;
        str[i++] = digits[remainder];
        value = value / (unsigned)base;
    } while (value != 0);
    str[i] = '\0';

    for (j = 0, i--; j < i; j++, i--) {
        c = str[j];
        str[j] = str[i];
        str[i] = c;
    }
    return str;
}

char *__utoa(unsigned value, char *str, int base)
{
    return s_utos(value, str, base);
}

char *utoa(unsigned value, char *str, int base)
{
    return __utoa(value, str, base);
}

char *__itoa(int value, char *str, int base)
{
    unsigned uvalue;
    int i = 0;

    if ((base < 2) || (base > 36)) {
        str[0] = '\0';
        return NULL;
    }

    if ((base == 10) && (value < 0)) {
        str[i++] = '-';
        uvalue = (unsigned)-value;
    } else {
        uvalue = (unsigned)value;
    }

    __utoa(uvalue, &str[i], base);
    return str;
}

char *itoa(int value, char *str, int base)
{
    return __itoa(value, str, base);
}

int rand_r(unsigned int *seed)
{
    long k;
    long s = (long)(*seed);
    if (s == 0) {
        s = 0x12345987;
    }
    k = s / 127773;
    s = 16807 * (s - k * 127773) - 2836 * k;
    if (s < 0) {
        s += 2147483647;
    }
    *seed = (unsigned int)s;
    return (int)(s & RAND_MAX);
}

static char *s_strtok_r(char *s, const char *delim, char **lasts, int skip_leading_delim)
{
    char *spanp;
    int c;
    int sc;
    char *tok;

    if (s == NULL && (s = *lasts) == NULL) {
        return NULL;
    }

cont:
    c = *s++;
    for (spanp = (char *)delim; (sc = *spanp++) != 0;) {
        if (c == sc) {
            if (skip_leading_delim) {
                goto cont;
            } else {
                *lasts = s;
                s[-1] = 0;
                return s - 1;
            }
        }
    }

    if (c == 0) {
        *lasts = NULL;
        return NULL;
    }
    tok = s - 1;

    for (;;) {
        c = *s++;
        spanp = (char *)delim;
        do {
            if ((sc = *spanp++) == c) {
                if (c == 0) {
                    s = NULL;
                } else {
                    s[-1] = 0;
                }
                *lasts = s;
                return tok;
            }
        } while (sc != 0);
    }
}

char *strsep(char **source_ptr, const char *delim)
{
    return s_strtok_r(*source_ptr, delim, source_ptr, 0);
}

char *strtok_r(char *s, const char *delim, char **lasts)
{
    return s_strtok_r(s, delim, lasts, 1);
}

void swapfunc(char *a, char *b, int n, int swaptype)
{
    if (swaptype != 2) {
        long i = (long)((unsigned int)n / sizeof(long));
        long *pi = (long *)a;
        long *pj = (long *)b;
        do {
            long t = *pi;
            *pi++ = *pj;
            *pj++ = t;
        } while (--i > 0);
    } else {
        long i = (long)n;
        char *pi = a;
        char *pj = b;
        do {
            char t = *pi;
            *pi++ = *pj;
            *pj++ = t;
        } while (--i > 0);
    }
}
