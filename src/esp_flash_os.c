/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include "rom_ext.h"
#include "rom_regs.h"

typedef struct {
    void (*dev_config)(void *host);
    uint8_t pad[64];
    int (*flush_cache)(void *host, uint32_t addr, uint32_t size);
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

void esp_enable_cache_flash_wrap(int disable_cache)
{
    uint32_t autoload;
    if (disable_cache) {
        autoload = Cache_Suspend_ICache();
    }
    REG_SET_BIT(0x600C8020u, 16u);
    if (disable_cache) {
        Cache_Enable_ICache(autoload);
    }
}

int flash_end_flush_cache(flash_chip_t *chip, int err, int force_flush, uint32_t addr, uint32_t size)
{
    const flash_os_func_t *const volatile *os_p = (const flash_os_func_t *const volatile *)0x4084FFE4u;
    if (!force_flush) {
        int r = (*os_p)->start(chip);
        if (r != 0) {
            return err ? err : r;
        }
    }
    if (chip->host->driver->flush_cache) {
        int fr = chip->host->driver->flush_cache(chip->host, addr, size);
        return (*os_p)->end(chip) ? (err ? err : fr) : (err ? err : fr);
    }
    return (*os_p)->end(chip) ? err : err;
}
