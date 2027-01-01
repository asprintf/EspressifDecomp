/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SHA2_256 2u

typedef struct {
    uint8_t state_flag;
    uint8_t cached;
    uint8_t pad[2];
    uint32_t mode;
    uint32_t state[16];
    uint8_t buffer[128];
    uint32_t total[4];
} ets_sha_ctx_t;

void ets_sha_clone(ets_sha_ctx_t *dst, const ets_sha_ctx_t *src);

#ifdef __cplusplus
}
#endif
