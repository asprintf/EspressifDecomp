/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "multi_heap.h"
#include "third_party/heap_tlsf.h"

/* The allocator has macros with the same names as two of the fields */
#undef block_size_min
#undef block_size_max

/* size and align_size are empty in this ROM */
const heap_tlsf_table_t rom_default_heap_tlsf_table = {
    .create = tlsf_create,
    .create_with_pool = tlsf_create_with_pool,
    .get_pool = tlsf_get_pool,
    .add_pool = tlsf_add_pool,
    .remove_pool = tlsf_remove_pool,
    .malloc = tlsf_malloc,
    .memalign = tlsf_memalign,
    .memalign_offs = tlsf_memalign_offs,
    .realloc = tlsf_realloc,
    .free = tlsf_free,
    .block_size = tlsf_block_size,
    .size = NULL,
    .align_size = NULL,
    .block_size_min = tlsf_block_size_min,
    .block_size_max = tlsf_block_size_max,
    .pool_overhead = tlsf_pool_overhead,
    .alloc_overhead = tlsf_alloc_overhead,
    .walk_pool = tlsf_walk_pool,
    .check = tlsf_check,
    .check_pool = tlsf_check_pool,
};

const heap_tlsf_table_t *heap_tlsf_table_ptr = &rom_default_heap_tlsf_table;
