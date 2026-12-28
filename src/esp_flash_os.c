/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>

typedef struct {
    void (*dev_config)(void *host);
} flash_host_drv_t;

typedef struct {
    const flash_host_drv_t *driver;
} flash_host_inst_t;

typedef struct {
    int (*start)(void *arg);
    int (*end)(void *arg);
} flash_os_func_t;

typedef struct {
    flash_host_inst_t *host;
    const void *chip_drv;
    const flash_os_func_t *os_func;
    void *os_func_data;
} flash_chip_t;

int spiflash_start_default(flash_chip_t *chip)
{
    if (chip->os_func && chip->os_func->start) {
        int err = chip->os_func->start(chip->os_func_data);
        if (err != 0) {
            return err;
        }
    }
    chip->host->driver->dev_config(chip->host);
    return 0;
}

int spiflash_end_default(flash_chip_t *chip, int err)
{
    if (chip->os_func && chip->os_func->end) {
        int end_err = chip->os_func->end(chip->os_func_data);
        return err ? err : end_err;
    }
    return err;
}
