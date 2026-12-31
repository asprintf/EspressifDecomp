/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* SPI memory controller registers, the part the flash HAL uses (from ESP-IDF's spi_mem_struct.h) */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef union {
    struct {
        uint32_t usr_command_value: 16;
        uint32_t reserved16: 12;
        uint32_t usr_command_bitlen: 4;
    };
    uint32_t val;
} spi_mem_user2_reg_t;

typedef volatile struct {
    union {
        struct {
            uint32_t mst_st: 4;
            uint32_t st: 4;
            uint32_t reserved8: 9;
            uint32_t flash_pe: 1;
            uint32_t usr: 1;
            uint32_t flash_hpm: 1;
            uint32_t flash_res: 1;
            uint32_t flash_dp: 1;
            uint32_t flash_ce: 1;
            uint32_t flash_be: 1;
            uint32_t flash_se: 1;
            uint32_t flash_pp: 1;
            uint32_t flash_wrsr: 1;
            uint32_t flash_rdsr: 1;
            uint32_t flash_rdid: 1;
            uint32_t flash_wrdi: 1;
            uint32_t flash_wren: 1;
            uint32_t flash_read: 1;
        };
        uint32_t val;
    } cmd;
    uint32_t addr;
    union {
        struct {
            uint32_t reserved0: 3;
            uint32_t fdummy_out: 1;
            uint32_t reserved4: 3;
            uint32_t fcmd_dual: 1;
            uint32_t fcmd_quad: 1;
            uint32_t reserved9: 1;
            uint32_t fcs_crc_en: 1;
            uint32_t tx_crc_en: 1;
            uint32_t reserved12: 1;
            uint32_t fastrd_mode: 1;
            uint32_t fread_dual: 1;
            uint32_t resandres: 1;
            uint32_t reserved16: 2;
            uint32_t q_pol: 1;
            uint32_t d_pol: 1;
            uint32_t fread_quad: 1;
            uint32_t wp: 1;
            uint32_t wrsr_2b: 1;
            uint32_t fread_dio: 1;
            uint32_t fread_qio: 1;
            uint32_t reserved25: 7;
        };
        uint32_t val;
    } ctrl;
    uint32_t ctrl1;
    uint32_t ctrl2;
    uint32_t clock;
    union {
        struct {
            uint32_t reserved0: 27;
            uint32_t usr_mosi: 1;
            uint32_t usr_miso: 1;
            uint32_t usr_dummy: 1;
            uint32_t usr_addr: 1;
            uint32_t usr_command: 1;
        };
        uint32_t val;
    } user;
    union {
        struct {
            uint32_t usr_dummy_cyclelen: 6;
            uint32_t reserved6: 20;
            uint32_t usr_addr_bitlen: 6;
        };
        uint32_t val;
    } user1;
    spi_mem_user2_reg_t user2;
    union {
        struct {
            uint32_t usr_mosi_bit_len: 10;
            uint32_t reserved10: 22;
        };
        uint32_t val;
    } mosi_dlen;
    union {
        struct {
            uint32_t usr_miso_bit_len: 10;
            uint32_t reserved10: 22;
        };
        uint32_t val;
    } miso_dlen;
    uint32_t reserved_2c[11];
    uint32_t data_buf[16];
    union {
        struct {
            uint32_t waiti_en: 1;
            uint32_t waiti_dummy: 1;
            uint32_t waiti_addr_en: 1;
            uint32_t waiti_addr_cyclelen: 2;
            uint32_t reserved5: 4;
            uint32_t waiti_cmd_2b: 1;
            uint32_t waiti_dummy_cyclelen: 6;
            uint32_t waiti_cmd: 16;
        };
        uint32_t val;
    } flash_waiti_ctrl;
    union {
        struct {
            uint32_t flash_per: 1;
            uint32_t flash_pes: 1;
            uint32_t flash_per_wait_en: 1;
            uint32_t flash_pes_wait_en: 1;
            uint32_t pes_per_en: 1;
            uint32_t flash_pes_en: 1;
            uint32_t pesr_end_msk: 16;
            uint32_t frd_sus_2b: 1;
            uint32_t per_end_en: 1;
            uint32_t pes_end_en: 1;
            uint32_t sus_timeout_cnt: 7;
        };
        uint32_t val;
    } flash_sus_ctrl;
    union {
        struct {
            uint32_t flash_pes_command: 16;
            uint32_t wait_pesr_command: 16;
        };
        uint32_t val;
    } flash_sus_cmd;
    union {
        struct {
            uint32_t flash_sus: 1;
            uint32_t wait_pesr_cmd_2b: 1;
            uint32_t flash_hpm_dly_128: 1;
            uint32_t flash_res_dly_128: 1;
            uint32_t flash_dp_dly_128: 1;
            uint32_t flash_per_dly_128: 1;
            uint32_t flash_pes_dly_128: 1;
            uint32_t spi0_lock_en: 1;
            uint32_t reserved8: 7;
            uint32_t flash_pesr_cmd_2b: 1;
            uint32_t flash_per_command: 16;
        };
        uint32_t val;
    } sus_status;
} spi_mem_dev_t;

#ifdef __cplusplus
}
#endif
