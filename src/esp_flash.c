/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rom_ext.h"

#define ESP_OK                      0
#define ESP_ERR_NO_MEM              0x101
#define ESP_ERR_INVALID_ARG         0x102
#define ESP_ERR_INVALID_SIZE        0x104
#define ESP_ERR_NOT_FOUND           0x105
#define ESP_ERR_NOT_SUPPORTED       0x106
#define ESP_ERR_FLASH_BASE          0x6000u
#define ESP_ERR_FLASH_NOT_INIT      0x6003u
#define ESP_ERR_FLASH_UNSUPPORTED_CHIP 0x6005u
#define ESP_ERR_FLASH_PROTECTED     0x6006

typedef struct esp_flash_t esp_flash_t;

typedef struct {
    int (*start)(esp_flash_t *chip);
    int (*end)(esp_flash_t *chip, int err);
    int (*check_chip_pointer)(esp_flash_t **inout_chip);
    int (*check_yield)(esp_flash_t *chip, uint32_t err, uint32_t status, uint32_t start, uint32_t len);
} esp_flash_api_funcs_t;

typedef struct {
    void *pad0;
    void *pad1;
    int (*region_protected)(void *arg, uint32_t start_addr, uint32_t size);
    void *pad3;
    void *(*get_temp_buffer)(void *arg, uint32_t reqest_size, uint32_t *out_size);
    void (*release_temp_buffer)(void *arg, void *temp_buf);
} esp_flash_os_funcs_t;

typedef struct {
    void *pad0[9];
    bool (*supports_direct_write)(void *host, const void *p);
    void *pad10[2];
    bool (*supports_direct_read)(void *host, const void *p);
    void *pad13[4];
    int (*flush_cache)(void *host, uint32_t addr, uint32_t size);
} esp_flash_host_driver_t;

typedef struct {
    const esp_flash_host_driver_t *driver;
} esp_flash_host_inst_t;

typedef struct {
    uint32_t offset;    ///< Start address of this region
    uint32_t size;      ///< Size of the region
} esp_flash_region_t;

typedef struct {
    void *pad0[4];
    int (*detect_size)(esp_flash_t *chip, uint32_t *size);
    int (*erase_chip)(esp_flash_t *chip);
    int (*erase_sector)(esp_flash_t *chip, uint32_t sector_address);
    int (*erase_block)(esp_flash_t *chip, uint32_t block_address);
    uint32_t sector_size;
    uint32_t block_erase_size;
    int (*get_chip_write_protect)(esp_flash_t *chip, bool *out_wp);
    int (*set_chip_write_protect)(esp_flash_t *chip, bool wp);
    uint8_t num_protectable_regions;
    uint8_t pad_regions[3];
    const void *protectable_regions;
    int (*get_protected_regions)(esp_flash_t *chip, uint64_t *regions);
    int (*set_protected_regions)(esp_flash_t *chip, uint64_t regions);
    int (*read)(esp_flash_t *chip, void *buffer, uint32_t address, uint32_t length);
    int (*write)(esp_flash_t *chip, const void *buffer, uint32_t address, uint32_t length);
    void *pad18[2];
    int (*write_encrypted)(esp_flash_t *chip, const void *buffer, uint32_t address, uint32_t length);
    int (*wait_idle)(esp_flash_t *chip, uint32_t timeout_ms);
    int (*set_io_mode)(esp_flash_t *chip);
    int (*get_io_mode)(esp_flash_t *chip, uint32_t *out_io_mode);
    void *pad24[2];
    int (*yield)(esp_flash_t *chip, uint32_t wip);
    int (*suspend_cmd_conf)(esp_flash_t *chip);
} esp_flash_chip_driver_t;

struct esp_flash_t {
    esp_flash_host_inst_t *host;
    const esp_flash_chip_driver_t *chip_drv;
    const esp_flash_os_funcs_t *os_func;
    void *os_func_data;
    uint32_t read_mode;
    uint32_t size;
};

/* Defined here so that GCC addresses them through section anchors, as the ROM does. */
const esp_flash_api_funcs_t *esp_flash_api_funcs;
esp_flash_t *esp_flash_default_chip;

int esp_flash_read_id(esp_flash_t *chip, uint32_t *out_id)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK && (err != (int)ESP_ERR_FLASH_NOT_INIT || chip == NULL)) {
        return err;
    }
    if (out_id == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    return read_id_core(chip, out_id, 0);
}

int esp_flash_get_size(esp_flash_t *chip, uint32_t *out_size)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->detect_size == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (out_size == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (chip->size != 0u) {
        *out_size = chip->size;
        return ESP_OK;
    }
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    uint32_t size;
    err = chip->chip_drv->detect_size(chip, &size);
    if (err == ESP_OK) {
        chip->size = size;
    }
    return esp_flash_api_funcs->end(chip, err);
}

int esp_flash_erase_chip(esp_flash_t *chip)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->erase_chip == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (chip->os_func->region_protected != NULL &&
        chip->os_func->region_protected(chip->os_func_data, 0u, chip->size) != 0) {
        return ESP_ERR_INVALID_ARG;
    }
    if (chip->chip_drv->yield != NULL) {
        err = chip->chip_drv->yield(chip, 0u);
        if (err != ESP_OK) {
            return err;
        }
    }
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->erase_chip(chip);
    if (chip->host->driver->flush_cache != NULL) {
        err = chip->host->driver->flush_cache(chip->host, 0u, chip->size);
        if (err != ESP_OK) {
            return err;
        }
    }
    return esp_flash_api_funcs->end(chip, err);
}

int esp_flash_erase_region(esp_flash_t *chip, uint32_t start, uint32_t len)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->erase_sector == NULL || chip->chip_drv->erase_block == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (chip->os_func->region_protected != NULL &&
        chip->os_func->region_protected(chip->os_func_data, start, len) != 0) {
        return ESP_ERR_INVALID_ARG;
    }

    uint32_t block_erase_size = chip->chip_drv->erase_block == NULL ? 0u : chip->chip_drv->block_erase_size;
    if (len == 0u) {
        return ESP_OK;
    }
    uint32_t sector_size = chip->chip_drv->sector_size;
    if (sector_size == 0u || (block_erase_size % sector_size) != 0u) {
        return (int)ESP_ERR_FLASH_NOT_INIT;
    }
    if (start > chip->size || start + len > chip->size) {
        return ESP_ERR_INVALID_ARG;
    }
    if ((start % sector_size) != 0u || (len % sector_size) != 0u) {
        return ESP_ERR_INVALID_ARG;
    }

    if (chip->chip_drv->get_protected_regions != NULL && chip->chip_drv->num_protectable_regions > 0u) {
        err = esp_flash_api_funcs->start(chip);
        if (err != ESP_OK) {
            return err;
        }
        uint64_t protected_mask = 0u;
        err = chip->chip_drv->get_protected_regions(chip, &protected_mask);
        if (err == ESP_OK && protected_mask != 0u) {
            for (int i = 0; i < chip->chip_drv->num_protectable_regions && err == ESP_OK; i++) {
                const esp_flash_region_t *region =
                    &((const esp_flash_region_t *)chip->chip_drv->protectable_regions)[i];
                if ((protected_mask & (1ULL << i)) != 0u &&
                    region->offset < start + len && start < region->offset + region->size) {
                    err = ESP_ERR_FLASH_PROTECTED;
                }
            }
        }
        /* Don't hold the bus over the whole erase, which may take very long. */
        err = esp_flash_api_funcs->end(chip, err);
        if (err != ESP_OK) {
            return err;
        }
    }

    uint32_t erase_addr = start;
    uint32_t len_remain = len;
    bool bus_acquired = false;
    while (1) {
        if (chip->chip_drv->yield != NULL) {
            err = chip->chip_drv->yield(chip, 0u);
            if (err != ESP_OK) {
                return err;
            }
        }
        err = esp_flash_api_funcs->start(chip);
        if (err != ESP_OK) {
            break;
        }
        if (block_erase_size > 0u && len_remain >= block_erase_size && (erase_addr % block_erase_size) == 0u) {
            err = chip->chip_drv->erase_block(chip, erase_addr);
            erase_addr += block_erase_size;
            len_remain -= block_erase_size;
        } else {
            err = chip->chip_drv->erase_sector(chip, erase_addr);
            erase_addr += sector_size;
            len_remain -= sector_size;
        }
        if (err != ESP_OK || len_remain == 0u) {
            /* The bus is released after the cache has been flushed. */
            bus_acquired = true;
            break;
        }
        esp_flash_api_funcs->end(chip, ESP_OK);
    }

    if (chip->host->driver->flush_cache != NULL) {
        int flush_err = chip->host->driver->flush_cache(chip->host, start, len);
        if (err == ESP_OK) {
            err = flush_err;
        }
    }
    if (bus_acquired) {
        err = esp_flash_api_funcs->end(chip, err);
    }
    return err;
}

int esp_flash_get_chip_write_protect(esp_flash_t *chip, bool *out_write_protected)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->get_chip_write_protect == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (out_write_protected == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->get_chip_write_protect(chip, out_write_protected);
    return esp_flash_api_funcs->end(chip, err);
}

int esp_flash_set_chip_write_protect(esp_flash_t *chip, bool write_protect)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->set_chip_write_protect == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->set_chip_write_protect(chip, write_protect);
    return esp_flash_api_funcs->end(chip, err);
}

int esp_flash_get_protectable_regions(const esp_flash_t *chip, const void **out_regions, uint32_t *out_num_regions)
{
    if (out_num_regions != NULL) {
        *out_num_regions = 0u;
    }
    int err = esp_flash_api_funcs->check_chip_pointer((esp_flash_t **)&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->get_protected_regions == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (out_regions == NULL || out_num_regions == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_num_regions = chip->chip_drv->num_protectable_regions;
    *out_regions = chip->chip_drv->protectable_regions;
    return ESP_OK;
}

// covered: 0x4000E3AA find_region.isra.0 (specialized clone; takes &chip->chip_drv)
__attribute__((noinline)) static int find_region(const esp_flash_chip_driver_t *const *chip_drv,
                                                 const esp_flash_region_t *region, uint8_t *index)
{
    if (region == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *index = 0;
    uint8_t i;
    while ((i = *index) < (*chip_drv)->num_protectable_regions) {
        if (memcmp((const esp_flash_region_t *)(*chip_drv)->protectable_regions + i, region, sizeof(esp_flash_region_t)) == 0) {
            return ESP_OK;
        }
        *index = i + 1;
    }
    return ESP_ERR_NOT_FOUND;
}

int esp_flash_get_protected_region(esp_flash_t *chip, const esp_flash_region_t *region, bool *out_protected)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->get_protected_regions == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (out_protected == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t index;
    err = find_region(&chip->chip_drv, region, &index);
    if (err != ESP_OK) {
        return err;
    }
    uint64_t protection_mask = 0;
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->get_protected_regions(chip, &protection_mask);
    if (err == ESP_OK) {
        *out_protected = protection_mask & (1LL << index);
    }
    return esp_flash_api_funcs->end(chip, err);
}

int esp_flash_set_protected_region(esp_flash_t *chip, const esp_flash_region_t *region, bool protect)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->set_protected_regions == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    uint8_t index;
    err = find_region(&chip->chip_drv, region, &index);
    if (err != ESP_OK) {
        return err;
    }
    uint64_t protection_mask = 0;
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->get_protected_regions(chip, &protection_mask);
    if (err == ESP_OK) {
        if (protect) {
            protection_mask |= (1LL << index);
        } else {
            protection_mask &= ~(1LL << index);
        }
        err = chip->chip_drv->set_protected_regions(chip, protection_mask);
    }
    return esp_flash_api_funcs->end(chip, err);
}

int esp_flash_read(esp_flash_t *chip, void *buffer, uint32_t address, uint32_t length)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->read == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (buffer == NULL || address > chip->size || address + length > chip->size) {
        return ESP_ERR_INVALID_ARG;
    }
    if (length == 0u) {
        return ESP_OK;
    }
    uint32_t max_buf = (length > 0x4000u) ? 0x4000u : length;
    void *temp_buf = NULL;
    uint32_t temp_size = max_buf;
    if (!chip->host->driver->supports_direct_read(chip->host, buffer)) {
        temp_size = 0u;
        temp_buf = chip->os_func->get_temp_buffer(chip->os_func_data, max_buf, &temp_size);
        if (temp_buf == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }
    uint8_t *dst = (uint8_t *)buffer;
    while (length != 0u) {
        err = esp_flash_api_funcs->start(chip);
        if (err != ESP_OK) {
            break;
        }
        void *read_buf = (temp_buf != NULL) ? temp_buf : dst;
        uint32_t chunk = (length > temp_size) ? temp_size : length;
        err = chip->chip_drv->read(chip, read_buf, address, chunk);
        if (err != ESP_OK) {
            esp_flash_api_funcs->end(chip, err);
            break;
        }
        err = esp_flash_api_funcs->end(chip, 0);
        if (temp_buf != NULL) {
            memcpy(dst, temp_buf, chunk);
        }
        address += chunk;
        length -= chunk;
        dst += chunk;
        if (err != ESP_OK) {
            break;
        }
    }
    chip->os_func->release_temp_buffer(chip->os_func_data, temp_buf);
    return err;
}

int esp_flash_write(esp_flash_t *chip, const void *buffer, uint32_t address, uint32_t length)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->write == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (chip->os_func->region_protected != NULL &&
        chip->os_func->region_protected(chip->os_func_data, address, length) != 0) {
        return ESP_ERR_INVALID_ARG;
    }
    if (buffer == NULL || address > chip->size || address + length > chip->size) {
        return ESP_ERR_INVALID_ARG;
    }
    if (length == 0u) {
        return ESP_OK;
    }
    uint32_t total_len = length;
    uint32_t start_addr = address;
    const uint8_t *src = (const uint8_t *)buffer;
    bool direct = chip->host->driver->supports_direct_write(chip->host, buffer);
    uint8_t stack_buf[32];

    while (length != 0u) {
        uint32_t chunk = length;
        const void *write_buf;
        if (direct) {
            if (chunk > 0x2000u) {
                chunk = 0x2000u;
            }
            write_buf = src;
        } else {
            if (chunk > sizeof(stack_buf)) {
                chunk = sizeof(stack_buf);
            }
            memcpy(stack_buf, src, chunk);
            write_buf = stack_buf;
        }
        if (chip->chip_drv->yield != NULL) {
            err = chip->chip_drv->yield(chip, 0u);
            if (err != ESP_OK) {
                break;
            }
        }
        err = esp_flash_api_funcs->start(chip);
        if (err != ESP_OK) {
            break;
        }
        err = chip->chip_drv->write(chip, write_buf, address, chunk);
        if (err != ESP_OK) {
            esp_flash_api_funcs->end(chip, err);
            break;
        }
        length -= chunk;
        if (length != 0u) {
            err = esp_flash_api_funcs->end(chip, 0);
            if (err != ESP_OK) {
                break;
            }
            address += chunk;
            src += chunk;
        }
    }
    if (chip->host->driver->flush_cache != NULL) {
        int ferr = chip->host->driver->flush_cache(chip->host, start_addr, total_len);
        if (err == ESP_OK) {
            err = ferr;
        }
    }
    return esp_flash_api_funcs->end(chip, err);
}

int esp_flash_write_encrypted(esp_flash_t *chip, uint32_t address, const void *buffer, uint32_t length)
{
    if (length == 0u) {
        return ESP_OK;
    }
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (esp_flash_default_chip != chip) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (err != ESP_OK) {
        return err;
    }
    if (buffer == NULL || address + length > chip->size || (address & 15u) != 0u) {
        return ESP_ERR_INVALID_ARG;
    }
    if ((length & 15u) != 0u) {
        return ESP_ERR_INVALID_SIZE;
    }
    const uint8_t *src = (const uint8_t *)buffer;
    uint32_t written = 0u;
    while (written < length) {
        uint8_t buf[64];
        uint32_t cur_addr = address + written;
        uint32_t rem = length - written;
        uint32_t chunk;
        if ((cur_addr & 63u) == 0u && rem >= 64u) {
            chunk = 64u;
        } else if ((cur_addr & 31u) == 0u && rem >= 32u) {
            chunk = 32u;
        } else {
            chunk = 16u;
        }
        memcpy(buf, src + written, chunk);
        err = esp_flash_api_funcs->start(chip);
        if (err != ESP_OK) {
            break;
        }
        err = chip->chip_drv->write_encrypted(chip, buf, cur_addr, chunk);
        if (err != ESP_OK) {
            __assert_func("spi_flash_api.c", 717, "esp_flash_write_encrypted", "bus_acquired");
        }
        err = esp_flash_api_funcs->end(chip, 0);
        if (err != ESP_OK) {
            break;
        }
        written += chunk;
    }
    return esp_flash_api_funcs->check_yield(chip, (uint32_t)err, 0u, address, length);
}

int esp_flash_read_encrypted(esp_flash_t *chip, uint32_t address, void *out_buffer, uint32_t length)
{
    if (chip != NULL && esp_flash_default_chip != chip) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    return spi_flash_read_encrypted(address, out_buffer, length);
}

int esp_flash_get_io_mode(esp_flash_t *chip, bool *out_enabled)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->get_io_mode == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    uint32_t mode;
    err = chip->chip_drv->get_io_mode(chip, &mode);
    err = esp_flash_api_funcs->end(chip, err);
    if (err == ESP_OK) {
        *out_enabled = (mode == 4u);
    }
    return err;
}

int esp_flash_set_io_mode(esp_flash_t *chip, bool enable)
{
    int err = esp_flash_api_funcs->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->set_io_mode == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    chip->read_mode = enable ? 4u : 0u;
    err = esp_flash_api_funcs->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->set_io_mode(chip);
    return esp_flash_api_funcs->end(chip, err);
}

int check_chip_pointer_default(esp_flash_t **inout_chip)
{
    esp_flash_t *chip = *inout_chip;
    if (chip == NULL) {
        chip = esp_flash_default_chip;
    }
    *inout_chip = chip;
    if (chip == NULL || chip->chip_drv == NULL) {
        return (int)ESP_ERR_FLASH_NOT_INIT;
    }
    return ESP_OK;
}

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

int flash_end_flush_cache(flash_chip_t *chip, int err, int bus_acquired, uint32_t addr, uint32_t size)
{
    if (!bus_acquired) {
        int start_err = esp_flash_api_funcs->start((esp_flash_t *)chip);
        if (start_err != 0) {
            return (err == 0) ? start_err : err;
        }
    }
    if (chip->host->driver->flush_cache) {
        int flush_err = chip->host->driver->flush_cache(chip->host, addr, size);
        if (err == 0) {
            err = flush_err;
        }
    }
    return esp_flash_api_funcs->end((esp_flash_t *)chip, err);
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
    uint32_t flash_id = chip->chip_id;
    int err;

    while (*drivers != NULL && !chip->chip_drv) {
        chip->chip_drv = *drivers;
        err = esp_flash_api_funcs->start((esp_flash_t *)chip);
        if (err != 0) {
            return err;
        }
        if (chip->chip_drv->probe(chip, flash_id) != 0) {
            chip->chip_drv = NULL;
        }
        drivers++;
        err = esp_flash_api_funcs->end((esp_flash_t *)chip, err);
        if (err != 0) {
            return err;
        }
    }
    if (!chip->chip_drv) {
        return ESP_ERR_NOT_FOUND;
    }
    return 0;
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
    const read_id_chip_drv_t *chip_drv = chip->chip_drv;
    int err = esp_flash_api_funcs->start((esp_flash_t *)chip);
    if (err != 0) {
        return err;
    }
    int (*fn)(void *, uint32_t *);
    void *arg;
    if (chip_drv && chip->chip_drv->read_id) {
        arg = chip;
        fn = chip->chip_drv->read_id;
    } else {
        arg = chip->host;
        fn = chip->host->driver->read_id;
    }
    err = fn(arg, out_id);
    if (is_chip_id && err == 0) {
        uint32_t id2;
        err = fn(arg, &id2);
        if (err == 0 && *out_id != id2) {
            err = ESP_ERR_FLASH_NOT_INIT;
        }
    }
    return esp_flash_api_funcs->end((esp_flash_t *)chip, err);
}

int esp_flash_chip_driver_initialized(const esp_flash_t *chip)
{
    return chip->chip_drv != NULL;
}

int esp_flash_read_chip_id(esp_flash_t *chip, uint32_t *out_id)
{
    return read_id_core(chip, out_id, 1);
}

int esp_flash_suspend_cmd_init(esp_flash_t *chip)
{
    return chip->chip_drv->suspend_cmd_conf(chip);
}
