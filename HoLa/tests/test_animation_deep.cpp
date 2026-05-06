#include "test_framework.h"
#include "hola/animation/curve_editor.h"
#include "hola/animation/preset.h"
#include "hola/animation/animator.h"
#include <string>
#include <vector>
#include <cmath>

// ============================================================
// 1. AnimCurve tests
// ============================================================

TEST(AnimCurve_AddAndEvaluateAtKeyframes) {
    hola::AnimCurve c("test");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0;
    hola::CurvePoint p1; p1.time = 1.0; p1.value = 10.0;
    hola::CurvePoint p2; p2.time = 2.0; p2.value = 5.0;
    c.add_point(p0);
    c.add_point(p1);
    c.add_point(p2);

    ASSERT_EQ(c.point_count(), 3);
    ASSERT_NEAR(c.evaluate(0.0), 0.0, 0.01);
    ASSERT_NEAR(c.evaluate(1.0), 10.0, 0.01);
    ASSERT_NEAR(c.evaluate(2.0), 5.0, 0.01);
    return true;
}

TEST(AnimCurve_EvaluateBetween) {
    hola::AnimCurve c("interp");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0;
    p0.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p0.out_tangent_x = 1.0 / 3.0; p0.out_tangent_y = 10.0 / 3.0;

    hola::CurvePoint p1; p1.time = 1.0; p1.value = 10.0;
    p1.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p1.in_tangent_x = -1.0 / 3.0; p1.in_tangent_y = -10.0 / 3.0;

    c.add_point(p0);
    c.add_point(p1);

    double mid = c.evaluate(0.5);
    ASSERT_NEAR(mid, 5.0, 0.5);
    return true;
}

TEST(AnimCurve_AutoTangents) {
    hola::AnimCurve c("auto");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0; p0.tangent_mode = hola::CurvePoint::TangentMode::Auto;
    hola::CurvePoint p1; p1.time = 1.0; p1.value = 10.0; p1.tangent_mode = hola::CurvePoint::TangentMode::Auto;
    hola::CurvePoint p2; p2.time = 2.0; p2.value = 0.0; p2.tangent_mode = hola::CurvePoint::TangentMode::Auto;
    c.add_point(p0);
    c.add_point(p1);
    c.add_point(p2);
    c.auto_tangents();

    // Catmull-Rom: slope at p1 = (p2.value - p0.value) / (p2.time - p0.time) = 0
    const auto& pts = c.points();
    ASSERT_NEAR(pts[1].out_tangent_y, 0.0, 0.01);
    ASSERT_NEAR(pts[1].in_tangent_y, 0.0, 0.01);
    return true;
}

TEST(AnimCurve_ExtrapolationConstant) {
    hola::AnimCurve c("extrap");
    hola::CurvePoint p0; p0.time = 1.0; p0.value = 5.0;
    hola::CurvePoint p1; p1.time = 2.0; p1.value = 15.0;
    c.add_point(p0);
    c.add_point(p1);
    c.set_pre_extrapolation(hola::AnimCurve::Extrapolation::Constant);
    c.set_post_extrapolation(hola::AnimCurve::Extrapolation::Constant);

    ASSERT_NEAR(c.evaluate(0.0), 5.0, 0.01);
    ASSERT_NEAR(c.evaluate(3.0), 15.0, 0.01);
    return true;
}

TEST(AnimCurve_ExtrapolationCycle) {
    hola::AnimCurve c("cycle");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0;
    p0.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p0.out_tangent_x = 1.0 / 3.0; p0.out_tangent_y = 10.0 / 3.0;
    hola::CurvePoint p1; p1.time = 1.0; p1.value = 10.0;
    p1.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p1.in_tangent_x = -1.0 / 3.0; p1.in_tangent_y = -10.0 / 3.0;
    c.add_point(p0);
    c.add_point(p1);
    c.set_post_extrapolation(hola::AnimCurve::Extrapolation::Cycle);

    double at_half = c.evaluate(0.5);
    double at_cycle = c.evaluate(1.5);
    ASSERT_NEAR(at_half, at_cycle, 0.5);
    return true;
}

TEST(AnimCurve_ExtrapolationPingPong) {
    hola::AnimCurve c("pp");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0;
    p0.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p0.out_tangent_x = 1.0 / 3.0; p0.out_tangent_y = 10.0 / 3.0;
    hola::CurvePoint p1; p1.time = 1.0; p1.value = 10.0;
    p1.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p1.in_tangent_x = -1.0 / 3.0; p1.in_tangent_y = -10.0 / 3.0;
    c.add_point(p0);
    c.add_point(p1);
    c.set_post_extrapolation(hola::AnimCurve::Extrapolation::PingPong);

    double at_half = c.evaluate(0.5);
    double at_pp = c.evaluate(1.5);
    ASSERT_NEAR(at_half, at_pp, 0.5);
    return true;
}

TEST(AnimCurve_Bake) {
    hola::AnimCurve c("bake");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0;
    hola::CurvePoint p1; p1.time = 1.0; p1.value = 10.0;
    c.add_point(p0);
    c.add_point(p1);

    auto samples = c.bake(0.0, 1.0, 0.25);
    ASSERT_EQ(static_cast<int>(samples.size()), 5);
    ASSERT_NEAR(samples.front(), 0.0, 0.5);
    ASSERT_NEAR(samples.back(), 10.0, 0.5);
    return true;
}

TEST(AnimCurve_TimeRange) {
    hola::AnimCurve c("range");
    hola::CurvePoint p0; p0.time = 2.0; p0.value = 0.0;
    hola::CurvePoint p1; p1.time = 5.0; p1.value = 1.0;
    c.add_point(p0);
    c.add_point(p1);

    ASSERT_NEAR(c.start_time(), 2.0, 0.001);
    ASSERT_NEAR(c.end_time(), 5.0, 0.001);
    return true;
}

TEST(AnimCurve_RemoveAndMove) {
    hola::AnimCurve c("edit");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0;
    hola::CurvePoint p1; p1.time = 1.0; p1.value = 5.0;
    hola::CurvePoint p2; p2.time = 2.0; p2.value = 10.0;
    c.add_point(p0);
    c.add_point(p1);
    c.add_point(p2);

    ASSERT_EQ(c.point_count(), 3);
    c.remove_point(1);
    ASSERT_EQ(c.point_count(), 2);

    c.move_point(1, 3.0, 20.0);
    ASSERT_NEAR(c.points()[1].time, 3.0, 0.001);
    ASSERT_NEAR(c.points()[1].value, 20.0, 0.001);
    return true;
}

// ============================================================
// 2. Easing tests
// ============================================================

TEST(Easing_Linear) {
    auto c = hola::easing::linear(1.0);
    ASSERT_NEAR(c.evaluate(0.0), 0.0, 0.01);
    ASSERT_NEAR(c.evaluate(1.0), 1.0, 0.01);
    ASSERT_NEAR(c.evaluate(0.5), 0.5, 0.1);
    return true;
}

TEST(Easing_EaseInStartsSlow) {
    auto c = hola::easing::ease_in(1.0);
    ASSERT_NEAR(c.evaluate(0.0), 0.0, 0.01);
    ASSERT_NEAR(c.evaluate(1.0), 1.0, 0.01);
    double early = c.evaluate(0.3);
    ASSERT_TRUE(early < 0.35);
    return true;
}

TEST(Easing_EaseOutEndsSlow) {
    auto c = hola::easing::ease_out(1.0);
    ASSERT_NEAR(c.evaluate(0.0), 0.0, 0.01);
    ASSERT_NEAR(c.evaluate(1.0), 1.0, 0.01);
    double late = c.evaluate(0.7);
    ASSERT_TRUE(late > 0.65);
    return true;
}

TEST(Easing_BounceOut) {
    auto c = hola::easing::bounce_out(1.0);
    ASSERT_NEAR(c.evaluate(0.0), 0.0, 0.01);
    ASSERT_NEAR(c.evaluate(1.0), 1.0, 0.01);
    ASSERT_TRUE(c.point_count() >= 4);
    return true;
}

// ============================================================
// 3. PresetLibrary tests
// ============================================================

TEST(PresetLibrary_RegisterAndFind) {
    auto& lib = hola::PresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    ASSERT_TRUE(lib.preset_count() > 0);

    auto* linear = lib.find("linear");
    ASSERT_TRUE(linear != nullptr);
    ASSERT_EQ(linear->category, std::string("Easing"));

    auto* fade = lib.find("fade_in");
    ASSERT_TRUE(fade != nullptr);
    ASSERT_EQ(fade->category, std::string("In"));

    auto* missing = lib.find("nonexistent_preset");
    ASSERT_TRUE(missing == nullptr);
    return true;
}

TEST(PresetLibrary_Categories) {
    auto& lib = hola::PresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto cats = lib.categories();
    ASSERT_TRUE(!cats.empty());

    bool has_easing = false, has_in = false, has_out = false;
    for (const auto& cat : cats) {
        if (cat == "Easing") has_easing = true;
        if (cat == "In") has_in = true;
        if (cat == "Out") has_out = true;
    }
    ASSERT_TRUE(has_easing);
    ASSERT_TRUE(has_in);
    ASSERT_TRUE(has_out);
    return true;
}

TEST(PresetLibrary_PresetsInCategory) {
    auto& lib = hola::PresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto easing_presets = lib.presets_in_category("Easing");
    ASSERT_TRUE(easing_presets.size() >= 7);

    auto in_presets = lib.presets_in_category("In");
    ASSERT_TRUE(!in_presets.empty());
    return true;
}

// ============================================================
// 4. Motion presets tests
// ============================================================

TEST(MotionPreset_FadeInHasOpacity) {
    auto preset = hola::motion_presets::fade_in();
    ASSERT_EQ(preset.name, std::string("fade_in"));
    ASSERT_TRUE(preset.curves.count("opacity") > 0);

    auto& opacity = preset.curves.at("opacity");
    ASSERT_NEAR(opacity.evaluate(0.0), 0.0, 0.01);
    ASSERT_NEAR(opacity.evaluate(preset.duration), 1.0, 0.01);
    return true;
}

TEST(MotionPreset_SlideInLeftHasPositionX) {
    auto preset = hola::motion_presets::slide_in_left();
    ASSERT_EQ(preset.name, std::string("slide_in_left"));
    ASSERT_TRUE(preset.curves.count("position_x") > 0);

    auto& pos = preset.curves.at("position_x");
    ASSERT_TRUE(pos.evaluate(0.0) < -100.0);
    ASSERT_NEAR(pos.evaluate(preset.duration), 0.0, 1.0);
    return true;
}

TEST(MotionPreset_PopInHasScaleAndOpacity) {
    auto preset = hola::motion_presets::pop_in();
    ASSERT_TRUE(preset.curves.count("scale") > 0);
    ASSERT_TRUE(preset.curves.count("opacity") > 0);
    return true;
}

// ============================================================
// 5. Animator tests
// ============================================================

TEST(Animator_BindAndEvaluate) {
    hola::Animator anim;

    hola::AnimCurve c("x");
    hola::CurvePoint p0; p0.time = 0.0; p0.value = 0.0;
    p0.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p0.out_tangent_x = 1.0 / 3.0; p0.out_tangent_y = 100.0 / 3.0;
    hola::CurvePoint p1; p1.time = 1.0; p1.value = 100.0;
    p1.tangent_mode = hola::CurvePoint::TangentMode::Linear;
    p1.in_tangent_x = -1.0 / 3.0; p1.in_tangent_y = -100.0 / 3.0;
    c.add_point(p0);
    c.add_point(p1);

    anim.bind("position_x", std::move(c));
    ASSERT_TRUE(anim.is_animated("position_x"));
    ASSERT_TRUE(!anim.is_animated("position_y"));

    anim.evaluate(0.0);
    ASSERT_NEAR(anim.get_value("position_x"), 0.0, 0.5);

    anim.evaluate(1.0);
    ASSERT_NEAR(anim.get_value("position_x"), 100.0, 0.5);

    anim.evaluate(0.5);
    double mid = anim.get_value("position_x");
    ASSERT_TRUE(mid > 20.0 && mid < 80.0);
    return true;
}

TEST(Animator_BindExpression) {
    hola::Animator anim;
    anim.bind_expression("wave", "sin(time * 3.14159)");
    ASSERT_TRUE(anim.is_animated("wave"));

    anim.evaluate(0.0);
    ASSERT_NEAR(anim.get_value("wave"), 0.0, 0.01);

    anim.evaluate(0.5);
    double val = anim.get_value("wave");
    ASSERT_TRUE(val > 0.9);
    return true;
}

TEST(Animator_ApplyPreset) {
    hola::Animator anim;
    auto preset = hola::motion_presets::fade_in(1.0);
    auto result = anim.apply_preset(preset, 0.0);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(anim.is_animated("opacity"));

    anim.evaluate(0.0);
    ASSERT_NEAR(anim.get_value("opacity"), 0.0, 0.05);

    anim.evaluate(1.0);
    ASSERT_NEAR(anim.get_value("opacity"), 1.0, 0.05);
    return true;
}

TEST(Animator_IsAnimatedAndRemove) {
    hola::Animator anim;
    anim.bind("x", hola::easing::linear(1.0));
    anim.bind("y", hola::easing::linear(1.0));

    ASSERT_TRUE(anim.is_animated("x"));
    ASSERT_TRUE(anim.is_animated("y"));

    anim.remove("x");
    ASSERT_TRUE(!anim.is_animated("x"));
    ASSERT_TRUE(anim.is_animated("y"));
    return true;
}

TEST(Animator_AnimatedParams) {
    hola::Animator anim;
    anim.bind("alpha", hola::easing::linear());
    anim.bind("beta", hola::easing::linear());
    anim.bind("gamma", hola::easing::linear());

    auto params = anim.animated_params();
    ASSERT_EQ(static_cast<int>(params.size()), 3);
    ASSERT_EQ(params[0], std::string("alpha"));
    ASSERT_EQ(params[1], std::string("beta"));
    ASSERT_EQ(params[2], std::string("gamma"));
    return true;
}

TEST(Animator_OnValueChangedSignal) {
    hola::Animator anim;
    anim.bind("x", hola::easing::linear(1.0));

    bool signal_fired = false;
    std::string changed_param;
    double changed_value = 0.0;

    anim.on_value_changed.connect([&](std::string_view name, double val) {
        signal_fired = true;
        changed_param = std::string(name);
        changed_value = val;
    });

    anim.evaluate(0.5);
    ASSERT_TRUE(signal_fired);
    ASSERT_EQ(changed_param, std::string("x"));
    ASSERT_TRUE(changed_value > 0.0);
    return true;
}

TEST(Animator_Clear) {
    hola::Animator anim;
    anim.bind("a", hola::easing::linear());
    anim.bind("b", hola::easing::linear());
    ASSERT_EQ(static_cast<int>(anim.animated_params().size()), 2);

    anim.clear();
    ASSERT_TRUE(anim.animated_params().empty());
    ASSERT_TRUE(!anim.is_animated("a"));
    return true;
}
