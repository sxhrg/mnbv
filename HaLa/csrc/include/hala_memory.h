/**
 * hala_memory.h - Memory management for HaLa
 *
 * Aligned allocation, memory pools, and allocation tracking.
 */
#ifndef HALA_MEMORY_H
#define HALA_MEMORY_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Memory pool (arena allocator) ──────────────────────────────── */
typedef struct hala_pool_block {
    void*                    data;
    size_t                   size;
    size_t                   used;
    struct hala_pool_block*  next;
} hala_pool_block_t;

typedef struct {
    hala_pool_block_t* head;
    size_t             block_size;   /* Default block size */
    size_t             total_alloc;  /* Total bytes allocated */
    size_t             total_used;   /* Total bytes used */
} hala_pool_t;
typedef hala_pool_t hala_arena_t;

/* Pool lifecycle */
HALA_EXPORT hala_pool_t*  hala_pool_create(size_t block_size);
HALA_EXPORT void          hala_pool_destroy(hala_pool_t* pool);
HALA_EXPORT void          hala_pool_reset(hala_pool_t* pool);

/* Pool allocation (64-byte aligned) */
HALA_EXPORT void*         hala_pool_alloc(hala_pool_t* pool, size_t size);

/* Arena compatibility surface */
HALA_EXPORT hala_arena_t* hala_arena_create(size_t block_size);
HALA_EXPORT void          hala_arena_destroy(hala_arena_t* arena);
HALA_EXPORT void          hala_arena_reset(hala_arena_t* arena);
HALA_EXPORT void*         hala_arena_alloc(hala_arena_t* arena, size_t size);

/* ── Global aligned allocation ──────────────────────────────────── */
HALA_EXPORT void*         hala_alloc(size_t size);
HALA_EXPORT void*         hala_calloc(size_t count, size_t elem_size);
HALA_EXPORT void*         hala_realloc(void* ptr, size_t size);
HALA_EXPORT void          hala_free(void* ptr);

/* ── Allocation stats ───────────────────────────────────────────── */
typedef struct {
    int64_t alloc_count;
    int64_t free_count;
    int64_t bytes_allocated; /* Current live bytes tracked by hala_alloc/hala_free */
    int64_t peak_bytes;
} hala_mem_stats_t;

HALA_EXPORT hala_mem_stats_t hala_mem_get_stats(void);
HALA_EXPORT void             hala_mem_reset_stats(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MEMORY_H */
