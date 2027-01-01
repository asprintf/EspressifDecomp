/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

/* Default bus functions of esp_flash, from esp_flash_os.c */
struct esp_flash_t;

int spiflash_start_default(struct esp_flash_t *chip);
int spiflash_end_default(struct esp_flash_t *chip, int err);
