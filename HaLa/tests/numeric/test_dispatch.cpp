#include "../../csrc/numeric/blas1.h"
#include "../../csrc/numeric/reduction.h"
#include "../../csrc/numeric/simd/dispatch.h"
#include "../../csrc/tests/hala_test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

#ifndef HALA_NUMERIC_COMPILE_AVX2
#define HALA_NUMERIC_COMPILE_AVX2 1
#endif

bool dispatch_isa_is_supported_by_detection(
    hala_accel_cpu_isa_t active_isa,
    hala_accel_cpu_isa_t detected_isa
) {
    switch (detected_isa) {
        case HALA_ACCEL_CPU_ISA_SCALAR:
            return active_isa == HALA_ACCEL_CPU_ISA_SCALAR;
        case HALA_ACCEL_CPU_ISA_SSE2:
            return active_isa == HALA_ACCEL_CPU_ISA_SSE2
                || active_isa == HALA_ACCEL_CPU_ISA_SCALAR;
        case HALA_ACCEL_CPU_ISA_AVX2:
        case HALA_ACCEL_CPU_ISA_AVX512F:
            return active_isa == HALA_ACCEL_CPU_ISA_AVX2
                || active_isa == HALA_ACCEL_CPU_ISA_SSE2
                || active_isa == HALA_ACCEL_CPU_ISA_SCALAR;
        case HALA_ACCEL_CPU_ISA_NEON:
            return active_isa == HALA_ACCEL_CPU_ISA_NEON
                || active_isa == HALA_ACCEL_CPU_ISA_SCALAR;
        default:
            return false;
    }
}

bool dispatch_isa_is_allowed_by_build(hala_accel_cpu_isa_t active_isa) {
    (void)active_isa;
#if !HALA_NUMERIC_COMPILE_AVX2
    if (active_isa == HALA_ACCEL_CPU_ISA_AVX2) {
        return false;
    }
#endif
    return true;
}

void assert_dispatch_entries_present(const hala_numeric_simd_dispatch_t* dispatch) {
    ASSERT_TRUE(dispatch != nullptr);
    ASSERT_TRUE(dispatch->sum_f64 != nullptr);
    ASSERT_TRUE(dispatch->asum_f64 != nullptr);
    ASSERT_TRUE(dispatch->dot_f64 != nullptr);
    ASSERT_TRUE(dispatch->nrm2_f64 != nullptr);
    ASSERT_TRUE(dispatch->copy_f64 != nullptr);
    ASSERT_TRUE(dispatch->scal_f64 != nullptr);
    ASSERT_TRUE(dispatch->axpy_f64 != nullptr);
}

hala_dense_vector_view_t make_view(
    const double* data,
    int64_t length,
    hala_dtype_t dtype = HALA_F64
) {
    hala_dense_vector_view_t view = {data, length, dtype};
    return view;
}

hala_dense_vector_view_mut_t make_mut_view(
    double* data,
    int64_t length,
    hala_dtype_t dtype = HALA_F64
) {
    hala_dense_vector_view_mut_t view = {data, length, dtype};
    return view;
}

struct public_api_snapshot_t {
    hala_accel_cpu_isa_t active_isa;
    double sum;
    double asum;
    double dot;
    double nrm2;
    std::vector<double> copied;
    std::vector<double> scaled;
    std::vector<double> axpy;
};

bool capture_public_api_snapshot(
    hala_numeric_simd_mode_t mode,
    public_api_snapshot_t* snapshot
) {
    if (snapshot == nullptr) {
        return false;
    }

    hala_numeric_set_simd_mode(mode);

    const double x_data[] = {1.0, -2.0, 3.5, 4.0};
    const double y_data[] = {4.0, 5.0, 6.0, 7.0};
    const hala_dense_vector_view_t x = make_view(x_data, 4);
    const hala_dense_vector_view_t y = make_view(y_data, 4);

    snapshot->active_isa = hala_numeric_active_cpu_isa();
    snapshot->sum = 0.0;
    snapshot->asum = 0.0;
    snapshot->dot = 0.0;
    snapshot->nrm2 = 0.0;
    snapshot->copied.assign(4, 0.0);
    snapshot->scaled.assign(std::begin(x_data), std::end(x_data));
    snapshot->axpy.assign(std::begin(y_data), std::end(y_data));

    const hala_dense_vector_view_mut_t copied = make_mut_view(snapshot->copied.data(), 4);
    const hala_dense_vector_view_mut_t scaled = make_mut_view(snapshot->scaled.data(), 4);
    const hala_dense_vector_view_mut_t axpy = make_mut_view(snapshot->axpy.data(), 4);

    return hala_dense_vector_sum(&x, &snapshot->sum) == HALA_OK
        && hala_dense_vector_asum(&x, &snapshot->asum) == HALA_OK
        && hala_dense_vector_dot(&x, &y, &snapshot->dot) == HALA_OK
        && hala_dense_vector_nrm2(&x, &snapshot->nrm2) == HALA_OK
        && hala_dense_vector_copy(&x, &copied) == HALA_OK
        && hala_dense_vector_scal(-2.0, &scaled) == HALA_OK
        && hala_dense_vector_axpy(0.5, &x, &axpy) == HALA_OK;
}

}  // namespace

TEST(default_mode_reports_detected_dispatch) {
    hala_numeric_set_simd_mode(HALA_NUMERIC_SIMD_MODE_AUTO);

    ASSERT_EQ(hala_numeric_get_simd_mode(), HALA_NUMERIC_SIMD_MODE_AUTO);

    const hala_accel_cpu_isa_t detected_isa = hala_accel_detect_cpu_isa();
    const hala_accel_cpu_isa_t active_isa = hala_numeric_active_cpu_isa();
    ASSERT_TRUE(detected_isa >= HALA_ACCEL_CPU_ISA_SCALAR);
    ASSERT_TRUE(detected_isa <= HALA_ACCEL_CPU_ISA_NEON);
    ASSERT_TRUE(active_isa >= HALA_ACCEL_CPU_ISA_SCALAR);
    ASSERT_TRUE(active_isa <= HALA_ACCEL_CPU_ISA_NEON);
    ASSERT_TRUE(dispatch_isa_is_supported_by_detection(active_isa, detected_isa));
    ASSERT_TRUE(dispatch_isa_is_allowed_by_build(active_isa));

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    assert_dispatch_entries_present(dispatch);
    ASSERT_EQ(dispatch->isa, active_isa);
    ASSERT_TRUE(hala_accel_cpu_isa_name(active_isa) != nullptr);
    PASS();
}

TEST(force_scalar_mode_overrides_detected_isa) {
    hala_numeric_set_simd_mode(HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR);

    ASSERT_EQ(hala_numeric_get_simd_mode(), HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR);
    ASSERT_EQ(hala_numeric_active_cpu_isa(), HALA_ACCEL_CPU_ISA_SCALAR);
    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    assert_dispatch_entries_present(dispatch);
    ASSERT_EQ(dispatch->isa, HALA_ACCEL_CPU_ISA_SCALAR);
    PASS();
}

TEST(invalid_mode_falls_back_to_auto) {
    hala_numeric_set_simd_mode(static_cast<hala_numeric_simd_mode_t>(99));
    ASSERT_EQ(hala_numeric_get_simd_mode(), HALA_NUMERIC_SIMD_MODE_AUTO);
    PASS();
}

TEST(dispatch_entry_points_match_reference_math) {
    hala_numeric_set_simd_mode(HALA_NUMERIC_SIMD_MODE_AUTO);

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    assert_dispatch_entries_present(dispatch);

    const double compensated_data[] = {1.0e16, 1.0, -1.0e16, 3.0};
    const double y_data[] = {1.0, 1.0, 1.0, 1.0};
    double x_mutable[] = {1.0, -2.0, 3.5, 4.0};
    double copied[] = {0.0, 0.0, 0.0, 0.0};
    double axpy_target[] = {4.0, 5.0, 6.0, 7.0};

    ASSERT_NEAR(dispatch->sum_f64(compensated_data, 4), 4.0, 0.0);
    ASSERT_NEAR(dispatch->dot_f64(compensated_data, y_data, 4), 4.0, 0.0);
    ASSERT_NEAR(dispatch->asum_f64(x_mutable, 4), 10.5, 1e-12);
    ASSERT_NEAR(dispatch->nrm2_f64(x_mutable, 4), std::sqrt(33.25), 1e-12);

    dispatch->copy_f64(x_mutable, copied, 4);
    for (int i = 0; i < 4; ++i) {
        ASSERT_NEAR(copied[i], x_mutable[i], 0.0);
    }

    dispatch->scal_f64(-2.0, x_mutable, 4);
    ASSERT_NEAR(x_mutable[0], -2.0, 1e-12);
    ASSERT_NEAR(x_mutable[1], 4.0, 1e-12);
    ASSERT_NEAR(x_mutable[2], -7.0, 1e-12);
    ASSERT_NEAR(x_mutable[3], -8.0, 1e-12);

    dispatch->axpy_f64(0.5, copied, axpy_target, 4);
    ASSERT_NEAR(axpy_target[0], 4.5, 1e-12);
    ASSERT_NEAR(axpy_target[1], 4.0, 1e-12);
    ASSERT_NEAR(axpy_target[2], 7.75, 1e-12);
    ASSERT_NEAR(axpy_target[3], 9.0, 1e-12);
    PASS();
}

TEST(public_c_abi_is_stable_across_modes) {
    public_api_snapshot_t auto_snapshot = {};
    public_api_snapshot_t scalar_snapshot = {};

    ASSERT_TRUE(capture_public_api_snapshot(HALA_NUMERIC_SIMD_MODE_AUTO, &auto_snapshot));
    ASSERT_TRUE(capture_public_api_snapshot(HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR, &scalar_snapshot));

    ASSERT_TRUE(auto_snapshot.active_isa >= HALA_ACCEL_CPU_ISA_SCALAR);
    ASSERT_TRUE(auto_snapshot.active_isa <= HALA_ACCEL_CPU_ISA_NEON);
    ASSERT_EQ(scalar_snapshot.active_isa, HALA_ACCEL_CPU_ISA_SCALAR);

    ASSERT_NEAR(auto_snapshot.sum, scalar_snapshot.sum, 0.0);
    ASSERT_NEAR(auto_snapshot.asum, scalar_snapshot.asum, 0.0);
    ASSERT_NEAR(auto_snapshot.dot, scalar_snapshot.dot, 0.0);
    ASSERT_NEAR(auto_snapshot.nrm2, scalar_snapshot.nrm2, 1e-12);

    for (size_t i = 0; i < auto_snapshot.copied.size(); ++i) {
        ASSERT_NEAR(auto_snapshot.copied[i], scalar_snapshot.copied[i], 0.0);
        ASSERT_NEAR(auto_snapshot.scaled[i], scalar_snapshot.scaled[i], 1e-12);
        ASSERT_NEAR(auto_snapshot.axpy[i], scalar_snapshot.axpy[i], 1e-12);
    }

    hala_numeric_set_simd_mode(HALA_NUMERIC_SIMD_MODE_AUTO);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_dispatch");

    RUN_TEST(default_mode_reports_detected_dispatch);
    RUN_TEST(force_scalar_mode_overrides_detected_isa);
    RUN_TEST(invalid_mode_falls_back_to_auto);
    RUN_TEST(dispatch_entry_points_match_reference_math);
    RUN_TEST(public_c_abi_is_stable_across_modes);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
