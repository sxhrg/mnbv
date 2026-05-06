#include "hola/colorscience/pipeline_bridge.h"

#include "hola/colorscience/convert.h"
#include "hola/colorscience/gamut.h"
#include "hola/colorscience/transfer.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <string_view>
#include <utility>

namespace hola {
namespace {

constexpr char kPipelineBridgeDomain[] = "colorscience_pipeline_bridge";

constexpr f64 kD65X = 0.95047;
constexpr f64 kD65Y = 1.0;
constexpr f64 kD65Z = 1.08883;
constexpr f64 kLabEpsilon = 216.0 / 24389.0;
constexpr f64 kLabKappa = 24389.0 / 27.0;
constexpr f64 kColorEpsilon = 1e-12;

struct CubeFileData {
    i32 lut1d_size = 0;
    i32 lut3d_size = 0;
    std::array<f64, 3> domain_min = {0.0, 0.0, 0.0};
    std::array<f64, 3> domain_max = {1.0, 1.0, 1.0};
    std::vector<std::array<f64, 3>> values;

    bool has_lut1d() const {
        return lut1d_size >= 2;
    }

    bool has_lut3d() const {
        return lut3d_size >= 2;
    }

    i32 lut1d_value_count() const {
        return has_lut1d() ? lut1d_size : 0;
    }

    i32 lut3d_value_count() const {
        return has_lut3d() ? lut3d_size * lut3d_size * lut3d_size : 0;
    }
};

f64 clamp01(f64 value) {
    return std::clamp(value, 0.0, 1.0);
}

f64 signed_pow(f64 value, f64 exponent) {
    if (value >= 0.0) {
        return std::pow(value, exponent);
    }
    return -std::pow(-value, exponent);
}

std::string trim_copy(std::string_view text) {
    size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start])) != 0) {
        ++start;
    }

    size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }

    return std::string(text.substr(start, end - start));
}

f64 collapse_domain_min(const std::array<f64, 3>& values) {
    return std::min({values[0], values[1], values[2]});
}

f64 collapse_domain_max(const std::array<f64, 3>& values) {
    return std::max({values[0], values[1], values[2]});
}

ColorRGB from_native_triplet(f32 r, f32 g, f32 b) {
    return {
        static_cast<f64>(r),
        static_cast<f64>(g),
        static_cast<f64>(b),
    };
}

std::array<f32, 3> to_native_triplet(const ColorRGB& color) {
    return {
        static_cast<f32>(color.r),
        static_cast<f32>(color.g),
        static_cast<f32>(color.b),
    };
}

ColorRGB lerp_color(const ColorRGB& a, const ColorRGB& b, f64 t) {
    return a * (1.0 - t) + b * t;
}

ColorRGB apply_matrix_offset(const Mat3x3& matrix, const ColorRGB& input, const ColorRGB& offset) {
    return matrix.transform(input) + offset;
}

f64 lab_f(f64 t) {
    if (t > kLabEpsilon) {
        return std::cbrt(t);
    }
    return (kLabKappa * t + 16.0) / 116.0;
}

f64 lab_f_inv(f64 t) {
    const f64 t3 = t * t * t;
    if (t3 > kLabEpsilon) {
        return t3;
    }
    return (116.0 * t - 16.0) / kLabKappa;
}

ColorRGB sample_lut3d_point(const color::Lut3D& lut, i32 r, i32 g, i32 b) {
    f32 out_r = 0.0f;
    f32 out_g = 0.0f;
    f32 out_b = 0.0f;
    lut.get(r, g, b, out_r, out_g, out_b);
    return from_native_triplet(out_r, out_g, out_b);
}

f64 normalize_domain_value(f64 value, f64 domain_min, f64 domain_max) {
    if (std::abs(domain_max - domain_min) <= kColorEpsilon) {
        return value;
    }
    return (value - domain_min) / (domain_max - domain_min);
}

Result<CubeFileData> parse_cube_file(std::string_view path) {
    std::ifstream file{std::string(path)};
    if (!file.is_open()) {
        return Status::io_error(
            "Failed to open LUT file: " + std::string(path),
            kPipelineBridgeDomain);
    }

    CubeFileData cube;
    std::string line;
    while (std::getline(file, line)) {
        const size_t comment = line.find('#');
        if (comment != std::string::npos) {
            line.erase(comment);
        }

        const std::string trimmed = trim_copy(line);
        if (trimmed.empty()) {
            continue;
        }

        std::istringstream stream(trimmed);
        std::string token;
        stream >> token;

        if (token == "TITLE") {
            continue;
        }

        if (token == "DOMAIN_MIN") {
            if (!(stream >> cube.domain_min[0] >> cube.domain_min[1] >> cube.domain_min[2])) {
                return Status::parse_error("Malformed DOMAIN_MIN entry", kPipelineBridgeDomain);
            }
            continue;
        }

        if (token == "DOMAIN_MAX") {
            if (!(stream >> cube.domain_max[0] >> cube.domain_max[1] >> cube.domain_max[2])) {
                return Status::parse_error("Malformed DOMAIN_MAX entry", kPipelineBridgeDomain);
            }
            continue;
        }

        if (token == "LUT_1D_SIZE") {
            if (!(stream >> cube.lut1d_size) || cube.lut1d_size < 2) {
                return Status::parse_error("Invalid LUT_1D_SIZE entry", kPipelineBridgeDomain);
            }
            continue;
        }

        if (token == "LUT_3D_SIZE") {
            if (!(stream >> cube.lut3d_size) || cube.lut3d_size < 2) {
                return Status::parse_error("Invalid LUT_3D_SIZE entry", kPipelineBridgeDomain);
            }
            continue;
        }

        std::istringstream values_stream(trimmed);
        f64 first = 0.0;
        f64 second = 0.0;
        f64 third = 0.0;
        if (!(values_stream >> first)) {
            return Status::parse_error("Malformed LUT entry", kPipelineBridgeDomain);
        }

        if (!(values_stream >> second)) {
            second = first;
            third = first;
        } else if (!(values_stream >> third)) {
            return Status::parse_error("Malformed LUT entry", kPipelineBridgeDomain);
        }

        cube.values.push_back({first, second, third});
    }

    if (!cube.has_lut1d() && !cube.has_lut3d()) {
        return Status::parse_error("Missing LUT size declaration", kPipelineBridgeDomain);
    }

    const i32 expected_count = cube.lut1d_value_count() + cube.lut3d_value_count();
    if (static_cast<i32>(cube.values.size()) != expected_count) {
        return Status::parse_error("Unexpected LUT entry count", kPipelineBridgeDomain);
    }

    if (collapse_domain_max(cube.domain_max) <= collapse_domain_min(cube.domain_min)) {
        return Status::parse_error("Invalid LUT domain range", kPipelineBridgeDomain);
    }

    return cube;
}

TransferFunction transfer_for_space_internal(ColorSpace cs) {
    switch (cs) {
        case ColorSpace::sRGB:
            return TransferFunction::sRGB;
        case ColorSpace::Rec709:
        case ColorSpace::Rec2020:
            return TransferFunction::Gamma22;
        case ColorSpace::DCI_P3:
            return TransferFunction::Gamma26;
        case ColorSpace::Log_C:
        case ColorSpace::S_Log3:
        case ColorSpace::V_Log:
            return TransferFunction::Log;
        case ColorSpace::Linear:
        case ColorSpace::ACEScg:
        case ColorSpace::ACES2065_1:
        case ColorSpace::None:
        case ColorSpace::Custom:
        case ColorSpace::Count:
        default:
            return TransferFunction::Linear;
    }
}

ColorSpace gamut_for_space_internal(ColorSpace cs) {
    switch (cs) {
        case ColorSpace::Linear:
        case ColorSpace::sRGB:
        case ColorSpace::Rec709:
        case ColorSpace::Rec2020:
        case ColorSpace::ACEScg:
        case ColorSpace::ACES2065_1:
        case ColorSpace::DCI_P3:
            return cs;
        case ColorSpace::Log_C:
        case ColorSpace::S_Log3:
            return ColorSpace::ACEScg;
        case ColorSpace::V_Log:
            return ColorSpace::Rec2020;
        case ColorSpace::None:
        case ColorSpace::Custom:
        case ColorSpace::Count:
        default:
            return ColorSpace::sRGB;
    }
}

ColorRGB encode_transfer(const ColorRGB& color, TransferFunction tf) {
    return {
        ColorSpaceConverter::apply_inverse_eotf(color.r, tf),
        ColorSpaceConverter::apply_inverse_eotf(color.g, tf),
        ColorSpaceConverter::apply_inverse_eotf(color.b, tf),
    };
}

} // namespace

ColorRGB ColorRGB::operator+(const ColorRGB& other) const {
    return {r + other.r, g + other.g, b + other.b};
}

ColorRGB ColorRGB::operator-(const ColorRGB& other) const {
    return {r - other.r, g - other.g, b - other.b};
}

ColorRGB ColorRGB::operator*(f64 scalar) const {
    return {r * scalar, g * scalar, b * scalar};
}

ColorRGB ColorRGB::clamp01() const {
    return {::hola::clamp01(r), ::hola::clamp01(g), ::hola::clamp01(b)};
}

ColorRGB Mat3x3::transform(const ColorRGB& color) const {
    return {
        at(0, 0) * color.r + at(0, 1) * color.g + at(0, 2) * color.b,
        at(1, 0) * color.r + at(1, 1) * color.g + at(1, 2) * color.b,
        at(2, 0) * color.r + at(2, 1) * color.g + at(2, 2) * color.b,
    };
}

Mat3x3 Mat3x3::operator*(const Mat3x3& other) const {
    Mat3x3 result;
    for (i32 row = 0; row < 3; ++row) {
        for (i32 col = 0; col < 3; ++col) {
            f64 value = 0.0;
            for (i32 k = 0; k < 3; ++k) {
                value += at(row, k) * other.at(k, col);
            }
            result.at(row, col) = value;
        }
    }
    return result;
}

Mat3x3 Mat3x3::identity() {
    return {};
}

ColorRGB ColorSpaceConverter::convert(const ColorRGB& color, ColorSpace from, ColorSpace to) const {
    if (from == to) {
        return color;
    }

    const ColorRGB linear = linearize(color, transfer_for_space(from));
    ColorRGB transformed = linear;

    const ColorSpace source_gamut = gamut_space(from);
    const ColorSpace target_gamut = gamut_space(to);
    if (source_gamut != target_gamut) {
        const std::array<f32, 3> src = to_native_triplet(linear);
        std::array<f32, 3> dst = {0.0f, 0.0f, 0.0f};
        color::convert_rgb(src.data(), dst.data(), 1, source_gamut, target_gamut);
        transformed = from_native_triplet(dst[0], dst[1], dst[2]);
    }

    return delinearize(transformed, transfer_for_space(to));
}

f64 ColorSpaceConverter::apply_eotf(f64 value, TransferFunction tf) {
    return static_cast<f64>(color::apply_eotf(static_cast<f32>(value), tf));
}

f64 ColorSpaceConverter::apply_inverse_eotf(f64 value, TransferFunction tf) {
    return static_cast<f64>(color::apply_oetf(static_cast<f32>(value), tf));
}

ColorRGB ColorSpaceConverter::linearize(const ColorRGB& color, TransferFunction tf) {
    return {
        apply_eotf(color.r, tf),
        apply_eotf(color.g, tf),
        apply_eotf(color.b, tf),
    };
}

ColorRGB ColorSpaceConverter::delinearize(const ColorRGB& color, TransferFunction tf) {
    return {
        apply_inverse_eotf(color.r, tf),
        apply_inverse_eotf(color.g, tf),
        apply_inverse_eotf(color.b, tf),
    };
}

ColorHSL ColorSpaceConverter::rgb_to_hsl(const ColorRGB& color) {
    f32 h = 0.0f;
    f32 s = 0.0f;
    f32 l = 0.0f;
    color::rgb_to_hsl(
        static_cast<f32>(color.r),
        static_cast<f32>(color.g),
        static_cast<f32>(color.b),
        h,
        s,
        l);
    return {h, s, l};
}

ColorRGB ColorSpaceConverter::hsl_to_rgb(const ColorHSL& color_hsl) {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    color::hsl_to_rgb(
        static_cast<f32>(color_hsl.h),
        static_cast<f32>(color_hsl.s),
        static_cast<f32>(color_hsl.l),
        r,
        g,
        b);
    return from_native_triplet(r, g, b);
}

ColorHSV ColorSpaceConverter::rgb_to_hsv(const ColorRGB& color_rgb) {
    f32 h = 0.0f;
    f32 s = 0.0f;
    f32 v = 0.0f;
    color::rgb_to_hsv(
        static_cast<f32>(color_rgb.r),
        static_cast<f32>(color_rgb.g),
        static_cast<f32>(color_rgb.b),
        h,
        s,
        v);
    return {h, s, v};
}

ColorRGB ColorSpaceConverter::hsv_to_rgb(const ColorHSV& color_hsv) {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    color::hsv_to_rgb(
        static_cast<f32>(color_hsv.h),
        static_cast<f32>(color_hsv.s),
        static_cast<f32>(color_hsv.v),
        r,
        g,
        b);
    return from_native_triplet(r, g, b);
}

ColorXYZ ColorSpaceConverter::rgb_to_xyz(const ColorRGB& color_rgb, ColorSpace cs) {
    const ColorRGB linear = linearize(color_rgb, transfer_for_space(cs));

    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    color::rgb_to_xyz(
        static_cast<f32>(linear.r),
        static_cast<f32>(linear.g),
        static_cast<f32>(linear.b),
        x,
        y,
        z,
        gamut_space(cs));
    return {x, y, z};
}

ColorRGB ColorSpaceConverter::xyz_to_rgb(const ColorXYZ& color_xyz, ColorSpace cs) {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    color::xyz_to_rgb(
        static_cast<f32>(color_xyz.x),
        static_cast<f32>(color_xyz.y),
        static_cast<f32>(color_xyz.z),
        r,
        g,
        b,
        gamut_space(cs));
    return delinearize(from_native_triplet(r, g, b), transfer_for_space(cs));
}

ColorLab ColorSpaceConverter::xyz_to_lab(const ColorXYZ& color_xyz) {
    const f64 fx = lab_f(color_xyz.x / kD65X);
    const f64 fy = lab_f(color_xyz.y / kD65Y);
    const f64 fz = lab_f(color_xyz.z / kD65Z);
    return {
        116.0 * fy - 16.0,
        500.0 * (fx - fy),
        200.0 * (fy - fz),
    };
}

ColorXYZ ColorSpaceConverter::lab_to_xyz(const ColorLab& color_lab) {
    const f64 fy = (color_lab.L + 16.0) / 116.0;
    const f64 fx = fy + color_lab.a / 500.0;
    const f64 fz = fy - color_lab.b / 200.0;
    return {
        kD65X * lab_f_inv(fx),
        kD65Y * lab_f_inv(fy),
        kD65Z * lab_f_inv(fz),
    };
}

ColorSpace ColorSpaceConverter::gamut_space(ColorSpace cs) {
    return gamut_for_space_internal(cs);
}

TransferFunction ColorSpaceConverter::transfer_for_space(ColorSpace cs) {
    return transfer_for_space_internal(cs);
}

LUT1D::LUT1D(i32 size) {
    auto created = color::Lut1D::create(size);
    if (created) {
        impl_ = std::make_shared<color::Lut1D>(std::move(created.value()));
    }
}

LUT1D LUT1D::from_function(i32 size, std::function<f64(f64)> fn) {
    LUT1D lut(size);
    if (!lut.impl_) {
        return {};
    }

    for (i32 channel = 0; channel < 3; ++channel) {
        f32* values = lut.impl_->channel(channel);
        for (i32 index = 0; index < lut.impl_->size(); ++index) {
            const f64 t = static_cast<f64>(index) / static_cast<f64>(lut.impl_->size() - 1);
            values[index] = static_cast<f32>(fn(t));
        }
    }

    return lut;
}

f64 LUT1D::apply(f64 input) const {
    if (!impl_) {
        return input;
    }

    const f64 normalized = normalize_domain_value(input, min_input_, max_input_);
    return static_cast<f64>(impl_->apply(static_cast<f32>(normalized), 0));
}

ColorRGB LUT1D::apply(const ColorRGB& color_rgb) const {
    if (!impl_) {
        return color_rgb;
    }

    const f64 range = max_input_ - min_input_;
    if (std::abs(range) <= kColorEpsilon) {
        return color_rgb;
    }

    f32 r = static_cast<f32>((color_rgb.r - min_input_) / range);
    f32 g = static_cast<f32>((color_rgb.g - min_input_) / range);
    f32 b = static_cast<f32>((color_rgb.b - min_input_) / range);
    impl_->apply_rgb(r, g, b);
    return from_native_triplet(r, g, b);
}

bool LUT1D::load_cube(const std::string& path) {
    auto parsed = parse_cube_file(path);
    if (!parsed || !parsed.value().has_lut1d()) {
        return false;
    }

    const CubeFileData& cube = parsed.value();
    auto created = color::Lut1D::create(cube.lut1d_size);
    if (!created) {
        return false;
    }

    auto impl = std::make_shared<color::Lut1D>(std::move(created.value()));
    for (i32 index = 0; index < cube.lut1d_size; ++index) {
        const auto& value = cube.values[static_cast<size_t>(index)];
        impl->channel(0)[index] = static_cast<f32>(value[0]);
        impl->channel(1)[index] = static_cast<f32>(value[1]);
        impl->channel(2)[index] = static_cast<f32>(value[2]);
    }

    impl_ = std::move(impl);
    min_input_ = collapse_domain_min(cube.domain_min);
    max_input_ = collapse_domain_max(cube.domain_max);
    return true;
}

bool LUT1D::save_cube(const std::string& path) const {
    if (!impl_) {
        return false;
    }

    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }

    file << "# Created by HoLa Color Science\n";
    file << "TITLE \"HoLa 1D LUT\"\n";
    file << "LUT_1D_SIZE " << impl_->size() << "\n";
    file << "DOMAIN_MIN " << min_input_ << " " << min_input_ << " " << min_input_ << "\n";
    file << "DOMAIN_MAX " << max_input_ << " " << max_input_ << " " << max_input_ << "\n\n";

    for (i32 index = 0; index < impl_->size(); ++index) {
        file << impl_->channel(0)[index] << " "
             << impl_->channel(1)[index] << " "
             << impl_->channel(2)[index] << "\n";
    }

    return file.good();
}

i32 LUT1D::size() const {
    return impl_ ? impl_->size() : 0;
}

LUT3D::LUT3D(i32 size) {
    auto created = color::Lut3D::create(size);
    if (created) {
        impl_ = std::make_shared<color::Lut3D>(std::move(created.value()));
    }
}

ColorRGB LUT3D::apply(const ColorRGB& color_rgb) const {
    if (!impl_) {
        return color_rgb;
    }

    const f64 range = max_input_ - min_input_;
    if (std::abs(range) <= kColorEpsilon) {
        return color_rgb;
    }

    f32 r = static_cast<f32>((color_rgb.r - min_input_) / range);
    f32 g = static_cast<f32>((color_rgb.g - min_input_) / range);
    f32 b = static_cast<f32>((color_rgb.b - min_input_) / range);
    impl_->apply_rgb(r, g, b);
    return from_native_triplet(r, g, b);
}

ColorRGB LUT3D::apply_tetrahedral(const ColorRGB& color_rgb) const {
    if (!impl_ || impl_->size() < 2) {
        return color_rgb;
    }

    const f64 range = max_input_ - min_input_;
    if (std::abs(range) <= kColorEpsilon) {
        return color_rgb;
    }

    const f64 scale = static_cast<f64>(impl_->size() - 1);
    const f64 rc = clamp01((color_rgb.r - min_input_) / range) * scale;
    const f64 gc = clamp01((color_rgb.g - min_input_) / range) * scale;
    const f64 bc = clamp01((color_rgb.b - min_input_) / range) * scale;

    const i32 r0 = std::min(static_cast<i32>(std::floor(rc)), impl_->size() - 2);
    const i32 g0 = std::min(static_cast<i32>(std::floor(gc)), impl_->size() - 2);
    const i32 b0 = std::min(static_cast<i32>(std::floor(bc)), impl_->size() - 2);
    const i32 r1 = r0 + 1;
    const i32 g1 = g0 + 1;
    const i32 b1 = b0 + 1;

    const f64 fr = rc - static_cast<f64>(r0);
    const f64 fg = gc - static_cast<f64>(g0);
    const f64 fb = bc - static_cast<f64>(b0);

    const ColorRGB c000 = sample_lut3d_point(*impl_, r0, g0, b0);
    const ColorRGB c001 = sample_lut3d_point(*impl_, r0, g0, b1);
    const ColorRGB c010 = sample_lut3d_point(*impl_, r0, g1, b0);
    const ColorRGB c011 = sample_lut3d_point(*impl_, r0, g1, b1);
    const ColorRGB c100 = sample_lut3d_point(*impl_, r1, g0, b0);
    const ColorRGB c101 = sample_lut3d_point(*impl_, r1, g0, b1);
    const ColorRGB c110 = sample_lut3d_point(*impl_, r1, g1, b0);
    const ColorRGB c111 = sample_lut3d_point(*impl_, r1, g1, b1);

    if (fr >= fg) {
        if (fg >= fb) {
            return c000 + (c100 - c000) * fr + (c110 - c100) * fg + (c111 - c110) * fb;
        }
        if (fr >= fb) {
            return c000 + (c100 - c000) * fr + (c101 - c100) * fb + (c111 - c101) * fg;
        }
        return c000 + (c001 - c000) * fb + (c101 - c001) * fr + (c111 - c101) * fg;
    }

    if (fr >= fb) {
        return c000 + (c010 - c000) * fg + (c110 - c010) * fr + (c111 - c110) * fb;
    }
    if (fg >= fb) {
        return c000 + (c010 - c000) * fg + (c011 - c010) * fb + (c111 - c011) * fr;
    }
    return c000 + (c001 - c000) * fb + (c011 - c001) * fg + (c111 - c011) * fr;
}

bool LUT3D::load_cube(const std::string& path) {
    auto parsed = parse_cube_file(path);
    if (!parsed || !parsed.value().has_lut3d()) {
        return false;
    }

    const CubeFileData& cube = parsed.value();
    auto created = color::Lut3D::create(cube.lut3d_size);
    if (!created) {
        return false;
    }

    auto impl = std::make_shared<color::Lut3D>(std::move(created.value()));
    i32 index = cube.lut1d_value_count();
    for (i32 r = 0; r < cube.lut3d_size; ++r) {
        for (i32 g = 0; g < cube.lut3d_size; ++g) {
            for (i32 b = 0; b < cube.lut3d_size; ++b) {
                const auto& value = cube.values[static_cast<size_t>(index++)];
                impl->set(
                    r,
                    g,
                    b,
                    static_cast<f32>(value[0]),
                    static_cast<f32>(value[1]),
                    static_cast<f32>(value[2]));
            }
        }
    }

    impl_ = std::move(impl);
    min_input_ = collapse_domain_min(cube.domain_min);
    max_input_ = collapse_domain_max(cube.domain_max);
    return true;
}

bool LUT3D::save_cube(const std::string& path) const {
    if (!impl_) {
        return false;
    }

    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }

    file << "# Created by HoLa Color Science\n";
    file << "TITLE \"HoLa 3D LUT\"\n";
    file << "LUT_3D_SIZE " << impl_->size() << "\n";
    file << "DOMAIN_MIN " << min_input_ << " " << min_input_ << " " << min_input_ << "\n";
    file << "DOMAIN_MAX " << max_input_ << " " << max_input_ << " " << max_input_ << "\n\n";

    for (i32 r = 0; r < impl_->size(); ++r) {
        for (i32 g = 0; g < impl_->size(); ++g) {
            for (i32 b = 0; b < impl_->size(); ++b) {
                f32 out_r = 0.0f;
                f32 out_g = 0.0f;
                f32 out_b = 0.0f;
                impl_->get(r, g, b, out_r, out_g, out_b);
                file << out_r << " " << out_g << " " << out_b << "\n";
            }
        }
    }

    return file.good();
}

i32 LUT3D::size() const {
    return impl_ ? impl_->size() : 0;
}

ColorRGB CDL::apply(const ColorRGB& color_rgb) const {
    return {
        signed_pow(clamp01(color_rgb.r * slope.r + offset.r), power.r),
        signed_pow(clamp01(color_rgb.g * slope.g + offset.g), power.g),
        signed_pow(clamp01(color_rgb.b * slope.b + offset.b), power.b),
    };
}

ColorRGB CDL::apply_inverse(const ColorRGB& color_rgb) const {
    ColorRGB out = color_rgb;

    if (std::abs(saturation) > kColorEpsilon && std::abs(saturation - 1.0) > kColorEpsilon) {
        const f64 luminance = 0.2126 * out.r + 0.7152 * out.g + 0.0722 * out.b;
        out.r = luminance + (out.r - luminance) / saturation;
        out.g = luminance + (out.g - luminance) / saturation;
        out.b = luminance + (out.b - luminance) / saturation;
    }

    auto invert_channel = [](f64 value, f64 slope_value, f64 offset_value, f64 power_value) {
        const f64 safe_power = std::abs(power_value) > kColorEpsilon ? power_value : 1.0;
        const f64 safe_slope = std::abs(slope_value) > kColorEpsilon ? slope_value : 1.0;
        const f64 linear = signed_pow(std::max(value, 0.0), 1.0 / safe_power);
        return (linear - offset_value) / safe_slope;
    };

    return {
        invert_channel(out.r, slope.r, offset.r, power.r),
        invert_channel(out.g, slope.g, offset.g, power.g),
        invert_channel(out.b, slope.b, offset.b, power.b),
    };
}

ColorRGB CDL::apply_saturation(const ColorRGB& color_rgb) const {
    const f64 luminance = 0.2126 * color_rgb.r + 0.7152 * color_rgb.g + 0.0722 * color_rgb.b;
    return {
        clamp01(luminance + (color_rgb.r - luminance) * saturation),
        clamp01(luminance + (color_rgb.g - luminance) * saturation),
        clamp01(luminance + (color_rgb.b - luminance) * saturation),
    };
}

ColorRGB CDL::process(const ColorRGB& color_rgb) const {
    return apply_saturation(apply(color_rgb));
}

ColorRGB ColorGrade::apply(const ColorRGB& color_rgb) const {
    color::LiftGammaGain native_grade;
    native_grade.lift[0] = static_cast<f32>(lift.r);
    native_grade.lift[1] = static_cast<f32>(lift.g);
    native_grade.lift[2] = static_cast<f32>(lift.b);
    native_grade.gamma[0] = static_cast<f32>(gamma.r);
    native_grade.gamma[1] = static_cast<f32>(gamma.g);
    native_grade.gamma[2] = static_cast<f32>(gamma.b);
    native_grade.gain[0] = static_cast<f32>(gain.r);
    native_grade.gain[1] = static_cast<f32>(gain.g);
    native_grade.gain[2] = static_cast<f32>(gain.b);

    f32 r = static_cast<f32>(color_rgb.r);
    f32 g = static_cast<f32>(color_rgb.g);
    f32 b = static_cast<f32>(color_rgb.b);
    color::apply_lift_gamma_gain(r, g, b, native_grade);
    return from_native_triplet(r, g, b);
}

ColorRGB ColorNode::apply(const ColorRGB& input) const {
    if (!enabled) {
        return input;
    }

    const f64 clamped_mix = std::clamp(mix, 0.0, 1.0);
    if (clamped_mix <= 0.0) {
        return input;
    }

    const ColorRGB processed = process(input);
    if (clamped_mix >= 1.0) {
        return processed;
    }

    return lerp_color(input, processed, clamped_mix);
}

ColorRGB CSConvertNode::process(const ColorRGB& input) const {
    ColorSpaceConverter converter;
    return converter.convert(input, from_space, to_space);
}

ColorRGB CDLNode::process(const ColorRGB& input) const {
    return cdl.process(input);
}

ColorRGB GradeNode::process(const ColorRGB& input) const {
    return grade.apply(input);
}

ColorRGB LUT1DNode::process(const ColorRGB& input) const {
    return lut ? lut->apply(input) : input;
}

ColorRGB LUT3DNode::process(const ColorRGB& input) const {
    if (!lut) {
        return input;
    }
    return use_tetrahedral ? lut->apply_tetrahedral(input) : lut->apply(input);
}

ColorRGB GammaNode::process(const ColorRGB& input) const {
    auto apply_gamma = [](f64 value, f64 gamma_value) {
        const f64 safe_gamma = std::abs(gamma_value) > kColorEpsilon ? gamma_value : 1.0;
        return signed_pow(value, 1.0 / safe_gamma);
    };

    ColorRGB out = {
        apply_gamma(input.r, gamma.r),
        apply_gamma(input.g, gamma.g),
        apply_gamma(input.b, gamma.b),
    };
    return clamp_output ? out.clamp01() : out;
}

ColorRGB ExposureNode::process(const ColorRGB& input) const {
    const f64 gain = std::pow(2.0, exposure_ev);
    return input * gain;
}

ColorRGB ContrastNode::process(const ColorRGB& input) const {
    return {
        (input.r - pivot) * contrast + pivot,
        (input.g - pivot) * contrast + pivot,
        (input.b - pivot) * contrast + pivot,
    };
}

ColorRGB ChannelMixerNode::process(const ColorRGB& input) const {
    ColorRGB out = apply_matrix_offset(matrix, input, offset);
    return clamp_output ? out.clamp01() : out;
}

ColorRGB WhiteBalanceNode::process(const ColorRGB& input) const {
    f32 r = static_cast<f32>(input.r);
    f32 g = static_cast<f32>(input.g);
    f32 b = static_cast<f32>(input.b);
    color::apply_white_balance(r, g, b, static_cast<f32>(temperature), static_cast<f32>(tint));
    return from_native_triplet(r, g, b);
}

ColorRGB ToneMapNode::process(const ColorRGB& input) const {
    f32 r = static_cast<f32>(input.r);
    f32 g = static_cast<f32>(input.g);
    f32 b = static_cast<f32>(input.b);
    color::tonemap_rgb(r, g, b, params);
    return from_native_triplet(r, g, b);
}

ColorRGB CustomNode::process(const ColorRGB& input) const {
    return processor ? processor(input) : input;
}

void ColorPipeline::append(ColorNodePtr node) {
    if (node) {
        nodes_.push_back(std::move(node));
    }
}

void ColorPipeline::insert(i32 index, ColorNodePtr node) {
    if (!node) {
        return;
    }

    const auto clamped_index = static_cast<size_t>(std::clamp(index, 0, node_count()));
    nodes_.insert(nodes_.begin() + static_cast<std::ptrdiff_t>(clamped_index), std::move(node));
}

void ColorPipeline::remove(i32 index) {
    if (index < 0 || index >= node_count()) {
        return;
    }
    nodes_.erase(nodes_.begin() + static_cast<std::ptrdiff_t>(index));
}

void ColorPipeline::clear() {
    nodes_.clear();
}

ColorRGB ColorPipeline::process(const ColorRGB& input) const {
    ColorRGB current = input;
    for (const auto& node : nodes_) {
        if (node) {
            current = node->apply(current);
        }
    }
    return current;
}

void ColorPipeline::process_buffer(const f64* input, f64* output, i32 pixel_count) const {
    if (input == nullptr || output == nullptr || pixel_count <= 0) {
        return;
    }

    for (i32 index = 0; index < pixel_count; ++index) {
        const i32 offset = index * 3;
        const ColorRGB processed = process({input[offset], input[offset + 1], input[offset + 2]});
        output[offset] = processed.r;
        output[offset + 1] = processed.g;
        output[offset + 2] = processed.b;
    }
}

ColorRGB ColorPipeline::process_in_space(const ColorRGB& input,
                                         ColorSpace input_space,
                                         ColorSpace working_space,
                                         ColorSpace output_space) const {
    ColorSpaceConverter converter;
    const ColorRGB working = converter.convert(input, input_space, working_space);
    const ColorRGB processed = process(working);
    return converter.convert(processed, working_space, output_space);
}

std::string ColorPipeline::describe() const {
    if (nodes_.empty()) {
        return "Empty color pipeline";
    }

    std::ostringstream stream;
    for (size_t index = 0; index < nodes_.size(); ++index) {
        if (index != 0) {
            stream << " -> ";
        }

        const auto& node = nodes_[index];
        if (!node) {
            stream << "Null";
            continue;
        }

        stream << node->name();
        if (!node->enabled) {
            stream << " [disabled]";
        } else if (std::abs(node->mix - 1.0) > kColorEpsilon) {
            stream << " [" << std::round(node->mix * 100.0) << "%]";
        }
    }
    return stream.str();
}

ColorPipeline ColorPipelinePresets::aces_srgb() {
    ColorPipeline pipeline;

    auto tone_map = std::make_shared<ToneMapNode>();
    tone_map->params.op = color::ToneMapOperator::ACES;
    pipeline.append(tone_map);

    auto encode = std::make_shared<CustomNode>();
    encode->display_name = "sRGB Encode";
    encode->processor = [](const ColorRGB& input) {
        return encode_transfer(input.clamp01(), TransferFunction::sRGB);
    };
    pipeline.append(encode);

    return pipeline;
}

ColorPipeline ColorPipelinePresets::broadcast_rec709() {
    ColorPipeline pipeline;

    auto convert = std::make_shared<CSConvertNode>();
    convert->from_space = ColorSpace::sRGB;
    convert->to_space = ColorSpace::Rec709;
    pipeline.append(convert);

    return pipeline;
}

ColorPipeline ColorPipelinePresets::hdr_pq() {
    ColorPipeline pipeline;

    auto gamut = std::make_shared<CSConvertNode>();
    gamut->from_space = ColorSpace::sRGB;
    gamut->to_space = ColorSpace::Rec2020;
    pipeline.append(gamut);

    auto tone_map = std::make_shared<ToneMapNode>();
    tone_map->params.op = color::ToneMapOperator::ACES;
    pipeline.append(tone_map);

    auto encode = std::make_shared<CustomNode>();
    encode->display_name = "PQ Encode";
    encode->processor = [](const ColorRGB& input) {
        return encode_transfer(input.clamp01(), TransferFunction::PQ);
    };
    pipeline.append(encode);

    return pipeline;
}

ColorPipeline ColorPipelinePresets::film_emulation(std::shared_ptr<LUT3D> film_lut) {
    ColorPipeline pipeline;

    if (film_lut) {
        auto lut = std::make_shared<LUT3DNode>();
        lut->lut = std::move(film_lut);
        lut->use_tetrahedral = true;
        pipeline.append(lut);
    }

    auto tone_map = std::make_shared<ToneMapNode>();
    tone_map->params.op = color::ToneMapOperator::Filmic;
    pipeline.append(tone_map);

    auto encode = std::make_shared<CustomNode>();
    encode->display_name = "sRGB Encode";
    encode->processor = [](const ColorRGB& input) {
        return encode_transfer(input.clamp01(), TransferFunction::sRGB);
    };
    pipeline.append(encode);

    return pipeline;
}

} // namespace hola
