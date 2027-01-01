/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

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
