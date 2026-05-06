// hola/effects/effect_impl.h - Concrete effect implementations using algorithm libraries
#pragma once

#include "hola/img/image.h"
#include "hola/img/filter.h"
#include "hola/img/adjust.h"
#include "hola/img/blend.h"
#include "hola/img/resize.h"
#include "hola/colorscience/grading.h"
#include "hola/colorscience/tonemap.h"
#include "hola/colorscience/convert.h"
#include "hola/colorscience/lut.h"
#include "hola/expr/parameter.h"
#include "hola/core/status.h"
#include <memory>
#include <string>
#include <functional>
#include <unordered_map>

namespace hola {

// An effect that processes images using the algorithm libraries
class EffectProcessor {
public:
    virtual ~EffectProcessor() = default;
    virtual std::string type_id() const = 0;
    virtual std::string display_name() const = 0;
    virtual std::string category() const = 0;

    // Parameters
    virtual expr::ParameterGroup& params() = 0;
    virtual const expr::ParameterGroup& params() const = 0;

    // Process: apply effect to input image
    virtual Result<std::shared_ptr<img::Image>> process(
        const img::Image& input, f64 time = 0) = 0;

    // For transitions: two inputs + mix amount
    virtual Result<std::shared_ptr<img::Image>> process_transition(
        const img::Image& from, const img::Image& to, f64 mix, f64 time = 0);
};

using EffectProcessorPtr = std::shared_ptr<EffectProcessor>;

// Concrete effect implementations

class GaussianBlurEffect : public EffectProcessor {
public:
    GaussianBlurEffect();
    std::string type_id() const override { return "filter.blur.gaussian"; }
    std::string display_name() const override { return "Gaussian Blur"; }
    std::string category() const override { return "Filter"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Gaussian Blur"};
};

class BoxBlurEffect : public EffectProcessor {
public:
    BoxBlurEffect();
    std::string type_id() const override { return "filter.blur.box"; }
    std::string display_name() const override { return "Box Blur"; }
    std::string category() const override { return "Filter"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Box Blur"};
};

class SharpenEffect : public EffectProcessor {
public:
    SharpenEffect();
    std::string type_id() const override { return "filter.sharpen"; }
    std::string display_name() const override { return "Sharpen"; }
    std::string category() const override { return "Filter"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Sharpen"};
};

class BrightnessContrastEffect : public EffectProcessor {
public:
    BrightnessContrastEffect();
    std::string type_id() const override { return "color.brightness_contrast"; }
    std::string display_name() const override { return "Brightness/Contrast"; }
    std::string category() const override { return "Color"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Brightness/Contrast"};
};

class HueSaturationEffect : public EffectProcessor {
public:
    HueSaturationEffect();
    std::string type_id() const override { return "color.hsl"; }
    std::string display_name() const override { return "Hue/Saturation"; }
    std::string category() const override { return "Color"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Hue/Saturation"};
};

class ExposureEffect : public EffectProcessor {
public:
    ExposureEffect();
    std::string type_id() const override { return "color.exposure"; }
    std::string display_name() const override { return "Exposure"; }
    std::string category() const override { return "Color"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Exposure"};
};

class LevelsEffect : public EffectProcessor {
public:
    LevelsEffect();
    std::string type_id() const override { return "color.levels"; }
    std::string display_name() const override { return "Levels"; }
    std::string category() const override { return "Color"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Levels"};
};

class ToneMapEffect : public EffectProcessor {
public:
    ToneMapEffect();
    std::string type_id() const override { return "color.tonemap"; }
    std::string display_name() const override { return "Tone Map"; }
    std::string category() const override { return "Color"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Tone Map"};
};

class CrossDissolveEffect : public EffectProcessor {
public:
    CrossDissolveEffect();
    std::string type_id() const override { return "transition.dissolve"; }
    std::string display_name() const override { return "Cross Dissolve"; }
    std::string category() const override { return "Transition"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
    Result<std::shared_ptr<img::Image>> process_transition(
        const img::Image& from, const img::Image& to, f64 mix, f64 time) override;
private:
    expr::ParameterGroup params_{"Cross Dissolve"};
};

class InvertEffect : public EffectProcessor {
public:
    InvertEffect();
    std::string type_id() const override { return "color.invert"; }
    std::string display_name() const override { return "Invert"; }
    std::string category() const override { return "Color"; }
    expr::ParameterGroup& params() override { return params_; }
    const expr::ParameterGroup& params() const override { return params_; }
    Result<std::shared_ptr<img::Image>> process(const img::Image& input, f64 time) override;
private:
    expr::ParameterGroup params_{"Invert"};
};

// Effect factory: creates effect processors by type_id
class EffectFactory {
public:
    static EffectFactory& instance();

    void register_effect(std::string type_id, std::function<EffectProcessorPtr()> factory);
    EffectProcessorPtr create(std::string_view type_id) const;

    std::vector<std::string> all_effect_ids() const;
    std::vector<std::string> effects_in_category(std::string_view category) const;
    bool has(std::string_view type_id) const;

    // Register all built-in effects
    void register_builtins();

private:
    EffectFactory() = default;
    std::unordered_map<std::string, std::function<EffectProcessorPtr()>> factories_;
    // Store category mapping for lookup
    std::unordered_map<std::string, std::string> categories_;
};

} // namespace hola
