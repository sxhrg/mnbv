#include "test_framework.h"

#include "hola/algo/special_functions.h"
#include "hola/core/scalar_math.h"
#include "hola/editing/audio_waveform.h"

using namespace hola;

namespace {

constexpr f64 kPi = 3.14159265358979323846;

} // namespace

TEST(algo_bessel_i0_is_even_and_normalized) {
    ASSERT_NEAR(algo::bessel_i0(0.0), 1.0, 1e-12);
    ASSERT_NEAR(algo::bessel_i0(2.5), algo::bessel_i0(-2.5), 1e-12);
    ASSERT_TRUE(algo::bessel_i0(3.0) > algo::bessel_i0(1.0));
    ASSERT_NEAR(algo::bessel_i0(10.0), 2815.716628466254, 1e-4);
    return true;
}

TEST(algo_gamma_family_matches_reference_values) {
    ASSERT_NEAR(algo::gamma_fn(1.0), 1.0, 1e-12);
    ASSERT_NEAR(algo::gamma_fn(0.5), std::sqrt(math::pi), 1e-12);
    ASSERT_NEAR(algo::gamma_fn(5.0), 24.0, 1e-10);
    ASSERT_NEAR(algo::log_gamma(5.0), std::log(24.0), 1e-10);
    ASSERT_NEAR(algo::log_gamma(100.0), 359.1342053695754, 1e-6);
    ASSERT_NEAR(algo::beta_fn(0.5, 0.5), math::pi, 1e-10);
    ASSERT_TRUE(std::isnan(algo::gamma_fn(-1.0)));
    ASSERT_TRUE(std::isnan(algo::log_gamma(0.0)));
    ASSERT_TRUE(std::isnan(algo::beta_fn(1.0, -1.0)));
    return true;
}

TEST(algo_error_functions_and_sigmoid_are_stable) {
    ASSERT_NEAR(algo::erf(0.0), 0.0, 1e-7);
    ASSERT_NEAR(algo::erf(1.0), 0.8427007929, 1e-6);
    ASSERT_NEAR(algo::erfc(1.0), 1.0 - 0.8427007929, 1e-6);
    ASSERT_NEAR(algo::sigmoid(0.0), 0.5, 1e-15);
    ASSERT_NEAR(algo::sigmoid(10.0) + algo::sigmoid(-10.0), 1.0, 1e-15);
    ASSERT_NEAR(algo::sigmoid(1.0), 0.7310585786, 1e-9);
    return true;
}

TEST(algo_sinc_matches_reference_values) {
    ASSERT_NEAR(algo::sinc(0.0), 1.0, 1e-12);
    ASSERT_NEAR(algo::sinc(0.5), 2.0 / kPi, 1e-12);
    ASSERT_NEAR(algo::sinc(1.0), 0.0, 1e-12);
    ASSERT_NEAR(algo::sinc(-0.5), algo::sinc(0.5), 1e-12);
    return true;
}

TEST(algo_lanczos_kernel_has_expected_support) {
    ASSERT_NEAR(algo::lanczos_kernel(0.0, 3), 1.0, 1e-12);
    ASSERT_NEAR(algo::lanczos_kernel(3.0, 3), 0.0, 1e-12);
    ASSERT_NEAR(algo::lanczos_kernel(-1.25, 3), algo::lanczos_kernel(1.25, 3), 1e-12);
    ASSERT_NEAR(algo::lanczos_kernel(0.5, 3),
                algo::sinc(0.5) * algo::sinc(0.5 / 3.0),
                1e-12);
    return true;
}

TEST(algo_mitchell_netravali_is_even_and_compact) {
    ASSERT_NEAR(algo::mitchell_netravali(0.0), 8.0 / 9.0, 1e-12);
    ASSERT_NEAR(algo::mitchell_netravali(0.5), algo::mitchell_netravali(-0.5), 1e-12);
    ASSERT_NEAR(algo::mitchell_netravali(2.0), 0.0, 1e-12);
    ASSERT_NEAR(algo::mitchell_netravali(2.5), 0.0, 1e-12);
    return true;
}

TEST(algo_kaiser_window_helpers_match_fft_generation) {
    const auto window = FFT::create_window(WindowFunction::Kaiser, 9);
    ASSERT_EQ(window.size(), 9u);

    const f64 beta = 5.0;
    const f64 ratio = (2.0 * 2.0 / (static_cast<f64>(window.size()) - 1.0)) - 1.0;
    const f64 expected = algo::kaiser_window_ratio(ratio, beta);

    ASSERT_NEAR(window[0], window[8], 1e-12);
    ASSERT_NEAR(window[2], window[6], 1e-12);
    ASSERT_NEAR(window[4], 1.0, 1e-12);
    ASSERT_NEAR(window[2], expected, 1e-12);
    ASSERT_NEAR(window[2], algo::kaiser_window_sample(2, static_cast<i32>(window.size()), beta), 1e-12);
    ASSERT_TRUE(window[0] < window[4]);
    return true;
}

TEST(core_scalar_math_special_functions_share_algo_implementations) {
    ASSERT_NEAR(math::gamma_fn(0.5), algo::gamma_fn(0.5), 1e-12);
    ASSERT_NEAR(math::log_gamma(5.0), algo::log_gamma(5.0), 1e-12);
    ASSERT_NEAR(math::beta_fn(0.5, 0.5), algo::beta_fn(0.5, 0.5), 1e-12);
    ASSERT_NEAR(math::erf(1.0), algo::erf(1.0), 1e-12);
    ASSERT_NEAR(math::erfc(1.0), algo::erfc(1.0), 1e-12);
    ASSERT_NEAR(math::sigmoid(-3.0), algo::sigmoid(-3.0), 1e-12);
    ASSERT_NEAR(math::sinc(0.5), algo::sinc(0.5), 1e-12);
    return true;
}
