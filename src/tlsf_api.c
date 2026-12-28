/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "rom_ext.h"

#define G_TLSF_POISON_FILL_ADDR   0x4084FF90u
#define G_TLSF_POISON_CHECK_ADDR  0x4084FF8Cu
#define G_MULTI_HEAP_OS_ADDR      0x4084FF94u
#define G_HEAP_IMPL_TABLE_ADDR    0x4084FFD8u

typedef struct block_header_t {
    struct block_header_t *prev_phys_block;
    size_t size;
    struct block_header_t *next_free;
    struct block_header_t *prev_free;
} block_header_t;

typedef struct {
    block_header_t block_null;
    uint32_t fl_bitmap;
    uint32_t sl_bitmap[13];
    block_header_t *blocks[13][32];
} control_t;

typedef struct {
    void *lock;
    size_t free_bytes;
    size_t minimum_free_bytes;
} heap_t;

typedef struct {
    void (*lock)(void *lock);
    void (*unlock)(void *lock);
} multi_heap_os_funcs_t;

typedef struct {
    uint8_t pad[40];
    size_t (*get_allocated_size)(void *ptr);
} heap_impl_table_t;

typedef void (*tlsf_walker_t)(void *ptr, size_t size, int used, void *user);

void default_walker(void *ptr, size_t size, int used, void *user)
{
    (void)ptr;
    (void)size;
    (void)used;
    (void)user;
}

size_t tlsf_block_size_min(void)
{
    return 12u;
}

size_t tlsf_block_size_max(void)
{
    return 0x80000u;
}

size_t tlsf_pool_overhead(void)
{
    return 8u;
}

size_t tlsf_alloc_overhead(void)
{
    return 4u;
}

size_t tlsf_align_size(void)
{
    return 4u;
}

size_t tlsf_size(void)
{
    return sizeof(control_t);
}

void *tlsf_get_pool(void *tlsf)
{
    return (uint8_t *)tlsf + sizeof(control_t);
}

void tlsf_poison_fill_pfunc_set(void *pfunc)
{
    *(void *volatile *)G_TLSF_POISON_FILL_ADDR = pfunc;
}

void tlsf_poison_check_pfunc_set(void *pfunc)
{
    *(void *volatile *)G_TLSF_POISON_CHECK_ADDR = pfunc;
}

size_t tlsf_block_size(void *ptr)
{
    if (!ptr) {
        return 0u;
    }
    const block_header_t *block = (const block_header_t *)((const uint8_t *)ptr - 8u);
    return block->size & ~(size_t)3u;
}

void tlsf_walk_pool(void *pool, tlsf_walker_t walker, void *user)
{
    if (!walker) {
        walker = default_walker;
    }
    block_header_t *block = (block_header_t *)((uint8_t *)pool - 4u);
    while (block && (block->size & ~(size_t)3u) != 0u) {
        void *ptr = (uint8_t *)block + 8u;
        walker(ptr, block->size & ~(size_t)3u, !(block->size & 1u), user);
        block = (block_header_t *)((uint8_t *)ptr + (block->size & ~(size_t)3u) - 4u);
    }
}

void *tlsf_create(void *mem)
{
    if (((uintptr_t)mem & 3u) != 0u) {
        return NULL;
    }
    control_t *control = (control_t *)mem;
    control->block_null.next_free = &control->block_null;
    control->block_null.prev_free = &control->block_null;
    control->fl_bitmap = 0u;
    for (uint32_t i = 0; i < 13u; i++) {
        control->sl_bitmap[i] = 0u;
        for (uint32_t j = 0; j < 32u; j++) {
            control->blocks[i][j] = &control->block_null;
        }
    }
    return control;
}

void *tlsf_memalign(void *tlsf, size_t align, size_t bytes)
{
    return tlsf_memalign_offs(tlsf, align, bytes, 0u);
}

void *multi_heap_get_block_address_impl(block_header_t *block)
{
    return (uint8_t *)block + 8u;
}

void multi_heap_set_lock(heap_t *heap, void *lock)
{
    heap->lock = lock;
}

void multi_heap_os_funcs_init(const multi_heap_os_funcs_t *funcs)
{
    *(const multi_heap_os_funcs_t *volatile *)G_MULTI_HEAP_OS_ADDR = funcs;
}

bool multi_heap_is_free(const block_header_t *block)
{
    return (block->size & 1u) != 0u;
}

size_t multi_heap_free_size_impl(const heap_t *heap)
{
    if (!heap) {
        return 0u;
    }
    return heap->free_bytes;
}

size_t multi_heap_minimum_free_size_impl(const heap_t *heap)
{
    if (!heap) {
        return 0u;
    }
    return heap->minimum_free_bytes;
}

void *multi_heap_aligned_alloc_impl(void *heap, size_t alignment, size_t size)
{
    return multi_heap_aligned_alloc_impl_offs(heap, alignment, size, 0u);
}

size_t multi_heap_get_allocated_size_impl(void *heap, void *p)
{
    (void)heap;
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    return tbl->get_allocated_size(p);
}

void multi_heap_internal_lock(heap_t *heap)
{
    const multi_heap_os_funcs_t *funcs = *(const multi_heap_os_funcs_t *volatile *)G_MULTI_HEAP_OS_ADDR;
    if (funcs && funcs->lock) {
        funcs->lock(heap->lock);
    }
}

void multi_heap_internal_unlock(heap_t *heap)
{
    const multi_heap_os_funcs_t *funcs = *(const multi_heap_os_funcs_t *volatile *)G_MULTI_HEAP_OS_ADDR;
    if (funcs && funcs->unlock) {
        funcs->unlock(heap->lock);
    }
}
