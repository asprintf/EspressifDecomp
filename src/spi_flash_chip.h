/*
 * SPDX-FileCopyrightText: 2010-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Partly based on ESP-IDF:
 * components/hal/include/hal/spi_flash_types.h
 * components/spi_flash/include/esp_flash_chips/spi_flash_chip_driver.h
 */
/* Types shared by the SPI flash chip drivers */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ESP_OK                      0
#define ESP_ERR_FLASH_BASE          0x10010u
#define ESP_ERR_TIMEOUT             0x107
#define ESP_ERR_NOT_SUPPORTED       0x106
#define ESP_ERR_NOT_FOUND           0x105
#define ESP_ERR_INVALID_RESPONSE    0x108
#define ESP_ERR_FLASH_OP_FAIL       0x6003u


typedef struct esp_flash_chip_t esp_flash_chip_t;

typedef struct {
    uint8_t flags;
    uint8_t mosi_len;
    uint8_t miso_len;
    uint8_t address_bitlen;
    uint32_t address;
    const uint8_t *mosi_data;
    uint8_t *miso_data;
    uint32_t mosi_data_val;
    uint16_t command;
    uint8_t dummy_bitlen;
} spi_flash_trans_t;

typedef struct {
    uint32_t idle_timeout;
    uint32_t chip_erase_timeout;
    uint32_t block_erase_timeout;
    uint32_t sector_erase_timeout;
    uint32_t page_program_timeout;
} flash_chip_op_timeout_t;

typedef struct {
    uint8_t pad[12];
    void (*delay_us)(void *arg, uint32_t us);
    void *pad2[2];
    int (*check_yield)(void *arg, uint32_t chip_status, uint32_t *out_request);
    int (*yield)(void *arg, uint32_t *out_status);
} spi_flash_os_func_t;

typedef struct {
    void *pad0;
    int (*common_command)(void *host, spi_flash_trans_t *trans);
    void *pad2;
    void (*erase_chip)(void *host);
    void (*erase_sector)(void *host, uint32_t start_address);
    void (*erase_block)(void *host, uint32_t start_address);
    int (*read_reg)(void *host, uint32_t *out_val);
    void (*set_write_protect)(void *host, bool wp);
    void (*program_page)(void *host, const void *buffer, uint32_t address, uint32_t length);
    void *pad9;
    uint32_t (*write_data_slicer)(void *host, uint32_t address, uint32_t len, uint32_t *align_address,
                                  uint32_t page_size);
    int (*read)(void *host, void *buffer, uint32_t address, uint32_t read_len);
    void *pad12;
    uint32_t (*read_data_slicer)(void *host, uint32_t address, uint32_t len, uint32_t *align_address,
                                 uint32_t page_size);
    int (*host_status)(void *host);
    int (*configure_host_io_mode)(void *host, uint32_t cmd, uint32_t addr_bitlen, uint32_t dummy_bitlen,
                                  uint32_t io_mode);
    void *pad16[5];
    int (*suspend_cmd_conf)(void *host, const void *conf);
} spi_flash_host_driver_t;

typedef struct {
    const spi_flash_host_driver_t *driver;
} spi_flash_host_inst_t;

typedef struct {
    const char *name;
    const flash_chip_op_timeout_t *timeout;
    void *pad2[8];
    int (*get_chip_write_protect)(esp_flash_chip_t *chip, bool *out_write_protect);
    int (*set_chip_write_protect)(esp_flash_chip_t *chip, bool write_protect);
    void *pad12[5];
    int (*write_encrypted)(esp_flash_chip_t *chip, const void *buffer, uint32_t address, uint32_t length);
    int (*page_program)(esp_flash_chip_t *chip, const void *buffer, uint32_t address, uint32_t length);
    uint32_t page_size;
    void *pad20;
    int (*wait_idle)(esp_flash_chip_t *chip, uint32_t timeout_ms);
    void *pad22[3];
    int (*read_reg)(esp_flash_chip_t *chip, uint32_t reg_idx, uint32_t *out_val);
} spi_flash_chip_driver_t;

struct esp_flash_chip_t {
    spi_flash_host_inst_t *host;
    const spi_flash_chip_driver_t *chip_drv;
    const spi_flash_os_func_t *os_func;
    void *os_func_data;
    uint32_t read_mode;
    uint32_t size;
    union {
        uint32_t chip_id;
        struct {
            uint16_t chip_id_lo;
            uint16_t mfg_id;
        };
    };
    uint32_t busy;
};

typedef struct {
    void (*enable)(void);
    void (*disable)(void);
    void (*prepare)(uint32_t addr, const uint32_t *buf, uint32_t len);
    void (*done)(void);
    void (*destroy)(void);
    uint32_t (*check)(uint32_t addr, uint32_t len);
} spi_flash_enc_funcs_t;

#ifdef __cplusplus
}
#endif
