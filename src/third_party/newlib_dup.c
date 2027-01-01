/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * string/strdup.c, strdup_r.c, strndup.c and strndup_r.c, syscalls/syssbrk.c.
 * These have no notice of their own, so newlib's general one applies:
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
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

char *_strdup_r(struct _reent *reent_ptr, const char *str)
{
    size_t len = strlen(str) + 1;
    char *copy = (char *)_malloc_r(reent_ptr, len);
    if (copy) {
        memcpy(copy, str, len);
    }
    return copy;
}

char *strdup(const char *str)
{
    return _strdup_r(_REENT, str);
}

char *_strndup_r(struct _reent *reent_ptr, const char *str, size_t n)
{
    const char *ptr = str;
    size_t len;
    char *copy;

    while (n-- > 0 && *ptr) {
        ptr++;
    }
    len = (size_t)(ptr - str);
    copy = (char *)_malloc_r(reent_ptr, len + 1);
    if (copy) {
        memcpy(copy, str, len);
        copy[len] = '\0';
    }
    return copy;
}

char *strndup(const char *str, size_t n)
{
    return _strndup_r(_REENT, str, n);
}

void *sbrk(ptrdiff_t incr)
{
    return _sbrk_r(_REENT, incr);
}
