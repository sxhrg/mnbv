// hola/geo/path.cpp - 2D vector path implementation
#include "hola/geo/path.h"
#include "hola/geo/curve.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <limits>

namespace hola::geo {

// ---- Building commands ----

void Path::move_to(f32 x, f32 y) {
    commands_.push_back(PathCmd::MoveTo);
    points_.push_back({x, y});
}

void Path::line_to(f32 x, f32 y) {
    commands_.push_back(PathCmd::LineTo);
    points_.push_back({x, y});
}

void Path::quad_to(f32 cx, f32 cy, f32 x, f32 y) {
    commands_.push_back(PathCmd::QuadTo);
    points_.push_back({cx, cy});
    points_.push_back({x, y});
}

void Path::cubic_to(f32 c1x, f32 c1y, f32 c2x, f32 c2y, f32 x, f32 y) {
    commands_.push_back(PathCmd::CubicTo);
    points_.push_back({c1x, c1y});
    points_.push_back({c2x, c2y});
    points_.push_back({x, y});
}

void Path::close() {
    commands_.push_back(PathCmd::Close);
}

// ---- Common shapes ----

Path Path::rect(f32 x, f32 y, f32 w, f32 h) {
    Path p;
    p.move_to(x, y);
    p.line_to(x + w, y);
    p.line_to(x + w, y + h);
    p.line_to(x, y + h);
    p.close();
    return p;
}

Path Path::rounded_rect(f32 x, f32 y, f32 w, f32 h, f32 radius) {
    if (radius <= 0.0f) return rect(x, y, w, h);

    f32 r = std::min(radius, std::min(w * 0.5f, h * 0.5f));
    constexpr f32 kappa = 0.5522847498f; // 4*(sqrt(2)-1)/3
    f32 k = r * kappa;

    Path p;
    // Start at top-left after the corner
    p.move_to(x + r, y);
    // Top edge
    p.line_to(x + w - r, y);
    // Top-right corner
    p.cubic_to(x + w - r + k, y, x + w, y + r - k, x + w, y + r);
    // Right edge
    p.line_to(x + w, y + h - r);
    // Bottom-right corner
    p.cubic_to(x + w, y + h - r + k, x + w - r + k, y + h, x + w - r, y + h);
    // Bottom edge
    p.line_to(x + r, y + h);
    // Bottom-left corner
    p.cubic_to(x + r - k, y + h, x, y + h - r + k, x, y + h - r);
    // Left edge
    p.line_to(x, y + r);
    // Top-left corner
    p.cubic_to(x, y + r - k, x + r - k, y, x + r, y);
    p.close();
    return p;
}

Path Path::circle(f32 cx, f32 cy, f32 radius, i32 segments) {
    return ellipse(cx, cy, radius, radius, segments);
}

Path Path::ellipse(f32 cx, f32 cy, f32 rx, f32 ry, i32 /*segments*/) {
    // Approximate with 4 cubic bezier quarter arcs
    constexpr f32 kappa = 0.5522847498f;
    f32 kx = rx * kappa;
    f32 ky = ry * kappa;

    Path p;
    // Start at right
    p.move_to(cx + rx, cy);
    // Right to bottom
    p.cubic_to(cx + rx, cy + ky, cx + kx, cy + ry, cx, cy + ry);
    // Bottom to left
    p.cubic_to(cx - kx, cy + ry, cx - rx, cy + ky, cx - rx, cy);
    // Left to top
    p.cubic_to(cx - rx, cy - ky, cx - kx, cy - ry, cx, cy - ry);
    // Top to right
    p.cubic_to(cx + kx, cy - ry, cx + rx, cy - ky, cx + rx, cy);
    p.close();
    return p;
}

// ---- Queries ----

bool Path::empty() const {
    return commands_.empty();
}

i32 Path::command_count() const {
    return static_cast<i32>(commands_.size());
}

i32 Path::point_count() const {
    return static_cast<i32>(points_.size());
}

// ---- Bounding box ----

Path::BBox Path::bounding_box() const {
    if (points_.empty()) {
        return {0.0f, 0.0f, 0.0f, 0.0f};
    }

    f32 min_x = std::numeric_limits<f32>::max();
    f32 min_y = std::numeric_limits<f32>::max();
    f32 max_x = std::numeric_limits<f32>::lowest();
    f32 max_y = std::numeric_limits<f32>::lowest();

    for (const auto& pt : points_) {
        min_x = std::min(min_x, pt.x);
        min_y = std::min(min_y, pt.y);
        max_x = std::max(max_x, pt.x);
        max_y = std::max(max_y, pt.y);
    }

    return {min_x, min_y, max_x, max_y};
}

// ---- Flatten ----

Path Path::flatten(f32 tolerance) const {
    Path result;
    if (commands_.empty()) return result;

    i32 pt_idx = 0;
    algo::Vec2 current{0.0f, 0.0f};
    algo::Vec2 subpath_start{0.0f, 0.0f};

    for (auto cmd : commands_) {
        switch (cmd) {
        case PathCmd::MoveTo: {
            current = points_[pt_idx++];
            subpath_start = current;
            result.move_to(current.x, current.y);
            break;
        }
        case PathCmd::LineTo: {
            current = points_[pt_idx++];
            result.line_to(current.x, current.y);
            break;
        }
        case PathCmd::QuadTo: {
            algo::Vec2 ctrl = points_[pt_idx++];
            algo::Vec2 end = points_[pt_idx++];
            std::vector<algo::Vec2> flat;
            flatten_quadratic(current, ctrl, end, flat, tolerance);
            // Skip first point (it's current)
            for (i32 i = 1; i < static_cast<i32>(flat.size()); ++i) {
                result.line_to(flat[i].x, flat[i].y);
            }
            current = end;
            break;
        }
        case PathCmd::CubicTo: {
            algo::Vec2 c1 = points_[pt_idx++];
            algo::Vec2 c2 = points_[pt_idx++];
            algo::Vec2 end = points_[pt_idx++];
            std::vector<algo::Vec2> flat;
            flatten_cubic(current, c1, c2, end, flat, tolerance);
            for (i32 i = 1; i < static_cast<i32>(flat.size()); ++i) {
                result.line_to(flat[i].x, flat[i].y);
            }
            current = end;
            break;
        }
        case PathCmd::Close: {
            result.close();
            current = subpath_start;
            break;
        }
        }
    }

    return result;
}

// ---- Length ----

f32 Path::length() const {
    Path flat = flatten();
    f32 total = 0.0f;

    i32 pt_idx = 0;
    algo::Vec2 current{0.0f, 0.0f};

    for (auto cmd : flat.commands_) {
        switch (cmd) {
        case PathCmd::MoveTo:
            current = flat.points_[pt_idx++];
            break;
        case PathCmd::LineTo: {
            algo::Vec2 next = flat.points_[pt_idx++];
            total += current.distance(next);
            current = next;
            break;
        }
        case PathCmd::Close:
            break;
        default:
            break;
        }
    }

    return total;
}

// ---- Point at t ----

algo::Vec2 Path::point_at(f32 t) const {
    Path flat = flatten();
    f32 total_len = 0.0f;

    // First pass: compute total length
    {
        i32 pt_idx = 0;
        algo::Vec2 current{0.0f, 0.0f};
        for (auto cmd : flat.commands_) {
            switch (cmd) {
            case PathCmd::MoveTo:
                current = flat.points_[pt_idx++];
                break;
            case PathCmd::LineTo: {
                algo::Vec2 next = flat.points_[pt_idx++];
                total_len += current.distance(next);
                current = next;
                break;
            }
            default:
                break;
            }
        }
    }

    if (total_len <= 0.0f) {
        return points_.empty() ? algo::Vec2{0.0f, 0.0f} : points_[0];
    }

    f32 target = algo::clamp(t, 0.0f, 1.0f) * total_len;
    f32 accumulated = 0.0f;

    i32 pt_idx = 0;
    algo::Vec2 current{0.0f, 0.0f};

    for (auto cmd : flat.commands_) {
        switch (cmd) {
        case PathCmd::MoveTo:
            current = flat.points_[pt_idx++];
            break;
        case PathCmd::LineTo: {
            algo::Vec2 next = flat.points_[pt_idx++];
            f32 seg_len = current.distance(next);
            if (accumulated + seg_len >= target && seg_len > 0.0f) {
                f32 frac = (target - accumulated) / seg_len;
                return current.lerp(next, frac);
            }
            accumulated += seg_len;
            current = next;
            break;
        }
        default:
            break;
        }
    }

    return current;
}

// ---- Transform ----

void Path::transform(const algo::Mat3& matrix) {
    for (auto& pt : points_) {
        pt = matrix.transform_point(pt);
    }
}

// ---- Reverse ----

void Path::reverse() {
    if (commands_.empty()) return;

    // Collect subpaths, then reverse each
    struct Subpath {
        i32 cmd_start;
        i32 cmd_end; // exclusive
        i32 pt_start;
        i32 pt_end;  // exclusive
        bool closed;
    };

    std::vector<Subpath> subpaths;
    i32 pt_idx = 0;
    i32 cmd_start = 0;
    i32 pt_start = 0;

    for (i32 i = 0; i < static_cast<i32>(commands_.size()); ++i) {
        switch (commands_[i]) {
        case PathCmd::MoveTo:
            if (i > 0 && cmd_start < i) {
                bool closed = commands_[i - 1] == PathCmd::Close;
                subpaths.push_back({cmd_start, i, pt_start, pt_idx, closed});
            }
            cmd_start = i;
            pt_start = pt_idx;
            pt_idx++;
            break;
        case PathCmd::LineTo:
            pt_idx++;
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
    // Last subpath
    {
        bool closed = !commands_.empty() && commands_.back() == PathCmd::Close;
        subpaths.push_back({cmd_start, static_cast<i32>(commands_.size()), pt_start, pt_idx, closed});
    }

    std::vector<PathCmd> new_cmds;
    std::vector<algo::Vec2> new_pts;

    for (auto& sp : subpaths) {
        // Collect commands and points for this subpath in reverse
        struct CmdPts {
            PathCmd cmd;
            std::vector<algo::Vec2> pts;
        };
        std::vector<CmdPts> entries;
        i32 pi = sp.pt_start;
        for (i32 ci = sp.cmd_start; ci < sp.cmd_end; ++ci) {
            CmdPts e;
            e.cmd = commands_[ci];
            switch (e.cmd) {
            case PathCmd::MoveTo:
                e.pts.push_back(points_[pi++]);
                break;
            case PathCmd::LineTo:
                e.pts.push_back(points_[pi++]);
                break;
            case PathCmd::QuadTo:
                e.pts.push_back(points_[pi++]);
                e.pts.push_back(points_[pi++]);
                break;
            case PathCmd::CubicTo:
                e.pts.push_back(points_[pi++]);
                e.pts.push_back(points_[pi++]);
                e.pts.push_back(points_[pi++]);
                break;
            case PathCmd::Close:
                break;
            }
            entries.push_back(std::move(e));
        }

        // Find the last endpoint to use as the new MoveTo
        algo::Vec2 last_pt = entries[0].pts[0]; // moveto point as fallback
        for (i32 i = static_cast<i32>(entries.size()) - 1; i >= 0; --i) {
            if (!entries[i].pts.empty()) {
                last_pt = entries[i].pts.back();
                break;
            }
        }

        new_cmds.push_back(PathCmd::MoveTo);
        new_pts.push_back(last_pt);

        // Walk entries in reverse, skipping MoveTo and Close
        for (i32 i = static_cast<i32>(entries.size()) - 1; i >= 1; --i) {
            auto& e = entries[i];
            if (e.cmd == PathCmd::Close) continue;

            // The "from" point is the endpoint of the previous entry
            algo::Vec2 from_pt = entries[0].pts[0]; // default to moveto
            for (i32 j = i - 1; j >= 0; --j) {
                if (!entries[j].pts.empty()) {
                    from_pt = entries[j].pts.back();
                    break;
                }
            }

            switch (e.cmd) {
            case PathCmd::LineTo:
                new_cmds.push_back(PathCmd::LineTo);
                new_pts.push_back(from_pt);
                break;
            case PathCmd::QuadTo:
                new_cmds.push_back(PathCmd::QuadTo);
                new_pts.push_back(e.pts[0]); // control point stays
                new_pts.push_back(from_pt);
                break;
            case PathCmd::CubicTo:
                new_cmds.push_back(PathCmd::CubicTo);
                new_pts.push_back(e.pts[1]); // swap ctrl1 and ctrl2
                new_pts.push_back(e.pts[0]);
                new_pts.push_back(from_pt);
                break;
            default:
                break;
            }
        }

        if (sp.closed) {
            new_cmds.push_back(PathCmd::Close);
        }
    }

    commands_ = std::move(new_cmds);
    points_ = std::move(new_pts);
}

} // namespace hola::geo
