// hola/vis/text_renderer.h - 内置位图文本渲染器
// HaLa 方向12 专题01：二维科学绘图
// 不依赖任何外部字体库，内置 8x13 等宽位图字体
#pragma once

#include "hola/vis/vis_types.h"
#include "hola/vis/color.h"
#include <string>
#include <string_view>
#include <vector>

namespace hola::vis {

class FrameBuffer; // 前向声明

// ---- 字形数据 ----
struct GlyphBitmap {
    u8  data[13];   // 8x13 位图，每行 1 字节，MSB 在左
    i32 advance = 8; // 字符宽度
};

// ---- 文本度量 ----
struct TextMetrics {
    f64 width  = 0.0;
    f64 height = 0.0;
    f64 ascent = 0.0;
    f64 descent = 0.0;
};

// ---- 内置位图文本渲染器 ----
class TextRenderer {
public:
    TextRenderer();

    // 渲染文本到帧缓冲区
    void draw_text(FrameBuffer& fb, f64 x, f64 y,
                   std::string_view text, VisColor color,
                   f64 font_size = 12.0,
                   TextHAlign h_align = TextHAlign::Left,
                   TextVAlign v_align = TextVAlign::Baseline) const;

    // 渲染旋转文本
    void draw_text_rotated(FrameBuffer& fb, f64 x, f64 y,
                           std::string_view text, VisColor color,
                           f64 font_size, f64 angle_deg) const;

    // 测量文本尺寸
    TextMetrics measure(std::string_view text, f64 font_size = 12.0) const;

    // 基础字体参数
    static constexpr i32 BASE_WIDTH  = 8;
    static constexpr i32 BASE_HEIGHT = 13;
    static constexpr i32 BASE_ASCENT = 10;

private:
    // 获取字符的字形
    const GlyphBitmap& get_glyph(char ch) const;

    // 渲染单个字形（缩放）
    void render_glyph(FrameBuffer& fb, const GlyphBitmap& glyph,
                      f64 x, f64 y, f64 scale, VisColor color) const;

    // 内置字体数据（ASCII 32-126）
    std::vector<GlyphBitmap> glyphs_;

    // 初始化字体数据
    void init_font();
};

} // namespace hola::vis
