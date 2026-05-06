// hola/core/geometry2d.h - header-only 2D geometry primitives
#pragma once

#include "hola/core/scalar_math.h"
#include "hola/core/types.h"

#include <cmath>
#include <concepts>
#include <limits>
#include <optional>

namespace hola::geo {

template <std::floating_point T>
struct Vec2 {
    T x;
    T y;

    constexpr Vec2() noexcept : x(T(0)), y(T(0)) {}
    constexpr Vec2(T x_value, T y_value) noexcept : x(x_value), y(y_value) {}

    constexpr Vec2 operator+(Vec2 rhs) const noexcept { return {x + rhs.x, y + rhs.y}; }
    constexpr Vec2 operator-(Vec2 rhs) const noexcept { return {x - rhs.x, y - rhs.y}; }
    constexpr Vec2 operator*(Vec2 rhs) const noexcept { return {x * rhs.x, y * rhs.y}; }
    constexpr Vec2 operator/(Vec2 rhs) const noexcept { return {x / rhs.x, y / rhs.y}; }

    constexpr Vec2 operator*(T scalar) const noexcept { return {x * scalar, y * scalar}; }
    constexpr Vec2 operator/(T scalar) const noexcept { return {x / scalar, y / scalar}; }

    constexpr Vec2& operator+=(Vec2 rhs) noexcept {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }

    constexpr Vec2& operator-=(Vec2 rhs) noexcept {
        x -= rhs.x;
        y -= rhs.y;
        return *this;
    }

    constexpr Vec2& operator*=(T scalar) noexcept {
        x *= scalar;
        y *= scalar;
        return *this;
    }

    constexpr Vec2& operator/=(T scalar) noexcept {
        x /= scalar;
        y /= scalar;
        return *this;
    }

    constexpr Vec2 operator-() const noexcept { return {-x, -y}; }

    constexpr bool operator==(Vec2 rhs) const noexcept { return x == rhs.x && y == rhs.y; }
    constexpr bool operator!=(Vec2 rhs) const noexcept { return !(*this == rhs); }

    [[nodiscard]] constexpr T dot(Vec2 rhs) const noexcept { return x * rhs.x + y * rhs.y; }
    [[nodiscard]] constexpr T cross(Vec2 rhs) const noexcept { return x * rhs.y - y * rhs.x; }
    [[nodiscard]] constexpr T length_squared() const noexcept { return x * x + y * y; }
    [[nodiscard]] T length() const noexcept { return std::sqrt(length_squared()); }

    [[nodiscard]] Vec2 normalized() const noexcept {
        const T len = length();
        if (len < std::numeric_limits<T>::epsilon()) {
            return zero();
        }
        return *this / len;
    }

    [[nodiscard]] constexpr Vec2 perpendicular() const noexcept { return {-y, x}; }
    [[nodiscard]] T angle() const noexcept { return std::atan2(y, x); }

    [[nodiscard]] Vec2 rotate(T radians) const noexcept {
        const T cosine = std::cos(radians);
        const T sine = std::sin(radians);
        return {x * cosine - y * sine, x * sine + y * cosine};
    }

    [[nodiscard]] constexpr Vec2 lerp(Vec2 target, T t) const noexcept {
        return {math::lerp(x, target.x, t), math::lerp(y, target.y, t)};
    }

    [[nodiscard]] T distance(Vec2 other) const noexcept { return (*this - other).length(); }

    [[nodiscard]] static constexpr Vec2 zero() noexcept { return {T(0), T(0)}; }
    [[nodiscard]] static constexpr Vec2 one() noexcept { return {T(1), T(1)}; }
    [[nodiscard]] static constexpr Vec2 unit_x() noexcept { return {T(1), T(0)}; }
    [[nodiscard]] static constexpr Vec2 unit_y() noexcept { return {T(0), T(1)}; }
};

template <std::floating_point T>
[[nodiscard]] constexpr Vec2<T> operator*(T scalar, Vec2<T> value) noexcept {
    return {scalar * value.x, scalar * value.y};
}

template <std::floating_point T>
using Point2 = Vec2<T>;

template <std::floating_point T>
struct Line2 {
    Vec2<T> start;
    Vec2<T> end;

    constexpr Line2() noexcept = default;
    constexpr Line2(Vec2<T> start_value, Vec2<T> end_value) noexcept
        : start(start_value), end(end_value) {}

    [[nodiscard]] T length() const noexcept { return (end - start).length(); }
    [[nodiscard]] Vec2<T> direction() const noexcept { return (end - start).normalized(); }

    [[nodiscard]] constexpr Vec2<T> midpoint() const noexcept {
        return {(start.x + end.x) * T(0.5), (start.y + end.y) * T(0.5)};
    }

    [[nodiscard]] Vec2<T> closest_point(Vec2<T> point) const noexcept {
        const Vec2<T> delta = end - start;
        const T length_sq = delta.length_squared();
        if (length_sq < std::numeric_limits<T>::epsilon()) {
            return start;
        }

        T t = (point - start).dot(delta) / length_sq;
        t = math::clamp(t, T(0), T(1));
        return start + delta * t;
    }

    [[nodiscard]] T distance_to(Vec2<T> point) const noexcept {
        return point.distance(closest_point(point));
    }

    [[nodiscard]] T t_at(Vec2<T> point) const noexcept {
        const Vec2<T> delta = end - start;
        const T length_sq = delta.length_squared();
        if (length_sq < std::numeric_limits<T>::epsilon()) {
            return T(0);
        }
        return math::clamp((point - start).dot(delta) / length_sq, T(0), T(1));
    }

    [[nodiscard]] std::optional<Vec2<T>> intersects(Line2 other) const noexcept {
        const Vec2<T> delta1 = end - start;
        const Vec2<T> delta2 = other.end - other.start;
        const T denominator = delta1.cross(delta2);
        if (std::abs(denominator) < std::numeric_limits<T>::epsilon()) {
            return std::nullopt;
        }

        const Vec2<T> delta_start = other.start - start;
        const T t = delta_start.cross(delta2) / denominator;
        const T u = delta_start.cross(delta1) / denominator;
        if (t >= T(0) && t <= T(1) && u >= T(0) && u <= T(1)) {
            return start + delta1 * t;
        }
        return std::nullopt;
    }
};

template <std::floating_point T>
struct Rect2 {
    Vec2<T> origin;
    Vec2<T> size;

    constexpr Rect2() noexcept = default;
    constexpr Rect2(Vec2<T> origin_value, Vec2<T> size_value) noexcept
        : origin(origin_value), size(size_value) {}
    constexpr Rect2(T x, T y, T width, T height) noexcept
        : origin(x, y), size(width, height) {}

    [[nodiscard]] static constexpr Rect2 from_min_max(Vec2<T> min, Vec2<T> max) noexcept {
        return {min, max - min};
    }

    [[nodiscard]] static constexpr Rect2 from_center_size(Vec2<T> center, Vec2<T> size) noexcept {
        return {center - size * T(0.5), size};
    }

    [[nodiscard]] constexpr T left() const noexcept { return origin.x; }
    [[nodiscard]] constexpr T top() const noexcept { return origin.y; }
    [[nodiscard]] constexpr T right() const noexcept { return origin.x + size.x; }
    [[nodiscard]] constexpr T bottom() const noexcept { return origin.y + size.y; }
    [[nodiscard]] constexpr T width() const noexcept { return size.x; }
    [[nodiscard]] constexpr T height() const noexcept { return size.y; }

    [[nodiscard]] constexpr Vec2<T> center() const noexcept {
        return {origin.x + size.x * T(0.5), origin.y + size.y * T(0.5)};
    }

    [[nodiscard]] constexpr Vec2<T> min_pt() const noexcept { return origin; }
    [[nodiscard]] constexpr Vec2<T> max_pt() const noexcept { return origin + size; }

    [[nodiscard]] constexpr bool contains(Vec2<T> point) const noexcept {
        return point.x >= left() && point.x <= right() && point.y >= top() &&
               point.y <= bottom();
    }

    [[nodiscard]] constexpr bool contains(Rect2 other) const noexcept {
        return other.left() >= left() && other.right() <= right() &&
               other.top() >= top() && other.bottom() <= bottom();
    }

    [[nodiscard]] constexpr bool intersects(Rect2 other) const noexcept {
        return left() < other.right() && right() > other.left() &&
               top() < other.bottom() && bottom() > other.top();
    }

    [[nodiscard]] constexpr std::optional<Rect2> intersection(Rect2 other) const noexcept {
        const T left_edge = left() > other.left() ? left() : other.left();
        const T top_edge = top() > other.top() ? top() : other.top();
        const T right_edge = right() < other.right() ? right() : other.right();
        const T bottom_edge = bottom() < other.bottom() ? bottom() : other.bottom();
        if (left_edge >= right_edge || top_edge >= bottom_edge) {
            return std::nullopt;
        }
        return Rect2{{left_edge, top_edge}, {right_edge - left_edge, bottom_edge - top_edge}};
    }

    [[nodiscard]] constexpr Rect2 united(Rect2 other) const noexcept {
        const T left_edge = left() < other.left() ? left() : other.left();
        const T top_edge = top() < other.top() ? top() : other.top();
        const T right_edge = right() > other.right() ? right() : other.right();
        const T bottom_edge = bottom() > other.bottom() ? bottom() : other.bottom();
        return {{left_edge, top_edge}, {right_edge - left_edge, bottom_edge - top_edge}};
    }

    [[nodiscard]] constexpr Rect2 expanded(T amount) const noexcept {
        return {{origin.x - amount, origin.y - amount},
                {size.x + amount * T(2), size.y + amount * T(2)}};
    }

    [[nodiscard]] constexpr Rect2 offset(Vec2<T> delta) const noexcept {
        return {origin + delta, size};
    }

    [[nodiscard]] constexpr bool is_empty() const noexcept {
        return size.x <= T(0) || size.y <= T(0);
    }
};

template <std::floating_point T>
struct Circle2 {
    Vec2<T> center;
    T radius;

    constexpr Circle2() noexcept : center(), radius(T(0)) {}
    constexpr Circle2(Vec2<T> center_value, T radius_value) noexcept
        : center(center_value), radius(radius_value) {}

    [[nodiscard]] bool contains(Vec2<T> point) const noexcept {
        return (point - center).length_squared() <= radius * radius;
    }

    [[nodiscard]] bool intersects(Circle2 other) const noexcept {
        const T distance_sq = (center - other.center).length_squared();
        const T radius_sum = radius + other.radius;
        return distance_sq <= radius_sum * radius_sum;
    }

    [[nodiscard]] bool intersects(Rect2<T> rect) const noexcept {
        const T closest_x = math::clamp(center.x, rect.left(), rect.right());
        const T closest_y = math::clamp(center.y, rect.top(), rect.bottom());
        const T dx = center.x - closest_x;
        const T dy = center.y - closest_y;
        return dx * dx + dy * dy <= radius * radius;
    }

    [[nodiscard]] constexpr Rect2<T> bounding_rect() const noexcept {
        return {{center.x - radius, center.y - radius}, {radius * T(2), radius * T(2)}};
    }
};

template <std::floating_point T>
struct Vec3 {
    T x;
    T y;
    T z;

    constexpr Vec3() noexcept : x(T(0)), y(T(0)), z(T(0)) {}
    constexpr Vec3(T x_value, T y_value, T z_value) noexcept
        : x(x_value), y(y_value), z(z_value) {}
};

template <std::floating_point T>
struct Triangle2 {
    Vec2<T> a;
    Vec2<T> b;
    Vec2<T> c;

    constexpr Triangle2() noexcept = default;
    constexpr Triangle2(Vec2<T> a_value, Vec2<T> b_value, Vec2<T> c_value) noexcept
        : a(a_value), b(b_value), c(c_value) {}

    [[nodiscard]] constexpr T area() const noexcept {
        return T(0.5) * ((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y));
    }

    [[nodiscard]] Vec3<T> barycentric(Vec2<T> point) const noexcept {
        const Vec2<T> v0 = b - a;
        const Vec2<T> v1 = c - a;
        const Vec2<T> v2 = point - a;
        const T d00 = v0.dot(v0);
        const T d01 = v0.dot(v1);
        const T d11 = v1.dot(v1);
        const T d20 = v2.dot(v0);
        const T d21 = v2.dot(v1);
        const T denominator = d00 * d11 - d01 * d01;
        if (std::abs(denominator) < std::numeric_limits<T>::epsilon()) {
            return {T(0), T(0), T(0)};
        }

        const T inverse = T(1) / denominator;
        const T v = (d11 * d20 - d01 * d21) * inverse;
        const T w = (d00 * d21 - d01 * d20) * inverse;
        const T u = T(1) - v - w;
        return {u, v, w};
    }

    [[nodiscard]] bool contains(Vec2<T> point) const noexcept {
        const auto barycentric_coords = barycentric(point);
        return barycentric_coords.x >= T(0) && barycentric_coords.y >= T(0) &&
               barycentric_coords.z >= T(0);
    }

    [[nodiscard]] constexpr Vec2<T> centroid() const noexcept {
        return {(a.x + b.x + c.x) / T(3), (a.y + b.y + c.y) / T(3)};
    }

    [[nodiscard]] Rect2<T> bounding_rect() const noexcept {
        const T min_x = a.x < b.x ? (a.x < c.x ? a.x : c.x) : (b.x < c.x ? b.x : c.x);
        const T min_y = a.y < b.y ? (a.y < c.y ? a.y : c.y) : (b.y < c.y ? b.y : c.y);
        const T max_x = a.x > b.x ? (a.x > c.x ? a.x : c.x) : (b.x > c.x ? b.x : c.x);
        const T max_y = a.y > b.y ? (a.y > c.y ? a.y : c.y) : (b.y > c.y ? b.y : c.y);
        return {{min_x, min_y}, {max_x - min_x, max_y - min_y}};
    }
};

using Vec2f = Vec2<hola::f32>;
using Vec2d = Vec2<hola::f64>;

using Point2f = Point2<hola::f32>;
using Point2d = Point2<hola::f64>;

using Line2f = Line2<hola::f32>;
using Line2d = Line2<hola::f64>;

using Rect2f = Rect2<hola::f32>;
using Rect2d = Rect2<hola::f64>;

using Circle2f = Circle2<hola::f32>;
using Circle2d = Circle2<hola::f64>;

using Triangle2f = Triangle2<hola::f32>;
using Triangle2d = Triangle2<hola::f64>;

} // namespace hola::geo
