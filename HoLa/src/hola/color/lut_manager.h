// hola/color/lut_manager.h - LUT 管理系统
// 支持加载/应用/管理 1D/3D LUT 文件：
// - .cube (Resolve/Adobe 标准)
// - .3dl (Lustre/Flame)
// - .csp (Cinespace)
// - .spi1d / .spi3d (Sony Pictures Imageworks / OCIO)
// - 内置 LUT 生成（技术 LUT / 创意 LUT）
#pragma once

#include "hola/core/types.h"
#include "hola/core/buffer.h"
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

namespace hola {

// ---- LUT 类型 ----
enum class LutType : i32 {
    Lut1D,      // 1D LUT (每通道独立曲线)
    Lut3D,      // 3D LUT (完整色彩映射)
};

// ---- 1D LUT 数据 ----
struct Lut1DData {
    i32 size = 0;               // 采样点数
    std::vector<f32> r, g, b;   // 每通道的查找表
    f32 domain_min = 0.0f;      // 输入范围最小值
    f32 domain_max = 1.0f;      // 输入范围最大值

    // 查找（线性插值）
    f32 lookup_r(f32 input) const;
    f32 lookup_g(f32 input) const;
    f32 lookup_b(f32 input) const;
    void lookup_rgb(f32 in_r, f32 in_g, f32 in_b,
                    f32& out_r, f32& out_g, f32& out_b) const;
};

// ---- 3D LUT 数据 ----
struct Lut3DData {
    i32 size = 0;               // 每维采样点数 (通常 17/33/65)
    std::vector<f32> data;      // RGB 交错存储: [r,g,b, r,g,b, ...]
                                // 索引: (b * size * size + g * size + r) * 3
    f32 domain_min = 0.0f;
    f32 domain_max = 1.0f;

    // 三线性插值查找
    void lookup(f32 in_r, f32 in_g, f32 in_b,
                f32& out_r, f32& out_g, f32& out_b) const;

    // 四面体插值（更精确）
    void lookup_tetrahedral(f32 in_r, f32 in_g, f32 in_b,
                            f32& out_r, f32& out_g, f32& out_b) const;
};

// ---- LUT 文件 ----
class LutFile {
public:
    LutFile();
    ~LutFile();

    // 加载
    bool load(const std::string& path);
    bool load_cube(const std::string& path);
    bool load_3dl(const std::string& path);

    // 保存
    bool save_cube(const std::string& path) const;

    // 信息
    const std::string& file_path() const { return file_path_; }
    const std::string& title() const { return title_; }
    LutType type() const { return type_; }
    bool is_loaded() const { return loaded_; }

    // 数据访问
    const Lut1DData& lut1d() const { return lut1d_; }
    const Lut3DData& lut3d() const { return lut3d_; }

    // 应用到像素数据
    void apply(f32* rgba_data, i64 num_pixels) const;
    void apply_with_intensity(f32* rgba_data, i64 num_pixels, f32 intensity) const;

    // 生成 GPU 纹理数据
    BufferPtr create_texture_data() const;

private:
    std::string file_path_;
    std::string title_;
    LutType type_ = LutType::Lut3D;
    bool loaded_ = false;
    Lut1DData lut1d_;
    Lut3DData lut3d_;
};

using LutFilePtr = std::shared_ptr<LutFile>;

// ---- LUT 管理器 ----
class LutManager {
public:
    static LutManager& instance();

    // 加载 LUT 文件
    LutFilePtr load(const std::string& path);

    // 从缓存获取（已加载的）
    LutFilePtr get(const std::string& path) const;

    // 扫描目录中的所有 LUT 文件
    struct LutEntry {
        std::string path;
        std::string name;
        std::string category;   // 从子目录名推断
    };
    std::vector<LutEntry> scan_directory(const std::string& dir) const;

    // 内置 LUT 目录
    void add_search_path(const std::string& dir);
    const std::vector<std::string>& search_paths() const { return search_paths_; }

    // 获取所有已扫描的 LUT
    const std::vector<LutEntry>& available_luts() const { return available_; }
    void refresh();

    // 生成技术 LUT
    static LutFilePtr generate_identity_3d(i32 size = 33);
    static LutFilePtr generate_from_grade(const struct PrimaryGradeParams& grade, i32 size = 33);

    // 缓存管理
    void clear_cache();
    i32 cache_size() const { return static_cast<i32>(cache_.size()); }

private:
    LutManager() = default;

    std::unordered_map<std::string, LutFilePtr> cache_;
    std::vector<std::string> search_paths_;
    std::vector<LutEntry> available_;
};

} // namespace hola
