// tests/test_effects.cpp - tests for effects module (motion_graphics + effect_pipeline)
#include "test_framework.h"
#include "hola/effects/motion_graphics.h"
#include "hola/effects/effect_pipeline.h"

using namespace hola;

// ============================================================
// EasingFunction tests
// ============================================================

TEST(easing_linear_returns_t) {
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::Linear, 0.0), 0.0, 1e-10);
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::Linear, 0.5), 0.5, 1e-10);
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::Linear, 1.0), 1.0, 1e-10);
    return true;
}

TEST(easing_ease_in_boundaries) {
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::EaseIn, 0.0), 0.0, 1e-10);
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::EaseIn, 1.0), 1.0, 1e-10);
    return true;
}

TEST(easing_ease_out_boundaries) {
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::EaseOut, 0.0), 0.0, 1e-10);
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::EaseOut, 1.0), 1.0, 1e-10);
    return true;
}

TEST(easing_bounce_elastic_spring) {
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::BounceOut, 1.0), 1.0, 1e-10);
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::ElasticOut, 1.0), 1.0, 1e-10);
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::Spring, 0.0), 0.0, 1e-10);
    ASSERT_NEAR(EasingFunction::evaluate(EasingType::Spring, 1.0), 1.0, 1e-10);
    return true;
}

// ============================================================
// AnimPreset tests
// ============================================================

TEST(anim_preset_evaluate) {
    AnimPreset preset;
    preset.name = "TestPreset";
    preset.property_name = "opacity";
    preset.keyframes = {
        {0.0, 0.0, EasingType::Linear},
        {1.0, 1.0, EasingType::Linear}
    };
    preset.duration = 1.0;

    ASSERT_NEAR(preset.evaluate(0.0), 0.0, 1e-10);
    ASSERT_NEAR(preset.evaluate(1.0), 1.0, 1e-10);
    ASSERT_NEAR(preset.evaluate(0.5), 0.5, 1e-2);
    return true;
}

// ============================================================
// AnimPresetLibrary tests
// ============================================================

TEST(anim_preset_library_not_empty) {
    AnimPresetLibrary lib;
    auto names = lib.list_names();
    ASSERT_TRUE(!names.empty());
    return true;
}

TEST(anim_preset_library_get_fadein) {
    AnimPresetLibrary lib;
    const AnimPreset* p = lib.get("FadeIn");
    ASSERT_TRUE(p != nullptr);
    return true;
}

TEST(anim_preset_library_get_nonexistent) {
    AnimPresetLibrary lib;
    const AnimPreset* p = lib.get("NonExistent");
    ASSERT_TRUE(p == nullptr);
    return true;
}

// ============================================================
// MotionTemplateLibrary tests
// ============================================================

TEST(motion_template_library_not_empty) {
    MotionTemplateLibrary lib;
    auto names = lib.list_names();
    ASSERT_TRUE(!names.empty());
    return true;
}

TEST(motion_template_library_get_simple_title) {
    MotionTemplateLibrary lib;
    const MotionTemplate* t = lib.get("SimpleTitle");
    ASSERT_TRUE(t != nullptr);
    return true;
}

// ============================================================
// MotionTemplate tests
// ============================================================

TEST(motion_template_set_get_param) {
    MotionTemplateLibrary lib;
    // get returns const*, so copy it to test set_param
    const MotionTemplate* src = lib.get("SimpleTitle");
    ASSERT_TRUE(src != nullptr);

    MotionTemplate tpl = *src;
    tpl.set_param("title", "Hello World");
    ASSERT_EQ(tpl.get_param("title"), std::string("Hello World"));
    return true;
}

TEST(motion_template_instantiate) {
    MotionTemplateLibrary lib;
    const MotionTemplate* src = lib.get("SimpleTitle");
    ASSERT_TRUE(src != nullptr);

    MotionTemplate tpl = *src;
    auto node = tpl.instantiate();
    ASSERT_TRUE(node != nullptr);
    return true;
}

// ============================================================
// LowerThirdGenerator tests
// ============================================================

TEST(lower_third_generator_default) {
    LowerThirdGenerator gen;
    auto node = gen.generate_node_graph();
    ASSERT_TRUE(node != nullptr);
    ASSERT_EQ(node->name, std::string("lower_third_root"));
    return true;
}

// ============================================================
// TitleCardGenerator tests
// ============================================================

TEST(title_card_generator_default) {
    TitleCardGenerator gen;
    auto node = gen.generate_node_graph();
    ASSERT_TRUE(node != nullptr);
    ASSERT_EQ(node->name, std::string("title_card_root"));
    return true;
}

// ============================================================
// template_category_name tests
// ============================================================

TEST(template_category_name_values) {
    ASSERT_EQ(std::string(template_category_name(TemplateCategory::TitleCard)),
              std::string("TitleCard"));
    ASSERT_EQ(std::string(template_category_name(TemplateCategory::LowerThird)),
              std::string("LowerThird"));
    ASSERT_EQ(std::string(template_category_name(TemplateCategory::Transition)),
              std::string("Transition"));
    return true;
}
