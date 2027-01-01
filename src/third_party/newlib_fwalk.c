/* CFLAGS: -Os */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * stdio/fwalk.c:
 */
/*
 * Copyright (c) 1990 The Regents of the University of California.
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
