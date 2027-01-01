/*
 * Copyright (c) 1990 The Regents of the University of California.
 * All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Chris Torek.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

/*
 * Copyright (c) 2012-2014 ARM Ltd
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. The name of the company may not be used to endorse or promote
 *    products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY ARM LTD ``AS IS'' AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL ARM LTD BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED
 * TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
/* Definitions shared by the two halves of newlib's nano vfprintf (nano-vfprintf_local.h and local.h). */
#pragma once

#include <pthread.h>
#include <reent.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/lock.h>

#define BUF             40
#define ALT             0x001   /* Alternate form. */
#define LADJUST         0x002   /* Left adjustment. */
#define ZEROPAD         0x004   /* Zero (as opposed to blank) pad. */
#define PLUSSGN         0x008   /* Plus sign flag. */
#define SPACESGN        0x010   /* Space flag. */
#define HEXPREFIX       0x020   /* Add 0x or 0X prefix. */
#define SHORTINT        0x040   /* Short integer. */
#define LONGINT         0x080   /* Long integer. */
#define LONGDBL         0x100   /* Long double. */
#define CHARINT         0
#define MAXEXPLEN       7

#define to_digit(c)     ((c) - '0')
#define is_digit(c)     ((unsigned)to_digit(c) <= 9)

#define SARG(flags) \
    ((flags) & LONGINT ? va_arg(*ap, long) : \
     (flags) & SHORTINT ? (long)(short)va_arg(*ap, int) : (long)va_arg(*ap, int))
#define UARG(flags) \
    ((flags) & LONGINT ? va_arg(*ap, unsigned long) : \
     (flags) & SHORTINT ? (unsigned long)(unsigned short)va_arg(*ap, int) : (unsigned long)va_arg(*ap, unsigned int))

#define PRINT(ptr, len) { \
    if (pfunc(data, fp, (ptr), (len)) == EOF) \
        goto error; \
}
#define PAD(howmany, ch) { \
    int temp_i = 0; \
    while (temp_i < (howmany)) { \
        if (pfunc(data, fp, &(ch), 1) == EOF) \
            goto error; \
        temp_i++; \
    } \
}

/* Lazy stream set-up and locking, as newlib's stdio does them */
#define CHECK_INIT(ptr, fp) \
    do { \
        struct _reent *_check_init_ptr = (ptr); \
        if ((_check_init_ptr) && !(_check_init_ptr)->__sdidinit) \
            __sinit(_check_init_ptr); \
        if ((fp) == (FILE *)&__sf_fake_stdin) \
            (fp) = _stdin_r(_check_init_ptr); \
        else if ((fp) == (FILE *)&__sf_fake_stdout) \
            (fp) = _stdout_r(_check_init_ptr); \
        else if ((fp) == (FILE *)&__sf_fake_stderr) \
            (fp) = _stderr_r(_check_init_ptr); \
    } while (0)

#define _newlib_flockfile_start(fp) \
    { \
        int __oldfpcancel; \
        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &__oldfpcancel); \
        if (!(fp->_flags2 & __SNLK)) \
            _flockfile(fp)

#define _newlib_flockfile_exit(fp) \
        if (!(fp->_flags2 & __SNLK)) \
            _funlockfile(fp); \
        pthread_setcancelstate(__oldfpcancel, &__oldfpcancel);

#define _newlib_flockfile_end(fp) \
        if (!(fp->_flags2 & __SNLK)) \
            _funlockfile(fp); \
        pthread_setcancelstate(__oldfpcancel, &__oldfpcancel); \
    }

struct _prt_data_t {
    int flags;          /* Flags. */
    int prec;           /* Precision. */
    int dprec;          /* Decimal precision. */
    int width;          /* Width. */
    int size;           /* Size of converted field or string. */
    int ret;            /* Return value accumulator. */
    char code;          /* Current conversion specifier. */
    char blank;         /* Blank character. */
    char zero;          /* Zero character. */
    char buf[BUF];      /* Output buffer for non-floating point number. */
    char l_buf[3];      /* Sign & hex prefix, "+/-" and "0x/X". */
    double _double_;    /* Double value. */
    char expstr[MAXEXPLEN];
    int lead;           /* The sig figs before decimal or group sep. */
};

typedef int (*printf_output_t)(struct _reent *, FILE *, const char *, size_t len);

struct __siov {
    const void *iov_base;
    size_t iov_len;
};

struct __suio {
    struct __siov *uio_iov;
    int uio_iovcnt;
    size_t uio_resid;
};

int __sfvwrite_r(struct _reent *, FILE *, struct __suio *);
int __swsetup_r(struct _reent *, FILE *);
int __swbuf_r(struct _reent *, int, FILE *);
void __sinit(struct _reent *);
void _cleanup_r(struct _reent *);
int __sfputs_r(struct _reent *ptr, FILE *fp, const char *buf, size_t len);
int _vfiprintf_r(struct _reent *, FILE *, const char *, va_list);
int _printf_common(struct _reent *data, struct _prt_data_t *pdata, int *realsz, FILE *fp, printf_output_t pfunc);
int _printf_i(struct _reent *data, struct _prt_data_t *pdata, FILE *fp, printf_output_t pfunc, va_list *ap);
int _printf_float(struct _reent *data, struct _prt_data_t *pdata, FILE *fp, printf_output_t pfunc,
                  va_list *ap) __attribute__((__weak__));
