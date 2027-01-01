/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <errno.h>
#include <reent.h>
#include <stdio.h>
#include <sys/lock.h>
#include "newlib_nano_printf.h"
#include "rom_ext.h"

int __sflush_r(struct _reent *ptr, FILE *fp)
{
    unsigned char *p;
    int n;
    int t;
    short flags = fp->_flags;

    if ((flags & __SWR) == 0) {
        /* For a read stream, an fflush causes the next seek to be unoptimized */
        fp->_flags |= __SNPT;

        /* Move the position back to what the caller has read so far */
        if ((fp->_r > 0 || fp->_ur > 0) && fp->_seek != NULL) {
            int tmp_errno = ptr->_errno;
            _fpos_t curoff;

            ptr->_errno = 0;
            if (fp->_flags & __SOFF) {
                curoff = fp->_offset;
            } else {
                curoff = fp->_seek(ptr, fp->_cookie, 0, SEEK_CUR);
                if (curoff == -1L && ptr->_errno != 0) {
                    int result = EOF;
                    if (ptr->_errno == ESPIPE || ptr->_errno == EINVAL) {
                        result = 0;
                        ptr->_errno = tmp_errno;
                    } else {
                        fp->_flags |= __SERR;
                    }
                    return result;
                }
            }
            if (fp->_flags & __SRD) {
                curoff -= fp->_r;
                if (fp->_ub._base != NULL) {
                    curoff -= fp->_ur;
                }
            }
            curoff = fp->_seek(ptr, fp->_cookie, curoff, SEEK_SET);
            if (curoff != -1 || ptr->_errno == 0 || ptr->_errno == ESPIPE || ptr->_errno == EINVAL) {
                fp->_flags &= ~__SNPT;
                fp->_r = 0;
                fp->_p = fp->_bf._base;
                if ((fp->_flags & __SOFF) && (curoff != -1 || ptr->_errno == 0)) {
                    fp->_offset = curoff;
                }
                ptr->_errno = tmp_errno;
                if (fp->_ub._base != NULL) {
                    if (fp->_ub._base != fp->_ubuf) {
                        _free_r(ptr, (char *)fp->_ub._base);
                    }
                    fp->_ub._base = NULL;
                }
            } else {
                fp->_flags |= __SERR;
                return EOF;
            }
        }
        return 0;
    }

    if ((p = fp->_bf._base) == NULL) {
        return 0;
    }
    n = fp->_p - p;

    /* Set these before the write, so that a longjmp out of it leaves the stream usable */
    fp->_p = p;
    fp->_w = flags & (__SLBF | __SNBF) ? 0 : fp->_bf._size;

    while (n > 0) {
        t = fp->_write(ptr, fp->_cookie, (char *)p, n);
        if (t <= 0) {
            fp->_flags |= __SERR;
            return EOF;
        }
        p += t;
        n -= t;
    }
    return 0;
}

int _fflush_r(struct _reent *ptr, FILE *fp)
{
    int ret;

    if (fp->_bf._base == NULL) {
        return 0;
    }

    CHECK_INIT(ptr, fp);

    if (!fp->_flags) {
        return 0;
    }

    _newlib_flockfile_start(fp);
    ret = __sflush_r(ptr, fp);
    _newlib_flockfile_end(fp);
    return ret;
}

int fflush(FILE *fp)
{
    if (fp == NULL) {
        return _fwalk_reent(_GLOBAL_REENT, _fflush_r);
    }

    return _fflush_r(_REENT, fp);
}
