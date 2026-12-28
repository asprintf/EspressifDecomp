/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <reent.h>
#include <stdarg.h>
#include <stdio.h>

int _fprintf_r(struct _reent *ptr, FILE *__restrict fp, const char *__restrict fmt, ...)
{
    int ret;
    va_list ap;

    va_start(ap, fmt);
    ret = _vfiprintf_r(ptr, fp, fmt, ap);
    va_end(ap);
    return ret;
}

int fprintf(FILE *__restrict fp, const char *__restrict fmt, ...)
{
    int ret;
    va_list ap;

    va_start(ap, fmt);
    ret = _vfiprintf_r(_REENT, fp, fmt, ap);
    va_end(ap);
    return ret;
}

int _printf_r(struct _reent *ptr, const char *__restrict fmt, ...)
{
    int ret;
    va_list ap;

    _REENT_SMALL_CHECK_INIT(ptr);
    va_start(ap, fmt);
    ret = _vfiprintf_r(ptr, _stdout_r(ptr), fmt, ap);
    va_end(ap);
    return ret;
}

int printf(const char *__restrict fmt, ...)
{
    int ret;
    va_list ap;
    struct _reent *ptr = _REENT;

    _REENT_SMALL_CHECK_INIT(ptr);
    va_start(ap, fmt);
    ret = _vfiprintf_r(ptr, _stdout_r(ptr), fmt, ap);
    va_end(ap);
    return ret;
}

int vfiprintf(FILE *__restrict fp, const char *__restrict fmt, va_list ap)
{
    return _vfiprintf_r(_REENT, fp, fmt, ap);
}
