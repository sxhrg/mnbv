// hola/core/text_style.h - 文本样式与样式栈 (header-only)
#pragma once

#include "hola/core/types.h"
#include "hola/core/font_parser.h"

#include <string>
#include <vector>

namespace hola::text {

// ============================================================================
// TextAlign — 文本对齐
// ============================================================================

enum class TextAlign : i32 {
    Left    = 0,
    Center  = 1,
    Right   = 2,
    Justify = 3,
};

// ============================================================================
// TextDirection — 文本方向
// ============================================================================

enum class TextDirection : i32 {
    LTR  = 0,
    RTL  = 1,
    Auto = 2,
};

// ============================================================================
// TextDecoration — 文本装饰
// ============================================================================

enum class TextDecoration : i32 {
    None          = 0,
    Underline     = 1,
    Strikethrough = 2,
    Overline      = 3,
};

// ============================================================================
// TextStyle — 文本样式
// ============================================================================

struct TextStyle {
    std::string    font_family;
    f32            font_size       = 12.0f;
    FontStyle      font_style      = FontStyle::Regular;
    u32            color_rgba      = 0x000000FF;
    TextAlign      align           = TextAlign::Left;
    TextDirection  direction       = TextDirection::LTR;
    TextDecoration decoration      = TextDecoration::None;
    f32            line_height     = 1.2f;
    f32            letter_spacing  = 0.0f;
    f32            word_spacing    = 0.0f;
};

// ============================================================================
// StyleStack — 样式栈（后压入覆盖）
// ============================================================================

class StyleStack {
public:
    void push(TextStyle style) {
        stack_.push_back(std::move(style));
    }

    void pop() {
        if (!stack_.empty()) {
            stack_.pop_back();
        }
    }

    // 解析：后压入的非默认字段覆盖先前的
    TextStyle resolve() const {
        TextStyle result;
        for (const auto& s : stack_) {
            if (!s.font_family.empty())                    result.font_family    = s.font_family;
            if (s.font_size       != 12.0f)                result.font_size      = s.font_size;
            if (s.font_style      != FontStyle::Regular)   result.font_style     = s.font_style;
            if (s.color_rgba      != 0x000000FF)           result.color_rgba     = s.color_rgba;
            if (s.align           != TextAlign::Left)      result.align          = s.align;
            if (s.direction       != TextDirection::LTR)   result.direction      = s.direction;
            if (s.decoration      != TextDecoration::None) result.decoration     = s.decoration;
            if (s.line_height     != 1.2f)                 result.line_height    = s.line_height;
            if (s.letter_spacing  != 0.0f)                 result.letter_spacing = s.letter_spacing;
            if (s.word_spacing    != 0.0f)                 result.word_spacing   = s.word_spacing;
        }
        return result;
    }

    i32 depth() const {
        return static_cast<i32>(stack_.size());
    }

    void clear() {
        stack_.clear();
    }

private:
    std::vector<TextStyle> stack_;
};

} // namespace hola::text
