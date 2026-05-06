// hola/core/font_parser.cpp - 字体解析与注册表实现
#include "hola/core/font_parser.h"

#include <algorithm>
#include <mutex>

namespace hola::text {

FontRegistry& FontRegistry::instance() {
    static FontRegistry reg;
    return reg;
}

Status FontRegistry::register_font(FontInfo info) {
    if (info.family_name.empty()) {
        return Status::invalid_argument("font family_name is empty", "font_parser");
    }
    std::unique_lock lock(mutex_);
    // 检查重复：同 family + style
    for (const auto& f : fonts_) {
        if (f.family_name == info.family_name && f.style == info.style) {
            return Status(StatusCode::AlreadyExists,
                "font already registered: " + info.family_name, "font_parser");
        }
    }
    fonts_.push_back(std::move(info));
    return {};
}

std::vector<const FontInfo*> FontRegistry::find_by_family(std::string_view family) const {
    std::shared_lock lock(mutex_);
    std::vector<const FontInfo*> result;
    for (const auto& f : fonts_) {
        if (f.family_name == family) {
            result.push_back(&f);
        }
    }
    return result;
}

const FontInfo* FontRegistry::find_best_match(std::string_view family, FontStyle style) const {
    std::shared_lock lock(mutex_);
    const FontInfo* exact = nullptr;
    const FontInfo* fallback = nullptr;
    for (const auto& f : fonts_) {
        if (f.family_name != family) continue;
        if (f.style == style) {
            exact = &f;
            break;
        }
        if (!fallback) {
            fallback = &f;
        }
    }
    return exact ? exact : fallback;
}

std::vector<const FontInfo*> FontRegistry::enumerate() const {
    std::shared_lock lock(mutex_);
    std::vector<const FontInfo*> result;
    result.reserve(fonts_.size());
    for (const auto& f : fonts_) {
        result.push_back(&f);
    }
    return result;
}

i32 FontRegistry::size() const {
    std::shared_lock lock(mutex_);
    return static_cast<i32>(fonts_.size());
}

void FontRegistry::clear() {
    std::unique_lock lock(mutex_);
    fonts_.clear();
}

} // namespace hola::text
