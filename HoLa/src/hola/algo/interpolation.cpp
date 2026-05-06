#include "hola/algo/interpolation.h"

#include <algorithm>
#include <cmath>

namespace hola::algo {

f32 clampf(f32 v, f32 lo, f32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

f32 lerpf(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

f32 smoothstep(f32 edge0, f32 edge1, f32 x) {
    if (std::abs(edge1 - edge0) < 1e-8f) {
        return x < edge0 ? 0.0f : 1.0f;
    }
    f32 t = clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

f32 ease_in(f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t;
}

f32 ease_out(f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t);
}

f32 ease_in_out(f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

f32 catmull_rom(f32 p0, f32 p1, f32 p2, f32 p3, f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    f32 t2 = t * t;
    f32 t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

f32 cubic_bezier(f32 p0, f32 p1, f32 p2, f32 p3, f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    f32 omt = 1.0f - t;
    f32 omt2 = omt * omt;
    f32 t2 = t * t;
    return omt2 * omt * p0 +
           3.0f * omt2 * t * p1 +
           3.0f * omt * t2 * p2 +
           t2 * t * p3;
}

f32 cubic_bezier_derivative(f32 p0, f32 p1, f32 p2, f32 p3, f32 t) {
    t = clampf(t, 0.0f, 1.0f);
    f32 omt = 1.0f - t;
    return 3.0f * omt * omt * (p1 - p0) +
           6.0f * omt * t * (p2 - p1) +
           3.0f * t * t * (p3 - p2);
}

f32 solve_cubic_bezier_parameter(f32 x, f32 x0, f32 x1, f32 x2, f32 x3) {
    x = clampf(x, std::min(x0, x3), std::max(x0, x3));

    f32 t = (std::abs(x3 - x0) < 1e-8f) ? 0.0f : clampf((x - x0) / (x3 - x0), 0.0f, 1.0f);
    for (i32 iter = 0; iter < 8; ++iter) {
        f32 value = cubic_bezier(x0, x1, x2, x3, t) - x;
        if (std::abs(value) < 1e-6f) {
            return t;
        }

        f32 derivative = cubic_bezier_derivative(x0, x1, x2, x3, t);
        if (std::abs(derivative) < 1e-6f) {
            break;
        }

        f32 candidate = t - value / derivative;
        if (candidate < 0.0f || candidate > 1.0f) {
            break;
        }
        t = candidate;
    }

    f32 lo = 0.0f;
    f32 hi = 1.0f;
    for (i32 iter = 0; iter < 24; ++iter) {
        t = 0.5f * (lo + hi);
        f32 value = cubic_bezier(x0, x1, x2, x3, t);
        if (std::abs(value - x) < 1e-6f) {
            break;
        }
        if (value < x) {
            lo = t;
        } else {
            hi = t;
        }
    }
    return t;
}

f32 damped_spring(f32 t, f32 v0, f32 v1, f32 stiffness, f32 damping, f32 mass) {
    t = clampf(t, 0.0f, 1.0f);
    stiffness = std::max(stiffness, 1e-4f);
    damping = std::max(damping, 0.0f);
    mass = std::max(mass, 1e-4f);

    f32 omega_n = std::sqrt(stiffness / mass);
    f32 zeta = damping / (2.0f * std::sqrt(stiffness * mass));
    f32 diff = v1 - v0;

    if (zeta < 1.0f) {
        f32 omega_d = omega_n * std::sqrt(1.0f - zeta * zeta);
        f32 decay = std::exp(-zeta * omega_n * t);
        f32 osc = std::cos(omega_d * t) +
                  (zeta * omega_n / std::max(omega_d, 1e-6f)) * std::sin(omega_d * t);
        return v1 - diff * decay * osc;
    }

    f32 decay = std::exp(-omega_n * t);
    return v1 - diff * decay * (1.0f + omega_n * t);
}

void NaturalCubicSpline::build(const std::vector<f32>& xs, const std::vector<f32>& ys) {
    segments_.clear();
    if (xs.size() != ys.size() || xs.size() < 2) {
        return;
    }

    std::vector<f32> clean_xs;
    std::vector<f32> clean_ys;
    clean_xs.reserve(xs.size());
    clean_ys.reserve(ys.size());

    for (size_t i = 0; i < xs.size(); ++i) {
        if (clean_xs.empty() || xs[i] > clean_xs.back()) {
            clean_xs.push_back(xs[i]);
            clean_ys.push_back(ys[i]);
            continue;
        }

        if (std::abs(xs[i] - clean_xs.back()) < 1e-6f) {
            clean_ys.back() = ys[i];
        }
    }

    if (clean_xs.size() < 2) {
        return;
    }

    const i32 n = static_cast<i32>(clean_xs.size()) - 1;
    x_min_ = clean_xs.front();
    x_max_ = clean_xs.back();

    std::vector<f32> h(n);
    for (i32 i = 0; i < n; ++i) {
        h[i] = clean_xs[i + 1] - clean_xs[i];
    }

    std::vector<f32> alpha(n);
    for (i32 i = 1; i < n; ++i) {
        alpha[i] = 3.0f / h[i] * (clean_ys[i + 1] - clean_ys[i]) -
                   3.0f / h[i - 1] * (clean_ys[i] - clean_ys[i - 1]);
    }

    std::vector<f32> l(n + 1, 1.0f);
    std::vector<f32> mu(n + 1, 0.0f);
    std::vector<f32> z(n + 1, 0.0f);
    std::vector<f32> c(n + 1, 0.0f);

    for (i32 i = 1; i < n; ++i) {
        l[i] = 2.0f * (clean_xs[i + 1] - clean_xs[i - 1]) - h[i - 1] * mu[i - 1];
        if (std::abs(l[i]) < 1e-8f) {
            segments_.clear();
            return;
        }
        mu[i] = h[i] / l[i];
        z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
    }

    segments_.resize(n);
    for (i32 j = n - 1; j >= 0; --j) {
        c[j] = z[j] - mu[j] * c[j + 1];
        segments_[j].x0 = clean_xs[j];
        segments_[j].a = clean_ys[j];
        segments_[j].b = (clean_ys[j + 1] - clean_ys[j]) / h[j] -
                         h[j] * (c[j + 1] + 2.0f * c[j]) / 3.0f;
        segments_[j].c = c[j];
        segments_[j].d = (c[j + 1] - c[j]) / (3.0f * h[j]);
    }
}

f32 NaturalCubicSpline::evaluate(f32 x) const {
    if (segments_.empty()) {
        return x;
    }

    if (x <= x_min_) {
        return segments_.front().a;
    }
    if (x >= x_max_) {
        const Segment& last = segments_.back();
        f32 dx = x_max_ - last.x0;
        return last.a + last.b * dx + last.c * dx * dx + last.d * dx * dx * dx;
    }

    i32 lo = 0;
    i32 hi = static_cast<i32>(segments_.size()) - 1;
    while (lo < hi) {
        i32 mid = (lo + hi + 1) / 2;
        if (segments_[mid].x0 <= x) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }

    const Segment& seg = segments_[lo];
    f32 dx = x - seg.x0;
    return seg.a + seg.b * dx + seg.c * dx * dx + seg.d * dx * dx * dx;
}

void NaturalCubicSpline::build_lut(std::vector<f32>& lut, i32 size) const {
    if (size <= 0) {
        lut.clear();
        return;
    }

    lut.resize(size);
    if (segments_.empty()) {
        for (i32 i = 0; i < size; ++i) {
            lut[i] = size == 1 ? 0.0f : static_cast<f32>(i) / static_cast<f32>(size - 1);
        }
        return;
    }

    for (i32 i = 0; i < size; ++i) {
        f32 t = size == 1 ? 0.0f : static_cast<f32>(i) / static_cast<f32>(size - 1);
        f32 x = lerpf(x_min_, x_max_, t);
        lut[i] = evaluate(x);
    }
}

} // namespace hola::algo
