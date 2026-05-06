#include "hola/cv/contour.h"
#include "hola/cv/features.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <random>
#include <limits>

namespace hola::cv {

// ---- helpers ----

static f32 read_r(const img::Image& img, i32 x, i32 y) {
    const f32* row = reinterpret_cast<const f32*>(img.row(y));
    return row[x * 4];
}

static Result<std::shared_ptr<img::Image>> ensure_gray(const img::Image& image) {
    if (image.format() == PixelFormat::RGBA32F) {
        return std::shared_ptr<img::Image>(image.clone());
    }
    auto conv = img::convert(image, PixelFormat::RGBA32F);
    if (!conv.ok()) return conv.error();
    return to_grayscale(*conv.value());
}

// 8-connected neighbor offsets (clockwise from right)
static constexpr i32 dx8[8] = { 1,  1,  0, -1, -1, -1,  0,  1 };
static constexpr i32 dy8[8] = { 0,  1,  1,  1,  0, -1, -1, -1 };

// ---- Contour methods ----

algo::Vec2 Contour::centroid() const {
    if (points.empty()) return {0, 0};
    f32 cx = 0, cy = 0;
    for (const auto& p : points) {
        cx += p.x;
        cy += p.y;
    }
    f32 n = static_cast<f32>(points.size());
    return {cx / n, cy / n};
}

f32 Contour::circularity() const {
    if (perimeter <= 0.0f) return 0.0f;
    constexpr f32 pi = 3.14159265358979f;
    return (4.0f * pi * std::abs(area)) / (perimeter * perimeter);
}

f32 Contour::convexity() const {
    if (points.size() < 3) return 1.0f;

    // Compute convex hull area using Andrew's monotone chain
    std::vector<algo::Vec2> sorted = points;
    std::sort(sorted.begin(), sorted.end(), [](const algo::Vec2& a, const algo::Vec2& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });

    auto cross = [](const algo::Vec2& o, const algo::Vec2& a, const algo::Vec2& b) -> f32 {
        return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
    };

    std::vector<algo::Vec2> hull;
    // Lower hull
    for (const auto& p : sorted) {
        while (hull.size() >= 2 && cross(hull[hull.size() - 2], hull[hull.size() - 1], p) <= 0)
            hull.pop_back();
        hull.push_back(p);
    }
    // Upper hull
    i32 lower_size = static_cast<i32>(hull.size()) + 1;
    for (i32 i = static_cast<i32>(sorted.size()) - 2; i >= 0; --i) {
        while (static_cast<i32>(hull.size()) >= lower_size &&
               cross(hull[hull.size() - 2], hull[hull.size() - 1], sorted[i]) <= 0)
            hull.pop_back();
        hull.push_back(sorted[i]);
    }
    hull.pop_back(); // remove last (duplicate of first)

    // Shoelace for hull area
    f32 hull_area = 0.0f;
    i32 n = static_cast<i32>(hull.size());
    for (i32 i = 0; i < n; ++i) {
        i32 j = (i + 1) % n;
        hull_area += hull[i].x * hull[j].y - hull[j].x * hull[i].y;
    }
    hull_area = std::abs(hull_area) * 0.5f;

    if (hull_area <= 0.0f) return 0.0f;
    return std::abs(area) / hull_area;
}

// ---- find_contours (border following) ----

Result<std::vector<Contour>> find_contours(const img::Image& binary) {
    auto gray_res = ensure_gray(binary);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();

    // Create binary grid (1 = foreground, 0 = background)
    std::vector<u8> grid(w * h, 0);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (read_r(*src, x, y) >= 0.5f) {
                grid[y * w + x] = 1;
            }
        }
    }

    // Visited flags for border pixels
    std::vector<u8> visited(w * h, 0);
    std::vector<Contour> contours;

    // Scan for border pixels
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (grid[y * w + x] == 0) continue;
            if (visited[y * w + x]) continue;

            // Check if this is a border pixel (has at least one background neighbor or is on image edge)
            bool is_border = false;
            if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
                is_border = true;
            } else {
                for (i32 d = 0; d < 8; ++d) {
                    i32 nx = x + dx8[d];
                    i32 ny = y + dy8[d];
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h || grid[ny * w + nx] == 0) {
                        is_border = true;
                        break;
                    }
                }
            }

            if (!is_border) continue;

            // Trace contour starting from this pixel
            Contour contour;
            i32 cx = x, cy = y;
            i32 start_dir = 0; // start searching from direction 0

            // Find initial search direction (direction of first background neighbor)
            for (i32 d = 0; d < 8; ++d) {
                i32 nx = cx + dx8[d];
                i32 ny = cy + dy8[d];
                if (nx < 0 || nx >= w || ny < 0 || ny >= h || grid[ny * w + nx] == 0) {
                    start_dir = d;
                    break;
                }
            }

            i32 start_x = cx, start_y = cy;
            bool first = true;
            i32 max_steps = w * h * 2; // safety limit
            i32 steps = 0;

            do {
                visited[cy * w + cx] = 1;
                contour.points.push_back(algo::Vec2(static_cast<f32>(cx), static_cast<f32>(cy)));

                // Search for next border pixel (Moore neighborhood tracing)
                // Start searching from (start_dir + 5) % 8 to turn back
                i32 search_start = (start_dir + 5) % 8;
                bool found = false;

                for (i32 i = 0; i < 8; ++i) {
                    i32 d = (search_start + i) % 8;
                    i32 nx = cx + dx8[d];
                    i32 ny = cy + dy8[d];

                    if (nx >= 0 && nx < w && ny >= 0 && ny < h && grid[ny * w + nx] == 1) {
                        start_dir = d;
                        cx = nx;
                        cy = ny;
                        found = true;
                        break;
                    }
                }

                if (!found) break;
                first = false;
                ++steps;
            } while ((cx != start_x || cy != start_y) && steps < max_steps);

            if (contour.points.size() < 2) continue;

            // Compute area (shoelace formula)
            f32 area_sum = 0.0f;
            i32 n = static_cast<i32>(contour.points.size());
            for (i32 i = 0; i < n; ++i) {
                i32 j = (i + 1) % n;
                area_sum += contour.points[i].x * contour.points[j].y
                          - contour.points[j].x * contour.points[i].y;
            }
            contour.area = std::abs(area_sum) * 0.5f;

            // Compute perimeter
            f32 perim = 0.0f;
            for (i32 i = 0; i < n; ++i) {
                i32 j = (i + 1) % n;
                perim += contour.points[i].distance(contour.points[j]);
            }
            contour.perimeter = perim;

            // Compute bounding box
            f32 min_x = std::numeric_limits<f32>::max();
            f32 min_y = std::numeric_limits<f32>::max();
            f32 max_x = std::numeric_limits<f32>::lowest();
            f32 max_y = std::numeric_limits<f32>::lowest();
            for (const auto& p : contour.points) {
                if (p.x < min_x) min_x = p.x;
                if (p.y < min_y) min_y = p.y;
                if (p.x > max_x) max_x = p.x;
                if (p.y > max_y) max_y = p.y;
            }
            contour.bbox_x = min_x;
            contour.bbox_y = min_y;
            contour.bbox_w = max_x - min_x;
            contour.bbox_h = max_y - min_y;

            contour.is_hole = (area_sum < 0.0f);

            contours.push_back(std::move(contour));
        }
    }

    return contours;
}

// ---- approximate_contour (Douglas-Peucker) ----

static void douglas_peucker_recursive(
    const std::vector<algo::Vec2>& pts, i32 start, i32 end,
    f32 epsilon, std::vector<bool>& keep)
{
    if (end <= start + 1) return;

    // Find point with maximum distance from line (start, end)
    algo::Vec2 a = pts[start];
    algo::Vec2 b = pts[end];
    algo::Vec2 ab = b - a;
    f32 ab_len_sq = ab.length_sq();

    f32 max_dist = 0.0f;
    i32 max_idx = start;

    for (i32 i = start + 1; i < end; ++i) {
        f32 dist;
        if (ab_len_sq < 1e-12f) {
            dist = pts[i].distance(a);
        } else {
            // Project point onto line
            algo::Vec2 ap = pts[i] - a;
            f32 t = std::clamp(ap.dot(ab) / ab_len_sq, 0.0f, 1.0f);
            algo::Vec2 proj = a + ab * t;
            dist = pts[i].distance(proj);
        }
        if (dist > max_dist) {
            max_dist = dist;
            max_idx = i;
        }
    }

    if (max_dist > epsilon) {
        keep[max_idx] = true;
        douglas_peucker_recursive(pts, start, max_idx, epsilon, keep);
        douglas_peucker_recursive(pts, max_idx, end, epsilon, keep);
    }
}

std::vector<algo::Vec2> approximate_contour(
    const std::vector<algo::Vec2>& contour, f32 epsilon)
{
    if (contour.size() <= 2) return contour;

    i32 n = static_cast<i32>(contour.size());
    std::vector<bool> keep(n, false);
    keep[0] = true;
    keep[n - 1] = true;

    douglas_peucker_recursive(contour, 0, n - 1, epsilon, keep);

    std::vector<algo::Vec2> result;
    for (i32 i = 0; i < n; ++i) {
        if (keep[i]) result.push_back(contour[i]);
    }
    return result;
}

// ---- min_area_rect (rotating calipers on convex hull) ----

static std::vector<algo::Vec2> compute_convex_hull(const std::vector<algo::Vec2>& points) {
    if (points.size() < 3) return points;

    std::vector<algo::Vec2> sorted = points;
    std::sort(sorted.begin(), sorted.end(), [](const algo::Vec2& a, const algo::Vec2& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });

    auto cross = [](const algo::Vec2& o, const algo::Vec2& a, const algo::Vec2& b) -> f32 {
        return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
    };

    std::vector<algo::Vec2> hull;
    // Lower hull
    for (const auto& p : sorted) {
        while (hull.size() >= 2 && cross(hull[hull.size() - 2], hull[hull.size() - 1], p) <= 0)
            hull.pop_back();
        hull.push_back(p);
    }
    // Upper hull
    i32 lower_size = static_cast<i32>(hull.size()) + 1;
    for (i32 i = static_cast<i32>(sorted.size()) - 2; i >= 0; --i) {
        while (static_cast<i32>(hull.size()) >= lower_size &&
               cross(hull[hull.size() - 2], hull[hull.size() - 1], sorted[i]) <= 0)
            hull.pop_back();
        hull.push_back(sorted[i]);
    }
    hull.pop_back();
    return hull;
}

RotatedRect min_area_rect(const std::vector<algo::Vec2>& points) {
    RotatedRect result{};
    if (points.empty()) return result;
    if (points.size() == 1) {
        result.center = points[0];
        return result;
    }
    if (points.size() == 2) {
        result.center = (points[0] + points[1]) * 0.5f;
        result.width = points[0].distance(points[1]);
        result.height = 0;
        algo::Vec2 d = points[1] - points[0];
        result.angle = std::atan2(d.y, d.x);
        return result;
    }

    auto hull = compute_convex_hull(points);
    i32 n = static_cast<i32>(hull.size());
    if (n < 2) {
        result.center = hull[0];
        return result;
    }

    f32 min_area = std::numeric_limits<f32>::max();

    // Rotating calipers: try each edge of the hull as the base
    for (i32 i = 0; i < n; ++i) {
        algo::Vec2 edge = hull[(i + 1) % n] - hull[i];
        f32 edge_len = edge.length();
        if (edge_len < 1e-12f) continue;

        // Unit vectors along and perpendicular to edge
        algo::Vec2 u = edge / edge_len;
        algo::Vec2 v(-u.y, u.x);

        // Project all hull points onto u and v
        f32 min_u = std::numeric_limits<f32>::max();
        f32 max_u = std::numeric_limits<f32>::lowest();
        f32 min_v = std::numeric_limits<f32>::max();
        f32 max_v = std::numeric_limits<f32>::lowest();

        for (const auto& p : hull) {
            algo::Vec2 d = p - hull[i];
            f32 pu = d.dot(u);
            f32 pv = d.dot(v);
            if (pu < min_u) min_u = pu;
            if (pu > max_u) max_u = pu;
            if (pv < min_v) min_v = pv;
            if (pv > max_v) max_v = pv;
        }

        f32 w = max_u - min_u;
        f32 h = max_v - min_v;
        f32 a = w * h;

        if (a < min_area) {
            min_area = a;
            result.width = w;
            result.height = h;
            result.angle = std::atan2(u.y, u.x);
            // Center in world coordinates
            f32 cu = (min_u + max_u) * 0.5f;
            f32 cv = (min_v + max_v) * 0.5f;
            result.center = hull[i] + u * cu + v * cv;
        }
    }

    return result;
}

// ---- min_enclosing_circle (Welzl's algorithm) ----

static Circle make_circle_from_1(algo::Vec2 p) {
    return {p, 0.0f};
}

static Circle make_circle_from_2(algo::Vec2 a, algo::Vec2 b) {
    algo::Vec2 c = (a + b) * 0.5f;
    return {c, a.distance(b) * 0.5f};
}

static Circle make_circle_from_3(algo::Vec2 a, algo::Vec2 b, algo::Vec2 c) {
    f32 ax = a.x, ay = a.y;
    f32 bx = b.x, by = b.y;
    f32 cx = c.x, cy = c.y;

    f32 d = 2.0f * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
    if (std::abs(d) < 1e-12f) {
        // Degenerate: pick the largest pair
        Circle c1 = make_circle_from_2(a, b);
        Circle c2 = make_circle_from_2(b, c);
        Circle c3 = make_circle_from_2(a, c);
        if (c1.radius >= c2.radius && c1.radius >= c3.radius) return c1;
        if (c2.radius >= c3.radius) return c2;
        return c3;
    }

    f32 ux = ((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by)) / d;
    f32 uy = ((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax)) / d;

    algo::Vec2 center(ux, uy);
    return {center, center.distance(a)};
}

static bool is_in_circle(const Circle& c, algo::Vec2 p) {
    return p.distance(c.center) <= c.radius + 1e-5f;
}

static Circle welzl_helper(
    std::vector<algo::Vec2>& pts, i32 n,
    std::vector<algo::Vec2>& boundary, i32 b_size)
{
    if (n == 0 || b_size == 3) {
        switch (b_size) {
            case 0: return {{0, 0}, 0};
            case 1: return make_circle_from_1(boundary[0]);
            case 2: return make_circle_from_2(boundary[0], boundary[1]);
            case 3: return make_circle_from_3(boundary[0], boundary[1], boundary[2]);
        }
        return {{0, 0}, 0};
    }

    Circle d = welzl_helper(pts, n - 1, boundary, b_size);
    if (is_in_circle(d, pts[n - 1])) return d;

    boundary.push_back(pts[n - 1]);
    Circle result = welzl_helper(pts, n - 1, boundary, b_size + 1);
    boundary.pop_back();
    return result;
}

Circle min_enclosing_circle(const std::vector<algo::Vec2>& points) {
    if (points.empty()) return {{0, 0}, 0};
    if (points.size() == 1) return make_circle_from_1(points[0]);
    if (points.size() == 2) return make_circle_from_2(points[0], points[1]);

    // Shuffle for expected O(n) performance
    std::vector<algo::Vec2> pts = points;
    std::mt19937 rng(42);
    std::shuffle(pts.begin(), pts.end(), rng);

    std::vector<algo::Vec2> boundary;
    boundary.reserve(3);
    return welzl_helper(pts, static_cast<i32>(pts.size()), boundary, 0);
}

// ---- Hu moments ----

HuMoments compute_hu_moments(const std::vector<algo::Vec2>& contour) {
    HuMoments hu{};
    if (contour.size() < 3) return hu;

    i32 n = static_cast<i32>(contour.size());

    // Raw moments
    f64 m00 = 0, m10 = 0, m01 = 0;
    f64 m20 = 0, m11 = 0, m02 = 0;
    f64 m30 = 0, m21 = 0, m12 = 0, m03 = 0;

    // Use Green's theorem to compute moments from contour
    for (i32 i = 0; i < n; ++i) {
        i32 j = (i + 1) % n;
        f64 xi = contour[i].x, yi = contour[i].y;
        f64 xj = contour[j].x, yj = contour[j].y;
        f64 a = xi * yj - xj * yi;

        m00 += a;
        m10 += a * (xi + xj);
        m01 += a * (yi + yj);
        m20 += a * (xi * xi + xi * xj + xj * xj);
        m11 += a * (2.0 * xi * yi + xi * yj + xj * yi + 2.0 * xj * yj);
        m02 += a * (yi * yi + yi * yj + yj * yj);
        m30 += a * (xi * xi * xi + xi * xi * xj + xi * xj * xj + xj * xj * xj);
        m21 += a * (xi * xi * yi + xi * xi * yj / 3.0 + 2.0 * xi * xj * yi / 3.0
                   + 2.0 * xi * xj * yj / 3.0 + xj * xj * yi / 3.0 + xj * xj * yj);
        m12 += a * (xi * yi * yi + xj * yi * yi / 3.0 + 2.0 * xi * yi * yj / 3.0
                   + 2.0 * xj * yi * yj / 3.0 + xi * yj * yj / 3.0 + xj * yj * yj);
        m03 += a * (yi * yi * yi + yi * yi * yj + yi * yj * yj + yj * yj * yj);
    }

    m00 *= 0.5;
    m10 /= 6.0;
    m01 /= 6.0;
    m20 /= 12.0;
    m11 /= 24.0;
    m02 /= 12.0;
    m30 /= 20.0;
    m21 /= 2.0;  // already divided partially above
    m12 /= 2.0;
    m03 /= 20.0;

    if (std::abs(m00) < 1e-12) return hu;

    // Centroid
    f64 cx = m10 / m00;
    f64 cy = m01 / m00;

    // Central moments
    f64 mu20 = m20 - cx * m10;
    f64 mu11 = m11 - cx * m01;
    f64 mu02 = m02 - cy * m01;
    f64 mu30 = m30 - 3.0 * cx * m20 + 2.0 * cx * cx * m10;
    f64 mu21 = m21 - 2.0 * cx * m11 - cy * m20 + 2.0 * cx * cx * m01;
    f64 mu12 = m12 - 2.0 * cy * m11 - cx * m02 + 2.0 * cy * cy * m10;
    f64 mu03 = m03 - 3.0 * cy * m02 + 2.0 * cy * cy * m01;

    // Normalized central moments
    f64 m00_abs = std::abs(m00);
    f64 n20 = mu20 / (m00_abs * m00_abs);
    f64 n11 = mu11 / (m00_abs * m00_abs);
    f64 n02 = mu02 / (m00_abs * m00_abs);
    f64 n30 = mu30 / (m00_abs * m00_abs * std::sqrt(m00_abs));
    f64 n21 = mu21 / (m00_abs * m00_abs * std::sqrt(m00_abs));
    f64 n12 = mu12 / (m00_abs * m00_abs * std::sqrt(m00_abs));
    f64 n03 = mu03 / (m00_abs * m00_abs * std::sqrt(m00_abs));

    // 7 Hu invariants
    hu.h[0] = n20 + n02;
    hu.h[1] = (n20 - n02) * (n20 - n02) + 4.0 * n11 * n11;
    hu.h[2] = (n30 - 3.0 * n12) * (n30 - 3.0 * n12)
            + (3.0 * n21 - n03) * (3.0 * n21 - n03);
    hu.h[3] = (n30 + n12) * (n30 + n12) + (n21 + n03) * (n21 + n03);
    hu.h[4] = (n30 - 3.0 * n12) * (n30 + n12)
            * ((n30 + n12) * (n30 + n12) - 3.0 * (n21 + n03) * (n21 + n03))
            + (3.0 * n21 - n03) * (n21 + n03)
            * (3.0 * (n30 + n12) * (n30 + n12) - (n21 + n03) * (n21 + n03));
    hu.h[5] = (n20 - n02) * ((n30 + n12) * (n30 + n12) - (n21 + n03) * (n21 + n03))
            + 4.0 * n11 * (n30 + n12) * (n21 + n03);
    hu.h[6] = (3.0 * n21 - n03) * (n30 + n12)
            * ((n30 + n12) * (n30 + n12) - 3.0 * (n21 + n03) * (n21 + n03))
            - (n30 - 3.0 * n12) * (n21 + n03)
            * (3.0 * (n30 + n12) * (n30 + n12) - (n21 + n03) * (n21 + n03));

    return hu;
}

// ---- match_shapes ----

f32 match_shapes(const Contour& a, const Contour& b) {
    auto ha = compute_hu_moments(a.points);
    auto hb = compute_hu_moments(b.points);

    f64 sum = 0.0;
    for (i32 i = 0; i < 7; ++i) {
        f64 ai = (std::abs(ha.h[i]) > 1e-20) ? std::log10(std::abs(ha.h[i])) : 0.0;
        f64 bi = (std::abs(hb.h[i]) > 1e-20) ? std::log10(std::abs(hb.h[i])) : 0.0;
        sum += std::abs(ai - bi);
    }
    return static_cast<f32>(sum);
}

} // namespace hola::cv
