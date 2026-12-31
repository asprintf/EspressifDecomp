/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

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

/* Where the loader copies the bootloader while verifying it. */
#define LOADER_STAGING_ADDR 0x40800000u
#define LOADER_STAGING_SIZE 0x10000u

const void *ets_loader_map_range(ets_loader_map_t *map, uint32_t offset, uint32_t len, bool allow_ram);
void ets_run_direct_boot(void);

#ifdef __cplusplus
}
#endif
