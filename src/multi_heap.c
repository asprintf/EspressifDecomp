/*
 * SPDX-FileCopyrightText: 2015-2021 Espressif Systems (Shanghai) CO LTD
 * SPDX-FileContributor: 2026 EspressifDecomp contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* CFLAGS: -Os -msave-restore */
/* Follows ESP-IDF v4.4 components/heap/multi_heap.c. The ROM reaches TLSF through a function table. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "multi_heap.h"
#include "rom_ext.h"

#define SL_INDEX_COUNT  32

typedef struct block_header_t {
    struct block_header_t *prev_phys_block;
    size_t size;
} block_header_t;

typedef struct multi_heap_info {
    void *lock;
    size_t free_bytes;
    size_t minimum_free_bytes;
    size_t pool_size;
    void *heap_data;
} heap_t;

static inline bool is_free(const block_header_t *block)
{
    return (block->size & 0x01) != 0;
}

static inline size_t block_data_size(const block_header_t *block)
{
    return block->size & ~0x03;
}

static inline void *block_to_ptr(const block_header_t *block)
{
    return (uint8_t *)block + 8;
}

/* Check a block is valid for this heap. Used to verify parameters. */
__attribute__((noinline))
static void assert_valid_block(const heap_t *heap, const block_header_t *block)
{
    void *pool = heap_tlsf_table_ptr->get_pool(heap->heap_data);
    void *ptr = block_to_ptr(block);

    if (!(ptr >= pool && ptr < pool + heap->pool_size)) {
        ets_printf("CORRUPT HEAP: multi_heap.c:%d detected at 0x%08x\n", 61, (unsigned)(uintptr_t)ptr);
        abort();
    }
}

void *multi_heap_get_block_address_impl(multi_heap_block_handle_t block)
{
    return block_to_ptr(block);
}

size_t multi_heap_get_allocated_size_impl(multi_heap_handle_t heap, void *p)
{
    return heap_tlsf_table_ptr->block_size(p);
}

multi_heap_handle_t multi_heap_register_impl(void *start_ptr, size_t size)
{
    if (!start_ptr) {
        __assert_func("multi_heap.c", 77, "multi_heap_register_impl", "start_ptr");
    }
    if (size < tlsf_size() + heap_tlsf_table_ptr->block_size_min() + sizeof(heap_t)) {
        return NULL;
    }

    heap_t *result = (heap_t *)start_ptr;
    size -= sizeof(heap_t);

    result->heap_data = heap_tlsf_table_ptr->create_with_pool(start_ptr + sizeof(heap_t), size);
    if (!result->heap_data) {
        return NULL;
    }

    result->lock = NULL;
    result->free_bytes = size - tlsf_size();
    result->pool_size = size;
    result->minimum_free_bytes = result->free_bytes;
    return result;
}

void multi_heap_set_lock(multi_heap_handle_t heap, void *lock)
{
    heap->lock = lock;
}

void multi_heap_os_funcs_init(const multi_heap_os_funcs_t *funcs)
{
    s_multi_heap_os_funcs = funcs;
}

void multi_heap_internal_lock(multi_heap_handle_t heap)
{
    if (s_multi_heap_os_funcs && s_multi_heap_os_funcs->lock) {
        s_multi_heap_os_funcs->lock(heap->lock);
    }
}

void multi_heap_internal_unlock(multi_heap_handle_t heap)
{
    if (s_multi_heap_os_funcs && s_multi_heap_os_funcs->unlock) {
        s_multi_heap_os_funcs->unlock(heap->lock);
    }
}

multi_heap_block_handle_t multi_heap_get_first_block(multi_heap_handle_t heap)
{
    if (!heap) {
        __assert_func("multi_heap.c", 124, "multi_heap_get_first_block", "heap != NULL");
    }
    void *pool = heap_tlsf_table_ptr->get_pool(heap->heap_data);
    return (multi_heap_block_handle_t)(pool - 4);
}

multi_heap_block_handle_t multi_heap_get_next_block(multi_heap_handle_t heap, multi_heap_block_handle_t block)
{
    if (!heap) {
        __assert_func("multi_heap.c", 133, "multi_heap_get_next_block", "heap != NULL");
    }
    assert_valid_block(heap, block);
    block_header_t *next = (block_header_t *)((uint8_t *)((uintptr_t)block_to_ptr(block) + block_data_size(block) - 4));

    if (block_data_size(next) == 0) {
        return NULL;
    } else {
        return next;
    }
}

bool multi_heap_is_free(multi_heap_block_handle_t block)
{
    return is_free(block);
}

void *multi_heap_malloc_impl(multi_heap_handle_t heap, size_t size)
{
    if (size == 0 || heap == NULL) {
        return NULL;
    }

    multi_heap_internal_lock(heap);
    void *result = heap_tlsf_table_ptr->malloc(heap->heap_data, size);
    if (result) {
        heap->free_bytes -= heap_tlsf_table_ptr->block_size(result);
        heap->free_bytes -= heap_tlsf_table_ptr->alloc_overhead();
        if (heap->free_bytes < heap->minimum_free_bytes) {
            heap->minimum_free_bytes = heap->free_bytes;
        }
    }
    multi_heap_internal_unlock(heap);

    return result;
}

void multi_heap_free_impl(multi_heap_handle_t heap, void *p)
{
    if (heap == NULL || p == NULL) {
        return;
    }

    assert_valid_block(heap, p - 8);

    multi_heap_internal_lock(heap);
    heap->free_bytes += heap_tlsf_table_ptr->block_size(p);
    heap->free_bytes += heap_tlsf_table_ptr->alloc_overhead();
    heap_tlsf_table_ptr->free(heap->heap_data, p);
    multi_heap_internal_unlock(heap);
}

void *multi_heap_realloc_impl(multi_heap_handle_t heap, void *p, size_t size)
{
    if (!heap) {
        __assert_func("multi_heap.c", 187, "multi_heap_realloc_impl", "heap != NULL");
    }

    if (p == NULL) {
        return multi_heap_malloc_impl(heap, size);
    }

    assert_valid_block(heap, p - 8);

    multi_heap_internal_lock(heap);
    size_t previous_block_size = heap_tlsf_table_ptr->block_size(p);
    void *result = heap_tlsf_table_ptr->realloc(heap->heap_data, p, size);
    if (result) {
        heap->free_bytes += previous_block_size;
        heap->free_bytes -= heap_tlsf_table_ptr->block_size(result);
        if (heap->free_bytes < heap->minimum_free_bytes) {
            heap->minimum_free_bytes = heap->free_bytes;
        }
    }
    multi_heap_internal_unlock(heap);

    return result;
}

void *multi_heap_aligned_alloc_impl_offs(multi_heap_handle_t heap, size_t size, size_t alignment, size_t offset)
{
    if (heap == NULL) {
        return NULL;
    }

    if (!size) {
        return NULL;
    }

    /* Alignment must be a power of two. */
    if (((alignment & (alignment - 1)) != 0) || (!alignment)) {
        return NULL;
    }

    multi_heap_internal_lock(heap);
    void *result = heap_tlsf_table_ptr->memalign_offs(heap->heap_data, alignment, size, offset);
    if (result) {
        heap->free_bytes -= heap_tlsf_table_ptr->block_size(result);
        heap->free_bytes -= heap_tlsf_table_ptr->alloc_overhead();
        if (heap->free_bytes < heap->minimum_free_bytes) {
            heap->minimum_free_bytes = heap->free_bytes;
        }
    }
    multi_heap_internal_unlock(heap);

    return result;
}

void *multi_heap_aligned_alloc_impl(multi_heap_handle_t heap, size_t size, size_t alignment)
{
    return multi_heap_aligned_alloc_impl_offs(heap, size, alignment, 0);
}

bool multi_heap_check(multi_heap_handle_t heap, bool print_errors)
{
    (void)print_errors;
    bool valid = true;
    if (!heap) {
        __assert_func("multi_heap.c", 255, "multi_heap_check", "heap != NULL");
    }

    multi_heap_internal_lock(heap);
    if (heap_tlsf_table_ptr->check(heap->heap_data)) {
        valid = false;
    }

    if (heap_tlsf_table_ptr->check_pool(heap_tlsf_table_ptr->get_pool(heap->heap_data))) {
        valid = false;
    }
    multi_heap_internal_unlock(heap);
    return valid;
}

__attribute__((noinline))
static void multi_heap_dump_tlsf(void *ptr, size_t size, int used, void *user)
{
    (void)user;
    ets_printf("Block %p data, size: %d bytes, Free: %s \n", ptr, size, used ? "No" : "Yes");
}

void multi_heap_dump(multi_heap_handle_t heap)
{
    if (!heap) {
        __assert_func("multi_heap.c", 278, "multi_heap_dump", "heap != NULL");
    }

    multi_heap_internal_lock(heap);
    ets_printf("Showing data for heap: %p \n", heap);
    heap_tlsf_table_ptr->walk_pool(heap_tlsf_table_ptr->get_pool(heap->heap_data), multi_heap_dump_tlsf, NULL);
    multi_heap_internal_unlock(heap);
}

size_t multi_heap_free_size_impl(multi_heap_handle_t heap)
{
    if (heap == NULL) {
        return 0;
    }

    return heap->free_bytes;
}

size_t multi_heap_minimum_free_size_impl(multi_heap_handle_t heap)
{
    if (heap == NULL) {
        return 0;
    }

    return heap->minimum_free_bytes;
}

static void multi_heap_get_info_tlsf(void *ptr, size_t size, int used, void *user)
{
    multi_heap_info_t *info = user;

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

void multi_heap_get_info_impl(multi_heap_handle_t heap, multi_heap_info_t *info)
{
    uint32_t sl_interval;

    memset(info, 0, sizeof(multi_heap_info_t));

    if (heap == NULL) {
        return;
    }

    multi_heap_internal_lock(heap);
    heap_tlsf_table_ptr->walk_pool(heap_tlsf_table_ptr->get_pool(heap->heap_data), multi_heap_get_info_tlsf, info);
    size_t overhead = info->allocated_blocks * heap_tlsf_table_ptr->alloc_overhead();
    info->total_allocated_bytes = (heap->pool_size - tlsf_size()) - heap->free_bytes - overhead;
    info->minimum_free_bytes = heap->minimum_free_bytes;
    info->total_free_bytes = heap->free_bytes;
    if (info->largest_free_block) {
        sl_interval = (1 << (31 - __builtin_clz(info->largest_free_block))) / SL_INDEX_COUNT;
        info->largest_free_block = info->largest_free_block & ~(sl_interval - 1);
    }
    multi_heap_internal_unlock(heap);
}
