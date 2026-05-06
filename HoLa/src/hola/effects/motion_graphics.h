// hola/effects/motion_graphics.h - 动态图形预设
// 对标 AE 动态图形模板 / Premiere MOGRT / Fusion 宏：
// - 预制动画模板（标题/转场/下三分之一/Logo动画）
// - 参数化模板（用户可调文字/颜色/时长）
// - 模板导入/导出
// - 关键帧动画预设（弹性/惯性/过冲）
// - 表达式驱动动画

#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: animation/
//   Target direction: Direction 09 - Animation
// Dependencies on this file should gradually shift to the new location.

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <sstream>

namespace hola {

using i32 = int32_t;
using f32 = float;
using f64 = double;

struct Rational {
    i32 num;
    i32 den;
    f64 to_double() const { return static_cast<f64>(num) / den; }
};

// Forward declarations
class Signal;

// ---------------------------------------------------------------------------
// Node base class
// ---------------------------------------------------------------------------
class Node {
public:
    virtual ~Node() = default;
    std::string name;
    std::string type;
    std::map<std::string, std::string> properties;

    virtual void process(f64 time) {}
    virtual std::shared_ptr<Node> clone() const {
        auto n = std::make_shared<Node>();
        n->name = name;
        n->type = type;
        n->properties = properties;
        return n;
    }
};

// ---------------------------------------------------------------------------
// EasingType
// ---------------------------------------------------------------------------
enum class EasingType : i32 {
    Linear,
    EaseIn,
    EaseOut,
    EaseInOut,
    BounceIn,
    BounceOut,
    ElasticIn,
    ElasticOut,
    BackIn,
    BackOut,
    ExpoIn,
    ExpoOut,
    CircIn,
    CircOut,
    Spring
};

// ---------------------------------------------------------------------------
// EasingFunction - evaluates easing curves
// ---------------------------------------------------------------------------
class EasingFunction {
public:
    static f64 evaluate(EasingType type, f64 t);

private:
    static f64 bounce_out(f64 t);
    static f64 bounce_in(f64 t);
    static f64 elastic_out(f64 t);
    static f64 elastic_in(f64 t);
    static f64 back_in(f64 t);
    static f64 back_out(f64 t);
    static f64 spring(f64 t);
};

// ---------------------------------------------------------------------------
// Keyframe
// ---------------------------------------------------------------------------
struct Keyframe {
    f64 time;       // normalized 0..1
    f64 value;
    EasingType easing = EasingType::Linear;
};

// ---------------------------------------------------------------------------
// AnimPreset - animation preset definition
// ---------------------------------------------------------------------------
class AnimPreset {
public:
    std::string name;
    std::string property_name;   // e.g. "opacity", "scale", "position_x"
    std::vector<Keyframe> keyframes;
    f64 duration = 1.0;          // seconds
    std::string category;        // e.g. "Fade", "Scale", "Slide"

    AnimPreset() = default;
    AnimPreset(const std::string& name, const std::string& prop,
               const std::vector<Keyframe>& kf, f64 dur,
               const std::string& cat);

    f64 evaluate(f64 t) const;   // sample value at normalized time
};

// ---------------------------------------------------------------------------
// AnimPresetLibrary - built-in animation presets
// ---------------------------------------------------------------------------
class AnimPresetLibrary {
public:
    AnimPresetLibrary();

    const AnimPreset* get(const std::string& name) const;
    std::vector<std::string> list_names() const;
    std::vector<const AnimPreset*> list_by_category(const std::string& cat) const;

private:
    void build_defaults();
    std::map<std::string, AnimPreset> presets_;
};

// ---------------------------------------------------------------------------
// TemplateParam
// ---------------------------------------------------------------------------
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
};

// ---------------------------------------------------------------------------
// TemplateCategory
// ---------------------------------------------------------------------------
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

// ---------------------------------------------------------------------------
// MotionTemplate - parameterizable motion graphics template
// ---------------------------------------------------------------------------
class MotionTemplate {
public:
    std::string name;
    TemplateCategory category = TemplateCategory::TitleCard;
    std::vector<TemplateParam> params;
    std::string node_graph_serialized;   // JSON-like serialized graph
    f64 duration = 5.0;

    void set_param(const std::string& name, const std::string& value);
    std::string get_param(const std::string& name) const;

    std::shared_ptr<Node> instantiate() const;

private:
    std::map<std::string, std::string> param_values_;
};

// ---------------------------------------------------------------------------
// MotionTemplateLibrary
// ---------------------------------------------------------------------------
class MotionTemplateLibrary {
public:
    MotionTemplateLibrary();

    const MotionTemplate* get(const std::string& name) const;
    std::vector<std::string> list_names() const;
    std::vector<const MotionTemplate*> list_by_category(TemplateCategory cat) const;

    bool import_template(const std::string& path);
    bool export_template(const MotionTemplate& tpl, const std::string& path) const;

private:
    void build_defaults();
    std::map<std::string, MotionTemplate> templates_;
};

// ---------------------------------------------------------------------------
// LowerThirdGenerator
// ---------------------------------------------------------------------------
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
    f32 bg_color[4]   = {0.0f, 0.0f, 0.0f, 0.7f};
    LowerThirdStyle style = LowerThirdStyle::SlideBar;
    f64 anim_duration = 0.8;

    std::shared_ptr<Node> generate_node_graph() const;
};

// ---------------------------------------------------------------------------
// TitleCardGenerator
// ---------------------------------------------------------------------------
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
    f32 bg_color[4]    = {0.1f, 0.1f, 0.15f, 1.0f};
    f32 title_color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    f32 sub_color[4]   = {0.7f, 0.7f, 0.7f, 1.0f};
    f64 anim_duration  = 1.2;

    std::shared_ptr<Node> generate_node_graph() const;
};

} // namespace hola
