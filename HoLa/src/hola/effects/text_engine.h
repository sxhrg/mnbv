// hola/effects/text_engine.h - 专业字幕/标题引擎
// 对标 AE 文字图层 / PR 字幕 / DaVinci Resolve Text+：
// - 富文本排版（多字体/多样式/段落）
// - 路径文字 / 沿路径动画
// - 逐字符 3D 变换动画
// - SRT/ASS/VTT 字幕导入导出
// - 文字模板系统
#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: geo/ (or new text/)
//   Target direction: Direction 05 - Text
// Dependencies on this file should gradually shift to the new location.

#include "../node/node.h"
#include "hola/core/types.h"
#include "hola/core/signal.h"
#include "hola/animation/keyframe.h"
#include "hola/compositing/compositor.h"
#include <vector>
#include <string>
#include <memory>
#include <array>
#include <unordered_map>

namespace hola {

// ---- 文字对齐 ----
enum class TextAlign : i32 {
    Left, Center, Right, Justify
};

enum class TextVAlign : i32 {
    Top, Center, Bottom
};

// ---- 文字装饰 ----
enum class TextDecoration : i32 {
    None = 0,
    Underline = 1 << 0,
    Strikethrough = 1 << 1,
    Overline = 1 << 2,
};

// ---- 文字大小写变换 ----
enum class TextCase : i32 {
    Normal, Upper, Lower, SmallCaps, TitleCase
};

// ---- 字体样式 ----
struct FontStyle {
    std::string family = "Arial";
    f32 size = 72.0f;                   // 点数
    f32 weight = 400.0f;                // 100-900 (400=Regular, 700=Bold)
    bool italic = false;
    f32 letter_spacing = 0.0f;          // 字间距（像素）
    f32 line_height = 1.2f;             // 行高倍数
    f32 baseline_shift = 0.0f;          // 基线偏移
    TextCase text_case = TextCase::Normal;
    i32 decoration = 0;                 // TextDecoration 位掩码

    // 填充
    f32 fill_color[4] = {1, 1, 1, 1};  // RGBA
    bool fill_enabled = true;

    // 描边
    f32 stroke_color[4] = {0, 0, 0, 1};
    f32 stroke_width = 0.0f;
    bool stroke_over_fill = true;       // 描边在填充之上

    // 阴影
    f32 shadow_color[4] = {0, 0, 0, 0.5f};
    f32 shadow_offset_x = 2.0f;
    f32 shadow_offset_y = 2.0f;
    f32 shadow_blur = 4.0f;
    bool shadow_enabled = false;

    // 背景框
    f32 bg_color[4] = {0, 0, 0, 0.6f};
    f32 bg_padding = 4.0f;
    f32 bg_corner_radius = 0.0f;
    bool bg_enabled = false;
};

// ---- 富文本片段（一段连续相同样式的文字）----
struct TextSpan {
    std::string text;
    FontStyle style;
    i32 start_index = 0;    // 在完整文本中的起始字符索引
    i32 length = 0;
};

// ---- 排版后的字形信息 ----
struct GlyphInfo {
    u32 codepoint = 0;
    i32 span_index = 0;         // 所属 TextSpan
    i32 char_index = 0;         // 在完整文本中的字符索引
    f32 x = 0, y = 0;           // 基线位置
    f32 advance_x = 0;          // 水平推进
    f32 width = 0, height = 0;  // 字形包围盒
    f32 bearing_x = 0, bearing_y = 0;
    // 逐字符动画用
    f32 center_x = 0, center_y = 0;
    i32 line_index = 0;
    i32 word_index = 0;
};

// ---- 排版行信息 ----
struct TextLine {
    i32 first_glyph = 0;
    i32 glyph_count = 0;
    f32 x = 0, y = 0;
    f32 width = 0, height = 0;
    f32 ascent = 0, descent = 0;
};

// ---- 文字排版引擎 ----
class TextLayout {
public:
    TextLayout();

    // 设置排版区域
    void set_bounds(f32 width, f32 height);
    f32 bounds_width() const { return bounds_w_; }
    f32 bounds_height() const { return bounds_h_; }

    // 对齐
    void set_align(TextAlign h, TextVAlign v);
    TextAlign align() const { return align_; }
    TextVAlign valign() const { return valign_; }

    // 段落设置
    void set_paragraph_spacing(f32 s) { para_spacing_ = s; }
    void set_word_wrap(bool v) { word_wrap_ = v; }
    void set_max_lines(i32 n) { max_lines_ = n; }

    // 设置文本内容
    void set_text(const std::string& text, const FontStyle& default_style);
    void set_rich_text(const std::vector<TextSpan>& spans);

    // 执行排版
    void layout();

    // 排版结果
    const std::vector<GlyphInfo>& glyphs() const { return glyphs_; }
    const std::vector<TextLine>& lines() const { return lines_; }
    f32 content_width() const { return content_w_; }
    f32 content_height() const { return content_h_; }

    // 命中测试
    i32 hit_test(f32 x, f32 y) const;
    void get_caret_position(i32 char_index, f32& x, f32& y) const;

private:
    void break_lines();
    void apply_alignment();
    f32 measure_char_width(u32 codepoint, const FontStyle& style) const;

    std::vector<TextSpan> spans_;
    std::vector<GlyphInfo> glyphs_;
    std::vector<TextLine> lines_;
    f32 bounds_w_ = 1920, bounds_h_ = 1080;
    f32 content_w_ = 0, content_h_ = 0;
    TextAlign align_ = TextAlign::Center;
    TextVAlign valign_ = TextVAlign::Center;
    f32 para_spacing_ = 0;
    bool word_wrap_ = true;
    i32 max_lines_ = 0;
};

// ---- 路径文字 ----
class TextOnPath {
public:
    struct PathVertex {
        f32 x = 0;
        f32 y = 0;
        f32 in_tangent_x = 0;
        f32 in_tangent_y = 0;
        f32 out_tangent_x = 0;
        f32 out_tangent_y = 0;
    };

    struct PathPoint {
        f32 x, y;
        f32 tangent_x = 1, tangent_y = 0;
        f32 t = 0;  // 路径参数 [0,1]
    };

    TextOnPath();

    // 路径定义（贝塞尔控制点）
    void set_path(const std::vector<PathVertex>& vertices, bool closed);

    // 文字在路径上的偏移
    void set_first_margin(f32 m) { first_margin_ = m; }
    void set_last_margin(f32 m) { last_margin_ = m; }
    void set_perpendicular_offset(f32 o) { perp_offset_ = o; }
    void set_force_alignment(bool v) { force_align_ = v; }
    void set_reverse(bool v) { reverse_ = v; }

    // 将排版后的字形映射到路径上
    void apply(std::vector<GlyphInfo>& glyphs) const;

    // 采样路径上的点
    PathPoint sample(f32 t) const;
    f32 total_length() const { return total_length_; }

private:
    void build_arc_length_table();

    std::vector<PathVertex> vertices_;
    bool closed_ = false;
    f32 first_margin_ = 0;
    f32 last_margin_ = 0;
    f32 perp_offset_ = 0;
    bool force_align_ = false;
    bool reverse_ = false;
    f32 total_length_ = 0;

    // 弧长参数化查找表
    struct ArcEntry { f32 t; f32 arc_length; };
    std::vector<ArcEntry> arc_table_;
};

// ---- 逐字符动画器 ----
class TextAnimator {
public:
    // 选择器：决定哪些字符受动画影响
    struct Selector {
        enum class Based : i32 { Characters, Words, Lines };
        enum class Shape : i32 { Square, RampUp, RampDown, Triangle, Round, Smooth };

        Based based = Based::Characters;
        Shape shape = Shape::Square;
        f32 start = 0.0f;          // 范围起始 [0,1]
        f32 end = 1.0f;            // 范围结束 [0,1]
        f32 offset = 0.0f;         // 偏移（可动画）
        f32 amount = 1.0f;         // 强度
        bool randomize = false;
        i32 random_seed = 0;
        f32 smoothness = 1.0f;     // 平滑度
        f32 ease_high = 0.0f;      // 高值缓动
        f32 ease_low = 0.0f;       // 低值缓动
    };

    // 动画属性
    struct Properties {
        f32 position_x = 0, position_y = 0, position_z = 0;
        f32 scale_x = 100, scale_y = 100;
        f32 rotation = 0;
        f32 opacity = 100;          // 百分比
        f32 fill_color[4] = {0, 0, 0, 0};  // 偏移量
        f32 stroke_color[4] = {0, 0, 0, 0};
        f32 stroke_width = 0;
        f32 tracking = 0;           // 字间距偏移
        f32 line_spacing = 0;
        f32 blur = 0;
        bool fill_color_active = false;
        bool stroke_color_active = false;
    };

    TextAnimator();
    explicit TextAnimator(const std::string& name);

    const std::string& name() const { return name_; }

    Selector& selector() { return selector_; }
    Properties& properties() { return props_; }
    AnimationManager& animation() { return *animation_; }

    // 计算每个字符的动画权重
    void compute_weights(const std::vector<GlyphInfo>& glyphs,
                         std::vector<f32>& weights) const;

    // 应用动画到字形
    void apply(std::vector<GlyphInfo>& glyphs, const Rational& time) const;

private:
    f32 selector_value(f32 normalized_pos) const;

    std::string name_;
    Selector selector_;
    Properties props_;
    std::unique_ptr<AnimationManager> animation_ = std::make_unique<AnimationManager>();
};

// ---- 字幕格式 ----
struct SubtitleEntry {
    Rational start_time;
    Rational end_time;
    std::string text;
    FontStyle style;
    f32 position_x = 0.5f;     // 归一化位置
    f32 position_y = 0.9f;
    TextAlign align = TextAlign::Center;
};

class SubtitleIO {
public:
    // SRT
    static bool import_srt(const std::string& path, std::vector<SubtitleEntry>& entries);
    static bool export_srt(const std::string& path, const std::vector<SubtitleEntry>& entries);

    // ASS/SSA
    static bool import_ass(const std::string& path, std::vector<SubtitleEntry>& entries);
    static bool export_ass(const std::string& path, const std::vector<SubtitleEntry>& entries,
                           i32 video_width = 1920, i32 video_height = 1080);

    // WebVTT
    static bool import_vtt(const std::string& path, std::vector<SubtitleEntry>& entries);
    static bool export_vtt(const std::string& path, const std::vector<SubtitleEntry>& entries);
};

// ---- 文字模板 ----
struct TextTemplate {
    std::string name;
    std::string category;           // "Lower Third", "Title", "Credits" 等
    std::string preview_path;       // 缩略图路径

    // 模板参数（用户可修改的部分）
    struct Param {
        std::string id;
        std::string label;
        enum class Type : i32 { Text, Font, Color, Number, Toggle };
        Type type = Type::Text;
        std::string default_value;
    };
    std::vector<Param> params;

    // 模板数据（序列化的图层/动画配置）
    std::string template_data;
};

class TextTemplateManager {
public:
    TextTemplateManager();

    void add_search_path(const std::string& dir);
    void scan();

    const std::vector<TextTemplate>& templates() const { return templates_; }
    std::vector<TextTemplate> templates_in_category(const std::string& cat) const;
    const TextTemplate* find(const std::string& name) const;

    // 从模板创建文字节点
    NodePtr instantiate(const TextTemplate& tmpl,
                        const std::unordered_map<std::string, std::string>& params) const;

private:
    std::vector<std::string> search_paths_;
    std::vector<TextTemplate> templates_;
};

// ---- 文字渲染器（CPU 光栅化）----
class TextRasterizer {
public:
    TextRasterizer();

    // 光栅化排版后的文字到 RGBA 缓冲
    void rasterize(const TextLayout& layout,
                   const std::vector<TextSpan>& spans,
                   f32* rgba_data, i32 width, i32 height) const;

    // 光栅化单个字形（内部使用 SDF 或位图）
    void rasterize_glyph(u32 codepoint, const FontStyle& style,
                         f32* alpha_data, i32 buf_w, i32 buf_h,
                         f32 x, f32 y) const;

    // SDF（Signed Distance Field）模式
    bool sdf_enabled() const { return sdf_enabled_; }
    void set_sdf_enabled(bool v) { sdf_enabled_ = v; }
    f32 sdf_spread() const { return sdf_spread_; }
    void set_sdf_spread(f32 s) { sdf_spread_ = s; }

    // 抗锯齿
    enum class AAMode : i32 { None, Grayscale, Subpixel };
    AAMode aa_mode() const { return aa_mode_; }
    void set_aa_mode(AAMode m) { aa_mode_ = m; }

private:
    void render_fill(const GlyphInfo& glyph, const FontStyle& style,
                     f32* rgba, i32 w, i32 h) const;
    void render_stroke(const GlyphInfo& glyph, const FontStyle& style,
                       f32* rgba, i32 w, i32 h) const;
    void render_shadow(const GlyphInfo& glyph, const FontStyle& style,
                       f32* rgba, i32 w, i32 h) const;

    bool sdf_enabled_ = true;
    f32 sdf_spread_ = 4.0f;
    AAMode aa_mode_ = AAMode::Grayscale;
};

// ---- TextNode: 文字效果节点 ----
class TextNode : public Node {
public:
    TextNode();

    std::string id()       const override { return "hola.text"; }
    std::string name()     const override { return "Text"; }
    std::string category() const override { return "Generator"; }
    NodePtr     copy()     const override;

    void value(const NodeValueTable& input_values,
               const NodeGlobals& globals,
               NodeValueTable& output) const override;

    // 文本内容
    void set_text(const std::string& text);
    const std::string& text() const { return text_; }

    // 样式
    FontStyle& style() { return default_style_; }
    const FontStyle& style() const { return default_style_; }

    // 富文本
    void set_rich_text(const std::vector<TextSpan>& spans);
    const std::vector<TextSpan>& spans() const { return spans_; }

    // 排版
    TextLayout& layout() { return layout_; }
    const TextLayout& layout() const { return layout_; }

    // 路径文字
    TextOnPath& text_on_path() { return path_text_; }
    bool path_text_enabled() const { return path_text_enabled_; }
    void set_path_text_enabled(bool v) { path_text_enabled_ = v; }

    // 逐字符动画
    TextAnimator& add_animator(const std::string& name = "Animator");
    void remove_animator(i32 index);
    const std::vector<TextAnimator>& animators() const { return animators_; }

    // 变换
    Transform2D& transform() { return transform_; }

    // 动画
    AnimationManager& animation() { return animation_; }

private:
    std::string text_;
    FontStyle default_style_;
    std::vector<TextSpan> spans_;
    TextLayout layout_;
    TextOnPath path_text_;
    bool path_text_enabled_ = false;
    std::vector<TextAnimator> animators_;
    Transform2D transform_;
    AnimationManager animation_;
    TextRasterizer rasterizer_;
};

} // namespace hola
