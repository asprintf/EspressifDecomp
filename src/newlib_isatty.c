/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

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
