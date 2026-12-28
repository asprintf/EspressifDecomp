/*
 * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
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
    size_t pool_size;
    void *heap_data;
} heap_t;

typedef struct {
    void (*lock)(void *lock);
    void (*unlock)(void *lock);
} multi_heap_os_funcs_t;

typedef void (*tlsf_walker_t)(void *ptr, size_t size, int used, void *user);

typedef struct {
    void *(*create)(void *mem, size_t bytes);
    void *(*create_with_pool)(void *mem, size_t bytes);
    void *(*get_pool)(void *tlsf);
    void *(*add_pool)(void *tlsf, void *mem, size_t bytes);
    void (*remove_pool)(void *tlsf, void *pool);
    void *(*malloc)(void *tlsf, size_t size);
    void *(*memalign)(void *tlsf, size_t align, size_t size);
    void *(*memalign_offs)(void *tlsf, size_t align, size_t size, size_t offset);
    void *(*realloc)(void *tlsf, void *ptr, size_t size);
    void (*free)(void *tlsf, void *ptr);
    size_t (*get_allocated_size)(void *ptr);
    void *(*pad[5])(void);
    size_t (*alloc_overhead)(void);
    void (*walk_pool)(void *pool, tlsf_walker_t walker, void *user);
    int (*check)(void *tlsf);
    int (*check_pool)(void *pool);
} heap_impl_table_t;

typedef struct {
    size_t total_free_bytes;
    size_t total_allocated_bytes;
    size_t largest_free_block;
    size_t minimum_free_bytes;
    size_t allocated_blocks;
    size_t free_blocks;
    size_t total_blocks;
} multi_heap_info_t;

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
        uint32_t next_off = block->size & ~(size_t)3u;
        block = (block_header_t *)((uint8_t *)ptr + next_off - 4u);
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

void multi_heap_get_info_tlsf(void *ptr, size_t size, int used, void *user)
{
    (void)ptr;
    multi_heap_info_t *info = (multi_heap_info_t *)user;
    if (used) {
        info->allocated_blocks++;
    } else {
        info->free_blocks++;
        if (size > info->largest_free_block) {
            info->largest_free_block = size;
        }
    }
    info->total_blocks++;
}

void multi_heap_dump_tlsf(void *ptr, size_t size, int used, void *user)
{
    (void)user;
    ets_printf("Block %p data, size: %d bytes, Free: %s \n", ptr, (int)size, used ? "No" : "Yes");
}

static void assert_valid_block(const heap_t *heap, const block_header_t *block)
{
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    void *pool = tbl->get_pool(heap->heap_data);
    uint8_t *addr = (uint8_t *)block + 8u;
    if (addr < (uint8_t *)pool || addr >= (uint8_t *)pool + heap->pool_size) {
        ets_printf("CORRUPT HEAP: multi_heap.c:%d detected at 0x%08x\n", 61, (unsigned)(uintptr_t)block);
        abort();
    }
}

heap_t *multi_heap_register_impl(void *start_ptr, size_t size)
{
    if (!start_ptr) {
        __assert_func("multi_heap.c", 77, "multi_heap_register_impl", "start_ptr");
    }
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    size_t min_size = tlsf_size() + tbl->alloc_overhead() + sizeof(heap_t);
    if (size < min_size) {
        return NULL;
    }
    heap_t *heap = (heap_t *)start_ptr;
    size_t pool_size = size - sizeof(heap_t);
    heap->heap_data = tbl->create_with_pool((uint8_t *)start_ptr + sizeof(heap_t), pool_size);
    if (!heap->heap_data) {
        return NULL;
    }
    heap->lock = NULL;
    size_t free_bytes = pool_size - tlsf_size();
    heap->free_bytes = free_bytes;
    heap->pool_size = pool_size;
    heap->minimum_free_bytes = free_bytes;
    return heap;
}

block_header_t *multi_heap_get_first_block(const heap_t *heap)
{
    if (!heap) {
        __assert_func("multi_heap.c", 124, "multi_heap_get_first_block", "heap != NULL");
    }
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    return (block_header_t *)((uint8_t *)tbl->get_pool(heap->heap_data) - 4u);
}

block_header_t *multi_heap_get_next_block(const heap_t *heap, const block_header_t *block)
{
    if (!heap) {
        __assert_func("multi_heap.c", 133, "multi_heap_get_next_block", "heap != NULL");
    }
    assert_valid_block(heap, block);
    block_header_t *next = (block_header_t *)((uint8_t *)block + (block->size & ~3u) + 4u);
    if ((next->size & ~3u) == 0u) {
        return NULL;
    }
    return next;
}

void *multi_heap_malloc_impl(heap_t *heap, size_t size)
{
    if (!size || !heap) {
        return NULL;
    }
    multi_heap_internal_lock(heap);
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    void *result = tbl->malloc(heap->heap_data, size);
    if (result) {
        heap->free_bytes -= tbl->get_allocated_size(result);
        heap->free_bytes -= tbl->alloc_overhead();
        if (heap->free_bytes < heap->minimum_free_bytes) {
            heap->minimum_free_bytes = heap->free_bytes;
        }
    }
    multi_heap_internal_unlock(heap);
    return result;
}

void multi_heap_free_impl(heap_t *heap, void *p)
{
    if (!heap || !p) {
        return;
    }
    assert_valid_block(heap, (const block_header_t *)((const uint8_t *)p - 8u));
    multi_heap_internal_lock(heap);
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    heap->free_bytes += tbl->get_allocated_size(p);
    heap->free_bytes += tbl->alloc_overhead();
    tbl->free(heap->heap_data, p);
    multi_heap_internal_unlock(heap);
}

void *multi_heap_realloc_impl(heap_t *heap, void *p, size_t size)
{
    if (!heap) {
        __assert_func("multi_heap.c", 187, "multi_heap_realloc_impl", "heap != NULL");
    }
    if (!p) {
        return multi_heap_malloc_impl(heap, size);
    }
    assert_valid_block(heap, (const block_header_t *)((const uint8_t *)p - 8u));
    multi_heap_internal_lock(heap);
    const heap_impl_table_t *const volatile *tbl_p = (const heap_impl_table_t *const volatile *)G_HEAP_IMPL_TABLE_ADDR;
    size_t old_size = (*tbl_p)->get_allocated_size(p);
    void *result = (*tbl_p)->realloc(heap->heap_data, p, size);
    if (result) {
        heap->free_bytes += old_size;
        heap->free_bytes -= (*tbl_p)->get_allocated_size(result);
        if (heap->free_bytes < heap->minimum_free_bytes) {
            heap->minimum_free_bytes = heap->free_bytes;
        }
    }
    multi_heap_internal_unlock(heap);
    return result;
}

void *multi_heap_aligned_alloc_impl_offs(void *heap_ptr, size_t alignment, size_t size, size_t offset)
{
    heap_t *heap = (heap_t *)heap_ptr;
    if (!heap || !size || (alignment & (alignment - 1u)) != 0u || alignment == 0u) {
        return NULL;
    }
    multi_heap_internal_lock(heap);
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    void *result = tbl->memalign_offs(heap->heap_data, alignment, size, offset);
    if (result) {
        heap->free_bytes -= tbl->get_allocated_size(result);
        heap->free_bytes -= tbl->alloc_overhead();
        if (heap->free_bytes < heap->minimum_free_bytes) {
            heap->minimum_free_bytes = heap->free_bytes;
        }
    }
    multi_heap_internal_unlock(heap);
    return result;
}

bool multi_heap_check(heap_t *heap, bool print_errors)
{
    (void)print_errors;
    if (!heap) {
        __assert_func("multi_heap.c", 255, "multi_heap_check", "heap != NULL");
    }
    multi_heap_internal_lock(heap);
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    int r1 = tbl->check(heap->heap_data);
    int r2 = tbl->check_pool(tbl->get_pool(heap->heap_data));
    multi_heap_internal_unlock(heap);
    return (r1 | r2) == 0;
}

void multi_heap_dump(heap_t *heap)
{
    if (!heap) {
        __assert_func("multi_heap.c", 278, "multi_heap_dump", "heap != NULL");
    }
    multi_heap_internal_lock(heap);
    ets_printf("Showing data for heap: %p \n", heap);
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    tbl->walk_pool(tbl->get_pool(heap->heap_data), multi_heap_dump_tlsf, NULL);
    multi_heap_internal_unlock(heap);
}

void multi_heap_get_info_impl(heap_t *heap, multi_heap_info_t *info)
{
    memset(info, 0, sizeof(*info));
    if (!heap) {
        return;
    }
    multi_heap_internal_lock(heap);
    const heap_impl_table_t *tbl = *(const heap_impl_table_t *volatile *)G_HEAP_IMPL_TABLE_ADDR;
    tbl->walk_pool(tbl->get_pool(heap->heap_data), multi_heap_get_info_tlsf, info);
    size_t overhead = info->allocated_blocks * tbl->alloc_overhead();
    info->total_allocated_bytes = heap->pool_size - heap->free_bytes - tlsf_size() - overhead;
    info->minimum_free_bytes = heap->minimum_free_bytes;
    info->total_free_bytes = heap->free_bytes;
    if (info->largest_free_block != 0u) {
        uint32_t msb = 31u - (uint32_t)__builtin_clz(info->largest_free_block);
        uint32_t step = (1u << msb) / 32u;
        info->largest_free_block &= -(int32_t)step;
    }
    multi_heap_internal_unlock(heap);
}

void *tlsf_create_with_pool(void *mem, size_t bytes)
{
    void *tlsf = tlsf_create(mem);
    tlsf_add_pool(tlsf, (uint8_t *)mem + tlsf_size(), bytes - tlsf_size());
    return tlsf;
}
