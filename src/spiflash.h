/*
 * SPDX-FileCopyrightText: 2022-2023 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Partly based on ESP-IDF: components/esp_rom/esp32h2/include/esp32h2/rom/spi_flash.h */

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

typedef struct {
    uint8_t pp_addr_bit_len;
    uint8_t se_addr_bit_len;
    uint8_t be_addr_bit_len;
    uint8_t rd_addr_bit_len;
    uint32_t read_sub_len;
    uint32_t write_sub_len;
    int (*unlock_cb)(void);
    int (*erase_sector_cb)(uint32_t sector_num);
    int (*erase_block_cb)(uint32_t block_num);
    int (*read_cb)(uint32_t src_addr, uint32_t *dest, int32_t len);
    int (*write_cb)(uint32_t dest_addr, const uint32_t *src, int32_t len);
    int (*write_enc_cb)(uint32_t flash_addr, const uint32_t *data, uint32_t len);
    void (*check_sus_cb)(void);
    int (*write_enable_cb)(void);
    int (*wait_idle_cb)(void);
    int (*erase_area_cb)(uint32_t start_addr, uint32_t area_len);
} rom_spi_flash_cb_t;

/*
 * How to check and update a status register, from ESP-IDF's rom/spi_flash.h. data_length holds the lengths in bytes:
 * bits 0-1 for read_cmd0, bits 2-3 for read_cmd1 (the high byte), bits 4-5 for write_cmd. With
 * COMMON_CMD_CHECK_ONLY, bits 2-5 are the number of dummy bytes after read_cmd0 instead.
 */
typedef struct {
    uint8_t data_length;
    uint8_t read_cmd0;
    uint8_t read_cmd1;
    uint8_t write_cmd;
    uint16_t data_mask;
    uint16_t data;
} esp_rom_spiflash_common_cmd_t;

/* Flags in data_length */
#define COMMON_CMD_CHECK_ONLY   (1u << 6)   /* compare the status, never write it */
#define COMMON_CMD_QUIET        (1u << 7)   /* always return 0 */

extern rom_spiflash_legacy_data_t rom_default_spiflash_legacy_data;
extern rom_spi_flash_cb_t rom_default_spiflash_legacy_funcs;
extern rom_spiflash_legacy_data_t *rom_spiflash_legacy_data;
extern rom_spi_flash_cb_t *rom_spiflash_legacy_funcs;

#ifdef __cplusplus
}
#endif
