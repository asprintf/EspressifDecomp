/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * stdio/printf.c and fprintf.c:
 */
/*
 * Copyright (c) 1990 The Regents of the University of California.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms are permitted
 * provided that the above copyright notice and this paragraph are
 * duplicated in all such forms and that any documentation,
 * and/or other materials related to such
 * distribution and use acknowledge that the software was developed
 * by the University of California, Berkeley.  The name of the
 * University may not be used to endorse or promote products derived
 * from this software without specific prior written permission.
 * THIS SOFTWARE IS PROVIDED ``AS IS'' AND WITHOUT ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, WITHOUT LIMITATION, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
 */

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
