/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * stdio/makebuf.c:
 */
/*
 * Copyright (c) 1990, 2007 The Regents of the University of California.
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
/* Buffer allocation of newlib's stdio (libc/stdio/makebuf.c). */

/* The C library in the ROM was built with a 64-bit time_t, which makes struct stat larger */
#include <sys/config.h>
#undef _USE_LONG_TIME_T

#include <reent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "newlib_nano_printf.h"

int __swhatbuf_r(struct _reent *ptr, FILE *fp, size_t *bufsize, int *couldbetty)
{
    struct stat st;

    if (fp->_file < 0 || _fstat_r(ptr, fp->_file, &st) < 0) {
        *couldbetty = 0;
        /* Check if the stream is a user-provided buffer, such as asprintf's */
        if (fp->_flags & __SMBF) {
            *bufsize = 64;
        } else {
            *bufsize = BUFSIZ;
        }
        return 0;
    }

    /* A character device could be a terminal */
    *couldbetty = S_ISCHR(st.st_mode);
    if (st.st_blksize > 0) {
        /* Optimise seeks only for regular files */
        *bufsize = st.st_blksize;
        fp->_blksize = st.st_blksize;
        return S_ISREG(st.st_mode) ? __SOPT : __SNPT;
    }
    *bufsize = BUFSIZ;
    return __SNPT;
}

void __smakebuf_r(struct _reent *ptr, FILE *fp)
{
    void *p;
    int flags;
    size_t size;
    int couldbetty;

    if (fp->_flags & __SNBF) {
        fp->_bf._base = fp->_p = fp->_nbuf;
        fp->_bf._size = 1;
        return;
    }
    flags = __swhatbuf_r(ptr, fp, &size, &couldbetty);
    if ((p = _malloc_r(ptr, size)) == NULL) {
        if (!(fp->_flags & __SSTR)) {
            fp->_flags = (fp->_flags & ~__SLBF) | __SNBF;
            fp->_bf._base = fp->_p = fp->_nbuf;
            fp->_bf._size = 1;
        }
    } else {
        ptr->__cleanup = _cleanup_r;
        fp->_flags |= __SMBF;
        fp->_bf._base = fp->_p = (unsigned char *)p;
        fp->_bf._size = size;
        if (couldbetty && _isatty_r(ptr, fp->_file)) {
            fp->_flags = (fp->_flags & ~__SNBF) | __SLBF;
        }
        fp->_flags |= flags;
    }
}
