#include "hola/color/color_grading.h"

#include "hola/algo/interpolation.h"
#include "hola/algo/statistics.h"
#include "hola/effects/effects_common.h"

#include <algorithm>
#include <any>
#include <array>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

namespace hola {

namespace {

constexpr f32 kPi = 3.14159265358979323846f;
constexpr f32 kEpsilon = 1.0e-6f;

f32 clamp_unit(f32 value) {
    return std::clamp(value, 0.0f, 1.0f);
}

f32 wrap_unit(f32 value) {
    value = std::fmod(value, 1.0f);
    if (value < 0.0f) {
        value += 1.0f;
    }
    return value;
}

bool near(f32 a, f32 b, f32 epsilon = 1.0e-5f) {
    return std::abs(a - b) <= epsilon;
}

i32 curve_index(GradingCurve::Channel channel) {
    return static_cast<i32>(channel);
}

ColorWheelParams make_additive_wheel(f32 r, f32 g, f32 b) {
    const f32 average = (r + g + b) / 3.0f;

    ColorWheelParams wheel;
    wheel.r = r - average;
    wheel.g = g - average;
    wheel.b = b - average;
    wheel.master = 1.0f + average;
    return wheel;
}

ColorWheelParams make_multiplicative_wheel(f32 r, f32 g, f32 b) {
    const f32 average = (r + g + b) / 3.0f;

    ColorWheelParams wheel;
    wheel.r = r - average;
    wheel.g = g - average;
    wheel.b = b - average;
    wheel.master = average;
    return wheel;
}

std::array<f32, 3> additive_channels(const ColorWheelParams& wheel) {
    const f32 base = wheel.master - 1.0f;
    return {base + wheel.r, base + wheel.g, base + wheel.b};
}

std::array<f32, 3> multiplicative_channels(const ColorWheelParams& wheel, f32 minimum = 1.0e-3f) {
    return {
        std::max(minimum, wheel.master + wheel.r),
        std::max(minimum, wheel.master + wheel.g),
        std::max(minimum, wheel.master + wheel.b),
    };
}

bool additive_identity(const ColorWheelParams& wheel) {
    return near(wheel.r, 0.0f) && near(wheel.g, 0.0f) && near(wheel.b, 0.0f) &&
           near(wheel.master, 1.0f);
}

bool multiplicative_identity(const ColorWheelParams& wheel) {
    return near(wheel.r, 0.0f) && near(wheel.g, 0.0f) && near(wheel.b, 0.0f) &&
           near(wheel.master, 1.0f);
}

void preserve_luminance(f32& r, f32& g, f32& b, f32 original_luma, f32 mix) {
    mix = clamp_unit(mix);
    if (mix <= kEpsilon) {
        return;
    }

    const f32 current_luma = fx::luminance(r, g, b);
    const f32 target_luma = algo::lerpf(current_luma, original_luma, mix);

    if (current_luma > kEpsilon) {
        const f32 scale = target_luma / current_luma;
        r *= scale;
        g *= scale;
        b *= scale;
    } else {
        r += target_luma;
        g += target_luma;
        b += target_luma;
    }
}

void recover_extremes(f32& r, f32& g, f32& b, f32 shadow_recovery, f32 highlight_recovery) {
    shadow_recovery = clamp_unit(shadow_recovery);
    highlight_recovery = clamp_unit(highlight_recovery);

    f32 luma = fx::luminance(r, g, b);

    const f32 shadow_weight = shadow_recovery * (1.0f - fx::smoothstep(0.0f, 0.35f, luma));
    if (shadow_weight > kEpsilon) {
        const f32 lifted_luma = std::sqrt(std::max(luma, 0.0f));
        preserve_luminance(r, g, b, algo::lerpf(luma, lifted_luma, shadow_weight), 1.0f);
        luma = fx::luminance(r, g, b);
    }

    const f32 highlight_weight = highlight_recovery * fx::smoothstep(0.6f, 1.0f, luma);
    if (highlight_weight > kEpsilon) {
        const f32 compressed_luma = luma / (1.0f + std::max(0.0f, luma - 1.0f) * 2.0f);
        preserve_luminance(r, g, b, algo::lerpf(luma, compressed_luma, highlight_weight), 1.0f);
    }
}

void apply_primary_grade(const PrimaryGradeParams& params, f32& r, f32& g, f32& b) {
    if (params.is_identity()) {
        return;
    }

    const f32 original_luma = fx::luminance(r, g, b);
    const auto lift = additive_channels(params.lift);
    const auto gamma = multiplicative_channels(params.gamma);
    const auto gain = multiplicative_channels(params.gain);
    const auto offset = additive_channels(params.offset);

    auto grade_channel = [](f32 value, f32 lift_term, f32 gamma_term, f32 gain_term, f32 offset_term) {
        value += lift_term * (1.0f - value);
        value = std::max(value, 0.0f);
        value = std::pow(value, 1.0f / std::max(gamma_term, 1.0e-3f));
        return value * gain_term + offset_term;
    };

    r = grade_channel(r, lift[0], gamma[0], gain[0], offset[0]);
    g = grade_channel(g, lift[1], gamma[1], gain[1], offset[1]);
    b = grade_channel(b, lift[2], gamma[2], gain[2], offset[2]);

    if (!near(params.contrast, 1.0f)) {
        r = (r - params.pivot) * params.contrast + params.pivot;
        g = (g - params.pivot) * params.contrast + params.pivot;
        b = (b - params.pivot) * params.contrast + params.pivot;
    }

    if (!near(params.temperature, 0.0f) || !near(params.tint, 0.0f)) {
        const f32 temperature = params.temperature * 0.0025f;
        const f32 tint = params.tint * 0.0020f;
        r += temperature;
        g += tint;
        b -= temperature;
    }

    if (!near(params.hue_shift, 0.0f) || !near(params.saturation, 1.0f)) {
        f32 h = 0.0f;
        f32 s = 0.0f;
        f32 l = 0.0f;
        fx::rgb_to_hsl(clamp_unit(r), clamp_unit(g), clamp_unit(b), h, s, l);
        h = wrap_unit(h + params.hue_shift / 360.0f);
        s = clamp_unit(s * params.saturation);
        fx::hsl_to_rgb(h, s, l, r, g, b);
    }

    preserve_luminance(r, g, b, original_luma, params.luminance_mix);
    recover_extremes(r, g, b, params.shadow_recovery, params.highlight_recovery);

    r = clamp_unit(r);
    g = clamp_unit(g);
    b = clamp_unit(b);
}

void apply_log_grade(const LogGradeParams& params, f32& r, f32& g, f32& b) {
    if (params.is_identity()) {
        return;
    }

    const auto shadow = additive_channels(params.shadow);
    const auto midtone = additive_channels(params.midtone);
    const auto highlight = additive_channels(params.highlight);
    const auto offset = additive_channels(params.offset);

    const f32 luma = clamp_unit(fx::luminance(r, g, b));
    const f32 shadow_edge = std::min(params.low_range + 0.25f, params.high_range);
    const f32 highlight_edge = std::max(params.high_range - 0.25f, params.low_range);

    const f32 shadow_weight = 1.0f - fx::smoothstep(params.low_range, shadow_edge, luma);
    const f32 highlight_weight = fx::smoothstep(highlight_edge, params.high_range + 0.25f, luma);
    const f32 midtone_weight = clamp_unit(1.0f - std::max(shadow_weight, highlight_weight));
    const f32 detail = 1.0f + (params.mid_detail / 100.0f) * 0.5f * midtone_weight;

    auto log_channel = [&](f32 value, f32 shadow_term, f32 mid_term, f32 highlight_term, f32 offset_term) {
        value += shadow_term * shadow_weight;
        value += mid_term * midtone_weight;
        value += highlight_term * highlight_weight;
        value += offset_term;
        return value;
    };

    r = log_channel(r, shadow[0], midtone[0], highlight[0], offset[0]);
    g = log_channel(g, shadow[1], midtone[1], highlight[1], offset[1]);
    b = log_channel(b, shadow[2], midtone[2], highlight[2], offset[2]);

    const f32 adjusted_luma = fx::luminance(r, g, b);
    r = adjusted_luma + (r - adjusted_luma) * detail;
    g = adjusted_luma + (g - adjusted_luma) * detail;
    b = adjusted_luma + (b - adjusted_luma) * detail;

    if (!near(params.contrast, 1.0f)) {
        r = (r - params.pivot) * params.contrast + params.pivot;
        g = (g - params.pivot) * params.contrast + params.pivot;
        b = (b - params.pivot) * params.contrast + params.pivot;
    }

    if (!near(params.saturation, 1.0f)) {
        const f32 sat_luma = fx::luminance(r, g, b);
        r = sat_luma + (r - sat_luma) * params.saturation;
        g = sat_luma + (g - sat_luma) * params.saturation;
        b = sat_luma + (b - sat_luma) * params.saturation;
    }

    r = clamp_unit(r);
    g = clamp_unit(g);
    b = clamp_unit(b);
}

void apply_curves(const GradingCurve& curves, f32& r, f32& g, f32& b) {
    r = curves.evaluate(GradingCurve::Channel::Red, r);
    g = curves.evaluate(GradingCurve::Channel::Green, g);
    b = curves.evaluate(GradingCurve::Channel::Blue, b);

    r = curves.evaluate(GradingCurve::Channel::Master, r);
    g = curves.evaluate(GradingCurve::Channel::Master, g);
    b = curves.evaluate(GradingCurve::Channel::Master, b);

    r = clamp_unit(r);
    g = clamp_unit(g);
    b = clamp_unit(b);
}

f32 band_mask(f32 value, f32 low, f32 high, f32 soft_low, f32 soft_high) {
    if (low > high) {
        std::swap(low, high);
    }

    if (value < low) {
        if (soft_low <= kEpsilon) {
            return 0.0f;
        }
        return clamp_unit((value - (low - soft_low)) / soft_low);
    }

    if (value > high) {
        if (soft_high <= kEpsilon) {
            return 0.0f;
        }
        return clamp_unit(((high + soft_high) - value) / soft_high);
    }

    return 1.0f;
}

f32 mask_from_signed_distance(f32 signed_distance, f32 softness) {
    if (softness <= kEpsilon) {
        return signed_distance <= 0.0f ? 1.0f : 0.0f;
    }
    return 1.0f - fx::smoothstep(-softness, softness, signed_distance);
}

f32 point_segment_distance(f32 px, f32 py, f32 ax, f32 ay, f32 bx, f32 by) {
    const f32 vx = bx - ax;
    const f32 vy = by - ay;
    const f32 len2 = vx * vx + vy * vy;

    if (len2 <= kEpsilon) {
        return std::hypot(px - ax, py - ay);
    }

    const f32 t = clamp_unit(((px - ax) * vx + (py - ay) * vy) / len2);
    const f32 cx = ax + vx * t;
    const f32 cy = ay + vy * t;
    return std::hypot(px - cx, py - cy);
}

bool point_in_polygon(const std::vector<std::pair<f32, f32>>& vertices, f32 px, f32 py) {
    bool inside = false;
    const size_t count = vertices.size();

    for (size_t i = 0, j = count - 1; i < count; j = i++) {
        const auto& a = vertices[i];
        const auto& b = vertices[j];

        const bool intersects =
            ((a.second > py) != (b.second > py)) &&
            (px < (b.first - a.first) * (py - a.second) /
                      ((b.second - a.second) == 0.0f ? 1.0e-6f : (b.second - a.second)) +
                  a.first);

        if (intersects) {
            inside = !inside;
        }
    }

    return inside;
}

BufferPtr extract_buffer(const NodeValue& value) {
    if (const auto* buffer = std::any_cast<BufferPtr>(&value.data)) {
        return *buffer;
    }

    if (const auto* job = std::any_cast<RenderJob>(&value.data)) {
        if (job->type == JobType::Generate) {
            if (const auto* generate = std::any_cast<GenerateJobData>(&job->data)) {
                return generate->input_buffer;
            }
        }
    }

    return {};
}

BufferPtr read_source_buffer(const NodeValueTable& input_values) {
    const std::array<const char*, 3> keys = {"source._output", "source", "source._job"};

    for (const char* key : keys) {
        BufferPtr buffer = extract_buffer(input_values.get(key));
        if (buffer) {
            return buffer;
        }
    }

    return {};
}

GradeLayer make_default_layer(const std::string& name) {
    GradeLayer layer;
    layer.name = name;
    layer.reset();
    return layer;
}

GradeVersion make_default_version(const std::string& name) {
    GradeVersion version;
    version.name = name;
    version.layers.push_back(make_default_layer("Grade 1"));
    return version;
}

void apply_layer(const GradeLayer& layer, f32 x_norm, f32 y_norm, f32& r, f32& g, f32& b) {
    if (!layer.enabled) {
        return;
    }

    f32 mask = clamp_unit(layer.mix);
    if (mask <= kEpsilon) {
        return;
    }

    if (layer.qualifier_enabled) {
        f32 h = 0.0f;
        f32 s = 0.0f;
        f32 l = 0.0f;
        fx::rgb_to_hsl(clamp_unit(r), clamp_unit(g), clamp_unit(b), h, s, l);
        mask *= layer.qualifier.qualify(h, s, l);
    }

    if (layer.window_enabled) {
        mask *= layer.window.evaluate(x_norm, y_norm);
    }

    mask = clamp_unit(mask);
    if (mask <= kEpsilon) {
        return;
    }

    f32 graded_r = r;
    f32 graded_g = g;
    f32 graded_b = b;

    apply_primary_grade(layer.primary, graded_r, graded_g, graded_b);
    apply_log_grade(layer.log, graded_r, graded_g, graded_b);
    apply_curves(layer.curves, graded_r, graded_g, graded_b);

    r = clamp_unit(algo::lerpf(r, graded_r, mask));
    g = clamp_unit(algo::lerpf(g, graded_g, mask));
    b = clamp_unit(algo::lerpf(b, graded_b, mask));
}

} // namespace

ColorWheelParams ColorWheelParams::from_wheel(f32 angle, f32 radius, f32 master) {
    const f32 radians = angle * kPi / 180.0f;
    radius = std::max(radius, 0.0f);

    ColorWheelParams wheel;
    wheel.r = radius * std::cos(radians);
    wheel.g = radius * std::cos(radians - 2.0f * kPi / 3.0f);
    wheel.b = radius * std::cos(radians + 2.0f * kPi / 3.0f);
    wheel.master = std::clamp(master, 0.0f, 2.0f);
    return wheel;
}

void PrimaryGradeParams::reset() {
    lift = {};
    gamma = {};
    gain = {};
    offset = {};
    contrast = 1.0f;
    pivot = 0.435f;
    saturation = 1.0f;
    hue_shift = 0.0f;
    luminance_mix = 1.0f;
    temperature = 0.0f;
    tint = 0.0f;
    highlight_recovery = 0.0f;
    shadow_recovery = 0.0f;
}

bool PrimaryGradeParams::is_identity() const {
    return additive_identity(lift) &&
           multiplicative_identity(gamma) &&
           multiplicative_identity(gain) &&
           additive_identity(offset) &&
           near(contrast, 1.0f) &&
           near(pivot, 0.435f) &&
           near(saturation, 1.0f) &&
           near(hue_shift, 0.0f) &&
           near(luminance_mix, 1.0f) &&
           near(temperature, 0.0f) &&
           near(tint, 0.0f) &&
           near(highlight_recovery, 0.0f) &&
           near(shadow_recovery, 0.0f);
}

void LogGradeParams::reset() {
    shadow = {};
    midtone = {};
    highlight = {};
    offset = {};
    low_range = 0.0f;
    high_range = 0.55f;
    mid_detail = 0.0f;
    contrast = 1.0f;
    pivot = 0.435f;
    saturation = 1.0f;
}

bool LogGradeParams::is_identity() const {
    return additive_identity(shadow) &&
           additive_identity(midtone) &&
           additive_identity(highlight) &&
           additive_identity(offset) &&
           near(low_range, 0.0f) &&
           near(high_range, 0.55f) &&
           near(mid_detail, 0.0f) &&
           near(contrast, 1.0f) &&
           near(pivot, 0.435f) &&
           near(saturation, 1.0f);
}

GradingCurve::GradingCurve() {
    reset_all();
}

void GradingCurve::add_point(Channel channel, f32 x, f32 y) {
    const i32 index = curve_index(channel);
    if (index < 0 || index >= static_cast<i32>(channels_.size())) {
        return;
    }

    auto& control_points = channels_[index];
    const ControlPoint point{clamp_unit(x), clamp_unit(y)};
    constexpr f32 kDuplicateEpsilon = 1.0e-4f;

    auto it = std::lower_bound(
        control_points.begin(),
        control_points.end(),
        point.x,
        [](const ControlPoint& control, f32 value) { return control.x < value; });

    if (it != control_points.end() && std::abs(it->x - point.x) <= kDuplicateEpsilon) {
        it->y = point.y;
        return;
    }

    if (it != control_points.begin()) {
        auto prev = std::prev(it);
        if (std::abs(prev->x - point.x) <= kDuplicateEpsilon) {
            prev->y = point.y;
            return;
        }
    }

    control_points.insert(it, point);
}

void GradingCurve::remove_point(Channel channel, i32 index) {
    const i32 channel_index = curve_index(channel);
    if (channel_index < 0 || channel_index >= static_cast<i32>(channels_.size())) {
        return;
    }

    auto& control_points = channels_[channel_index];
    if (control_points.size() <= 2 || index <= 0 ||
        index >= static_cast<i32>(control_points.size()) - 1) {
        return;
    }

    control_points.erase(control_points.begin() + index);
}

void GradingCurve::move_point(Channel channel, i32 index, f32 x, f32 y) {
    const i32 channel_index = curve_index(channel);
    if (channel_index < 0 || channel_index >= static_cast<i32>(channels_.size())) {
        return;
    }

    auto& control_points = channels_[channel_index];
    if (index < 0 || index >= static_cast<i32>(control_points.size())) {
        return;
    }

    x = clamp_unit(x);
    y = clamp_unit(y);

    if (index == 0) {
        x = 0.0f;
    } else if (index == static_cast<i32>(control_points.size()) - 1) {
        x = 1.0f;
    } else {
        constexpr f32 kSpacing = 1.0e-4f;
        const f32 lower = control_points[index - 1].x + kSpacing;
        const f32 upper = control_points[index + 1].x - kSpacing;
        if (lower <= upper) {
            x = std::clamp(x, lower, upper);
        } else {
            x = (control_points[index - 1].x + control_points[index + 1].x) * 0.5f;
        }
    }

    control_points[index] = {x, y};
}

const std::vector<GradingCurve::ControlPoint>& GradingCurve::points(Channel channel) const {
    static const std::vector<ControlPoint> empty;
    const i32 index = curve_index(channel);
    if (index < 0 || index >= static_cast<i32>(channels_.size())) {
        return empty;
    }
    return channels_[index];
}

f32 GradingCurve::evaluate(Channel channel, f32 input) const {
    const i32 index = curve_index(channel);
    if (index < 0 || index >= static_cast<i32>(channels_.size())) {
        return clamp_unit(input);
    }
    return clamp_unit(cubic_interpolate(channels_[index], clamp_unit(input)));
}

std::vector<f32> GradingCurve::generate_lut(Channel channel, i32 size) const {
    size = std::max(size, 2);
    std::vector<f32> lut(static_cast<size_t>(size));
    for (i32 i = 0; i < size; ++i) {
        const f32 x = static_cast<f32>(i) / static_cast<f32>(size - 1);
        lut[static_cast<size_t>(i)] = evaluate(channel, x);
    }
    return lut;
}

void GradingCurve::reset(Channel channel) {
    const i32 index = curve_index(channel);
    if (index < 0 || index >= static_cast<i32>(channels_.size())) {
        return;
    }
    channels_[index] = {{0.0f, 0.0f}, {1.0f, 1.0f}};
}

void GradingCurve::reset_all() {
    for (i32 i = 0; i < static_cast<i32>(channels_.size()); ++i) {
        reset(static_cast<Channel>(i));
    }
}

f32 GradingCurve::cubic_interpolate(const std::vector<ControlPoint>& control_points, f32 x) const {
    if (control_points.empty()) {
        return x;
    }

    if (control_points.size() == 1) {
        return control_points.front().y;
    }

    if (x <= control_points.front().x) {
        return control_points.front().y;
    }

    if (x >= control_points.back().x) {
        return control_points.back().y;
    }

    std::vector<f32> xs;
    std::vector<f32> ys;
    xs.reserve(control_points.size());
    ys.reserve(control_points.size());

    for (const auto& point : control_points) {
        if (!xs.empty() && std::abs(xs.back() - point.x) <= 1.0e-5f) {
            ys.back() = point.y;
            continue;
        }
        xs.push_back(point.x);
        ys.push_back(point.y);
    }

    if (xs.size() < 2) {
        return ys.empty() ? x : ys.front();
    }

    algo::NaturalCubicSpline spline;
    spline.build(xs, ys);
    return spline.evaluate(x);
}

f32 HSLQualifier::qualify(f32 h, f32 s, f32 l) const {
    const f32 hue_center_unit = wrap_unit(hue_center / 360.0f);
    const f32 hue_half_width = std::max(hue_width, 0.0f) / 720.0f;
    const f32 hue_soft_unit = std::max(hue_soft, 0.0f) / 360.0f;
    const f32 hue_value = wrap_unit(h);
    const f32 raw_distance = std::abs(hue_value - hue_center_unit);
    const f32 hue_distance = std::min(raw_distance, 1.0f - raw_distance);

    f32 hue_mask = 1.0f;
    if (hue_distance > hue_half_width) {
        if (hue_soft_unit <= kEpsilon || hue_distance >= hue_half_width + hue_soft_unit) {
            hue_mask = 0.0f;
        } else {
            hue_mask = 1.0f - (hue_distance - hue_half_width) / hue_soft_unit;
        }
    }

    const f32 sat_mask = band_mask(clamp_unit(s), clamp_unit(sat_low), clamp_unit(sat_high),
                                   clamp_unit(sat_soft_low), clamp_unit(sat_soft_high));
    const f32 lum_mask = band_mask(clamp_unit(l), clamp_unit(lum_low), clamp_unit(lum_high),
                                   clamp_unit(lum_soft_low), clamp_unit(lum_soft_high));

    f32 matte = clamp_unit(hue_mask * sat_mask * lum_mask);
    if (invert) {
        matte = 1.0f - matte;
    }
    return matte;
}

PowerWindow::PowerWindow() = default;

void PowerWindow::add_vertex(f32 x, f32 y) {
    vertices_.emplace_back(clamp_unit(x), clamp_unit(y));
}

void PowerWindow::remove_vertex(i32 index) {
    if (index < 0 || index >= static_cast<i32>(vertices_.size())) {
        return;
    }
    vertices_.erase(vertices_.begin() + index);
}

void PowerWindow::move_vertex(i32 index, f32 x, f32 y) {
    if (index < 0 || index >= static_cast<i32>(vertices_.size())) {
        return;
    }
    vertices_[index] = {clamp_unit(x), clamp_unit(y)};
}

f32 PowerWindow::evaluate(f32 px, f32 py) const {
    px = clamp_unit(px);
    py = clamp_unit(py);

    const f32 radians = rotation_ * kPi / 180.0f;
    const f32 cos_r = std::cos(radians);
    const f32 sin_r = std::sin(radians);
    const f32 dx = px - cx_;
    const f32 dy = py - cy_;

    const f32 local_x = dx * cos_r + dy * sin_r;
    const f32 local_y = -dx * sin_r + dy * cos_r;

    const f32 half_width = std::max(width_ * 0.5f, 1.0e-4f);
    const f32 half_height = std::max(height_ * 0.5f, 1.0e-4f);

    f32 mask = 0.0f;

    switch (shape_) {
    case Shape::Circle: {
        const f32 norm_x = local_x / half_width;
        const f32 norm_y = local_y / half_height;
        const f32 signed_distance = std::sqrt(norm_x * norm_x + norm_y * norm_y) - 1.0f;
        mask = mask_from_signed_distance(signed_distance, softness_);
        break;
    }

    case Shape::Rectangle: {
        const f32 norm_x = std::abs(local_x) / half_width;
        const f32 norm_y = std::abs(local_y) / half_height;
        const f32 signed_distance = std::max(norm_x, norm_y) - 1.0f;
        mask = mask_from_signed_distance(signed_distance, softness_);
        break;
    }

    case Shape::Gradient:
        mask = 1.0f - fx::smoothstep(-half_height, half_height, local_y);
        break;

    case Shape::Polygon: {
        if (vertices_.size() < 3) {
            mask = 0.0f;
            break;
        }

        bool inside = point_in_polygon(vertices_, px, py);
        f32 boundary_distance = 1.0f;

        for (size_t i = 0; i < vertices_.size(); ++i) {
            const auto& a = vertices_[i];
            const auto& b = vertices_[(i + 1) % vertices_.size()];
            boundary_distance = std::min(
                boundary_distance,
                point_segment_distance(px, py, a.first, a.second, b.first, b.second));
        }

        const f32 signed_distance = inside ? -boundary_distance : boundary_distance;
        mask = mask_from_signed_distance(signed_distance, std::max(softness_, 1.0e-4f));
        break;
    }

    case Shape::Curve: {
        if (vertices_.size() < 2) {
            mask = 0.0f;
            break;
        }

        f32 distance = 1.0f;
        for (size_t i = 1; i < vertices_.size(); ++i) {
            const auto& a = vertices_[i - 1];
            const auto& b = vertices_[i];
            distance = std::min(
                distance,
                point_segment_distance(px, py, a.first, a.second, b.first, b.second));
        }

        const f32 stroke_half_width = std::max(width_ * 0.5f, 1.0e-4f);
        mask = mask_from_signed_distance(
            distance - stroke_half_width,
            std::max(softness_ * stroke_half_width, 1.0e-4f));
        break;
    }
    }

    mask = clamp_unit(mask);
    if (inverted_) {
        mask = 1.0f - mask;
    }
    return mask;
}

void GradeLayer::reset() {
    enabled = true;
    mix = 1.0f;
    primary.reset();
    log.reset();
    curves.reset_all();
    qualifier = HSLQualifier{};
    qualifier_enabled = false;
    window = PowerWindow{};
    window_enabled = false;
}

ColorGradingNode::ColorGradingNode() {
    add_input({"source", "Source", ValueType::Texture, {}, false, false, true});
    versions_.push_back(make_default_version("Version 1"));
    current_version_ = 0;
}

NodePtr ColorGradingNode::copy() const {
    auto clone = std::make_shared<ColorGradingNode>();
    clone->versions_ = versions_;
    clone->current_version_ = current_version_;
    return clone;
}

void ColorGradingNode::value(
    const NodeValueTable& input_values,
    const NodeGlobals& globals,
    NodeValueTable& output) const {
    (void)globals;

    BufferPtr source = read_source_buffer(input_values);
    if (!source || versions_.empty() || current_version_ < 0 ||
        current_version_ >= static_cast<i32>(versions_.size())) {
        return;
    }

    GenerateJobData job_data;
    job_data.input_buffer = source;

    const GradeVersion version = versions_[current_version_];
    job_data.process_fn = [version](f32* data, i32 width, i32 height) {
        fx::for_each_pixel_xy(
            data,
            width,
            height,
            [&](i32 x, i32 y, f32& r, f32& g, f32& b, f32& a) {
                (void)a;

                const f32 x_norm = width > 1 ?
                    static_cast<f32>(x) / static_cast<f32>(width - 1) : 0.5f;
                const f32 y_norm = height > 1 ?
                    static_cast<f32>(y) / static_cast<f32>(height - 1) : 0.5f;

                for (const auto& layer : version.layers) {
                    apply_layer(layer, x_norm, y_norm, r, g, b);
                }
            });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

std::string ColorGradingNode::shader_code() const {
    return R"GLSL(
vec3 hola_apply_gain(vec3 color, vec3 gain) {
    return clamp(color * gain, 0.0, 1.0);
}

vec3 hola_apply_offset(vec3 color, vec3 offset) {
    return clamp(color + offset, 0.0, 1.0);
}
)GLSL";
}

GradeLayer& ColorGradingNode::add_layer(const std::string& name) {
    if (versions_.empty()) {
        versions_.push_back(make_default_version("Version 1"));
        current_version_ = 0;
    }

    auto& layers = versions_[current_version_].layers;
    const std::string layer_name =
        name.empty() ? ("Grade " + std::to_string(layers.size() + 1)) : name;

    layers.push_back(make_default_layer(layer_name));
    grade_changed();
    graph_changed();
    return layers.back();
}

void ColorGradingNode::remove_layer(i32 index) {
    if (versions_.empty() || current_version_ < 0 ||
        current_version_ >= static_cast<i32>(versions_.size())) {
        return;
    }

    auto& layers = versions_[current_version_].layers;
    if (layers.size() <= 1 || index < 0 || index >= static_cast<i32>(layers.size())) {
        return;
    }

    layers.erase(layers.begin() + index);
    grade_changed();
    graph_changed();
}

void ColorGradingNode::move_layer(i32 from, i32 to) {
    if (versions_.empty() || current_version_ < 0 ||
        current_version_ >= static_cast<i32>(versions_.size())) {
        return;
    }

    auto& layers = versions_[current_version_].layers;
    if (from < 0 || from >= static_cast<i32>(layers.size()) ||
        to < 0 || to >= static_cast<i32>(layers.size()) || from == to) {
        return;
    }

    GradeLayer moved = layers[static_cast<size_t>(from)];
    layers.erase(layers.begin() + from);
    layers.insert(layers.begin() + to, std::move(moved));
    grade_changed();
    graph_changed();
}

i32 ColorGradingNode::add_version(const std::string& name) {
    const std::string version_name =
        name.empty() ? ("Version " + std::to_string(versions_.size() + 1)) : name;
    versions_.push_back(make_default_version(version_name));
    grade_changed();
    graph_changed();
    return static_cast<i32>(versions_.size()) - 1;
}

void ColorGradingNode::remove_version(i32 index) {
    if (versions_.size() <= 1 || index < 0 || index >= static_cast<i32>(versions_.size())) {
        return;
    }

    versions_.erase(versions_.begin() + index);
    if (current_version_ >= static_cast<i32>(versions_.size())) {
        current_version_ = static_cast<i32>(versions_.size()) - 1;
    }
    current_version_ = std::max(current_version_, 0);
    grade_changed();
    graph_changed();
}

void ColorGradingNode::set_current_version(i32 index) {
    if (index < 0 || index >= static_cast<i32>(versions_.size()) || index == current_version_) {
        return;
    }

    current_version_ = index;
    grade_changed();
}

void ColorGradingNode::copy_grade_to(ColorGradingNode* target) const {
    if (!target) {
        return;
    }

    target->versions_ = versions_;
    target->current_version_ = std::clamp(
        current_version_,
        0,
        static_cast<i32>(target->versions_.empty() ? 0 : target->versions_.size() - 1));
    target->grade_changed();
    target->graph_changed();
}

void ColorGradingNode::reset_current() {
    if (versions_.empty()) {
        versions_.push_back(make_default_version("Version 1"));
        current_version_ = 0;
    }

    GradeVersion& version = versions_[current_version_];
    version.layers.clear();
    version.layers.push_back(make_default_layer("Grade 1"));
    grade_changed();
}

ColorMatcher::ColorStats ColorMatcher::analyze(const f32* rgba_data, i32 width, i32 height) {
    ColorStats stats{};
    if (!rgba_data || width <= 0 || height <= 0) {
        return stats;
    }

    const size_t pixel_count = static_cast<size_t>(width) * static_cast<size_t>(height);
    std::vector<f32> red(pixel_count);
    std::vector<f32> green(pixel_count);
    std::vector<f32> blue(pixel_count);

    for (size_t i = 0; i < pixel_count; ++i) {
        const f32 r = rgba_data[i * 4];
        const f32 g = rgba_data[i * 4 + 1];
        const f32 b = rgba_data[i * 4 + 2];

        red[i] = r;
        green[i] = g;
        blue[i] = b;

        const i32 r_bin = static_cast<i32>(clamp_unit(r) * 255.0f + 0.5f);
        const i32 g_bin = static_cast<i32>(clamp_unit(g) * 255.0f + 0.5f);
        const i32 b_bin = static_cast<i32>(clamp_unit(b) * 255.0f + 0.5f);

        ++stats.hist_r[static_cast<size_t>(std::clamp(r_bin, 0, 255))];
        ++stats.hist_g[static_cast<size_t>(std::clamp(g_bin, 0, 255))];
        ++stats.hist_b[static_cast<size_t>(std::clamp(b_bin, 0, 255))];
    }

    const std::span<const f32> red_span(red.data(), red.size());
    const std::span<const f32> green_span(green.data(), green.size());
    const std::span<const f32> blue_span(blue.data(), blue.size());

    stats.mean_r = static_cast<f32>(algo::mean(red_span));
    stats.mean_g = static_cast<f32>(algo::mean(green_span));
    stats.mean_b = static_cast<f32>(algo::mean(blue_span));

    stats.std_r = static_cast<f32>(std::sqrt(algo::variance_population(red_span)));
    stats.std_g = static_cast<f32>(std::sqrt(algo::variance_population(green_span)));
    stats.std_b = static_cast<f32>(std::sqrt(algo::variance_population(blue_span)));

    stats.median_r = static_cast<f32>(algo::median(red_span));
    stats.median_g = static_cast<f32>(algo::median(green_span));
    stats.median_b = static_cast<f32>(algo::median(blue_span));
    return stats;
}

PrimaryGradeParams ColorMatcher::match(const ColorStats& source, const ColorStats& target) {
    auto safe_div = [](f32 numerator, f32 denominator) {
        return denominator > 1.0e-6f ? numerator / denominator : 1.0f;
    };

    const f32 gain_r = safe_div(target.std_r, source.std_r);
    const f32 gain_g = safe_div(target.std_g, source.std_g);
    const f32 gain_b = safe_div(target.std_b, source.std_b);

    const f32 offset_r = target.mean_r - source.mean_r * gain_r;
    const f32 offset_g = target.mean_g - source.mean_g * gain_g;
    const f32 offset_b = target.mean_b - source.mean_b * gain_b;

    PrimaryGradeParams params;
    params.reset();
    params.gain = make_multiplicative_wheel(gain_r, gain_g, gain_b);
    params.offset = make_additive_wheel(offset_r, offset_g, offset_b);
    return params;
}

PrimaryGradeParams ColorMatcher::auto_white_balance(const f32* rgba_data, i32 width, i32 height) {
    PrimaryGradeParams params;
    params.reset();

    if (!rgba_data || width <= 0 || height <= 0) {
        return params;
    }

    const size_t pixel_count = static_cast<size_t>(width) * static_cast<size_t>(height);
    std::vector<std::pair<f32, size_t>> luminance_index(pixel_count);

    for (size_t i = 0; i < pixel_count; ++i) {
        const f32 r = rgba_data[i * 4];
        const f32 g = rgba_data[i * 4 + 1];
        const f32 b = rgba_data[i * 4 + 2];
        luminance_index[i] = {fx::luminance(r, g, b), i};
    }

    const size_t sample_count = std::max<size_t>(1, pixel_count / 20);
    std::partial_sort(
        luminance_index.begin(),
        luminance_index.begin() + sample_count,
        luminance_index.end(),
        [](const auto& lhs, const auto& rhs) { return lhs.first > rhs.first; });

    f32 sum_r = 0.0f;
    f32 sum_g = 0.0f;
    f32 sum_b = 0.0f;
    for (size_t i = 0; i < sample_count; ++i) {
        const size_t pixel = luminance_index[i].second;
        sum_r += rgba_data[pixel * 4];
        sum_g += rgba_data[pixel * 4 + 1];
        sum_b += rgba_data[pixel * 4 + 2];
    }

    const f32 avg_r = sum_r / static_cast<f32>(sample_count);
    const f32 avg_g = sum_g / static_cast<f32>(sample_count);
    const f32 avg_b = sum_b / static_cast<f32>(sample_count);
    const f32 gray = std::max((avg_r + avg_g + avg_b) / 3.0f, 1.0e-6f);

    params.gain = make_multiplicative_wheel(
        gray / std::max(avg_r, 1.0e-6f),
        gray / std::max(avg_g, 1.0e-6f),
        gray / std::max(avg_b, 1.0e-6f));
    return params;
}

f32 ColorMatcher::auto_exposure(const f32* rgba_data, i32 width, i32 height, f32 target_mid) {
    if (!rgba_data || width <= 0 || height <= 0) {
        return 0.0f;
    }

    f64 log_sum = 0.0;
    i64 valid = 0;
    const i64 pixel_count = static_cast<i64>(width) * static_cast<i64>(height);

    for (i64 i = 0; i < pixel_count; ++i) {
        const f32 luma =
            fx::luminance(rgba_data[i * 4], rgba_data[i * 4 + 1], rgba_data[i * 4 + 2]);
        if (luma > 1.0e-6f) {
            log_sum += std::log(static_cast<f64>(luma));
            ++valid;
        }
    }

    if (valid == 0) {
        return 0.0f;
    }

    const f32 average_luma = static_cast<f32>(std::exp(log_sum / static_cast<f64>(valid)));
    return std::log2(target_mid / std::max(average_luma, 1.0e-6f));
}

} // namespace hola
