/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -fno-ipa-pure-const */

/*
 * Reed-Solomon check values for an eFuse block: RS(44,32) over GF(2^8) with the polynomial
 * x^8 + x^4 + x^3 + x^2 + 1. The generator polynomial has the roots a^0 to a^11; each of its
 * coefficients has its own multiplier, written out bit by bit.
 */

#include <stdint.h>
#include "rom_ext.h"

#define RS_DATA_LEN     32
#define RS_PARITY_LEN   12

static inline __attribute__((always_inline)) void rs_unpack(uint8_t value, uint8_t *bits)
{
    for (int i = 0; i < 8; i++) {
        bits[i] = value & 1;
        value >>= 1;
    }
}

static inline __attribute__((always_inline)) uint8_t rs_pack(const uint8_t *bits)
{
    uint8_t value = 0;

    for (int i = 0; i < 8; i++) {
        value |= (bits[i] & 1) << i;
    }
    return value;
}

/* Multiply by 0x61, the coefficient of x^0 */
static inline __attribute__((always_inline)) void rs_mul_0(const uint8_t *in, uint8_t *out)
{
    out[0] = in[0] ^ in[2] ^ in[3] ^ in[6];
    out[1] = in[1] ^ in[3] ^ in[4] ^ in[7];
    out[2] = in[3] ^ in[4] ^ in[5] ^ in[6];
    out[3] = in[2] ^ in[3] ^ in[4] ^ in[5] ^ in[7];
    out[4] = in[2] ^ in[4] ^ in[5];
    out[5] = in[0] ^ in[3] ^ in[5] ^ in[6];
    out[6] = in[0] ^ in[1] ^ in[4] ^ in[6] ^ in[7];
    out[7] = in[1] ^ in[2] ^ in[5] ^ in[7];
}

/* Multiply by 0xD5, the coefficient of x^1 */
static inline __attribute__((always_inline)) void rs_mul_1(const uint8_t *in, uint8_t *out)
{
    out[0] = in[0] ^ in[1] ^ in[2] ^ in[4] ^ in[5] ^ in[6];
    out[1] = in[1] ^ in[2] ^ in[3] ^ in[5] ^ in[6] ^ in[7];
    out[2] = in[0] ^ in[1] ^ in[3] ^ in[5] ^ in[7];
    out[3] = in[5];
    out[4] = in[0] ^ in[1] ^ in[2] ^ in[4] ^ in[5];
    out[5] = in[1] ^ in[2] ^ in[3] ^ in[5] ^ in[6];
    out[6] = in[0] ^ in[2] ^ in[3] ^ in[4] ^ in[6] ^ in[7];
    out[7] = in[0] ^ in[1] ^ in[3] ^ in[4] ^ in[5] ^ in[7];
}

/* Multiply by 0x7F, the coefficient of x^2 */
static inline __attribute__((always_inline)) void rs_mul_2(const uint8_t *in, uint8_t *out)
{
    out[0] = in[0] ^ in[2] ^ in[3] ^ in[4] ^ in[5] ^ in[7];
    out[1] = in[0] ^ in[1] ^ in[3] ^ in[4] ^ in[5] ^ in[6];
    out[2] = in[0] ^ in[1] ^ in[3] ^ in[6];
    out[3] = in[0] ^ in[1] ^ in[3] ^ in[5];
    out[4] = in[0] ^ in[1] ^ in[3] ^ in[5] ^ in[6] ^ in[7];
    out[5] = in[0] ^ in[1] ^ in[2] ^ in[4] ^ in[6] ^ in[7];
    out[6] = in[0] ^ in[1] ^ in[2] ^ in[3] ^ in[5] ^ in[7];
    out[7] = in[1] ^ in[2] ^ in[3] ^ in[4] ^ in[6];
}

/* Multiply by 0x5C, the coefficient of x^3 */
static inline __attribute__((always_inline)) void rs_mul_3(const uint8_t *in, uint8_t *out)
{
    out[0] = in[2] ^ in[4] ^ in[5] ^ in[7];
    out[1] = in[3] ^ in[5] ^ in[6];
    out[2] = in[0] ^ in[2] ^ in[5] ^ in[6];
    out[3] = in[0] ^ in[1] ^ in[2] ^ in[3] ^ in[4] ^ in[5] ^ in[6];
    out[4] = in[0] ^ in[1] ^ in[3] ^ in[6];
    out[5] = in[1] ^ in[2] ^ in[4] ^ in[7];
    out[6] = in[0] ^ in[2] ^ in[3] ^ in[5];
    out[7] = in[1] ^ in[3] ^ in[4] ^ in[6];
}

/* Multiply by 0x54, the coefficient of x^4 */
static inline __attribute__((always_inline)) void rs_mul_4(const uint8_t *in, uint8_t *out)
{
    out[0] = in[2] ^ in[4] ^ in[7];
    out[1] = in[3] ^ in[5];
    out[2] = in[0] ^ in[2] ^ in[6] ^ in[7];
    out[3] = in[1] ^ in[2] ^ in[3] ^ in[4];
    out[4] = in[0] ^ in[3] ^ in[5] ^ in[7];
    out[5] = in[1] ^ in[4] ^ in[6];
    out[6] = in[0] ^ in[2] ^ in[5] ^ in[7];
    out[7] = in[1] ^ in[3] ^ in[6];
}

/* Multiply by 0x07, the coefficient of x^5 */
static inline __attribute__((always_inline)) void rs_mul_5(const uint8_t *in, uint8_t *out)
{
    out[0] = in[0] ^ in[6] ^ in[7];
    out[1] = in[0] ^ in[1] ^ in[7];
    out[2] = in[0] ^ in[1] ^ in[2] ^ in[6] ^ in[7];
    out[3] = in[1] ^ in[2] ^ in[3] ^ in[6];
    out[4] = in[2] ^ in[3] ^ in[4] ^ in[6];
    out[5] = in[3] ^ in[4] ^ in[5] ^ in[7];
    out[6] = in[4] ^ in[5] ^ in[6];
    out[7] = in[5] ^ in[6] ^ in[7];
}

/* Multiply by 0x1F, the coefficient of x^6 */
static inline __attribute__((always_inline)) void rs_mul_6(const uint8_t *in, uint8_t *out)
{
    out[0] = in[0] ^ in[4] ^ in[5] ^ in[6] ^ in[7];
    out[1] = in[0] ^ in[1] ^ in[5] ^ in[6] ^ in[7];
    out[2] = in[0] ^ in[1] ^ in[2] ^ in[4] ^ in[5];
    out[3] = in[0] ^ in[1] ^ in[2] ^ in[3] ^ in[4] ^ in[7];
    out[4] = in[0] ^ in[1] ^ in[2] ^ in[3] ^ in[6] ^ in[7];
    out[5] = in[1] ^ in[2] ^ in[3] ^ in[4] ^ in[7];
    out[6] = in[2] ^ in[3] ^ in[4] ^ in[5];
    out[7] = in[3] ^ in[4] ^ in[5] ^ in[6];
}

/* Multiply by 0xDC, the coefficient of x^7 */
static inline __attribute__((always_inline)) void rs_mul_7(const uint8_t *in, uint8_t *out)
{
    out[0] = in[1] ^ in[2] ^ in[4] ^ in[6];
    out[1] = in[2] ^ in[3] ^ in[5] ^ in[7];
    out[2] = in[0] ^ in[1] ^ in[2] ^ in[3];
    out[3] = in[0] ^ in[3] ^ in[6];
    out[4] = in[0] ^ in[2] ^ in[6] ^ in[7];
    out[5] = in[1] ^ in[3] ^ in[7];
    out[6] = in[0] ^ in[2] ^ in[4];
    out[7] = in[0] ^ in[1] ^ in[3] ^ in[5];
}

/* Multiply by 0x76, the coefficient of x^8 */
static inline __attribute__((always_inline)) void rs_mul_8(const uint8_t *in, uint8_t *out)
{
    out[0] = in[2] ^ in[3] ^ in[4] ^ in[7];
    out[1] = in[0] ^ in[3] ^ in[4] ^ in[5];
    out[2] = in[0] ^ in[1] ^ in[2] ^ in[3] ^ in[5] ^ in[6] ^ in[7];
    out[3] = in[1] ^ in[6];
    out[4] = in[0] ^ in[3] ^ in[4];
    out[5] = in[0] ^ in[1] ^ in[4] ^ in[5];
    out[6] = in[0] ^ in[1] ^ in[2] ^ in[5] ^ in[6];
    out[7] = in[1] ^ in[2] ^ in[3] ^ in[6] ^ in[7];
}

/* Multiply by 0x43, the coefficient of x^9 */
static inline __attribute__((always_inline)) void rs_mul_9(const uint8_t *in, uint8_t *out)
{
    out[0] = in[0] ^ in[2] ^ in[6];
    out[1] = in[0] ^ in[1] ^ in[3] ^ in[7];
    out[2] = in[1] ^ in[4] ^ in[6];
    out[3] = in[5] ^ in[6] ^ in[7];
    out[4] = in[2] ^ in[7];
    out[5] = in[3];
    out[6] = in[0] ^ in[4];
    out[7] = in[1] ^ in[5];
}

/* Multiply by 0x77, the coefficient of x^10 */
static inline __attribute__((always_inline)) void rs_mul_10(const uint8_t *in, uint8_t *out)
{
    out[0] = in[0] ^ in[2] ^ in[3] ^ in[4] ^ in[7];
    out[1] = in[0] ^ in[1] ^ in[3] ^ in[4] ^ in[5];
    out[2] = in[0] ^ in[1] ^ in[3] ^ in[5] ^ in[6] ^ in[7];
    out[3] = in[1] ^ in[3] ^ in[6];
    out[4] = in[0] ^ in[3];
    out[5] = in[0] ^ in[1] ^ in[4];
    out[6] = in[0] ^ in[1] ^ in[2] ^ in[5];
    out[7] = in[1] ^ in[2] ^ in[3] ^ in[6];
}

/* Multiply by 0x44, the coefficient of x^11 */
static inline __attribute__((always_inline)) void rs_mul_11(const uint8_t *in, uint8_t *out)
{
    out[0] = in[2] ^ in[7];
    out[1] = in[3];
    out[2] = in[0] ^ in[2] ^ in[4] ^ in[7];
    out[3] = in[1] ^ in[2] ^ in[3] ^ in[5] ^ in[7];
    out[4] = in[3] ^ in[4] ^ in[6] ^ in[7];
    out[5] = in[4] ^ in[5] ^ in[7];
    out[6] = in[0] ^ in[5] ^ in[6];
    out[7] = in[1] ^ in[6] ^ in[7];
}

void ets_efuse_rs_calculate(const void *data, void *rs_values)
{
    const uint8_t *bytes = data;
    uint8_t *out_values = rs_values;
    uint8_t parity[RS_PARITY_LEN] = {0};
    uint8_t product[RS_PARITY_LEN];

    for (int i = 0; i < RS_DATA_LEN; i++) {
        uint8_t feedback = bytes[i] ^ parity[RS_PARITY_LEN - 1];
        uint8_t in[8];
        uint8_t out[8];

        rs_unpack(feedback, out);
        rs_mul_0(out, product);
        product[0] = rs_pack(product);
        rs_unpack(feedback, in);
        rs_mul_1(in, out);
        product[1] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_2(in, out);
        product[2] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_3(in, out);
        product[3] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_4(in, out);
        product[4] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_5(in, out);
        product[5] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_6(in, out);
        product[6] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_7(in, out);
        product[7] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_8(in, out);
        product[8] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_9(in, out);
        product[9] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_10(in, out);
        product[10] = rs_pack(out);
        rs_unpack(feedback, in);
        rs_mul_11(in, out);
        product[11] = rs_pack(out);

        for (int j = RS_PARITY_LEN - 1; j > 0; j--) {
            parity[j] = parity[j - 1] ^ product[j];
        }
        parity[0] = product[0];
    }

    /* The check values are stored highest degree first */
    for (int i = 0; i < RS_PARITY_LEN; i++) {
        out_values[i] = parity[RS_PARITY_LEN - 1];
        for (int j = RS_PARITY_LEN - 1; j > 0; j--) {
            parity[j] = parity[j - 1];
        }
        parity[0] = 0;
    }
}
