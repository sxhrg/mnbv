/**
 * hala_mempool.c - Unified Memory Allocation & Object Pool
 *
 * Document: HaLa-PLAN-02, Topic 03
 */
#define HALA_BUILDING
#include "hala_mempool.h"
#include "hala_container.h"
#include "hala_memory.h"
#include "hala_error_macros.h"

#include <stdio.h>
#include <string.h>

#ifdef HALA_WINDOWS
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#endif

/* ================================================================
 *  1. Page Pool
 * ================================================================ */

#define DEFAULT_PAGE_SIZE (2 * 1024 * 1024)
#define MAX_CACHED_PAGES  256
#define HALA_PAGE_HEADER_BYTES HALA_ALIGNMENT
#define HALA_PAGE_HEADER_MAGIC UINT64_C(0x48414C4150473033)

typedef struct hala_page_node {
    void*                   data;
    struct hala_page_node*  next;
} hala_page_node_t;

typedef struct hala_page_header_block {
    uint64_t magic;
    size_t   allocation_size;
    uintptr_t owner_pool;
    uint32_t flags;
    uint8_t  reserved[HALA_PAGE_HEADER_BYTES - sizeof(uint64_t) - sizeof(size_t) - sizeof(uintptr_t) - sizeof(uint32_t)];
} hala_page_header_block_t;

enum {
    HALA_PAGE_FLAG_VIRTUAL_ALLOC = 1u << 0,
};

struct hala_page_pool {
    hala_page_pool_config_t config;
    hala_page_node_t*       free_list;
    size_t                  free_count;
    size_t                  active_count;
    size_t                  total_pages;
    struct hala_page_pool*  registry_next;
};

static void hala_page_pool_registry_add(hala_page_pool_t* pool);
static void hala_page_pool_registry_remove(hala_page_pool_t* pool);
static void hala_obj_pool_registry_add(struct hala_obj_pool* pool);
static void hala_obj_pool_registry_remove(struct hala_obj_pool* pool);
static void hala_lease_mgr_registry_add(struct hala_lease_mgr* mgr);
static void hala_lease_mgr_registry_remove(struct hala_lease_mgr* mgr);
static void hala_leak_tracker_registry_add(struct hala_leak_tracker* tracker);
static void hala_leak_tracker_registry_remove(struct hala_leak_tracker* tracker);

HALA_EXPORT hala_page_pool_config_t hala_page_pool_config_default(void) {
    hala_page_pool_config_t c;
    c.page_size       = DEFAULT_PAGE_SIZE;
    c.max_pages       = MAX_CACHED_PAGES;
    c.initial_pages   = 0;
    c.use_large_pages = false;
    c.zero_on_alloc   = false;
    return c;
}

static hala_page_header_block_t* hala_page_header_from_payload(void* page) {
    if (!page) {
        return NULL;
    }
    return (hala_page_header_block_t*)((uint8_t*)page - HALA_PAGE_HEADER_BYTES);
}

static void* hala_page_alloc_payload(const hala_page_pool_config_t* config) {
    if (!config || config->page_size > SIZE_MAX - HALA_PAGE_HEADER_BYTES) {
        return NULL;
    }

    size_t total_size = config->page_size + HALA_PAGE_HEADER_BYTES;
    hala_page_header_block_t* header = NULL;
    uint32_t flags = 0;

#ifdef HALA_WINDOWS
    if (config->use_large_pages) {
        SIZE_T large_page_size = GetLargePageMinimum();
        if (large_page_size > 0) {
            SIZE_T alloc_size = (total_size + large_page_size - 1) & ~(large_page_size - 1);
            header = (hala_page_header_block_t*)VirtualAlloc(
                NULL,
                alloc_size,
                MEM_COMMIT | MEM_RESERVE | MEM_LARGE_PAGES,
                PAGE_READWRITE);
            if (header) {
                header->allocation_size = (size_t)alloc_size;
                flags |= HALA_PAGE_FLAG_VIRTUAL_ALLOC;
            }
        }
    }
#endif

    if (!header) {
        header = (hala_page_header_block_t*)HALA_ALIGNED_ALLOC(total_size, HALA_ALIGNMENT);
        if (!header) {
            return NULL;
        }
        header->allocation_size = total_size;
    }

    header->magic = HALA_PAGE_HEADER_MAGIC;
    header->owner_pool = 0;
    header->flags = flags;
    return (uint8_t*)header + HALA_PAGE_HEADER_BYTES;
}

static void hala_page_free_payload(void* page) {
    if (!page) {
        return;
    }

    hala_page_header_block_t* header = hala_page_header_from_payload(page);
    if (header->magic != HALA_PAGE_HEADER_MAGIC) {
        return;
    }

    uint32_t flags = header->flags;
    header->magic = 0;
    header->owner_pool = 0;

#ifdef HALA_WINDOWS
    if ((flags & HALA_PAGE_FLAG_VIRTUAL_ALLOC) != 0u) {
        VirtualFree(header, 0, MEM_RELEASE);
        return;
    }
#endif

    HALA_ALIGNED_FREE(header);
}

HALA_EXPORT hala_page_pool_t* hala_page_pool_create(
    const hala_page_pool_config_t* config)
{
    hala_page_pool_t* pool = (hala_page_pool_t*)hala_calloc(1, sizeof(*pool));
    if (!pool) return NULL;
    pool->config = config ? *config : hala_page_pool_config_default();
    if (pool->config.page_size == 0) pool->config.page_size = DEFAULT_PAGE_SIZE;

    for (size_t i = 0; i < pool->config.initial_pages; i++) {
        void* pg = hala_page_alloc_payload(&pool->config);
        if (!pg) break;
        hala_page_header_from_payload(pg)->owner_pool = (uintptr_t)pool;
        hala_page_node_t* nd = (hala_page_node_t*)hala_alloc(sizeof(*nd));
        if (!nd) { hala_page_free_payload(pg); break; }
        nd->data = pg; nd->next = pool->free_list;
        pool->free_list = nd;
        pool->free_count++;
        pool->total_pages++;
    }
    hala_page_pool_registry_add(pool);
    return pool;
}

HALA_EXPORT void hala_page_pool_destroy(hala_page_pool_t* pool) {
    if (!pool) return;
    hala_page_pool_registry_remove(pool);
    hala_page_node_t* nd = pool->free_list;
    while (nd) {
        hala_page_node_t* nx = nd->next;
        hala_page_free_payload(nd->data);
        hala_free(nd);
        nd = nx;
    }
    if (pool->active_count > 0)
        HALA_LOG_WARN("Page pool destroyed with %zu active pages", pool->active_count);
    hala_free(pool);
}

HALA_EXPORT void* hala_page_pool_acquire(hala_page_pool_t* pool) {
    if (!pool) return NULL;
    if (pool->free_list) {
        hala_page_node_t* nd = pool->free_list;
        pool->free_list = nd->next;
        pool->free_count--;
        pool->active_count++;
        void* d = nd->data;
        hala_free(nd);
        if (pool->config.zero_on_alloc) memset(d, 0, pool->config.page_size);
        return d;
    }
    void* pg = hala_page_alloc_payload(&pool->config);
    if (pg) {
        hala_page_header_from_payload(pg)->owner_pool = (uintptr_t)pool;
        pool->active_count++;
        pool->total_pages++;
        if (pool->config.zero_on_alloc) memset(pg, 0, pool->config.page_size);
    }
    return pg;
}

HALA_EXPORT void hala_page_pool_release(hala_page_pool_t* pool, void* page) {
    if (!pool || !page) return;

    hala_page_header_block_t* header = hala_page_header_from_payload(page);
    if (header->magic != HALA_PAGE_HEADER_MAGIC) {
        HALA_LOG_WARN("Page pool release rejected non-page pointer %p", page);
        return;
    }
    if (header->owner_pool != (uintptr_t)pool) {
        HALA_LOG_WARN("Page pool release rejected foreign page %p (owner=%p, pool=%p)",
                      page,
                      (void*)header->owner_pool,
                      (void*)pool);
        return;
    }
    if (pool->active_count == 0) {
        HALA_LOG_WARN("Page pool release observed with no active pages");
        return;
    }
    pool->active_count--;
    if (pool->config.max_pages == 0 || pool->free_count < pool->config.max_pages) {
        hala_page_node_t* nd = (hala_page_node_t*)hala_alloc(sizeof(*nd));
        if (nd) {
            nd->data = page;
            nd->next = pool->free_list;
            pool->free_list = nd;
            pool->free_count++;
            return;
        }
    }
    hala_page_free_payload(page);
    if (pool->total_pages > 0) {
        pool->total_pages--;
    }
}

HALA_EXPORT size_t hala_page_pool_active_count(const hala_page_pool_t* p) { return p ? p->active_count : 0; }
HALA_EXPORT size_t hala_page_pool_cached_count(const hala_page_pool_t* p) { return p ? p->free_count : 0; }
HALA_EXPORT size_t hala_page_pool_total_bytes(const hala_page_pool_t* p) { return p ? p->total_pages * p->config.page_size : 0; }

/* ================================================================
 *  2. Object Pool (slab allocator)
 * ================================================================ */

#define DEFAULT_SLAB_CAP 256

typedef struct hala_slab {
    void*             data;
    uint8_t*          bitmap;
    size_t            capacity;
    size_t            used;
    struct hala_slab* next;
} hala_slab_t;

struct hala_obj_pool {
    hala_obj_pool_config_t config;
    hala_slab_t*           slabs;
    size_t                 slab_count;
    size_t                 total_active;
    size_t                 total_capacity;
    size_t                 aligned_obj_size;
    struct hala_obj_pool*  registry_next;
};

static bool hala_is_power_of_two(size_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

HALA_EXPORT hala_obj_pool_t* hala_obj_pool_create(const hala_obj_pool_config_t* config) {
    if (!config || config->object_size == 0) return NULL;
    hala_obj_pool_t* p = (hala_obj_pool_t*)hala_calloc(1, sizeof(*p));
    if (!p) return NULL;
    p->config = *config;
    if (p->config.slab_capacity == 0) p->config.slab_capacity = DEFAULT_SLAB_CAP;
    if (p->config.alignment == 0) p->config.alignment = HALA_ALIGNMENT;
    if (!hala_is_power_of_two(p->config.alignment)) {
        hala_free(p);
        return NULL;
    }
    size_t a = p->config.alignment;
    p->aligned_obj_size = (config->object_size + a - 1) & ~(a - 1);
    hala_obj_pool_registry_add(p);
    return p;
}

static hala_slab_t* obj_pool_new_slab(hala_obj_pool_t* pool) {
    if (pool->config.max_slabs > 0 && pool->slab_count >= pool->config.max_slabs) return NULL;
    hala_slab_t* s = (hala_slab_t*)hala_calloc(1, sizeof(*s));
    if (!s) return NULL;
    size_t cap = pool->config.slab_capacity;
    s->data = hala_alloc(pool->aligned_obj_size * cap);
    if (!s->data) { hala_free(s); return NULL; }
    s->bitmap = (uint8_t*)hala_calloc(cap, 1);
    if (!s->bitmap) { hala_free(s->data); hala_free(s); return NULL; }
    memset(s->bitmap, 1, cap);
    s->capacity = cap; s->used = 0;
    s->next = pool->slabs; pool->slabs = s;
    pool->slab_count++; pool->total_capacity += cap;
    return s;
}

HALA_EXPORT void hala_obj_pool_destroy(hala_obj_pool_t* pool) {
    if (!pool) return;
    hala_obj_pool_registry_remove(pool);
    if (pool->total_active > 0)
        HALA_LOG_WARN("Object pool '%s' destroyed with %zu active objects",
                      pool->config.name ? pool->config.name : "?", pool->total_active);
    hala_slab_t* s = pool->slabs;
    while (s) { hala_slab_t* nx = s->next; hala_free(s->bitmap); hala_free(s->data); hala_free(s); s = nx; }
    hala_free(pool);
}

HALA_EXPORT void* hala_obj_pool_alloc(hala_obj_pool_t* pool) {
    if (!pool) return NULL;
    hala_slab_t* s = pool->slabs;
    while (s) {
        if (s->used < s->capacity) {
            for (size_t i = 0; i < s->capacity; i++) {
                if (s->bitmap[i]) {
                    s->bitmap[i] = 0; s->used++; pool->total_active++;
                    void* ptr = (uint8_t*)s->data + i * pool->aligned_obj_size;
                    if (pool->config.zero_on_alloc) memset(ptr, 0, pool->config.object_size);
                    return ptr;
                }
            }
        }
        s = s->next;
    }
    s = obj_pool_new_slab(pool);
    if (!s) return NULL;
    s->bitmap[0] = 0; s->used = 1; pool->total_active++;
    void* ptr = s->data;
    if (pool->config.zero_on_alloc) memset(ptr, 0, pool->config.object_size);
    return ptr;
}

HALA_EXPORT void hala_obj_pool_free(hala_obj_pool_t* pool, void* obj) {
    if (!pool || !obj) return;
    if (pool->total_active == 0) {
        HALA_LOG_WARN("obj_pool_free: pool '%s' has no active objects",
                      pool->config.name ? pool->config.name : "?");
        return;
    }
    hala_slab_t* s = pool->slabs;
    while (s) {
        uint8_t* base = (uint8_t*)s->data;
        uint8_t* end = base + s->capacity * pool->aligned_obj_size;
        if ((uint8_t*)obj >= base && (uint8_t*)obj < end) {
            size_t off = (size_t)((uint8_t*)obj - base);
            size_t idx = off / pool->aligned_obj_size;
            if (off % pool->aligned_obj_size != 0) {
                HALA_LOG_WARN("obj_pool_free: ptr %p is misaligned for pool '%s'",
                              obj, pool->config.name ? pool->config.name : "?");
                return;
            }
            if (s->bitmap[idx]) {
                HALA_LOG_WARN("obj_pool_free: ptr %p already free in pool '%s'",
                              obj, pool->config.name ? pool->config.name : "?");
                return;
            }
            s->bitmap[idx] = 1;
            s->used--;
            pool->total_active--;
            return;
        }
        s = s->next;
    }
    HALA_LOG_WARN("obj_pool_free: ptr %p not in pool '%s'", obj, pool->config.name ? pool->config.name : "?");
}

HALA_EXPORT void hala_obj_pool_reset(hala_obj_pool_t* pool) {
    if (!pool) {
        return;
    }

    hala_slab_t* slab = pool->slabs;
    while (slab) {
        memset(slab->bitmap, 1, slab->capacity);
        slab->used = 0;
        slab = slab->next;
    }
    pool->total_active = 0;
}

HALA_EXPORT size_t hala_obj_pool_active_count(const hala_obj_pool_t* p) { return p ? p->total_active : 0; }
HALA_EXPORT size_t hala_obj_pool_capacity(const hala_obj_pool_t* p) { return p ? p->total_capacity : 0; }
HALA_EXPORT size_t hala_obj_pool_object_size(const hala_obj_pool_t* p) { return p ? p->config.object_size : 0; }
HALA_EXPORT const char* hala_obj_pool_name(const hala_obj_pool_t* p) { return p ? p->config.name : NULL; }

/* ================================================================
 *  3. Device Lease Manager
 * ================================================================ */

#define MAX_LEASES 1024

struct hala_lease_mgr {
    hala_device_lease_t leases[MAX_LEASES];
    size_t              count;
    uint32_t            next_id;
    size_t              total_bytes;
    struct hala_lease_mgr* registry_next;
};

HALA_EXPORT hala_lease_mgr_t* hala_lease_mgr_create(void) {
    hala_lease_mgr_t* m = (hala_lease_mgr_t*)hala_calloc(1, sizeof(*m));
    if (m) {
        m->next_id = 1;
        hala_lease_mgr_registry_add(m);
    }
    return m;
}

HALA_EXPORT void hala_lease_mgr_destroy(hala_lease_mgr_t* mgr) {
    if (!mgr) return;
    hala_lease_mgr_registry_remove(mgr);
    size_t active = 0;
    for (size_t i = 0; i < mgr->count; i++)
        if (mgr->leases[i].is_active) active++;
    if (active > 0)
        HALA_LOG_WARN("Lease manager destroyed with %zu active leases", active);
    hala_free(mgr);
}

HALA_EXPORT hala_device_lease_t hala_lease_acquire(
    hala_lease_mgr_t* mgr, void* ptr, size_t size,
    hala_device_mem_type_t mem_type, int32_t device_id)
{
    hala_device_lease_t lease;
    memset(&lease, 0, sizeof(lease));
    if (!mgr || !ptr) return lease;

    size_t slot = mgr->count;
    for (size_t i = 0; i < mgr->count; i++)
        if (!mgr->leases[i].is_active) { slot = i; break; }
    if (slot >= MAX_LEASES) {
        HALA_LOG_ERROR("Lease manager full (%d max)", MAX_LEASES);
        return lease;
    }

    lease.ptr = ptr;
    lease.size = size;
    lease.mem_type = mem_type;
    lease.device_id = device_id;
    lease.lease_id = mgr->next_id++;
    lease.acquire_time = hala_time_now_us();
    lease.is_active = true;

    mgr->leases[slot] = lease;
    if (slot >= mgr->count) mgr->count = slot + 1;
    mgr->total_bytes += size;
    return lease;
}

HALA_EXPORT void hala_lease_release(hala_lease_mgr_t* mgr, uint32_t lease_id) {
    if (!mgr || lease_id == 0) return;
    for (size_t i = 0; i < mgr->count; i++) {
        if (mgr->leases[i].is_active && mgr->leases[i].lease_id == lease_id) {
            mgr->total_bytes -= mgr->leases[i].size;
            mgr->leases[i].is_active = false;
            return;
        }
    }
    HALA_LOG_WARN("Lease release: id %u not found", lease_id);
}

HALA_EXPORT size_t hala_lease_active_count(const hala_lease_mgr_t* mgr) {
    if (!mgr) return 0;
    size_t c = 0;
    for (size_t i = 0; i < mgr->count; i++)
        if (mgr->leases[i].is_active) c++;
    return c;
}

HALA_EXPORT size_t hala_lease_total_bytes(const hala_lease_mgr_t* mgr) {
    return mgr ? mgr->total_bytes : 0;
}

HALA_EXPORT size_t hala_lease_device_bytes(const hala_lease_mgr_t* mgr, int32_t device_id) {
    if (!mgr) return 0;
    size_t b = 0;
    for (size_t i = 0; i < mgr->count; i++)
        if (mgr->leases[i].is_active && mgr->leases[i].device_id == device_id)
            b += mgr->leases[i].size;
    return b;
}

/* ================================================================
 *  4. Leak Tracker
 * ================================================================ */

#define MAX_LEAK_ENTRIES 8192

struct hala_leak_tracker {
    hala_leak_entry_t entries[MAX_LEAK_ENTRIES];
    size_t            count;
    size_t            total_bytes;
    struct hala_leak_tracker* registry_next;
};

static volatile int32_t g_mempool_registry_lock = 0;
static hala_page_pool_t* g_page_pool_registry = NULL;
static hala_obj_pool_t* g_obj_pool_registry = NULL;
static hala_lease_mgr_t* g_lease_mgr_registry = NULL;
static hala_leak_tracker_t* g_leak_tracker_registry = NULL;

static void hala_registry_lock(void) {
#ifdef HALA_MSVC
    while (_InterlockedCompareExchange((long volatile*)&g_mempool_registry_lock, 1, 0) != 0) {
        YieldProcessor();
    }
#else
    int32_t expected = 0;
    while (!__atomic_compare_exchange_n(&g_mempool_registry_lock,
                                        &expected,
                                        1,
                                        false,
                                        __ATOMIC_SEQ_CST,
                                        __ATOMIC_SEQ_CST)) {
        expected = 0;
    }
#endif
}

static void hala_registry_unlock(void) {
#ifdef HALA_MSVC
    _InterlockedExchange((long volatile*)&g_mempool_registry_lock, 0);
#else
    __atomic_store_n(&g_mempool_registry_lock, 0, __ATOMIC_SEQ_CST);
#endif
}

static void hala_page_pool_registry_add(hala_page_pool_t* pool) {
    if (!pool) {
        return;
    }
    hala_registry_lock();
    pool->registry_next = g_page_pool_registry;
    g_page_pool_registry = pool;
    hala_registry_unlock();
}

static void hala_page_pool_registry_remove(hala_page_pool_t* pool) {
    hala_page_pool_t** cursor = NULL;
    if (!pool) {
        return;
    }
    hala_registry_lock();
    cursor = &g_page_pool_registry;
    while (*cursor) {
        if (*cursor == pool) {
            *cursor = pool->registry_next;
            pool->registry_next = NULL;
            break;
        }
        cursor = &(*cursor)->registry_next;
    }
    hala_registry_unlock();
}

static void hala_obj_pool_registry_add(hala_obj_pool_t* pool) {
    if (!pool) {
        return;
    }
    hala_registry_lock();
    pool->registry_next = g_obj_pool_registry;
    g_obj_pool_registry = pool;
    hala_registry_unlock();
}

static void hala_obj_pool_registry_remove(hala_obj_pool_t* pool) {
    hala_obj_pool_t** cursor = NULL;
    if (!pool) {
        return;
    }
    hala_registry_lock();
    cursor = &g_obj_pool_registry;
    while (*cursor) {
        if (*cursor == pool) {
            *cursor = pool->registry_next;
            pool->registry_next = NULL;
            break;
        }
        cursor = &(*cursor)->registry_next;
    }
    hala_registry_unlock();
}

static void hala_lease_mgr_registry_add(hala_lease_mgr_t* mgr) {
    if (!mgr) {
        return;
    }
    hala_registry_lock();
    mgr->registry_next = g_lease_mgr_registry;
    g_lease_mgr_registry = mgr;
    hala_registry_unlock();
}

static void hala_lease_mgr_registry_remove(hala_lease_mgr_t* mgr) {
    hala_lease_mgr_t** cursor = NULL;
    if (!mgr) {
        return;
    }
    hala_registry_lock();
    cursor = &g_lease_mgr_registry;
    while (*cursor) {
        if (*cursor == mgr) {
            *cursor = mgr->registry_next;
            mgr->registry_next = NULL;
            break;
        }
        cursor = &(*cursor)->registry_next;
    }
    hala_registry_unlock();
}

static void hala_leak_tracker_registry_add(hala_leak_tracker_t* tracker) {
    if (!tracker) {
        return;
    }
    hala_registry_lock();
    tracker->registry_next = g_leak_tracker_registry;
    g_leak_tracker_registry = tracker;
    hala_registry_unlock();
}

static void hala_leak_tracker_registry_remove(hala_leak_tracker_t* tracker) {
    hala_leak_tracker_t** cursor = NULL;
    if (!tracker) {
        return;
    }
    hala_registry_lock();
    cursor = &g_leak_tracker_registry;
    while (*cursor) {
        if (*cursor == tracker) {
            *cursor = tracker->registry_next;
            tracker->registry_next = NULL;
            break;
        }
        cursor = &(*cursor)->registry_next;
    }
    hala_registry_unlock();
}

static void hala_frag_stats_finalize(hala_frag_stats_t* stats) {
    if (!stats) {
        return;
    }

    {
        double waste = 0.0;
        size_t contributors = 0;

        if (stats->page_pool_total_bytes > 0) {
            size_t active_bytes = 0;
            if (stats->page_pool_total_pages > 0) {
                size_t page_size_guess =
                    stats->page_pool_total_bytes / stats->page_pool_total_pages;
                active_bytes = stats->page_pool_active_pages * page_size_guess;
                if (active_bytes > stats->page_pool_total_bytes) {
                    active_bytes = stats->page_pool_total_bytes;
                }
            }
            waste += 1.0 - (double)active_bytes / (double)stats->page_pool_total_bytes;
            contributors++;
        }

        if (stats->obj_pool_total_objects > 0) {
            stats->obj_pool_utilization =
                (double)stats->obj_pool_active_objects / (double)stats->obj_pool_total_objects;
            waste += 1.0 - stats->obj_pool_utilization;
            contributors++;
        }

        if (contributors > 0) {
            stats->fragmentation_ratio = waste / (double)contributors;
        }
        if (stats->fragmentation_ratio > 1.0) stats->fragmentation_ratio = 1.0;
        if (stats->fragmentation_ratio < 0.0) stats->fragmentation_ratio = 0.0;
    }
}

static void hala_frag_stats_capture_global_locked(hala_frag_stats_t* stats) {
    hala_page_pool_t* page_pool = NULL;
    hala_obj_pool_t* obj_pool = NULL;
    hala_lease_mgr_t* lease_mgr = NULL;
    hala_leak_tracker_t* leak_tracker = NULL;
    hala_device_runtime_stats_t device_stats;

    if (!stats) {
        return;
    }
    memset(stats, 0, sizeof(*stats));

    for (page_pool = g_page_pool_registry; page_pool; page_pool = page_pool->registry_next) {
        stats->page_pool_total_pages += page_pool->total_pages;
        stats->page_pool_active_pages += page_pool->active_count;
        stats->page_pool_cached_pages += page_pool->free_count;
        stats->page_pool_total_bytes += hala_page_pool_total_bytes(page_pool);
    }

    for (obj_pool = g_obj_pool_registry; obj_pool; obj_pool = obj_pool->registry_next) {
        stats->obj_pool_count += 1;
        stats->obj_pool_total_objects += obj_pool->total_capacity;
        stats->obj_pool_active_objects += obj_pool->total_active;
        stats->obj_pool_total_bytes += obj_pool->total_capacity * obj_pool->aligned_obj_size;
    }

    for (lease_mgr = g_lease_mgr_registry; lease_mgr; lease_mgr = lease_mgr->registry_next) {
        stats->lease_active_count += hala_lease_active_count(lease_mgr);
        stats->lease_total_bytes += hala_lease_total_bytes(lease_mgr);
    }

    memset(&device_stats, 0, sizeof(device_stats));
    hala_device_runtime_stats_capture(&device_stats);
    stats->device_registered_backend_count = (size_t)device_stats.registered_backend_count;
    stats->device_draining_backend_count = (size_t)device_stats.draining_backend_count;
    stats->device_host_native_buffer_count = (size_t)device_stats.host_native_buffer_count;
    stats->device_host_native_buffer_bytes = (size_t)device_stats.host_native_buffer_bytes;
    stats->device_backend_native_buffer_count = (size_t)device_stats.backend_native_buffer_count;
    stats->device_backend_native_buffer_bytes = (size_t)device_stats.backend_native_buffer_bytes;
    stats->device_staging_fallback_buffer_count = (size_t)device_stats.staging_fallback_buffer_count;
    stats->device_staging_fallback_buffer_bytes = (size_t)device_stats.staging_fallback_buffer_bytes;

    for (leak_tracker = g_leak_tracker_registry; leak_tracker; leak_tracker = leak_tracker->registry_next) {
        stats->leak_count += hala_leak_tracker_leak_count(leak_tracker);
        stats->leak_bytes += hala_leak_tracker_leak_bytes(leak_tracker);
    }

    {
        hala_mem_stats_t ms = hala_mem_get_stats();
        stats->global_alloc_count = ms.alloc_count;
        stats->global_free_count = ms.free_count;
        stats->global_bytes_current = ms.bytes_allocated;
        stats->global_peak_bytes = ms.peak_bytes;
    }

    hala_frag_stats_finalize(stats);
}

HALA_EXPORT hala_leak_tracker_t* hala_leak_tracker_create(void) {
    hala_leak_tracker_t* tracker =
        (hala_leak_tracker_t*)hala_calloc(1, sizeof(hala_leak_tracker_t));
    if (tracker) {
        hala_leak_tracker_registry_add(tracker);
    }
    return tracker;
}

HALA_EXPORT void hala_leak_tracker_destroy(hala_leak_tracker_t* t) {
    if (t) {
        hala_leak_tracker_registry_remove(t);
        hala_free(t);
    }
}

HALA_EXPORT void hala_leak_tracker_record_alloc(
    hala_leak_tracker_t* t, void* ptr, size_t size,
    const char* file, int line, const char* func)
{
    if (!t || !ptr || t->count >= MAX_LEAK_ENTRIES) return;
    hala_leak_entry_t* e = &t->entries[t->count++];
    e->ptr = ptr; e->size = size;
    e->file = file; e->line = line; e->func = func;
    e->timestamp_us = hala_time_now_us();
    e->thread_id = 0;
#ifdef HALA_WINDOWS
    e->thread_id = (uint32_t)GetCurrentThreadId();
#endif
    t->total_bytes += size;
}

HALA_EXPORT void hala_leak_tracker_record_free(hala_leak_tracker_t* t, void* ptr) {
    if (!t || !ptr) return;
    for (size_t i = 0; i < t->count; i++) {
        if (t->entries[i].ptr == ptr) {
            t->total_bytes -= t->entries[i].size;
            if (i < t->count - 1) {
                memmove(&t->entries[i],
                        &t->entries[i + 1],
                        (t->count - i - 1) * sizeof(t->entries[0]));
            }
            t->count--;
            return;
        }
    }
}

HALA_EXPORT size_t hala_leak_tracker_leak_count(const hala_leak_tracker_t* t) {
    return t ? t->count : 0;
}

HALA_EXPORT size_t hala_leak_tracker_leak_bytes(const hala_leak_tracker_t* t) {
    return t ? t->total_bytes : 0;
}

HALA_EXPORT size_t hala_leak_tracker_dump(const hala_leak_tracker_t* t) {
    if (!t || t->count == 0) {
        fprintf(stderr, "[HaLa] No memory leaks detected.\n");
        return 0;
    }
    fprintf(stderr, "[HaLa] %zu memory leaks (%zu bytes):\n", t->count, t->total_bytes);
    for (size_t i = 0; i < t->count; i++) {
        const hala_leak_entry_t* e = &t->entries[i];
        fprintf(stderr, "  [%zu] %p %zu bytes (%s:%d in %s) thread=%u\n",
                i, e->ptr, e->size, e->file ? e->file : "?", e->line,
                e->func ? e->func : "?", e->thread_id);
    }
    return t->count;
}

HALA_EXPORT const hala_leak_entry_t* hala_leak_tracker_get(
    const hala_leak_tracker_t* t, size_t index)
{
    if (!t || index >= t->count) return NULL;
    return &t->entries[index];
}

/* ================================================================
 *  5. Fragmentation Statistics
 * ================================================================ */

HALA_EXPORT void hala_frag_stats_capture(
    hala_frag_stats_t* stats, const hala_page_pool_t* pp,
    const hala_obj_pool_t** ops, size_t opc,
    const hala_lease_mgr_t* lm, const hala_leak_tracker_t* lt)
{
    hala_device_runtime_stats_t device_stats;
    if (!stats) return;
    memset(stats, 0, sizeof(*stats));

    if (pp) {
        stats->page_pool_active_pages = pp->active_count;
        stats->page_pool_cached_pages = pp->free_count;
        stats->page_pool_total_pages = pp->total_pages;
        stats->page_pool_total_bytes = hala_page_pool_total_bytes(pp);
    }
    if (ops && opc > 0) {
        stats->obj_pool_count = opc;
        for (size_t i = 0; i < opc; i++) {
            if (!ops[i]) continue;
            stats->obj_pool_total_objects += hala_obj_pool_capacity(ops[i]);
            stats->obj_pool_active_objects += hala_obj_pool_active_count(ops[i]);
            stats->obj_pool_total_bytes += hala_obj_pool_capacity(ops[i]) * ops[i]->aligned_obj_size;
        }
        if (stats->obj_pool_total_objects > 0)
            stats->obj_pool_utilization = (double)stats->obj_pool_active_objects / stats->obj_pool_total_objects;
    }
    if (lm) {
        stats->lease_active_count = hala_lease_active_count(lm);
        stats->lease_total_bytes = hala_lease_total_bytes(lm);
    }
    memset(&device_stats, 0, sizeof(device_stats));
    hala_device_runtime_stats_capture(&device_stats);
    stats->device_registered_backend_count = (size_t)device_stats.registered_backend_count;
    stats->device_draining_backend_count = (size_t)device_stats.draining_backend_count;
    stats->device_host_native_buffer_count = (size_t)device_stats.host_native_buffer_count;
    stats->device_host_native_buffer_bytes = (size_t)device_stats.host_native_buffer_bytes;
    stats->device_backend_native_buffer_count = (size_t)device_stats.backend_native_buffer_count;
    stats->device_backend_native_buffer_bytes = (size_t)device_stats.backend_native_buffer_bytes;
    stats->device_staging_fallback_buffer_count = (size_t)device_stats.staging_fallback_buffer_count;
    stats->device_staging_fallback_buffer_bytes = (size_t)device_stats.staging_fallback_buffer_bytes;
    if (lt) {
        stats->leak_count = hala_leak_tracker_leak_count(lt);
        stats->leak_bytes = hala_leak_tracker_leak_bytes(lt);
    }

    hala_mem_stats_t ms = hala_mem_get_stats();
    stats->global_alloc_count = ms.alloc_count;
    stats->global_free_count = ms.free_count;
    stats->global_bytes_current = ms.bytes_allocated;
    stats->global_peak_bytes = ms.peak_bytes;

    hala_frag_stats_finalize(stats);
}

HALA_EXPORT int hala_frag_stats_format(const hala_frag_stats_t* s, char* buf, size_t buf_size) {
    if (!s || !buf || buf_size == 0) return 0;
    return snprintf(buf, buf_size,
        "=== HaLa Memory Statistics ===\n"
        "Global:       alloc=%lld free=%lld current=%lld peak=%lld\n"
        "Page pool:    active=%zu cached=%zu total=%zu bytes=%zu\n"
        "Object pools: count=%zu active=%zu/%zu util=%.1f%%\n"
        "Device lease: active=%zu bytes=%zu\n"
        "Device route: host=%zu/%zu backend=%zu/%zu staging=%zu/%zu\n"
        "Backends:     registered=%zu draining=%zu\n"
        "Leaks:        count=%zu bytes=%zu\n"
        "Fragmentation: %.1f%%\n",
        (long long)s->global_alloc_count, (long long)s->global_free_count,
        (long long)s->global_bytes_current, (long long)s->global_peak_bytes,
        s->page_pool_active_pages, s->page_pool_cached_pages,
        s->page_pool_total_pages, s->page_pool_total_bytes,
        s->obj_pool_count, s->obj_pool_active_objects, s->obj_pool_total_objects,
        s->obj_pool_utilization * 100.0,
        s->lease_active_count, s->lease_total_bytes,
        s->device_host_native_buffer_count, s->device_host_native_buffer_bytes,
        s->device_backend_native_buffer_count, s->device_backend_native_buffer_bytes,
        s->device_staging_fallback_buffer_count, s->device_staging_fallback_buffer_bytes,
        s->device_registered_backend_count, s->device_draining_backend_count,
        s->leak_count, s->leak_bytes, s->fragmentation_ratio * 100.0);
}

HALA_EXPORT void hala_frag_stats_fprint(const hala_frag_stats_t* s) {
    if (!s) return;
    char buf[1024];
    hala_frag_stats_format(s, buf, sizeof(buf));
    fputs(buf, stderr);
}

HALA_EXPORT void hala_mempool_capture_global_stats(hala_frag_stats_t* stats) {
    if (!stats) {
        return;
    }
    hala_registry_lock();
    hala_frag_stats_capture_global_locked(stats);
    hala_registry_unlock();
}

/* ================================================================
 *  6. Debug-mode tracked allocation
 * ================================================================ */

#ifdef HALA_MEM_DEBUG
static hala_leak_tracker_t* g_global_leak_tracker = NULL;

HALA_EXPORT hala_leak_tracker_t* hala_global_leak_tracker(void) { return g_global_leak_tracker; }

HALA_EXPORT void* hala_alloc_tracked(size_t size, const char* file, int line, const char* func) {
    void* ptr = hala_alloc(size);
    if (ptr && g_global_leak_tracker)
        hala_leak_tracker_record_alloc(g_global_leak_tracker, ptr, size, file, line, func);
    return ptr;
}

HALA_EXPORT void hala_free_tracked(void* ptr) {
    if (ptr && g_global_leak_tracker)
        hala_leak_tracker_record_free(g_global_leak_tracker, ptr);
    hala_free(ptr);
}
#endif

/* ================================================================
 *  7. Memory Subsystem Lifecycle
 * ================================================================ */

static int g_mempool_initialized = 0;
static hala_lease_mgr_t* g_global_lease_mgr = NULL;

HALA_EXPORT hala_lease_mgr_t* hala_global_lease_manager(void) {
    return g_global_lease_mgr;
}

HALA_EXPORT void hala_mempool_init(void) {
    if (g_mempool_initialized) return;
#ifdef HALA_MEM_DEBUG
    g_global_leak_tracker = hala_leak_tracker_create();
#endif
    g_global_lease_mgr = hala_lease_mgr_create();
    if (!g_global_lease_mgr) {
#ifdef HALA_MEM_DEBUG
        if (g_global_leak_tracker) {
            hala_leak_tracker_destroy(g_global_leak_tracker);
            g_global_leak_tracker = NULL;
        }
#endif
        return;
    }
    g_mempool_initialized = 1;
}

HALA_EXPORT void hala_mempool_shutdown(void) {
    if (!g_mempool_initialized) return;
    if (g_global_lease_mgr && hala_lease_active_count(g_global_lease_mgr) > 0) {
        /* Device-buffer handles may still be released after a runtime
         * shutdown boundary, so keep the global lease manager alive until
         * the outstanding leases drain. */
        return;
    }
#ifdef HALA_MEM_DEBUG
    if (g_global_leak_tracker) {
        size_t leaks = hala_leak_tracker_dump(g_global_leak_tracker);
        if (leaks > 0)
            fprintf(stderr, "[HaLa] WARNING: %zu memory leaks on shutdown!\n", leaks);
        hala_leak_tracker_destroy(g_global_leak_tracker);
        g_global_leak_tracker = NULL;
    }
#endif
    if (g_global_lease_mgr) {
        hala_lease_mgr_destroy(g_global_lease_mgr);
        g_global_lease_mgr = NULL;
    }
    g_mempool_initialized = 0;
}
