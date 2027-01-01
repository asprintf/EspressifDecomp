/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os */

#include <reent.h>
#include <stdio.h>
#include <stdlib.h>

int _fwalk(struct _reent *ptr, int (*function)(FILE *))
{
    FILE *fp;
    int n;
    int ret = 0;
    struct _glue *g;

    for (g = &ptr->__sglue; g != NULL; g = g->_next) {
        for (fp = g->_iobs, n = g->_niobs; --n >= 0; fp++) {
            if (fp->_flags != 0 && fp->_flags != 1 && fp->_file != -1) {
                ret |= (*function)(fp);
            }
        }
    }

    return ret;
}

int _fwalk_reent(struct _reent *ptr, int (*reent_function)(struct _reent *, FILE *))
{
    FILE *fp;
    int n;
    int ret = 0;
    struct _glue *g;

    for (g = &ptr->__sglue; g != NULL; g = g->_next) {
        for (fp = g->_iobs, n = g->_niobs; --n >= 0; fp++) {
            if (fp->_flags != 0 && fp->_flags != 1 && fp->_file != -1) {
                ret |= (*reent_function)(ptr, fp);
            }
        }
    }

    return ret;
}
