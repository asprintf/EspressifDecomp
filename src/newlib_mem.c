/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stddef.h>
#include <stdint.h>

#define UNALIGNED_PAIR(X, Y) (((long)(X) & (sizeof(long) - 1)) | ((long)(Y) & (sizeof(long) - 1)))
#define UNALIGNED_ONE(X)     ((long)(X) & (sizeof(long) - 1))
#define LBLOCKSIZE           (sizeof(long))
#define BIGBLOCKSIZE         (sizeof(long) << 2)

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
    unsigned char *s1 = (unsigned char *)m1;
    unsigned char *s2 = (unsigned char *)m2;

    if (n >= LBLOCKSIZE && !UNALIGNED_PAIR(s1, s2)) {
        unsigned long *a1 = (unsigned long *)s1;
        unsigned long *a2 = (unsigned long *)s2;
        while (n >= LBLOCKSIZE) {
            if (*a1 != *a2) {
                break;
            }
            a1++;
            a2++;
            n -= LBLOCKSIZE;
        }
        s1 = (unsigned char *)a1;
        s2 = (unsigned char *)a2;
    }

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
    unsigned int d = (unsigned int)(c & 0xFF);

    while (UNALIGNED_ONE(s)) {
        if (n--) {
            *s++ = (char)c;
        } else {
            return m;
        }
    }

    if (n >= LBLOCKSIZE) {
        unsigned long *aligned_addr = (unsigned long *)s;
        unsigned long buffer = (d << 8) | d;
        buffer |= (buffer << 16);

        while (n >= LBLOCKSIZE * 4) {
            *aligned_addr++ = buffer;
            *aligned_addr++ = buffer;
            *aligned_addr++ = buffer;
            *aligned_addr++ = buffer;
            n -= 4 * LBLOCKSIZE;
        }
        while (n >= LBLOCKSIZE) {
            *aligned_addr++ = buffer;
            n -= LBLOCKSIZE;
        }
        s = (char *)aligned_addr;
    }

    while (n--) {
        *s++ = (char)c;
    }
    return m;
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
