#pragma once

#include "hola/core/types.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hola {

class Node;

enum class ParamType : i32 {
    Text,
    Color,
    Number,
    Font,
    Image
};

struct TemplateParam {
    std::string name;
    ParamType type = ParamType::Text;
    std::string default_value;
    f64 min_value = 0.0;
    f64 max_value = 1.0;
    std::vector<std::string> choice_values;
    std::vector<std::string> choice_display_names;
};

enum class TemplateCategory : i32 {
    LowerThird,
    TitleCard,
    EndCredits,
    LogoReveal,
    Transition,
    CallOut,
    SocialMedia,
    Counter,
    ProgressBar
};

const char* template_category_name(TemplateCategory cat);

class MotionTemplate {
public:
    std::string name;
    TemplateCategory category = TemplateCategory::TitleCard;
    std::vector<TemplateParam> params;
    std::string node_graph_serialized;
    f64 duration = 5.0;

    void set_param(const std::string& name, const std::string& value);
    std::string get_param(const std::string& name) const;

    std::shared_ptr<Node> instantiate() const;

private:
    std::map<std::string, std::string> param_values_;
};

enum class LowerThirdStyle : i32 {
    SlideBar,
    FadeBox,
    MinimalLine,
    BoldBlock
};

class LowerThirdGenerator {
public:
    std::string name_text = "Name";
    std::string title_text = "Title";
    f32 bar_color[4] = {0.2f, 0.6f, 1.0f, 1.0f};
    f32 text_color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    f32 bg_color[4] = {0.0f, 0.0f, 0.0f, 0.7f};
    LowerThirdStyle style = LowerThirdStyle::SlideBar;
    f64 anim_duration = 0.8;

    std::shared_ptr<Node> generate_node_graph() const;
};

enum class BackgroundStyle : i32 {
    Solid,
    Gradient,
    Blur
};

class TitleCardGenerator {
public:
    std::string title = "Title";
    std::string subtitle = "Subtitle";
    BackgroundStyle background_style = BackgroundStyle::Solid;
    f32 bg_color[4] = {0.1f, 0.1f, 0.15f, 1.0f};
    f32 title_color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    f32 sub_color[4] = {0.7f, 0.7f, 0.7f, 1.0f};
    f64 anim_duration = 1.2;

    std::shared_ptr<Node> generate_node_graph() const;
};

} // namespace hola

namespace hola {

inline const char* template_category_name(TemplateCategory cat) {
    switch (cat) {
    case TemplateCategory::LowerThird: return "LowerThird";
    case TemplateCategory::TitleCard: return "TitleCard";
    case TemplateCategory::EndCredits: return "EndCredits";
    case TemplateCategory::LogoReveal: return "LogoReveal";
    case TemplateCategory::Transition: return "Transition";
    case TemplateCategory::CallOut: return "CallOut";
    case TemplateCategory::SocialMedia: return "SocialMedia";
    case TemplateCategory::Counter: return "Counter";
    case TemplateCategory::ProgressBar: return "ProgressBar";
    }
    return "Unknown";
}

inline void MotionTemplate::set_param(const std::string& name, const std::string& value) {
    param_values_[name] = value;
}

inline std::string MotionTemplate::get_param(const std::string& name) const {
    const auto current = param_values_.find(name);
    if (current != param_values_.end()) {
        return current->second;
    }

    for (const auto& parameter : params) {
        if (parameter.name == name) {
            return parameter.default_value;
        }
    }

    return {};
}

} // namespace hola
