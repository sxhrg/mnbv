// hola/colorscience/lut.cpp - 1D and 3D LUT implementations
#include "hola/colorscience/lut.h"
#include "hola/algo/math_utils.h"
#include <array>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>

namespace hola::color {

// ============================================================
// Lut1D
// ============================================================

Result<Lut1D> Lut1D::create(i32 size) {
    if (size < 2 || size > 65536)
        return Status::invalid_argument("Lut1D size must be in [2, 65536]");
    Lut1D lut;
    lut.size_ = size;
    lut.data_.resize(static_cast<size_t>(size) * 3, 0.0f);
    lut.set_identity();
    return lut;
}

f32* Lut1D::channel(i32 ch) {
    return data_.data() + static_cast<size_t>(ch) * size_;
}

const f32* Lut1D::channel(i32 ch) const {
    return data_.data() + static_cast<size_t>(ch) * size_;
}

f32 Lut1D::apply(f32 value, i32 ch) const {
    const f32* lut = channel(ch);
    f32 pos = algo::clamp(value, 0.0f, 1.0f) * static_cast<f32>(size_ - 1);
    i32 lo = static_cast<i32>(pos);
    i32 hi = std::min(lo + 1, size_ - 1);
    f32 frac = pos - static_cast<f32>(lo);
    return lut[lo] + (lut[hi] - lut[lo]) * frac;
}

void Lut1D::apply_rgb(f32& r, f32& g, f32& b) const {
    r = apply(r, 0);
    g = apply(g, 1);
    b = apply(b, 2);
}

void Lut1D::apply_buffer(f32* data, i32 pixel_count, i32 channels) const {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        data[off]     = apply(data[off], 0);
        data[off + 1] = apply(data[off + 1], 1);
        data[off + 2] = apply(data[off + 2], 2);
    }
}

void Lut1D::set_identity() {
    for (i32 ch = 0; ch < 3; ++ch) {
        f32* lut = channel(ch);
        for (i32 i = 0; i < size_; ++i)
            lut[i] = static_cast<f32>(i) / static_cast<f32>(size_ - 1);
    }
}

// ============================================================
// Lut3D
// ============================================================

Result<Lut3D> Lut3D::create(i32 size) {
    if (size < 2 || size > 256)
        return Status::invalid_argument("Lut3D size must be in [2, 256]");
    Lut3D lut;
    lut.size_ = size;
    lut.data_.resize(static_cast<size_t>(size) * size * size * 3, 0.0f);
    lut.set_identity();
    return lut;
}

void Lut3D::set(i32 r, i32 g, i32 b, f32 out_r, f32 out_g, f32 out_b) {
    i32 idx = index(r, g, b);
    data_[idx]     = out_r;
    data_[idx + 1] = out_g;
    data_[idx + 2] = out_b;
}

void Lut3D::get(i32 r, i32 g, i32 b, f32& out_r, f32& out_g, f32& out_b) const {
    i32 idx = index(r, g, b);
    out_r = data_[idx];
    out_g = data_[idx + 1];
    out_b = data_[idx + 2];
}

void Lut3D::apply_rgb(f32& r, f32& g, f32& b) const {
    f32 scale = static_cast<f32>(size_ - 1);
    f32 rc = algo::clamp(r, 0.0f, 1.0f) * scale;
    f32 gc = algo::clamp(g, 0.0f, 1.0f) * scale;
    f32 bc = algo::clamp(b, 0.0f, 1.0f) * scale;

    i32 r0 = std::min(static_cast<i32>(rc), size_ - 2);
    i32 g0 = std::min(static_cast<i32>(gc), size_ - 2);
    i32 b0 = std::min(static_cast<i32>(bc), size_ - 2);
    i32 r1 = r0 + 1;
    i32 g1 = g0 + 1;
    i32 b1 = b0 + 1;

    f32 fr = rc - static_cast<f32>(r0);
    f32 fg = gc - static_cast<f32>(g0);
    f32 fb = bc - static_cast<f32>(b0);

    // Trilinear interpolation: 8 corners
    auto sample = [&](i32 ri, i32 gi, i32 bi, f32& or_, f32& og, f32& ob) {
        i32 idx = index(ri, gi, bi);
        or_ = data_[idx];
        og  = data_[idx + 1];
        ob  = data_[idx + 2];
    };

    f32 c000r, c000g, c000b; sample(r0, g0, b0, c000r, c000g, c000b);
    f32 c001r, c001g, c001b; sample(r0, g0, b1, c001r, c001g, c001b);
    f32 c010r, c010g, c010b; sample(r0, g1, b0, c010r, c010g, c010b);
    f32 c011r, c011g, c011b; sample(r0, g1, b1, c011r, c011g, c011b);
    f32 c100r, c100g, c100b; sample(r1, g0, b0, c100r, c100g, c100b);
    f32 c101r, c101g, c101b; sample(r1, g0, b1, c101r, c101g, c101b);
    f32 c110r, c110g, c110b; sample(r1, g1, b0, c110r, c110g, c110b);
    f32 c111r, c111g, c111b; sample(r1, g1, b1, c111r, c111g, c111b);

    auto lerp = [](f32 a, f32 b, f32 t) { return a + (b - a) * t; };

    // Interpolate along R
    f32 c00r = lerp(c000r, c100r, fr), c00g = lerp(c000g, c100g, fr), c00b = lerp(c000b, c100b, fr);
    f32 c01r = lerp(c001r, c101r, fr), c01g = lerp(c001g, c101g, fr), c01b = lerp(c001b, c101b, fr);
    f32 c10r = lerp(c010r, c110r, fr), c10g = lerp(c010g, c110g, fr), c10b = lerp(c010b, c110b, fr);
    f32 c11r = lerp(c011r, c111r, fr), c11g = lerp(c011g, c111g, fr), c11b = lerp(c011b, c111b, fr);

    // Interpolate along G
    f32 c0r = lerp(c00r, c10r, fg), c0g = lerp(c00g, c10g, fg), c0b = lerp(c00b, c10b, fg);
    f32 c1r = lerp(c01r, c11r, fg), c1g = lerp(c01g, c11g, fg), c1b = lerp(c01b, c11b, fg);

    // Interpolate along B
    r = lerp(c0r, c1r, fb);
    g = lerp(c0g, c1g, fb);
    b = lerp(c0b, c1b, fb);
}

void Lut3D::apply_buffer(f32* data, i32 pixel_count, i32 channels) const {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        apply_rgb(data[off], data[off + 1], data[off + 2]);
    }
}

void Lut3D::set_identity() {
    f32 scale = 1.0f / static_cast<f32>(size_ - 1);
    for (i32 ri = 0; ri < size_; ++ri) {
        for (i32 gi = 0; gi < size_; ++gi) {
            for (i32 bi = 0; bi < size_; ++bi) {
                set(ri, gi, bi,
                    static_cast<f32>(ri) * scale,
                    static_cast<f32>(gi) * scale,
                    static_cast<f32>(bi) * scale);
            }
        }
    }
}

Result<Lut3D> Lut3D::load_cube(std::string_view path) {
    std::ifstream file{std::string(path)};
    if (!file.is_open())
        return Status::io_error("Failed to open .cube file: " + std::string(path));

    i32 size = 0;
    f32 domain_min[3] = {0.0f, 0.0f, 0.0f};
    f32 domain_max[3] = {1.0f, 1.0f, 1.0f};

    std::string line;
    std::vector<std::array<f32, 3>> values;

    while (std::getline(file, line)) {
        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') continue;

        // Remove trailing \r
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        std::istringstream iss(line);
        std::string token;
        iss >> token;

        if (token == "TITLE") {
            continue;
        } else if (token == "LUT_3D_SIZE") {
            iss >> size;
        } else if (token == "DOMAIN_MIN") {
            iss >> domain_min[0] >> domain_min[1] >> domain_min[2];
        } else if (token == "DOMAIN_MAX") {
            iss >> domain_max[0] >> domain_max[1] >> domain_max[2];
        } else {
            // Try to parse as data line
            f32 r, g, b;
            std::istringstream data_iss(line);
            if (data_iss >> r >> g >> b) {
                values.push_back({r, g, b});
            }
        }
    }

    if (size < 2)
        return Status::parse_error("Invalid or missing LUT_3D_SIZE in .cube file");

    i32 expected = size * size * size;
    if (static_cast<i32>(values.size()) != expected)
        return Status::parse_error("Expected " + std::to_string(expected) +
                                   " entries, got " + std::to_string(values.size()));

    auto result = create(size);
    if (!result) return result.error();
    Lut3D lut = std::move(result.value());

    // .cube format: B varies fastest, then G, then R
    i32 idx = 0;
    for (i32 ri = 0; ri < size; ++ri) {
        for (i32 gi = 0; gi < size; ++gi) {
            for (i32 bi = 0; bi < size; ++bi) {
                auto& v = values[idx++];
                lut.set(ri, gi, bi, v[0], v[1], v[2]);
            }
        }
    }

    return lut;
}

Result<void> Lut3D::save_cube(std::string_view path) const {
    std::ofstream file{std::string(path)};
    if (!file.is_open())
        return Status::io_error("Failed to open file for writing: " + std::string(path));

    file << "# Created by HoLa Color Science\n";
    file << "TITLE \"HoLa LUT\"\n";
    file << "LUT_3D_SIZE " << size_ << "\n";
    file << "DOMAIN_MIN 0.0 0.0 0.0\n";
    file << "DOMAIN_MAX 1.0 1.0 1.0\n";
    file << "\n";

    // .cube format: R varies slowest, B varies fastest
    for (i32 ri = 0; ri < size_; ++ri) {
        for (i32 gi = 0; gi < size_; ++gi) {
            for (i32 bi = 0; bi < size_; ++bi) {
                f32 r, g, b;
                get(ri, gi, bi, r, g, b);
                file << r << " " << g << " " << b << "\n";
            }
        }
    }

    if (!file.good())
        return Status::io_error("Error writing .cube file");

    return {};
}

} // namespace hola::color
