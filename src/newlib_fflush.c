/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <reent.h>
#include <stdio.h>
#include <sys/lock.h>
#include "newlib_nano_printf.h"
#include "rom_ext.h"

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
