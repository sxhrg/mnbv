#include "test_framework.h"

#include "hola/effects/stabilizer.h"

#include <cmath>
#include <vector>

using namespace hola;

namespace {

std::vector<FrameMotion> make_motion_sequence(const std::vector<f64>& dx_values) {
    std::vector<FrameMotion> motions(dx_values.size());
    for (size_t i = 0; i < dx_values.size(); ++i) {
        motions[i].dx = dx_values[i];
        motions[i].dy = 0.0;
        motions[i].rotation = 0.0;
        motions[i].scale = 1.0;
        motions[i].confidence = 1.0;
        motions[i].timestamp = static_cast<f64>(i);
    }
    return motions;
}

} // namespace

TEST(motion_smoother_spline_preserves_steady_translation) {
    MotionSmoother smoother;
    smoother.method = MotionSmoother::SmoothMethod::Spline;
    smoother.smoothness = 50;

    auto raw = make_motion_sequence({1.0, 1.0, 1.0, 1.0, 1.0, 1.0});
    auto smoothed = smoother.smooth(raw);

    ASSERT_EQ(smoothed.size(), raw.size());
    for (const auto& motion : smoothed) {
        ASSERT_NEAR(motion.dx, 1.0, 1e-4);
        ASSERT_NEAR(motion.dy, 0.0, 1e-6);
        ASSERT_NEAR(motion.rotation, 0.0, 1e-6);
        ASSERT_NEAR(motion.scale, 1.0, 1e-6);
    }
    return true;
}

TEST(motion_smoother_spline_reduces_translation_spike) {
    MotionSmoother smoother;
    smoother.method = MotionSmoother::SmoothMethod::Spline;
    smoother.smoothness = 60;

    auto raw = make_motion_sequence({0.0, 0.0, 0.0, 8.0, 0.0, 0.0, 0.0, 0.0});
    auto smoothed = smoother.smooth(raw);

    f64 max_abs_dx = 0.0;
    f64 sum_dx = 0.0;
    for (const auto& motion : smoothed) {
        max_abs_dx = std::max(max_abs_dx, std::abs(motion.dx));
        sum_dx += motion.dx;
    }

    ASSERT_TRUE(max_abs_dx < 8.0);
    ASSERT_NEAR(sum_dx, 8.0, 1e-4);
    return true;
}

TEST(motion_smoother_correction_matches_smoothed_delta) {
    MotionSmoother smoother;

    auto raw = make_motion_sequence({0.5, -0.25, 0.75});
    auto smoothed = make_motion_sequence({0.25, 0.0, 0.5});
    auto correction = smoother.compute_correction(raw, smoothed);

    ASSERT_EQ(correction.size(), raw.size());
    for (size_t i = 0; i < correction.size(); ++i) {
        ASSERT_NEAR(correction[i].dx, smoothed[i].dx - raw[i].dx, 1e-9);
        ASSERT_NEAR(correction[i].dy, 0.0, 1e-9);
        ASSERT_NEAR(correction[i].rotation, 0.0, 1e-9);
        ASSERT_NEAR(correction[i].scale, 1.0, 1e-9);
    }
    return true;
}
