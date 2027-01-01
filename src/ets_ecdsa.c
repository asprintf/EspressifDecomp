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
#include "rom_regs.h"
#include "secure_boot.h"

/* The power-glitch check is a nested function, which the ROM names check_condCOUNTER.3875. */
int ets_ecdsa_verify(const uint8_t *point, const uint8_t *sig, uint32_t curve_id, const uint8_t *digest,
                     uint8_t *verified_digest)
{
    int result = 0;
    uint32_t words = 8u;
    uint32_t len = 32u;
    uint8_t reversed[32];

    // covered: 0x4000141E check_condCOUNTER.3875 as check_result
    __attribute__((noinline)) void check_result(void)
    {
        if (result != 1) {
            ETS_FAULT_RESET();
        }
    }

    words = (curve_id == ECDSA_CURVE_P256) ? 8u : 6u;
    len = (curve_id == ECDSA_CURVE_P256) ? 32u : 24u;
    REG_SET_BIT(PCR_ECDSA_CONF_REG, 1u);
    REG_SET_BIT(PCR_ECDSA_CONF_REG, 2u);
    REG_CLR_BIT(PCR_ECDSA_CONF_REG, 2u);
    while ((REG_READ(PCR_ECDSA_CONF_REG) & 4u) == 0u) {
    }
    while (REG_READ(ECDSA_STATE_REG) & 3u) {
    }
    REG_CLR_BIT(ECDSA_CONF_REG, 1u);
    REG_WRITE(ECDSA_CONF_REG, (REG_READ(ECDSA_CONF_REG) & ~2u) | (curve_id == ECDSA_CURVE_P256 ? 2u : 0u));
    REG_SET_BIT(ECDSA_CONF_REG, 8u);
    REG_SET_BIT(ECDSA_START_REG, 1u);
    while ((REG_READ(ECDSA_STATE_REG) & 3u) != 1u) {
    }

    for (uint32_t i = 0; i < len; i++) {
        reversed[i] = digest[len - 1u - i];
    }
    memcpy((void *)ECDSA_Z_MEM, reversed, len);
    copy_to_hardware((volatile uint32_t *)ECDSA_R_MEM, sig, words);
    copy_to_hardware((volatile uint32_t *)ECDSA_S_MEM, sig + len, words);
    copy_to_hardware((volatile uint32_t *)ECDSA_QAX_MEM, point, words);
    copy_to_hardware((volatile uint32_t *)ECDSA_QAY_MEM, point + len, words);
    REG_SET_BIT(ECDSA_START_REG, 2u);
    while (REG_READ(ECDSA_STATE_REG) & 3u) {
    }
    int ok = REG_READ(ECDSA_RESULT_REG) & 1u;
    result = ok;
    REG_SET_BIT(PCR_ECDSA_CONF_REG, 2u);
    REG_CLR_BIT(PCR_ECDSA_CONF_REG, 1u);

    if (ok) {
        check_result();
        check_result();
        check_result();
        check_result();
        check_result();
        check_result();
        check_result();
        memcpy(verified_digest, digest, 32u);
        ok = result;
    } else {
        ets_printf("Signature Check Failed\n");
    }
    return ok;
}
