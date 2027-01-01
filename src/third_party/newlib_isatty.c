/* CFLAGS: -Os -msave-restore */
/*
 * From newlib (libc), changed by the EspressifDecomp contributors to match the ESP32-H2 ROM.
 * The upstream copyright and licence notices follow, each after the files it applies to.
 */

/*
 * reent/isattyr.c. These have no notice of their own, so newlib's general one applies:
 */
/*
 * Copyright (c) 1994-2009  Red Hat, Inc. All rights reserved.
 *
 * This copyrighted material is made available to anyone wishing to use,
 * modify, copy, or redistribute it subject to the terms and conditions
 * of the BSD License.   This program is distributed in the hope that
 * it will be useful, but WITHOUT ANY WARRANTY expressed or implied,
 * including the implied warranties of MERCHANTABILITY or FITNESS FOR
 * A PARTICULAR PURPOSE.  A copy of this license is available at
 * http://www.opensource.org/licenses. Any Red Hat trademarks that are
 * incorporated in the source code or documentation are not subject to
 * the BSD License and may only be used or replicated with the express
 * permission of Red Hat, Inc.
 */

#include <reent.h>
#include <sys/stat.h>

int _isatty_r(struct _reent *ptr, int fd)
{
    /* Padded to the size of struct stat that the ROM stack frame reserves */
    union {
        struct stat st;
        uint8_t reserved[88];
    } buf;
    if (_fstat_r(ptr, fd, &buf.st) < 0) {
        return 0;
    }
    return (buf.st.st_mode & 0xF000u) == 0x2000u;
}
