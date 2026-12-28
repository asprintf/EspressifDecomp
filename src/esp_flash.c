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

#define G_ESP_FLASH_API_FUNCS_ADDR  0x4084FFE4u
#define G_ESP_FLASH_DEFAULT_CHIP    0x4084FFE8u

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
    int (*check_buffer_in_ram)(void *arg, const void *buf, uint32_t len);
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
    void *pad6[4];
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
} esp_flash_chip_driver_t;

struct esp_flash_t {
    esp_flash_host_inst_t *host;
    const esp_flash_chip_driver_t *chip_drv;
    const esp_flash_os_funcs_t *os_func;
    void *os_func_data;
    uint32_t read_mode;
    uint32_t size;
};

int esp_flash_read_id(esp_flash_t *chip, uint32_t *out_id)
{
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer(&chip);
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
    const esp_flash_api_funcs_t *const volatile *api_p =
        (const esp_flash_api_funcs_t *const volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = (*api_p)->check_chip_pointer(&chip);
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
    err = (*api_p)->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    uint32_t size;
    err = chip->chip_drv->detect_size(chip, &size);
    if (err == ESP_OK) {
        chip->size = size;
    }
    return (*api_p)->end(chip, err);
}

int esp_flash_erase_chip(esp_flash_t *chip)
{
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->erase_chip == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (chip->os_func->check_buffer_in_ram != NULL &&
        chip->os_func->check_buffer_in_ram(chip->os_func_data, 0, chip->size) != 0) {
        return ESP_ERR_INVALID_ARG;
    }
    if (chip->chip_drv->yield != NULL) {
        err = chip->chip_drv->yield(chip, 0u);
        if (err != ESP_OK) {
            return err;
        }
    }
    err = api->start(chip);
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
    return api->end(chip, err);
}

int esp_flash_get_chip_write_protect(esp_flash_t *chip, bool *out_write_protected)
{
    const esp_flash_api_funcs_t *const volatile *api_p =
        (const esp_flash_api_funcs_t *const volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = (*api_p)->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->get_chip_write_protect == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (out_write_protected == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    err = (*api_p)->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->get_chip_write_protect(chip, out_write_protected);
    return (*api_p)->end(chip, err);
}

int esp_flash_set_chip_write_protect(esp_flash_t *chip, bool write_protect)
{
    const esp_flash_api_funcs_t *const volatile *api_p =
        (const esp_flash_api_funcs_t *const volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = (*api_p)->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->set_chip_write_protect == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    err = (*api_p)->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->set_chip_write_protect(chip, write_protect);
    return (*api_p)->end(chip, err);
}

int esp_flash_get_protectable_regions(const esp_flash_t *chip, const void **out_regions, uint32_t *out_num_regions)
{
    if (out_num_regions != NULL) {
        *out_num_regions = 0u;
    }
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer((esp_flash_t **)&chip);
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
    const esp_flash_chip_driver_t *drv = *chip_drv;
    const esp_flash_region_t *regions = (const esp_flash_region_t *)drv->protectable_regions;
    for (*index = 0; *index < drv->num_protectable_regions; (*index)++) {
        if (memcmp(&regions[*index], region, sizeof(esp_flash_region_t)) == 0) {
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

int esp_flash_get_protected_region(esp_flash_t *chip, const esp_flash_region_t *region, bool *out_protected)
{
    const esp_flash_api_funcs_t *const volatile *api_p =
        (const esp_flash_api_funcs_t *const volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = (*api_p)->check_chip_pointer(&chip);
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
    err = (*api_p)->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->get_protected_regions(chip, &protection_mask);
    if (err == ESP_OK) {
        *out_protected = protection_mask & (1LL << index);
    }
    return (*api_p)->end(chip, err);
}

int esp_flash_set_protected_region(esp_flash_t *chip, const esp_flash_region_t *region, bool protect)
{
    const esp_flash_api_funcs_t *const volatile *api_p =
        (const esp_flash_api_funcs_t *const volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = (*api_p)->check_chip_pointer(&chip);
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
    err = (*api_p)->start(chip);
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
    return (*api_p)->end(chip, err);
}

int esp_flash_read(esp_flash_t *chip, void *buffer, uint32_t address, uint32_t length)
{
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer(&chip);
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
        err = api->start(chip);
        if (err != ESP_OK) {
            break;
        }
        void *read_buf = (temp_buf != NULL) ? temp_buf : dst;
        uint32_t chunk = (length > temp_size) ? temp_size : length;
        err = chip->chip_drv->read(chip, read_buf, address, chunk);
        if (err != ESP_OK) {
            api->end(chip, err);
            break;
        }
        err = api->end(chip, 0);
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
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->write == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    if (chip->os_func->check_buffer_in_ram != NULL &&
        chip->os_func->check_buffer_in_ram(chip->os_func_data, (const void *)address, length) != 0) {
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
        err = api->start(chip);
        if (err != ESP_OK) {
            break;
        }
        err = chip->chip_drv->write(chip, write_buf, address, chunk);
        if (err != ESP_OK) {
            api->end(chip, err);
            break;
        }
        length -= chunk;
        if (length != 0u) {
            err = api->end(chip, 0);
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
    return api->end(chip, err);
}

int esp_flash_write_encrypted(esp_flash_t *chip, uint32_t address, const void *buffer, uint32_t length)
{
    if (length == 0u) {
        return ESP_OK;
    }
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer(&chip);
    if (*(esp_flash_t *volatile *)G_ESP_FLASH_DEFAULT_CHIP != chip) {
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
        err = api->start(chip);
        if (err != ESP_OK) {
            break;
        }
        err = chip->chip_drv->write_encrypted(chip, buf, cur_addr, chunk);
        if (err != ESP_OK) {
            __assert_func("spi_flash_api.c", 717, "esp_flash_write_encrypted", "bus_acquired");
        }
        err = api->end(chip, 0);
        if (err != ESP_OK) {
            break;
        }
        written += chunk;
    }
    return api->check_yield(chip, (uint32_t)err, 0u, address, length);
}

int esp_flash_read_encrypted(esp_flash_t *chip, uint32_t address, void *out_buffer, uint32_t length)
{
    if (chip != NULL && *(esp_flash_t *volatile *)G_ESP_FLASH_DEFAULT_CHIP != chip) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    return spi_flash_read_encrypted(address, out_buffer, length);
}

int esp_flash_get_io_mode(esp_flash_t *chip, bool *out_enabled)
{
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->get_io_mode == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    err = api->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    uint32_t mode;
    err = chip->chip_drv->get_io_mode(chip, &mode);
    err = api->end(chip, err);
    if (err == ESP_OK) {
        *out_enabled = (mode == 4u);
    }
    return err;
}

int esp_flash_set_io_mode(esp_flash_t *chip, bool enable)
{
    const esp_flash_api_funcs_t *api = *(const esp_flash_api_funcs_t *volatile *)G_ESP_FLASH_API_FUNCS_ADDR;
    int err = api->check_chip_pointer(&chip);
    if (err != ESP_OK) {
        return err;
    }
    if (chip->chip_drv->set_io_mode == NULL) {
        return (int)ESP_ERR_FLASH_UNSUPPORTED_CHIP;
    }
    chip->read_mode = enable ? 4u : 0u;
    err = api->start(chip);
    if (err != ESP_OK) {
        return err;
    }
    err = chip->chip_drv->set_io_mode(chip);
    return api->end(chip, err);
}

int check_chip_pointer_default(esp_flash_t **inout_chip)
{
    esp_flash_t *chip = *inout_chip;
    if (chip == NULL) {
        chip = *(esp_flash_t *volatile *)G_ESP_FLASH_DEFAULT_CHIP;
    }
    *inout_chip = chip;
    if (chip == NULL || chip->chip_drv == NULL) {
        return (int)ESP_ERR_FLASH_NOT_INIT;
    }
    return ESP_OK;
}
