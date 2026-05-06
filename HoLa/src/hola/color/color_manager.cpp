// hola/color/color_manager.cpp - Complete self-implemented color management pipeline
#include "hola/color/color_manager.h"
#include "hola/core/logger.h"
#include "hola/colorscience/tonemap.h"
#include <cmath>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>
#include <functional>
#include <array>
#include <numeric>
#include <cassert>
#include <optional>
#include <set>

namespace hola {

// ============================================================================
// Math helpers
// ============================================================================

using Mat3 = std::array<f32, 9>;   // row-major 3x3
using Vec3 = std::array<f32, 3>;

static inline f32 clamp01(f32 x) { return std::max(0.0f, std::min(1.0f, x)); }

static Vec3 mat3_mul(const Mat3& m, const Vec3& v) {
    return {{
        m[0]*v[0] + m[1]*v[1] + m[2]*v[2],
        m[3]*v[0] + m[4]*v[1] + m[5]*v[2],
        m[6]*v[0] + m[7]*v[1] + m[8]*v[2],
    }};
}

static Mat3 mat3_mul(const Mat3& a, const Mat3& b) {
    Mat3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                r[i*3+j] += a[i*3+k] * b[k*3+j];
    return r;
}

static Mat3 mat3_inverse(const Mat3& m) {
    f32 det = m[0]*(m[4]*m[8]-m[5]*m[7])
            - m[1]*(m[3]*m[8]-m[5]*m[6])
            + m[2]*(m[3]*m[7]-m[4]*m[6]);
    f32 inv_det = 1.0f / det;
    return {{
        (m[4]*m[8]-m[5]*m[7])*inv_det, (m[2]*m[7]-m[1]*m[8])*inv_det, (m[1]*m[5]-m[2]*m[4])*inv_det,
        (m[5]*m[6]-m[3]*m[8])*inv_det, (m[0]*m[8]-m[2]*m[6])*inv_det, (m[2]*m[3]-m[0]*m[5])*inv_det,
        (m[3]*m[7]-m[4]*m[6])*inv_det, (m[1]*m[6]-m[0]*m[7])*inv_det, (m[0]*m[4]-m[1]*m[3])*inv_det,
    }};
}

static Mat3 mat3_identity() {
    return {{1,0,0, 0,1,0, 0,0,1}};
}

// ============================================================================
// Color space matrices (row-major, D65 white point)
// ============================================================================

// sRGB / Rec.709 -> XYZ (D65)
static const Mat3 kSRGB_to_XYZ = {{
    0.4123908f, 0.3575843f, 0.1804808f,
    0.2126390f, 0.7151687f, 0.0721923f,
    0.0193308f, 0.1191950f, 0.9505322f,
}};

// XYZ (D65) -> sRGB / Rec.709
static const Mat3 kXYZ_to_SRGB = {{
     3.2409699f, -1.5373832f, -0.4986108f,
    -0.9692436f,  1.8759675f,  0.0415551f,
     0.0556301f, -0.2039770f,  1.0569715f,
}};

// ACEScg (AP1) -> XYZ (D65)
static const Mat3 kAP1_to_XYZ = {{
     0.6624542f,  0.1340042f,  0.1561877f,
     0.2722287f,  0.6740818f,  0.0536895f,
    -0.0055746f,  0.0040607f,  1.0103391f,
}};

// XYZ (D65) -> ACEScg (AP1)
static const Mat3 kXYZ_to_AP1 = {{
     1.6410234f, -0.3248033f, -0.2364247f,
    -0.6636629f,  1.6153316f,  0.0167563f,
     0.0117219f, -0.0082844f,  0.9883949f,
}};

// ACES 2065-1 (AP0) -> XYZ (D65)
static const Mat3 kAP0_to_XYZ = {{
     0.9525524f,  0.0000000f,  0.0000937f,
     0.3439664f,  0.7281661f, -0.0721325f,
     0.0000000f,  0.0000000f,  1.0088252f,
}};

// XYZ (D65) -> ACES 2065-1 (AP0)
static const Mat3 kXYZ_to_AP0 = {{
     1.0498110f,  0.0000000f, -0.0000974f,
    -0.4959030f,  1.3733131f,  0.0982400f,
     0.0000000f,  0.0000000f,  0.9912520f,
}};

// Rec.2020 -> XYZ (D65)
static const Mat3 kRec2020_to_XYZ = {{
    0.6369580f, 0.1446169f, 0.1688810f,
    0.2627002f, 0.6779981f, 0.0593017f,
    0.0000000f, 0.0280727f, 1.0609851f,
}};

// XYZ (D65) -> Rec.2020
static const Mat3 kXYZ_to_Rec2020 = {{
     1.7166512f, -0.3556708f, -0.2533663f,
    -0.6666844f,  1.6164812f,  0.0157685f,
     0.0176399f, -0.0427706f,  0.9421031f,
}};

// Convenience: direct conversion matrices
static const Mat3 kAP1_to_SRGB  = mat3_mul(kXYZ_to_SRGB, kAP1_to_XYZ);
static const Mat3 kSRGB_to_AP1  = mat3_mul(kXYZ_to_AP1,  kSRGB_to_XYZ);
static const Mat3 kAP0_to_AP1   = mat3_mul(kXYZ_to_AP1,  kAP0_to_XYZ);
static const Mat3 kAP1_to_AP0   = mat3_mul(kXYZ_to_AP0,  kAP1_to_XYZ);
static const Mat3 kRec2020_to_AP1 = mat3_mul(kXYZ_to_AP1, kRec2020_to_XYZ);
static const Mat3 kAP1_to_Rec2020 = mat3_mul(kXYZ_to_Rec2020, kAP1_to_XYZ);

// ============================================================================
// Transfer functions
// ============================================================================

// sRGB EOTF: encoded -> linear
static f32 srgb_eotf(f32 x) {
    x = clamp01(x);
    return (x <= 0.04045f) ? x / 12.92f
                           : std::pow((x + 0.055f) / 1.055f, 2.4f);
}

// sRGB OETF (inverse EOTF): linear -> encoded
static f32 srgb_oetf(f32 x) {
    x = clamp01(x);
    return (x <= 0.0031308f) ? x * 12.92f
                             : 1.055f * std::pow(x, 1.0f / 2.4f) - 0.055f;
}

// ARRI LogC3 EI800 -> Linear
static f32 logc3_to_linear(f32 x) {
    // ARRI LogC3 EI800 constants
    constexpr f32 cut  = 0.010591f;
    constexpr f32 a    = 5.555556f;
    constexpr f32 b    = 0.052272f;
    constexpr f32 c    = 0.247190f;
    constexpr f32 d    = 0.385537f;
    constexpr f32 e    = 5.367655f;
    constexpr f32 f_   = 0.092809f;
    // inverse: if encoded > e*cut+f_ => linear = (10^((x-d)/c) - b) / a
    //          else                   => linear = (x - f_) / e
    f32 e_cut = e * cut + f_;
    if (x > e_cut)
        return (std::pow(10.0f, (x - d) / c) - b) / a;
    else
        return (x - f_) / e;
}

// Linear -> ARRI LogC3 EI800
static f32 linear_to_logc3(f32 x) {
    constexpr f32 cut  = 0.010591f;
    constexpr f32 a    = 5.555556f;
    constexpr f32 b    = 0.052272f;
    constexpr f32 c    = 0.247190f;
    constexpr f32 d    = 0.385537f;
    constexpr f32 e    = 5.367655f;
    constexpr f32 f_   = 0.092809f;
    if (x > cut)
        return c * std::log10(a * x + b) + d;
    else
        return e * x + f_;
}

// Sony S-Log3 -> Linear
static f32 slog3_to_linear(f32 x) {
    if (x >= 171.2102946929f / 1023.0f)
        return std::pow(10.0f, (x * 1023.0f - 420.0f) / 261.5f)
               * (0.18f + 0.01f) - 0.01f;
    else
        return (x * 1023.0f - 95.0f) * 0.01125000f / (171.2102946929f - 95.0f);
}

// Linear -> Sony S-Log3
static f32 linear_to_slog3(f32 x) {
    if (x >= 0.01125f)
        return (420.0f + std::log10((x + 0.01f) / (0.18f + 0.01f)) * 261.5f)
               / 1023.0f;
    else
        return (x * (171.2102946929f - 95.0f) / 0.01125000f + 95.0f) / 1023.0f;
}

// RED Log3G10 -> Linear
static f32 log3g10_to_linear(f32 x) {
    constexpr f32 a = 0.224282f;
    constexpr f32 b = 155.975327f;
    constexpr f32 c = 0.01f;
    constexpr f32 g = 15.1927f;
    if (x < 0.0f)
        return (x / g) - c;
    else
        return (std::pow(10.0f, x / a) - 1.0f) / b - c;
}

// Linear -> RED Log3G10
static f32 linear_to_log3g10(f32 x) {
    constexpr f32 a = 0.224282f;
    constexpr f32 b = 155.975327f;
    constexpr f32 c = 0.01f;
    constexpr f32 g = 15.1927f;
    if ((x + c) < 0.0f)
        return (x + c) * g;
    else
        return a * std::log10((x + c) * b + 1.0f);
}

// ACES filmic tone map (Narkowicz fit)
static f32 aces_tonemap(f32 x) {
    // (x*(2.51x+0.03)) / (x*(2.43x+0.59)+0.14)
    f32 a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
    return clamp01((x * (a * x + b)) / (x * (c * x + d) + e));
}

// ============================================================================
// Color Op: a single step in the processing chain
// ============================================================================

enum class ColorOpType {
    Matrix3x3,
    TransferFunc,   // per-channel 1D function
    ToneMap,        // per-channel tone map
};

struct ColorOp {
    ColorOpType type;
    Mat3 matrix = mat3_identity();

    // For TransferFunc / ToneMap
    enum class Func {
        None,
        SRGB_EOTF,
        SRGB_OETF,
        Gamma22_EOTF,
        Gamma22_OETF,
        Gamma26_EOTF,
        Gamma26_OETF,
        PQ_EOTF,
        PQ_OETF,
        HLG_EOTF,
        HLG_OETF,
        Log_to_Linear,
        Linear_to_Log,
        LogC3_to_Linear,
        Linear_to_LogC3,
        SLog3_to_Linear,
        Linear_to_SLog3,
        Log3G10_to_Linear,
        Linear_to_Log3G10,
        ACES_ToneMap,
    } func = Func::None;

    // GLSL helper symbol or sampler name used by the GPU processor.
    std::string glsl_name;
};

static f32 apply_transfer_op(ColorOp::Func func, f32 value) {
    switch (func) {
    case ColorOp::Func::SRGB_EOTF:
        return color::apply_eotf(value, TransferFunction::sRGB);
    case ColorOp::Func::SRGB_OETF:
        return color::apply_oetf(value, TransferFunction::sRGB);
    case ColorOp::Func::Gamma22_EOTF:
        return color::apply_eotf(value, TransferFunction::Gamma22);
    case ColorOp::Func::Gamma22_OETF:
        return color::apply_oetf(value, TransferFunction::Gamma22);
    case ColorOp::Func::Gamma26_EOTF:
        return color::apply_eotf(value, TransferFunction::Gamma26);
    case ColorOp::Func::Gamma26_OETF:
        return color::apply_oetf(value, TransferFunction::Gamma26);
    case ColorOp::Func::PQ_EOTF:
        return color::apply_eotf(value, TransferFunction::PQ);
    case ColorOp::Func::PQ_OETF:
        return color::apply_oetf(value, TransferFunction::PQ);
    case ColorOp::Func::HLG_EOTF:
        return color::apply_eotf(value, TransferFunction::HLG);
    case ColorOp::Func::HLG_OETF:
        return color::apply_oetf(value, TransferFunction::HLG);
    case ColorOp::Func::Log_to_Linear:
        return color::apply_eotf(value, TransferFunction::Log);
    case ColorOp::Func::Linear_to_Log:
        return color::apply_oetf(value, TransferFunction::Log);
    case ColorOp::Func::LogC3_to_Linear:
        return logc3_to_linear(value);
    case ColorOp::Func::Linear_to_LogC3:
        return linear_to_logc3(value);
    case ColorOp::Func::SLog3_to_Linear:
        return slog3_to_linear(value);
    case ColorOp::Func::Linear_to_SLog3:
        return linear_to_slog3(value);
    case ColorOp::Func::Log3G10_to_Linear:
        return log3g10_to_linear(value);
    case ColorOp::Func::Linear_to_Log3G10:
        return linear_to_log3g10(value);
    default:
        return value;
    }
}

// Apply a single op to an RGBA pixel (alpha pass-through)
static void apply_op(const ColorOp& op, f32* rgba) {
    switch (op.type) {
    case ColorOpType::Matrix3x3: {
        Vec3 in = {{rgba[0], rgba[1], rgba[2]}};
        Vec3 out = mat3_mul(op.matrix, in);
        rgba[0] = out[0]; rgba[1] = out[1]; rgba[2] = out[2];
        break;
    }
    case ColorOpType::TransferFunc:
        rgba[0] = apply_transfer_op(op.func, rgba[0]);
        rgba[1] = apply_transfer_op(op.func, rgba[1]);
        rgba[2] = apply_transfer_op(op.func, rgba[2]);
        break;
    case ColorOpType::ToneMap: {
        if (op.func == ColorOp::Func::ACES_ToneMap) {
            color::ToneMapParams params;
            params.op = color::ToneMapOperator::ACES;
            f32 r = rgba[0];
            f32 g = rgba[1];
            f32 b = rgba[2];
            color::tonemap_rgb(r, g, b, params);
            rgba[0] = r;
            rgba[1] = g;
            rgba[2] = b;
            break;
        }
        rgba[0] = apply_transfer_op(op.func, rgba[0]);
        rgba[1] = apply_transfer_op(op.func, rgba[1]);
        rgba[2] = apply_transfer_op(op.func, rgba[2]);
        break;
    }
    }
}

// ============================================================================
// BuiltinCpuProcessor
// ============================================================================

class BuiltinCpuProcessor : public CpuColorProcessor {
public:
    explicit BuiltinCpuProcessor(std::vector<ColorOp> ops, std::string id)
        : ops_(std::move(ops)), cache_id_(std::move(id)) {}

    void apply(f32* rgba_data, i64 num_pixels) override {
        for (i64 i = 0; i < num_pixels; ++i) {
            f32* px = rgba_data + i * 4;
            for (auto& op : ops_)
                apply_op(op, px);
        }
    }

    void apply(const f32* src, f32* dst, i64 num_pixels) override {
        for (i64 i = 0; i < num_pixels; ++i) {
            const f32* s = src + i * 4;
            f32* d = dst + i * 4;
            d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3];
            for (auto& op : ops_)
                apply_op(op, d);
        }
    }

    void apply_rgba(f32* pixel) override {
        for (auto& op : ops_)
            apply_op(op, pixel);
    }

    bool is_noop() const override { return ops_.empty(); }
    std::string cache_id() const override { return cache_id_; }

private:
    std::vector<ColorOp> ops_;
    std::string cache_id_;
};

// ============================================================================
// GLSL code generation helpers
// ============================================================================

static std::string mat3_to_glsl(const std::string& name, const Mat3& m) {
    std::ostringstream ss;
    ss << "const mat3 " << name << " = mat3(\n";
    // GLSL mat3 is column-major, our Mat3 is row-major, so transpose
    ss << "    " << m[0] << ", " << m[3] << ", " << m[6] << ",\n";
    ss << "    " << m[1] << ", " << m[4] << ", " << m[7] << ",\n";
    ss << "    " << m[2] << ", " << m[5] << ", " << m[8] << "\n";
    ss << ");\n";
    return ss.str();
}

static std::string func_to_glsl(const ColorOp::Func func) {
    switch (func) {
    case ColorOp::Func::SRGB_EOTF:
        return R"GLSL(
vec3 srgb_eotf(vec3 x) {
    x = clamp(x, 0.0, 1.0);
    return mix(x / 12.92, pow((x + 0.055) / 1.055, vec3(2.4)), step(0.04045, x));
}
)GLSL";

    case ColorOp::Func::SRGB_OETF:
        return R"GLSL(
vec3 srgb_oetf(vec3 x) {
    x = clamp(x, 0.0, 1.0);
    return mix(x * 12.92, 1.055 * pow(x, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, x));
}
)GLSL";

    case ColorOp::Func::Gamma22_EOTF:
        return R"GLSL(
vec3 gamma22_eotf(vec3 x) {
    return pow(max(x, vec3(0.0)), vec3(2.2));
}
)GLSL";

    case ColorOp::Func::Gamma22_OETF:
        return R"GLSL(
vec3 gamma22_oetf(vec3 x) {
    return pow(max(x, vec3(0.0)), vec3(1.0 / 2.2));
}
)GLSL";

    case ColorOp::Func::Gamma26_EOTF:
        return R"GLSL(
vec3 gamma26_eotf(vec3 x) {
    return pow(max(x, vec3(0.0)), vec3(2.6));
}
)GLSL";

    case ColorOp::Func::Gamma26_OETF:
        return R"GLSL(
vec3 gamma26_oetf(vec3 x) {
    return pow(max(x, vec3(0.0)), vec3(1.0 / 2.6));
}
)GLSL";

    case ColorOp::Func::PQ_EOTF:
        return R"GLSL(
vec3 pq_eotf(vec3 x) {
    const float m1 = 0.1593017578125;
    const float m2 = 78.84375;
    const float c1 = 0.8359375;
    const float c2 = 18.8515625;
    const float c3 = 18.6875;
    vec3 vp = pow(max(x, vec3(0.0)), vec3(1.0 / m2));
    vec3 num = max(vp - vec3(c1), vec3(0.0));
    vec3 den = max(vec3(c2) - vec3(c3) * vp, vec3(1e-6));
    return pow(num / den, vec3(1.0 / m1));
}
)GLSL";

    case ColorOp::Func::PQ_OETF:
        return R"GLSL(
vec3 pq_oetf(vec3 x) {
    const float m1 = 0.1593017578125;
    const float m2 = 78.84375;
    const float c1 = 0.8359375;
    const float c2 = 18.8515625;
    const float c3 = 18.6875;
    vec3 ym1 = pow(max(x, vec3(0.0)), vec3(m1));
    return pow((vec3(c1) + vec3(c2) * ym1) / (vec3(1.0) + vec3(c3) * ym1), vec3(m2));
}
)GLSL";

    case ColorOp::Func::HLG_EOTF:
        return R"GLSL(
vec3 hlg_eotf(vec3 x) {
    const float a = 0.17883277;
    const float b = 0.28466892;
    const float c = 0.55991073;
    vec3 lo = (x * x) / 3.0;
    vec3 hi = (exp((x - c) / a) + b) / 12.0;
    return mix(lo, hi, step(vec3(0.5), x));
}
)GLSL";

    case ColorOp::Func::HLG_OETF:
        return R"GLSL(
vec3 hlg_oetf(vec3 x) {
    const float a = 0.17883277;
    const float b = 0.28466892;
    const float c = 0.55991073;
    vec3 lo = sqrt(max(vec3(0.0), 3.0 * x));
    vec3 hi = a * log(max(vec3(1e-6), 12.0 * x - b)) + c;
    return mix(lo, hi, step(vec3(1.0 / 12.0), x));
}
)GLSL";

    case ColorOp::Func::Log_to_Linear:
        return R"GLSL(
vec3 log_transfer_to_linear(vec3 x) {
    float cut_enc = 5.367655 * 0.010591 + 0.092809;
    vec3 lin_hi = (pow(vec3(10.0), (x - 0.385537) / 0.247190) - 0.052272) / 5.555556;
    vec3 lin_lo = (x - 0.092809) / 5.367655;
    return mix(lin_lo, lin_hi, step(vec3(cut_enc), x));
}
)GLSL";

    case ColorOp::Func::Linear_to_Log:
        return R"GLSL(
vec3 linear_to_log_transfer(vec3 x) {
    float cut = 0.010591;
    vec3 enc_hi = 0.247190 * log2(max(vec3(1e-6), 5.555556 * x + 0.052272)) / log2(10.0) + 0.385537;
    vec3 enc_lo = 5.367655 * x + 0.092809;
    return mix(enc_lo, enc_hi, step(vec3(cut), x));
}
)GLSL";

    case ColorOp::Func::LogC3_to_Linear:
        return R"GLSL(
vec3 logc3_to_linear(vec3 x) {
    float cut_enc = 5.367655 * 0.010591 + 0.092809;
    vec3 lin_hi = (pow(vec3(10.0), (x - 0.385537) / 0.247190) - 0.052272) / 5.555556;
    vec3 lin_lo = (x - 0.092809) / 5.367655;
    return mix(lin_lo, lin_hi, step(vec3(cut_enc), x));
}
)GLSL";

    case ColorOp::Func::Linear_to_LogC3:
        return R"GLSL(
vec3 linear_to_logc3(vec3 x) {
    float cut = 0.010591;
    vec3 enc_hi = 0.247190 * log2(max(vec3(1e-6), 5.555556 * x + 0.052272)) / log2(10.0) + 0.385537;
    vec3 enc_lo = 5.367655 * x + 0.092809;
    return mix(enc_lo, enc_hi, step(vec3(cut), x));
}
)GLSL";

    case ColorOp::Func::SLog3_to_Linear:
        return R"GLSL(
vec3 slog3_to_linear(vec3 x) {
    float thresh = 171.2102946929 / 1023.0;
    vec3 lin_hi = pow(vec3(10.0), (x * 1023.0 - 420.0) / 261.5) * 0.19 - 0.01;
    vec3 lin_lo = (x * 1023.0 - 95.0) * 0.01125000 / (171.2102946929 - 95.0);
    return mix(lin_lo, lin_hi, step(vec3(thresh), x));
}
)GLSL";

    case ColorOp::Func::Linear_to_SLog3:
        return R"GLSL(
vec3 linear_to_slog3(vec3 x) {
    float thresh = 0.01125;
    vec3 enc_hi = (420.0 + log2(max(vec3(1e-6), (x + 0.01) / 0.19)) / log2(10.0) * 261.5) / 1023.0;
    vec3 enc_lo = (x * (171.2102946929 - 95.0) / 0.01125000 + 95.0) / 1023.0;
    return mix(enc_lo, enc_hi, step(vec3(thresh), x));
}
)GLSL";

    case ColorOp::Func::Log3G10_to_Linear:
        return R"GLSL(
vec3 log3g10_to_linear(vec3 x) {
    vec3 lin_hi = (pow(vec3(10.0), x / 0.224282) - 1.0) / 155.975327 - 0.01;
    vec3 lin_lo = x / 15.1927 - 0.01;
    return mix(lin_lo, lin_hi, step(vec3(0.0), x));
}
)GLSL";

    case ColorOp::Func::Linear_to_Log3G10:
        return R"GLSL(
vec3 linear_to_log3g10(vec3 x) {
    vec3 xc = x + 0.01;
    vec3 enc_hi = 0.224282 * log2(max(vec3(1e-6), xc * 155.975327 + 1.0)) / log2(10.0);
    vec3 enc_lo = xc * 15.1927;
    return mix(enc_lo, enc_hi, step(vec3(0.0), xc));
}
)GLSL";

    case ColorOp::Func::ACES_ToneMap:
        return R"GLSL(
vec3 aces_tonemap(vec3 x) {
    mat3 input_mat = mat3(
        0.59719, 0.07600, 0.02840,
        0.35458, 0.90834, 0.13383,
        0.04823, 0.01566, 0.83777
    );
    mat3 output_mat = mat3(
        1.60475, -0.10208, -0.00327,
        -0.53108, 1.10813, -0.07276,
        -0.07367, -0.00605, 1.07602
    );
    vec3 aces = input_mat * x;
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    aces = clamp((aces * (a * aces + b)) / (aces * (c * aces + d) + e), 0.0, 1.0);
    return clamp(output_mat * aces, 0.0, 1.0);
}
)GLSL";

    default:
        return "";
    }
}

static std::string func_call_glsl(const ColorOp::Func func) {
    switch (func) {
    case ColorOp::Func::SRGB_EOTF:         return "color.rgb = srgb_eotf(color.rgb);\n";
    case ColorOp::Func::SRGB_OETF:         return "color.rgb = srgb_oetf(color.rgb);\n";
    case ColorOp::Func::Gamma22_EOTF:      return "color.rgb = gamma22_eotf(color.rgb);\n";
    case ColorOp::Func::Gamma22_OETF:      return "color.rgb = gamma22_oetf(color.rgb);\n";
    case ColorOp::Func::Gamma26_EOTF:      return "color.rgb = gamma26_eotf(color.rgb);\n";
    case ColorOp::Func::Gamma26_OETF:      return "color.rgb = gamma26_oetf(color.rgb);\n";
    case ColorOp::Func::PQ_EOTF:           return "color.rgb = pq_eotf(color.rgb);\n";
    case ColorOp::Func::PQ_OETF:           return "color.rgb = pq_oetf(color.rgb);\n";
    case ColorOp::Func::HLG_EOTF:          return "color.rgb = hlg_eotf(color.rgb);\n";
    case ColorOp::Func::HLG_OETF:          return "color.rgb = hlg_oetf(color.rgb);\n";
    case ColorOp::Func::Log_to_Linear:     return "color.rgb = log_transfer_to_linear(color.rgb);\n";
    case ColorOp::Func::Linear_to_Log:     return "color.rgb = linear_to_log_transfer(color.rgb);\n";
    case ColorOp::Func::LogC3_to_Linear:   return "color.rgb = logc3_to_linear(color.rgb);\n";
    case ColorOp::Func::Linear_to_LogC3:   return "color.rgb = linear_to_logc3(color.rgb);\n";
    case ColorOp::Func::SLog3_to_Linear:   return "color.rgb = slog3_to_linear(color.rgb);\n";
    case ColorOp::Func::Linear_to_SLog3:   return "color.rgb = linear_to_slog3(color.rgb);\n";
    case ColorOp::Func::Log3G10_to_Linear: return "color.rgb = log3g10_to_linear(color.rgb);\n";
    case ColorOp::Func::Linear_to_Log3G10: return "color.rgb = linear_to_log3g10(color.rgb);\n";
    case ColorOp::Func::ACES_ToneMap:      return "color.rgb = aces_tonemap(color.rgb);\n";
    default: return "";
    }
}

// ============================================================================
// BuiltinGpuProcessor
// ============================================================================

class BuiltinGpuProcessor : public GpuColorProcessor {
public:
    explicit BuiltinGpuProcessor(std::vector<ColorOp> ops, std::string id)
        : ops_(std::move(ops)), cache_id_(std::move(id))
    {
        rebuild_luts();
        generate_shader();
    }

    std::string shader_code() const override { return shader_code_; }

    std::vector<LutTexture> lut_textures() const override {
        return lut_textures_;
    }

    void set_exposure(f32 value) override {
        if (std::abs(exposure_ - value) <= 1.0e-6f) {
            return;
        }
        exposure_ = value;
        rebuild_luts();
        generate_shader();
    }

    void set_contrast(f32 value) override {
        if (std::abs(contrast_ - value) <= 1.0e-6f) {
            return;
        }
        contrast_ = value;
        rebuild_luts();
        generate_shader();
    }

    void set_gamma(f32 value) override {
        const f32 sanitized = std::max(value, 1.0e-4f);
        if (std::abs(gamma_ - sanitized) <= 1.0e-6f) {
            return;
        }
        gamma_ = sanitized;
        rebuild_luts();
        generate_shader();
    }

    bool is_noop() const override { return ops_.empty() && dynamic_grade_lut_name_.empty(); }
    std::string cache_id() const override { return effective_cache_id(); }

private:
    static bool should_use_transfer_lut(ColorOp::Func func) {
        return func != ColorOp::Func::None;
    }

    static std::optional<LutTexture> build_lut_texture(
        std::string name,
        const std::function<f32(f32)>& sample_fn,
        i32 size = 4096) {
        auto lut_result = color::Lut1D::create(size);
        if (!lut_result.ok()) {
            return std::nullopt;
        }

        auto lut = std::move(lut_result.value());
        for (i32 i = 0; i < size; ++i) {
            const f32 x = static_cast<f32>(i) / static_cast<f32>(size - 1);
            const f32 y = sample_fn(x);
            for (i32 channel = 0; channel < 3; ++channel) {
                lut.channel(channel)[i] = y;
            }
        }

        auto buffer = Buffer::Alloc(static_cast<size_t>(size) * 3 * sizeof(f32));
        if (!buffer) {
            return std::nullopt;
        }

        auto* dst = reinterpret_cast<f32*>(buffer->data());
        for (i32 i = 0; i < size; ++i) {
            const f32 y = lut.channel(0)[i];
            dst[i * 3 + 0] = y;
            dst[i * 3 + 1] = y;
            dst[i * 3 + 2] = y;
        }

        LutTexture texture;
        texture.name = std::move(name);
        texture.width = size;
        texture.height = 1;
        texture.depth = 0;
        texture.data = std::move(buffer);
        return texture;
    }

    static f32 apply_dynamic_grade_curve(f32 value, f32 exposure, f32 contrast, f32 gamma) {
        color::LiftGammaGain lgg;
        const f32 gain = std::pow(2.0f, exposure);
        for (i32 channel = 0; channel < 3; ++channel) {
            lgg.gamma[channel] = std::max(gamma, 1.0e-4f);
            lgg.gain[channel] = gain;
        }

        f32 r = value;
        f32 g = value;
        f32 b = value;
        color::apply_lift_gamma_gain(r, g, b, lgg);

        if (std::abs(contrast - 1.0f) > 1.0e-6f) {
            r = clamp01((r - 0.5f) * contrast + 0.5f);
            g = clamp01((g - 0.5f) * contrast + 0.5f);
            b = clamp01((b - 0.5f) * contrast + 0.5f);
        }
        return r;
    }

    std::string effective_cache_id() const {
        if (dynamic_grade_lut_name_.empty()) {
            return cache_id_;
        }

        std::ostringstream ss;
        ss << cache_id_
           << ":exp=" << exposure_
           << ":contrast=" << contrast_
           << ":gamma=" << gamma_;
        return ss.str();
    }

    void rebuild_luts() {
        lut_textures_.clear();
        dynamic_grade_lut_name_.clear();

        i32 lut_index = 0;
        for (auto& op : ops_) {
            op.glsl_name.clear();
            if (op.type != ColorOpType::TransferFunc || !should_use_transfer_lut(op.func)) {
                continue;
            }

            const std::string lut_name = "colorLut" + std::to_string(lut_index++);
            auto lut = build_lut_texture(
                lut_name,
                [func = op.func](f32 x) {
                    return apply_transfer_op(func, x);
                });
            if (!lut.has_value()) {
                continue;
            }

            op.glsl_name = lut_name;
            lut_textures_.push_back(std::move(lut.value()));
        }

        const bool has_dynamic_grade =
            std::abs(exposure_) > 1.0e-6f ||
            std::abs(contrast_ - 1.0f) > 1.0e-6f ||
            std::abs(gamma_ - 1.0f) > 1.0e-6f;
        if (!has_dynamic_grade) {
            return;
        }

        auto dynamic_lut = build_lut_texture(
            "dynamicGradeLut",
            [this](f32 x) {
                return apply_dynamic_grade_curve(x, exposure_, contrast_, gamma_);
            });
        if (!dynamic_lut.has_value()) {
            return;
        }

        dynamic_grade_lut_name_ = dynamic_lut->name;
        lut_textures_.push_back(std::move(dynamic_lut.value()));
    }

    void generate_shader() {
        std::ostringstream ss;
        ss << "// Auto-generated color pipeline GLSL\n";
        ss << "// Cache ID: " << effective_cache_id() << "\n\n";

        bool needs_lut_sampler = !dynamic_grade_lut_name_.empty();
        for (const auto& op : ops_) {
            if (op.type == ColorOpType::TransferFunc && !op.glsl_name.empty()) {
                needs_lut_sampler = true;
                break;
            }
        }
        if (needs_lut_sampler) {
            std::set<std::string> emitted_lut_uniforms;
            for (const auto& op : ops_) {
                if (op.type == ColorOpType::TransferFunc && !op.glsl_name.empty()) {
                    emitted_lut_uniforms.insert(op.glsl_name);
                }
            }
            if (!dynamic_grade_lut_name_.empty()) {
                emitted_lut_uniforms.insert(dynamic_grade_lut_name_);
            }
            for (const auto& name : emitted_lut_uniforms) {
                ss << "uniform sampler2D " << name << ";\n";
            }
            ss << R"GLSL(
float sample_lut1d_channel(sampler2D lut_tex, float x) {
    return texture(lut_tex, vec2(clamp(x, 0.0, 1.0), 0.5)).r;
}

vec3 sample_lut1d_rgb(sampler2D lut_tex, vec3 value) {
    return vec3(
        sample_lut1d_channel(lut_tex, value.r),
        sample_lut1d_channel(lut_tex, value.g),
        sample_lut1d_channel(lut_tex, value.b)
    );
}
)GLSL";
            ss << "\n";
        }

        // Emit function definitions (deduplicated)
        std::set<ColorOp::Func> emitted_funcs;
        int mat_idx = 0;

        // First pass: emit helper functions and matrix uniforms
        for (const auto& op : ops_) {
            if (op.type == ColorOpType::Matrix3x3) {
                ss << mat3_to_glsl("colorMat" + std::to_string(mat_idx), op.matrix);
                ss << "\n";
                mat_idx++;
            } else if (op.func != ColorOp::Func::None &&
                       op.glsl_name.empty() &&
                       emitted_funcs.find(op.func) == emitted_funcs.end()) {
                ss << func_to_glsl(op.func);
                ss << "\n";
                emitted_funcs.insert(op.func);
            }
        }

        // Main transform function
        ss << "vec4 hola_color_transform(vec4 color) {\n";
        mat_idx = 0;
        for (const auto& op : ops_) {
            if (op.type == ColorOpType::Matrix3x3) {
                ss << "    color.rgb = colorMat" << mat_idx << " * color.rgb;\n";
                mat_idx++;
            } else if (op.type == ColorOpType::TransferFunc && !op.glsl_name.empty()) {
                ss << "    color.rgb = sample_lut1d_rgb(" << op.glsl_name
                   << ", color.rgb);\n";
            } else {
                ss << "    " << func_call_glsl(op.func);
            }
        }
        if (!dynamic_grade_lut_name_.empty()) {
            ss << "    color.rgb = sample_lut1d_rgb(" << dynamic_grade_lut_name_
               << ", color.rgb);\n";
        }
        ss << "    return color;\n";
        ss << "}\n";

        shader_code_ = ss.str();
    }

    std::vector<ColorOp> ops_;
    std::string cache_id_;
    std::string shader_code_;
    std::vector<LutTexture> lut_textures_;
    std::string dynamic_grade_lut_name_;
    f32 exposure_ = 0.0f;
    f32 contrast_ = 1.0f;
    f32 gamma_ = 1.0f;
};

// ============================================================================
// Op chain builder: maps space names to linearization + matrix ops
// ============================================================================

// Recognized space identifiers (normalized)
enum class SpaceID {
    Unknown,
    Linear_sRGB,       // "Utility - Linear - sRGB" or "Utility - Linear - Rec.709"
    sRGB_Texture,      // "Utility - sRGB - Texture"
    ACEScg,            // "ACES - ACEScg"
    ACES2065,          // "ACES - ACES2065-1"
    Linear_Rec2020,    // "Utility - Linear - Rec.2020"
    ARRI_LogC3,        // "Input - ARRI - V3 LogC (EI800) - Wide Gamut"
    Sony_SLog3,        // "Input - Sony - S-Log3 - S-Gamut3.Cine"
    RED_Log3G10,       // "Input - RED - Log3G10 - REDWideGamutRGB"
};

static SpaceID identify_space(const std::string& name) {
    if (name == "ACES - ACEScg" || name == "ACEScg")
        return SpaceID::ACEScg;
    if (name == "ACES - ACES2065-1" || name == "ACES2065-1")
        return SpaceID::ACES2065;
    if (name == "Utility - Linear - sRGB" || name == "Linear sRGB" ||
        name == "Utility - Linear - Rec.709" || name == "Linear Rec.709")
        return SpaceID::Linear_sRGB;
    if (name == "Utility - sRGB - Texture" || name == "sRGB")
        return SpaceID::sRGB_Texture;
    if (name == "Utility - Linear - Rec.2020" || name == "Linear Rec.2020")
        return SpaceID::Linear_Rec2020;
    if (name == "Input - ARRI - V3 LogC (EI800) - Wide Gamut" || name == "ARRI LogC3")
        return SpaceID::ARRI_LogC3;
    if (name == "Input - Sony - S-Log3 - S-Gamut3.Cine" || name == "Sony S-Log3")
        return SpaceID::Sony_SLog3;
    if (name == "Input - RED - Log3G10 - REDWideGamutRGB" || name == "RED Log3G10")
        return SpaceID::RED_Log3G10;
    return SpaceID::Unknown;
}

struct ResolvedTransfer {
    TransferFunction generic = TransferFunction::Linear;
    ColorOp::Func decode = ColorOp::Func::None;
    ColorOp::Func encode = ColorOp::Func::None;
    bool specific_curve = false;
};

struct ResolvedColorEncoding {
    ColorSpace gamut = ColorSpace::sRGB;
    ResolvedTransfer transfer;
    bool valid = false;
};

struct ResolvedDisplayEncoding {
    ResolvedColorEncoding encoding;
    bool raw = false;
    bool apply_tone_map = true;
    bool encode_output = true;
};

static Mat3 to_color_manager_matrix(const algo::Mat3& source) {
    return {{
        source.at(0, 0), source.at(0, 1), source.at(0, 2),
        source.at(1, 0), source.at(1, 1), source.at(1, 2),
        source.at(2, 0), source.at(2, 1), source.at(2, 2),
    }};
}

static std::string normalize_space_key(std::string_view name) {
    std::string key;
    key.reserve(name.size());
    for (char ch : name) {
        const auto uch = static_cast<unsigned char>(ch);
        if (std::isalnum(uch) != 0) {
            key.push_back(static_cast<char>(std::tolower(uch)));
        }
    }
    return key;
}

static ResolvedTransfer generic_transfer(TransferFunction transfer) {
    ResolvedTransfer resolved;
    resolved.generic = transfer;
    return resolved;
}

static ResolvedTransfer specific_transfer(ColorOp::Func decode, ColorOp::Func encode) {
    ResolvedTransfer resolved;
    resolved.decode = decode;
    resolved.encode = encode;
    resolved.specific_curve = true;
    return resolved;
}

static bool append_transfer_op(std::vector<ColorOp>& ops,
                               const ResolvedTransfer& transfer,
                               bool decode) {
    ColorOp op;
    op.type = ColorOpType::TransferFunc;

    if (transfer.specific_curve) {
        op.func = decode ? transfer.decode : transfer.encode;
        if (op.func == ColorOp::Func::None) {
            return false;
        }
        ops.push_back(op);
        return true;
    }

    switch (transfer.generic) {
    case TransferFunction::Linear:
        return true;
    case TransferFunction::sRGB:
        op.func = decode ? ColorOp::Func::SRGB_EOTF : ColorOp::Func::SRGB_OETF;
        break;
    case TransferFunction::Gamma22:
        op.func = decode ? ColorOp::Func::Gamma22_EOTF : ColorOp::Func::Gamma22_OETF;
        break;
    case TransferFunction::Gamma26:
        op.func = decode ? ColorOp::Func::Gamma26_EOTF : ColorOp::Func::Gamma26_OETF;
        break;
    case TransferFunction::PQ:
        op.func = decode ? ColorOp::Func::PQ_EOTF : ColorOp::Func::PQ_OETF;
        break;
    case TransferFunction::HLG:
        op.func = decode ? ColorOp::Func::HLG_EOTF : ColorOp::Func::HLG_OETF;
        break;
    case TransferFunction::Log:
        op.func = decode ? ColorOp::Func::Log_to_Linear : ColorOp::Func::Linear_to_Log;
        break;
    default:
        return false;
    }

    ops.push_back(op);
    return true;
}

static void append_matrix_op(std::vector<ColorOp>& ops, const algo::Mat3& matrix) {
    ColorOp op;
    op.type = ColorOpType::Matrix3x3;
    op.matrix = to_color_manager_matrix(matrix);
    ops.push_back(op);
}

static std::optional<ResolvedColorEncoding> resolve_color_encoding(std::string_view name) {
    const std::string key = normalize_space_key(name);
    ResolvedColorEncoding resolved;

    if (key.empty()) {
        return std::nullopt;
    }

    if (key == "acesacescg" || key == "acescg") {
        resolved.gamut = ColorSpace::ACEScg;
        resolved.transfer = generic_transfer(TransferFunction::Linear);
    } else if (key == "acesaces20651" || key == "aces20651") {
        resolved.gamut = ColorSpace::ACES2065_1;
        resolved.transfer = generic_transfer(TransferFunction::Linear);
    } else if (key == "utilitylinearsrgb" || key == "linearsrgb") {
        resolved.gamut = ColorSpace::Linear;
        resolved.transfer = generic_transfer(TransferFunction::Linear);
    } else if (key == "utilitylinearrec709" || key == "linearrec709") {
        resolved.gamut = ColorSpace::Rec709;
        resolved.transfer = generic_transfer(TransferFunction::Linear);
    } else if (key == "utilitysrgbtexture" || key == "srgb") {
        resolved.gamut = ColorSpace::sRGB;
        resolved.transfer = generic_transfer(TransferFunction::sRGB);
    } else if (key == "rec709") {
        resolved.gamut = ColorSpace::Rec709;
        resolved.transfer = generic_transfer(TransferFunction::Gamma22);
    } else if (key == "utilitylinearrec2020" || key == "linearrec2020") {
        resolved.gamut = ColorSpace::Rec2020;
        resolved.transfer = generic_transfer(TransferFunction::Linear);
    } else if (key == "rec2020") {
        resolved.gamut = ColorSpace::Rec2020;
        resolved.transfer = generic_transfer(TransferFunction::Gamma22);
    } else if (key == "dcip3" || key == "p3d65") {
        resolved.gamut = ColorSpace::DCI_P3;
        resolved.transfer = generic_transfer(TransferFunction::Gamma26);
    } else if (key.find("arri") != std::string::npos && key.find("logc") != std::string::npos) {
        resolved.gamut = ColorSpace::ACEScg;
        resolved.transfer = specific_transfer(
            ColorOp::Func::LogC3_to_Linear,
            ColorOp::Func::Linear_to_LogC3);
    } else if (key.find("sony") != std::string::npos && key.find("slog3") != std::string::npos) {
        resolved.gamut = ColorSpace::ACEScg;
        resolved.transfer = specific_transfer(
            ColorOp::Func::SLog3_to_Linear,
            ColorOp::Func::Linear_to_SLog3);
    } else if (key.find("red") != std::string::npos && key.find("log3g10") != std::string::npos) {
        resolved.gamut = ColorSpace::Rec2020;
        resolved.transfer = specific_transfer(
            ColorOp::Func::Log3G10_to_Linear,
            ColorOp::Func::Linear_to_Log3G10);
    } else {
        return std::nullopt;
    }

    resolved.valid = true;
    return resolved;
}

static std::optional<ResolvedDisplayEncoding> resolve_display_encoding(std::string_view display,
                                                                       std::string_view view) {
    ResolvedDisplayEncoding resolved;
    const std::string view_key = normalize_space_key(view);
    if (view_key == "raw") {
        resolved.raw = true;
        resolved.apply_tone_map = false;
        resolved.encode_output = false;
        resolved.encoding.valid = true;
        return resolved;
    }

    auto display_encoding = resolve_color_encoding(display);
    if (!display_encoding.has_value()) {
        return std::nullopt;
    }

    resolved.encoding = display_encoding.value();
    resolved.apply_tone_map = view_key != "untonemapped";
    return resolved;
}

static bool build_colorspace_chain_resolved(const ResolvedColorEncoding& src,
                                            const ResolvedColorEncoding& dst,
                                            std::vector<ColorOp>& ops) {
    if (!src.valid || !dst.valid) {
        return false;
    }

    if (!append_transfer_op(ops, src.transfer, true)) {
        return false;
    }
    if (src.gamut != dst.gamut) {
        append_matrix_op(ops, color::compute_conversion_matrix(src.gamut, dst.gamut));
    }
    return append_transfer_op(ops, dst.transfer, false);
}

static bool build_display_chain_resolved(const ResolvedColorEncoding& src,
                                         const ResolvedDisplayEncoding& display,
                                         std::vector<ColorOp>& ops) {
    if (!src.valid || !display.encoding.valid) {
        return false;
    }

    if (display.raw) {
        return true;
    }

    if (!append_transfer_op(ops, src.transfer, true)) {
        return false;
    }
    if (src.gamut != display.encoding.gamut) {
        append_matrix_op(ops, color::compute_conversion_matrix(src.gamut, display.encoding.gamut));
    }
    if (display.apply_tone_map) {
        ColorOp tone_map;
        tone_map.type = ColorOpType::ToneMap;
        tone_map.func = ColorOp::Func::ACES_ToneMap;
        ops.push_back(tone_map);
    }
    if (display.encode_output) {
        return append_transfer_op(ops, display.encoding.transfer, false);
    }
    return true;
}

// Build ops to go from a given space to CIE XYZ D65 linear
static void ops_to_xyz(SpaceID id, std::vector<ColorOp>& ops) {
    ColorOp op;
    switch (id) {
    case SpaceID::Linear_sRGB:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kSRGB_to_XYZ;
        ops.push_back(op);
        break;

    case SpaceID::sRGB_Texture:
        // Decode sRGB EOTF first, then matrix
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::SRGB_EOTF;
        ops.push_back(op);
        op = {};
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kSRGB_to_XYZ;
        ops.push_back(op);
        break;

    case SpaceID::ACEScg:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kAP1_to_XYZ;
        ops.push_back(op);
        break;

    case SpaceID::ACES2065:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kAP0_to_XYZ;
        ops.push_back(op);
        break;

    case SpaceID::Linear_Rec2020:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kRec2020_to_XYZ;
        ops.push_back(op);
        break;

    case SpaceID::ARRI_LogC3:
        // LogC3 decode -> linear (ARRI Wide Gamut ~ close to ACEScg for stub)
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::LogC3_to_Linear;
        ops.push_back(op);
        // ARRI Wide Gamut to XYZ (approximate via AP1)
        op = {};
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kAP1_to_XYZ;
        ops.push_back(op);
        break;

    case SpaceID::Sony_SLog3:
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::SLog3_to_Linear;
        ops.push_back(op);
        // S-Gamut3.Cine to XYZ (approximate via AP1)
        op = {};
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kAP1_to_XYZ;
        ops.push_back(op);
        break;

    case SpaceID::RED_Log3G10:
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::Log3G10_to_Linear;
        ops.push_back(op);
        // REDWideGamutRGB to XYZ (approximate via Rec.2020)
        op = {};
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kRec2020_to_XYZ;
        ops.push_back(op);
        break;

    default:
        // Unknown: assume already XYZ
        break;
    }
}

// Build ops to go from CIE XYZ D65 linear to a given space
static void ops_from_xyz(SpaceID id, std::vector<ColorOp>& ops) {
    ColorOp op;
    switch (id) {
    case SpaceID::Linear_sRGB:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_SRGB;
        ops.push_back(op);
        break;

    case SpaceID::sRGB_Texture:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_SRGB;
        ops.push_back(op);
        op = {};
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::SRGB_OETF;
        ops.push_back(op);
        break;

    case SpaceID::ACEScg:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_AP1;
        ops.push_back(op);
        break;

    case SpaceID::ACES2065:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_AP0;
        ops.push_back(op);
        break;

    case SpaceID::Linear_Rec2020:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_Rec2020;
        ops.push_back(op);
        break;

    case SpaceID::ARRI_LogC3:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_AP1;
        ops.push_back(op);
        op = {};
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::Linear_to_LogC3;
        ops.push_back(op);
        break;

    case SpaceID::Sony_SLog3:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_AP1;
        ops.push_back(op);
        op = {};
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::Linear_to_SLog3;
        ops.push_back(op);
        break;

    case SpaceID::RED_Log3G10:
        op.type = ColorOpType::Matrix3x3;
        op.matrix = kXYZ_to_Rec2020;
        ops.push_back(op);
        op = {};
        op.type = ColorOpType::TransferFunc;
        op.func = ColorOp::Func::Linear_to_Log3G10;
        ops.push_back(op);
        break;

    default:
        break;
    }
}

// Build a complete op chain: src -> XYZ -> dst
static std::vector<ColorOp> build_colorspace_chain(SpaceID src, SpaceID dst) {
    if (src == dst) return {};
    std::vector<ColorOp> ops;
    ops_to_xyz(src, ops);
    ops_from_xyz(dst, ops);
    return ops;
}

// Build display transform chain: src -> linear sRGB -> tone map -> sRGB OETF
static std::vector<ColorOp> build_display_chain(SpaceID src) {
    std::vector<ColorOp> ops;

    // Step 1: src -> XYZ
    ops_to_xyz(src, ops);

    // Step 2: XYZ -> linear sRGB
    ColorOp mat_op;
    mat_op.type = ColorOpType::Matrix3x3;
    mat_op.matrix = kXYZ_to_SRGB;
    ops.push_back(mat_op);

    // Step 3: ACES filmic tone map
    ColorOp tm_op;
    tm_op.type = ColorOpType::ToneMap;
    tm_op.func = ColorOp::Func::ACES_ToneMap;
    ops.push_back(tm_op);

    // Step 4: sRGB OETF
    ColorOp oetf_op;
    oetf_op.type = ColorOpType::TransferFunc;
    oetf_op.func = ColorOp::Func::SRGB_OETF;
    ops.push_back(oetf_op);

    return ops;
}

// ============================================================================
// ColorManager implementation
// ============================================================================

struct ColorManager::Impl {
    bool has_config = false;
    std::vector<std::string> spaces;
    std::vector<std::string> display_list;
};

ColorManager::ColorManager() : impl_(std::make_unique<Impl>()) {}
ColorManager::~ColorManager() = default;

bool ColorManager::load_config(const std::string& path) {
    config_path_ = path;

    HOLA_INFO("Loading color config: %s", path.c_str());

    impl_->spaces = {
        "ACES - ACEScg", "ACES - ACES2065-1",
        "Utility - Linear - sRGB", "Utility - sRGB - Texture",
        "Utility - Linear - Rec.709", "Utility - Linear - Rec.2020",
        "Input - ARRI - V3 LogC (EI800) - Wide Gamut",
        "Input - Sony - S-Log3 - S-Gamut3.Cine",
        "Input - RED - Log3G10 - REDWideGamutRGB",
    };
    impl_->display_list = {"sRGB", "Rec.709", "Rec.2020", "P3-D65"};
    impl_->has_config = true;
    loaded_ = true;
    return true;
}

bool ColorManager::load_builtin_config(const std::string& name) {
    HOLA_INFO("Loading builtin color config: %s", name.c_str());
    return load_config("builtin:" + name);
}

std::vector<std::string> ColorManager::color_spaces() const {
    return impl_->has_config ? impl_->spaces : std::vector<std::string>{};
}

std::vector<std::string> ColorManager::displays() const {
    return impl_->has_config ? impl_->display_list : std::vector<std::string>{};
}

std::vector<std::string> ColorManager::views(const std::string& display) const {
    if (!impl_->has_config) return {};
    return {"ACES 1.0 - SDR Video", "Un-tone-mapped", "Raw"};
}

std::vector<std::string> ColorManager::looks() const {
    if (!impl_->has_config) return {};
    return {"None", "ACES 1.3 Reference Gamut Compress"};
}

std::string ColorManager::default_scene_space() const {
    return "ACES - ACEScg";
}

std::string ColorManager::default_display() const {
    return "sRGB";
}

std::string ColorManager::default_view(const std::string& display) const {
    return "ACES 1.0 - SDR Video";
}

CpuColorProcessorPtr ColorManager::create_cpu_processor(const ColorTransform& transform) {
    std::vector<ColorOp> ops;
    std::string id;

    switch (transform.type) {
    case ColorTransform::Type::ColorSpace: {
        const auto src_resolved = resolve_color_encoding(transform.src_space);
        const auto dst_resolved = resolve_color_encoding(transform.dst_space);
        if (src_resolved.has_value() && dst_resolved.has_value()) {
            if (!build_colorspace_chain_resolved(
                    src_resolved.value(),
                    dst_resolved.value(),
                    ops)) {
                HOLA_WARN("Unsupported delegated color transform: %s -> %s",
                          transform.src_space.c_str(), transform.dst_space.c_str());
                return nullptr;
            }
        } else {
            SpaceID src_id = identify_space(transform.src_space);
            SpaceID dst_id = identify_space(transform.dst_space);
            if (src_id == SpaceID::Unknown || dst_id == SpaceID::Unknown) {
                HOLA_WARN("Unknown color space in transform: %s -> %s",
                          transform.src_space.c_str(), transform.dst_space.c_str());
                return nullptr;
            }
            ops = build_colorspace_chain(src_id, dst_id);
        }
        id = "cpu:cs:" + transform.src_space + "->" + transform.dst_space;
        break;
    }
    case ColorTransform::Type::Display: {
        const auto src_resolved = resolve_color_encoding(transform.src_space);
        const auto display_resolved = resolve_display_encoding(
            transform.display,
            transform.view);
        if (src_resolved.has_value() && display_resolved.has_value()) {
            if (!build_display_chain_resolved(
                    src_resolved.value(),
                    display_resolved.value(),
                    ops)) {
                HOLA_WARN("Unsupported delegated display transform: %s -> %s/%s",
                          transform.src_space.c_str(),
                          transform.display.c_str(),
                          transform.view.c_str());
                return nullptr;
            }
        } else {
            SpaceID src_id = identify_space(transform.src_space);
            if (src_id == SpaceID::Unknown) {
                HOLA_WARN("Unknown source space for display transform: %s",
                          transform.src_space.c_str());
                return nullptr;
            }
            ops = build_display_chain(src_id);
        }
        id = "cpu:disp:" + transform.src_space + "->" + transform.display + "/" + transform.view;
        break;
    }
    case ColorTransform::Type::Look:
        // Look transforms not yet implemented; return identity
        id = "cpu:look:noop";
        break;
    }

    HOLA_DEBUG("Created CPU processor [%s] with %zu ops", id.c_str(), ops.size());
    return std::make_shared<BuiltinCpuProcessor>(std::move(ops), std::move(id));
}

GpuColorProcessorPtr ColorManager::create_gpu_processor(const ColorTransform& transform) {
    std::vector<ColorOp> ops;
    std::string id;

    switch (transform.type) {
    case ColorTransform::Type::ColorSpace: {
        const auto src_resolved = resolve_color_encoding(transform.src_space);
        const auto dst_resolved = resolve_color_encoding(transform.dst_space);
        if (src_resolved.has_value() && dst_resolved.has_value()) {
            if (!build_colorspace_chain_resolved(
                    src_resolved.value(),
                    dst_resolved.value(),
                    ops)) {
                HOLA_WARN("Unsupported delegated GPU color transform: %s -> %s",
                          transform.src_space.c_str(), transform.dst_space.c_str());
                return nullptr;
            }
        } else {
            SpaceID src_id = identify_space(transform.src_space);
            SpaceID dst_id = identify_space(transform.dst_space);
            if (src_id == SpaceID::Unknown || dst_id == SpaceID::Unknown) {
                HOLA_WARN("Unknown color space in GPU transform: %s -> %s",
                          transform.src_space.c_str(), transform.dst_space.c_str());
                return nullptr;
            }
            ops = build_colorspace_chain(src_id, dst_id);
        }
        id = "gpu:cs:" + transform.src_space + "->" + transform.dst_space;
        break;
    }
    case ColorTransform::Type::Display: {
        const auto src_resolved = resolve_color_encoding(transform.src_space);
        const auto display_resolved = resolve_display_encoding(
            transform.display,
            transform.view);
        if (src_resolved.has_value() && display_resolved.has_value()) {
            if (!build_display_chain_resolved(
                    src_resolved.value(),
                    display_resolved.value(),
                    ops)) {
                HOLA_WARN("Unsupported delegated GPU display transform: %s -> %s/%s",
                          transform.src_space.c_str(),
                          transform.display.c_str(),
                          transform.view.c_str());
                return nullptr;
            }
        } else {
            SpaceID src_id = identify_space(transform.src_space);
            if (src_id == SpaceID::Unknown) {
                HOLA_WARN("Unknown source space for GPU display transform: %s",
                          transform.src_space.c_str());
                return nullptr;
            }
            ops = build_display_chain(src_id);
        }
        id = "gpu:disp:" + transform.src_space + "->" + transform.display + "/" + transform.view;
        break;
    }
    case ColorTransform::Type::Look:
        id = "gpu:look:noop";
        break;
    }

    HOLA_DEBUG("Created GPU processor [%s] with %zu ops", id.c_str(), ops.size());
    return std::make_shared<BuiltinGpuProcessor>(std::move(ops), std::move(id));
}

CpuColorProcessorPtr ColorManager::create_cpu_processor(const std::string& src,
                                                          const std::string& dst) {
    ColorTransform t;
    t.type = ColorTransform::Type::ColorSpace;
    t.src_space = src;
    t.dst_space = dst;
    return create_cpu_processor(t);
}

GpuColorProcessorPtr ColorManager::create_display_processor(const std::string& src,
                                                              const std::string& display,
                                                              const std::string& view) {
    ColorTransform t;
    t.type = ColorTransform::Type::Display;
    t.src_space = src;
    t.display = display;
    t.view = view;
    return create_gpu_processor(t);
}

} // namespace hola
