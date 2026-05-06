/**
 * test_abi.c - Tests for HaLa Cross-Language ABI & Object Lifecycle
 *
 * Validates Topic 02 frozen assets: handle model, ownership rules,
 * version signature, release responsibility, FFI conversion table.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala.h"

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
        printf(" FAIL (line %d: %lld != %lld)\n", __LINE__, \
               (long long)(a), (long long)(b)); \
        tests_failed++; return; \
    } \
} while(0)

#define ASSERT_TRUE(x) do { \
    if (!(x)) { \
        printf(" FAIL (line %d)\n", __LINE__); \
        tests_failed++; return; \
    } \
} while(0)

#define ASSERT_NOT_NULL(x) ASSERT_TRUE((x) != NULL)

/* ── ABI info ── */
TEST(abi_info_valid) {
    const hala_abi_info_t* info = hala_abi_info();
    ASSERT_NOT_NULL(info);
    ASSERT_EQ(info->magic, HALA_HANDLE_MAGIC);
    ASSERT_EQ(info->abi_version, HALA_ABI_VERSION_PACKED);
    ASSERT_EQ(info->pointer_size, sizeof(void*));
    ASSERT_EQ(info->alignment, HALA_ALIGNMENT);
    ASSERT_NOT_NULL(info->compiler);
}

TEST(abi_self_compat) {
    const hala_abi_info_t* info = hala_abi_info();
    ASSERT_EQ(hala_abi_check_compat(info), HALA_OK);
}

TEST(abi_null_check) {
    ASSERT_EQ(hala_abi_check_compat(NULL), HALA_ERR_NULL_PTR);
}

TEST(abi_bad_magic) {
    hala_abi_info_t fake = *hala_abi_info();
    fake.magic = 0xDEADBEEF;
    ASSERT_EQ(hala_abi_check_compat(&fake), HALA_ERR_ABI);
}

TEST(abi_bad_major) {
    hala_abi_info_t fake = *hala_abi_info();
    fake.abi_version = ((HALA_ABI_VERSION_MAJOR + 1) << 24);
    ASSERT_EQ(hala_abi_check_compat(&fake), HALA_ERR_ABI);
}

/* ── Handle create/validate/deref ── */
TEST(handle_create_owned) {
    int dummy = 42;
    hala_handle_t h = hala_handle_create(HALA_HANDLE_CONTEXT, &dummy);
    ASSERT_EQ(h.magic, HALA_HANDLE_MAGIC);
    ASSERT_EQ(h.type_tag, (uint16_t)HALA_HANDLE_CONTEXT);
    ASSERT_EQ(h.ownership, (uint8_t)HALA_OWN_OWNED);
    ASSERT_TRUE(h.ptr == &dummy);

    ASSERT_EQ(hala_handle_validate(&h, HALA_HANDLE_CONTEXT), HALA_OK);
    ASSERT_EQ(hala_handle_validate(&h, HALA_HANDLE_GRAPH), HALA_ERR_INVALID_ARG);

    void* p = hala_handle_deref(&h, HALA_HANDLE_CONTEXT);
    ASSERT_TRUE(p == &dummy);

    void* p2 = hala_handle_deref(&h, HALA_HANDLE_GRAPH);
    ASSERT_TRUE(p2 == NULL);

    /* Don't release - dummy is stack-allocated */
    memset(&h, 0, sizeof(h));
}

TEST(handle_borrow) {
    int dummy = 99;
    hala_handle_t h = hala_handle_borrow(HALA_HANDLE_CONTEXT, &dummy);
    ASSERT_EQ(h.ownership, (uint8_t)HALA_OWN_BORROWED);
    ASSERT_TRUE(!hala_handle_is_null(&h));

    /* Release borrowed handle should just invalidate */
    hala_handle_release(&h);
    ASSERT_TRUE(hala_handle_is_null(&h));
}

TEST(handle_shared) {
    volatile int32_t rc = 0;
    int* data = (int*)hala_alloc(sizeof(int));
    *data = 123;

    hala_handle_t h1 = hala_handle_share(HALA_HANDLE_CONTEXT, data, &rc);
    ASSERT_EQ(rc, 1);

    hala_handle_t h2 = hala_handle_share(HALA_HANDLE_CONTEXT, data, &rc);
    ASSERT_EQ(rc, 2);

    /* Release h1: rc should drop to 1, data still alive */
    hala_handle_release(&h1);
    ASSERT_EQ(rc, 1);
    ASSERT_TRUE(hala_handle_is_null(&h1));

    /* Release h2: rc drops to 0, data freed */
    hala_handle_release(&h2);
    ASSERT_EQ(rc, 0);
}

TEST(handle_null_check) {
    hala_handle_t h;
    memset(&h, 0, sizeof(h));
    ASSERT_TRUE(hala_handle_is_null(&h));
    ASSERT_TRUE(hala_handle_is_null(NULL));

    int dummy = 1;
    h = hala_handle_create(HALA_HANDLE_CONTEXT, &dummy);
    ASSERT_TRUE(!hala_handle_is_null(&h));
    memset(&h, 0, sizeof(h));
}

TEST(handle_stale_copy_is_rejected_after_release) {
    int* data = (int*)hala_alloc(sizeof(int));
    hala_handle_t live;
    hala_handle_t stale_copy;

    ASSERT_NOT_NULL(data);
    *data = 17;

    live = hala_handle_create(HALA_HANDLE_CONTEXT, data);
    stale_copy = live;
    ASSERT_EQ(hala_handle_validate(&live, HALA_HANDLE_CONTEXT), HALA_OK);
    ASSERT_EQ(hala_handle_validate(&stale_copy, HALA_HANDLE_CONTEXT), HALA_OK);

    hala_handle_release(&live);
    ASSERT_TRUE(hala_handle_is_null(&live));
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));
    ASSERT_EQ(hala_handle_validate(&stale_copy, HALA_HANDLE_CONTEXT), HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(hala_handle_deref(&stale_copy, HALA_HANDLE_CONTEXT) == NULL);

    hala_handle_release(&stale_copy);
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));
}

TEST(borrowed_handle_stale_copy_is_rejected_after_release) {
    int dummy = 31;
    hala_handle_t borrowed = hala_handle_borrow(HALA_HANDLE_GRAPH, &dummy);
    hala_handle_t stale_copy = borrowed;

    ASSERT_EQ(hala_handle_validate(&borrowed, HALA_HANDLE_GRAPH), HALA_OK);
    ASSERT_EQ(hala_handle_validate(&stale_copy, HALA_HANDLE_GRAPH), HALA_OK);

    hala_handle_release(&borrowed);
    ASSERT_TRUE(hala_handle_is_null(&borrowed));
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));
    ASSERT_EQ(hala_handle_validate(&stale_copy, HALA_HANDLE_GRAPH), HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(dummy == 31);

    hala_handle_release(&stale_copy);
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));
}

/* ── Handle type names ── */
TEST(handle_type_names) {
    ASSERT_TRUE(strcmp(hala_handle_type_name(HALA_HANDLE_ARRAY), "array") == 0);
    ASSERT_TRUE(strcmp(hala_handle_type_name(HALA_HANDLE_PLUGIN), "plugin") == 0);
    ASSERT_TRUE(strcmp(hala_handle_type_name(HALA_HANDLE_INVALID), "invalid") == 0);
}

/* ── Destructor registry ── */
static int g_dtor_called = 0;
static const hala_handle_type_t k_runtime_shutdown_user_handle_type =
    (hala_handle_type_t)(HALA_HANDLE_USER + 1);
static void test_destructor(void* ptr) {
    g_dtor_called = 1;
    hala_free(ptr);
}

TEST(destructor_registry) {
    /* Register for a user type */
    int rc = hala_handle_register_destructor(HALA_HANDLE_USER, test_destructor);
    ASSERT_EQ(rc, 0);

    /* Double register should fail */
    rc = hala_handle_register_destructor(HALA_HANDLE_USER, test_destructor);
    ASSERT_EQ(rc, -1);

    /* Create and release with custom destructor */
    g_dtor_called = 0;
    int* data = (int*)hala_alloc(sizeof(int));
    *data = 777;
    hala_handle_t h = hala_handle_create(HALA_HANDLE_USER, data);
    hala_handle_release(&h);
    ASSERT_EQ(g_dtor_called, 1);
    ASSERT_TRUE(hala_handle_is_null(&h));
}

TEST(shared_handle_stale_copy_rejects_generation_but_independent_handle_survives) {
    volatile int32_t rc = 0;
    int* data = (int*)hala_alloc(sizeof(int));
    hala_handle_t shared_one;
    hala_handle_t stale_copy;
    hala_handle_t shared_two;

    ASSERT_NOT_NULL(data);
    *data = 123;

    shared_one = hala_handle_share(HALA_HANDLE_CONTEXT, data, &rc);
    ASSERT_EQ(rc, 1);
    stale_copy = shared_one;
    shared_two = hala_handle_share(HALA_HANDLE_CONTEXT, data, &rc);
    ASSERT_EQ(rc, 2);

    hala_handle_release(&shared_one);
    ASSERT_EQ(rc, 1);
    ASSERT_TRUE(hala_handle_is_null(&shared_one));
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));
    ASSERT_EQ(hala_handle_validate(&stale_copy, HALA_HANDLE_CONTEXT), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_handle_validate(&shared_two, HALA_HANDLE_CONTEXT), HALA_OK);

    hala_handle_release(&stale_copy);
    ASSERT_TRUE(hala_handle_is_null(&stale_copy));

    hala_handle_release(&shared_two);
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(hala_handle_is_null(&shared_two));
}

TEST(handle_generation_registry_scales_beyond_legacy_fixed_capacity) {
    enum { HANDLE_COUNT = 5000 };
    hala_handle_t* handles = (hala_handle_t*)hala_calloc(HANDLE_COUNT, sizeof(*handles));
    int dummy = 7;

    ASSERT_NOT_NULL(handles);

    for (int i = 0; i < HANDLE_COUNT; ++i) {
        handles[i] = hala_handle_borrow(HALA_HANDLE_CONTEXT, &dummy);
        ASSERT_TRUE(!hala_handle_is_null(&handles[i]));
        ASSERT_EQ(hala_handle_validate(&handles[i], HALA_HANDLE_CONTEXT), HALA_OK);
    }

    for (int i = 0; i < HANDLE_COUNT; ++i) {
        hala_handle_release(&handles[i]);
        ASSERT_TRUE(hala_handle_is_null(&handles[i]));
    }

    hala_free(handles);
}

TEST(handle_release_after_runtime_shutdown_preserves_registered_destructors) {
    hala_handle_t handle;
    int* data;
    int rc = hala_handle_register_destructor(
        k_runtime_shutdown_user_handle_type, test_destructor);
    ASSERT_EQ(rc, 0);

    g_dtor_called = 0;
    data = (int*)hala_alloc(sizeof(int));
    ASSERT_NOT_NULL(data);
    *data = 314;

    handle = hala_handle_create(k_runtime_shutdown_user_handle_type, data);
    ASSERT_TRUE(!hala_handle_is_null(&handle));

    hala_runtime_shutdown();
    hala_handle_release(&handle);
    ASSERT_EQ(g_dtor_called, 1);
    ASSERT_TRUE(hala_handle_is_null(&handle));

    hala_runtime_init();
}

/* ── FFI type table ── */
TEST(ffi_type_info) {
    ASSERT_TRUE(hala_ffi_type_count() > 0);

    const hala_ffi_type_desc_t* f32 = hala_ffi_type_info(HALA_FFI_FLOAT32);
    ASSERT_NOT_NULL(f32);
    ASSERT_EQ(f32->size, 4);
    ASSERT_TRUE(strcmp(f32->name, "float32") == 0);
    ASSERT_TRUE(strcmp(f32->c_type, "float") == 0);
    ASSERT_TRUE(strcmp(f32->rust_type, "f32") == 0);

    const hala_ffi_type_desc_t* handle = hala_ffi_type_info(HALA_FFI_HANDLE);
    ASSERT_NOT_NULL(handle);
    ASSERT_TRUE(strcmp(handle->name, "handle") == 0);

    /* Out of range */
    ASSERT_TRUE(hala_ffi_type_info((hala_ffi_type_t)999) == NULL);
}

TEST(ffi_type_completeness) {
    /* Every type in the enum should have a valid entry */
    for (int i = 0; i < hala_ffi_type_count(); i++) {
        const hala_ffi_type_desc_t* desc = hala_ffi_type_info((hala_ffi_type_t)i);
        ASSERT_NOT_NULL(desc);
        ASSERT_NOT_NULL(desc->name);
        ASSERT_NOT_NULL(desc->c_type);
        ASSERT_NOT_NULL(desc->rust_type);
        ASSERT_NOT_NULL(desc->python_type);
    }
}

TEST(device_handle_release_lazy_init_releases_device_buffer_lease) {
    hala_handle_t handle;
    hala_lease_mgr_t* lease_mgr;

    /* Simulate direct FFI consumers that allocate/release handles without
       explicitly entering the full runtime init path first. */
    hala_runtime_shutdown();

    handle = hala_device_buffer_new(24, HALA_DEVICE_CUDA, 0);
    ASSERT_TRUE(!hala_handle_is_null(&handle));

    lease_mgr = hala_global_lease_manager();
    ASSERT_NOT_NULL(lease_mgr);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), 1);

    hala_handle_release(&handle);
    ASSERT_TRUE(hala_handle_is_null(&handle));
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), 0);

    /* Restore the normal test environment for the final runtime shutdown. */
    hala_runtime_init();
}

TEST(device_handle_release_after_runtime_shutdown_preserves_active_lease_manager) {
    hala_handle_t handle;
    hala_lease_mgr_t* lease_mgr;

    handle = hala_device_buffer_new(48, HALA_DEVICE_CUDA, 1);
    ASSERT_TRUE(!hala_handle_is_null(&handle));

    lease_mgr = hala_global_lease_manager();
    ASSERT_NOT_NULL(lease_mgr);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), 1);

    hala_runtime_shutdown();

    lease_mgr = hala_global_lease_manager();
    ASSERT_NOT_NULL(lease_mgr);
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), 1);

    hala_handle_release(&handle);
    ASSERT_TRUE(hala_handle_is_null(&handle));
    ASSERT_EQ((int)hala_lease_active_count(lease_mgr), 0);

    hala_runtime_init();
}

TEST(array_handle_release_tracks_refcount_and_borrow_semantics) {
    int64_t shape[2] = {2, 2};
    hala_array_t* array = hala_array_ones(2, shape, HALA_F64);
    hala_handle_t shared;
    hala_handle_t borrowed;
    hala_array_t* shared_view;

    ASSERT_NOT_NULL(array);
    ASSERT_EQ(array->refcount, 1);

    shared = hala_array_share(array);
    ASSERT_TRUE(!hala_handle_is_null(&shared));
    ASSERT_EQ(array->refcount, 2);
    ASSERT_TRUE(shared.ref_count == &array->refcount);

    borrowed = hala_array_borrow_handle(&shared);
    ASSERT_TRUE(!hala_handle_is_null(&borrowed));
    ASSERT_EQ(array->refcount, 2);
    ASSERT_EQ(hala_handle_validate(&borrowed, HALA_HANDLE_ARRAY), HALA_OK);

    hala_handle_release(&borrowed);
    ASSERT_TRUE(hala_handle_is_null(&borrowed));
    ASSERT_EQ(array->refcount, 2);

    hala_array_decref(array);
    shared_view = (hala_array_t*)hala_handle_deref(&shared, HALA_HANDLE_ARRAY);
    ASSERT_NOT_NULL(shared_view);
    ASSERT_EQ(shared_view->refcount, 1);
    ASSERT_EQ(shared_view->size, 4);

    hala_handle_release(&shared);
    ASSERT_TRUE(hala_handle_is_null(&shared));
}

TEST(array_share_handle_promotes_borrowed_handle_and_survives_runtime_shutdown) {
    int64_t shape[2] = {2, 2};
    hala_array_t* array = hala_array_ones(2, shape, HALA_F64);
    hala_handle_t borrowed;
    hala_handle_t promoted;
    hala_array_t* promoted_view;

    ASSERT_NOT_NULL(array);
    ASSERT_EQ(array->refcount, 1);

    borrowed = hala_array_borrow(array);
    ASSERT_TRUE(!hala_handle_is_null(&borrowed));
    promoted = hala_array_share_handle(&borrowed);
    ASSERT_TRUE(!hala_handle_is_null(&promoted));
    ASSERT_EQ(array->refcount, 2);

    hala_handle_release(&borrowed);
    ASSERT_TRUE(hala_handle_is_null(&borrowed));
    ASSERT_EQ(array->refcount, 2);

    hala_array_decref(array);
    promoted_view = (hala_array_t*)hala_handle_deref(&promoted, HALA_HANDLE_ARRAY);
    ASSERT_NOT_NULL(promoted_view);
    ASSERT_EQ(promoted_view->refcount, 1);
    ASSERT_EQ(promoted_view->size, 4);

    hala_runtime_shutdown();
    ASSERT_EQ(hala_handle_validate(&promoted, HALA_HANDLE_ARRAY), HALA_OK);
    promoted_view = (hala_array_t*)hala_handle_deref(&promoted, HALA_HANDLE_ARRAY);
    ASSERT_NOT_NULL(promoted_view);
    ASSERT_EQ(promoted_view->size, 4);
    ASSERT_EQ(hala_array_get_f64(promoted_view, 0), 1.0);

    hala_handle_release(&promoted);
    ASSERT_TRUE(hala_handle_is_null(&promoted));
    hala_runtime_init();
}

TEST(sparse_handle_release_tracks_refcount_and_borrow_semantics) {
    int64_t vec_shape[] = {2};
    int64_t ptr_shape[] = {3};
    double data_values[] = {1.0, 2.0};
    int64_t index_values[] = {0, 1};
    int64_t indptr_values[] = {0, 1, 2};
    hala_array_t* data = hala_array_from_data(data_values, 1, vec_shape, HALA_F64);
    hala_array_t* indices = hala_array_from_data(index_values, 1, vec_shape, HALA_I64);
    hala_array_t* indptr = hala_array_from_data(indptr_values, 1, ptr_shape, HALA_I64);
    hala_sparse_t* sparse;
    hala_handle_t shared;
    hala_handle_t borrowed;
    hala_sparse_t* shared_view;
    hala_array_t* dense;

    ASSERT_NOT_NULL(data);
    ASSERT_NOT_NULL(indices);
    ASSERT_NOT_NULL(indptr);

    sparse = hala_sparse_csr(data, indices, indptr, 2, 2);
    hala_array_decref(data);
    hala_array_decref(indices);
    hala_array_decref(indptr);
    ASSERT_NOT_NULL(sparse);
    ASSERT_EQ(sparse->refcount, 1);

    shared = hala_sparse_share(sparse);
    ASSERT_TRUE(!hala_handle_is_null(&shared));
    ASSERT_EQ(sparse->refcount, 2);

    borrowed = hala_sparse_borrow_handle(&shared);
    ASSERT_TRUE(!hala_handle_is_null(&borrowed));
    ASSERT_EQ(hala_handle_validate(&borrowed, HALA_HANDLE_SPARSE_MAT), HALA_OK);
    ASSERT_EQ(sparse->refcount, 2);

    hala_handle_release(&borrowed);
    ASSERT_TRUE(hala_handle_is_null(&borrowed));
    ASSERT_EQ(sparse->refcount, 2);

    hala_sparse_free(sparse);
    shared_view = (hala_sparse_t*)hala_handle_deref(&shared, HALA_HANDLE_SPARSE_MAT);
    ASSERT_NOT_NULL(shared_view);
    ASSERT_EQ(shared_view->refcount, 1);

    dense = hala_sparse_to_dense(shared_view);
    ASSERT_NOT_NULL(dense);
    ASSERT_EQ(hala_array_get_f64(dense, 0), 1.0);
    ASSERT_EQ(hala_array_get_f64(dense, 3), 2.0);
    hala_array_decref(dense);

    hala_handle_release(&shared);
    ASSERT_TRUE(hala_handle_is_null(&shared));
}

TEST(sparse_share_handle_promotes_borrowed_handle_and_survives_runtime_shutdown) {
    int64_t vec_shape[] = {2};
    int64_t ptr_shape[] = {3};
    double data_values[] = {1.0, 2.0};
    int64_t index_values[] = {0, 1};
    int64_t indptr_values[] = {0, 1, 2};
    hala_array_t* data = hala_array_from_data(data_values, 1, vec_shape, HALA_F64);
    hala_array_t* indices = hala_array_from_data(index_values, 1, vec_shape, HALA_I64);
    hala_array_t* indptr = hala_array_from_data(indptr_values, 1, ptr_shape, HALA_I64);
    hala_sparse_t* sparse;
    hala_handle_t borrowed;
    hala_handle_t promoted;
    hala_sparse_t* promoted_view;
    hala_array_t* dense;

    ASSERT_NOT_NULL(data);
    ASSERT_NOT_NULL(indices);
    ASSERT_NOT_NULL(indptr);

    sparse = hala_sparse_csr(data, indices, indptr, 2, 2);
    hala_array_decref(data);
    hala_array_decref(indices);
    hala_array_decref(indptr);
    ASSERT_NOT_NULL(sparse);
    ASSERT_EQ(sparse->refcount, 1);

    borrowed = hala_sparse_borrow(sparse);
    ASSERT_TRUE(!hala_handle_is_null(&borrowed));
    promoted = hala_sparse_share_handle(&borrowed);
    ASSERT_TRUE(!hala_handle_is_null(&promoted));
    ASSERT_EQ(sparse->refcount, 2);

    hala_handle_release(&borrowed);
    ASSERT_TRUE(hala_handle_is_null(&borrowed));
    ASSERT_EQ(sparse->refcount, 2);

    hala_sparse_free(sparse);
    promoted_view = (hala_sparse_t*)hala_handle_deref(&promoted, HALA_HANDLE_SPARSE_MAT);
    ASSERT_NOT_NULL(promoted_view);
    ASSERT_EQ(promoted_view->refcount, 1);

    hala_runtime_shutdown();
    ASSERT_EQ(hala_handle_validate(&promoted, HALA_HANDLE_SPARSE_MAT), HALA_OK);
    promoted_view = (hala_sparse_t*)hala_handle_deref(&promoted, HALA_HANDLE_SPARSE_MAT);
    ASSERT_NOT_NULL(promoted_view);
    dense = hala_sparse_to_dense(promoted_view);
    ASSERT_NOT_NULL(dense);
    ASSERT_EQ(hala_array_get_f64(dense, 0), 1.0);
    ASSERT_EQ(hala_array_get_f64(dense, 3), 2.0);
    hala_array_decref(dense);

    hala_handle_release(&promoted);
    ASSERT_TRUE(hala_handle_is_null(&promoted));
    hala_runtime_init();
}

/* ── Main ── */
int main(void) {
    hala_mem_reset_stats();
    hala_runtime_init();

    printf("=== HaLa ABI & Object Lifecycle Tests ===\n");

    RUN(abi_info_valid);
    RUN(abi_self_compat);
    RUN(abi_null_check);
    RUN(abi_bad_magic);
    RUN(abi_bad_major);

    RUN(handle_create_owned);
    RUN(handle_borrow);
    RUN(handle_shared);
    RUN(handle_null_check);
    RUN(handle_stale_copy_is_rejected_after_release);
    RUN(borrowed_handle_stale_copy_is_rejected_after_release);
    RUN(handle_type_names);

    RUN(destructor_registry);
    RUN(shared_handle_stale_copy_rejects_generation_but_independent_handle_survives);
    RUN(handle_generation_registry_scales_beyond_legacy_fixed_capacity);
    RUN(handle_release_after_runtime_shutdown_preserves_registered_destructors);

    RUN(ffi_type_info);
    RUN(ffi_type_completeness);
    RUN(device_handle_release_lazy_init_releases_device_buffer_lease);
    RUN(device_handle_release_after_runtime_shutdown_preserves_active_lease_manager);
    RUN(array_handle_release_tracks_refcount_and_borrow_semantics);
    RUN(array_share_handle_promotes_borrowed_handle_and_survives_runtime_shutdown);
    RUN(sparse_handle_release_tracks_refcount_and_borrow_semantics);
    RUN(sparse_share_handle_promotes_borrowed_handle_and_survives_runtime_shutdown);

    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);

    hala_runtime_shutdown();
    return tests_failed > 0 ? 1 : 0;
}
