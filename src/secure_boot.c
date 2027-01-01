/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore -fno-guess-branch-probability -fno-tree-sink */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "ets_loader.h"
#include "ets_rsa_pss.h"
#include "rom_ext.h"
#include "rom_regs.h"
#include "secure_boot.h"
#include "spiflash.h"

/*
 * The power-glitch checks below are nested functions: the ROM clones named
 * check_condCOUNTER.NNNN reach the caller's locals through the static chain.
 */

/* Set from the version of the block being verified. */
bool s_is_rsa = true;

int ets_secure_boot_read_key_digests(ets_secure_boot_key_digests_t *trusted_keys)
{
    uint32_t block;
    const uint32_t revoke_mask[SECURE_BOOT_NUM_BLOCKS] = {0x200000u, 0x400000u, 0x800000u};
    const uint32_t purpose[SECURE_BOOT_NUM_BLOCKS] = {9u, 10u, 11u};
    bool found = false;
    int i;

    // covered: 0x40003358 check_condCOUNTER.3727 as check_revoked
    __attribute__((noinline)) void check_revoked(void)
    {
        if (REG_READ(EFUSE_RD_REPEAT_DATA1_REG) & revoke_mask[i]) {
            ETS_FAULT_RESET();
        }
    }

    if (trusted_keys == NULL) {
        return 1;
    }
    for (i = 0; i < SECURE_BOOT_NUM_BLOCKS; i++) {
        trusted_keys->key_digests[i] = NULL;
        if (REG_READ(EFUSE_RD_REPEAT_DATA1_REG) & revoke_mask[i]) {
            continue;
        }
        check_revoked();
        check_revoked();
        check_revoked();
        check_revoked();
        check_revoked();
        check_revoked();
        check_revoked();
        if (ets_efuse_find_purpose(purpose[i], &block)) {
            trusted_keys->key_digests[i] = (const void *)ets_efuse_get_read_register_address(block);
            found = found || trusted_keys->key_digests[i] != NULL;
        }
    }
    trusted_keys->allow_key_revoke = false;
    return !found;
}

int secure_boot_verify_block(int index, const ets_secure_boot_sig_block_t *block, const uint8_t *image_digest,
                             const ets_secure_boot_key_digests_t *trusted_keys, uint8_t *verified_digest)
{
    ets_sha_ctx_t ctx;
    uint8_t digest[32];
    int key_index;

    // covered: 0x400032B4 check_condCOUNTER.3698 as check_digest_nonzero
    __attribute__((noinline)) void check_digest_nonzero(void)
    {
        __asm__ volatile("" ::: "memory"); /* read the digest again, as ESP_FAULT_ASSERT() does */
        uint8_t zero[32] = {0};
        if (memcmp(zero, digest, sizeof(zero)) == 0) {
            ETS_FAULT_RESET();
        }
    }

    // covered: 0x400032EA check_condCOUNTER.3703 as check_digest_trusted
    __attribute__((noinline)) void check_digest_trusted(void)
    {
        if (!digest_matches(trusted_keys->key_digests[key_index], digest)) {
            ETS_FAULT_RESET();
        }
    }

    // covered: 0x40003312 check_condCOUNTER.3706 as check_version_rsa
    __attribute__((noinline)) void check_version_rsa(void)
    {
        if (block->version != SIG_BLOCK_VERSION_RSA) {
            ETS_FAULT_RESET();
        }
    }

    // covered: 0x40003334 check_condCOUNTER.3709 as check_version_ecdsa
    __attribute__((noinline)) void check_version_ecdsa(void)
    {
        if (block->version != SIG_BLOCK_VERSION_ECDSA) {
            ETS_FAULT_RESET();
        }
    }

    if (block->magic_byte != SIG_BLOCK_MAGIC) {
        return SB_FAILED;
    }
    uint8_t version = block->version;
    s_is_rsa = (version == SIG_BLOCK_VERSION_RSA);
    if (version != SIG_BLOCK_VERSION_RSA) {
        if (version != SIG_BLOCK_VERSION_ECDSA) {
            return SB_FAILED;
        }
        if ((uint8_t)(block->ecdsa.key.curve_id - 1u) > 1u) {
            return SB_FAILED;
        }
    }

    uint32_t crc = crc32_le(0u, (const uint8_t *)block, CRC_SIGN_BLOCK_LEN);
    if (block->block_crc != crc) {
        volatile uint16_t stored_end = (uint16_t)block->block_crc;
        volatile uint16_t calc_end = (uint16_t)crc;
        ets_printf("Sig block %d invalid: Stored CRC ends 0x%04x calculated ends 0x%04x\n", index, stored_end,
                   calc_end);
        return SB_FAILED;
    }
    if (memcmp(image_digest, block->image_digest, sizeof(block->image_digest)) != 0) {
        ets_printf("Sig block %d invalid: Image digest does not match\n", index);
        return SB_FAILED;
    }

    memset(digest, 0x91, sizeof(digest));
    ets_sha_enable();
    ets_sha_init(&ctx, SHA2_256);
    if (s_is_rsa) {
        ets_sha_update(&ctx, &block->rsa.key, sizeof(block->rsa.key), 0);
    } else {
        ets_sha_update(&ctx, &block->ecdsa.key, sizeof(block->ecdsa.key), 0);
    }
    ets_sha_finish(&ctx, digest);
    ets_sha_disable();

    key_index = -1;
    for (int i = 0; i < SECURE_BOOT_NUM_BLOCKS; i++) {
        if (digest_matches(trusted_keys->key_digests[i], digest)) {
            key_index = i;
            break;
        }
    }
    if (key_index == -1) {
        ets_printf("Sig block %d signed with untrusted key\n", index);
        return SB_FAILED;
    }

    check_digest_nonzero();
    check_digest_nonzero();
    check_digest_nonzero();
    check_digest_nonzero();
    check_digest_nonzero();
    check_digest_nonzero();
    check_digest_nonzero();
    check_digest_trusted();
    check_digest_trusted();
    check_digest_trusted();
    check_digest_trusted();
    check_digest_trusted();
    check_digest_trusted();
    check_digest_trusted();

    if (s_is_rsa) {
        check_version_rsa();
        check_version_rsa();
        check_version_rsa();
        check_version_rsa();
        check_version_rsa();
        check_version_rsa();
        check_version_rsa();
        if (ets_rsa_pss_verify((const ets_rsa_pubkey_t *)block->rsa.key, block->rsa.signature, image_digest, verified_digest)) {
            return SB_SUCCESS;
        }
    } else {
        check_version_ecdsa();
        check_version_ecdsa();
        check_version_ecdsa();
        check_version_ecdsa();
        check_version_ecdsa();
        check_version_ecdsa();
        check_version_ecdsa();
        if (ets_ecdsa_verify(block->ecdsa.key.point, block->ecdsa.signature, block->ecdsa.key.curve_id,
                             image_digest, verified_digest) == 1) {
            return SB_SUCCESS;
        }
    }
    ets_printf("Sig block %d signature verification failed\n", index);

    if (ets_efuse_secure_boot_aggressive_revoke_enabled() && trusted_keys->allow_key_revoke) {
        ets_secure_boot_revoke_public_key_digest(key_index);
        ets_printf("Aggressive revoke enabled. Revoked key block for purpose "
                   "ETS_EFUSE_KEY_PURPOSE_SECURE_BOOT_DIGEST%d\n", key_index);
    }
    return SB_FAILED;
}

/* The ROM keeps the loop index apart from the zero left over by the digest tests. */
__attribute__((optimize("no-if-conversion")))
int ets_secure_boot_verify_signature(const ets_secure_boot_signature_t *sig, const uint8_t *image_digest,
                                     const ets_secure_boot_key_digests_t *trusted_keys, uint8_t *verified_digest)
{
    int res;

    if (sig->block[0].magic_byte != SIG_BLOCK_MAGIC) {
        ets_printf("No signature block magic byte found at signature sector (found 0x%x not 0x%x). "
                   "Image not V2 signed?\n", sig->block[0].magic_byte, SIG_BLOCK_MAGIC);
        return SB_FAILED;
    }
    if (trusted_keys->key_digests[0] == NULL && trusted_keys->key_digests[1] == NULL
            && trusted_keys->key_digests[2] == NULL) {
        ets_printf("No trusted signatures\n");
        return SB_FAILED;
    }
    int i = 0;
    do {
        res = secure_boot_verify_block(i, &sig->block[i], image_digest, trusted_keys, verified_digest);
        if (res == SB_SUCCESS) {
            break;
        }
    } while (++i != SECURE_BOOT_NUM_BLOCKS);
    return res;
}

int ets_secure_boot_verify_bootloader_with_keys(uint8_t *verified_hash,
                                                const ets_secure_boot_key_digests_t *trusted_keys,
                                                bool stage_load)
{
    bool staged = stage_load;
    ets_loader_map_t map = {0u, 0u};
    ets_sha_ctx_t ctx;
    ets_sha_ctx_t block_ctx;
    struct {
        uint8_t image_hash[32];
        uint8_t digest[32];
        esp_segment_header_t segment;
    } buf;
    uint8_t *rtc_hash;
    uint8_t *staging = stage_load ? (uint8_t *)LOADER_STAGING_ADDR : NULL;

    // covered: 0x40003258 check_condCOUNTER.3631 as check_staging
    __attribute__((noinline)) void check_staging(void)
    {
        if (staged) {
            const esp_segment_header_t *seg = &buf.segment;
            if ((uint32_t)staging - LOADER_STAGING_ADDR > LOADER_STAGING_SIZE
                    || seg->data_len + (uint32_t)staging - LOADER_STAGING_ADDR > LOADER_STAGING_SIZE) {
                ETS_FAULT_RESET();
            }
        }
    }

    // covered: 0x40003386 check_condCOUNTER.3644 as check_fast_wake
    __attribute__((noinline)) void check_fast_wake(void)
    {
        if (ets_efuse_secure_boot_fast_wake_enabled() && rtc_is_deep_sleep_reset(0)) {
            const uint8_t *computed = buf.digest;
            const uint8_t *stored = rtc_hash;
            if (memcmp(stored, computed, 32u) == 0
                    && stored == (uint8_t *)RTC_FAST_WAKE_HASH_ADDR && stored != computed) {
                return;
            }
        }
        ETS_FAULT_RESET();
    }

    // covered: 0x40003290 check_condCOUNTER.3652 as check_image_hash
    __attribute__((noinline)) void check_image_hash(void)
    {
        if (memcmp(verified_hash, buf.image_hash, sizeof(buf.image_hash)) != 0) {
            ETS_FAULT_RESET();
        }
    }

    memset(verified_hash, 0xEE, 32u);
    if (stage_load) {
        staging = (uint8_t *)LOADER_STAGING_ADDR;
        explicit_bzero(staging, LOADER_STAGING_SIZE);
    }

    const uint8_t *data = ets_loader_map_range(&map, 0u, ESP_IMAGE_HEADER_LEN, false);
    uint8_t segments = data[1];
    ets_sha_enable();
    ets_sha_init(&ctx, SHA2_256);
    ets_sha_update(&ctx, data, ESP_IMAGE_HEADER_LEN, 0);
    if (staged) {
        memcpy(staging, data, ESP_IMAGE_HEADER_LEN);
        staging += ESP_IMAGE_HEADER_LEN;
    }

    uint32_t offset = ESP_IMAGE_HEADER_LEN;
    while (segments != 0u) {
        memcpy(&buf.segment, ets_loader_map_range(&map, offset, sizeof(buf.segment), false), sizeof(buf.segment));
        if (((buf.segment.load_addr | buf.segment.data_len) & 3u) != 0u || buf.segment.data_len > 0x100000u) {
            ets_printf("Invalid image block, can't verify.\n");
            return SB_FAILED;
        }
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        check_staging();
        data = ets_loader_map_range(&map, offset, buf.segment.data_len + sizeof(buf.segment), false);
        if (staged) {
            memcpy(staging, data, buf.segment.data_len + sizeof(buf.segment));
            ets_sha_update(&ctx, staging, buf.segment.data_len + sizeof(buf.segment), 0);
            staging += buf.segment.data_len + sizeof(buf.segment);
        } else {
            ets_sha_update(&ctx, data, buf.segment.data_len + sizeof(buf.segment), 0);
        }
        segments--;
        offset += buf.segment.data_len + sizeof(buf.segment);
    }

    uint32_t pad = 16u - (offset & 15u);
    data = ets_loader_map_range(&map, offset, 16u, false);
    ets_sha_update(&ctx, data, pad, 1);
    if (staged) {
        memcpy(staging, data, pad);
        staging += pad;
    }
    ets_sha_clone(&block_ctx, &ctx);
    ets_sha_finish(&ctx, buf.image_hash);
    offset += pad;

    data = ets_loader_map_range(&map, offset, sizeof(buf.image_hash), false);
    if (memcmp(buf.image_hash, data, sizeof(buf.image_hash)) != 0) {
        ets_printf("SHA-256 simple hash comparison failed.\n");
        return SB_FAILED;
    }
    if (staged) {
        memcpy(staging, data, sizeof(buf.image_hash));
        staging += sizeof(buf.image_hash);
    }
    ets_sha_update(&block_ctx, data, sizeof(buf.image_hash), 0);
    offset += sizeof(buf.image_hash);

    uint32_t sector_size = rom_spiflash_legacy_data->chip.sector_size;
    if (offset % sector_size != 0u) {
        uint32_t fill = sector_size - offset % sector_size;
        data = ets_loader_map_range(&map, offset, fill, false);
        ets_sha_update(&block_ctx, data, fill, 0);
        offset += fill;
    }
    const void *signature = ets_loader_map_range(&map, offset, SIG_SECTOR_SIZE, false);
    ets_sha_finish(&block_ctx, buf.digest);
    ets_sha_disable();

    rtc_hash = (uint8_t *)RTC_FAST_WAKE_HASH_ADDR;
    if (ets_efuse_secure_boot_fast_wake_enabled() && rtc_is_deep_sleep_reset(0)) {
        if (memcmp(rtc_hash, buf.digest, sizeof(buf.digest)) == 0) {
            for (int i = 0; i < 32; i++) {
                verified_hash[i] = rtc_hash[i] ^ buf.image_hash[i] ^ buf.digest[i];
            }
            check_fast_wake();
            check_fast_wake();
            check_fast_wake();
            check_fast_wake();
            check_fast_wake();
            check_fast_wake();
            check_fast_wake();
            return SB_SUCCESS;
        }
        ets_printf("Fast wake failed.\n");
    }

    int res = ets_secure_boot_verify_signature(signature, buf.digest, trusted_keys, verified_hash);
    if (res != SB_SUCCESS) {
        return res;
    }
    for (int i = 0; i < 32; i++) {
        verified_hash[i] ^= buf.image_hash[i] ^ buf.digest[i];
    }
    check_image_hash();
    check_image_hash();
    check_image_hash();
    check_image_hash();
    check_image_hash();
    check_image_hash();
    check_image_hash();
    if (ets_efuse_secure_boot_fast_wake_enabled()) {
        memcpy(rtc_hash, buf.digest, sizeof(buf.digest));
    }
    return res;
}

int ets_secure_boot_verify_stage_bootloader(uint8_t *verified_hash, bool stage_load)
{
    ets_secure_boot_key_digests_t keys;
    ets_secure_boot_key_digests_t copy[2];

    // covered: 0x40003216 check_condCOUNTER.3608 as check_first_copy
    __attribute__((noinline)) void check_first_copy(void)
    {
        if (memcmp(&keys, &copy[0], sizeof(keys)) != 0) {
            ETS_FAULT_RESET();
        }
    }

    // covered: 0x40003236 check_condCOUNTER.3611 as check_second_copy
    __attribute__((noinline)) void check_second_copy(void)
    {
        if (memcmp(&keys, &copy[1], sizeof(keys)) != 0) {
            ETS_FAULT_RESET();
        }
    }

    explicit_bzero(&keys, sizeof(keys));
    explicit_bzero(copy, sizeof(copy));
    if (ets_secure_boot_read_key_digests(&keys) != 0) {
        return SB_FAILED;
    }
    keys.allow_key_revoke = stage_load;
    ets_secure_boot_read_key_digests(&copy[0]);
    ets_secure_boot_read_key_digests(&copy[1]);
    copy[0].allow_key_revoke = stage_load;
    copy[1].allow_key_revoke = stage_load;

    check_first_copy();
    check_first_copy();
    check_first_copy();
    check_first_copy();
    check_first_copy();
    check_first_copy();
    check_first_copy();

    if (stage_load) {
        ets_printf("Valid secure boot key blocks:");
        if (keys.key_digests[0] != NULL) {
            ets_printf(" 0");
        }
        if (keys.key_digests[1] != NULL) {
            ets_printf(" 1");
        }
        if (keys.key_digests[2] != NULL) {
            ets_printf(" 2");
        }
        ets_printf("\n");
    }

    check_second_copy();
    check_second_copy();
    check_second_copy();
    check_second_copy();
    check_second_copy();
    check_second_copy();
    check_second_copy();

    return ets_secure_boot_verify_bootloader_with_keys(verified_hash, &keys, true);
}

bool digest_matches(const void *a, const void *b)
{
    if (!a) {
        return false;
    }
    uint8_t buf_a[32];
    uint8_t buf_b[32];
    memcpy(buf_a, a, 32u);
    memcpy(buf_b, b, 32u);
    return memcmp(buf_a, buf_b, 32u) == 0;
}

uint32_t ets_get_secure_boot_version(void)
{
    return *(const uint8_t *)G_SECURE_BOOT_VER_ADDR;
}
