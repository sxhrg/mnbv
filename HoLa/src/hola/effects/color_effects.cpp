// hola/effects/color_effects.cpp - Color correction effect nodes implementation
#include "hola/effects/color_effects.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <algorithm>
#include <array>
#include <string>
#include <sstream>
#include <fstream>
#include <functional>
#include <any>

namespace hola {

// ---- helpers ----

static f32 read_f32(const Node* node, const char* id, f32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<f32>(); } catch (...) {}
    return def;
}

static std::string read_str(const Node* node, const char* id, const std::string& def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<std::string>(); } catch (...) {}
    return def;
}

// ============================================================================
// BrightnessContrastNode
// ============================================================================

BrightnessContrastNode::BrightnessContrastNode() {
    add_input({"brightness", "Brightness", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"contrast", "Contrast", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
}

NodePtr BrightnessContrastNode::copy() const {
    return std::make_shared<BrightnessContrastNode>();
}

void BrightnessContrastNode::value(const NodeValueTable& input_values,
                                    const NodeGlobals& globals,
                                    NodeValueTable& output) const {
    f32 brightness = read_f32(this, "brightness", 0.0f);
    f32 contrast   = read_f32(this, "contrast", 0.0f);
    f32 factor = (contrast >= 0.0f) ? (1.0f + contrast * 2.0f) : (1.0f / (1.0f - contrast * 2.0f));

    GenerateJobData job_data;
    job_data.process_fn = [brightness, factor](f32* data, i32 w, i32 h) {
        fx::for_each_pixel(data, w, h, [brightness, factor](f32& r, f32& g, f32& b, f32& a) {
            r = fx::clampf((r + brightness - 0.5f) * factor + 0.5f, 0.0f, 1.0f);
            g = fx::clampf((g + brightness - 0.5f) * factor + 0.5f, 0.0f, 1.0f);
            b = fx::clampf((b + brightness - 0.5f) * factor + 0.5f, 0.0f, 1.0f);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

std::string BrightnessContrastNode::shader_code() const {
    return R"GLSL(
uniform float brightness;
uniform float contrast;
vec4 process(vec4 color) {
    float factor = (contrast >= 0.0) ? (1.0 + contrast * 2.0) : (1.0 / (1.0 - contrast * 2.0));
    vec3 c = (color.rgb + brightness - 0.5) * factor + 0.5;
    return vec4(clamp(c, 0.0, 1.0), color.a);
}
)GLSL";
}

// ============================================================================
// LevelsNode
// ============================================================================

LevelsNode::LevelsNode() {
    add_input({"input_black",  "Input Black",  ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"input_white",  "Input White",  ValueType::Float, NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"gamma",        "Gamma",        ValueType::Float, NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"output_black", "Output Black", ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"output_white", "Output White", ValueType::Float, NodeValue(ValueType::Float, 1.0f), false, true, false});
}

NodePtr LevelsNode::copy() const { return std::make_shared<LevelsNode>(); }

void LevelsNode::value(const NodeValueTable& input_values,
                        const NodeGlobals& globals,
                        NodeValueTable& output) const {
    f32 in_black  = read_f32(this, "input_black", 0.0f);
    f32 in_white  = read_f32(this, "input_white", 1.0f);
    f32 gamma     = fx::clampf(read_f32(this, "gamma", 1.0f), 0.1f, 10.0f);
    f32 out_black = read_f32(this, "output_black", 0.0f);
    f32 out_white = read_f32(this, "output_white", 1.0f);
    f32 inv_gamma = 1.0f / gamma;

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 w, i32 h) {
        f32 in_range = in_white - in_black;
        if (std::abs(in_range) < 1e-6f) in_range = 1e-6f;
        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            auto apply = [&](f32 v) -> f32 {
                v = fx::clampf((v - in_black) / in_range, 0.0f, 1.0f);
                v = std::pow(v, inv_gamma);
                return fx::clampf(out_black + v * (out_white - out_black), 0.0f, 1.0f);
            };
            r = apply(r); g = apply(g); b = apply(b);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// CurvesNode
// ============================================================================

CurvesNode::CurvesNode() {
    add_input({"curve_r", "Red Curve",    ValueType::String, NodeValue(ValueType::String, std::string("")), false, true, false});
    add_input({"curve_g", "Green Curve",  ValueType::String, NodeValue(ValueType::String, std::string("")), false, true, false});
    add_input({"curve_b", "Blue Curve",   ValueType::String, NodeValue(ValueType::String, std::string("")), false, true, false});
    add_input({"curve_m", "Master Curve", ValueType::String, NodeValue(ValueType::String, std::string("")), false, true, false});
}

NodePtr CurvesNode::copy() const { return std::make_shared<CurvesNode>(); }

void CurvesNode::value(const NodeValueTable& input_values,
                        const NodeGlobals& globals,
                        NodeValueTable& output) const {
    // Build 256-entry LUT from curve control points string "x1:y1,x2:y2,..."
    auto build_lut = [](const std::string& curve_data) -> std::array<f32, 256> {
        std::array<f32, 256> lut;
        // Default: identity
        for (i32 i = 0; i < 256; ++i) lut[i] = static_cast<f32>(i) / 255.0f;
        if (curve_data.empty()) return lut;

        // Parse control points
        std::vector<f32> xs, ys;
        std::istringstream stream(curve_data);
        std::string token;
        while (std::getline(stream, token, ',')) {
            auto colon = token.find(':');
            if (colon == std::string::npos) continue;
            try {
                f32 x = std::stof(token.substr(0, colon));
                f32 y = std::stof(token.substr(colon + 1));
                xs.push_back(fx::clampf(x, 0.0f, 1.0f));
                ys.push_back(fx::clampf(y, 0.0f, 1.0f));
            } catch (...) { continue; }
        }
        if (xs.size() < 2) return lut;

        // Build cubic spline from control points
        fx::CubicSpline spline;
        spline.build(xs, ys);

        // Evaluate spline into 256-entry LUT
        for (i32 i = 0; i < 256; ++i) {
            f32 t = static_cast<f32>(i) / 255.0f;
            lut[i] = fx::clampf(spline.evaluate(t), 0.0f, 1.0f);
        }
        return lut;
    };

    auto lut_r = build_lut(read_str(this, "curve_r", ""));
    auto lut_g = build_lut(read_str(this, "curve_g", ""));
    auto lut_b = build_lut(read_str(this, "curve_b", ""));
    auto lut_m = build_lut(read_str(this, "curve_m", ""));

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 w, i32 h) {
        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            auto lookup = [](const std::array<f32,256>& lut, f32 v) -> f32 {
                i32 idx = static_cast<i32>(fx::clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f);
                return lut[idx];
            };
            r = lookup(lut_m, lookup(lut_r, r));
            g = lookup(lut_m, lookup(lut_g, g));
            b = lookup(lut_m, lookup(lut_b, b));
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// HueSaturationNode
// ============================================================================

HueSaturationNode::HueSaturationNode() {
    add_input({"hue_shift",  "Hue",        ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"saturation", "Saturation", ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"lightness",  "Lightness",  ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
}

NodePtr HueSaturationNode::copy() const { return std::make_shared<HueSaturationNode>(); }

void HueSaturationNode::value(const NodeValueTable& input_values,
                               const NodeGlobals& globals,
                               NodeValueTable& output) const {
    f32 hue_shift = read_f32(this, "hue_shift", 0.0f) / 360.0f; // [-180,180] -> [0,1] range
    f32 sat_shift = read_f32(this, "saturation", 0.0f);
    f32 lit_shift = read_f32(this, "lightness", 0.0f);

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 w, i32 h) {
        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            f32 hh, ss, ll;
            fx::rgb_to_hsl(r, g, b, hh, ss, ll);
            hh += hue_shift;
            if (hh < 0.0f) hh += 1.0f;
            if (hh > 1.0f) hh -= 1.0f;
            ss = fx::clampf(ss + sat_shift, 0.0f, 1.0f);
            ll = fx::clampf(ll + lit_shift, 0.0f, 1.0f);
            fx::hsl_to_rgb(hh, ss, ll, r, g, b);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// ColorBalanceNode (Lift/Gamma/Gain)
// ============================================================================

ColorBalanceNode::ColorBalanceNode() {
    add_input({"lift",  "Lift",  ValueType::Vec3, NodeValue(ValueType::Vec3, std::array<f32,3>{0,0,0}), false, true, false});
    add_input({"gamma", "Gamma", ValueType::Vec3, NodeValue(ValueType::Vec3, std::array<f32,3>{1,1,1}), false, true, false});
    add_input({"gain",  "Gain",  ValueType::Vec3, NodeValue(ValueType::Vec3, std::array<f32,3>{1,1,1}), false, true, false});
}

NodePtr ColorBalanceNode::copy() const { return std::make_shared<ColorBalanceNode>(); }

void ColorBalanceNode::value(const NodeValueTable& input_values,
                              const NodeGlobals& globals,
                              NodeValueTable& output) const {
    auto read_vec3 = [this](const char* id, std::array<f32,3> def) -> std::array<f32,3> {
        try { auto v = get_value(id); if (!v.is_null()) return v.get<std::array<f32,3>>(); } catch (...) {}
        return def;
    };

    auto lift  = read_vec3("lift",  {0,0,0});
    auto gamma = read_vec3("gamma", {1,1,1});
    auto gain  = read_vec3("gain",  {1,1,1});

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 w, i32 h) {
        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            auto apply = [](f32 v, f32 li, f32 ga, f32 gn) -> f32 {
                f32 x = gn * std::pow(li * (1.0f - v) + v, (ga != 0.0f) ? 1.0f / ga : 1.0f);
                return fx::clampf(x, 0.0f, 1.0f);
            };
            r = apply(r, lift[0], gamma[0], gain[0]);
            g = apply(g, lift[1], gamma[1], gain[1]);
            b = apply(b, lift[2], gamma[2], gain[2]);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// ExposureNode
// ============================================================================

ExposureNode::ExposureNode() {
    add_input({"exposure", "Exposure", ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"offset",   "Offset",   ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"gamma",    "Gamma",    ValueType::Float, NodeValue(ValueType::Float, 1.0f), false, true, false});
}

NodePtr ExposureNode::copy() const { return std::make_shared<ExposureNode>(); }

void ExposureNode::value(const NodeValueTable& input_values,
                          const NodeGlobals& globals,
                          NodeValueTable& output) const {
    f32 exposure = fx::clampf(read_f32(this, "exposure", 0.0f), -10.0f, 10.0f);
    f32 offset   = fx::clampf(read_f32(this, "offset", 0.0f), -0.5f, 0.5f);
    f32 gamma    = fx::clampf(read_f32(this, "gamma", 1.0f), 0.1f, 10.0f);
    f32 inv_gamma = 1.0f / gamma;
    f32 exp_mul   = std::pow(2.0f, exposure);

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 w, i32 h) {
        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            auto apply = [&](f32 v) -> f32 {
                return fx::clampf(std::pow(std::max(v * exp_mul + offset, 0.0f), inv_gamma), 0.0f, 1.0f);
            };
            r = apply(r); g = apply(g); b = apply(b);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// WhiteBalanceNode
// ============================================================================

WhiteBalanceNode::WhiteBalanceNode() {
    add_input({"temperature", "Temperature", ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"tint",        "Tint",        ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
}

NodePtr WhiteBalanceNode::copy() const { return std::make_shared<WhiteBalanceNode>(); }

void WhiteBalanceNode::value(const NodeValueTable& input_values,
                              const NodeGlobals& globals,
                              NodeValueTable& output) const {
    f32 temperature = fx::clampf(read_f32(this, "temperature", 0.0f), -100.0f, 100.0f);
    f32 tint        = fx::clampf(read_f32(this, "tint", 0.0f), -100.0f, 100.0f);

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 w, i32 h) {
        f32 r_scale = 1.0f + temperature * 0.005f;
        f32 b_scale = 1.0f - temperature * 0.005f;
        f32 g_scale = 1.0f + tint * 0.005f;
        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            r = fx::clampf(r * r_scale, 0.0f, 1.0f);
            g = fx::clampf(g * g_scale, 0.0f, 1.0f);
            b = fx::clampf(b * b_scale, 0.0f, 1.0f);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// ChannelMixerNode
// ============================================================================

ChannelMixerNode::ChannelMixerNode() {
    add_input({"rr", "Red-Red",     ValueType::Float, NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"rg", "Red-Green",   ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"rb", "Red-Blue",    ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"gr", "Green-Red",   ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"gg", "Green-Green", ValueType::Float, NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"gb", "Green-Blue",  ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"br", "Blue-Red",    ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"bg", "Blue-Green",  ValueType::Float, NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"bb", "Blue-Blue",   ValueType::Float, NodeValue(ValueType::Float, 1.0f), false, true, false});
}

NodePtr ChannelMixerNode::copy() const { return std::make_shared<ChannelMixerNode>(); }

void ChannelMixerNode::value(const NodeValueTable& input_values,
                              const NodeGlobals& globals,
                              NodeValueTable& output) const {
    f32 mat[9] = {
        read_f32(this, "rr", 1.0f), read_f32(this, "rg", 0.0f), read_f32(this, "rb", 0.0f),
        read_f32(this, "gr", 0.0f), read_f32(this, "gg", 1.0f), read_f32(this, "gb", 0.0f),
        read_f32(this, "br", 0.0f), read_f32(this, "bg", 0.0f), read_f32(this, "bb", 1.0f),
    };

    // Copy into a std::array for safe lambda capture
    std::array<f32, 9> m;
    std::copy(mat, mat + 9, m.begin());

    GenerateJobData job_data;
    job_data.process_fn = [=](f32* data, i32 w, i32 h) {
        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            fx::mat3_apply(m.data(), r, g, b);
            r = fx::clampf(r, 0.0f, 1.0f);
            g = fx::clampf(g, 0.0f, 1.0f);
            b = fx::clampf(b, 0.0f, 1.0f);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// LUTNode - .cube 3D LUT loader with trilinear interpolation
// ============================================================================

LUTNode::LUTNode() {
    add_input({"lut_path", "LUT File", ValueType::String, NodeValue(ValueType::String, std::string("")), false, true, false});
}

NodePtr LUTNode::copy() const { return std::make_shared<LUTNode>(); }

void LUTNode::value(const NodeValueTable& input_values,
                     const NodeGlobals& globals,
                     NodeValueTable& output) const {
    std::string lut_path = read_str(this, "lut_path", "");

    // Parse .cube file into a shared LUT data structure
    struct LUT3D {
        i32 size = 0;
        f32 domain_min[3] = {0.0f, 0.0f, 0.0f};
        f32 domain_max[3] = {1.0f, 1.0f, 1.0f};
        std::vector<f32> data; // size^3 * 3 floats (RGB triplets)
    };

    auto lut = std::make_shared<LUT3D>();

    if (!lut_path.empty()) {
        std::ifstream file(lut_path);
        if (file.is_open()) {
            std::string line;
            std::vector<f32> rgb_data;
            i32 lut_size = 0;

            while (std::getline(file, line)) {
                // Skip empty lines and comments
                if (line.empty() || line[0] == '#') continue;

                // Strip leading whitespace
                auto pos = line.find_first_not_of(" \t\r\n");
                if (pos == std::string::npos) continue;
                line = line.substr(pos);

                if (line.rfind("TITLE", 0) == 0) continue;

                if (line.rfind("LUT_3D_SIZE", 0) == 0) {
                    std::istringstream iss(line.substr(11));
                    iss >> lut_size;
                    continue;
                }
                if (line.rfind("DOMAIN_MIN", 0) == 0) {
                    std::istringstream iss(line.substr(10));
                    iss >> lut->domain_min[0] >> lut->domain_min[1] >> lut->domain_min[2];
                    continue;
                }
                if (line.rfind("DOMAIN_MAX", 0) == 0) {
                    std::istringstream iss(line.substr(10));
                    iss >> lut->domain_max[0] >> lut->domain_max[1] >> lut->domain_max[2];
                    continue;
                }

                // Try to parse as RGB triplet
                std::istringstream iss(line);
                f32 rv, gv, bv;
                if (iss >> rv >> gv >> bv) {
                    rgb_data.push_back(rv);
                    rgb_data.push_back(gv);
                    rgb_data.push_back(bv);
                }
            }

            if (lut_size > 0 && static_cast<i32>(rgb_data.size()) == lut_size * lut_size * lut_size * 3) {
                lut->size = lut_size;
                lut->data = std::move(rgb_data);
            }
        }
    }

    GenerateJobData job_data;
    job_data.process_fn = [lut](f32* data, i32 w, i32 h) {
        if (lut->size < 2 || lut->data.empty()) return; // pass through

        i32 N = lut->size;
        f32 Nf = static_cast<f32>(N - 1);

        // Helper to index into the LUT: data[(b*N*N + g*N + r)*3 + channel]
        auto lut_sample = [&](i32 ri, i32 gi, i32 bi, i32 ch) -> f32 {
            i64 idx = (static_cast<i64>(bi) * N * N + static_cast<i64>(gi) * N + ri) * 3 + ch;
            return lut->data[idx];
        };

        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            // Normalize to domain
            f32 rn = fx::clampf((r - lut->domain_min[0]) / (lut->domain_max[0] - lut->domain_min[0]), 0.0f, 1.0f) * Nf;
            f32 gn = fx::clampf((g - lut->domain_min[1]) / (lut->domain_max[1] - lut->domain_min[1]), 0.0f, 1.0f) * Nf;
            f32 bn = fx::clampf((b - lut->domain_min[2]) / (lut->domain_max[2] - lut->domain_min[2]), 0.0f, 1.0f) * Nf;

            i32 r0 = std::min(static_cast<i32>(rn), N - 2);
            i32 g0 = std::min(static_cast<i32>(gn), N - 2);
            i32 b0 = std::min(static_cast<i32>(bn), N - 2);
            i32 r1 = r0 + 1, g1 = g0 + 1, b1 = b0 + 1;

            f32 fr = rn - static_cast<f32>(r0);
            f32 fg = gn - static_cast<f32>(g0);
            f32 fb = bn - static_cast<f32>(b0);

            // Trilinear interpolation per output channel
            f32 out[3];
            for (i32 ch = 0; ch < 3; ++ch) {
                f32 c000 = lut_sample(r0, g0, b0, ch);
                f32 c100 = lut_sample(r1, g0, b0, ch);
                f32 c010 = lut_sample(r0, g1, b0, ch);
                f32 c110 = lut_sample(r1, g1, b0, ch);
                f32 c001 = lut_sample(r0, g0, b1, ch);
                f32 c101 = lut_sample(r1, g0, b1, ch);
                f32 c011 = lut_sample(r0, g1, b1, ch);
                f32 c111 = lut_sample(r1, g1, b1, ch);

                f32 c00 = c000 + (c100 - c000) * fr;
                f32 c10 = c010 + (c110 - c010) * fr;
                f32 c01 = c001 + (c101 - c001) * fr;
                f32 c11 = c011 + (c111 - c011) * fr;

                f32 c0 = c00 + (c10 - c00) * fg;
                f32 c1 = c01 + (c11 - c01) * fg;

                out[ch] = c0 + (c1 - c0) * fb;
            }

            r = fx::clampf(out[0], 0.0f, 1.0f);
            g = fx::clampf(out[1], 0.0f, 1.0f);
            b = fx::clampf(out[2], 0.0f, 1.0f);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
