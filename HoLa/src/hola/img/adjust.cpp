#include "hola/img/adjust.h"
#include "hola/img/convert.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace hola::img {

// ---- Internal float image helpers ----

struct FloatImg {
    i32 w, h;
    std::vector<f32> px;

    FloatImg(i32 w, i32 h) : w(w), h(h), px(static_cast<size_t>(w) * h * 4, 0.0f) {}
    f32* row(i32 y) { return px.data() + static_cast<size_t>(y) * w * 4; }
    const f32* row(i32 y) const { return px.data() + static_cast<size_t>(y) * w * 4; }
};

static FloatImg to_float(const Image& src) {
    FloatImg fi(src.width(), src.height());
    const auto& info = src.format_info();
    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < src.height(); ++y) {
        const u8* sp = src.row(y);
        f32* dp = fi.row(y);
        for (i32 x = 0; x < src.width(); ++x) {
            unpack_pixel(sp + x * bpp, src.format(), dp[0], dp[1], dp[2], dp[3]);
            dp += 4;
        }
    }
    return fi;
}

static std::shared_ptr<Image> from_float(const FloatImg& fi, PixelFormat fmt) {
    auto result = Image::create(fi.w, fi.h, fmt);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    const auto& info = get_format_info(fmt);
    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        u8* dp = img->row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            pack_pixel(sp[0], sp[1], sp[2], sp[3], fmt, dp + x * bpp);
            sp += 4;
        }
    }
    return img;
}

// ---- RGB <-> HSL helpers ----

struct HSL { f32 h, s, l; };

static f32 hue_to_rgb(f32 p, f32 q, f32 t) {
    if (t < 0.0f) t += 1.0f;
    if (t > 1.0f) t -= 1.0f;
    if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
    if (t < 1.0f / 2.0f) return q;
    if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
    return p;
}

static HSL rgb_to_hsl(f32 r, f32 g, f32 b) {
    f32 mx = std::max({r, g, b});
    f32 mn = std::min({r, g, b});
    f32 l = (mx + mn) * 0.5f;
    if (mx == mn) return {0.0f, 0.0f, l};

    f32 d = mx - mn;
    f32 s = (l > 0.5f) ? d / (2.0f - mx - mn) : d / (mx + mn);
    f32 h = 0.0f;
    if (mx == r) h = (g - b) / d + (g < b ? 6.0f : 0.0f);
    else if (mx == g) h = (b - r) / d + 2.0f;
    else h = (r - g) / d + 4.0f;
    h /= 6.0f;
    return {h, s, l};
}

static void hsl_to_rgb(f32 h, f32 s, f32 l, f32& r, f32& g, f32& b) {
    if (s <= 0.0f) { r = g = b = l; return; }
    f32 q = (l < 0.5f) ? l * (1.0f + s) : l + s - l * s;
    f32 p = 2.0f * l - q;
    r = hue_to_rgb(p, q, h + 1.0f / 3.0f);
    g = hue_to_rgb(p, q, h);
    b = hue_to_rgb(p, q, h - 1.0f / 3.0f);
}

// ---- brightness/contrast ----

Result<std::shared_ptr<Image>> adjust_brightness_contrast(const Image& src, f32 brightness, f32 contrast) {
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    // contrast: map [-1,1] to multiplier. At 0 -> 1x, at 1 -> ~infinite, at -1 -> 0
    f32 c_factor = (contrast >= 0.0f)
        ? 1.0f / std::max(1.0f - contrast, 1e-6f)
        : 1.0f + contrast;

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            for (i32 ch = 0; ch < 3; ++ch) {
                f32 v = sp[ch] + brightness;
                v = (v - 0.5f) * c_factor + 0.5f;
                dp[ch] = v;
            }
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create adjusted image", "img");
    return img;
}

// ---- levels ----

Result<std::shared_ptr<Image>> adjust_levels(const Image& src, f32 in_black, f32 in_white, f32 gamma, f32 out_black, f32 out_white) {
    if (in_white <= in_black)
        return Status::invalid_argument("in_white must be greater than in_black", "img");
    if (gamma <= 0.0f)
        return Status::invalid_argument("Gamma must be positive", "img");

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);
    f32 in_range = in_white - in_black;
    f32 inv_gamma = 1.0f / gamma;

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            for (i32 ch = 0; ch < 3; ++ch) {
                f32 v = algo::clamp((sp[ch] - in_black) / in_range, 0.0f, 1.0f);
                v = std::pow(v, inv_gamma);
                dp[ch] = out_black + v * (out_white - out_black);
            }
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create levels-adjusted image", "img");
    return img;
}

// ---- curves ----

Result<std::shared_ptr<Image>> apply_curves(const Image& src, const f32* curve_r, const f32* curve_g, const f32* curve_b) {
    if (!curve_r || !curve_g || !curve_b)
        return Status::invalid_argument("Curve pointers must not be null", "img");

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            auto lookup = [](const f32* curve, f32 v) -> f32 {
                f32 idx = algo::clamp(v, 0.0f, 1.0f) * 255.0f;
                i32 lo = algo::clamp(static_cast<i32>(idx), 0, 254);
                f32 t = idx - static_cast<f32>(lo);
                return curve[lo] + t * (curve[lo + 1] - curve[lo]);
            };
            dp[0] = lookup(curve_r, sp[0]);
            dp[1] = lookup(curve_g, sp[1]);
            dp[2] = lookup(curve_b, sp[2]);
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create curves-adjusted image", "img");
    return img;
}

// ---- HSL adjustment ----

Result<std::shared_ptr<Image>> adjust_hsl(const Image& src, f32 hue_shift_deg, f32 saturation_mult, f32 lightness_add) {
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);
    f32 hue_shift = hue_shift_deg / 360.0f;

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            HSL hsl = rgb_to_hsl(sp[0], sp[1], sp[2]);
            hsl.h += hue_shift;
            if (hsl.h < 0.0f) hsl.h += 1.0f;
            if (hsl.h > 1.0f) hsl.h -= 1.0f;
            hsl.s = algo::clamp(hsl.s * saturation_mult, 0.0f, 1.0f);
            hsl.l = algo::clamp(hsl.l + lightness_add, 0.0f, 1.0f);
            hsl_to_rgb(hsl.h, hsl.s, hsl.l, dp[0], dp[1], dp[2]);
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create HSL-adjusted image", "img");
    return img;
}

// ---- temperature (Tanner Helland's algorithm) ----

static void kelvin_to_rgb(f32 kelvin, f32& r, f32& g, f32& b) {
    f32 temp = kelvin / 100.0f;
    if (temp <= 66.0f) {
        r = 1.0f;
        g = algo::clamp((99.4708025861f * std::log(temp) - 161.1195681661f) / 255.0f, 0.0f, 1.0f);
    } else {
        r = algo::clamp((329.698727446f * std::pow(temp - 60.0f, -0.1332047592f)) / 255.0f, 0.0f, 1.0f);
        g = algo::clamp((288.1221695283f * std::pow(temp - 60.0f, -0.0755148492f)) / 255.0f, 0.0f, 1.0f);
    }
    if (temp >= 66.0f) {
        b = 1.0f;
    } else if (temp <= 19.0f) {
        b = 0.0f;
    } else {
        b = algo::clamp((138.5177312231f * std::log(temp - 10.0f) - 305.0447927307f) / 255.0f, 0.0f, 1.0f);
    }
}

Result<std::shared_ptr<Image>> adjust_temperature(const Image& src, f32 temperature_k, f32 tint) {
    if (temperature_k < 1000.0f || temperature_k > 40000.0f)
        return Status::invalid_argument("Temperature must be between 1000 and 40000 K", "img");

    f32 tr, tg, tb;
    kelvin_to_rgb(temperature_k, tr, tg, tb);

    // Apply tint (green-magenta shift)
    tg += tint;
    tg = algo::clamp(tg, 0.0f, 2.0f);

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            dp[0] = sp[0] * tr;
            dp[1] = sp[1] * tg;
            dp[2] = sp[2] * tb;
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create temperature-adjusted image", "img");
    return img;
}

// ---- exposure ----

Result<std::shared_ptr<Image>> adjust_exposure(const Image& src, f32 exposure_ev) {
    f32 mult = std::pow(2.0f, exposure_ev);
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            dp[0] = sp[0] * mult;
            dp[1] = sp[1] * mult;
            dp[2] = sp[2] * mult;
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create exposure-adjusted image", "img");
    return img;
}

// ---- vibrance ----

Result<std::shared_ptr<Image>> adjust_vibrance(const Image& src, f32 amount) {
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            f32 mx = std::max({sp[0], sp[1], sp[2]});
            f32 mn = std::min({sp[0], sp[1], sp[2]});
            f32 sat = (mx > 0.0f) ? (mx - mn) / mx : 0.0f;
            // Less-saturated pixels get more boost
            f32 boost = amount * (1.0f - sat);
            f32 avg = (sp[0] + sp[1] + sp[2]) / 3.0f;
            dp[0] = sp[0] + (sp[0] - avg) * boost;
            dp[1] = sp[1] + (sp[1] - avg) * boost;
            dp[2] = sp[2] + (sp[2] - avg) * boost;
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create vibrance-adjusted image", "img");
    return img;
}

// ---- posterize ----

Result<std::shared_ptr<Image>> posterize(const Image& src, i32 levels) {
    if (levels < 2 || levels > 256)
        return Status::invalid_argument("Levels must be between 2 and 256", "img");

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);
    f32 fl = static_cast<f32>(levels - 1);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            for (i32 ch = 0; ch < 3; ++ch)
                dp[ch] = std::round(sp[ch] * fl) / fl;
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create posterized image", "img");
    return img;
}

// ---- threshold ----

Result<std::shared_ptr<Image>> threshold(const Image& src, f32 level) {
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            f32 lum = 0.2126f * sp[0] + 0.7152f * sp[1] + 0.0722f * sp[2];
            f32 v = (lum >= level) ? 1.0f : 0.0f;
            dp[0] = dp[1] = dp[2] = v;
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create thresholded image", "img");
    return img;
}

// ---- invert ----

Result<std::shared_ptr<Image>> invert(const Image& src) {
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            dp[0] = 1.0f - sp[0];
            dp[1] = 1.0f - sp[1];
            dp[2] = 1.0f - sp[2];
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create inverted image", "img");
    return img;
}

// ---- desaturate ----

Result<std::shared_ptr<Image>> desaturate(const Image& src) {
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            f32 lum = 0.2126f * sp[0] + 0.7152f * sp[1] + 0.0722f * sp[2];
            dp[0] = dp[1] = dp[2] = lum;
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create desaturated image", "img");
    return img;
}

// ---- channel_mix ----

Result<std::shared_ptr<Image>> channel_mix(const Image& src,
    f32 rr, f32 rg, f32 rb,
    f32 gr, f32 gg, f32 gb,
    f32 br, f32 bg, f32 bb)
{
    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            dp[0] = rr * sp[0] + rg * sp[1] + rb * sp[2];
            dp[1] = gr * sp[0] + gg * sp[1] + gb * sp[2];
            dp[2] = br * sp[0] + bg * sp[1] + bb * sp[2];
            dp[3] = sp[3];
            sp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create channel-mixed image", "img");
    return img;
}

// ---- histogram ----

Histogram compute_histogram(const Image& src) {
    Histogram hist;
    const auto& info = src.format_info();
    i32 bpp = info.bytes_per_pixel;
    hist.total_pixels = src.width() * src.height();

    for (i32 y = 0; y < src.height(); ++y) {
        const u8* sp = src.row(y);
        for (i32 x = 0; x < src.width(); ++x) {
            f32 r, g, b, a;
            unpack_pixel(sp + x * bpp, src.format(), r, g, b, a);
            i32 ri = algo::clamp(static_cast<i32>(r * 255.0f + 0.5f), 0, 255);
            i32 gi = algo::clamp(static_cast<i32>(g * 255.0f + 0.5f), 0, 255);
            i32 bi = algo::clamp(static_cast<i32>(b * 255.0f + 0.5f), 0, 255);
            f32 lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            i32 li = algo::clamp(static_cast<i32>(lum * 255.0f + 0.5f), 0, 255);
            hist.r[static_cast<size_t>(ri)]++;
            hist.g[static_cast<size_t>(gi)]++;
            hist.b[static_cast<size_t>(bi)]++;
            hist.luminance[static_cast<size_t>(li)]++;
        }
    }
    return hist;
}

} // namespace hola::img
