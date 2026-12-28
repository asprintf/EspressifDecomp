/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <locale.h>
#include <reent.h>
#include <stdlib.h>

static long _strtol_l_impl(struct _reent *rptr, const char *__restrict nptr, char **__restrict endptr, int base)
    __asm__("_strtol_l.isra.0");
static unsigned long _strtoul_l_impl(struct _reent *rptr, const char *__restrict nptr, char **__restrict endptr,
                                     int base) __asm__("_strtoul_l.isra.0");

long _strtol_r(struct _reent *rptr, const char *__restrict nptr, char **__restrict endptr, int base)
{
    return _strtol_l_impl(rptr, nptr, endptr, base);
}

long strtol_l(const char *__restrict s, char **__restrict ptr, int base, locale_t loc)
{
    (void)loc;
    return _strtol_l_impl(_REENT, s, ptr, base);
}

long strtol(const char *__restrict s, char **__restrict ptr, int base)
{
    return _strtol_l_impl(_REENT, s, ptr, base);
}

unsigned long _strtoul_r(struct _reent *rptr, const char *__restrict nptr, char **__restrict endptr, int base)
{
    return _strtoul_l_impl(rptr, nptr, endptr, base);
}

unsigned long strtoul_l(const char *__restrict s, char **__restrict ptr, int base, locale_t loc)
{
    (void)loc;
    return _strtoul_l_impl(_REENT, s, ptr, base);
}

unsigned long strtoul(const char *__restrict s, char **__restrict ptr, int base)
{
    return _strtoul_l_impl(_REENT, s, ptr, base);
}
