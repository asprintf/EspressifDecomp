/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t device_id;
    uint32_t chip_size;
    uint32_t block_size;
    uint32_t sector_size;
    uint32_t page_size;
    uint32_t status_mask;
} rom_spiflash_chip_t;

typedef struct {
    rom_spiflash_chip_t chip;
    uint8_t dummy_len_plus[3];
    uint8_t sig_matrix;
} rom_spiflash_legacy_data_t;

/* Bits of the first byte of spi_flash_status_op_t */
#define SPI_STATUS_OP_CHECK_ONLY    (1u << 6)
#define SPI_STATUS_OP_QUIET         (1u << 7)

/* How to check and update a status register, as used by SPI_Common_Command(). */
typedef struct {
    union {
        struct {
            uint8_t read_len : 2;      /* bytes read by read_cmd, 1 or 2 */
            uint8_t read_high_len : 2; /* 1 if the high byte needs read_high_cmd */
            uint8_t write_len : 2;     /* bytes written by write_cmd */
            uint8_t check_only : 1;
            uint8_t quiet : 1;         /* always return 0 */
        };
        struct {
            uint8_t reserved0 : 2;
            uint8_t dummy_bytes : 4;   /* replaces the two fields above when check_only */
            uint8_t reserved6 : 2;
        };
    };
    uint8_t read_cmd;
    uint8_t read_high_cmd;
    uint8_t write_cmd;
    uint16_t mask;
    uint16_t value;
} spi_flash_status_op_t;

extern rom_spiflash_legacy_data_t *rom_spiflash_legacy_data;

#ifdef __cplusplus
}
#endif
