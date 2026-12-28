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
    struct stat buf;
    if (_fstat_r(ptr, fd, &buf) < 0) {
        return 0;
    }
    return (buf.st_mode & 0xF000u) == 0x2000u;
}
