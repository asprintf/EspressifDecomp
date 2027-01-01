/*
 * SPDX-FileCopyrightText: 2015-2024 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Partly based on ESP-IDF: components/bootloader_support/include/esp_app_format.h */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The part of the flash currently mapped for the loader. */
typedef struct {
    uint32_t offset;
    uint32_t len;
} ets_loader_map_t;

/* The first fields of the flash image header (esp_image_header_t). */
typedef struct {
    uint8_t magic;
    uint8_t segment_count;
    uint8_t spi_mode;
    uint8_t spi_speed: 4;
    uint8_t spi_size: 4;
} ets_image_header_t;

/* Where the loader copies the bootloader while verifying it. */
#define LOADER_STAGING_ADDR 0x40800000u
#define LOADER_STAGING_SIZE 0x10000u

const void *ets_loader_map_range(ets_loader_map_t *map, uint32_t offset, uint32_t len, bool allow_ram);
void ets_run_direct_boot(void);
void ets_config_flash_by_image_hdr(const ets_image_header_t *hdr, const uint8_t *spiconfig, uint32_t disable_qmode);

#ifdef __cplusplus
}
#endif
