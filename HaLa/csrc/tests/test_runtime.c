/**
 * test_runtime.c - Tests for HaLa Unified Runtime & Error Model
 *
 * Validates Topic 01 frozen objects: context, error, cancel token,
 * warning set, crash evidence, diagnostic snapshot.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_runtime.h"
#include "hala_error_macros.h"
#include "hala_memory.h"
#include "hala_mempool.h"
#include "hala_container.h"

#include <stdio.h>
#include <string.h>
#include <assert.h>
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) static void test_##name(void)
#define RUN(name) do { \
    printf("  %-50s", #name); \
    test_##name(); \
    printf(" PASS\n"); \
    tests_passed++; \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf(" FAIL (line %d: %d != %d)\n", __LINE__, (int)(a), (int)(b)); \
        tests_failed++; return; \
    } \
} while(0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        printf(" FAIL (line %d: values equal)\n", __LINE__); \
        tests_failed++; return; \
    } \
} while(0)

#define ASSERT_TRUE(x) do { \
    if (!(x)) { \
        printf(" FAIL (line %d: not true)\n", __LINE__); \
        tests_failed++; return; \
    } \
} while(0)

#define ASSERT_NULL(x) ASSERT_EQ((intptr_t)(x), 0)
#define ASSERT_NOT_NULL(x) ASSERT_NE((intptr_t)(x), 0)

static hala_status_t runtime_mock_backend_allocate(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    (void)device_kind;
    (void)device_id;
    (void)user_data;
    if (!buf) {
        return HALA_ERR_NULL_PTR;
    }
    buf->ptr = hala_alloc(size);
    if (!buf->ptr) {
        return HALA_ERR_ALLOC;
    }
    buf->mem_type = HALA_DEV_MEM_DEVICE;
    buf->flags &= ~(HALA_BFLAG_STAGING | HALA_BFLAG_CPU_FALLBACK | HALA_BFLAG_HOST_VISIBLE);
    return HALA_OK;
}

static void runtime_mock_backend_release(hala_device_buffer_t* buf, void* user_data) {
    (void)user_data;
    if (buf && buf->ptr) {
        hala_free(buf->ptr);
        buf->ptr = NULL;
    }
}

static hala_status_t ensure_runtime_mock_opencl_backend(void) {
    hala_device_backend_ops_t ops;
    if (hala_device_backend_is_registered(HALA_DEVICE_OPENCL)) {
        return HALA_OK;
    }
    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "runtime-mock-opencl";
    ops.allocate = runtime_mock_backend_allocate;
    ops.release = runtime_mock_backend_release;
    return hala_device_backend_register(HALA_DEVICE_OPENCL, &ops, NULL);
}

/* ── Status names ── */
TEST(status_names) {
    ASSERT_TRUE(strcmp(hala_status_name(HALA_OK), "OK") == 0);
    ASSERT_TRUE(strcmp(hala_status_name(HALA_ERR_NULL_PTR), "NULL_PTR") == 0);
    ASSERT_TRUE(strcmp(hala_status_name(HALA_ERR_CANCELLED), "CANCELLED") == 0);
    ASSERT_TRUE(strcmp(hala_status_name(HALA_ERR_DEVICE), "DEVICE") == 0);
}

TEST(domain_names) {
    ASSERT_TRUE(strcmp(hala_domain_name(HALA_DOMAIN_CORE), "core") == 0);
    ASSERT_TRUE(strcmp(hala_domain_name(HALA_DOMAIN_LINALG), "linalg") == 0);
    ASSERT_TRUE(strcmp(hala_domain_name(HALA_DOMAIN_GPU), "gpu") == 0);
    ASSERT_TRUE(strcmp(hala_domain_name(HALA_DOMAIN_QUANTUM), "quantum") == 0);
}

/* ── Error object ── */
TEST(error_create_destroy) {
    hala_error_t* err = hala_error_create(
        HALA_DOMAIN_CORE, HALA_ERR_ALLOC, "out of memory",
        __FILE__, __LINE__, __func__);
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_CORE);
    ASSERT_EQ(err->status, HALA_ERR_ALLOC);
    ASSERT_TRUE(strcmp(err->message, "out of memory") == 0);
    ASSERT_NULL(err->cause);
    ASSERT_EQ(err->chain_depth, 0);
    hala_error_destroy(err);
}

TEST(error_createf) {
    hala_error_t* err = hala_error_createf(
        HALA_DOMAIN_LINALG, HALA_ERR_SINGULAR,
        __FILE__, __LINE__, __func__,
        "matrix %dx%d is singular", 3, 3);
    ASSERT_NOT_NULL(err);
    ASSERT_TRUE(strstr(err->message, "3x3") != NULL);
    hala_error_destroy(err);
}

TEST(error_chain) {
    hala_error_t* inner = hala_error_create(
        HALA_DOMAIN_CORE, HALA_ERR_ALLOC, "alloc failed",
        __FILE__, __LINE__, __func__);
    hala_error_t* outer = hala_error_wrap(
        inner, HALA_DOMAIN_LINALG, HALA_ERR_INTERNAL, "LU decomp failed",
        __FILE__, __LINE__, __func__);
    ASSERT_NOT_NULL(outer);
    ASSERT_NOT_NULL(outer->cause);
    ASSERT_EQ(outer->cause->status, HALA_ERR_ALLOC);
    ASSERT_EQ(outer->chain_depth, 1);

    char buf[1024];
    int len = hala_error_format(outer, buf, sizeof(buf));
    ASSERT_TRUE(len > 0);
    ASSERT_TRUE(strstr(buf, "LU decomp") != NULL);
    ASSERT_TRUE(strstr(buf, "caused by") != NULL);

    hala_error_destroy(outer); /* destroys chain */
}

/* ── Cancel token ── */
TEST(cancel_token_basic) {
    hala_cancel_token_t* tok = hala_cancel_token_create();
    ASSERT_NOT_NULL(tok);
    ASSERT_TRUE(!hala_cancel_token_is_cancelled(tok));
    ASSERT_EQ(hala_cancel_token_check(tok), HALA_OK);

    hala_cancel_token_cancel(tok, "user requested");
    ASSERT_TRUE(hala_cancel_token_is_cancelled(tok));
    ASSERT_EQ(hala_cancel_token_check(tok), HALA_ERR_CANCELLED);

    /* Double cancel is safe */
    hala_cancel_token_cancel(tok, "again");
    ASSERT_TRUE(hala_cancel_token_is_cancelled(tok));

    hala_cancel_token_unref(tok);
}

static int g_cb_fired = 0;
static void cancel_cb(void* ud) {
    (void)ud;
    g_cb_fired = 1;
}

TEST(cancel_token_callback) {
    g_cb_fired = 0;
    hala_cancel_token_t* tok = hala_cancel_token_create();
    hala_cancel_token_on_cancel(tok, cancel_cb, NULL);
    ASSERT_EQ(g_cb_fired, 0);

    hala_cancel_token_cancel(tok, "test");
    ASSERT_EQ(g_cb_fired, 1);

    hala_cancel_token_unref(tok);
}

TEST(cancel_token_refcount) {
    hala_cancel_token_t* tok = hala_cancel_token_create();
    hala_cancel_token_ref(tok);
    hala_cancel_token_unref(tok); /* ref_count = 1, still alive */
    ASSERT_TRUE(!hala_cancel_token_is_cancelled(tok));
    hala_cancel_token_unref(tok); /* ref_count = 0, freed */
}

/* ── Warning set ── */
TEST(warning_set_basic) {
    hala_warning_set_t* ws = hala_warning_set_create();
    ASSERT_NOT_NULL(ws);
    ASSERT_EQ(hala_warning_set_stored_count(ws), 0);

    hala_warning_set_push(ws, HALA_WARN_MEDIUM, HALA_DOMAIN_NUMERIC,
                          1, "loss of precision", __FILE__, __LINE__);
    ASSERT_EQ(hala_warning_set_stored_count(ws), 1);
    ASSERT_EQ(hala_warning_set_total_count(ws), 1);

    const hala_warning_entry_t* e = hala_warning_set_get(ws, 0);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(e->level, HALA_WARN_MEDIUM);
    ASSERT_TRUE(strstr(e->message, "precision") != NULL);

    hala_warning_set_clear(ws);
    ASSERT_EQ(hala_warning_set_stored_count(ws), 0);

    hala_warning_set_destroy(ws);
}

TEST(warning_set_overflow) {
    hala_warning_set_t* ws = hala_warning_set_create();
    /* Push more than capacity */
    for (int i = 0; i < HALA_WARNING_SET_CAPACITY + 10; i++) {
        hala_warning_set_pushf(ws, HALA_WARN_LOW, HALA_DOMAIN_CORE,
                               i, __FILE__, __LINE__, "warn %d", i);
    }
    ASSERT_EQ(hala_warning_set_stored_count(ws), HALA_WARNING_SET_CAPACITY);
    ASSERT_EQ(hala_warning_set_total_count(ws), HALA_WARNING_SET_CAPACITY + 10);
    ASSERT_TRUE(hala_warning_set_overflow_count(ws) > 0);

    hala_warning_set_destroy(ws);
}

TEST(warning_set_filter) {
    hala_warning_set_t* ws = hala_warning_set_create();
    hala_warning_set_set_min_level(ws, HALA_WARN_HIGH);

    hala_warning_set_push(ws, HALA_WARN_LOW, HALA_DOMAIN_CORE,
                          0, "should be filtered", __FILE__, __LINE__);
    ASSERT_EQ(hala_warning_set_stored_count(ws), 0);

    hala_warning_set_push(ws, HALA_WARN_HIGH, HALA_DOMAIN_CORE,
                          0, "should pass", __FILE__, __LINE__);
    ASSERT_EQ(hala_warning_set_stored_count(ws), 1);

    hala_warning_set_destroy(ws);
}

/* ── Context ── */
TEST(context_default) {
    hala_context_t* ctx = hala_context_current();
    ASSERT_NOT_NULL(ctx);
    ASSERT_NOT_NULL(ctx->warnings);
    ASSERT_EQ(ctx->last_status, HALA_OK);
}

TEST(context_push_pop) {
    hala_context_t* outer = hala_context_current();
    hala_context_t* inner = hala_context_create("test-scope");
    ASSERT_NOT_NULL(inner);

    hala_context_push(inner);
    ASSERT_TRUE(hala_context_current() == inner);

    hala_context_t* popped = hala_context_pop();
    ASSERT_TRUE(popped == inner);
    ASSERT_TRUE(hala_context_current() == outer);

    hala_context_destroy(inner);
}

TEST(context_error) {
    hala_context_clear_error();
    ASSERT_EQ(hala_context_get_status(), HALA_OK);
    ASSERT_NULL(hala_context_get_error());

    hala_error_t* err = hala_error_create(
        HALA_DOMAIN_CORE, HALA_ERR_ALLOC, "test error",
        __FILE__, __LINE__, __func__);
    hala_context_set_error(err);
    ASSERT_EQ(hala_context_get_status(), HALA_ERR_ALLOC);
    ASSERT_NOT_NULL(hala_context_get_error());

    hala_context_clear_error();
    ASSERT_EQ(hala_context_get_status(), HALA_OK);
}

TEST(context_cancel_token) {
    hala_cancel_token_t* tok = hala_cancel_token_create();
    hala_context_set_cancel_token(tok);

    hala_context_t* ctx = hala_context_current();
    ASSERT_TRUE(ctx->cancel_token == tok);

    /* Detach */
    hala_context_set_cancel_token(NULL);
    ASSERT_NULL(ctx->cancel_token);

    hala_cancel_token_unref(tok);
}

/* ── Crash evidence ── */
TEST(crash_evidence) {
    hala_crash_evidence_t ev;
    hala_crash_evidence_capture(&ev, "test crash");
    ASSERT_TRUE(ev.thread_id != 0);
    ASSERT_TRUE(ev.timestamp_us > 0);
    ASSERT_TRUE(strstr(ev.trigger_msg, "test crash") != NULL);
    ASSERT_TRUE(ev.stack_depth >= 0);

    char buf[2048];
    int len = hala_crash_evidence_format(&ev, buf, sizeof(buf));
    ASSERT_TRUE(len > 0);
    ASSERT_TRUE(strstr(buf, "Crash Evidence") != NULL);
}

/* ── Diagnostic snapshot ── */
TEST(diagnostic_snapshot) {
    hala_diagnostic_snapshot_t snap;
    hala_diagnostic_snapshot_capture(&snap);
    ASSERT_TRUE(snap.timestamp_us > 0);
    ASSERT_TRUE(snap.active_context_count >= 1);

    char buf[1024];
    int len = hala_diagnostic_snapshot_format(&snap, buf, sizeof(buf));
    ASSERT_TRUE(len > 0);
    ASSERT_TRUE(strstr(buf, "Diagnostic") != NULL);
}

TEST(diagnostic_snapshot_topic03_memory) {
    hala_page_pool_config_t page_config = hala_page_pool_config_default();
    hala_obj_pool_config_t obj_config;
    hala_page_pool_t* page_pool;
    hala_obj_pool_t* obj_pool;
    hala_lease_mgr_t* lease_mgr;
    hala_leak_tracker_t* tracker;
    hala_diagnostic_snapshot_t snap;
    hala_device_lease_t lease;
    void* page;
    void* obj;
    void* leaked;
    char lease_bytes[96];

    page_config.page_size = 4096;
    page_config.max_pages = 1;
    page_pool = hala_page_pool_create(&page_config);
    ASSERT_NOT_NULL(page_pool);

    memset(&obj_config, 0, sizeof(obj_config));
    obj_config.object_size = 32;
    obj_config.alignment = 64;
    obj_config.slab_capacity = 4;
    obj_config.name = "runtime.snapshot.topic03";
    obj_pool = hala_obj_pool_create(&obj_config);
    ASSERT_NOT_NULL(obj_pool);

    lease_mgr = hala_lease_mgr_create();
    tracker = hala_leak_tracker_create();
    ASSERT_NOT_NULL(lease_mgr);
    ASSERT_NOT_NULL(tracker);

    page = hala_page_pool_acquire(page_pool);
    obj = hala_obj_pool_alloc(obj_pool);
    leaked = hala_alloc(48);
    ASSERT_NOT_NULL(page);
    ASSERT_NOT_NULL(obj);
    ASSERT_NOT_NULL(leaked);

    lease = hala_lease_acquire(lease_mgr, lease_bytes, sizeof(lease_bytes), HALA_DEV_MEM_STAGING, 0);
    hala_leak_tracker_record_alloc(tracker, leaked, 48, __FILE__, __LINE__, __func__);

    hala_diagnostic_snapshot_capture(&snap);
    ASSERT_TRUE(snap.mem_page_pool_total_pages >= 1);
    ASSERT_TRUE(snap.mem_page_pool_active_pages >= 1);
    ASSERT_TRUE(snap.mem_obj_pool_count >= 1);
    ASSERT_TRUE(snap.mem_obj_pool_active_objects >= 1);
    ASSERT_TRUE(snap.mem_lease_active_count >= 1);
    ASSERT_TRUE(snap.mem_lease_total_bytes >= (int64_t)sizeof(lease_bytes));
    ASSERT_TRUE(snap.mem_leak_count >= 1);
    ASSERT_TRUE(snap.mem_leak_bytes >= 48);
    ASSERT_TRUE(snap.mem_fragmentation_ratio >= 0.0);
    ASSERT_TRUE(snap.mem_fragmentation_ratio <= 1.0);

    hala_leak_tracker_record_free(tracker, leaked);
    hala_free(leaked);
    hala_lease_release(lease_mgr, lease.lease_id);
    hala_page_pool_release(page_pool, page);
    hala_obj_pool_free(obj_pool, obj);

    hala_leak_tracker_destroy(tracker);
    hala_lease_mgr_destroy(lease_mgr);
    hala_obj_pool_destroy(obj_pool);
    hala_page_pool_destroy(page_pool);
}

TEST(diagnostic_snapshot_and_crash_evidence_track_device_buffers) {
    hala_diagnostic_snapshot_t snap;
    hala_crash_evidence_t ev;
    hala_handle_t cpu_handle = HALA_HANDLE_NULL;
    hala_handle_t native_handle = HALA_HANDLE_NULL;
    hala_handle_t staging_handle = HALA_HANDLE_NULL;
    hala_status_t st;
    char buf[2048];

    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);

    st = ensure_runtime_mock_opencl_backend();
    ASSERT_EQ(st, HALA_OK);

    cpu_handle = hala_device_buffer_new(24, HALA_DEVICE_CPU, -1);
    native_handle = hala_device_buffer_new_with_policy(
        40,
        HALA_DEVICE_OPENCL,
        0,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    staging_handle = hala_device_buffer_new(32, HALA_DEVICE_CUDA, 0);
    ASSERT_TRUE(!hala_handle_is_null(&cpu_handle));
    ASSERT_TRUE(!hala_handle_is_null(&native_handle));
    ASSERT_TRUE(!hala_handle_is_null(&staging_handle));

    hala_diagnostic_snapshot_capture(&snap);
    ASSERT_TRUE(snap.mem_device_registered_backend_count >= 1);
    ASSERT_TRUE(snap.mem_device_draining_backend_count >= 0);
    ASSERT_TRUE(snap.mem_device_host_native_buffer_count >= 1);
    ASSERT_TRUE(snap.mem_device_host_native_buffer_bytes >= 24);
    ASSERT_TRUE(snap.mem_device_backend_native_buffer_count >= 1);
    ASSERT_TRUE(snap.mem_device_backend_native_buffer_bytes >= 40);
    ASSERT_TRUE(snap.mem_device_staging_fallback_buffer_count >= 1);
    ASSERT_TRUE(snap.mem_device_staging_fallback_buffer_bytes >= 32);
    ASSERT_TRUE(hala_diagnostic_snapshot_format(&snap, buf, sizeof(buf)) > 0);
    ASSERT_TRUE(strstr(buf, "Device:") != NULL);

    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    hala_crash_evidence_capture(&ev, "device counters");
    ASSERT_TRUE(ev.mem_device_registered_backend_count >= 0);
    ASSERT_TRUE(ev.mem_device_draining_backend_count >= 1);
    ASSERT_TRUE(ev.mem_device_host_native_buffer_count >= 1);
    ASSERT_TRUE(ev.mem_device_backend_native_buffer_count >= 1);
    ASSERT_TRUE(ev.mem_device_staging_fallback_buffer_count >= 1);
    ASSERT_TRUE(hala_crash_evidence_format(&ev, buf, sizeof(buf)) > 0);
    ASSERT_TRUE(strstr(buf, "Device:") != NULL);

    hala_handle_release(&native_handle);
    hala_handle_release(&staging_handle);
    hala_handle_release(&cpu_handle);
    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);
}

/* ── Error macros ── */
TEST(lifecycle_machine) {
    hala_lifecycle_t lifecycle;
    ASSERT_EQ(hala_lifecycle_init(&lifecycle, "runtime-service"), HALA_OK);
    ASSERT_EQ(lifecycle.state, HALA_LIFECYCLE_CREATED);
    ASSERT_TRUE(strcmp(hala_lifecycle_state_name(HALA_LIFECYCLE_READY), "ready") == 0);
    ASSERT_TRUE(hala_lifecycle_can_transition(HALA_LIFECYCLE_CREATED, HALA_LIFECYCLE_CONFIGURED));
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_CONFIGURED, HALA_OK, "configured"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_READY, HALA_OK, "ready"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_RUNNING, HALA_OK, "running"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_PAUSED, HALA_OK, "paused"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_STOPPED, HALA_OK, "stopped"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_DESTROYED, HALA_OK, "destroyed"), HALA_OK);
    ASSERT_EQ(lifecycle.state, HALA_LIFECYCLE_DESTROYED);
    ASSERT_TRUE(lifecycle.transition_count >= 6u);
    ASSERT_TRUE(strstr(lifecycle.detail, "destroyed") != NULL);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_READY, HALA_OK, "invalid"), HALA_ERR_STATE);
}

TEST(config_sets) {
    hala_config_set_t config;
    hala_config_set_t overlay;
    int64_t threads = 0;
    bool enabled = false;
    const char* path = "test_runtime_config_kv.tmp";
    FILE* fp = NULL;

    hala_config_init(&config);
    hala_config_init(&overlay);
    ASSERT_TRUE(strcmp(hala_config_layer_name(HALA_CONFIG_LAYER_OVERRIDE), "override") == 0);
    ASSERT_EQ(hala_config_set_value(&config, "solver.threads", "4", HALA_CONFIG_LAYER_DEFAULT), HALA_OK);
    ASSERT_EQ(hala_config_set_value(&config, "solver.threads", "8", HALA_CONFIG_LAYER_SESSION), HALA_OK);
    ASSERT_EQ(hala_config_set_value(&config, "solver.enabled", "true", HALA_CONFIG_LAYER_ENV), HALA_OK);
    ASSERT_EQ(hala_config_count(&config), 3);
    ASSERT_TRUE(strcmp(hala_config_get_value(&config, "solver.threads", "0"), "8") == 0);
    ASSERT_EQ(hala_config_get_i64(&config, "solver.threads", 0, &threads), HALA_OK);
    ASSERT_EQ(threads, 8);
    ASSERT_EQ(hala_config_get_bool(&config, "solver.enabled", false, &enabled), HALA_OK);
    ASSERT_TRUE(enabled);

    fp = fopen(path, "w");
    ASSERT_NOT_NULL(fp);
    fprintf(fp, "solver.enabled=off\n");
    fprintf(fp, "solver.retries=12\n");
    fclose(fp);

    ASSERT_EQ(hala_config_load_kv_file(&overlay, path, HALA_CONFIG_LAYER_PROJECT), HALA_OK);
    ASSERT_EQ(hala_config_overlay(&config, &overlay, HALA_CONFIG_LAYER_PROJECT), HALA_OK);
    ASSERT_EQ(hala_config_get_bool(&config, "solver.enabled", true, &enabled), HALA_OK);
    ASSERT_TRUE(!enabled);
    ASSERT_EQ(hala_config_get_i64(&config, "solver.retries", 0, &threads), HALA_OK);
    ASSERT_EQ(threads, 12);

    remove(path);
    hala_config_clear(&overlay);
    hala_config_clear(&config);
}

TEST(object_identity_and_stable_ref) {
    hala_object_id_t first = hala_object_id_generate();
    hala_object_id_t second = hala_object_id_generate();
    hala_object_id_t cleared;
    hala_stable_ref_t ref;
    char object_id_buf[HALA_OBJECT_ID_TEXT_MAX];
    char stable_ref_buf[128];

    ASSERT_TRUE(!hala_object_id_is_nil(&first));
    ASSERT_TRUE(hala_object_id_compare(&first, &second) != 0);
    ASSERT_TRUE(hala_object_id_format(&first, object_id_buf, sizeof(object_id_buf)) > 0);
    ASSERT_TRUE(strlen(object_id_buf) == 32);

    cleared = second;
    hala_object_id_clear(&cleared);
    ASSERT_TRUE(hala_object_id_is_nil(&cleared));

    ASSERT_EQ(hala_stable_ref_init(&ref, "solver", "lane02"), HALA_OK);
    ASSERT_TRUE(strcmp(ref.object_type, "solver") == 0);
    ASSERT_TRUE(strcmp(ref.scope_name, "lane02") == 0);
    ASSERT_EQ(ref.generation, 1u);

    ASSERT_EQ(hala_stable_ref_rebind(&ref, 7u, "lane02b"), HALA_OK);
    ASSERT_EQ(ref.generation, 7u);
    ASSERT_TRUE(strcmp(ref.scope_name, "lane02b") == 0);
    ASSERT_TRUE(hala_stable_ref_format(&ref, stable_ref_buf, sizeof(stable_ref_buf)) > 0);
    ASSERT_TRUE(strstr(stable_ref_buf, "solver/lane02b/") != NULL);
}

TEST(version_contracts) {
    hala_version_tag_t host;
    hala_version_tag_t guest;
    hala_version_tag_t exact;
    hala_version_contract_t contract;
    char version_buf[64];

    ASSERT_EQ(hala_version_tag_init(&host, 1, 2, 3, 4, ""), HALA_OK);
    ASSERT_EQ(hala_version_tag_init(&guest, 1, 1, 9, 4, "beta"), HALA_OK);
    ASSERT_EQ(hala_version_tag_init(&exact, 1, 2, 3, 4, ""), HALA_OK);

    ASSERT_TRUE(hala_version_tag_compare(&host, &guest) > 0);
    ASSERT_EQ(hala_version_tag_compare(&host, &exact), 0);
    ASSERT_EQ(hala_version_check_compat(&host, &guest), HALA_COMPAT_BACKWARD);
    ASSERT_EQ(hala_version_check_compat(&host, &exact), HALA_COMPAT_EXACT);

    ASSERT_TRUE(hala_version_tag_format(&host, version_buf, sizeof(version_buf)) > 0);
    ASSERT_TRUE(strstr(version_buf, "1.2.3+abi4") != NULL);

    ASSERT_EQ(hala_version_contract_build(&guest, &host, "upgrade path", &contract), HALA_OK);
    ASSERT_EQ(contract.compatibility, HALA_COMPAT_BACKWARD);
    ASSERT_EQ(contract.migration, HALA_MIGRATION_OPTIONAL);
    ASSERT_TRUE(strstr(contract.note, "upgrade path") != NULL);
}

TEST(lifecycle_contracts) {
    hala_lifecycle_t lifecycle;

    ASSERT_EQ(hala_lifecycle_init(&lifecycle, "runtime"), HALA_OK);
    ASSERT_EQ(lifecycle.state, HALA_LIFECYCLE_CREATED);
    ASSERT_TRUE(strcmp(hala_lifecycle_state_name(HALA_LIFECYCLE_READY), "ready") == 0);
    ASSERT_TRUE(hala_lifecycle_can_transition(HALA_LIFECYCLE_CREATED, HALA_LIFECYCLE_CONFIGURED));
    ASSERT_TRUE(!hala_lifecycle_can_transition(HALA_LIFECYCLE_RUNNING, HALA_LIFECYCLE_CREATED));

    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_CONFIGURED, HALA_OK, "configured"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_READY, HALA_OK, "ready"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_RUNNING, HALA_OK, "started"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_PAUSED, HALA_OK, "paused"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_STOPPED, HALA_OK, "stopped"), HALA_OK);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_DESTROYED, HALA_OK, "shutdown"), HALA_OK);
    ASSERT_EQ(lifecycle.state, HALA_LIFECYCLE_DESTROYED);
    ASSERT_TRUE(lifecycle.transition_count >= 5u);
    ASSERT_EQ(hala_lifecycle_transition(&lifecycle, HALA_LIFECYCLE_READY, HALA_OK, "restart"), HALA_ERR_STATE);
}

TEST(config_sets_and_overlay) {
    hala_config_set_t config;
    hala_config_set_t overlay;
    int64_t threads = 0;
    bool cuda_enabled = false;

    hala_config_init(&config);
    hala_config_init(&overlay);

    ASSERT_TRUE(strcmp(hala_config_layer_name(HALA_CONFIG_LAYER_USER), "user") == 0);
    ASSERT_EQ(hala_config_set_value(&config, "threads", "4", HALA_CONFIG_LAYER_DEFAULT), HALA_OK);
    ASSERT_EQ(hala_config_set_value(&config, "threads", "8", HALA_CONFIG_LAYER_USER), HALA_OK);
    ASSERT_EQ(hala_config_count(&config), 2);
    ASSERT_TRUE(strcmp(hala_config_get_value(&config, "threads", "0"), "8") == 0);
    ASSERT_EQ(hala_config_get_i64(&config, "threads", 0, &threads), HALA_OK);
    ASSERT_EQ(threads, 8);

    ASSERT_EQ(hala_config_set_value(&overlay, "threads", "16", HALA_CONFIG_LAYER_OVERRIDE), HALA_OK);
    ASSERT_EQ(hala_config_set_value(&overlay, "hala.cuda", "true", HALA_CONFIG_LAYER_SESSION), HALA_OK);
    ASSERT_EQ(hala_config_overlay(&config, &overlay, HALA_CONFIG_LAYER_SESSION), HALA_OK);

    ASSERT_EQ(hala_config_get_i64(&config, "threads", 0, &threads), HALA_OK);
    ASSERT_EQ(threads, 16);
    ASSERT_EQ(hala_config_get_bool(&config, "hala.cuda", false, &cuda_enabled), HALA_OK);
    ASSERT_TRUE(cuda_enabled);
}

TEST(config_loads_kv_file) {
    const char* path = "tmp_runtime_topic02_config.kv";
    FILE* fp = fopen(path, "w");
    hala_config_set_t config;
    int64_t batch_size = 0;
    bool cache_enabled = false;

    ASSERT_NOT_NULL(fp);
    fprintf(fp, "# topic02 runtime config\n");
    fprintf(fp, "batch_size = 12\n");
    fprintf(fp, "cache = on\n");
    fclose(fp);

    hala_config_init(&config);
    ASSERT_EQ(hala_config_load_kv_file(&config, path, HALA_CONFIG_LAYER_PROJECT), HALA_OK);
    ASSERT_EQ(hala_config_get_i64(&config, "batch_size", 0, &batch_size), HALA_OK);
    ASSERT_EQ(batch_size, 12);
    ASSERT_EQ(hala_config_get_bool(&config, "cache", false, &cache_enabled), HALA_OK);
    ASSERT_TRUE(cache_enabled);
    remove(path);
}

TEST(feature_registry_contracts) {
    hala_feature_registry_t registry;
    hala_config_set_t config;
    const hala_feature_flag_t* dense = NULL;

    hala_feature_registry_init(&registry);
    hala_config_init(&config);
    ASSERT_TRUE(strcmp(hala_feature_stage_name(HALA_FEATURE_STAGE_EXPERIMENTAL), "experimental") == 0);
    ASSERT_EQ(hala_feature_register(&registry, "dense", HALA_FEATURE_STAGE_STABLE, true), HALA_OK);
    ASSERT_EQ(hala_feature_register(&registry, "gpu", HALA_FEATURE_STAGE_EXPERIMENTAL, false), HALA_OK);
    ASSERT_EQ(hala_feature_registry_count(&registry), 2);
    dense = hala_feature_find(&registry, "dense");
    ASSERT_NOT_NULL(dense);
    ASSERT_TRUE(hala_feature_is_enabled(&registry, "dense", false));
    ASSERT_TRUE(!hala_feature_is_enabled(&registry, "gpu", true));

    ASSERT_EQ(hala_config_set_value(&config, "features.dense", "false", HALA_CONFIG_LAYER_OVERRIDE), HALA_OK);
    ASSERT_EQ(hala_config_set_value(&config, "features.gpu", "true", HALA_CONFIG_LAYER_OVERRIDE), HALA_OK);
    ASSERT_EQ(hala_feature_apply_config(&registry, &config, "features"), HALA_OK);
    ASSERT_TRUE(!hala_feature_is_enabled(&registry, "dense", true));
    ASSERT_TRUE(hala_feature_is_enabled(&registry, "gpu", false));

    ASSERT_EQ(hala_feature_lock(&registry, "gpu", true), HALA_OK);
    ASSERT_EQ(hala_feature_set_enabled(&registry, "gpu", false), HALA_ERR_STATE);

    hala_config_clear(&config);
    hala_feature_registry_clear(&registry);
}

static int g_service_release_count = 0;

static void release_runtime_service(void* instance) {
    g_service_release_count += 1;
    hala_free(instance);
}

TEST(service_registry_contracts) {
    hala_service_registry_t registry;
    hala_version_tag_t version;
    int* instance = (int*)hala_alloc(sizeof(int));
    const hala_service_entry_t* entry = NULL;

    ASSERT_NOT_NULL(instance);
    *instance = 42;

    hala_service_registry_init(&registry);
    ASSERT_EQ(hala_version_tag_init(&version, 1, 0, 0, 1, NULL), HALA_OK);
    g_service_release_count = 0;

    ASSERT_EQ(hala_service_register(
        &registry,
        "solver",
        &version,
        instance,
        release_runtime_service,
        "solver-service",
        "workspace-main"), HALA_OK);
    ASSERT_EQ(hala_service_registry_count(&registry), 1);
    entry = hala_service_find(&registry, "solver");
    ASSERT_NOT_NULL(entry);
    ASSERT_TRUE(!hala_object_id_is_nil(&entry->stable_ref.object_id));
    ASSERT_TRUE(strcmp(entry->stable_ref.object_type, "solver-service") == 0);
    ASSERT_EQ(entry->lifecycle.state, HALA_LIFECYCLE_READY);
    ASSERT_TRUE(hala_service_resolve(&registry, "solver") == instance);

    ASSERT_EQ(hala_service_unregister(&registry, "solver"), HALA_OK);
    ASSERT_EQ(hala_service_registry_count(&registry), 0);
    ASSERT_EQ(g_service_release_count, 1);
    ASSERT_TRUE(hala_service_resolve(&registry, "solver") == NULL);
}

static hala_status_t helper_that_fails(void) {
    return HALA_ERR_ALLOC;
}

static hala_status_t test_check_macro_inner(void) {
    HALA_CHECK(helper_that_fails());
    return HALA_OK; /* Should not reach here */
}

TEST(check_macro) {
    hala_status_t s = test_check_macro_inner();
    ASSERT_EQ(s, HALA_ERR_ALLOC);
}

static hala_status_t test_check_ptr_inner(void) {
    void* p = NULL;
    HALA_CHECK_PTR(p);
    return HALA_OK;
}

TEST(check_ptr_macro) {
    ASSERT_EQ(test_check_ptr_inner(), HALA_ERR_NULL_PTR);
}

static hala_status_t test_check_arg_inner(void) {
    int n = -1;
    HALA_CHECK_ARG(n >= 0);
    return HALA_OK;
}

TEST(check_arg_macro) {
    ASSERT_EQ(test_check_arg_inner(), HALA_ERR_INVALID_ARG);
}

static hala_status_t test_cancel_macro_inner(void) {
    HALA_CHECK_CANCELLED();
    return HALA_OK;
}

TEST(cancel_macro) {
    hala_cancel_token_t* tok = hala_cancel_token_create();
    hala_context_set_cancel_token(tok);

    /* Not cancelled yet */
    ASSERT_EQ(test_cancel_macro_inner(), HALA_OK);

    /* Cancel and check */
    hala_cancel_token_cancel(tok, "test");
    ASSERT_EQ(test_cancel_macro_inner(), HALA_ERR_CANCELLED);

    hala_context_set_cancel_token(NULL);
    hala_cancel_token_unref(tok);
}

TEST(warn_macro) {
    hala_context_t* ctx = hala_context_current();
    hala_warning_set_clear(ctx->warnings);

    HALA_WARN(HALA_WARN_MEDIUM, HALA_DOMAIN_NUMERIC, 42,
              "test warning from macro");
    ASSERT_EQ(hala_warning_set_stored_count(ctx->warnings), 1);

    const hala_warning_entry_t* e = hala_warning_set_get(ctx->warnings, 0);
    ASSERT_NOT_NULL(e);
    ASSERT_TRUE(strstr(e->message, "test warning") != NULL);

    hala_warning_set_clear(ctx->warnings);
}

TEST(return_error_macro) {
    /* Just verify it compiles and sets context error */
    hala_context_clear_error();
    /* Can't easily test HALA_RETURN_ERROR in a non-returning context,
       but we can test the underlying mechanism */
    hala_error_t* err = HALA_MAKE_ERROR(HALA_DOMAIN_CORE, HALA_ERR_INTERNAL,
                                         "macro test");
    ASSERT_NOT_NULL(err);
    hala_context_set_error(err);
    ASSERT_EQ(hala_context_get_status(), HALA_ERR_INTERNAL);
    hala_context_clear_error();
}

/* ── Time utilities ── */
TEST(time_utils) {
    int64_t t1 = hala_time_now_us();
    ASSERT_TRUE(t1 > 0);

    int64_t m1 = hala_time_monotonic_us();
    int64_t m2 = hala_time_monotonic_us();
    ASSERT_TRUE(m2 >= m1);
}

/* ── Main ── */
int main(void) {
    hala_mem_reset_stats();
    hala_runtime_init();

    printf("=== HaLa Runtime & Error Model Tests ===\n");

    /* Status & domain names */
    RUN(status_names);
    RUN(domain_names);

    /* Error object */
    RUN(error_create_destroy);
    RUN(error_createf);
    RUN(error_chain);

    /* Cancel token */
    RUN(cancel_token_basic);
    RUN(cancel_token_callback);
    RUN(cancel_token_refcount);

    /* Warning set */
    RUN(warning_set_basic);
    RUN(warning_set_overflow);
    RUN(warning_set_filter);

    /* Context */
    RUN(context_default);
    RUN(context_push_pop);
    RUN(context_error);
    RUN(context_cancel_token);

    /* Stable identity / version / lifecycle / registries */
    RUN(object_identity_and_stable_ref);
    RUN(version_contracts);
    RUN(lifecycle_machine);
    RUN(config_sets);
    RUN(feature_registry_contracts);
    RUN(service_registry_contracts);

    /* Crash evidence & diagnostics */
    RUN(crash_evidence);
    RUN(diagnostic_snapshot);
    RUN(diagnostic_snapshot_topic03_memory);
    RUN(diagnostic_snapshot_and_crash_evidence_track_device_buffers);

    /* Error macros */
    RUN(check_macro);
    RUN(check_ptr_macro);
    RUN(check_arg_macro);
    RUN(cancel_macro);
    RUN(warn_macro);
    RUN(return_error_macro);

    /* Time */
    RUN(time_utils);
    RUN(lifecycle_contracts);
    RUN(config_sets_and_overlay);
    RUN(config_loads_kv_file);

    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);

    /* Print diagnostic snapshot */
    printf("\n");
    hala_diagnostic_snapshot_t snap;
    hala_diagnostic_snapshot_capture(&snap);
    hala_diagnostic_snapshot_fprint(&snap);

    hala_runtime_shutdown();
    return tests_failed > 0 ? 1 : 0;
}
