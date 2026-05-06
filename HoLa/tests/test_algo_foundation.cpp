#include "test_framework.h"

#include "hola/algo/interpolation.h"
#include "hola/algo/random.h"
#include "hola/algo/statistics.h"
#include "hola/animation/keyframe.h"
#include "hola/effects/effects_common.h"

#include <cmath>
#include <vector>

using namespace hola;

TEST(algo_catmull_rom_hits_segment_endpoints) {
    ASSERT_NEAR(algo::catmull_rom(0.0f, 1.0f, 3.0f, 4.0f, 0.0f), 1.0f, 1e-6f);
    ASSERT_NEAR(algo::catmull_rom(0.0f, 1.0f, 3.0f, 4.0f, 1.0f), 3.0f, 1e-6f);
    return true;
}

TEST(algo_bezier_solver_respects_identity_curve) {
    f32 t = algo::solve_cubic_bezier_parameter(0.5f, 0.0f, 0.0f, 1.0f, 1.0f);
    f32 y = algo::cubic_bezier(0.0f, 0.0f, 1.0f, 1.0f, t);
    ASSERT_NEAR(y, 0.5f, 1e-4f);
    return true;
}

TEST(algo_natural_cubic_spline_builds_identity_lut) {
    algo::NaturalCubicSpline spline;
    spline.build({0.0f, 1.0f}, {0.0f, 1.0f});

    ASSERT_NEAR(spline.evaluate(0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(spline.evaluate(0.25f), 0.25f, 1e-6f);
    ASSERT_NEAR(spline.evaluate(0.75f), 0.75f, 1e-6f);
    ASSERT_NEAR(spline.evaluate(1.0f), 1.0f, 1e-6f);

    std::vector<f32> lut;
    spline.build_lut(lut, 5);
    ASSERT_EQ(lut.size(), 5u);
    ASSERT_NEAR(lut[2], 0.5f, 1e-6f);
    return true;
}

TEST(algo_random_engine_seeded_sequence_is_reproducible) {
    algo::RandomEngine a(123u);
    algo::RandomEngine b(123u);

    ASSERT_EQ(a.next_u64(), b.next_u64());
    ASSERT_EQ(a.next_u64(), b.next_u64());
    ASSERT_NEAR(a.uniform_f64(-1.0, 1.0), b.uniform_f64(-1.0, 1.0), 1e-12);
    ASSERT_EQ(a.uniform_i32(3, 17), b.uniform_i32(3, 17));
    return true;
}

TEST(algo_random_engine_normal_is_seeded_reproducible) {
    algo::RandomEngine a(999u);
    algo::RandomEngine b(999u);

    ASSERT_NEAR(a.normal_f64(2.0, 0.5), b.normal_f64(2.0, 0.5), 1e-12);
    ASSERT_NEAR(a.normal_f64(2.0, 0.5), b.normal_f64(2.0, 0.5), 1e-12);
    return true;
}

TEST(algo_running_moments_matches_mean_variance_and_rms) {
    algo::RunningMoments moments;
    moments.push(1.0);
    moments.push(2.0);
    moments.push(3.0);
    moments.push(4.0);

    ASSERT_EQ(moments.count(), 4);
    ASSERT_NEAR(moments.mean(), 2.5, 1e-12);
    ASSERT_NEAR(moments.variance_population(), 1.25, 1e-12);
    ASSERT_NEAR(moments.rms(), std::sqrt(7.5), 1e-12);
    return true;
}

TEST(algo_percentile_and_mad_are_stable) {
    const std::vector<f32> values = {1.0f, 2.0f, 100.0f, 4.0f, 5.0f};

    ASSERT_NEAR(algo::percentile(std::span<const f32>(values.data(), values.size()), 0.0), 1.0, 1e-12);
    ASSERT_NEAR(algo::median(std::span<const f32>(values.data(), values.size())), 4.0, 1e-12);
    ASSERT_NEAR(
        algo::median_absolute_deviation(std::span<const f32>(values.data(), values.size())),
        2.0,
        1e-12);

    const std::vector<f32> symmetric = {-1.0f, 0.0f, 1.0f};
    ASSERT_NEAR(
        algo::gaussian_sigma_from_mad(std::span<const f32>(symmetric.data(), symmetric.size())),
        1.4826022185,
        1e-6);
    return true;
}

TEST(animation_keyframe_bezier_uses_shared_interpolation_kernel) {
    KeyframeTrack track("opacity");

    Keyframe start;
    start.time = Rational(0, 1);
    start.value = 0.0f;
    start.interp = InterpMode::Bezier;

    Keyframe end;
    end.time = Rational(1, 1);
    end.value = 10.0f;

    track.add_keyframe(start);
    track.add_keyframe(end);

    ASSERT_NEAR(track.evaluate_float(Rational(1, 2)), 5.0f, 1e-4f);
    return true;
}

TEST(effects_cubic_spline_wraps_shared_algo_spline) {
    fx::CubicSpline spline;
    spline.build({0.0f, 0.5f, 1.0f}, {0.0f, 0.25f, 1.0f});

    ASSERT_NEAR(spline.evaluate(0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(spline.evaluate(1.0f), 1.0f, 1e-6f);

    std::vector<f32> lut;
    spline.build_lut(lut, 3);
    ASSERT_EQ(lut.size(), 3u);
    ASSERT_NEAR(lut.front(), 0.0f, 1e-6f);
    ASSERT_NEAR(lut.back(), 1.0f, 1e-6f);
    return true;
}
