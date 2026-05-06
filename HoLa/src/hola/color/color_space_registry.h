// hola/color/color_space_registry.h - 色彩空间注册表
// 家族10 色彩科学库 - 组件A
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <mutex>

namespace hola::color {

// CIE xy 色域原色坐标
struct CsPrimaries {
    f64 rx, ry;  // red
    f64 gx, gy;  // green
    f64 bx, by;  // blue
    f64 wx, wy;  // white point
};

// 预定义原色常量
inline constexpr CsPrimaries primaries_srgb = {
    0.64, 0.33,  0.30, 0.60,  0.15, 0.06,  0.3127, 0.3290
};

inline constexpr CsPrimaries primaries_rec2020 = {
    0.708, 0.292,  0.170, 0.797,  0.131, 0.046,  0.3127, 0.3290
};

inline constexpr CsPrimaries primaries_dci_p3 = {
    0.680, 0.320,  0.265, 0.690,  0.150, 0.060,  0.3140, 0.3510
};

inline constexpr CsPrimaries primaries_aces = {
    0.7347, 0.2653,  0.0000, 1.0000,  0.0001, -0.0770,  0.32168, 0.33767
};

// ACEScg uses AP1 primaries
inline constexpr CsPrimaries primaries_acescg = {
    0.713, 0.293,  0.165, 0.830,  0.128, 0.044,  0.32168, 0.33767
};

// 色彩空间信息
struct ColorSpaceInfo {
    std::string       name;
    ColorSpace        id;
    CsPrimaries       primaries;
    TransferFunction  transfer;
    bool              is_linear;
    bool              is_scene_referred;
};

// 色彩空间注册表（单例）
class ColorSpaceRegistry {
public:
    static ColorSpaceRegistry& instance();

    Status register_space(ColorSpaceInfo info);
    const ColorSpaceInfo* find(ColorSpace id) const;
    const ColorSpaceInfo* find_by_name(std::string_view name) const;
    std::vector<const ColorSpaceInfo*> enumerate() const;
    size_t size() const;
    void clear();

private:
    ColorSpaceRegistry();
    ~ColorSpaceRegistry() = default;
    ColorSpaceRegistry(const ColorSpaceRegistry&) = delete;
    ColorSpaceRegistry& operator=(const ColorSpaceRegistry&) = delete;

    void register_builtins();

    mutable std::mutex mutex_;
    std::vector<ColorSpaceInfo> spaces_;
    std::unordered_map<i32, size_t> id_index_;
    std::unordered_map<std::string, size_t> name_index_;
};

} // namespace hola::color
