/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stddef.h>
#include <stdint.h>

#define G_SYSCALL_TABLE_ADDR 0x4084FFD4u

typedef struct {
    void *(*__getreent)(void);
    void *(*_malloc_r)(void *r, size_t n);
    void (*_free_r)(void *r, void *ptr);
    void *(*_realloc_r)(void *r, void *ptr, size_t n);
    void *(*_calloc_r)(void *r, size_t nmemb, size_t size);
    void (*abort)(void);
    int (*_system_r)(void *r, const char *s);
    int (*_rename_r)(void *r, const char *oldpath, const char *newpath);
    int (*_times_r)(void *r, void *buf);
    int (*_gettimeofday_r)(void *r, void *tv, void *tz);
    void (*_raise_r)(void *r);
    int (*_unlink_r)(void *r, const char *path);
    int (*_link_r)(void *r, const char *oldpath, const char *newpath);
    int (*_stat_r)(void *r, const char *path, void *buf);
    int (*_fstat_r)(void *r, int fd, void *buf);
    void *(*_sbrk_r)(void *r, ptrdiff_t incr);
    int (*_getpid_r)(void *r);
    int (*_kill_r)(void *r, int pid, int sig);
    void (*_exit_r)(void *r, int status);
    int (*_close_r)(void *r, int fd);
    int (*_open_r)(void *r, const char *path, int flags, int mode);
    int (*_write_r)(void *r, int fd, const void *buf, size_t cnt);
    int (*_lseek_r)(void *r, int fd, int offset, int whence);
    int (*_read_r)(void *r, int fd, void *buf, size_t cnt);
    void *pad[10];
    int (*_printf_float)(void *r, void *data, void *fp, int (*pfunc)(void *, void *, const char *, int),
                         void *ap);
    int (*_scanf_float)(void *r, void *data, void *fp, void *ap);
    void *pad2;
    void (*_lock_init_recursive)(void);
    void (*_cleanup_r)(void *r);
} syscall_stub_table_t;

#define SYSCALL_TBL (*(const syscall_stub_table_t *volatile *)G_SYSCALL_TABLE_ADDR)

void *__getreent(void)
{
    return SYSCALL_TBL->__getreent();
}

void abort(void)
{
    SYSCALL_TBL->abort();
}

void *_malloc_r(void *r, size_t n)
{
    return SYSCALL_TBL->_malloc_r(r, n);
}

void _free_r(void *r, void *ptr)
{
    SYSCALL_TBL->_free_r(r, ptr);
}

void *_realloc_r(void *r, void *ptr, size_t n)
{
    return SYSCALL_TBL->_realloc_r(r, ptr, n);
}

void *_calloc_r(void *r, size_t nmemb, size_t size)
{
    return SYSCALL_TBL->_calloc_r(r, nmemb, size);
}

int _system_r(void *r, const char *s)
{
    return SYSCALL_TBL->_system_r(r, s);
}

int _rename_r(void *r, const char *oldpath, const char *newpath)
{
    return SYSCALL_TBL->_rename_r(r, oldpath, newpath);
}

int _times_r(void *r, void *buf)
{
    return SYSCALL_TBL->_times_r(r, buf);
}

int _gettimeofday_r(void *r, void *tv, void *tz)
{
    return SYSCALL_TBL->_gettimeofday_r(r, tv, tz);
}

void _raise_r(void *r)
{
    SYSCALL_TBL->_raise_r(r);
}

int _unlink_r(void *r, const char *path)
{
    return SYSCALL_TBL->_unlink_r(r, path);
}

int _link_r(void *r, const char *oldpath, const char *newpath)
{
    return SYSCALL_TBL->_link_r(r, oldpath, newpath);
}

int _stat_r(void *r, const char *path, void *buf)
{
    return SYSCALL_TBL->_stat_r(r, path, buf);
}

int _fstat_r(void *r, int fd, void *buf)
{
    return SYSCALL_TBL->_fstat_r(r, fd, buf);
}

void *_sbrk_r(void *r, ptrdiff_t incr)
{
    return SYSCALL_TBL->_sbrk_r(r, incr);
}

int _getpid_r(void *r)
{
    return SYSCALL_TBL->_getpid_r(r);
}

int _kill_r(void *r, int pid, int sig)
{
    return SYSCALL_TBL->_kill_r(r, pid, sig);
}

void _exit_r(void *r, int status)
{
    SYSCALL_TBL->_exit_r(r, status);
}

int _close_r(void *r, int fd)
{
    return SYSCALL_TBL->_close_r(r, fd);
}

int _open_r(void *r, const char *path, int flags, int mode)
{
    return SYSCALL_TBL->_open_r(r, path, flags, mode);
}

int _write_r(void *r, int fd, const void *buf, size_t cnt)
{
    return SYSCALL_TBL->_write_r(r, fd, buf, cnt);
}

int _lseek_r(void *r, int fd, int offset, int whence)
{
    return SYSCALL_TBL->_lseek_r(r, fd, offset, whence);
}

int _read_r(void *r, int fd, void *buf, size_t cnt)
{
    return SYSCALL_TBL->_read_r(r, fd, buf, cnt);
}

void *malloc(size_t n)
{
    return SYSCALL_TBL->_malloc_r(__getreent(), n);
}

void free(void *ptr)
{
    SYSCALL_TBL->_free_r(__getreent(), ptr);
}

void *realloc(void *ptr, size_t n)
{
    return SYSCALL_TBL->_realloc_r(__getreent(), ptr, n);
}

void *calloc(size_t nmemb, size_t size)
{
    return SYSCALL_TBL->_calloc_r(__getreent(), nmemb, size);
}

int _printf_float(void *r, void *data, void *fp, int (*pfunc)(void *, void *, const char *, int), void *ap)
{
    return SYSCALL_TBL->_printf_float(r, data, fp, pfunc, ap);
}

int _scanf_float(void *r, void *data, void *fp, void *ap)
{
    return SYSCALL_TBL->_scanf_float(r, data, fp, ap);
}

void _cleanup_r(void *r)
{
    SYSCALL_TBL->_cleanup_r(r);
}
