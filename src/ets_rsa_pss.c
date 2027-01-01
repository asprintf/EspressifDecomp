/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdint.h>
#include <string.h>
#include "rom_ext.h"
#include "ets_rsa_pss.h"

void ets_mgf1_sha256(const uint8_t *mgf_seed, uint32_t seed_len, uint32_t mask_len, uint8_t *mask)
{
    uint8_t digest[32];
    uint8_t ctx[216];
    uint32_t out_len = 0u;

    ets_sha_enable();
    uint32_t counter = 0u;
    while (out_len < mask_len) {
        ets_sha_init(ctx, 2u);
        ets_sha_update(ctx, mgf_seed, seed_len, 0);
        ets_sha_update(ctx, &counter, 4u, 0);
        ets_sha_finish(ctx, digest);
        uint32_t chunk = mask_len - out_len;
        uint8_t *dst = out_len + mask;
        if (32u < chunk) {
            chunk = 32u;
        }
        out_len += 32u;
        memcpy(dst, digest, chunk);
        ((uint8_t *)&counter)[3]++;
    }
    ets_sha_disable();
}

/*
 * EMSA-PSS-VERIFY (RFC 8017, 9.1.2) for RSA-3072 with SHA-256 and a 32-byte salt. Writes the recomputed hash, xored with
 * the expected one and the message hash, to out_sig. Returns 1 if the signature is valid, 0 if not.
 */
int ets_emsa_pss_verify(const uint8_t *em, const uint8_t *mhash, uint8_t *out_sig)
{
    int em_bits = 3071;
    int em_len = 384;
    int h_len = 32;
    int db_len = em_len - h_len - 1;
    uint8_t db[db_len];
    uint8_t ctx[216];
    const uint8_t *h = em + 351;

    if (em[383] != 0xBC) {
        goto fail;
    }
    /* The bits above em_bits must be zero */
    if ((em[0] >> (8 - (8 * em_len - em_bits))) != 0) {
        goto fail;
    }
    ets_mgf1_sha256(h, 32, db_len, db);
    for (int i = 0; i < db_len; i++) {
        db[i] ^= em[i];
    }
    db[0] &= 0x7F;
    /* DB is zeros, then a 1, then the salt */
    for (int i = 0; i < db_len - 33; i++) {
        if (db[i] != 0) {
            goto fail;
        }
    }
    if (db[db_len - 33] != 1) {
        goto fail;
    }
    /* M' is 8 zeros, the message hash and the salt, built in place */
    memcpy(&db[40], &db[db_len - 32], 32);
    memset(db, 0, 8);
    memcpy(&db[8], mhash, 32);
    ets_sha_enable();
    ets_sha_init(ctx, 2);
    ets_sha_update(ctx, db, 72, 0);
    ets_sha_finish(ctx, db);
    ets_sha_disable();
    for (int i = 0; i < 32; i++) {
        out_sig[i] = h[i] ^ mhash[i] ^ db[i];
    }
    if (memcmp(h, db, 32) != 0) {
        goto fail;
    }
    return 1;
fail:
    ets_printf("Signature Check Failed\n");
    return 0;
}

int ets_rsa_pss_verify(const ets_rsa_pubkey_t *key, const uint8_t *sig, const uint8_t *digest, uint8_t *out_sig)
{
    uint32_t buf[192];
    memset(&buf[96], 0, 384u);
    memcpy(&buf[96], &key->e, sizeof(key->e));
    ets_bigint_enable();
    if (ets_bigint_modexp((const uint32_t *)sig, &buf[96], key->n, key->m_dash, key->r_inv, 0, 96u) != 0) {
        ets_printf("%s %u \n", "ets_rsa_pss.c", 45);
        for (;;) {
        }
    }
    ets_bigint_wait_finish();
    if (ets_bigint_getz(buf, 96u) != 0) {
        ets_printf("%s %u \n", "ets_rsa_pss.c", 48);
        for (;;) {
        }
    }
    ets_bigint_disable();
    uint8_t *bytes = (uint8_t *)buf;
    for (int i = 0; i < 192; i++) {
        uint8_t t = bytes[383 - i];
        bytes[383 - i] = bytes[i];
        bytes[i] = t;
    }
    return ets_emsa_pss_verify(bytes, digest, out_sig);
}
