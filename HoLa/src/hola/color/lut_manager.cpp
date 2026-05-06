// hola/color/lut_manager.cpp - LUT 管理器实现
#include "hola/color/lut_manager.h"
#include "hola/color/color_grading.h"
#include "hola/effects/effects_common.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cstring>

namespace fs = std::filesystem;

namespace hola {

// ============================================================================
// Lut1DData
// ============================================================================

f32 Lut1DData::lookup_r(f32 input) const {
    if (r.empty()) return input;
    f32 t = (input - domain_min) / (domain_max - domain_min);
    t = fx::clampf(t, 0.0f, 1.0f);
    f32 idx = t * (r.size() - 1);
    i32 i0 = static_cast<i32>(idx);
    i32 i1 = std::min(i0 + 1, static_cast<i32>(r.size()) - 1);
    f32 frac = idx - i0;
    return r[i0] + (r[i1] - r[i0]) * frac;
}

f32 Lut1DData::lookup_g(f32 input) const {
    if (g.empty()) return input;
    f32 t = (input - domain_min) / (domain_max - domain_min);
    t = fx::clampf(t, 0.0f, 1.0f);
    f32 idx = t * (g.size() - 1);
    i32 i0 = static_cast<i32>(idx);
    i32 i1 = std::min(i0 + 1, static_cast<i32>(g.size()) - 1);
    f32 frac = idx - i0;
    return g[i0] + (g[i1] - g[i0]) * frac;
}

f32 Lut1DData::lookup_b(f32 input) const {
    if (b.empty()) return input;
    f32 t = (input - domain_min) / (domain_max - domain_min);
    t = fx::clampf(t, 0.0f, 1.0f);
    f32 idx = t * (b.size() - 1);
    i32 i0 = static_cast<i32>(idx);
    i32 i1 = std::min(i0 + 1, static_cast<i32>(b.size()) - 1);
    f32 frac = idx - i0;
    return b[i0] + (b[i1] - b[i0]) * frac;
}

void Lut1DData::lookup_rgb(f32 r, f32 g, f32 b, f32& out_r, f32& out_g, f32& out_b) const {
    out_r = lookup_r(r);
    out_g = lookup_g(g);
    out_b = lookup_b(b);
}

// ============================================================================
// Lut3DData
// ============================================================================

void Lut3DData::lookup(f32 r, f32 g, f32 b, f32& out_r, f32& out_g, f32& out_b) const {
    if (data.empty() || size <= 1) { out_r = r; out_g = g; out_b = b; return; }

    // 映射到 [0, size-1]
    f32 fr = fx::clampf(r, domain_min, domain_max);
    f32 fg = fx::clampf(g, domain_min, domain_max);
    f32 fb = fx::clampf(b, domain_min, domain_max);
    f32 scale = (size - 1) / (domain_max - domain_min);
    fr = (fr - domain_min) * scale;
    fg = (fg - domain_min) * scale;
    fb = (fb - domain_min) * scale;

    i32 r0 = static_cast<i32>(fr), g0 = static_cast<i32>(fg), b0 = static_cast<i32>(fb);
    i32 r1 = std::min(r0 + 1, size - 1);
    i32 g1 = std::min(g0 + 1, size - 1);
    i32 b1 = std::min(b0 + 1, size - 1);
    r0 = std::min(r0, size - 1);
    g0 = std::min(g0, size - 1);
    b0 = std::min(b0, size - 1);
    f32 dr = fr - r0, dg = fg - g0, db = fb - b0;

    auto idx = [&](i32 ri, i32 gi, i32 bi) -> i32 {
        return (bi * size * size + gi * size + ri) * 3;
    };

    // 三线性插值
    for (i32 ch = 0; ch < 3; ++ch) {
        f32 c000 = data[idx(r0,g0,b0)+ch], c100 = data[idx(r1,g0,b0)+ch];
        f32 c010 = data[idx(r0,g1,b0)+ch], c110 = data[idx(r1,g1,b0)+ch];
        f32 c001 = data[idx(r0,g0,b1)+ch], c101 = data[idx(r1,g0,b1)+ch];
        f32 c011 = data[idx(r0,g1,b1)+ch], c111 = data[idx(r1,g1,b1)+ch];

        f32 c00 = c000 + (c100 - c000) * dr;
        f32 c10 = c010 + (c110 - c010) * dr;
        f32 c01 = c001 + (c101 - c001) * dr;
        f32 c11 = c011 + (c111 - c011) * dr;
        f32 c0 = c00 + (c10 - c00) * dg;
        f32 c1 = c01 + (c11 - c01) * dg;
        f32 val = c0 + (c1 - c0) * db;

        if (ch == 0) out_r = val;
        else if (ch == 1) out_g = val;
        else out_b = val;
    }
}

void Lut3DData::lookup_tetrahedral(f32 r, f32 g, f32 b,
                                    f32& out_r, f32& out_g, f32& out_b) const {
    if (data.empty() || size <= 1) { out_r = r; out_g = g; out_b = b; return; }

    f32 scale = (size - 1) / (domain_max - domain_min);
    f32 fr = fx::clampf((r - domain_min) * scale, 0.0f, static_cast<f32>(size - 1));
    f32 fg = fx::clampf((g - domain_min) * scale, 0.0f, static_cast<f32>(size - 1));
    f32 fb = fx::clampf((b - domain_min) * scale, 0.0f, static_cast<f32>(size - 1));

    i32 r0 = std::min(static_cast<i32>(fr), size - 2);
    i32 g0 = std::min(static_cast<i32>(fg), size - 2);
    i32 b0 = std::min(static_cast<i32>(fb), size - 2);
    f32 dr = fr - r0, dg = fg - g0, db = fb - b0;

    auto get = [&](i32 ri, i32 gi, i32 bi, i32 ch) -> f32 {
        return data[(bi * size * size + gi * size + ri) * 3 + ch];
    };

    // 四面体插值：根据 dr, dg, db 的大小关系选择四面体
    for (i32 ch = 0; ch < 3; ++ch) {
        f32 c000 = get(r0, g0, b0, ch);
        f32 c111 = get(r0+1, g0+1, b0+1, ch);
        f32 val;

        if (dr > dg) {
            if (dg > db) {
                // dr > dg > db
                f32 c100 = get(r0+1, g0, b0, ch);
                f32 c110 = get(r0+1, g0+1, b0, ch);
                val = (1-dr)*c000 + (dr-dg)*c100 + (dg-db)*c110 + db*c111;
            } else if (dr > db) {
                // dr > db > dg
                f32 c100 = get(r0+1, g0, b0, ch);
                f32 c101 = get(r0+1, g0, b0+1, ch);
                val = (1-dr)*c000 + (dr-db)*c100 + (db-dg)*c101 + dg*c111;
            } else {
                // db > dr > dg
                f32 c001 = get(r0, g0, b0+1, ch);
                f32 c101 = get(r0+1, g0, b0+1, ch);
                val = (1-db)*c000 + (db-dr)*c001 + (dr-dg)*c101 + dg*c111;
            }
        } else {
            if (db > dg) {
                // db > dg > dr
                f32 c001 = get(r0, g0, b0+1, ch);
                f32 c011 = get(r0, g0+1, b0+1, ch);
                val = (1-db)*c000 + (db-dg)*c001 + (dg-dr)*c011 + dr*c111;
            } else if (db > dr) {
                // dg > db > dr
                f32 c010 = get(r0, g0+1, b0, ch);
                f32 c011 = get(r0, g0+1, b0+1, ch);
                val = (1-dg)*c000 + (dg-db)*c010 + (db-dr)*c011 + dr*c111;
            } else {
                // dg > dr > db
                f32 c010 = get(r0, g0+1, b0, ch);
                f32 c110 = get(r0+1, g0+1, b0, ch);
                val = (1-dg)*c000 + (dg-dr)*c010 + (dr-db)*c110 + db*c111;
            }
        }

        if (ch == 0) out_r = val;
        else if (ch == 1) out_g = val;
        else out_b = val;
    }
}

// ============================================================================
// LutFile
// ============================================================================

bool LutFile::load(const std::string& path) {
    file_path = path;
    std::string ext = fs::path(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (ext == ".cube") return load_cube(path);
    if (ext == ".3dl") return load_3dl(path);
    return false;
}

bool LutFile::load_cube(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return false;

    std::string line;
    i32 lut_1d_size = 0, lut_3d_size = 0;
    f32 dmin = 0.0f, dmax = 1.0f;
    std::vector<std::array<f32, 3>> values;

    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        std::string keyword;

        if (line.find("TITLE") == 0) {
            title = line.substr(6);
            if (!title.empty() && title.front() == '"') {
                title = title.substr(1);
                if (!title.empty() && title.back() == '"') title.pop_back();
            }
        } else if (line.find("LUT_1D_SIZE") == 0) {
            iss >> keyword >> lut_1d_size;
        } else if (line.find("LUT_3D_SIZE") == 0) {
            iss >> keyword >> lut_3d_size;
        } else if (line.find("DOMAIN_MIN") == 0) {
            f32 a, b, c;
            iss >> keyword >> a >> b >> c;
            dmin = a;
        } else if (line.find("DOMAIN_MAX") == 0) {
            f32 a, b, c;
            iss >> keyword >> a >> b >> c;
            dmax = a;
        } else {
            // 数据行
            f32 r, g, b;
            std::istringstream diss(line);
            if (diss >> r >> g >> b) {
                values.push_back({r, g, b});
            }
        }
    }

    if (lut_3d_size > 0 && static_cast<i32>(values.size()) == lut_3d_size * lut_3d_size * lut_3d_size) {
        is_3d = true;
        lut3d.size = lut_3d_size;
        lut3d.domain_min = dmin;
        lut3d.domain_max = dmax;
        lut3d.data.resize(values.size() * 3);
        for (size_t i = 0; i < values.size(); ++i) {
            lut3d.data[i * 3]     = values[i][0];
            lut3d.data[i * 3 + 1] = values[i][1];
            lut3d.data[i * 3 + 2] = values[i][2];
        }
    } else if (lut_1d_size > 0 && static_cast<i32>(values.size()) == lut_1d_size) {
        is_3d = false;
        lut1d.size = lut_1d_size;
        lut1d.domain_min = dmin;
        lut1d.domain_max = dmax;
        lut1d.r.resize(lut_1d_size);
        lut1d.g.resize(lut_1d_size);
        lut1d.b.resize(lut_1d_size);
        for (i32 i = 0; i < lut_1d_size; ++i) {
            lut1d.r[i] = values[i][0];
            lut1d.g[i] = values[i][1];
            lut1d.b[i] = values[i][2];
        }
    } else {
        return false;
    }

    return true;
}

bool LutFile::load_3dl(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return false;

    std::string line;
    std::vector<std::array<i32, 3>> values;
    i32 input_max = 1023;
    bool first_line = true;

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::istringstream iss(line);

        if (first_line) {
            // 第一行：输入位深条目
            i32 val;
            std::vector<i32> entries;
            while (iss >> val) entries.push_back(val);
            if (entries.size() >= 2) {
                input_max = entries.back();
            }
            first_line = false;
            continue;
        }

        i32 r, g, b;
        if (iss >> r >> g >> b) {
            values.push_back({r, g, b});
        }
    }

    // 推断 3D LUT 大小
    i32 lut_size = static_cast<i32>(std::round(std::cbrt(values.size())));
    if (lut_size * lut_size * lut_size != static_cast<i32>(values.size())) return false;

    is_3d = true;
    lut3d.size = lut_size;
    lut3d.domain_min = 0.0f;
    lut3d.domain_max = 1.0f;
    lut3d.data.resize(values.size() * 3);

    f32 scale = 1.0f / static_cast<f32>(input_max);
    for (size_t i = 0; i < values.size(); ++i) {
        lut3d.data[i * 3]     = values[i][0] * scale;
        lut3d.data[i * 3 + 1] = values[i][1] * scale;
        lut3d.data[i * 3 + 2] = values[i][2] * scale;
    }

    return true;
}

bool LutFile::save_cube(const std::string& path) const {
    std::ofstream file(path);
    if (!file.is_open()) return false;

    file << "# Created by HoLa\n";
    if (!title.empty()) file << "TITLE \"" << title << "\"\n";

    if (is_3d) {
        file << "LUT_3D_SIZE " << lut3d.size << "\n";
        file << "DOMAIN_MIN " << lut3d.domain_min << " " << lut3d.domain_min << " " << lut3d.domain_min << "\n";
        file << "DOMAIN_MAX " << lut3d.domain_max << " " << lut3d.domain_max << " " << lut3d.domain_max << "\n";
        for (i32 i = 0; i < static_cast<i32>(lut3d.data.size()) / 3; ++i) {
            file << lut3d.data[i*3] << " " << lut3d.data[i*3+1] << " " << lut3d.data[i*3+2] << "\n";
        }
    } else {
        file << "LUT_1D_SIZE " << lut1d.size << "\n";
        file << "DOMAIN_MIN " << lut1d.domain_min << " " << lut1d.domain_min << " " << lut1d.domain_min << "\n";
        file << "DOMAIN_MAX " << lut1d.domain_max << " " << lut1d.domain_max << " " << lut1d.domain_max << "\n";
        for (i32 i = 0; i < lut1d.size; ++i) {
            file << lut1d.r[i] << " " << lut1d.g[i] << " " << lut1d.b[i] << "\n";
        }
    }

    return true;
}

void LutFile::apply(f32* rgba_data, i32 width, i32 height) const {
    i64 count = static_cast<i64>(width) * height;
    for (i64 i = 0; i < count; ++i) {
        f32& r = rgba_data[i * 4];
        f32& g = rgba_data[i * 4 + 1];
        f32& b = rgba_data[i * 4 + 2];
        f32 or_, og, ob;
        if (is_3d) lut3d.lookup_tetrahedral(r, g, b, or_, og, ob);
        else lut1d.lookup_rgb(r, g, b, or_, og, ob);
        r = or_; g = og; b = ob;
    }
}

void LutFile::apply_with_intensity(f32* rgba_data, i32 width, i32 height, f32 intensity) const {
    if (intensity >= 1.0f) { apply(rgba_data, width, height); return; }
    if (intensity <= 0.0f) return;

    i64 count = static_cast<i64>(width) * height;
    for (i64 i = 0; i < count; ++i) {
        f32& r = rgba_data[i * 4];
        f32& g = rgba_data[i * 4 + 1];
        f32& b = rgba_data[i * 4 + 2];
        f32 or_, og, ob;
        if (is_3d) lut3d.lookup_tetrahedral(r, g, b, or_, og, ob);
        else lut1d.lookup_rgb(r, g, b, or_, og, ob);
        r = fx::lerpf(r, or_, intensity);
        g = fx::lerpf(g, og, intensity);
        b = fx::lerpf(b, ob, intensity);
    }
}

BufferPtr LutFile::create_texture_data() const {
    if (!is_3d) return nullptr;
    i64 total = static_cast<i64>(lut3d.size) * lut3d.size * lut3d.size * 4;
    auto buf = Buffer::create(total * sizeof(f32));
    f32* dst = static_cast<f32*>(buf->data());
    i32 s = lut3d.size;
    for (i32 b = 0; b < s; ++b) {
        for (i32 g = 0; g < s; ++g) {
            for (i32 r = 0; r < s; ++r) {
                i32 src_idx = (b * s * s + g * s + r) * 3;
                i32 dst_idx = (b * s * s + g * s + r) * 4;
                dst[dst_idx]     = lut3d.data[src_idx];
                dst[dst_idx + 1] = lut3d.data[src_idx + 1];
                dst[dst_idx + 2] = lut3d.data[src_idx + 2];
                dst[dst_idx + 3] = 1.0f;
            }
        }
    }
    return buf;
}

// ============================================================================
// LutManager
// ============================================================================

LutManager& LutManager::instance() {
    static LutManager mgr;
    return mgr;
}

std::shared_ptr<LutFile> LutManager::load(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = cache_.find(path);
    if (it != cache_.end()) return it->second;

    auto lut = std::make_shared<LutFile>();
    if (!lut->load(path)) return nullptr;
    cache_[path] = lut;
    return lut;
}

std::shared_ptr<LutFile> LutManager::get(const std::string& path) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = cache_.find(path);
    return it != cache_.end() ? it->second : nullptr;
}

void LutManager::scan_directory(const std::string& dir) {
    if (!fs::exists(dir) || !fs::is_directory(dir)) return;

    for (auto& entry : fs::recursive_directory_iterator(dir)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext == ".cube" || ext == ".3dl" || ext == ".csp") {
            LutInfo info;
            info.name = entry.path().stem().string();
            info.path = entry.path().string();
            info.category = entry.path().parent_path().filename().string();
            available_.push_back(info);
        }
    }
}

void LutManager::add_search_path(const std::string& dir) {
    search_paths_.push_back(dir);
}

void LutManager::refresh() {
    available_.clear();
    for (auto& path : search_paths_) {
        scan_directory(path);
    }
}

std::shared_ptr<LutFile> LutManager::generate_identity_3d(i32 size) {
    auto lut = std::make_shared<LutFile>();
    lut->is_3d = true;
    lut->title = "Identity";
    lut->lut3d.size = size;
    lut->lut3d.domain_min = 0.0f;
    lut->lut3d.domain_max = 1.0f;
    lut->lut3d.data.resize(size * size * size * 3);

    for (i32 b = 0; b < size; ++b) {
        for (i32 g = 0; g < size; ++g) {
            for (i32 r = 0; r < size; ++r) {
                i32 idx = (b * size * size + g * size + r) * 3;
                lut->lut3d.data[idx]     = static_cast<f32>(r) / (size - 1);
                lut->lut3d.data[idx + 1] = static_cast<f32>(g) / (size - 1);
                lut->lut3d.data[idx + 2] = static_cast<f32>(b) / (size - 1);
            }
        }
    }
    return lut;
}

std::shared_ptr<LutFile> LutManager::generate_from_grade(const PrimaryGradeParams& params,
                                                          i32 size) {
    auto lut = generate_identity_3d(size);
    lut->title = "Grade LUT";

    // 对每个格点应用调色参数
    for (i32 b = 0; b < size; ++b) {
        for (i32 g = 0; g < size; ++g) {
            for (i32 r = 0; r < size; ++r) {
                i32 idx = (b * size * size + g * size + r) * 3;
                f32& rv = lut->lut3d.data[idx];
                f32& gv = lut->lut3d.data[idx + 1];
                f32& bv = lut->lut3d.data[idx + 2];

                auto grade = [](f32 v, f32 lift, f32 gamma, f32 gain, f32 offset) -> f32 {
                    v = gain * (offset + v);
                    v = v - lift * (1.0f - v);
                    if (v > 0.0f && std::abs(gamma - 1.0f) > 1e-5f)
                        v = std::pow(v, 1.0f / std::max(gamma, 0.001f));
                    return fx::clampf(v, 0.0f, 1.0f);
                };

                rv = grade(rv, params.lift.red, params.gamma.red, params.gain.red, params.offset.red);
                gv = grade(gv, params.lift.green, params.gamma.green, params.gain.green, params.offset.green);
                bv = grade(bv, params.lift.blue, params.gamma.blue, params.gain.blue, params.offset.blue);

                // 饱和度
                if (std::abs(params.saturation - 1.0f) > 1e-5f) {
                    f32 luma = fx::luminance(rv, gv, bv);
                    rv = fx::clampf(luma + (rv - luma) * params.saturation, 0.0f, 1.0f);
                    gv = fx::clampf(luma + (gv - luma) * params.saturation, 0.0f, 1.0f);
                    bv = fx::clampf(luma + (bv - luma) * params.saturation, 0.0f, 1.0f);
                }
            }
        }
    }
    return lut;
}

void LutManager::clear_cache() {
    std::lock_guard<std::mutex> lock(mutex_);
    cache_.clear();
}

} // namespace hola
