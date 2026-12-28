/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <reent.h>
#include <stdio.h>
#include <sys/lock.h>
#include "rom_ext.h"

int _fflush_r(struct _reent *ptr, FILE *fp)
{
    int ret;

    if (fp->_bf._base == NULL) {
        return 0;
    }

    _REENT_SMALL_CHECK_INIT(ptr);

    if (!fp->_flags) {
        return 0;
    }

    if (!(fp->_flags2 & __SNLK)) {
        _flockfile(fp);
    }
    ret = __sflush_r(ptr, fp);
    if (!(fp->_flags2 & __SNLK)) {
        _funlockfile(fp);
    }
    return ret;
}

int fflush(FILE *fp)
{
    if (fp == NULL) {
        return _fwalk_reent(_GLOBAL_REENT, _fflush_r);
    }

    return _fflush_r(_REENT, fp);
}
