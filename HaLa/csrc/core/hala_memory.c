/**
 * hala_memory.c - Memory management implementation
 */
#define HALA_BUILDING
#include "hala_memory.h"

#include <limits.h>
#include <string.h>

/* ── Global allocation stats (thread-safe via atomics) ──────────── */
static volatile int64_t g_alloc_count = 0;
static volatile int64_t g_free_count = 0;
static volatile int64_t g_bytes_allocated = 0;
static volatile int64_t g_peak_bytes = 0;

#define HALA_ALLOC_HEADER_BYTES HALA_ALIGNMENT
#define HALA_ALLOC_HEADER_MAGIC UINT64_C(0x48414C414D454D31)

typedef struct hala_alloc_header_block {
    uint64_t magic;
    size_t   requested_size;
    uint8_t  reserved[HALA_ALLOC_HEADER_BYTES - sizeof(uint64_t) - sizeof(size_t)];
} hala_alloc_header_block_t;

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(hala_alloc_header_block_t) == HALA_ALLOC_HEADER_BYTES,
               "allocation header must preserve ABI alignment");
#endif

#ifdef HALA_MSVC
static int64_t hala_atomic_add64(volatile int64_t* ptr, int64_t delta) {
    return _InterlockedExchangeAdd64((volatile __int64*)ptr, (__int64)delta) + delta;
}

static int64_t hala_atomic_inc64(volatile int64_t* ptr) {
    return _InterlockedIncrement64((volatile __int64*)ptr);
}

static int64_t hala_atomic_load64(volatile int64_t* ptr) {
    return _InterlockedCompareExchange64((volatile __int64*)ptr, 0, 0);
}

static void hala_atomic_update_peak(volatile int64_t* peak, int64_t candidate) {
    for (;;) {
        int64_t observed = hala_atomic_load64(peak);
        if (candidate <= observed) {
            return;
        }
        if (_InterlockedCompareExchange64((volatile __int64*)peak,
                                          (__int64)candidate,
                                          (__int64)observed) == (__int64)observed) {
            return;
        }
    }
}
#else
static int64_t hala_atomic_add64(volatile int64_t* ptr, int64_t delta) {
    return __atomic_add_fetch(ptr, delta, __ATOMIC_SEQ_CST);
}

static int64_t hala_atomic_inc64(volatile int64_t* ptr) {
    return __atomic_add_fetch(ptr, 1, __ATOMIC_SEQ_CST);
}

static int64_t hala_atomic_load64(volatile int64_t* ptr) {
    return __atomic_load_n(ptr, __ATOMIC_SEQ_CST);
}

static void hala_atomic_update_peak(volatile int64_t* peak, int64_t candidate) {
    int64_t observed = hala_atomic_load64(peak);
    while (candidate > observed &&
           !__atomic_compare_exchange_n(peak,
                                        &observed,
                                        candidate,
                                        false,
                                        __ATOMIC_SEQ_CST,
                                        __ATOMIC_SEQ_CST)) {
    }
}
#endif

/* ── Aligned allocation ─────────────────────────────────────────── */
void* hala_alloc(size_t size) {
    if (size == 0) {
        size = 1;
    }
    if (size > SIZE_MAX - HALA_ALLOC_HEADER_BYTES) {
        return NULL;
    }

    size_t total_size = size + HALA_ALLOC_HEADER_BYTES;
    hala_alloc_header_block_t* header =
        (hala_alloc_header_block_t*)HALA_ALIGNED_ALLOC(total_size, HALA_ALIGNMENT);
    if (!header) {
        return NULL;
    }

    header->magic = HALA_ALLOC_HEADER_MAGIC;
    header->requested_size = size;

    hala_atomic_inc64(&g_alloc_count);
    {
        int64_t current_bytes = hala_atomic_add64(&g_bytes_allocated, (int64_t)size);
        hala_atomic_update_peak(&g_peak_bytes, current_bytes);
    }

    return (uint8_t*)header + HALA_ALLOC_HEADER_BYTES;
}

void* hala_calloc(size_t count, size_t elem_size) {
    if (count > 0 && elem_size > SIZE_MAX / count) {
        return NULL;
    }
    size_t total = count * elem_size;
    void* ptr = hala_alloc(total);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void* hala_realloc(void* ptr, size_t size) {
    hala_alloc_header_block_t* header;
    size_t copy_size;
    void* grown;

    if (ptr == NULL) {
        return hala_alloc(size);
    }
    if (size == 0) {
        hala_free(ptr);
        return NULL;
    }

    header = (hala_alloc_header_block_t*)((uint8_t*)ptr - HALA_ALLOC_HEADER_BYTES);
    if (header->magic != HALA_ALLOC_HEADER_MAGIC) {
        return NULL;
    }

    copy_size = (header->requested_size < size) ? header->requested_size : size;
    grown = hala_alloc(size);
    if (grown == NULL) {
        return NULL;
    }
    if (copy_size > 0) {
        memcpy(grown, ptr, copy_size);
    }
    hala_free(ptr);
    return grown;
}

void hala_free(void* ptr) {
    if (ptr) {
        hala_alloc_header_block_t* header =
            (hala_alloc_header_block_t*)((uint8_t*)ptr - HALA_ALLOC_HEADER_BYTES);
        if (header->magic != HALA_ALLOC_HEADER_MAGIC) {
            return;
        }

        header->magic = 0;
        hala_atomic_inc64(&g_free_count);
        hala_atomic_add64(&g_bytes_allocated, -((int64_t)header->requested_size));
        HALA_ALIGNED_FREE(header);
    }
}

/* ── Stats ──────────────────────────────────────────────────────── */
hala_mem_stats_t hala_mem_get_stats(void) {
    hala_mem_stats_t s;
    s.alloc_count = hala_atomic_load64(&g_alloc_count);
    s.free_count = hala_atomic_load64(&g_free_count);
    s.bytes_allocated = hala_atomic_load64(&g_bytes_allocated);
    s.peak_bytes = hala_atomic_load64(&g_peak_bytes);
    return s;
}

void hala_mem_reset_stats(void) {
    g_alloc_count = 0;
    g_free_count = 0;
    g_bytes_allocated = 0;
    g_peak_bytes = 0;
}

/* ── Memory pool ────────────────────────────────────────────────── */
#define DEFAULT_POOL_BLOCK_SIZE (1024 * 1024)  /* 1 MB */

hala_pool_t* hala_pool_create(size_t block_size) {
    hala_pool_t* pool = (hala_pool_t*)hala_alloc(sizeof(hala_pool_t));
    if (!pool) return NULL;
    pool->head = NULL;
    pool->block_size = block_size > 0 ? block_size : DEFAULT_POOL_BLOCK_SIZE;
    pool->total_alloc = 0;
    pool->total_used = 0;
    return pool;
}

static hala_pool_block_t* pool_new_block(hala_pool_t* pool, size_t min_size) {
    size_t sz = pool->block_size;
    if (min_size > sz) sz = min_size;

    hala_pool_block_t* blk = (hala_pool_block_t*)hala_alloc(sizeof(hala_pool_block_t));
    if (!blk) return NULL;

    blk->data = hala_alloc(sz);
    if (!blk->data) {
        hala_free(blk);
        return NULL;
    }
    blk->size = sz;
    blk->used = 0;
    blk->next = pool->head;
    pool->head = blk;
    pool->total_alloc += sz;
    return blk;
}

void* hala_pool_alloc(hala_pool_t* pool, size_t size) {
    if (!pool) return NULL;

    size = (size + HALA_ALIGNMENT - 1) & ~((size_t)HALA_ALIGNMENT - 1);

    hala_pool_block_t* blk = pool->head;
    if (!blk || (blk->size - blk->used) < size) {
        blk = pool_new_block(pool, size);
        if (!blk) return NULL;
    }

    void* ptr = (uint8_t*)blk->data + blk->used;
    blk->used += size;
    pool->total_used += size;
    return ptr;
}

void hala_pool_reset(hala_pool_t* pool) {
    if (!pool) return;
    hala_pool_block_t* blk = pool->head;
    while (blk) {
        blk->used = 0;
        blk = blk->next;
    }
    pool->total_used = 0;
}

void hala_pool_destroy(hala_pool_t* pool) {
    if (!pool) return;
    hala_pool_block_t* blk = pool->head;
    while (blk) {
        hala_pool_block_t* next = blk->next;
        hala_free(blk->data);
        hala_free(blk);
        blk = next;
    }
    hala_free(pool);
}

hala_arena_t* hala_arena_create(size_t block_size) {
    return hala_pool_create(block_size);
}

void hala_arena_destroy(hala_arena_t* arena) {
    hala_pool_destroy(arena);
}

void hala_arena_reset(hala_arena_t* arena) {
    hala_pool_reset(arena);
}

void* hala_arena_alloc(hala_arena_t* arena, size_t size) {
    return hala_pool_alloc(arena, size);
}
