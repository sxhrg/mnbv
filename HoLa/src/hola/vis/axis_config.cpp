// hola/vis/axis_config.cpp - 坐标轴配置实现
// HaLa 方向12 专题01：二维科学绘图
#include "hola/vis/axis_config.h"

#include <cmath>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cassert>
#include <limits>

namespace hola::vis {

// ============================================================
// TickEngine
// ============================================================

// 计算"漂亮"步长：1/2/5 × 10^n
f64 TickEngine::nice_step(f64 range, i32 max_ticks) {
    if (max_ticks <= 0 || range <= 0.0) return 1.0;

    const f64 raw = range / static_cast<f64>(max_ticks);
    const f64 mag = std::pow(10.0, std::floor(std::log10(raw)));

    // 候选步长：1, 2, 5 × magnitude
    const f64 candidates[3] = {mag, 2.0 * mag, 5.0 * mag};
    f64 best = candidates[2];
    f64 best_err = std::abs(candidates[2] - raw);
    for (f64 c : candidates) {
        f64 err = std::abs(c - raw);
        if (err < best_err) { best_err = err; best = c; }
    }
    return best;
}

// 将数据范围扩展到整数刻度边界
Range1D TickEngine::nice_range(Range1D data_range, i32 max_ticks) {
    if (data_range.is_empty()) return data_range;
    const f64 step = nice_step(data_range.length(), max_ticks);
    const f64 nmin = std::floor(data_range.min / step) * step;
    const f64 nmax = std::ceil (data_range.max / step) * step;
    return {nmin, nmax};
}

// 格式化刻度值
std::string TickEngine::format_tick(f64 value, TickFormat fmt, i32 precision) {
    std::ostringstream oss;

    auto auto_precision = [&](f64 v) -> i32 {
        // 去除尾部零：找到合适的小数位数
        if (v == 0.0) return 0;
        f64 av = std::abs(v);
        if (av >= 1.0) {
            // 整数部分有多少位，小数部分最多保留几位
            int dec = std::max(0, 6 - static_cast<int>(std::floor(std::log10(av))) - 1);
            return std::min(dec, 6);
        } else {
            // 小数，找第一个非零位
            int leading = static_cast<int>(-std::floor(std::log10(av)));
            return leading + 2;
        }
    };

    switch (fmt) {
    case TickFormat::Auto: {
        f64 av = std::abs(value);
        if (value != 0.0 && (av >= 1e6 || av < 1e-3)) {
            int prec = (precision < 0) ? 3 : precision;
            oss << std::scientific << std::setprecision(prec) << value;
        } else {
            int prec = (precision < 0) ? auto_precision(value) : precision;
            oss << std::fixed << std::setprecision(prec) << value;
        }
        break;
    }
    case TickFormat::Fixed: {
        int prec = (precision < 0) ? auto_precision(value) : precision;
        oss << std::fixed << std::setprecision(prec) << value;
        break;
    }
    case TickFormat::Scientific: {
        int prec = (precision < 0) ? 3 : precision;
        oss << std::scientific << std::setprecision(prec) << value;
        break;
    }
    case TickFormat::Engineering: {
        // 工程后缀：T G M k (正) / m μ n p (负)
        struct Prefix { f64 factor; const char* suffix; };
        static const Prefix pos_prefixes[] = {
            {1e12, "T"}, {1e9, "G"}, {1e6, "M"}, {1e3, "k"}, {1.0, ""}
        };
        static const Prefix neg_prefixes[] = {
            {1e-3, "m"}, {1e-6, "\xce\xbc"}, {1e-9, "n"}, {1e-12, "p"}, {1.0, ""}
        };
        int prec = (precision < 0) ? 3 : precision;
        f64 av = std::abs(value);
        if (av == 0.0) {
            oss << std::fixed << std::setprecision(prec) << 0.0;
        } else if (av >= 1.0) {
            for (auto& p : pos_prefixes) {
                if (av >= p.factor * 0.9999) {
                    oss << std::fixed << std::setprecision(prec)
                        << (value / p.factor) << p.suffix;
                    break;
                }
            }
        } else {
            for (auto& p : neg_prefixes) {
                if (av >= p.factor * 0.9999) {
                    oss << std::fixed << std::setprecision(prec)
                        << (value / p.factor) << p.suffix;
                    break;
                }
            }
        }
        if (oss.str().empty()) {
            oss << std::fixed << std::setprecision(prec) << value;
        }
        break;
    }
    case TickFormat::Percentage: {
        int prec = (precision < 0) ? 1 : precision;
        oss << std::fixed << std::setprecision(prec) << (value * 100.0) << "%";
        break;
    }
    case TickFormat::DateTime:
    case TickFormat::Custom:
        // 调用方负责处理，这里退化为 Auto
        oss << value;
        break;
    }
    return oss.str();
}

// 线性刻度生成
std::vector<TickValue> TickEngine::generate_linear(
    Range1D range, i32 max_ticks, i32 precision)
{
    std::vector<TickValue> ticks;
    if (range.is_empty() || max_ticks <= 0) return ticks;

    const f64 step = nice_step(range.length(), max_ticks);
    // 从范围起点向上取整到步长的倍数
    const f64 start = std::ceil(range.min / step) * step;

    // 防止浮点误差导致超出范围
    const f64 eps = step * 1e-9;
    for (f64 v = start; v <= range.max + eps; v += step) {
        // 钳制到范围内
        f64 pos = std::min(v, range.max);
        TickValue tv;
        tv.position = pos;
        tv.label    = format_tick(pos, TickFormat::Auto, precision);
        tv.is_minor = false;
        ticks.push_back(tv);
    }
    return ticks;
}

// 对数刻度生成（base^n 形式）
std::vector<TickValue> TickEngine::generate_log(
    Range1D range, f64 base, i32 max_ticks)
{
    std::vector<TickValue> ticks;
    if (range.is_empty() || range.min <= 0.0 || base <= 1.0) return ticks;

    const f64 log_min = std::log(range.min) / std::log(base);
    const f64 log_max = std::log(range.max) / std::log(base);

    const f64 n_start = std::floor(log_min);
    const f64 n_end   = std::ceil (log_max);

    // 如果跨度太大，按步长跳过
    f64 span = n_end - n_start;
    f64 step = 1.0;
    if (span > static_cast<f64>(max_ticks)) {
        step = std::ceil(span / static_cast<f64>(max_ticks));
    }

    const f64 eps = (range.max - range.min) * 1e-9;
    for (f64 n = n_start; n <= n_end + 1e-9; n += step) {
        f64 v = std::pow(base, n);
        if (v < range.min - eps || v > range.max + eps) continue;
        TickValue tv;
        tv.position = v;
        // 标签：base^n 形式，如 10^2 → "100"
        tv.label    = format_tick(v, TickFormat::Auto, -1);
        tv.is_minor = false;
        ticks.push_back(tv);
    }
    return ticks;
}

// 对称对数刻度生成
std::vector<TickValue> TickEngine::generate_symlog(
    Range1D range, f64 threshold, i32 max_ticks)
{
    std::vector<TickValue> ticks;
    if (range.is_empty() || threshold <= 0.0) return ticks;

    // 分配刻度数量：线性区 / 正对数区 / 负对数区
    const i32 linear_ticks = std::max(3, max_ticks / 3);
    const i32 log_ticks    = std::max(2, (max_ticks - linear_ticks) / 2);

    // 线性区 [-threshold, threshold] ∩ range
    Range1D linear_range = {
        std::max(range.min, -threshold),
        std::min(range.max,  threshold)
    };
    if (!linear_range.is_empty()) {
        auto lin = generate_linear(linear_range, linear_ticks, -1);
        ticks.insert(ticks.end(), lin.begin(), lin.end());
    }

    // 正对数区 (threshold, range.max]
    if (range.max > threshold) {
        Range1D pos_range = {threshold, range.max};
        auto pos = generate_log(pos_range, 10.0, log_ticks);
        for (auto& tv : pos) {
            // 避免重复 threshold 点
            if (tv.position > threshold + threshold * 1e-9)
                ticks.push_back(tv);
        }
    }

    // 负对数区 [range.min, -threshold)
    if (range.min < -threshold) {
        Range1D neg_range = {-range.max, -threshold};  // 翻转为正数域
        if (neg_range.min <= 0.0) neg_range.min = threshold * 1e-6;
        auto neg = generate_log(neg_range, 10.0, log_ticks);
        for (auto& tv : neg) {
            if (tv.position < threshold - threshold * 1e-9) {
                TickValue ntv;
                ntv.position = -tv.position;
                ntv.label    = format_tick(-tv.position, TickFormat::Auto, -1);
                ntv.is_minor = false;
                ticks.push_back(ntv);
            }
        }
    }

    // 按位置排序
    std::sort(ticks.begin(), ticks.end(),
              [](const TickValue& a, const TickValue& b) {
                  return a.position < b.position;
              });

    // 去重（相邻位置差 < 极小值）
    ticks.erase(std::unique(ticks.begin(), ticks.end(),
                    [](const TickValue& a, const TickValue& b) {
                        return std::abs(a.position - b.position) < 1e-12;
                    }), ticks.end());

    return ticks;
}

// 在主刻度之间均匀插入次刻度
std::vector<TickValue> TickEngine::generate_minor(
    const std::vector<TickValue>& major_ticks, i32 subdivisions)
{
    std::vector<TickValue> minor;
    if (major_ticks.size() < 2 || subdivisions <= 0) return minor;

    for (size_t i = 0; i + 1 < major_ticks.size(); ++i) {
        const f64 lo   = major_ticks[i].position;
        const f64 hi   = major_ticks[i + 1].position;
        const f64 step = (hi - lo) / static_cast<f64>(subdivisions + 1);
        for (i32 j = 1; j <= subdivisions; ++j) {
            TickValue tv;
            tv.position = lo + step * static_cast<f64>(j);
            tv.label    = {};
            tv.is_minor = true;
            minor.push_back(tv);
        }
    }
    return minor;
}

// ============================================================
// CoordMapper
// ============================================================

CoordMapper::CoordMapper(Range1D data_range, Range1D pixel_range,
                         ScaleType scale, bool inverted)
    : data_range_(data_range)
    , pixel_range_(pixel_range)
    , scale_(scale)
    , inverted_(inverted)
{
    update_cache();
}

// 将数据值映射到缩放空间
f64 CoordMapper::apply_scale(f64 v) const {
    switch (scale_) {
    case ScaleType::Log10:
        return (v > 0.0) ? std::log10(v) : -std::numeric_limits<f64>::infinity();
    case ScaleType::Log2:
        return (v > 0.0) ? std::log2(v)  : -std::numeric_limits<f64>::infinity();
    case ScaleType::Ln:
        return (v > 0.0) ? std::log(v)   : -std::numeric_limits<f64>::infinity();
    case ScaleType::Symlog: {
        // 使用 data_range_ 中存储的 threshold（此处固定为 1.0，可扩展）
        constexpr f64 thr = 1.0;
        if (v >= -thr && v <= thr) return v;
        return (v > 0.0)
            ? thr + std::log10(v / thr)
            : -(thr + std::log10(-v / thr));
    }
    default:
        return v;
    }
}

// 将缩放空间值反映射回数据值
f64 CoordMapper::apply_inverse_scale(f64 v) const {
    switch (scale_) {
    case ScaleType::Log10: return std::pow(10.0, v);
    case ScaleType::Log2:  return std::pow(2.0,  v);
    case ScaleType::Ln:    return std::exp(v);
    case ScaleType::Symlog: {
        constexpr f64 thr = 1.0;
        if (v >= -thr && v <= thr) return v;
        return (v > 0.0)
            ? thr * std::pow(10.0, v - thr)
            : -(thr * std::pow(10.0, -v - thr));
    }
    default:
        return v;
    }
}

// 预计算 scale_factor 和 offset
void CoordMapper::update_cache() {
    const f64 sd_min = apply_scale(data_range_.min);
    const f64 sd_max = apply_scale(data_range_.max);
    const f64 sd_len = sd_max - sd_min;

    const f64 p_min = pixel_range_.min;
    const f64 p_max = pixel_range_.max;
    const f64 p_len = p_max - p_min;

    if (std::abs(sd_len) < 1e-15) {
        scale_factor_ = 0.0;
        offset_       = (p_min + p_max) * 0.5;
        return;
    }

    if (inverted_) {
        // 数据最小值 → 像素最大值
        scale_factor_ = -p_len / sd_len;
        offset_       = p_max - sd_min * scale_factor_;
    } else {
        scale_factor_ = p_len / sd_len;
        offset_       = p_min - sd_min * scale_factor_;
    }
}

f64 CoordMapper::to_pixel(f64 data_value) const {
    return offset_ + apply_scale(data_value) * scale_factor_;
}

f64 CoordMapper::to_data(f64 pixel_value) const {
    if (std::abs(scale_factor_) < 1e-15) return data_range_.center();
    const f64 scaled = (pixel_value - offset_) / scale_factor_;
    return apply_inverse_scale(scaled);
}

void CoordMapper::to_pixel_batch(const f64* data_in, f64* pixel_out, size_t count) const {
    for (size_t i = 0; i < count; ++i) {
        pixel_out[i] = to_pixel(data_in[i]);
    }
}

void CoordMapper::to_data_batch(const f64* pixel_in, f64* data_out, size_t count) const {
    for (size_t i = 0; i < count; ++i) {
        data_out[i] = to_data(pixel_in[i]);
    }
}

void CoordMapper::set_data_range(Range1D range) {
    data_range_ = range;
    update_cache();
}

void CoordMapper::set_pixel_range(Range1D range) {
    pixel_range_ = range;
    update_cache();
}

} // namespace hola::vis
