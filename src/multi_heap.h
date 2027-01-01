/*
 * SPDX-FileCopyrightText: 2015-2021 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileContributor: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct multi_heap_info *multi_heap_handle_t;
typedef struct block_header_t *multi_heap_block_handle_t;
typedef void (*tlsf_walker_t)(void *ptr, size_t size, int used, void *user);

typedef struct {
    void (*lock)(void *lock);
    void (*unlock)(void *lock);
} multi_heap_os_funcs_t;

/* TLSF entry points, so that an application can patch any of them. */
typedef struct {
    void *(*create)(void *mem);
    void *(*create_with_pool)(void *mem, size_t bytes);
    void *(*get_pool)(void *tlsf);
    void *(*add_pool)(void *tlsf, void *mem, size_t bytes);
    void (*remove_pool)(void *tlsf, void *pool);
    void *(*malloc)(void *tlsf, size_t size);
    void *(*memalign)(void *tlsf, size_t align, size_t size);
    void *(*memalign_offs)(void *tlsf, size_t align, size_t size, size_t offset);
    void *(*realloc)(void *tlsf, void *ptr, size_t size);
    void (*free)(void *tlsf, void *ptr);
    size_t (*block_size)(void *ptr);
    size_t (*size)(void);
    size_t (*align_size)(void);
    size_t (*block_size_min)(void);
    size_t (*block_size_max)(void);
    size_t (*pool_overhead)(void);
    size_t (*alloc_overhead)(void);
    void (*walk_pool)(void *pool, tlsf_walker_t walker, void *user);
    int (*check)(void *tlsf);
    int (*check_pool)(void *pool);
} heap_tlsf_table_t;

typedef struct {
    size_t total_free_bytes;
    size_t total_allocated_bytes;
    size_t largest_free_block;
    size_t minimum_free_bytes;
    size_t allocated_blocks;
    size_t free_blocks;
    size_t total_blocks;
} multi_heap_info_t;

/* Defined by the ROM linker script. */
extern const heap_tlsf_table_t rom_default_heap_tlsf_table;
extern const heap_tlsf_table_t *heap_tlsf_table_ptr;
extern const multi_heap_os_funcs_t *s_multi_heap_os_funcs;
