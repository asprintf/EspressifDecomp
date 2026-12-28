/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stddef.h>
#include <stdint.h>

void *memccpy(void *dst0, const void *src0, int endchar0, size_t len0)
{
    char *dst = (char *)dst0;
    const char *src = (const char *)src0;
    char endchar = (char)endchar0;

    while (len0--) {
        if ((*dst++ = *src++) == endchar) {
            return dst;
        }
    }
    return NULL;
}

void *memchr(const void *src_void, int c, size_t length)
{
    const unsigned char *src = (const unsigned char *)src_void;
    unsigned char d = (unsigned char)c;

    while (length--) {
        if (*src == d) {
            return (void *)src;
        }
        src++;
    }
    return NULL;
}

int memcmp(const void *m1, const void *m2, size_t n)
{
    const unsigned char *s1 = (const unsigned char *)m1;
    const unsigned char *s2 = (const unsigned char *)m2;

    while (n--) {
        if (*s1 != *s2) {
            return *s1 - *s2;
        }
        s1++;
        s2++;
    }
    return 0;
}

void *memrchr(const void *src_void, int c, size_t length)
{
    const unsigned char *src = (const unsigned char *)src_void + length - 1;
    unsigned char d = (unsigned char)c;

    while (length--) {
        if (*src == d) {
            return (void *)src;
        }
        src--;
    }
    return NULL;
}

void *memset(void *m, int c, size_t n)
{
    char *s = (char *)m;
    while (n--) {
        *s++ = (char)c;
    }
    return m;
}

void *memcpy(void *dst0, const void *src0, size_t len0)
{
    char *dst = (char *)dst0;
    const char *src = (const char *)src0;
    void *save = dst0;

    while (len0--) {
        *dst++ = *src++;
    }
    return save;
}

void *memmove(void *dst_void, const void *src_void, size_t length)
{
    char *dst = (char *)dst_void;
    const char *src = (const char *)src_void;

    if (src < dst && dst < src + length) {
        src += length;
        dst += length;
        while (length--) {
            *--dst = *--src;
        }
    } else {
        while (length--) {
            *dst++ = *src++;
        }
    }
    return dst_void;
}
