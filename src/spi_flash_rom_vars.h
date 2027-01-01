/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* SPI flash globals that the ROM linker script places. Include after the types they use. */
#pragma once

extern esp_flash_chip_t *esp_flash_default_chip;
extern const spi_flash_enc_funcs_t spi_flash_encryption_default;
extern const spi_flash_enc_funcs_t *spi_flash_encryption;
