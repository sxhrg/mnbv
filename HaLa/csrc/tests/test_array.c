/**
 * test_array.c - Tests for hala_array_t core functionality
 */
#include "../include/hala.h"
#include "hala_test.h"

HALA_EXPORT hala_status_t hala_device_backend_register_legacy_gpu_fallback(
    hala_device_kind_t device_kind,
    int32_t            device_id,
    size_t             pool_limit);

static int g_mock_opencl_upload_calls = 0;
static int g_mock_opencl_download_calls = 0;
static int g_mock_opencl_copy_calls = 0;
static int g_mock_vulkan_release_calls = 0;
static int g_mock_directx_release_calls = 0;

static hala_status_t mock_opencl_allocate(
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
    buf->route_kind = HALA_DEVICE_ROUTE_BACKEND_NATIVE;
    return HALA_OK;
}

static void mock_opencl_release(hala_device_buffer_t* buf, void* user_data) {
    (void)user_data;
    if (!buf) {
        return;
    }
    if (buf->ptr) {
        hala_free(buf->ptr);
    }
}

static hala_status_t mock_opencl_copy(
    const hala_device_buffer_t* src,
    hala_device_buffer_t*       dst,
    size_t                      size,
    void*                       user_data)
{
    (void)user_data;
    if (!src || !dst || !src->ptr || !dst->ptr || size > src->size || size > dst->size) {
        return HALA_ERR_INVALID_ARG;
    }
    g_mock_opencl_copy_calls++;
    memmove(dst->ptr, src->ptr, size);
    return HALA_OK;
}

static hala_status_t mock_opencl_upload(
    hala_device_buffer_t* dst,
    const void*           src_host,
    size_t                size,
    void*                 user_data)
{
    (void)user_data;
    if (!dst || !src_host || !dst->ptr || size > dst->size) {
        return HALA_ERR_INVALID_ARG;
    }
    g_mock_opencl_upload_calls++;
    memcpy(dst->ptr, src_host, size);
    return HALA_OK;
}

static hala_status_t mock_opencl_download(
    const hala_device_buffer_t* src,
    void*                       dst_host,
    size_t                      size,
    void*                       user_data)
{
    (void)user_data;
    if (!src || !dst_host || !src->ptr || size > src->size) {
        return HALA_ERR_INVALID_ARG;
    }
    g_mock_opencl_download_calls++;
    memcpy(dst_host, src->ptr, size);
    return HALA_OK;
}

static hala_status_t ensure_mock_opencl_backend(void) {
    hala_device_backend_ops_t ops;
    if (hala_device_backend_is_registered(HALA_DEVICE_OPENCL)) {
        return HALA_OK;
    }
    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "mock-opencl";
    ops.allocate = mock_opencl_allocate;
    ops.release = mock_opencl_release;
    ops.copy = mock_opencl_copy;
    ops.upload = mock_opencl_upload;
    ops.download = mock_opencl_download;
    return hala_device_backend_register(HALA_DEVICE_OPENCL, &ops, NULL);
}

static hala_status_t mock_vulkan_allocate_with_owned_lease(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    hala_lease_mgr_t* mgr = NULL;
    hala_device_lease_t lease;
    (void)device_kind;
    (void)user_data;
    if (!buf) {
        return HALA_ERR_NULL_PTR;
    }
    mgr = hala_global_lease_manager();
    if (!mgr) {
        hala_mempool_init();
        mgr = hala_global_lease_manager();
    }
    if (!mgr) {
        return HALA_ERR_ALLOC;
    }
    buf->ptr = hala_alloc(size);
    if (!buf->ptr) {
        return HALA_ERR_ALLOC;
    }
    lease = hala_lease_acquire(mgr, buf->ptr, size, HALA_DEV_MEM_DEVICE, device_id);
    if (!lease.is_active || lease.lease_id == 0u) {
        hala_free(buf->ptr);
        buf->ptr = NULL;
        return HALA_ERR_ALLOC;
    }
    buf->lease_id = lease.lease_id;
    buf->mem_type = HALA_DEV_MEM_DEVICE;
    buf->route_kind = HALA_DEVICE_ROUTE_BACKEND_NATIVE;
    return HALA_OK;
}

static void mock_vulkan_release_with_owned_lease(hala_device_buffer_t* buf, void* user_data) {
    (void)user_data;
    g_mock_vulkan_release_calls++;
    if (!buf) {
        return;
    }
    if (buf->ptr) {
        hala_free(buf->ptr);
        buf->ptr = NULL;
    }
}

static hala_status_t ensure_mock_vulkan_backend(void) {
    hala_device_backend_ops_t ops;
    if (hala_device_backend_is_registered(HALA_DEVICE_VULKAN)) {
        return HALA_OK;
    }
    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "mock-vulkan-owned-lease";
    ops.allocate = mock_vulkan_allocate_with_owned_lease;
    ops.release = mock_vulkan_release_with_owned_lease;
    return hala_device_backend_register(HALA_DEVICE_VULKAN, &ops, NULL);
}

static hala_status_t mock_directx_allocate_then_fail(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    hala_lease_mgr_t* mgr = NULL;
    hala_device_lease_t lease;
    (void)device_kind;
    (void)user_data;
    if (!buf) {
        return HALA_ERR_NULL_PTR;
    }
    mgr = hala_global_lease_manager();
    if (!mgr) {
        hala_mempool_init();
        mgr = hala_global_lease_manager();
    }
    if (!mgr) {
        return HALA_ERR_ALLOC;
    }
    buf->ptr = hala_alloc(size);
    if (!buf->ptr) {
        return HALA_ERR_ALLOC;
    }
    lease = hala_lease_acquire(mgr, buf->ptr, size, HALA_DEV_MEM_DEVICE, device_id);
    if (!lease.is_active || lease.lease_id == 0u) {
        hala_free(buf->ptr);
        buf->ptr = NULL;
        return HALA_ERR_ALLOC;
    }
    buf->lease_id = lease.lease_id;
    buf->mem_type = HALA_DEV_MEM_DEVICE;
    buf->route_kind = HALA_DEVICE_ROUTE_BACKEND_NATIVE;
    return HALA_ERR_ALLOC;
}

static void mock_directx_release_after_failed_allocate(hala_device_buffer_t* buf, void* user_data) {
    (void)user_data;
    g_mock_directx_release_calls++;
    if (!buf) {
        return;
    }
    if (buf->ptr) {
        hala_free(buf->ptr);
        buf->ptr = NULL;
    }
}

static hala_status_t ensure_mock_directx_backend(void) {
    hala_device_backend_ops_t ops;
    if (hala_device_backend_is_registered(HALA_DEVICE_DIRECTX)) {
        return HALA_OK;
    }
    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "mock-directx-failing-backend";
    ops.allocate = mock_directx_allocate_then_fail;
    ops.release = mock_directx_release_after_failed_allocate;
    return hala_device_backend_register(HALA_DEVICE_DIRECTX, &ops, NULL);
}

TEST(array_empty) {
    int64_t shape[] = {3, 4};
    hala_array_t* a = hala_array_empty(2, shape, HALA_F64);
    ASSERT_NOT_NULL(a);
    ASSERT_EQ(a->ndim, 2);
    ASSERT_EQ_I64(a->shape[0], 3);
    ASSERT_EQ_I64(a->shape[1], 4);
    ASSERT_EQ_I64(a->size, 12);
    ASSERT_TRUE(hala_array_is_contiguous(a));
    hala_array_decref(a);
    PASS();
}

TEST(array_zeros) {
    int64_t shape[] = {5};
    hala_array_t* a = hala_array_zeros(1, shape, HALA_F64);
    ASSERT_NOT_NULL(a);
    for (int64_t i = 0; i < 5; i++) {
        ASSERT_NEAR(hala_array_get_f64(a, i), 0.0, 1e-15);
    }
    hala_array_decref(a);
    PASS();
}

TEST(array_ones) {
    int64_t shape[] = {4};
    hala_array_t* a = hala_array_ones(1, shape, HALA_F64);
    ASSERT_NOT_NULL(a);
    for (int64_t i = 0; i < 4; i++) {
        ASSERT_NEAR(hala_array_get_f64(a, i), 1.0, 1e-15);
    }
    hala_array_decref(a);
    PASS();
}

TEST(array_arange) {
    hala_array_t* a = hala_array_arange(0, 5, 1, HALA_F64);
    ASSERT_NOT_NULL(a);
    ASSERT_EQ_I64(a->size, 5);
    for (int64_t i = 0; i < 5; i++) {
        ASSERT_NEAR(hala_array_get_f64(a, i), (double)i, 1e-15);
    }
    hala_array_decref(a);
    PASS();
}

TEST(array_linspace) {
    hala_array_t* a = hala_array_linspace(0, 1, 5, HALA_F64);
    ASSERT_NOT_NULL(a);
    ASSERT_EQ_I64(a->size, 5);
    ASSERT_NEAR(hala_array_get_f64(a, 0), 0.0, 1e-15);
    ASSERT_NEAR(hala_array_get_f64(a, 4), 1.0, 1e-15);
    ASSERT_NEAR(hala_array_get_f64(a, 2), 0.5, 1e-15);
    hala_array_decref(a);
    PASS();
}

TEST(array_empty_rejects_negative_shape) {
    int64_t shape[] = {-2, 3};
    hala_array_t* a = hala_array_empty(2, shape, HALA_F64);
    ASSERT_TRUE(a == NULL);
    PASS();
}

TEST(array_eye) {
    hala_array_t* a = hala_array_eye(3, HALA_F64);
    ASSERT_NOT_NULL(a);
    ASSERT_EQ(a->ndim, 2);
    ASSERT_EQ_I64(a->shape[0], 3);
    ASSERT_EQ_I64(a->shape[1], 3);
    /* Check diagonal */
    for (int64_t i = 0; i < 3; i++) {
        for (int64_t j = 0; j < 3; j++) {
            double expected = (i == j) ? 1.0 : 0.0;
            int64_t idx[] = {i, j};
            double val;
            hala_array_get_scalar(a, idx, &val);
            ASSERT_NEAR(val, expected, 1e-15);
        }
    }
    hala_array_decref(a);
    PASS();
}

TEST(array_copy) {
    double data[] = {1, 2, 3, 4};
    int64_t shape[] = {4};
    hala_array_t* a = hala_array_from_data(data, 1, shape, HALA_F64);
    hala_array_t* b = hala_array_copy(a);
    ASSERT_NOT_NULL(b);
    ASSERT_TRUE(a->data != b->data); /* different memory */
    for (int64_t i = 0; i < 4; i++) {
        ASSERT_NEAR(hala_array_get_f64(b, i), data[i], 1e-15);
    }
    hala_array_decref(a);
    hala_array_decref(b);
    PASS();
}

TEST(array_reshape) {
    hala_array_t* a = hala_array_arange(0, 6, 1, HALA_F64);
    int64_t new_shape[] = {2, 3};
    hala_array_t* b = hala_array_reshape(a, 2, new_shape);
    ASSERT_NOT_NULL(b);
    ASSERT_EQ(b->ndim, 2);
    ASSERT_EQ_I64(b->shape[0], 2);
    ASSERT_EQ_I64(b->shape[1], 3);
    ASSERT_NEAR(hala_array_get_f64(b, 0), 0.0, 1e-15);
    ASSERT_NEAR(hala_array_get_f64(b, 5), 5.0, 1e-15);
    hala_array_decref(b);
    hala_array_decref(a);
    PASS();
}

TEST(array_reshape_infers_single_negative_dimension) {
    int64_t new_shape[] = {3, -1};
    hala_array_t* a = hala_array_arange(0, 6, 1, HALA_F64);
    hala_array_t* b = hala_array_reshape(a, 2, new_shape);
    ASSERT_NOT_NULL(b);
    ASSERT_EQ(b->ndim, 2);
    ASSERT_EQ_I64(b->shape[0], 3);
    ASSERT_EQ_I64(b->shape[1], 2);
    ASSERT_NEAR(hala_array_get_f64(b, 0), 0.0, 1e-15);
    ASSERT_NEAR(hala_array_get_f64(b, 5), 5.0, 1e-15);
    hala_array_decref(b);
    hala_array_decref(a);
    PASS();
}

TEST(array_reshape_rejects_invalid_negative_inference) {
    int64_t bad_shape[] = {-1, 2};
    hala_array_t* a = hala_array_arange(0, 5, 1, HALA_F64);
    hala_array_t* b = hala_array_reshape(a, 2, bad_shape);
    ASSERT_TRUE(b == NULL);
    hala_array_decref(a);
    PASS();
}

TEST(array_transpose) {
    double data[] = {1, 2, 3, 4, 5, 6};
    int64_t shape[] = {2, 3};
    hala_array_t* a = hala_array_from_data(data, 2, shape, HALA_F64);
    hala_array_t* t = hala_array_transpose(a, NULL);
    ASSERT_NOT_NULL(t);
    ASSERT_EQ_I64(t->shape[0], 3);
    ASSERT_EQ_I64(t->shape[1], 2);
    /* t[0,0]=1, t[0,1]=4, t[1,0]=2, t[1,1]=5 */
    int64_t idx00[] = {0, 0}; double v; hala_array_get_scalar(t, idx00, &v);
    ASSERT_NEAR(v, 1.0, 1e-15);
    int64_t idx01[] = {0, 1}; hala_array_get_scalar(t, idx01, &v);
    ASSERT_NEAR(v, 4.0, 1e-15);
    int64_t idx10[] = {1, 0}; hala_array_get_scalar(t, idx10, &v);
    ASSERT_NEAR(v, 2.0, 1e-15);
    hala_array_decref(t);
    hala_array_decref(a);
    PASS();
}

TEST(array_slice) {
    hala_array_t* a = hala_array_arange(0, 10, 1, HALA_F64);
    hala_array_t* s = hala_array_slice(a, 0, 2, 7, 1);
    ASSERT_NOT_NULL(s);
    ASSERT_EQ_I64(s->size, 5);
    ASSERT_NEAR(hala_array_get_f64(s, 0), 2.0, 1e-15);
    ASSERT_NEAR(hala_array_get_f64(s, 4), 6.0, 1e-15);
    hala_array_decref(s);
    hala_array_decref(a);
    PASS();
}

TEST(add_arrays) {
    double da[] = {1, 2, 3};
    double db[] = {4, 5, 6};
    int64_t shape[] = {3};
    hala_array_t* a = hala_array_from_data(da, 1, shape, HALA_F64);
    hala_array_t* b = hala_array_from_data(db, 1, shape, HALA_F64);
    hala_array_t* c = hala_add(a, b);
    ASSERT_NOT_NULL(c);
    ASSERT_NEAR(hala_array_get_f64(c, 0), 5.0, 1e-15);
    ASSERT_NEAR(hala_array_get_f64(c, 1), 7.0, 1e-15);
    ASSERT_NEAR(hala_array_get_f64(c, 2), 9.0, 1e-15);
    hala_array_decref(a);
    hala_array_decref(b);
    hala_array_decref(c);
    PASS();
}

TEST(matmul_2x2) {
    double da[] = {1, 2, 3, 4};
    double db[] = {5, 6, 7, 8};
    int64_t shape[] = {2, 2};
    hala_array_t* a = hala_array_from_data(da, 2, shape, HALA_F64);
    hala_array_t* b = hala_array_from_data(db, 2, shape, HALA_F64);
    hala_array_t* c = hala_matmul(a, b);
    ASSERT_NOT_NULL(c);
    /* [[1,2],[3,4]] @ [[5,6],[7,8]] = [[19,22],[43,50]] */
    ASSERT_NEAR(hala_array_get_f64(c, 0), 19.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(c, 1), 22.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(c, 2), 43.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(c, 3), 50.0, 1e-10);
    hala_array_decref(a);
    hala_array_decref(b);
    hala_array_decref(c);
    PASS();
}

TEST(sum_reduce) {
    double data[] = {1, 2, 3, 4, 5};
    int64_t shape[] = {5};
    hala_array_t* a = hala_array_from_data(data, 1, shape, HALA_F64);
    ASSERT_NEAR(hala_sum_all(a), 15.0, 1e-15);
    ASSERT_NEAR(hala_mean_all(a), 3.0, 1e-15);
    ASSERT_NEAR(hala_min_all(a), 1.0, 1e-15);
    ASSERT_NEAR(hala_max_all(a), 5.0, 1e-15);
    hala_array_decref(a);
    PASS();
}

TEST(broadcast_add) {
    /* [3,1] + [1,4] -> [3,4] */
    double da[] = {1, 2, 3};
    double db[] = {10, 20, 30, 40};
    int64_t sa[] = {3, 1};
    int64_t sb[] = {1, 4};
    hala_array_t* a = hala_array_from_data(da, 2, sa, HALA_F64);
    hala_array_t* b = hala_array_from_data(db, 2, sb, HALA_F64);
    hala_array_t* c = hala_add(a, b);
    ASSERT_NOT_NULL(c);
    ASSERT_EQ(c->ndim, 2);
    ASSERT_EQ_I64(c->shape[0], 3);
    ASSERT_EQ_I64(c->shape[1], 4);
    /* c[0,0] = 1+10=11, c[0,1] = 1+20=21, c[2,3] = 3+40=43 */
    ASSERT_NEAR(hala_array_get_f64(c, 0), 11.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(c, 1), 21.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(c, 11), 43.0, 1e-10);
    hala_array_decref(a);
    hala_array_decref(b);
    hala_array_decref(c);
    PASS();
}

TEST(unary_ops) {
    double data[] = {1, 4, 9, 16};
    int64_t shape[] = {4};
    hala_array_t* a = hala_array_from_data(data, 1, shape, HALA_F64);
    hala_array_t* s = hala_sqrt(a);
    ASSERT_NOT_NULL(s);
    ASSERT_NEAR(hala_array_get_f64(s, 0), 1.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(s, 1), 2.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(s, 2), 3.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(s, 3), 4.0, 1e-10);
    hala_array_decref(s);
    hala_array_decref(a);
    PASS();
}

TEST(dtype_promotion) {
    ASSERT_EQ(hala_dtype_promote(HALA_F32, HALA_F64), HALA_F64);
    ASSERT_EQ(hala_dtype_promote(HALA_I32, HALA_F32), HALA_F32);
    ASSERT_EQ(hala_dtype_promote(HALA_I64, HALA_F32), HALA_F64);
    ASSERT_EQ(hala_dtype_promote(HALA_F32, HALA_C64), HALA_C64);
    ASSERT_EQ(hala_dtype_promote(HALA_F64, HALA_C64), HALA_C128);
    PASS();
}

TEST(simd_detection) {
    hala_simd_flags_t flags = hala_simd_detect();
    printf("(SIMD=%s, flags=0x%x) ", hala_simd_name(), flags);
    ASSERT_TRUE(1); /* Just verify it doesn't crash */
    PASS();
}

static int g_fake_device_backend_allocate_calls = 0;
static int g_fake_device_backend_release_calls = 0;
static int g_fake_device_backend_upload_calls = 0;
static int g_fake_device_backend_download_calls = 0;
static int g_fake_device_backend_copy_calls = 0;
static int g_fake_device_backend_copy_unsupported_calls = 0;
static int g_fake_device_backend_last_release_refcount = 0;

static hala_status_t fake_device_backend_allocate(
    hala_device_buffer_t* buf,
    size_t                size,
    hala_device_kind_t    device_kind,
    int32_t               device_id,
    void*                 user_data)
{
    (void)device_kind;
    (void)device_id;
    (void)user_data;
    buf->ptr = hala_alloc(size);
    if (!buf->ptr) {
        return HALA_ERR_ALLOC;
    }
    buf->mem_type = HALA_DEV_MEM_DEVICE;
    buf->flags &= ~(HALA_BFLAG_STAGING | HALA_BFLAG_CPU_FALLBACK | HALA_BFLAG_HOST_VISIBLE);
    g_fake_device_backend_allocate_calls++;
    return HALA_OK;
}

static void fake_device_backend_release(hala_device_buffer_t* buf, void* user_data) {
    (void)user_data;
    g_fake_device_backend_last_release_refcount = buf ? (int)buf->ref_count : 0;
    if (buf && buf->ptr) {
        hala_free(buf->ptr);
        buf->ptr = NULL;
    }
    g_fake_device_backend_release_calls++;
}

static hala_status_t fake_device_backend_copy(
    const hala_device_buffer_t* src,
    hala_device_buffer_t*       dst,
    size_t                      size,
    void*                       user_data)
{
    (void)user_data;
    if (!src || !dst || !src->ptr || !dst->ptr || size > src->size || size > dst->size) {
        return HALA_ERR_INVALID_ARG;
    }
    memmove(dst->ptr, src->ptr, size);
    g_fake_device_backend_copy_calls++;
    return HALA_OK;
}

static hala_status_t fake_device_backend_copy_unsupported(
    const hala_device_buffer_t* src,
    hala_device_buffer_t*       dst,
    size_t                      size,
    void*                       user_data)
{
    (void)src;
    (void)dst;
    (void)size;
    (void)user_data;
    g_fake_device_backend_copy_unsupported_calls++;
    return HALA_ERR_UNSUPPORTED;
}

static hala_status_t fake_device_backend_upload(
    hala_device_buffer_t* dst,
    const void*           src_host,
    size_t                size,
    void*                 user_data)
{
    (void)user_data;
    if (!dst || !dst->ptr || !src_host || size > dst->size) {
        return HALA_ERR_INVALID_ARG;
    }
    memcpy(dst->ptr, src_host, size);
    g_fake_device_backend_upload_calls++;
    return HALA_OK;
}

static hala_status_t fake_device_backend_download(
    const hala_device_buffer_t* src,
    void*                       dst_host,
    size_t                      size,
    void*                       user_data)
{
    (void)user_data;
    if (!src || !src->ptr || !dst_host || size > src->size) {
        return HALA_ERR_INVALID_ARG;
    }
    memcpy(dst_host, src->ptr, size);
    g_fake_device_backend_download_calls++;
    return HALA_OK;
}

TEST(device_buffer_uses_global_device_lease_manager) {
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_device_buffer_t* cpu_buffer;
    hala_device_buffer_t* gpu_fallback_buffer;
    size_t active_before;
    size_t bytes_before;

    ASSERT_NOT_NULL(lease_mgr);
    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);

    cpu_buffer = hala_device_buffer_create(256, HALA_DEVICE_CPU, -1);
    ASSERT_NOT_NULL(cpu_buffer);
    ASSERT_TRUE(cpu_buffer->lease_id != 0u);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + 256u));

    gpu_fallback_buffer = hala_device_buffer_create(128, HALA_DEVICE_CUDA, 0);
    ASSERT_NOT_NULL(gpu_fallback_buffer);
    ASSERT_TRUE(gpu_fallback_buffer->lease_id != 0u);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 2u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + 384u));

    hala_device_buffer_destroy(cpu_buffer);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + 128u));

    hala_device_buffer_destroy(gpu_fallback_buffer);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);
    PASS();
}

TEST(device_buffer_strict_policy_requires_backend_for_non_cpu_routes) {
    hala_handle_t strict_handle;
    hala_handle_t auto_handle;
    hala_device_buffer_desc_t desc;

    hala_device_backend_unregister(HALA_DEVICE_VULKAN);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_VULKAN));

    strict_handle = hala_device_buffer_new_with_policy(
        96,
        HALA_DEVICE_VULKAN,
        2,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(hala_handle_is_null(&strict_handle));

    auto_handle = hala_device_buffer_new_with_policy(
        96,
        HALA_DEVICE_VULKAN,
        2,
        HALA_DEVICE_BUFFER_POLICY_AUTO);
    ASSERT_TRUE(!hala_handle_is_null(&auto_handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&auto_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_STAGING);
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 1);
    ASSERT_TRUE(strcmp(desc.backend_name, "host-staging-fallback") == 0);

    hala_handle_release(&auto_handle);
    PASS();
}

TEST(device_buffer_force_staging_policy_overrides_registered_backend) {
    hala_device_backend_ops_t ops;
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    uint8_t payload[18];
    uint8_t roundtrip[18];
    int i;

    g_fake_device_backend_allocate_calls = 0;
    g_fake_device_backend_upload_calls = 0;
    g_fake_device_backend_download_calls = 0;
    g_fake_device_backend_copy_calls = 0;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "forced-staging-backend";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);
    ASSERT_TRUE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));

    for (i = 0; i < 18; ++i) {
        payload[i] = (uint8_t)(i + 21);
        roundtrip[i] = 0u;
    }

    handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_CUDA,
        11,
        HALA_DEVICE_BUFFER_POLICY_FORCE_STAGING);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(g_fake_device_backend_allocate_calls, 0);

    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_STAGING);
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 1);
    ASSERT_TRUE(strcmp(desc.backend_name, "host-staging-fallback") == 0);

    ASSERT_EQ(hala_device_buffer_upload_handle(&handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);
    ASSERT_EQ(g_fake_device_backend_upload_calls, 0);
    ASSERT_EQ(g_fake_device_backend_download_calls, 0);
    ASSERT_EQ(g_fake_device_backend_copy_calls, 0);

    hala_handle_release(&handle);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));
    PASS();
}

TEST(device_buffer_registered_backend_routes_non_host_visible_transfers) {
    hala_device_backend_ops_t ops;
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_handle_t src_handle;
    hala_handle_t dst_handle;
    hala_device_buffer_desc_t src_desc;
    hala_device_buffer_desc_t dst_desc;
    uint8_t payload[32];
    uint8_t roundtrip[32];
    size_t active_before;
    size_t bytes_before;
    int i;

    ASSERT_NOT_NULL(lease_mgr);
    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);

    g_fake_device_backend_allocate_calls = 0;
    g_fake_device_backend_release_calls = 0;
    g_fake_device_backend_upload_calls = 0;
    g_fake_device_backend_download_calls = 0;
    g_fake_device_backend_copy_calls = 0;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "fake-cuda-contract";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);
    ASSERT_TRUE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));
    ASSERT_TRUE(strcmp(hala_device_backend_name(HALA_DEVICE_CUDA), "fake-cuda-contract") == 0);

    for (i = 0; i < 32; ++i) {
        payload[i] = (uint8_t)(i * 5 + 1);
        roundtrip[i] = 0u;
    }

    src_handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_CUDA,
        7,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    dst_handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_CUDA,
        7,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&src_handle));
    ASSERT_TRUE(!hala_handle_is_null(&dst_handle));
    ASSERT_EQ(g_fake_device_backend_allocate_calls, 2);

    ASSERT_EQ(hala_device_buffer_describe_handle(&src_handle, &src_desc), HALA_OK);
    ASSERT_EQ(hala_device_buffer_describe_handle(&dst_handle, &dst_desc), HALA_OK);
    ASSERT_EQ((int)src_desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_EQ((int)src_desc.mem_type, (int)HALA_DEV_MEM_DEVICE);
    ASSERT_EQ(src_desc.host_accessible, 0);
    ASSERT_EQ(src_desc.cpu_fallback_active, 0);
    ASSERT_TRUE(strcmp(src_desc.backend_name, "fake-cuda-contract") == 0);
    ASSERT_TRUE((src_desc.flags & HALA_BFLAG_BACKEND_NATIVE) != 0u);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 2u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + 2u * sizeof(payload)));

    ASSERT_EQ(hala_device_buffer_upload_handle(&src_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(g_fake_device_backend_upload_calls, 1);

    ASSERT_EQ(hala_device_buffer_copy_handle(&src_handle, &dst_handle, sizeof(payload)), HALA_OK);
    ASSERT_EQ(g_fake_device_backend_copy_calls, 1);

    ASSERT_EQ(hala_device_buffer_download_handle(&dst_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_EQ(g_fake_device_backend_download_calls, 1);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&dst_handle);
    hala_handle_release(&src_handle);
    ASSERT_EQ(g_fake_device_backend_release_calls, 2);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));
    ASSERT_TRUE(strcmp(hala_device_backend_name(HALA_DEVICE_CUDA), "host-staging-fallback") == 0);
    PASS();
}

TEST(device_backend_unregister_keeps_live_native_buffers_safe) {
    hala_device_backend_ops_t ops;
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "fake-cuda-contract";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);

    handle = hala_device_buffer_new_with_policy(
        40,
        HALA_DEVICE_CUDA,
        9,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));
    ASSERT_TRUE(strcmp(hala_device_backend_name(HALA_DEVICE_CUDA), "host-staging-fallback") == 0);
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_TRUE(strcmp(desc.backend_name, "fake-cuda-contract") == 0);

    hala_handle_release(&handle);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));
    ASSERT_TRUE(strcmp(hala_device_backend_name(HALA_DEVICE_CUDA), "host-staging-fallback") == 0);
    PASS();
}

TEST(device_backend_can_be_replaced_after_last_native_buffer_releases) {
    hala_device_backend_ops_t ops;
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "fake-cuda-contract-v1";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);

    handle = hala_device_buffer_new_with_policy(
        24,
        HALA_DEVICE_CUDA,
        3,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    hala_handle_release(&handle);

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));

    ops.backend_name = "fake-cuda-contract-v2";
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);
    ASSERT_TRUE(strcmp(hala_device_backend_name(HALA_DEVICE_CUDA), "fake-cuda-contract-v2") == 0);

    handle = hala_device_buffer_new_with_policy(
        24,
        HALA_DEVICE_CUDA,
        4,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_TRUE(strcmp(desc.backend_name, "fake-cuda-contract-v2") == 0);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);

    hala_handle_release(&handle);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    PASS();
}

TEST(device_backend_descriptor_reports_cpu_and_fallback_routes) {
    hala_device_backend_desc_t cpu_desc;
    hala_device_backend_desc_t cuda_desc;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);

    ASSERT_EQ(hala_device_backend_describe(HALA_DEVICE_CPU, &cpu_desc), HALA_OK);
    ASSERT_EQ((int)cpu_desc.device_kind, (int)HALA_DEVICE_CPU);
    ASSERT_EQ(cpu_desc.live_native_buffer_count, 0u);
    ASSERT_EQ(cpu_desc.native_backend_registered, 1);
    ASSERT_EQ(cpu_desc.native_backend_draining, 0);
    ASSERT_EQ(cpu_desc.fallback_route_available, 0);
    ASSERT_EQ(cpu_desc.native_copy_supported, 1);
    ASSERT_EQ(cpu_desc.native_upload_supported, 1);
    ASSERT_EQ(cpu_desc.native_download_supported, 1);
    ASSERT_EQ((int)cpu_desc.auto_route_kind, (int)HALA_DEVICE_ROUTE_HOST_NATIVE);
    ASSERT_TRUE(strcmp(cpu_desc.backend_name, "cpu-host") == 0);

    ASSERT_EQ(hala_device_backend_describe(HALA_DEVICE_CUDA, &cuda_desc), HALA_OK);
    ASSERT_EQ((int)cuda_desc.device_kind, (int)HALA_DEVICE_CUDA);
    ASSERT_EQ(cuda_desc.live_native_buffer_count, 0u);
    ASSERT_EQ(cuda_desc.native_backend_registered, 0);
    ASSERT_EQ(cuda_desc.native_backend_draining, 0);
    ASSERT_EQ(cuda_desc.fallback_route_available, 1);
    ASSERT_EQ(cuda_desc.native_copy_supported, 0);
    ASSERT_EQ(cuda_desc.native_upload_supported, 0);
    ASSERT_EQ(cuda_desc.native_download_supported, 0);
    ASSERT_EQ((int)cuda_desc.auto_route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_TRUE(strcmp(cuda_desc.backend_name, "host-staging-fallback") == 0);
    PASS();
}

TEST(device_backend_descriptor_tracks_native_capabilities_and_live_buffers) {
    hala_device_backend_ops_t ops;
    hala_device_backend_desc_t desc;
    hala_handle_t handle = HALA_HANDLE_NULL;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "fake-cuda-contract";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);

    ASSERT_EQ(hala_device_backend_describe(HALA_DEVICE_CUDA, &desc), HALA_OK);
    ASSERT_EQ(desc.native_backend_registered, 1);
    ASSERT_EQ(desc.native_backend_draining, 0);
    ASSERT_EQ(desc.live_native_buffer_count, 0u);
    ASSERT_EQ(desc.fallback_route_available, 1);
    ASSERT_EQ(desc.native_copy_supported, 1);
    ASSERT_EQ(desc.native_upload_supported, 1);
    ASSERT_EQ(desc.native_download_supported, 1);
    ASSERT_EQ((int)desc.auto_route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_TRUE(strcmp(desc.backend_name, "fake-cuda-contract") == 0);

    handle = hala_device_buffer_new_with_policy(
        20,
        HALA_DEVICE_CUDA,
        8,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));

    ASSERT_EQ(hala_device_backend_describe(HALA_DEVICE_CUDA, &desc), HALA_OK);
    ASSERT_EQ(desc.native_backend_registered, 1);
    ASSERT_EQ(desc.native_backend_draining, 0);
    ASSERT_EQ(desc.live_native_buffer_count, 1u);
    ASSERT_EQ((int)desc.auto_route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);

    hala_handle_release(&handle);
    ASSERT_EQ(hala_device_backend_describe(HALA_DEVICE_CUDA, &desc), HALA_OK);
    ASSERT_EQ(desc.native_backend_registered, 1);
    ASSERT_EQ(desc.native_backend_draining, 0);
    ASSERT_EQ(desc.live_native_buffer_count, 0u);

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    PASS();
}

TEST(device_backend_descriptor_reports_draining_unregister_state) {
    hala_device_backend_ops_t ops;
    hala_device_backend_desc_t desc;
    hala_handle_t handle = HALA_HANDLE_NULL;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "fake-cuda-contract";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);

    handle = hala_device_buffer_new_with_policy(
        36,
        HALA_DEVICE_CUDA,
        5,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));

    ASSERT_EQ(hala_device_backend_describe(HALA_DEVICE_CUDA, &desc), HALA_OK);
    ASSERT_EQ(desc.native_backend_registered, 0);
    ASSERT_EQ(desc.native_backend_draining, 1);
    ASSERT_EQ(desc.live_native_buffer_count, 1u);
    ASSERT_EQ(desc.fallback_route_available, 1);
    ASSERT_EQ(desc.native_copy_supported, 1);
    ASSERT_EQ(desc.native_upload_supported, 1);
    ASSERT_EQ(desc.native_download_supported, 1);
    ASSERT_EQ((int)desc.auto_route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_TRUE(strcmp(desc.backend_name, "fake-cuda-contract") == 0);

    hala_handle_release(&handle);

    ASSERT_EQ(hala_device_backend_describe(HALA_DEVICE_CUDA, &desc), HALA_OK);
    ASSERT_EQ(desc.native_backend_registered, 0);
    ASSERT_EQ(desc.native_backend_draining, 0);
    ASSERT_EQ(desc.live_native_buffer_count, 0u);
    ASSERT_EQ(desc.native_copy_supported, 0);
    ASSERT_EQ(desc.native_upload_supported, 0);
    ASSERT_EQ(desc.native_download_supported, 0);
    ASSERT_EQ((int)desc.auto_route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_TRUE(strcmp(desc.backend_name, "host-staging-fallback") == 0);
    PASS();
}

TEST(device_buffer_handle_exports_stable_descriptor_and_payload_paths) {
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_handle_t owned_handle;
    hala_handle_t shared_handle;
    hala_device_buffer_desc_t desc;
    hala_device_buffer_desc_t shared_desc;
    uint8_t input[64];
    uint8_t output[64];
    size_t active_before;
    size_t bytes_before;
    int i;

    ASSERT_NOT_NULL(lease_mgr);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);

    for (i = 0; i < 64; ++i) {
        input[i] = (uint8_t)(i + 3);
        output[i] = 0u;
    }

    owned_handle = hala_device_buffer_new(64, HALA_DEVICE_CUDA, 3);
    ASSERT_TRUE(!hala_handle_is_null(&owned_handle));
    ASSERT_EQ(hala_handle_validate(&owned_handle, HALA_HANDLE_DEVICE), HALA_OK);

    ASSERT_EQ(hala_device_buffer_describe_handle(&owned_handle, &desc), HALA_OK);
    ASSERT_TRUE(desc.buffer_id != 0u);
    ASSERT_TRUE(desc.lease_id != 0u);
    ASSERT_EQ((int)desc.device_kind, (int)HALA_DEVICE_CUDA);
    ASSERT_EQ(desc.device_id, 3);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_STAGING);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_EQ_I64((int64_t)desc.size, 64);
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 1);
    ASSERT_TRUE(strcmp(desc.backend_name, "host-staging-fallback") == 0);
    ASSERT_TRUE((desc.flags & HALA_BFLAG_STAGING) != 0u);
    ASSERT_TRUE((desc.flags & HALA_BFLAG_CPU_FALLBACK) != 0u);
    ASSERT_TRUE((desc.flags & HALA_BFLAG_HOST_VISIBLE) != 0u);
    ASSERT_EQ((int)desc.ref_count, 1);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + 64u));

    ASSERT_EQ(hala_device_buffer_upload_handle(&owned_handle, input, sizeof(input)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&owned_handle, output, sizeof(output)), HALA_OK);
    ASSERT_TRUE(memcmp(input, output, sizeof(input)) == 0);

    shared_handle = hala_device_buffer_share_handle(&owned_handle);
    ASSERT_TRUE(!hala_handle_is_null(&shared_handle));
    ASSERT_EQ(hala_handle_validate(&shared_handle, HALA_HANDLE_DEVICE), HALA_OK);

    ASSERT_EQ(hala_device_buffer_describe_handle(&shared_handle, &shared_desc), HALA_OK);
    ASSERT_EQ(shared_desc.buffer_id, desc.buffer_id);
    ASSERT_EQ(shared_desc.lease_id, desc.lease_id);
    ASSERT_EQ((int)shared_desc.ref_count, 2);
    ASSERT_EQ((int)shared_desc.route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);

    hala_handle_release(&shared_handle);
    ASSERT_TRUE(hala_handle_is_null(&shared_handle));

    ASSERT_EQ(hala_device_buffer_describe_handle(&owned_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 1);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));

    hala_handle_release(&owned_handle);
    ASSERT_TRUE(hala_handle_is_null(&owned_handle));
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);
    PASS();
}

TEST(device_buffer_shared_handle_survives_owned_handle_release) {
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_handle_t owned_handle;
    hala_handle_t shared_handle;
    hala_device_buffer_desc_t desc;
    uint8_t payload[16];
    uint8_t roundtrip[16];
    size_t active_before;
    size_t bytes_before;
    int i;

    ASSERT_NOT_NULL(lease_mgr);
    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);

    for (i = 0; i < 16; ++i) {
        payload[i] = (uint8_t)(i * 7 + 1);
        roundtrip[i] = 0u;
    }

    owned_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CPU, -1);
    ASSERT_TRUE(!hala_handle_is_null(&owned_handle));

    shared_handle = hala_device_buffer_share_handle(&owned_handle);
    ASSERT_TRUE(!hala_handle_is_null(&shared_handle));

    ASSERT_EQ(hala_device_buffer_describe_handle(&shared_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 2);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_HOST_NATIVE);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + sizeof(payload)));

    hala_handle_release(&owned_handle);
    ASSERT_TRUE(hala_handle_is_null(&owned_handle));

    ASSERT_EQ(hala_device_buffer_describe_handle(&shared_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 1);
    ASSERT_TRUE(strcmp(desc.backend_name, "cpu-host") == 0);
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 0);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));

    ASSERT_EQ(hala_device_buffer_upload_handle(&shared_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&shared_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&shared_handle);
    ASSERT_TRUE(hala_handle_is_null(&shared_handle));
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);
    PASS();
}

TEST(device_buffer_borrowed_handle_does_not_take_ownership) {
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_handle_t owned_handle;
    hala_handle_t borrowed_handle;
    hala_device_buffer_desc_t desc;
    uint8_t payload[8];
    uint8_t roundtrip[8];
    size_t active_before;
    size_t bytes_before;
    int i;

    ASSERT_NOT_NULL(lease_mgr);
    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);

    for (i = 0; i < 8; ++i) {
        payload[i] = (uint8_t)(i + 10);
        roundtrip[i] = 0u;
    }

    owned_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CPU, -1);
    ASSERT_TRUE(!hala_handle_is_null(&owned_handle));
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));

    borrowed_handle = hala_device_buffer_borrow_handle(&owned_handle);
    ASSERT_TRUE(!hala_handle_is_null(&borrowed_handle));
    ASSERT_EQ(hala_handle_validate(&borrowed_handle, HALA_HANDLE_DEVICE), HALA_OK);

    ASSERT_EQ(hala_device_buffer_describe_handle(&borrowed_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 1);

    ASSERT_EQ(hala_device_buffer_upload_handle(&owned_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&borrowed_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&borrowed_handle);
    ASSERT_TRUE(hala_handle_is_null(&borrowed_handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&owned_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 1);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + sizeof(payload)));

    hala_handle_release(&owned_handle);
    ASSERT_TRUE(hala_handle_is_null(&owned_handle));
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);
    PASS();
}

TEST(device_buffer_stale_copy_is_rejected_after_release) {
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_handle_t owned_handle;
    hala_handle_t stale_copy;
    hala_handle_t shared_handle;
    hala_device_buffer_desc_t desc;
    size_t active_before;
    size_t bytes_before;

    ASSERT_NOT_NULL(lease_mgr);
    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);

    owned_handle = hala_device_buffer_new(48, HALA_DEVICE_CPU, -1);
    ASSERT_TRUE(!hala_handle_is_null(&owned_handle));
    stale_copy = owned_handle;
    shared_handle = hala_device_buffer_share_handle(&owned_handle);
    ASSERT_TRUE(!hala_handle_is_null(&shared_handle));
    ASSERT_EQ(hala_handle_validate(&stale_copy, HALA_HANDLE_DEVICE), HALA_OK);

    hala_handle_release(&owned_handle);
    ASSERT_TRUE(hala_handle_is_null(&owned_handle));
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));
    ASSERT_EQ(hala_handle_validate(&stale_copy, HALA_HANDLE_DEVICE), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_device_buffer_describe_handle(&stale_copy, &desc), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_device_buffer_describe_handle(&shared_handle, &desc), HALA_OK);
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(lease_mgr), (int64_t)(active_before + 1u));

    hala_handle_release(&stale_copy);
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));

    hala_handle_release(&shared_handle);
    ASSERT_TRUE(hala_handle_is_null(&shared_handle));
    ASSERT_EQ_I64((int64_t)hala_lease_active_count(lease_mgr), (int64_t)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);
    PASS();
}

TEST(device_buffer_multiple_shared_handles_release_independently) {
    hala_handle_t owned_handle = HALA_HANDLE_NULL;
    hala_handle_t shared_a = HALA_HANDLE_NULL;
    hala_handle_t shared_b = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    uint8_t payload[12];
    uint8_t roundtrip[12];
    int i;

    for (i = 0; i < 12; ++i) {
        payload[i] = (uint8_t)(i + 41);
        roundtrip[i] = 0u;
    }

    owned_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CPU, -1);
    ASSERT_TRUE(!hala_handle_is_null(&owned_handle));

    shared_a = hala_device_buffer_share_handle(&owned_handle);
    shared_b = hala_device_buffer_share_handle(&owned_handle);
    ASSERT_TRUE(!hala_handle_is_null(&shared_a));
    ASSERT_TRUE(!hala_handle_is_null(&shared_b));

    ASSERT_EQ(hala_device_buffer_describe_handle(&owned_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 3);

    hala_handle_release(&shared_a);
    ASSERT_TRUE(hala_handle_is_null(&shared_a));
    ASSERT_EQ(hala_device_buffer_describe_handle(&owned_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 2);

    hala_handle_release(&owned_handle);
    ASSERT_TRUE(hala_handle_is_null(&owned_handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&shared_b, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 1);

    ASSERT_EQ(hala_device_buffer_upload_handle(&shared_b, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&shared_b, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&shared_b);
    ASSERT_TRUE(hala_handle_is_null(&shared_b));
    PASS();
}

TEST(device_buffer_backend_shared_handle_final_release_preserves_zero_refcount) {
    hala_device_backend_ops_t ops;
    hala_handle_t owned_handle = HALA_HANDLE_NULL;
    hala_handle_t shared_handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "fake-cuda-contract";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    g_fake_device_backend_allocate_calls = 0;
    g_fake_device_backend_release_calls = 0;
    g_fake_device_backend_last_release_refcount = 0;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);

    owned_handle = hala_device_buffer_new_with_policy(
        28,
        HALA_DEVICE_CUDA,
        12,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&owned_handle));
    ASSERT_EQ(g_fake_device_backend_allocate_calls, 1);

    shared_handle = hala_device_buffer_share_handle(&owned_handle);
    ASSERT_TRUE(!hala_handle_is_null(&shared_handle));

    ASSERT_EQ(hala_device_buffer_describe_handle(&shared_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_EQ((int)desc.ref_count, 2);

    hala_handle_release(&owned_handle);
    ASSERT_TRUE(hala_handle_is_null(&owned_handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&shared_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.ref_count, 1);
    ASSERT_EQ(g_fake_device_backend_release_calls, 0);

    hala_handle_release(&shared_handle);
    ASSERT_TRUE(hala_handle_is_null(&shared_handle));
    ASSERT_EQ(g_fake_device_backend_release_calls, 1);
    ASSERT_EQ(g_fake_device_backend_last_release_refcount, 0);

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_FALSE(hala_device_backend_is_registered(HALA_DEVICE_CUDA));
    PASS();
}

TEST(device_backend_registration_enables_native_non_host_visible_transfers) {
    hala_handle_t src_handle = HALA_HANDLE_NULL;
    hala_handle_t dst_handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    uint8_t payload[24];
    uint8_t roundtrip[24];
    hala_status_t st;
    int i;

    st = ensure_mock_opencl_backend();
    ASSERT_EQ(st, HALA_OK);
    ASSERT_TRUE(hala_device_backend_is_registered(HALA_DEVICE_OPENCL));
    ASSERT_TRUE(strcmp(hala_device_backend_name(HALA_DEVICE_OPENCL), "mock-opencl") == 0);

    g_mock_opencl_upload_calls = 0;
    g_mock_opencl_download_calls = 0;
    g_mock_opencl_copy_calls = 0;

    for (i = 0; i < 24; ++i) {
        payload[i] = (uint8_t)(i * 3 + 7);
        roundtrip[i] = 0u;
    }

    src_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_OPENCL, 5);
    dst_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_OPENCL, 5);
    ASSERT_TRUE(!hala_handle_is_null(&src_handle));
    ASSERT_TRUE(!hala_handle_is_null(&dst_handle));

    ASSERT_EQ(hala_device_buffer_describe_handle(&src_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.device_kind, (int)HALA_DEVICE_OPENCL);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_DEVICE);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_EQ(desc.host_accessible, 0);
    ASSERT_EQ(desc.cpu_fallback_active, 0);
    ASSERT_TRUE(strcmp(desc.backend_name, "mock-opencl") == 0);
    ASSERT_TRUE((desc.flags & HALA_BFLAG_BACKEND_NATIVE) != 0u);
    ASSERT_TRUE((desc.flags & HALA_BFLAG_HOST_VISIBLE) == 0u);

    ASSERT_EQ(hala_device_buffer_upload_handle(&src_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_copy_handle(&src_handle, &dst_handle, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&dst_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);
    ASSERT_TRUE(g_mock_opencl_upload_calls > 0);
    ASSERT_TRUE(g_mock_opencl_copy_calls > 0);
    ASSERT_TRUE(g_mock_opencl_download_calls > 0);

    hala_handle_release(&dst_handle);
    hala_handle_release(&src_handle);
    PASS();
}

TEST(array_device_buffer_strict_policy_prefers_registered_native_backend) {
    int64_t shape[] = {2, 3};
    double data[] = {1.5, -2.0, 3.25, 4.5, 5.75, -6.0};
    hala_array_t* array = hala_array_from_data(data, 2, shape, HALA_F64);
    hala_handle_t strict_missing = HALA_HANDLE_NULL;
    hala_handle_t native_handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    hala_array_t* restored = NULL;
    hala_status_t st;

    ASSERT_NOT_NULL(array);

    hala_device_backend_unregister(HALA_DEVICE_OPENCL);
    strict_missing = hala_array_to_device_buffer_with_policy(
        array,
        HALA_DEVICE_OPENCL,
        3,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(hala_handle_is_null(&strict_missing));

    st = ensure_mock_opencl_backend();
    ASSERT_EQ(st, HALA_OK);
    g_mock_opencl_upload_calls = 0;
    g_mock_opencl_download_calls = 0;

    native_handle = hala_array_to_device_buffer_with_policy(
        array,
        HALA_DEVICE_OPENCL,
        3,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&native_handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&native_handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.device_kind, (int)HALA_DEVICE_OPENCL);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_DEVICE);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_EQ(desc.host_accessible, 0);
    ASSERT_EQ(desc.cpu_fallback_active, 0);
    ASSERT_TRUE(strcmp(desc.backend_name, "mock-opencl") == 0);

    restored = hala_array_from_device_buffer(&native_handle, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(restored);
    ASSERT_TRUE(g_mock_opencl_upload_calls > 0);
    ASSERT_TRUE(g_mock_opencl_download_calls > 0);
    for (int64_t i = 0; i < restored->size; ++i) {
        ASSERT_NEAR(hala_array_get_f64(restored, i), data[i], 1e-15);
    }

    hala_handle_release(&native_handle);
    hala_array_decref(restored);
    hala_array_decref(array);
    PASS();
}

TEST(array_device_buffer_legacy_gpu_backend_manages_staging_route_when_available) {
    int64_t shape[] = {2, 2};
    double data[] = {2.0, 4.0, 6.0, 8.0};
    hala_array_t* array = hala_array_from_data(data, 2, shape, HALA_F64);
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    hala_array_t* restored = NULL;
    hala_status_t st;

    ASSERT_NOT_NULL(array);

    hala_device_backend_unregister(HALA_DEVICE_DIRECTX);
    st = hala_device_backend_register_legacy_gpu_fallback(HALA_DEVICE_DIRECTX, 0, 4096);
    if (st == HALA_ERR_UNSUPPORTED) {
        hala_array_decref(array);
        PASS();
    }
    ASSERT_EQ(st, HALA_OK);

    handle = hala_array_to_device_buffer_with_policy(
        array,
        HALA_DEVICE_DIRECTX,
        0,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.device_kind, (int)HALA_DEVICE_DIRECTX);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_STAGING);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 0);
    ASSERT_TRUE(strcmp(desc.backend_name, "legacy-gpu-fallback-cache") == 0);

    restored = hala_array_from_device_buffer(&handle, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(restored);
    for (int64_t i = 0; i < restored->size; ++i) {
        ASSERT_NEAR(hala_array_get_f64(restored, i), data[i], 1e-15);
    }

    hala_handle_release(&handle);
    hala_array_decref(restored);
    hala_device_backend_unregister(HALA_DEVICE_DIRECTX);
    hala_array_decref(array);
    PASS();
}

TEST(legacy_gpu_fallback_rejects_reregister_while_live_buffer_exists) {
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    hala_status_t st;
    uint8_t payload[16];
    uint8_t roundtrip[16];
    int i;

    hala_device_backend_unregister(HALA_DEVICE_DIRECTX);
    st = hala_device_backend_register_legacy_gpu_fallback(HALA_DEVICE_DIRECTX, 0, 4096);
    if (st == HALA_ERR_UNSUPPORTED) {
        PASS();
    }
    ASSERT_EQ(st, HALA_OK);

    handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_DIRECTX,
        0,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&handle));

    st = hala_device_backend_register_legacy_gpu_fallback(HALA_DEVICE_DIRECTX, 1, 2048);
    ASSERT_EQ(st, HALA_ERR_STATE);
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_TRUE(strcmp(desc.backend_name, "legacy-gpu-fallback-cache") == 0);

    for (i = 0; i < 16; ++i) {
        payload[i] = (uint8_t)(i * 9 + 2);
        roundtrip[i] = 0u;
    }

    ASSERT_EQ(hala_device_buffer_upload_handle(&handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&handle);
    hala_device_backend_unregister(HALA_DEVICE_DIRECTX);
    PASS();
}

TEST(device_backend_preserves_backend_owned_lease_without_double_tracking) {
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    size_t active_before;
    size_t bytes_before;
    hala_status_t st;

    ASSERT_NOT_NULL(lease_mgr);
    st = ensure_mock_vulkan_backend();
    ASSERT_EQ(st, HALA_OK);

    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);
    g_mock_vulkan_release_calls = 0;

    handle = hala_device_buffer_new(40, HALA_DEVICE_VULKAN, 9);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_TRUE(desc.lease_id != 0u);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_DEVICE);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_BACKEND_NATIVE);
    ASSERT_TRUE(strcmp(desc.backend_name, "mock-vulkan-owned-lease") == 0);
    ASSERT_EQ(desc.host_accessible, 0);
    ASSERT_EQ(desc.cpu_fallback_active, 0);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + 40u));

    hala_handle_release(&handle);
    ASSERT_TRUE(hala_handle_is_null(&handle));
    ASSERT_EQ(g_mock_vulkan_release_calls, 1);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);
    PASS();
}

TEST(device_backend_failed_allocate_releases_backend_lease_before_staging_fallback) {
    hala_lease_mgr_t* lease_mgr = hala_global_lease_manager();
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_device_buffer_desc_t desc;
    size_t active_before;
    size_t bytes_before;
    hala_status_t st;

    ASSERT_NOT_NULL(lease_mgr);
    st = ensure_mock_directx_backend();
    ASSERT_EQ(st, HALA_OK);

    active_before = hala_lease_active_count(lease_mgr);
    bytes_before = hala_lease_total_bytes(lease_mgr);
    g_mock_directx_release_calls = 0;

    handle = hala_device_buffer_new(56, HALA_DEVICE_DIRECTX, 4);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_STAGING);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 1);
    ASSERT_TRUE(strcmp(desc.backend_name, "host-staging-fallback") == 0);
    ASSERT_EQ(g_mock_directx_release_calls, 1);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)(active_before + 1u));
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)(bytes_before + 56u));

    hala_handle_release(&handle);
    ASSERT_TRUE(hala_handle_is_null(&handle));
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), (int)active_before);
    ASSERT_EQ_I64((int64_t)hala_lease_total_bytes(lease_mgr), (int64_t)bytes_before);
    PASS();
}

TEST(device_buffer_copy_moves_payload_between_host_visible_buffers) {
    hala_handle_t src_handle = HALA_HANDLE_NULL;
    hala_handle_t dst_handle = HALA_HANDLE_NULL;
    uint8_t payload[32];
    uint8_t roundtrip[32];
    int i;

    for (i = 0; i < 32; ++i) {
        payload[i] = (uint8_t)(i * 5 + 1);
        roundtrip[i] = 0u;
    }

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    src_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CPU, -1);
    dst_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CUDA, 0);
    ASSERT_TRUE(!hala_handle_is_null(&src_handle));
    ASSERT_TRUE(!hala_handle_is_null(&dst_handle));

    ASSERT_EQ(hala_device_buffer_upload_handle(&src_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_copy_handle(&src_handle, &dst_handle, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_download_handle(&dst_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&dst_handle);
    hala_handle_release(&src_handle);
    PASS();
}

TEST(device_buffer_host_transfer_rejects_non_host_visible_endpoint) {
    hala_handle_t src_handle = HALA_HANDLE_NULL;
    hala_handle_t dst_handle = HALA_HANDLE_NULL;
    hala_device_buffer_t* dst = NULL;
    uint8_t payload[16];
    uint8_t roundtrip[16];
    int i;

    for (i = 0; i < 16; ++i) {
        payload[i] = (uint8_t)(i + 21);
        roundtrip[i] = 0u;
    }

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    src_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CPU, -1);
    dst_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CUDA, 2);
    ASSERT_TRUE(!hala_handle_is_null(&src_handle));
    ASSERT_TRUE(!hala_handle_is_null(&dst_handle));

    dst = (hala_device_buffer_t*)hala_handle_deref(&dst_handle, HALA_HANDLE_DEVICE);
    ASSERT_NOT_NULL(dst);
    dst->flags &= ~(HALA_BFLAG_HOST_VISIBLE | HALA_BFLAG_CPU_FALLBACK);

    ASSERT_EQ(hala_device_buffer_upload_handle(&src_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_copy_handle(&src_handle, &dst_handle, sizeof(payload)), HALA_ERR_UNSUPPORTED);
    ASSERT_EQ(hala_device_buffer_download_handle(&dst_handle, roundtrip, sizeof(roundtrip)), HALA_ERR_UNSUPPORTED);

    hala_handle_release(&dst_handle);
    hala_handle_release(&src_handle);
    PASS();
}

TEST(device_buffer_copy_uploads_host_visible_source_into_native_backend_buffer) {
    hala_handle_t src_handle = HALA_HANDLE_NULL;
    hala_handle_t dst_handle = HALA_HANDLE_NULL;
    uint8_t payload[20];
    uint8_t roundtrip[20];
    hala_status_t st;
    int i;

    st = ensure_mock_opencl_backend();
    ASSERT_EQ(st, HALA_OK);

    g_mock_opencl_upload_calls = 0;
    g_mock_opencl_download_calls = 0;
    g_mock_opencl_copy_calls = 0;

    for (i = 0; i < 20; ++i) {
        payload[i] = (uint8_t)(i * 4 + 3);
        roundtrip[i] = 0u;
    }

    src_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CPU, -1);
    dst_handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_OPENCL,
        6,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&src_handle));
    ASSERT_TRUE(!hala_handle_is_null(&dst_handle));

    ASSERT_EQ(hala_device_buffer_upload_handle(&src_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(hala_device_buffer_copy_handle(&src_handle, &dst_handle, sizeof(payload)), HALA_OK);
    ASSERT_EQ(g_mock_opencl_upload_calls, 1);
    ASSERT_EQ(g_mock_opencl_copy_calls, 0);

    ASSERT_EQ(hala_device_buffer_download_handle(&dst_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_EQ(g_mock_opencl_download_calls, 1);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&dst_handle);
    hala_handle_release(&src_handle);
    PASS();
}

TEST(device_buffer_copy_downloads_native_source_into_host_visible_destination) {
    hala_handle_t src_handle = HALA_HANDLE_NULL;
    hala_handle_t dst_handle = HALA_HANDLE_NULL;
    uint8_t payload[20];
    uint8_t roundtrip[20];
    hala_status_t st;
    int i;

    st = ensure_mock_opencl_backend();
    ASSERT_EQ(st, HALA_OK);

    g_mock_opencl_upload_calls = 0;
    g_mock_opencl_download_calls = 0;
    g_mock_opencl_copy_calls = 0;

    for (i = 0; i < 20; ++i) {
        payload[i] = (uint8_t)(i * 5 + 5);
        roundtrip[i] = 0u;
    }

    src_handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_OPENCL,
        6,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    dst_handle = hala_device_buffer_new(sizeof(payload), HALA_DEVICE_CPU, -1);
    ASSERT_TRUE(!hala_handle_is_null(&src_handle));
    ASSERT_TRUE(!hala_handle_is_null(&dst_handle));

    ASSERT_EQ(hala_device_buffer_upload_handle(&src_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(g_mock_opencl_upload_calls, 1);

    ASSERT_EQ(hala_device_buffer_copy_handle(&src_handle, &dst_handle, sizeof(payload)), HALA_OK);
    ASSERT_EQ(g_mock_opencl_copy_calls, 0);
    ASSERT_EQ(g_mock_opencl_download_calls, 1);

    ASSERT_EQ(hala_device_buffer_download_handle(&dst_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&dst_handle);
    hala_handle_release(&src_handle);
    PASS();
}

TEST(device_buffer_copy_falls_back_when_native_copy_is_unsupported) {
    hala_device_backend_ops_t ops;
    hala_handle_t src_handle = HALA_HANDLE_NULL;
    hala_handle_t dst_handle = HALA_HANDLE_NULL;
    uint8_t payload[24];
    uint8_t roundtrip[24];
    int i;

    memset(&ops, 0, sizeof(ops));
    ops.backend_name = "fake-cuda-copy-fallback";
    ops.allocate = fake_device_backend_allocate;
    ops.release = fake_device_backend_release;
    ops.copy = fake_device_backend_copy_unsupported;
    ops.upload = fake_device_backend_upload;
    ops.download = fake_device_backend_download;

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    ASSERT_EQ(hala_device_backend_register(HALA_DEVICE_CUDA, &ops, NULL), HALA_OK);

    g_fake_device_backend_upload_calls = 0;
    g_fake_device_backend_download_calls = 0;
    g_fake_device_backend_copy_calls = 0;
    g_fake_device_backend_copy_unsupported_calls = 0;

    for (i = 0; i < 24; ++i) {
        payload[i] = (uint8_t)(i + 31);
        roundtrip[i] = 0u;
    }

    src_handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_CUDA,
        4,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    dst_handle = hala_device_buffer_new_with_policy(
        sizeof(payload),
        HALA_DEVICE_CUDA,
        5,
        HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND);
    ASSERT_TRUE(!hala_handle_is_null(&src_handle));
    ASSERT_TRUE(!hala_handle_is_null(&dst_handle));

    ASSERT_EQ(hala_device_buffer_upload_handle(&src_handle, payload, sizeof(payload)), HALA_OK);
    ASSERT_EQ(g_fake_device_backend_upload_calls, 1);

    ASSERT_EQ(hala_device_buffer_copy_handle(&src_handle, &dst_handle, sizeof(payload)), HALA_OK);
    ASSERT_EQ(g_fake_device_backend_copy_calls, 0);
    ASSERT_EQ(g_fake_device_backend_copy_unsupported_calls, 1);
    ASSERT_EQ(g_fake_device_backend_upload_calls, 2);
    ASSERT_EQ(g_fake_device_backend_download_calls, 1);

    ASSERT_EQ(hala_device_buffer_download_handle(&dst_handle, roundtrip, sizeof(roundtrip)), HALA_OK);
    ASSERT_EQ(g_fake_device_backend_download_calls, 2);
    ASSERT_TRUE(memcmp(payload, roundtrip, sizeof(payload)) == 0);

    hala_handle_release(&dst_handle);
    hala_handle_release(&src_handle);
    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    PASS();
}

TEST(view_object_tracks_parent_refcount_and_descriptor_metadata) {
    int64_t shape[] = {2, 3};
    double data[] = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0};
    hala_array_t* base = hala_array_from_data(data, 2, shape, HALA_F64);
    hala_dense_desc_t desc;
    hala_view_t view;
    int64_t idx[] = {1, 2};
    double* value_ptr;

    ASSERT_NOT_NULL(base);
    desc = hala_dense_desc_create(base->data, HALA_SCALAR_F64, 2, shape);

    ASSERT_EQ(base->refcount, 1);
    view = hala_view_create(&desc, base->data, &base->refcount);
    ASSERT_TRUE(hala_view_is_valid(&view));
    ASSERT_TRUE(view.view_id != 0u);
    ASSERT_TRUE(view.base_data == base->data);
    ASSERT_EQ(base->refcount, 2);
    ASSERT_EQ_I64(view.desc.shape[0], 2);
    ASSERT_EQ_I64(view.desc.shape[1], 3);
    ASSERT_EQ((view.desc.flags & HALA_TFLAG_OWNS_DATA), 0u);

    value_ptr = (double*)hala_dense_desc_ptr_at(&view.desc, idx);
    ASSERT_NOT_NULL(value_ptr);
    ASSERT_NEAR(*value_ptr, 6.0, 1e-15);

    hala_view_release(&view);
    ASSERT_FALSE(hala_view_is_valid(&view));
    ASSERT_EQ(base->refcount, 1);

    hala_array_decref(base);
    PASS();
}

TEST(batch_layout_exposes_uniform_dense_descriptors_and_bounds) {
    int64_t shape[] = {2, 2};
    double payload[] = {
        1.0, 2.0, 3.0, 4.0,
        5.0, 6.0, 7.0, 8.0,
        9.0, 10.0, 11.0, 12.0
    };
    hala_batch_layout_t layout = hala_batch_layout_create(
        HALA_SCALAR_F64, 2, shape, 3, payload);
    hala_dense_desc_t middle;
    int64_t idx[] = {1, 0};
    double* value_ptr;

    ASSERT_EQ(hala_batch_layout_validate(&layout), HALA_OK);
    ASSERT_EQ_I64(layout.batch_size, 3);
    ASSERT_EQ_I64(layout.batch_stride, (int64_t)(4 * sizeof(double)));
    ASSERT_TRUE(layout.base_data == payload);
    ASSERT_TRUE(layout.device_kind == HALA_DEVICE_CPU);
    ASSERT_EQ(layout.device_id, -1);
    ASSERT_TRUE(hala_batch_layout_get(&layout, 0) == payload);
    ASSERT_TRUE(hala_batch_layout_get(&layout, 1) == payload + 4);
    ASSERT_TRUE(hala_batch_layout_get(&layout, 3) == NULL);

    middle = hala_batch_layout_desc_at(&layout, 1);
    ASSERT_TRUE(middle.data == payload + 4);
    ASSERT_EQ_I64(middle.shape[0], 2);
    ASSERT_EQ_I64(middle.shape[1], 2);
    ASSERT_TRUE(hala_dense_desc_is_contiguous(&middle));

    value_ptr = (double*)hala_dense_desc_ptr_at(&middle, idx);
    ASSERT_NOT_NULL(value_ptr);
    ASSERT_NEAR(*value_ptr, 7.0, 1e-15);

    PASS();
}

TEST(batch_layout_validate_rejects_missing_buffer_and_non_positive_batch) {
    int64_t shape[] = {4};
    hala_batch_layout_t missing_buffer = hala_batch_layout_create(
        HALA_SCALAR_F64, 1, shape, 2, NULL);
    hala_batch_layout_t empty_batch = hala_batch_layout_create(
        HALA_SCALAR_F64, 1, shape, 0, shape);

    ASSERT_EQ(hala_batch_layout_validate(&missing_buffer), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_batch_layout_validate(&empty_batch), HALA_ERR_SHAPE);

    PASS();
}

TEST(array_device_buffer_roundtrip_preserves_f64_payload_and_descriptor) {
    int64_t shape[] = {2, 3};
    double data[] = {1.5, -2.0, 3.25, 4.5, 5.75, -6.0};
    hala_array_t* array = hala_array_from_data(data, 2, shape, HALA_F64);
    hala_handle_t handle;
    hala_device_buffer_desc_t desc;
    hala_array_t* restored;

    ASSERT_NOT_NULL(array);

    hala_device_backend_unregister(HALA_DEVICE_CUDA);
    handle = hala_array_to_device_buffer(array, HALA_DEVICE_CUDA, 1);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_device_buffer_describe_handle(&handle, &desc), HALA_OK);
    ASSERT_EQ((int)desc.device_kind, (int)HALA_DEVICE_CUDA);
    ASSERT_EQ((int)desc.mem_type, (int)HALA_DEV_MEM_STAGING);
    ASSERT_EQ((int)desc.route_kind, (int)HALA_DEVICE_ROUTE_STAGING_FALLBACK);
    ASSERT_EQ_I64((int64_t)desc.size, hala_array_nbytes(array));
    ASSERT_EQ(desc.host_accessible, 1);
    ASSERT_EQ(desc.cpu_fallback_active, 1);

    restored = hala_array_from_device_buffer(&handle, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(restored);
    ASSERT_EQ_I64(restored->size, array->size);
    for (int64_t i = 0; i < array->size; ++i) {
        ASSERT_NEAR(hala_array_get_f64(restored, i), data[i], 1e-15);
    }

    hala_handle_release(&handle);
    hala_array_decref(restored);
    hala_array_decref(array);
    PASS();
}

TEST(array_device_buffer_bridge_materializes_non_contiguous_views) {
    int64_t shape[] = {2, 3};
    double data[] = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0};
    hala_array_t* base = hala_array_from_data(data, 2, shape, HALA_F64);
    hala_array_t* transposed = hala_array_transpose(base, NULL);
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_array_t* target_base = hala_array_zeros(2, shape, HALA_F64);
    hala_array_t* target_view = NULL;
    double value = 0.0;

    ASSERT_NOT_NULL(base);
    ASSERT_NOT_NULL(transposed);
    ASSERT_NOT_NULL(target_base);

    handle = hala_device_buffer_new((size_t)hala_array_nbytes(transposed), HALA_DEVICE_CPU, -1);
    ASSERT_TRUE(!hala_handle_is_null(&handle));
    ASSERT_EQ(hala_array_upload_to_device_buffer(transposed, &handle), HALA_OK);

    target_view = hala_array_transpose(target_base, NULL);
    ASSERT_NOT_NULL(target_view);
    ASSERT_EQ(hala_array_download_from_device_buffer(target_view, &handle), HALA_OK);

    {
        int64_t idx00[] = {0, 0};
        int64_t idx01[] = {0, 1};
        int64_t idx10[] = {1, 0};
        int64_t idx11[] = {1, 1};
        int64_t idx20[] = {2, 0};
        int64_t idx21[] = {2, 1};
        hala_array_get_scalar(target_view, idx00, &value); ASSERT_NEAR(value, 1.0, 1e-15);
        hala_array_get_scalar(target_view, idx01, &value); ASSERT_NEAR(value, 4.0, 1e-15);
        hala_array_get_scalar(target_view, idx10, &value); ASSERT_NEAR(value, 2.0, 1e-15);
        hala_array_get_scalar(target_view, idx11, &value); ASSERT_NEAR(value, 5.0, 1e-15);
        hala_array_get_scalar(target_view, idx20, &value); ASSERT_NEAR(value, 3.0, 1e-15);
        hala_array_get_scalar(target_view, idx21, &value); ASSERT_NEAR(value, 6.0, 1e-15);
    }

    hala_handle_release(&handle);
    hala_array_decref(target_view);
    hala_array_decref(target_base);
    hala_array_decref(transposed);
    hala_array_decref(base);
    PASS();
}

int main(void) {
    hala_init();

    TEST_SUITE_BEGIN("hala_core");

    RUN_TEST(array_empty);
    RUN_TEST(array_zeros);
    RUN_TEST(array_ones);
    RUN_TEST(array_arange);
    RUN_TEST(array_linspace);
    RUN_TEST(array_empty_rejects_negative_shape);
    RUN_TEST(array_eye);
    RUN_TEST(array_copy);
    RUN_TEST(array_reshape);
    RUN_TEST(array_reshape_infers_single_negative_dimension);
    RUN_TEST(array_reshape_rejects_invalid_negative_inference);
    RUN_TEST(array_transpose);
    RUN_TEST(array_slice);
    RUN_TEST(add_arrays);
    RUN_TEST(matmul_2x2);
    RUN_TEST(sum_reduce);
    RUN_TEST(broadcast_add);
    RUN_TEST(unary_ops);
    RUN_TEST(dtype_promotion);
    RUN_TEST(device_buffer_uses_global_device_lease_manager);
    RUN_TEST(device_buffer_strict_policy_requires_backend_for_non_cpu_routes);
    RUN_TEST(device_buffer_force_staging_policy_overrides_registered_backend);
    RUN_TEST(device_buffer_registered_backend_routes_non_host_visible_transfers);
    RUN_TEST(device_backend_unregister_keeps_live_native_buffers_safe);
    RUN_TEST(device_backend_can_be_replaced_after_last_native_buffer_releases);
    RUN_TEST(device_backend_descriptor_reports_cpu_and_fallback_routes);
    RUN_TEST(device_backend_descriptor_tracks_native_capabilities_and_live_buffers);
    RUN_TEST(device_backend_descriptor_reports_draining_unregister_state);
    RUN_TEST(device_buffer_handle_exports_stable_descriptor_and_payload_paths);
    RUN_TEST(device_buffer_shared_handle_survives_owned_handle_release);
    RUN_TEST(device_buffer_borrowed_handle_does_not_take_ownership);
    RUN_TEST(device_buffer_stale_copy_is_rejected_after_release);
    RUN_TEST(device_buffer_multiple_shared_handles_release_independently);
    RUN_TEST(device_buffer_backend_shared_handle_final_release_preserves_zero_refcount);
    RUN_TEST(device_backend_registration_enables_native_non_host_visible_transfers);
    RUN_TEST(device_backend_preserves_backend_owned_lease_without_double_tracking);
    RUN_TEST(device_backend_failed_allocate_releases_backend_lease_before_staging_fallback);
    RUN_TEST(device_buffer_copy_moves_payload_between_host_visible_buffers);
    RUN_TEST(device_buffer_host_transfer_rejects_non_host_visible_endpoint);
    RUN_TEST(device_buffer_copy_uploads_host_visible_source_into_native_backend_buffer);
    RUN_TEST(device_buffer_copy_downloads_native_source_into_host_visible_destination);
    RUN_TEST(device_buffer_copy_falls_back_when_native_copy_is_unsupported);
    RUN_TEST(view_object_tracks_parent_refcount_and_descriptor_metadata);
    RUN_TEST(batch_layout_exposes_uniform_dense_descriptors_and_bounds);
    RUN_TEST(batch_layout_validate_rejects_missing_buffer_and_non_positive_batch);
    RUN_TEST(array_device_buffer_roundtrip_preserves_f64_payload_and_descriptor);
    RUN_TEST(array_device_buffer_strict_policy_prefers_registered_native_backend);
    RUN_TEST(array_device_buffer_legacy_gpu_backend_manages_staging_route_when_available);
    RUN_TEST(legacy_gpu_fallback_rejects_reregister_while_live_buffer_exists);
    RUN_TEST(array_device_buffer_bridge_materializes_non_contiguous_views);
    RUN_TEST(simd_detection);

    TEST_SUITE_END();

    hala_shutdown();
    return g_tests_failed > 0 ? 1 : 0;
}
