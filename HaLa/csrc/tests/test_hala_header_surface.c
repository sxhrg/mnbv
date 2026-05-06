#define HALA_BUILDING
#include "hala.h"

#include <stdio.h>
#include <string.h>

#ifndef HALA_MULTIPRECISION_H
#error "hala.h must expose the Topic 03 multiprecision surface"
#endif

static void header_surface_count_task(void* arg) {
    int* counter = (int*)arg;
    if (counter != NULL) {
        *counter += 1;
    }
}

int main(void) {
    hala_mem_stats_t before;
    hala_mem_stats_t after_arena;
    hala_mem_stats_t after_pool;
    const hala_abi_info_t* abi_info = NULL;
    hala_lease_mgr_t* lease_mgr = NULL;
    hala_page_pool_config_t page_pool_config;
    hala_frag_stats_t stats;
    hala_pool_t* arena = NULL;
    HalaThreadPool* thread_pool = NULL;
    hala_mp_dd_t mp_one = { 1.0, 0.0 };
    hala_mp_precision_t mp_prec = HALA_MP_PREC_DD;
    hala_mp_switch_trace_t mp_trace;
    hala_mp_promote_card_t mp_card;
    hala_mp_trusted_result_t mp_result;
    hala_mp_session_t mp_session;
    int counter = 0;

    /* Compile-time proof that the umbrella header exposes Topic 03 function APIs. */
    (void)sizeof(&hala_mp_dd_atan);
    (void)sizeof(&hala_mp_dd_gamma);
    (void)sizeof(&hala_mp_dd_erf);

    memset(&mp_trace, 0, sizeof(mp_trace));
    memset(&mp_card, 0, sizeof(mp_card));
    memset(&mp_result, 0, sizeof(mp_result));
    memset(&mp_session, 0, sizeof(mp_session));

    hala_runtime_init();
    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    if (before.bytes_allocated != 0) {
        fprintf(stderr, "memory stats not reset\n");
        return 1;
    }

    abi_info = hala_abi_info();
    if (abi_info == NULL ||
        abi_info->magic != HALA_HANDLE_MAGIC ||
        hala_abi_check_compat(abi_info) != HALA_OK) {
        fprintf(stderr, "runtime ABI info surface is not coherent\n");
        return 1;
    }
    if (strcmp(hala_handle_type_name(HALA_HANDLE_PLUGIN), "plugin") != 0) {
        fprintf(stderr, "handle type naming surface drifted\n");
        return 1;
    }
    page_pool_config = hala_page_pool_config_default();
    if (page_pool_config.page_size == 0 || page_pool_config.max_pages == 0) {
        fprintf(stderr, "page pool default config is not wired through umbrella header\n");
        return 1;
    }
    if (mp_prec != HALA_MP_PREC_DD ||
        mp_one.hi != 1.0 ||
        mp_one.lo != 0.0 ||
        mp_trace.current_prec != 0 ||
        mp_card.max_prec != 0 ||
        mp_result.computed_at != 0 ||
        mp_session.active_prec != 0) {
        fprintf(stderr, "multiprecision umbrella/header surface is not coherent\n");
        return 1;
    }

    arena = hala_arena_create(4096);
    if (arena == NULL) {
        fprintf(stderr, "hala_arena_create failed\n");
        return 1;
    }
    hala_arena_destroy(arena);
    after_arena = hala_mem_get_stats();
    if (after_arena.bytes_allocated != 0 || after_arena.alloc_count <= before.alloc_count) {
        fprintf(stderr, "arena lifecycle did not flow through shared memory stats\n");
        return 1;
    }

    thread_pool = hala_thread_pool_create(2);
    if (thread_pool == NULL) {
        fprintf(stderr, "hala_thread_pool_create failed\n");
        return 1;
    }
    if (hala_thread_pool_submit(thread_pool, header_surface_count_task, &counter) != 0 ||
        hala_thread_pool_submit(thread_pool, header_surface_count_task, &counter) != 0) {
        fprintf(stderr, "hala_thread_pool_submit failed\n");
        hala_thread_pool_destroy(thread_pool);
        return 1;
    }
    hala_thread_pool_wait(thread_pool);
    hala_thread_pool_destroy(thread_pool);
    if (counter != 2) {
        fprintf(stderr, "thread pool task execution mismatch\n");
        return 1;
    }

    after_pool = hala_mem_get_stats();
    if (after_pool.bytes_allocated != 0 || after_pool.alloc_count <= after_arena.alloc_count) {
        fprintf(stderr, "thread pool lifecycle did not flow through shared memory stats\n");
        return 1;
    }

    lease_mgr = hala_global_lease_manager();
    if (lease_mgr == NULL) {
        fprintf(stderr, "global lease manager not initialized through runtime\n");
        return 1;
    }
    memset(&stats, 0, sizeof(stats));
    hala_mempool_capture_global_stats(&stats);
    if (stats.global_alloc_count < 0 ||
        stats.global_free_count < 0 ||
        stats.fragmentation_ratio < 0.0 ||
        stats.fragmentation_ratio > 1.0) {
        fprintf(stderr, "global mempool snapshot produced invalid metrics\n");
        return 1;
    }

    hala_runtime_shutdown();
    return 0;
}
