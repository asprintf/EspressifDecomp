/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"

char *strcat(char *s1, const char *s2)
{
    char *s = s1;
    while (*s1) {
        s1++;
    }
    while ((*s1++ = *s2++)) {
    }
    return s;
}

char *strchr(const char *s1, int i)
{
    const unsigned char *s = (const unsigned char *)s1;
    unsigned char c = (unsigned char)i;

    while (*s && *s != c) {
        s++;
    }
    if (*s == c) {
        return (char *)s;
    }
    return NULL;
}

size_t strcspn(const char *s1, const char *s2)
{
    const char *s = s1;
    const char *c;

    while (*s1) {
        for (c = s2; *c; c++) {
            if (*s1 == *c) {
                break;
            }
        }
        if (*c) {
            break;
        }
        s1++;
    }
    return (size_t)(s1 - s);
}

size_t strspn(const char *s1, const char *s2)
{
    const char *s = s1;
    const char *c;

    while (*s1) {
        for (c = s2; *c; c++) {
            if (*s1 == *c) {
                break;
            }
        }
        if (*c == '\0') {
            break;
        }
        s1++;
    }
    return (size_t)(s1 - s);
}

char *strncat(char *s1, const char *s2, size_t n)
{
    char *s = s1;
    while (*s1) {
        s1++;
    }
    while (n-- != 0 && (*s1++ = *s2++)) {
        if (n == 0) {
            *s1 = '\0';
        }
    }
    return s;
}

int strncmp(const char *s1, const char *s2, size_t n)
{
    if (n == 0) {
        return 0;
    }
    while (n-- != 0 && *s1 == *s2) {
        if (n == 0 || *s1 == '\0') {
            break;
        }
        s1++;
        s2++;
    }
    return (*(const unsigned char *)s1) - (*(const unsigned char *)s2);
}

char *strncpy(char *dst0, const char *src0, size_t count)
{
    char *dscan = dst0;
    const char *sscan = src0;

    while (count > 0) {
        --count;
        if ((*dscan++ = *sscan++) == '\0') {
            break;
        }
    }
    while (count-- > 0) {
        *dscan++ = '\0';
    }
    return dst0;
}

size_t strnlen(const char *str, size_t n)
{
    const char *start = str;
    while (n-- > 0 && *str) {
        str++;
    }
    return (size_t)(str - start);
}

char *strrchr(const char *s, int i)
{
    const char *last = NULL;
    char c = (char)i;

    if (c) {
        while ((s = strchr(s, c))) {
            last = s;
            s++;
        }
    } else {
        last = strchr(s, c);
    }
    return (char *)last;
}

char *strstr(const char *searchee, const char *lookfor)
{
    if (*searchee == 0) {
        if (*lookfor) {
            return NULL;
        }
        return (char *)searchee;
    }
    while (*searchee) {
        size_t i = 0;
        while (1) {
            if (lookfor[i] == 0) {
                return (char *)searchee;
            }
            if (lookfor[i] != searchee[i]) {
                break;
            }
            i++;
        }
        searchee++;
    }
    return NULL;
}

size_t strlcpy(char *dst, const char *src, size_t siz)
{
    char *d = dst;
    const char *s = src;
    size_t n = siz;

    if (n != 0 && --n != 0) {
        do {
            if ((*d++ = *s++) == 0) {
                break;
            }
        } while (--n != 0);
    }
    if (n == 0) {
        if (siz != 0) {
            *d = '\0';
        }
        while (*s++) {
        }
    }
    return (size_t)(s - src - 1);
}

size_t strlcat(char *dst, const char *src, size_t siz)
{
    char *d = dst;
    const char *s = src;
    size_t n = siz;
    size_t dlen;

    while (n-- != 0 && *d != '\0') {
        d++;
    }
    dlen = (size_t)(d - dst);
    n = siz - dlen;
    if (n == 0) {
        return dlen + strlen(s);
    }
    while (*s != '\0') {
        if (n != 1) {
            *d++ = *s;
            n--;
        }
        s++;
    }
    *d = '\0';
    return dlen + (size_t)(s - src);
}

char *strlwr(char *s)
{
    unsigned char *ucs = (unsigned char *)s;
    for (; *ucs != '\0'; ucs++) {
        *ucs = (unsigned char)tolower(*ucs);
    }
    return s;
}

char *strupr(char *s)
{
    unsigned char *ucs = (unsigned char *)s;
    for (; *ucs != '\0'; ucs++) {
        *ucs = (unsigned char)toupper(*ucs);
    }
    return s;
}

int strcasecmp(const char *s1, const char *s2)
{
    int d = 0;
    for (;;) {
        const int c1 = tolower((unsigned char)*s1++);
        const int c2 = tolower((unsigned char)*s2++);
        if (((d = c1 - c2) != 0) || (c2 == '\0')) {
            break;
        }
    }
    return d;
}

int strncasecmp(const char *s1, const char *s2, size_t n)
{
    int d = 0;
    for (; n != 0; n--) {
        const int c1 = tolower((unsigned char)*s1++);
        const int c2 = tolower((unsigned char)*s2++);
        if (((d = c1 - c2) != 0) || (c2 == '\0')) {
            break;
        }
    }
    return d;
}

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
    return _strdup_r(__getreent(), str);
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
    return _strndup_r(__getreent(), str, n);
}

void *sbrk(ptrdiff_t incr)
{
    return _sbrk_r(__getreent(), incr);
}
