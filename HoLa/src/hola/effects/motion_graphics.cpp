// hola/effects/motion_graphics.cpp - 动态图形预设实现
// Full implementation of motion graphics templates, easing functions,
// animation presets, lower-third and title card generators.

#include "hola/effects/motion_graphics.h"
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <sstream>
#include <fstream>
#include <iostream>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace hola {

// ===========================================================================
// EasingFunction implementation
// ===========================================================================

f64 EasingFunction::bounce_out(f64 t) {
    if (t < 1.0 / 2.75) {
        return 7.5625 * t * t;
    } else if (t < 2.0 / 2.75) {
        t -= 1.5 / 2.75;
        return 7.5625 * t * t + 0.75;
    } else if (t < 2.5 / 2.75) {
        t -= 2.25 / 2.75;
        return 7.5625 * t * t + 0.9375;
    } else {
        t -= 2.625 / 2.75;
        return 7.5625 * t * t + 0.984375;
    }
}

f64 EasingFunction::bounce_in(f64 t) {
    return 1.0 - bounce_out(1.0 - t);
}

f64 EasingFunction::elastic_out(f64 t) {
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    f64 p = 0.3;
    f64 s = p / 4.0;
    return std::pow(2.0, -10.0 * t) * std::sin((t - s) * (2.0 * M_PI) / p) + 1.0;
}

f64 EasingFunction::elastic_in(f64 t) {
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    f64 p = 0.3;
    f64 s = p / 4.0;
    t -= 1.0;
    return -(std::pow(2.0, 10.0 * t) * std::sin((t - s) * (2.0 * M_PI) / p));
}

f64 EasingFunction::back_in(f64 t) {
    const f64 s = 1.70158;
    return t * t * ((s + 1.0) * t - s);
}

f64 EasingFunction::back_out(f64 t) {
    const f64 s = 1.70158;
    t -= 1.0;
    return t * t * ((s + 1.0) * t + s) + 1.0;
}

f64 EasingFunction::spring(f64 t) {
    // Damped oscillation: 1 - exp(-6t) * cos(6.5 * pi * t)
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    f64 decay = std::exp(-6.0 * t);
    f64 oscillation = std::cos(6.5 * M_PI * t);
    return 1.0 - decay * oscillation;
}

f64 EasingFunction::evaluate(EasingType type, f64 t) {
    t = std::clamp(t, 0.0, 1.0);
    switch (type) {
        case EasingType::Linear:
            return t;
        case EasingType::EaseIn:
            return t * t * t;
        case EasingType::EaseOut: {
            f64 u = 1.0 - t;
            return 1.0 - u * u * u;
        }
        case EasingType::EaseInOut: {
            if (t < 0.5) {
                return 4.0 * t * t * t;
            } else {
                f64 u = -2.0 * t + 2.0;
                return 1.0 - u * u * u / 2.0;
            }
        }
        case EasingType::BounceIn:
            return bounce_in(t);
        case EasingType::BounceOut:
            return bounce_out(t);
        case EasingType::ElasticIn:
            return elastic_in(t);
        case EasingType::ElasticOut:
            return elastic_out(t);
        case EasingType::BackIn:
            return back_in(t);
        case EasingType::BackOut:
            return back_out(t);
        case EasingType::ExpoIn:
            return (t <= 0.0) ? 0.0 : std::pow(2.0, 10.0 * (t - 1.0));
        case EasingType::ExpoOut:
            return (t >= 1.0) ? 1.0 : 1.0 - std::pow(2.0, -10.0 * t);
        case EasingType::CircIn:
            return 1.0 - std::sqrt(1.0 - t * t);
        case EasingType::CircOut: {
            t -= 1.0;
            return std::sqrt(1.0 - t * t);
        }
        case EasingType::Spring:
            return spring(t);
        default:
            return t;
    }
}

// ===========================================================================
// AnimPreset implementation
// ===========================================================================

AnimPreset::AnimPreset(const std::string& n, const std::string& prop,
                       const std::vector<Keyframe>& kf, f64 dur,
                       const std::string& cat)
    : name(n), property_name(prop), keyframes(kf), duration(dur), category(cat) {}

f64 AnimPreset::evaluate(f64 t) const {
    if (keyframes.empty()) return 0.0;
    if (keyframes.size() == 1) return keyframes[0].value;

    t = std::clamp(t, 0.0, 1.0);

    // Find surrounding keyframes
    if (t <= keyframes.front().time) return keyframes.front().value;
    if (t >= keyframes.back().time) return keyframes.back().value;

    for (size_t i = 0; i + 1 < keyframes.size(); ++i) {
        const auto& kf0 = keyframes[i];
        const auto& kf1 = keyframes[i + 1];
        if (t >= kf0.time && t <= kf1.time) {
            f64 local_t = (kf1.time - kf0.time) > 1e-9
                ? (t - kf0.time) / (kf1.time - kf0.time)
                : 0.0;
            f64 eased = EasingFunction::evaluate(kf0.easing, local_t);
            return kf0.value + (kf1.value - kf0.value) * eased;
        }
    }
    return keyframes.back().value;
}
// ===========================================================================
// AnimPresetLibrary implementation
// ===========================================================================

AnimPresetLibrary::AnimPresetLibrary() {
    build_defaults();
}

const AnimPreset* AnimPresetLibrary::get(const std::string& name) const {
    auto it = presets_.find(name);
    return (it != presets_.end()) ? &it->second : nullptr;
}

std::vector<std::string> AnimPresetLibrary::list_names() const {
    std::vector<std::string> names;
    names.reserve(presets_.size());
    for (const auto& kv : presets_) names.push_back(kv.first);
    return names;
}

std::vector<const AnimPreset*> AnimPresetLibrary::list_by_category(const std::string& cat) const {
    std::vector<const AnimPreset*> result;
    for (const auto& kv : presets_) {
        if (kv.second.category == cat) result.push_back(&kv.second);
    }
    return result;
}

void AnimPresetLibrary::build_defaults() {
    presets_["FadeIn"] = AnimPreset("FadeIn", "opacity",
        {{0.0, 0.0, EasingType::EaseOut}, {1.0, 1.0, EasingType::Linear}},
        0.5, "Fade");

    presets_["FadeOut"] = AnimPreset("FadeOut", "opacity",
        {{0.0, 1.0, EasingType::EaseIn}, {1.0, 0.0, EasingType::Linear}},
        0.5, "Fade");

    presets_["ScaleUp"] = AnimPreset("ScaleUp", "scale",
        {{0.0, 0.0, EasingType::EaseOut}, {1.0, 1.0, EasingType::Linear}},
        0.6, "Scale");

    presets_["ScaleDown"] = AnimPreset("ScaleDown", "scale",
        {{0.0, 1.0, EasingType::EaseIn}, {1.0, 0.0, EasingType::Linear}},
        0.6, "Scale");

    presets_["SlideLeft"] = AnimPreset("SlideLeft", "position_x",
        {{0.0, 500.0, EasingType::EaseOut}, {1.0, 0.0, EasingType::Linear}},
        0.7, "Slide");

    presets_["SlideRight"] = AnimPreset("SlideRight", "position_x",
        {{0.0, -500.0, EasingType::EaseOut}, {1.0, 0.0, EasingType::Linear}},
        0.7, "Slide");

    presets_["SlideUp"] = AnimPreset("SlideUp", "position_y",
        {{0.0, 300.0, EasingType::EaseOut}, {1.0, 0.0, EasingType::Linear}},
        0.7, "Slide");

    presets_["SlideDown"] = AnimPreset("SlideDown", "position_y",
        {{0.0, -300.0, EasingType::EaseOut}, {1.0, 0.0, EasingType::Linear}},
        0.7, "Slide");

    presets_["PopIn"] = AnimPreset("PopIn", "scale",
        {{0.0, 0.0, EasingType::BackOut}, {1.0, 1.0, EasingType::Linear}},
        0.5, "Pop");

    presets_["BounceIn"] = AnimPreset("BounceIn", "scale",
        {{0.0, 0.0, EasingType::BounceOut}, {1.0, 1.0, EasingType::Linear}},
        0.8, "Bounce");

    presets_["ElasticScale"] = AnimPreset("ElasticScale", "scale",
        {{0.0, 0.0, EasingType::ElasticOut}, {1.0, 1.0, EasingType::Linear}},
        1.0, "Elastic");

    presets_["SpinIn"] = AnimPreset("SpinIn", "rotation",
        {{0.0, 360.0, EasingType::EaseOut}, {1.0, 0.0, EasingType::Linear}},
        0.8, "Spin");

    presets_["TypewriterReveal"] = AnimPreset("TypewriterReveal", "clip_width",
        {{0.0, 0.0, EasingType::Linear}, {1.0, 1.0, EasingType::Linear}},
        2.0, "Reveal");

    presets_["WipeReveal"] = AnimPreset("WipeReveal", "clip_x",
        {{0.0, 0.0, EasingType::EaseInOut}, {1.0, 1.0, EasingType::Linear}},
        0.8, "Reveal");
}
// ===========================================================================
// TemplateCategory name helper
// ===========================================================================

const char* template_category_name(TemplateCategory cat) {
    switch (cat) {
        case TemplateCategory::LowerThird:  return "LowerThird";
        case TemplateCategory::TitleCard:    return "TitleCard";
        case TemplateCategory::EndCredits:   return "EndCredits";
        case TemplateCategory::LogoReveal:   return "LogoReveal";
        case TemplateCategory::Transition:   return "Transition";
        case TemplateCategory::CallOut:      return "CallOut";
        case TemplateCategory::SocialMedia:  return "SocialMedia";
        case TemplateCategory::Counter:      return "Counter";
        case TemplateCategory::ProgressBar:  return "ProgressBar";
        default: return "Unknown";
    }
}

// ===========================================================================
// MotionTemplate implementation
// ===========================================================================

void MotionTemplate::set_param(const std::string& name, const std::string& value) {
    param_values_[name] = value;
}

std::string MotionTemplate::get_param(const std::string& name) const {
    auto it = param_values_.find(name);
    if (it != param_values_.end()) return it->second;
    for (const auto& p : params) {
        if (p.name == name) return p.default_value;
    }
    return "";
}

std::shared_ptr<Node> MotionTemplate::instantiate() const {
    auto root = std::make_shared<Node>();
    root->name = name + "_instance";
    root->type = "MotionTemplateInstance";
    root->properties["template_name"] = name;
    root->properties["duration"] = std::to_string(duration);
    root->properties["category"] = template_category_name(category);

    // Apply parameter values to node properties
    for (const auto& p : params) {
        auto it = param_values_.find(p.name);
        if (it != param_values_.end()) {
            root->properties["param_" + p.name] = it->second;
        } else {
            root->properties["param_" + p.name] = p.default_value;
        }
    }

    // Build child nodes based on template category
    if (category == TemplateCategory::LowerThird) {
        auto bar = std::make_shared<Node>();
        bar->name = "accent_bar";
        bar->type = "Shape";
        bar->properties["shape"] = "rectangle";
        bar->properties["anim"] = "slide_in_left";

        auto name_txt = std::make_shared<Node>();
        name_txt->name = "name_text";
        name_txt->type = "Text";
        name_txt->properties["text"] = get_param("name_text");
        name_txt->properties["anim"] = "fade_slide_in";

        auto title_txt = std::make_shared<Node>();
        title_txt->name = "title_text";
        title_txt->type = "Text";
        title_txt->properties["text"] = get_param("title_text");
        title_txt->properties["anim"] = "fade_slide_in_delayed";
    } else if (category == TemplateCategory::TitleCard) {
        auto bg = std::make_shared<Node>();
        bg->name = "background";
        bg->type = "Shape";
        bg->properties["shape"] = "fullscreen_rect";
        bg->properties["anim"] = "fade_in";

        auto title_n = std::make_shared<Node>();
        title_n->name = "title";
        title_n->type = "Text";
        title_n->properties["text"] = get_param("title");
        title_n->properties["anim"] = "scale_fade_in";

        auto sub_n = std::make_shared<Node>();
        sub_n->name = "subtitle";
        sub_n->type = "Text";
        sub_n->properties["text"] = get_param("subtitle");
        sub_n->properties["anim"] = "fade_in_delayed";
    } else if (category == TemplateCategory::Counter) {
        auto num = std::make_shared<Node>();
        num->name = "counter_display";
        num->type = "Text";
        num->properties["expression"] = "floor(lerp(start_val, end_val, t))";
        num->properties["anim"] = "count_up";
    } else if (category == TemplateCategory::LogoReveal) {
        auto mask = std::make_shared<Node>();
        mask->name = "reveal_mask";
        mask->type = "Mask";
        mask->properties["anim"] = "wipe_reveal";

        auto logo = std::make_shared<Node>();
        logo->name = "logo";
        logo->type = "Image";
        logo->properties["source"] = get_param("logo_image");
        logo->properties["anim"] = "scale_up_subtle";
    }

    return root;
}
// ===========================================================================
// MotionTemplateLibrary implementation
// ===========================================================================

MotionTemplateLibrary::MotionTemplateLibrary() {
    build_defaults();
}

const MotionTemplate* MotionTemplateLibrary::get(const std::string& name) const {
    auto it = templates_.find(name);
    return (it != templates_.end()) ? &it->second : nullptr;
}

std::vector<std::string> MotionTemplateLibrary::list_names() const {
    std::vector<std::string> names;
    names.reserve(templates_.size());
    for (const auto& kv : templates_) names.push_back(kv.first);
    return names;
}

std::vector<const MotionTemplate*> MotionTemplateLibrary::list_by_category(TemplateCategory cat) const {
    std::vector<const MotionTemplate*> result;
    for (const auto& kv : templates_) {
        if (kv.second.category == cat) result.push_back(&kv.second);
    }
    return result;
}

bool MotionTemplateLibrary::import_template(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) return false;

    std::stringstream ss;
    ss << ifs.rdbuf();
    std::string data = ss.str();

    // Simple key=value parsing for template definition
    MotionTemplate tpl;
    std::istringstream stream(data);
    std::string line;
    while (std::getline(stream, line)) {
        auto eq = line.find("=");
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (key == "name") tpl.name = val;
        else if (key == "duration") tpl.duration = std::stod(val);
        else if (key == "category") {
            if (val == "LowerThird") tpl.category = TemplateCategory::LowerThird;
            else if (val == "TitleCard") tpl.category = TemplateCategory::TitleCard;
            else if (val == "EndCredits") tpl.category = TemplateCategory::EndCredits;
            else if (val == "LogoReveal") tpl.category = TemplateCategory::LogoReveal;
            else if (val == "Transition") tpl.category = TemplateCategory::Transition;
            else if (val == "CallOut") tpl.category = TemplateCategory::CallOut;
            else if (val == "SocialMedia") tpl.category = TemplateCategory::SocialMedia;
            else if (val == "Counter") tpl.category = TemplateCategory::Counter;
            else if (val == "ProgressBar") tpl.category = TemplateCategory::ProgressBar;
        }
        else if (key == "node_graph") tpl.node_graph_serialized = val;
    }

    if (tpl.name.empty()) return false;
    templates_[tpl.name] = tpl;
    return true;
}

bool MotionTemplateLibrary::export_template(const MotionTemplate& tpl, const std::string& path) const {
    std::ofstream ofs(path);
    if (!ofs.is_open()) return false;

    ofs << "name=" << tpl.name << '\n';
    ofs << "category=" << template_category_name(tpl.category) << '\n';
    ofs << "duration=" << tpl.duration << '\n';
    ofs << "node_graph=" << tpl.node_graph_serialized << '\n';

    for (const auto& p : tpl.params) {
        ofs << "param." << p.name << ".type=" << static_cast<i32>(p.type) << '\n';
        ofs << "param." << p.name << ".default=" << p.default_value << '\n';
        ofs << "param." << p.name << ".min=" << p.min_value << '\n';
        ofs << "param." << p.name << ".max=" << p.max_value << '\n';
    }

    return true;
}
// ===========================================================================
// MotionTemplateLibrary::build_defaults
// ===========================================================================

void MotionTemplateLibrary::build_defaults() {
    {
        MotionTemplate t;
        t.name = "SimpleTitle";
        t.category = TemplateCategory::TitleCard;
        t.duration = 5.0;
        t.params.push_back({"title", ParamType::Text, "Your Title", 0, 0});
        t.params.push_back({"subtitle", ParamType::Text, "Subtitle", 0, 0});
        t.params.push_back({"font_size", ParamType::Number, "72", 12, 200});
        t.params.push_back({"text_color", ParamType::Color, "#FFFFFF", 0, 0});
        t.node_graph_serialized = "{bg:fade_in,title:scale_up,subtitle:fade_in_delay}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "LowerThirdSlide";
        t.category = TemplateCategory::LowerThird;
        t.duration = 4.0;
        t.params.push_back({"name_text", ParamType::Text, "Name", 0, 0});
        t.params.push_back({"title_text", ParamType::Text, "Title", 0, 0});
        t.params.push_back({"bar_color", ParamType::Color, "#3399FF", 0, 0});
        t.params.push_back({"font", ParamType::Font, "Arial", 0, 0});
        t.node_graph_serialized = "{bar:slide_left,name:fade_slide,title:fade_slide_delay}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "LogoFade";
        t.category = TemplateCategory::LogoReveal;
        t.duration = 3.0;
        t.params.push_back({"logo_image", ParamType::Image, "", 0, 0});
        t.params.push_back({"bg_color", ParamType::Color, "#000000", 0, 0});
        t.node_graph_serialized = "{bg:solid,logo:fade_scale_in}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "CountdownTimer";
        t.category = TemplateCategory::Counter;
        t.duration = 10.0;
        t.params.push_back({"start_value", ParamType::Number, "10", 0, 9999});
        t.params.push_back({"end_value", ParamType::Number, "0", 0, 9999});
        t.params.push_back({"text_color", ParamType::Color, "#FFFFFF", 0, 0});
        t.params.push_back({"font_size", ParamType::Number, "120", 12, 500});
        t.node_graph_serialized = "{counter:count_down,bg:none}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "EndCreditsRoll";
        t.category = TemplateCategory::EndCredits;
        t.duration = 30.0;
        t.params.push_back({"credits_text", ParamType::Text, "Director\nProducer\nEditor", 0, 0});
        t.params.push_back({"scroll_speed", ParamType::Number, "50", 10, 200});
        t.params.push_back({"text_color", ParamType::Color, "#FFFFFF", 0, 0});
        t.node_graph_serialized = "{text:scroll_up,bg:solid_black}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "CallOutBubble";
        t.category = TemplateCategory::CallOut;
        t.duration = 4.0;
        t.params.push_back({"label", ParamType::Text, "Note", 0, 0});
        t.params.push_back({"pointer_x", ParamType::Number, "0.5", 0.0, 1.0});
        t.params.push_back({"pointer_y", ParamType::Number, "0.5", 0.0, 1.0});
        t.params.push_back({"bubble_color", ParamType::Color, "#FFCC00", 0, 0});
        t.node_graph_serialized = "{line:draw_in,bubble:pop_in,text:fade_in}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "SocialMediaFollow";
        t.category = TemplateCategory::SocialMedia;
        t.duration = 5.0;
        t.params.push_back({"handle", ParamType::Text, "@username", 0, 0});
        t.params.push_back({"platform_icon", ParamType::Image, "", 0, 0});
        t.params.push_back({"accent_color", ParamType::Color, "#1DA1F2", 0, 0});
        t.node_graph_serialized = "{icon:bounce_in,handle:slide_right,bg:rounded_rect_fade}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "ProgressBarAnim";
        t.category = TemplateCategory::ProgressBar;
        t.duration = 3.0;
        t.params.push_back({"progress", ParamType::Number, "0.75", 0.0, 1.0});
        t.params.push_back({"label", ParamType::Text, "Loading...", 0, 0});
        t.params.push_back({"bar_color", ParamType::Color, "#00CC66", 0, 0});
        t.params.push_back({"bg_color", ParamType::Color, "#333333", 0, 0});
        t.node_graph_serialized = "{track:fade_in,fill:width_anim,label:fade_in,pct:count_up}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "WipeTransition";
        t.category = TemplateCategory::Transition;
        t.duration = 1.0;
        t.params.push_back({"wipe_angle", ParamType::Number, "0", 0, 360});
        t.params.push_back({"wipe_color", ParamType::Color, "#000000", 0, 0});
        t.params.push_back({"feather", ParamType::Number, "20", 0, 200});
        t.node_graph_serialized = "{mask:wipe_linear}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "BoldLowerThird";
        t.category = TemplateCategory::LowerThird;
        t.duration = 5.0;
        t.params.push_back({"name_text", ParamType::Text, "Speaker Name", 0, 0});
        t.params.push_back({"title_text", ParamType::Text, "Job Title", 0, 0});
        t.params.push_back({"bg_color", ParamType::Color, "#222222", 0, 0});
        t.params.push_back({"accent_color", ParamType::Color, "#FF4444", 0, 0});
        t.node_graph_serialized = "{block:scale_x_in,name:fade_slide,title:fade_slide_delay,line:draw_in}";
        templates_[t.name] = t;
    }

    {
        MotionTemplate t;
        t.name = "MinimalTitle";
        t.category = TemplateCategory::TitleCard;
        t.duration = 4.0;
        t.params.push_back({"title", ParamType::Text, "TITLE", 0, 0});
        t.params.push_back({"line_color", ParamType::Color, "#FFFFFF", 0, 0});
        t.node_graph_serialized = "{line:draw_center_out,title:fade_in_up}";
        templates_[t.name] = t;
    }

}
// ===========================================================================
// LowerThirdGenerator implementation
// ===========================================================================

std::shared_ptr<Node> LowerThirdGenerator::generate_node_graph() const {
    auto root = std::make_shared<Node>();
    root->name = "lower_third_root";
    root->type = "Group";

    // Background bar node
    auto bg_bar = std::make_shared<Node>();
    bg_bar->name = "bg_bar";
    bg_bar->type = "Shape";
    bg_bar->properties["shape"] = "rectangle";
    bg_bar->properties["width"] = "400";
    bg_bar->properties["height"] = "80";
    bg_bar->properties["position_x"] = "200";
    bg_bar->properties["position_y"] = "620";
    bg_bar->properties["color_r"] = std::to_string(bg_color[0]);
    bg_bar->properties["color_g"] = std::to_string(bg_color[1]);
    bg_bar->properties["color_b"] = std::to_string(bg_color[2]);
    bg_bar->properties["color_a"] = std::to_string(bg_color[3]);
    bg_bar->properties["anim_type"] = "slide_in_left";
    bg_bar->properties["anim_duration"] = std::to_string(anim_duration);
    bg_bar->properties["anim_easing"] = "EaseOut";

    // Accent bar (colored strip on left)
    auto accent = std::make_shared<Node>();
    accent->name = "accent_bar";
    accent->type = "Shape";
    accent->properties["shape"] = "rectangle";
    accent->properties["width"] = "6";
    accent->properties["height"] = "80";
    accent->properties["position_x"] = "0";
    accent->properties["position_y"] = "620";
    accent->properties["color_r"] = std::to_string(bar_color[0]);
    accent->properties["color_g"] = std::to_string(bar_color[1]);
    accent->properties["color_b"] = std::to_string(bar_color[2]);
    accent->properties["color_a"] = std::to_string(bar_color[3]);
    accent->properties["anim_type"] = "slide_in_left";
    accent->properties["anim_duration"] = std::to_string(anim_duration * 0.8);
    accent->properties["anim_easing"] = "EaseOut";

    // Name text node
    auto name_node = std::make_shared<Node>();
    name_node->name = "name_label";
    name_node->type = "Text";
    name_node->properties["text"] = name_text;
    name_node->properties["font_size"] = "28";
    name_node->properties["font_weight"] = "bold";
    name_node->properties["position_x"] = "20";
    name_node->properties["position_y"] = "630";
    name_node->properties["color_r"] = std::to_string(text_color[0]);
    name_node->properties["color_g"] = std::to_string(text_color[1]);
    name_node->properties["color_b"] = std::to_string(text_color[2]);
    name_node->properties["anim_type"] = "fade_slide_in";
    name_node->properties["anim_delay"] = std::to_string(anim_duration * 0.3);
    name_node->properties["anim_duration"] = std::to_string(anim_duration * 0.5);
    name_node->properties["anim_easing"] = "EaseOut";

    // Title text node
    auto title_node = std::make_shared<Node>();
    title_node->name = "title_label";
    title_node->type = "Text";
    title_node->properties["text"] = title_text;
    title_node->properties["font_size"] = "18";
    title_node->properties["font_weight"] = "normal";
    title_node->properties["position_x"] = "20";
    title_node->properties["position_y"] = "662";
    title_node->properties["color_r"] = std::to_string(text_color[0] * 0.8f);
    title_node->properties["color_g"] = std::to_string(text_color[1] * 0.8f);
    title_node->properties["color_b"] = std::to_string(text_color[2] * 0.8f);
    title_node->properties["anim_type"] = "fade_slide_in";
    title_node->properties["anim_delay"] = std::to_string(anim_duration * 0.5);
    title_node->properties["anim_duration"] = std::to_string(anim_duration * 0.5);
    title_node->properties["anim_easing"] = "EaseOut";

    // Style-specific adjustments
    switch (style) {
        case LowerThirdStyle::SlideBar:
            // Default slide-in behavior (already set above)
            break;
        case LowerThirdStyle::FadeBox:
            bg_bar->properties["anim_type"] = "fade_in";
            accent->properties["anim_type"] = "fade_in";
            name_node->properties["anim_type"] = "fade_in";
            title_node->properties["anim_type"] = "fade_in";
            break;
        case LowerThirdStyle::MinimalLine:
            bg_bar->properties["color_a"] = "0";
            accent->properties["height"] = "2";
            accent->properties["width"] = "400";
            accent->properties["position_y"] = "655";
            accent->properties["anim_type"] = "draw_in_left";
            break;
        case LowerThirdStyle::BoldBlock:
            bg_bar->properties["height"] = "100";
            bg_bar->properties["color_a"] = "0.9";
            accent->properties["width"] = "10";
            name_node->properties["font_size"] = "34";
            break;
    }

    return root;
}
// ===========================================================================
// TitleCardGenerator implementation
// ===========================================================================

std::shared_ptr<Node> TitleCardGenerator::generate_node_graph() const {
    auto root = std::make_shared<Node>();
    root->name = "title_card_root";
    root->type = "Group";

    // Background
    auto bg = std::make_shared<Node>();
    bg->name = "background";
    bg->type = "Shape";
    bg->properties["shape"] = "fullscreen_rect";
    bg->properties["color_r"] = std::to_string(bg_color[0]);
    bg->properties["color_g"] = std::to_string(bg_color[1]);
    bg->properties["color_b"] = std::to_string(bg_color[2]);
    bg->properties["color_a"] = std::to_string(bg_color[3]);
    bg->properties["anim_type"] = "fade_in";
    bg->properties["anim_duration"] = std::to_string(anim_duration * 0.4);

    // Title text
    auto title_node = std::make_shared<Node>();
    title_node->name = "title";
    title_node->type = "Text";
    title_node->properties["text"] = title;
    title_node->properties["font_size"] = std::to_string(72);
    title_node->properties["font_weight"] = "bold";
    title_node->properties["text_align"] = "center";
    title_node->properties["position_x"] = "center";
    title_node->properties["position_y"] = "center";
    title_node->properties["color_r"] = std::to_string(title_color[0]);
    title_node->properties["color_g"] = std::to_string(title_color[1]);
    title_node->properties["color_b"] = std::to_string(title_color[2]);

    // Subtitle text
    auto sub_node = std::make_shared<Node>();
    sub_node->name = "subtitle";
    sub_node->type = "Text";
    sub_node->properties["text"] = subtitle;
    sub_node->properties["font_size"] = std::to_string(36);
    sub_node->properties["font_weight"] = "normal";
    sub_node->properties["text_align"] = "center";
    sub_node->properties["position_x"] = "center";
    sub_node->properties["position_y"] = "center_below";
    sub_node->properties["color_r"] = std::to_string(sub_color[0]);
    sub_node->properties["color_g"] = std::to_string(sub_color[1]);
    sub_node->properties["color_b"] = std::to_string(sub_color[2]);

    // Background style-specific animation
    switch (background_style) {
        case BackgroundStyle::Solid:
            title_node->properties["anim_type"] = "scale_fade_in";
            title_node->properties["anim_duration"] = std::to_string(anim_duration * 0.6);
            title_node->properties["anim_easing"] = "EaseOut";
            sub_node->properties["anim_type"] = "fade_in";
            sub_node->properties["anim_delay"] = std::to_string(anim_duration * 0.4);
            sub_node->properties["anim_duration"] = std::to_string(anim_duration * 0.4);
            break;
        case BackgroundStyle::Gradient:
            title_node->properties["anim_type"] = "fade_in";
            title_node->properties["anim_duration"] = std::to_string(anim_duration * 0.5);
            title_node->properties["anim_easing"] = "EaseInOut";
            sub_node->properties["anim_type"] = "fade_in";
            sub_node->properties["anim_delay"] = std::to_string(anim_duration * 0.3);
            sub_node->properties["anim_duration"] = std::to_string(anim_duration * 0.5);
            break;
        case BackgroundStyle::Blur:
            title_node->properties["anim_type"] = "fade_in";
            title_node->properties["anim_duration"] = std::to_string(anim_duration * 0.5);
            title_node->properties["anim_easing"] = "EaseInOut";
            sub_node->properties["anim_type"] = "fade_in_up";
            sub_node->properties["anim_delay"] = std::to_string(anim_duration * 0.5);
            sub_node->properties["anim_duration"] = std::to_string(anim_duration * 0.4);
            break;
    }

    return root;
}

} // namespace hola
