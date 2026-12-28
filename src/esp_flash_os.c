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

typedef struct {
    void *host;
    const struct flash_chip_drv *chip_drv;
    const void *os_func;
    void *os_func_data;
    uint32_t read_mode;
    uint32_t size;
    uint32_t chip_id;
} detect_chip_t;

struct flash_chip_drv {
    const char *name;
    const void *timeout;
    int (*probe)(detect_chip_t *chip, uint32_t flash_id);
};

int detect_spi_flash_chip(detect_chip_t *chip, const struct flash_chip_drv *const *drivers)
{
    const flash_os_func_t *const volatile *os_p = (const flash_os_func_t *const volatile *)0x4084FFE4u;
    uint32_t chip_id = chip->chip_id;
    int err = 0;

    while (err == 0) {
        const struct flash_chip_drv *drv = *drivers;
        if (!drv) {
            return chip->chip_drv ? 0 : 0x105;
        }
        if (chip->chip_drv) {
            return 0;
        }
        chip->chip_drv = drv;
        err = (*os_p)->start(chip);
        if (err != 0) {
            return err;
        }
        if (drv->probe(chip, chip_id) != 0) {
            chip->chip_drv = 0;
        }
        err = (*os_p)->end(chip);
        drivers++;
    }
    return err;
}

typedef struct {
    uint8_t pad[8];
    int (*read_id)(void *host, uint32_t *out_id);
} read_id_host_drv_t;

typedef struct {
    const read_id_host_drv_t *driver;
} read_id_host_t;

typedef struct {
    uint8_t pad[96];
    int (*read_id)(void *chip, uint32_t *out_id);
} read_id_chip_drv_t;

typedef struct {
    read_id_host_t *host;
    const read_id_chip_drv_t *chip_drv;
} read_id_chip_t;

int read_id_core(void *chip_ptr, uint32_t *out_id, int is_chip_id)
{
    read_id_chip_t *chip = (read_id_chip_t *)chip_ptr;
    int verify = is_chip_id;
    const flash_os_func_t *const volatile *os_p = (const flash_os_func_t *const volatile *)0x4084FFE4u;
    int err = (*os_p)->start(chip);
    if (err != 0) {
        return err;
    }
    int (*fn)(void *, uint32_t *);
    void *arg;
    if (chip->chip_drv && chip->chip_drv->read_id) {
        arg = chip;
        fn = chip->chip_drv->read_id;
    } else {
        arg = chip->host;
        fn = chip->host->driver->read_id;
    }
    err = fn(arg, out_id);
    if (verify && err == 0) {
        uint32_t id2;
        err = fn(arg, &id2);
        if (err == 0 && *out_id != id2) {
            err = 0x6003;
        }
    }
    int end_err = (*os_p)->end(chip);
    return end_err ? end_err : err;
}
