// hola/core/font_parser.h - 字体解析与注册表
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <shared_mutex>
#include <string>
#include <string_view>
#include <vector>

namespace hola::text {

// ============================================================================
// FontStyle — 字体风格
// ============================================================================

enum class FontStyle : i32 {
    Regular    = 0,
    Bold       = 1,
    Italic     = 2,
    BoldItalic = 3,
};

// ============================================================================
// FontMetrics — 字体度量
// ============================================================================

struct FontMetrics {
    f32 ascent       = 0.0f;
    f32 descent      = 0.0f;
    f32 line_gap     = 0.0f;
    f32 units_per_em = 0.0f;
    f32 cap_height   = 0.0f;
    f32 x_height     = 0.0f;
};

// ============================================================================
// FontInfo — 字体信息
// ============================================================================

struct FontInfo {
    std::string family_name;
    std::string style_name;
    FontStyle   style       = FontStyle::Regular;
    FontMetrics metrics;
    i32         glyph_count = 0;
    bool        is_variable = false;
};

// ============================================================================
// FontRegistry — 字体注册表（单例，shared_mutex 线程安全）
// ============================================================================

class FontRegistry {
public:
    static FontRegistry& instance();

    Status register_font(FontInfo info);
    std::vector<const FontInfo*> find_by_family(std::string_view family) const;
    const FontInfo* find_best_match(std::string_view family, FontStyle style) const;
    std::vector<const FontInfo*> enumerate() const;
    i32 size() const;
    void clear();

    // 禁止拷贝/移动
    FontRegistry(const FontRegistry&) = delete;
    FontRegistry& operator=(const FontRegistry&) = delete;

private:
    FontRegistry() = default;

    mutable std::shared_mutex mutex_;
    std::vector<FontInfo> fonts_;
};

} // namespace hola::text
