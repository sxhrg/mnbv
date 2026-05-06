// hola/geo/mesh.cpp - Simple 2D triangle mesh implementation
#include "hola/geo/mesh.h"
#include <cmath>
#include <algorithm>
#include <limits>
#include <vector>

namespace hola::geo {

void Mesh2D::add_vertex(const Vertex2D& v) {
    vertices_.push_back(v);
}

void Mesh2D::add_triangle(u32 i0, u32 i1, u32 i2) {
    indices_.push_back(i0);
    indices_.push_back(i1);
    indices_.push_back(i2);
}

void Mesh2D::clear() {
    vertices_.clear();
    indices_.clear();
}

Mesh2D Mesh2D::quad(f32 x, f32 y, f32 w, f32 h) {
    Mesh2D mesh;
    mesh.add_vertex({{x,     y},     {0.0f, 0.0f}});
    mesh.add_vertex({{x + w, y},     {1.0f, 0.0f}});
    mesh.add_vertex({{x + w, y + h}, {1.0f, 1.0f}});
    mesh.add_vertex({{x,     y + h}, {0.0f, 1.0f}});
    mesh.add_triangle(0, 1, 2);
    mesh.add_triangle(0, 2, 3);
    return mesh;
}

void Mesh2D::transform(const algo::Mat3& matrix) {
    for (auto& v : vertices_) {
        v.position = matrix.transform_point(v.position);
    }
}

Path::BBox Mesh2D::bounding_box() const {
    if (vertices_.empty()) {
        return {0.0f, 0.0f, 0.0f, 0.0f};
    }

    f32 min_x = std::numeric_limits<f32>::max();
    f32 min_y = std::numeric_limits<f32>::max();
    f32 max_x = std::numeric_limits<f32>::lowest();
    f32 max_y = std::numeric_limits<f32>::lowest();

    for (const auto& v : vertices_) {
        min_x = std::min(min_x, v.position.x);
        min_y = std::min(min_y, v.position.y);
        max_x = std::max(max_x, v.position.x);
        max_y = std::max(max_y, v.position.y);
    }

    return {min_x, min_y, max_x, max_y};
}

// ---- Ear clipping triangulation ----

static f32 triangle_cross(algo::Vec2 a, algo::Vec2 b, algo::Vec2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

static bool point_in_triangle(algo::Vec2 p, algo::Vec2 a, algo::Vec2 b, algo::Vec2 c) {
    f32 d1 = triangle_cross(p, a, b);
    f32 d2 = triangle_cross(p, b, c);
    f32 d3 = triangle_cross(p, c, a);

    bool has_neg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
    bool has_pos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);

    return !(has_neg && has_pos);
}

static bool is_ear(const std::vector<algo::Vec2>& poly, const std::vector<i32>& idx, i32 prev, i32 cur, i32 next, bool ccw) {
    algo::Vec2 a = poly[idx[prev]];
    algo::Vec2 b = poly[idx[cur]];
    algo::Vec2 c = poly[idx[next]];

    f32 cross = triangle_cross(a, b, c);
    // For CCW polygon, ear triangles have positive cross product
    if (ccw && cross <= 0.0f) return false;
    if (!ccw && cross >= 0.0f) return false;

    // Check no other vertex is inside this triangle
    i32 n = static_cast<i32>(idx.size());
    for (i32 i = 0; i < n; ++i) {
        if (i == prev || i == cur || i == next) continue;
        if (point_in_triangle(poly[idx[i]], a, b, c)) return false;
    }

    return true;
}

Result<Mesh2D> Mesh2D::from_path(const Path& flattened_path) {
    // Extract polygon vertices
    std::vector<algo::Vec2> poly;
    const auto& cmds = flattened_path.commands();
    const auto& pts = flattened_path.points();
    i32 pt_idx = 0;

    for (auto cmd : cmds) {
        switch (cmd) {
        case PathCmd::MoveTo:
            poly.push_back(pts[pt_idx++]);
            break;
        case PathCmd::LineTo:
            poly.push_back(pts[pt_idx++]);
            break;
        case PathCmd::QuadTo:
            pt_idx += 2;
            break;
        case PathCmd::CubicTo:
            pt_idx += 3;
            break;
        case PathCmd::Close:
            break;
        }
    }

    // Remove duplicate closing vertex
    if (poly.size() >= 2 && poly.front() == poly.back()) {
        poly.pop_back();
    }

    i32 n = static_cast<i32>(poly.size());
    if (n < 3) {
        return Status::invalid_argument("Path must have at least 3 vertices for triangulation", "geo");
    }

    // Determine winding
    f32 area = 0.0f;
    for (i32 i = 0; i < n; ++i) {
        const auto& a = poly[i];
        const auto& b = poly[(i + 1) % n];
        area += a.x * b.y - b.x * a.y;
    }
    bool ccw = area > 0.0f;

    Mesh2D mesh;

    // Compute bounding box for UV generation
    f32 min_x = std::numeric_limits<f32>::max();
    f32 min_y = std::numeric_limits<f32>::max();
    f32 max_x = std::numeric_limits<f32>::lowest();
    f32 max_y = std::numeric_limits<f32>::lowest();
    for (const auto& p : poly) {
        min_x = std::min(min_x, p.x);
        min_y = std::min(min_y, p.y);
        max_x = std::max(max_x, p.x);
        max_y = std::max(max_y, p.y);
    }
    f32 range_x = max_x - min_x;
    f32 range_y = max_y - min_y;
    if (range_x < 1e-10f) range_x = 1.0f;
    if (range_y < 1e-10f) range_y = 1.0f;

    // Add vertices with UVs
    for (const auto& p : poly) {
        Vertex2D v;
        v.position = p;
        v.uv = {(p.x - min_x) / range_x, (p.y - min_y) / range_y};
        v.color = 0xFFFFFFFF;
        mesh.add_vertex(v);
    }

    // Ear clipping
    std::vector<i32> remaining;
    remaining.reserve(n);
    for (i32 i = 0; i < n; ++i) remaining.push_back(i);

    i32 max_iterations = n * n; // safety limit
    i32 iterations = 0;

    while (static_cast<i32>(remaining.size()) > 2 && iterations < max_iterations) {
        bool found_ear = false;
        i32 rn = static_cast<i32>(remaining.size());

        for (i32 i = 0; i < rn; ++i) {
            i32 prev = (i - 1 + rn) % rn;
            i32 next = (i + 1) % rn;

            if (is_ear(poly, remaining, prev, i, next, ccw)) {
                mesh.add_triangle(
                    static_cast<u32>(remaining[prev]),
                    static_cast<u32>(remaining[i]),
                    static_cast<u32>(remaining[next])
                );
                remaining.erase(remaining.begin() + i);
                found_ear = true;
                break;
            }
        }

        if (!found_ear) break;
        ++iterations;
    }

    return mesh;
}

} // namespace hola::geo
