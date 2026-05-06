// hola/effects/effect_impl.cpp - Concrete effect implementations
#include "hola/effects/effect_impl.h"
#include "hola/img/convert.h"
#include <algorithm>
#include <cmath>

namespace hola {

// ============================================================
// EffectProcessor base
// ============================================================

Result<std::shared_ptr<img::Image>> EffectProcessor::process_transition(
    const img::Image& from, const img::Image& to, f64 mix, f64 /*time*/) {
    // Default: blend from -> to using Normal blend with mix as opacity
    return img::blend(from, to, img::BlendMode::Normal, static_cast<f32>(mix));
}

// ============================================================
// GaussianBlurEffect
// ============================================================

GaussianBlurEffect::GaussianBlurEffect() {
    auto& sigma = params_.add("sigma", 5.0f);
    sigma.set_display_name("Sigma");
    sigma.set_range(0.0, 100.0);
}

Result<std::shared_ptr<img::Image>> GaussianBlurEffect::process(
    const img::Image& input, f64 /*time*/) {
    auto* p = params_.find("sigma");
    f32 sigma = p ? p->get_f32(5.0f) : 5.0f;
    if (sigma <= 0.0f) {
        // Near-zero sigma: passthrough (clone)
        return std::shared_ptr<img::Image>(input.clone());
    }
    return img::gaussian_blur(input, sigma);
}

// ============================================================
// BoxBlurEffect
// ============================================================

BoxBlurEffect::BoxBlurEffect() {
    auto& radius = params_.add("radius", i32{3});
    radius.set_display_name("Radius");
    radius.set_range(0.0, 50.0);
}

Result<std::shared_ptr<img::Image>> BoxBlurEffect::process(
    const img::Image& input, f64 /*time*/) {
    auto* p = params_.find("radius");
    i32 radius = p ? p->get_i32(3) : 3;
    if (radius <= 0) {
        return std::shared_ptr<img::Image>(input.clone());
    }
    return img::box_blur(input, radius);
}

// ============================================================
// SharpenEffect
// ============================================================

SharpenEffect::SharpenEffect() {
    auto& amount = params_.add("amount", 1.0f);
    amount.set_display_name("Amount");
    amount.set_range(0.0, 10.0);
}

Result<std::shared_ptr<img::Image>> SharpenEffect::process(
    const img::Image& input, f64 /*time*/) {
    auto* p = params_.find("amount");
    f32 amount = p ? p->get_f32(1.0f) : 1.0f;
    return img::sharpen(input, amount);
}

// ============================================================
// BrightnessContrastEffect
// ============================================================

BrightnessContrastEffect::BrightnessContrastEffect() {
    auto& brightness = params_.add("brightness", 0.0f);
    brightness.set_display_name("Brightness");
    brightness.set_range(-1.0, 1.0);

    auto& contrast = params_.add("contrast", 0.0f);
    contrast.set_display_name("Contrast");
    contrast.set_range(-1.0, 1.0);
}

Result<std::shared_ptr<img::Image>> BrightnessContrastEffect::process(
    const img::Image& input, f64 /*time*/) {
    auto* pb = params_.find("brightness");
    auto* pc = params_.find("contrast");
    f32 brightness = pb ? pb->get_f32(0.0f) : 0.0f;
    f32 contrast = pc ? pc->get_f32(0.0f) : 0.0f;
    return img::adjust_brightness_contrast(input, brightness, contrast);
}

// ============================================================
// HueSaturationEffect
// ============================================================

HueSaturationEffect::HueSaturationEffect() {
    auto& hue = params_.add("hue", 0.0f);
    hue.set_display_name("Hue Shift");
    hue.set_range(-180.0, 180.0);

    auto& saturation = params_.add("saturation", 1.0f);
    saturation.set_display_name("Saturation");
    saturation.set_range(0.0, 3.0);

    auto& lightness = params_.add("lightness", 0.0f);
    lightness.set_display_name("Lightness");
    lightness.set_range(-1.0, 1.0);
}

Result<std::shared_ptr<img::Image>> HueSaturationEffect::process(
    const img::Image& input, f64 /*time*/) {
    auto* ph = params_.find("hue");
    auto* ps = params_.find("saturation");
    auto* pl = params_.find("lightness");
    f32 hue = ph ? ph->get_f32(0.0f) : 0.0f;
    f32 saturation = ps ? ps->get_f32(1.0f) : 1.0f;
    f32 lightness = pl ? pl->get_f32(0.0f) : 0.0f;
    return img::adjust_hsl(input, hue, saturation, lightness);
}

// ============================================================
// ExposureEffect
// ============================================================

ExposureEffect::ExposureEffect() {
    auto& ev = params_.add("ev", 0.0f);
    ev.set_display_name("Exposure (EV)");
    ev.set_range(-10.0, 10.0);
}

Result<std::shared_ptr<img::Image>> ExposureEffect::process(
    const img::Image& input, f64 /*time*/) {
    auto* p = params_.find("ev");
    f32 ev = p ? p->get_f32(0.0f) : 0.0f;
    return img::adjust_exposure(input, ev);
}

// ============================================================
// LevelsEffect
// ============================================================

LevelsEffect::LevelsEffect() {
    auto& in_black = params_.add("in_black", 0.0f);
    in_black.set_display_name("Input Black");
    in_black.set_range(0.0, 1.0);

    auto& in_white = params_.add("in_white", 1.0f);
    in_white.set_display_name("Input White");
    in_white.set_range(0.0, 1.0);

    auto& gamma = params_.add("gamma", 1.0f);
    gamma.set_display_name("Gamma");
    gamma.set_range(0.01, 10.0);

    auto& out_black = params_.add("out_black", 0.0f);
    out_black.set_display_name("Output Black");
    out_black.set_range(0.0, 1.0);

    auto& out_white = params_.add("out_white", 1.0f);
    out_white.set_display_name("Output White");
    out_white.set_range(0.0, 1.0);
}

Result<std::shared_ptr<img::Image>> LevelsEffect::process(
    const img::Image& input, f64 /*time*/) {
    auto* pib = params_.find("in_black");
    auto* piw = params_.find("in_white");
    auto* pg  = params_.find("gamma");
    auto* pob = params_.find("out_black");
    auto* pow = params_.find("out_white");
    f32 in_black  = pib ? pib->get_f32(0.0f) : 0.0f;
    f32 in_white  = piw ? piw->get_f32(1.0f) : 1.0f;
    f32 gamma     = pg  ? pg->get_f32(1.0f)  : 1.0f;
    f32 out_black = pob ? pob->get_f32(0.0f) : 0.0f;
    f32 out_white = pow ? pow->get_f32(1.0f) : 1.0f;
    return img::adjust_levels(input, in_black, in_white, gamma, out_black, out_white);
}

// ============================================================
// ToneMapEffect
// ============================================================

ToneMapEffect::ToneMapEffect() {
    auto& op = params_.add("operator", i32{static_cast<i32>(color::ToneMapOperator::ACES)});
    op.set_display_name("Operator");
    op.set_range(0.0, 5.0);

    auto& exposure = params_.add("exposure", 0.0f);
    exposure.set_display_name("Exposure");
    exposure.set_range(-10.0, 10.0);

    auto& white_point = params_.add("white_point", 1.0f);
    white_point.set_display_name("White Point");
    white_point.set_range(0.01, 20.0);

    auto& contrast = params_.add("contrast", 1.0f);
    contrast.set_display_name("Contrast");
    contrast.set_range(0.0, 3.0);

    auto& saturation = params_.add("saturation", 1.0f);
    saturation.set_display_name("Saturation");
    saturation.set_range(0.0, 3.0);
}

Result<std::shared_ptr<img::Image>> ToneMapEffect::process(
    const img::Image& input, f64 /*time*/) {
    // Convert input to RGBA32F for tone mapping
    auto f32_result = img::convert(input, PixelFormat::RGBA32F);
    if (!f32_result.ok()) return f32_result.error();
    auto f32_img = f32_result.value();

    auto* pop  = params_.find("operator");
    auto* pexp = params_.find("exposure");
    auto* pwp  = params_.find("white_point");
    auto* pcon = params_.find("contrast");
    auto* psat = params_.find("saturation");

    color::ToneMapParams tm_params;
    tm_params.op = static_cast<color::ToneMapOperator>(
        pop ? pop->get_i32(static_cast<i32>(color::ToneMapOperator::ACES)) :
              static_cast<i32>(color::ToneMapOperator::ACES));
    tm_params.exposure    = pexp ? pexp->get_f32(0.0f) : 0.0f;
    tm_params.white_point = pwp  ? pwp->get_f32(1.0f)  : 1.0f;
    tm_params.contrast    = pcon ? pcon->get_f32(1.0f)  : 1.0f;
    tm_params.saturation  = psat ? psat->get_f32(1.0f)  : 1.0f;

    i32 pixel_count = f32_img->width() * f32_img->height();
    f32* data = reinterpret_cast<f32*>(f32_img->data());
    color::tonemap_buffer(data, pixel_count, 4, tm_params);

    // Convert back to original format if needed
    if (input.format() != PixelFormat::RGBA32F) {
        return img::convert(*f32_img, input.format());
    }
    return f32_img;
}

// ============================================================
// CrossDissolveEffect
// ============================================================

CrossDissolveEffect::CrossDissolveEffect() {
    auto& mix = params_.add("mix", 0.5f);
    mix.set_display_name("Mix");
    mix.set_range(0.0, 1.0);
}

Result<std::shared_ptr<img::Image>> CrossDissolveEffect::process(
    const img::Image& input, f64 /*time*/) {
    // Single-input mode: just return clone (no transition target)
    return std::shared_ptr<img::Image>(input.clone());
}

Result<std::shared_ptr<img::Image>> CrossDissolveEffect::process_transition(
    const img::Image& from, const img::Image& to, f64 mix, f64 /*time*/) {
    f32 opacity = static_cast<f32>(std::clamp(mix, 0.0, 1.0));
    if (opacity <= 0.0f) {
        return std::shared_ptr<img::Image>(from.clone());
    }
    if (opacity >= 1.0f) {
        return std::shared_ptr<img::Image>(to.clone());
    }
    return img::blend(from, to, img::BlendMode::Normal, opacity);
}

// ============================================================
// InvertEffect
// ============================================================

InvertEffect::InvertEffect() {
    // Invert has no user-adjustable parameters
}

Result<std::shared_ptr<img::Image>> InvertEffect::process(
    const img::Image& input, f64 /*time*/) {
    return img::invert(input);
}

// ============================================================
// EffectFactory
// ============================================================

EffectFactory& EffectFactory::instance() {
    static EffectFactory inst;
    return inst;
}

void EffectFactory::register_effect(std::string type_id,
                                    std::function<EffectProcessorPtr()> factory) {
    // Create a temporary instance to get category
    auto tmp = factory();
    if (tmp) {
        categories_[type_id] = tmp->category();
    }
    factories_[std::move(type_id)] = std::move(factory);
}

EffectProcessorPtr EffectFactory::create(std::string_view type_id) const {
    auto it = factories_.find(std::string(type_id));
    if (it == factories_.end()) return nullptr;
    return it->second();
}

std::vector<std::string> EffectFactory::all_effect_ids() const {
    std::vector<std::string> ids;
    ids.reserve(factories_.size());
    for (auto& [id, _] : factories_) {
        ids.push_back(id);
    }
    return ids;
}

std::vector<std::string> EffectFactory::effects_in_category(std::string_view category) const {
    std::vector<std::string> ids;
    for (auto& [id, cat] : categories_) {
        if (cat == category) {
            ids.push_back(id);
        }
    }
    return ids;
}

bool EffectFactory::has(std::string_view type_id) const {
    return factories_.count(std::string(type_id)) > 0;
}

void EffectFactory::register_builtins() {
    register_effect("filter.blur.gaussian", [] { return std::make_shared<GaussianBlurEffect>(); });
    register_effect("filter.blur.box",      [] { return std::make_shared<BoxBlurEffect>(); });
    register_effect("filter.sharpen",       [] { return std::make_shared<SharpenEffect>(); });
    register_effect("color.brightness_contrast", [] { return std::make_shared<BrightnessContrastEffect>(); });
    register_effect("color.hsl",            [] { return std::make_shared<HueSaturationEffect>(); });
    register_effect("color.exposure",       [] { return std::make_shared<ExposureEffect>(); });
    register_effect("color.levels",         [] { return std::make_shared<LevelsEffect>(); });
    register_effect("color.tonemap",        [] { return std::make_shared<ToneMapEffect>(); });
    register_effect("transition.dissolve",  [] { return std::make_shared<CrossDissolveEffect>(); });
    register_effect("color.invert",         [] { return std::make_shared<InvertEffect>(); });
}

} // namespace hola
