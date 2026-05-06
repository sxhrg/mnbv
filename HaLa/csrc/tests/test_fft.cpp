/**
 * test_fft.cpp - Tests for hala_fft
 */
#include "hala_test.h"
#include "hala.h"
#include "hala_fft.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

TEST(fft_impulse) {
    /* FFT of [1, 0, 0, 0] should be [1, 1, 1, 1] */
    double data[] = {1, 0, 0, 0};
    int64_t shape[] = {4};
    hala_array_t* x = hala_array_from_data(data, 1, shape, HALA_F64);
    ASSERT_NOT_NULL(x);

    hala_array_t* X = hala_fft(x);
    ASSERT_NOT_NULL(X);

    /* All bins should have magnitude 1 */
    hala_complex128_t* c = (hala_complex128_t*)X->data;
    for (int i = 0; i < 4; i++) {
        double mag = sqrt(c[i].real * c[i].real + c[i].imag * c[i].imag);
        ASSERT_NEAR(mag, 1.0, 1e-10);
    }

    hala_array_decref(x);
    hala_array_decref(X);
    PASS();
}

TEST(fft_dc) {
    /* FFT of [1, 1, 1, 1] should be [4, 0, 0, 0] */
    double data[] = {1, 1, 1, 1};
    int64_t shape[] = {4};
    hala_array_t* x = hala_array_from_data(data, 1, shape, HALA_F64);
    ASSERT_NOT_NULL(x);

    hala_array_t* X = hala_fft(x);
    ASSERT_NOT_NULL(X);

    hala_complex128_t* c = (hala_complex128_t*)X->data;
    ASSERT_NEAR(c[0].real, 4.0, 1e-10);
    ASSERT_NEAR(c[0].imag, 0.0, 1e-10);
    for (int i = 1; i < 4; i++) {
        ASSERT_NEAR(c[i].real, 0.0, 1e-10);
        ASSERT_NEAR(c[i].imag, 0.0, 1e-10);
    }

    hala_array_decref(x);
    hala_array_decref(X);
    PASS();
}

TEST(fft_ifft_roundtrip) {
    /* IFFT(FFT(x)) should return x */
    double data[] = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0};
    int64_t shape[] = {8};
    hala_array_t* x = hala_array_from_data(data, 1, shape, HALA_F64);
    ASSERT_NOT_NULL(x);

    hala_array_t* X = hala_fft(x);
    ASSERT_NOT_NULL(X);

    hala_array_t* y = hala_ifft(X);
    ASSERT_NOT_NULL(y);

    /* y should be complex with real parts matching original */
    hala_complex128_t* c = (hala_complex128_t*)y->data;
    for (int i = 0; i < 8; i++) {
        ASSERT_NEAR(c[i].real, data[i], 1e-10);
        ASSERT_NEAR(c[i].imag, 0.0, 1e-10);
    }

    hala_array_decref(x);
    hala_array_decref(X);
    hala_array_decref(y);
    PASS();
}

TEST(rfft_basic) {
    double data[] = {1, 2, 3, 4};
    int64_t shape[] = {4};
    hala_array_t* x = hala_array_from_data(data, 1, shape, HALA_F64);
    ASSERT_NOT_NULL(x);

    hala_array_t* X = hala_rfft(x);
    ASSERT_NOT_NULL(X);

    /* rfft of length 4 should produce 3 complex values (N/2+1) */
    ASSERT_EQ_I64(X->size, 3);

    /* DC component should be sum = 10 */
    hala_complex128_t* c = (hala_complex128_t*)X->data;
    ASSERT_NEAR(c[0].real, 10.0, 1e-10);
    ASSERT_NEAR(c[0].imag, 0.0, 1e-10);

    hala_array_decref(x);
    hala_array_decref(X);
    PASS();
}

TEST(fftfreq_basic) {
    hala_array_t* f = hala_fftfreq(8, 1.0);
    ASSERT_NOT_NULL(f);
    ASSERT_EQ_I64(f->size, 8);

    /* First element should be 0 */
    ASSERT_NEAR(hala_array_get_f64(f, 0), 0.0, 1e-10);

    hala_array_decref(f);
    PASS();
}

int main(void) {
    hala_init();
    TEST_SUITE_BEGIN("hala_fft");

    RUN_TEST(fft_impulse);
    RUN_TEST(fft_dc);
    RUN_TEST(fft_ifft_roundtrip);
    RUN_TEST(rfft_basic);
    RUN_TEST(fftfreq_basic);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
