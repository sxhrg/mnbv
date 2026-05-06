/**
 * test_signal_topic03.cpp - Topic 03 memory tracking for hala_signal
 */
#include "hala_test.h"
#include "hala.h"
#include "hala_signal.h"
#include "hala_memory.h"

TEST(signal_filter_design_workspaces_flow_through_shared_memory_stats) {
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_iir_filter_t filt;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    filt = hala_butter(4, 50.0, HALA_FILT_LOWPASS, 1000.0);
    ASSERT_NOT_NULL(filt.b);
    ASSERT_NOT_NULL(filt.a);
    ASSERT_EQ_I64(filt.b->size, 5);
    ASSERT_EQ_I64(filt.a->size, 5);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_iir_filter_free(&filt);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(signal_convolution_and_lfilter_workspaces_flow_through_shared_memory_stats) {
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    int64_t a_shape[1] = {4};
    int64_t b_shape[1] = {3};
    int64_t den_shape[1] = {3};
    double a_data[4] = {1.0, 2.0, 3.0, 4.0};
    double b_data[3] = {0.25, 0.5, 0.25};
    double den_data[3] = {1.0, -0.25, 0.125};
    hala_array_t* a = NULL;
    hala_array_t* b = NULL;
    hala_array_t* den = NULL;
    hala_array_t* conv = NULL;
    hala_array_t* filt = NULL;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    a = hala_array_from_data(a_data, 1, a_shape, HALA_F64);
    b = hala_array_from_data(b_data, 1, b_shape, HALA_F64);
    den = hala_array_from_data(den_data, 1, den_shape, HALA_F64);
    ASSERT_NOT_NULL(a);
    ASSERT_NOT_NULL(b);
    ASSERT_NOT_NULL(den);

    conv = hala_convolve(a, b, "same");
    ASSERT_NOT_NULL(conv);
    ASSERT_EQ_I64(conv->size, 4);

    filt = hala_lfilter(b, den, a);
    ASSERT_NOT_NULL(filt);
    ASSERT_EQ_I64(filt->size, 4);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_array_decref(filt);
    hala_array_decref(conv);
    hala_array_decref(den);
    hala_array_decref(b);
    hala_array_decref(a);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

int main(void) {
    hala_init();
    TEST_SUITE_BEGIN("hala_signal_topic03");

    RUN_TEST(signal_filter_design_workspaces_flow_through_shared_memory_stats);
    RUN_TEST(signal_convolution_and_lfilter_workspaces_flow_through_shared_memory_stats);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
