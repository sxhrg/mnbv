#define HALA_BUILDING
#include "hala_gpu_legacy.h"
#include "../../include/hala.h"
#include "../../include/hala_dtype.h"
#include "../../include/hala_memory.h"
#include "../../include/hala_mempool.h"
#include "../../tests/hala_test.h"

typedef struct hala_gpu_array hala_gpu_array_t;

HALA_EXPORT hala_gpu_array_t* hala_gpu_array_create(const int64_t* shape, int ndim, int dtype);
HALA_EXPORT void hala_gpu_array_destroy(hala_gpu_array_t* arr);
HALA_EXPORT hala_gpu_array_t* hala_gpu_array_from_host(
    const void* host_data,
    const int64_t* shape,
    int ndim,
    int dtype);
HALA_EXPORT hala_status_t hala_gpu_fft_inverse(
    const hala_gpu_array_t* in_re,
    const hala_gpu_array_t* in_im,
    hala_gpu_array_t* output);
HALA_EXPORT hala_status_t hala_gpu_array_to_host(const hala_gpu_array_t* arr, void* host_data);
HALA_EXPORT hala_status_t hala_gpu_attention(
    const hala_gpu_array_t* Q,
    const hala_gpu_array_t* K,
    const hala_gpu_array_t* V,
    hala_gpu_array_t* output,
    int seq_len,
    int d_k);

TEST(gpu_default_allocator_does_not_keep_hidden_cache) {
    hala_gpu_mem_info_t info;
    hala_lease_mgr_t* global_mgr;
    void* ptr;

    hala_gpu_shutdown();
    ASSERT_EQ(hala_gpu_init(0, 1), HALA_OK);
    hala_gpu_mempool_destroy();
    global_mgr = hala_global_lease_manager();
    ASSERT_NOT_NULL(global_mgr);

    ptr = hala_gpu_malloc(768);
    ASSERT_NOT_NULL(ptr);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 768);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_used_bytes(), 768);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_cached_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 1);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), 768);
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(global_mgr), 1);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), 768);

    ASSERT_EQ(hala_gpu_get_memory_info(&info), HALA_OK);
    ASSERT_EQ_I64(info.total, 768);
    ASSERT_EQ_I64(info.used, 768);

    hala_gpu_free(ptr);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_used_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_cached_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(global_mgr), 0);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), 0);

    ASSERT_EQ(hala_gpu_get_memory_info(&info), HALA_OK);
    ASSERT_EQ_I64(info.total, 0);
    ASSERT_EQ_I64(info.used, 0);

    hala_gpu_shutdown();
    PASS();
}

TEST(gpu_mempool_tracks_leases_and_cached_bytes_in_cpu_fallback) {
    hala_gpu_mem_info_t info;
    hala_lease_mgr_t* global_mgr;
    void* first;
    void* second;
    void* reused;

    hala_gpu_shutdown();
    ASSERT_EQ(hala_gpu_init(0, 1), HALA_OK);
    ASSERT_EQ(hala_gpu_mempool_init(4096), HALA_OK);
    global_mgr = hala_global_lease_manager();
    ASSERT_NOT_NULL(global_mgr);

    first = hala_gpu_malloc(1024);
    second = hala_gpu_calloc(1, 512);
    ASSERT_NOT_NULL(first);
    ASSERT_NOT_NULL(second);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 1536);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_used_bytes(), 1536);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_cached_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 2);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), 1536);
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(global_mgr), 2);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), 1536);

    hala_gpu_free(first);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 1536);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_used_bytes(), 512);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_cached_bytes(), 1024);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 1);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), 512);
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(global_mgr), 1);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), 512);

    reused = hala_gpu_malloc(256);
    ASSERT_TRUE(reused == first);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 1536);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_used_bytes(), 1536);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 2);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), 1536);
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(global_mgr), 2);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), 1536);

    ASSERT_EQ(hala_gpu_get_memory_info(&info), HALA_OK);
    ASSERT_EQ_I64(info.total, 1536);
    ASSERT_EQ_I64(info.used, 1536);
    ASSERT_EQ_I64(info.free_bytes, 2560);

    hala_gpu_free(reused);
    hala_gpu_free(second);
    hala_gpu_mempool_free_unused();
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_used_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_cached_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(global_mgr), 0);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), 0);

    hala_gpu_mempool_destroy();
    hala_gpu_shutdown();
    PASS();
}

TEST(gpu_mempool_limit_blocks_untracked_growth) {
    void* first;
    void* second;

    hala_gpu_shutdown();
    ASSERT_EQ(hala_gpu_init(0, 1), HALA_OK);
    ASSERT_EQ(hala_gpu_mempool_init(1024), HALA_OK);

    first = hala_gpu_malloc(800);
    ASSERT_NOT_NULL(first);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 800);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 1);

    second = hala_gpu_malloc(400);
    ASSERT_TRUE(second == NULL);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 800);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_used_bytes(), 800);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 1);

    hala_gpu_free(first);
    hala_gpu_mempool_free_unused();
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_total_allocated_bytes(), 0);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), 0);

    hala_gpu_mempool_destroy();
    hala_gpu_shutdown();
    PASS();
}

TEST(gpu_array_fft_and_attention_flows_through_shared_memory_stats) {
    const int64_t fft_shape[1] = { 8 };
    const int64_t attn_shape[2] = { 2, 2 };
    const double re_host[8] = { 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    const double im_host[8] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    const double qkv_host[4] = { 1.0, 0.5, 0.25, 0.75 };
    double output_host[8];
    double attn_host[4];
    hala_gpu_array_t* in_re = NULL;
    hala_gpu_array_t* in_im = NULL;
    hala_gpu_array_t* fft_out = NULL;
    hala_gpu_array_t* q = NULL;
    hala_gpu_array_t* k = NULL;
    hala_gpu_array_t* v = NULL;
    hala_gpu_array_t* attn_out = NULL;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    memset(output_host, 0, sizeof(output_host));
    memset(attn_host, 0, sizeof(attn_host));

    hala_gpu_shutdown();
    ASSERT_EQ(hala_gpu_init(0, 1), HALA_OK);
    hala_gpu_mempool_destroy();

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    in_re = hala_gpu_array_from_host(re_host, fft_shape, 1, HALA_FLOAT64);
    in_im = hala_gpu_array_from_host(im_host, fft_shape, 1, HALA_FLOAT64);
    fft_out = hala_gpu_array_create(fft_shape, 1, HALA_FLOAT64);
    ASSERT_NOT_NULL(in_re);
    ASSERT_NOT_NULL(in_im);
    ASSERT_NOT_NULL(fft_out);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    ASSERT_EQ(hala_gpu_fft_inverse(in_re, in_im, fft_out), HALA_OK);
    ASSERT_EQ(hala_gpu_array_to_host(fft_out, output_host), HALA_OK);
    ASSERT_TRUE(output_host[0] > 0.0);

    q = hala_gpu_array_from_host(qkv_host, attn_shape, 2, HALA_FLOAT64);
    k = hala_gpu_array_from_host(qkv_host, attn_shape, 2, HALA_FLOAT64);
    v = hala_gpu_array_from_host(qkv_host, attn_shape, 2, HALA_FLOAT64);
    attn_out = hala_gpu_array_create(attn_shape, 2, HALA_FLOAT64);
    ASSERT_NOT_NULL(q);
    ASSERT_NOT_NULL(k);
    ASSERT_NOT_NULL(v);
    ASSERT_NOT_NULL(attn_out);
    ASSERT_EQ(hala_gpu_attention(q, k, v, attn_out, 2, 2), HALA_OK);
    ASSERT_EQ(hala_gpu_array_to_host(attn_out, attn_host), HALA_OK);
    ASSERT_TRUE(attn_host[0] > 0.0);

    hala_gpu_array_destroy(attn_out);
    hala_gpu_array_destroy(v);
    hala_gpu_array_destroy(k);
    hala_gpu_array_destroy(q);
    hala_gpu_array_destroy(fft_out);
    hala_gpu_array_destroy(in_im);
    hala_gpu_array_destroy(in_re);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.alloc_count > before.alloc_count);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    ASSERT_TRUE(after.peak_bytes >= after.bytes_allocated);

    hala_gpu_shutdown();
    PASS();
}

TEST(formal_device_buffer_route_uses_legacy_gpu_backend_without_double_leases) {
    hala_lease_mgr_t* global_mgr;
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    uint8_t payload[32];
    uint8_t roundtrip[32];
    size_t active_before;
    size_t bytes_before;
    int i;

    hala_gpu_shutdown();
    ASSERT_EQ(hala_gpu_init(0, 1), HALA_OK);
    global_mgr = hala_global_lease_manager();
    ASSERT_NOT_NULL(global_mgr);

    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    ASSERT_EQ(
        hala_device_backend_register_legacy_gpu_fallback(
            HALA_DEVICE_OPENCL,
            0,
            4096),
        HALA_OK);
    ASSERT_TRUE(hala_device_backend_is_registered(HALA_DEVICE_OPENCL));
    ASSERT_TRUE(strcmp(hala_device_backend_name(HALA_DEVICE_OPENCL), "legacy-gpu-fallback-cache") == 0);

    active_before = hala_lease_active_count(global_mgr);
    bytes_before = hala_lease_total_bytes(global_mgr);

    handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_OPENCL,
        0,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_TRUE(strcmp(desc.backend_name, "legacy-gpu-fallback-cache") == 0);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 0);
    ASSERT_EQ((int)hala_lease_active_count(global_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), (int64_t)(bytes_before + sizeof(payload)));
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), (int64_t)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), (int64_t)(bytes_before + sizeof(payload)));

    for (i = 0; i < 32; ++i) {
        payload[i] = (uint8_t)(i * 9 + 3);
        roundtrip[i] = 0u;
    }

    ASSERT_EQ(hala_device_buffer_upload_handle(&handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&handle);
    ASSERT_TRUE(hala_handle_is_null(&handle));
    ASSERT_EQ((int)hala_lease_active_count(global_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(global_mgr), (int64_t)bytes_before);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_count(), (int64_t)active_before);
    ASSERT_EQ_I64((int64_t)hala_gpu_mempool_active_lease_bytes(), (int64_t)bytes_before);

    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    hala_gpu_shutdown();
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("Legacy GPU Mempool Topic03");

    RUN_TEST(gpu_default_allocator_does_not_keep_hidden_cache);
    RUN_TEST(gpu_mempool_tracks_leases_and_cached_bytes_in_cpu_fallback);
    RUN_TEST(gpu_mempool_limit_blocks_untracked_growth);
    RUN_TEST(gpu_array_fft_and_attention_flows_through_shared_memory_stats);
    RUN_TEST(formal_device_buffer_route_uses_legacy_gpu_backend_without_double_leases);

    TEST_SUITE_END();
    return g_tests_failed == 0 ? 0 : 1;
}
