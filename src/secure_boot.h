/*
 * SPDX-FileCopyrightText: 2022-2023 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Partly based on ESP-IDF: components/esp_rom/esp32h2/include/esp32h2/rom/secure_boot.h */

/* Secure Boot V2 layout, as in esp32h2/rom/secure_boot.h. */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ets_sha.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SECURE_BOOT_NUM_BLOCKS  3
#define SIG_BLOCK_MAGIC         0xE7u
#define SIG_BLOCK_VERSION_RSA   2u
#define SIG_BLOCK_VERSION_ECDSA 3u
#define CRC_SIGN_BLOCK_LEN      1196u
#define ECDSA_CURVE_P256        2u
#define SIG_SECTOR_SIZE         4096u
#define ESP_IMAGE_HEADER_LEN    24u
/* Digest kept in RTC memory to skip verification on a deep-sleep wake. */
#define RTC_FAST_WAKE_HASH_ADDR 0x50003FE0u

#define SB_SUCCESS 0x3A5A5AA5
#define SB_FAILED  0x7533885E

typedef struct {
    uint8_t magic_byte;
    uint8_t version;
    uint8_t reserved1;
    uint8_t reserved2;
    uint8_t image_digest[32];
    union {
        struct {
            uint8_t key[776];
            uint8_t signature[384];
        } rsa;
        struct {
            struct {
                uint8_t curve_id;
                uint8_t point[64];
            } key;
            uint8_t signature[64];
            uint8_t padding[1031];
        } ecdsa;
    };
    uint32_t block_crc;
    uint8_t padding[16];
} ets_secure_boot_sig_block_t;

typedef struct {
    ets_secure_boot_sig_block_t block[SECURE_BOOT_NUM_BLOCKS];
} ets_secure_boot_signature_t;

typedef struct {
    uint32_t load_addr;
    uint32_t data_len;
} esp_segment_header_t;

typedef struct {
    const void *key_digests[SECURE_BOOT_NUM_BLOCKS];
    bool allow_key_revoke;
} ets_secure_boot_key_digests_t;

int ets_secure_boot_read_key_digests(ets_secure_boot_key_digests_t *trusted_keys);
int ets_secure_boot_revoke_public_key_digest(int index);
int secure_boot_verify_block(int index, const ets_secure_boot_sig_block_t *block, const uint8_t *image_digest,
                             const ets_secure_boot_key_digests_t *trusted_keys, uint8_t *verified_digest);
int ets_secure_boot_verify_signature(const ets_secure_boot_signature_t *sig, const uint8_t *image_digest,
                                     const ets_secure_boot_key_digests_t *trusted_keys, uint8_t *verified_digest);
int ets_secure_boot_verify_bootloader_with_keys(uint8_t *verified_hash,
                                                const ets_secure_boot_key_digests_t *trusted_keys,
                                                bool stage_load);
int ets_secure_boot_verify_stage_bootloader(uint8_t *verified_hash, bool stage_load);
int ets_ecdsa_verify(const uint8_t *point, const uint8_t *sig, uint32_t curve_id, const uint8_t *digest,
                     uint8_t *verified_digest);

#ifdef __cplusplus
}
#endif
