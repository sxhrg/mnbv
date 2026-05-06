#include "hola/img/selection.h"
#include "hola/img/convert.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <queue>
#include <cstring>

namespace hola::img {

namespace {

f32 selection_strength_from_mask_pixel(const Image& mask, const u8* pixel) {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 0.0f;
    unpack_pixel(pixel, mask.format(), r, g, b, a);

    const auto& info = mask.format_info();
    if (info.channels <= 1) {
        return info.has_alpha
            ? algo::clamp(a, 0.0f, 1.0f)
            : algo::clamp(r, 0.0f, 1.0f);
    }

    const f32 luminance = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    if (!info.has_alpha) {
        return algo::clamp(luminance, 0.0f, 1.0f);
    }
    if (luminance <= 1.0e-6f) {
        return algo::clamp(a, 0.0f, 1.0f);
    }
    return algo::clamp(luminance * a, 0.0f, 1.0f);
}

} // namespace

std::shared_ptr<Selection> Selection::create(i32 width, i32 height) {
    auto sel = std::shared_ptr<Selection>(new Selection());
    sel->width_ = width;
    sel->height_ = height;
    sel->data_.resize(static_cast<size_t>(width) * height, 0.0f);
    return sel;
}

std::shared_ptr<Selection> Selection::from_image(const Image& mask) {
    auto sel = create(mask.width(), mask.height());
    const auto& info = mask.format_info();
    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < mask.height(); ++y) {
        const u8* row = mask.row(y);
        for (i32 x = 0; x < mask.width(); ++x) {
            sel->data_[static_cast<size_t>(y) * sel->width_ + x] =
                selection_strength_from_mask_pixel(mask, row + x * bpp);
        }
    }
    return sel;
}

f32 Selection::at(i32 x, i32 y) const {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return 0.0f;
    return data_[static_cast<size_t>(y) * width_ + x];
}

void Selection::set(i32 x, i32 y, f32 value) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    data_[static_cast<size_t>(y) * width_ + x] = algo::clamp(value, 0.0f, 1.0f);
}

void Selection::select_all() {
    std::fill(data_.begin(), data_.end(), 1.0f);
}

void Selection::deselect_all() {
    std::fill(data_.begin(), data_.end(), 0.0f);
}

void Selection::invert() {
    for (auto& v : data_) {
        v = 1.0f - v;
    }
}

void Selection::add(const Selection& other) {
    i32 w = std::min(width_, other.width_);
    i32 h = std::min(height_, other.height_);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            size_t idx = static_cast<size_t>(y) * width_ + x;
            size_t oidx = static_cast<size_t>(y) * other.width_ + x;
            data_[idx] = std::min(1.0f, data_[idx] + other.data_[oidx]);
        }
    }
}

void Selection::subtract(const Selection& other) {
    i32 w = std::min(width_, other.width_);
    i32 h = std::min(height_, other.height_);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            size_t idx = static_cast<size_t>(y) * width_ + x;
            size_t oidx = static_cast<size_t>(y) * other.width_ + x;
            data_[idx] = std::max(0.0f, data_[idx] - other.data_[oidx]);
        }
    }
}

void Selection::intersect(const Selection& other) {
    i32 w = std::min(width_, other.width_);
    i32 h = std::min(height_, other.height_);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            size_t idx = static_cast<size_t>(y) * width_ + x;
            size_t oidx = static_cast<size_t>(y) * other.width_ + x;
            data_[idx] = std::min(data_[idx], other.data_[oidx]);
        }
        // Zero out columns beyond other's width
        for (i32 x = w; x < width_; ++x) {
            data_[static_cast<size_t>(y) * width_ + x] = 0.0f;
        }
    }
    // Zero out rows beyond other's height
    for (i32 y = h; y < height_; ++y) {
        for (i32 x = 0; x < width_; ++x) {
            data_[static_cast<size_t>(y) * width_ + x] = 0.0f;
        }
    }
}

void Selection::feather(f32 radius) {
    if (radius <= 0.0f) return;

    // Gaussian blur approximation using box blur (3 passes)
    i32 r = std::max(1, static_cast<i32>(std::round(radius)));
    std::vector<f32> temp(data_.size());

    auto box_blur_h = [&](const std::vector<f32>& src, std::vector<f32>& dst) {
        for (i32 y = 0; y < height_; ++y) {
            f32 sum = 0.0f;
            i32 count = 0;
            // Initialize window
            for (i32 x = 0; x <= r && x < width_; ++x) {
                sum += src[static_cast<size_t>(y) * width_ + x];
                count++;
            }
            for (i32 x = 0; x < width_; ++x) {
                dst[static_cast<size_t>(y) * width_ + x] = sum / static_cast<f32>(count);
                // Slide window
                i32 add_x = x + r + 1;
                i32 rem_x = x - r;
                if (add_x < width_) { sum += src[static_cast<size_t>(y) * width_ + add_x]; count++; }
                if (rem_x >= 0) { sum -= src[static_cast<size_t>(y) * width_ + rem_x]; count--; }
            }
        }
    };

    auto box_blur_v = [&](const std::vector<f32>& src, std::vector<f32>& dst) {
        for (i32 x = 0; x < width_; ++x) {
            f32 sum = 0.0f;
            i32 count = 0;
            for (i32 y = 0; y <= r && y < height_; ++y) {
                sum += src[static_cast<size_t>(y) * width_ + x];
                count++;
            }
            for (i32 y = 0; y < height_; ++y) {
                dst[static_cast<size_t>(y) * width_ + x] = sum / static_cast<f32>(count);
                i32 add_y = y + r + 1;
                i32 rem_y = y - r;
                if (add_y < height_) { sum += src[static_cast<size_t>(add_y) * width_ + x]; count++; }
                if (rem_y >= 0) { sum -= src[static_cast<size_t>(rem_y) * width_ + x]; count--; }
            }
        }
    };

    // 3-pass box blur approximates Gaussian
    for (i32 pass = 0; pass < 3; ++pass) {
        box_blur_h(data_, temp);
        box_blur_v(temp, data_);
    }
}

void Selection::expand(i32 pixels) {
    if (pixels <= 0) return;
    std::vector<f32> result(data_.size(), 0.0f);
    for (i32 y = 0; y < height_; ++y) {
        for (i32 x = 0; x < width_; ++x) {
            f32 max_val = 0.0f;
            for (i32 dy = -pixels; dy <= pixels; ++dy) {
                for (i32 dx = -pixels; dx <= pixels; ++dx) {
                    if (dx * dx + dy * dy > pixels * pixels) continue;
                    i32 nx = x + dx, ny = y + dy;
                    if (nx >= 0 && nx < width_ && ny >= 0 && ny < height_) {
                        max_val = std::max(max_val, data_[static_cast<size_t>(ny) * width_ + nx]);
                    }
                }
            }
            result[static_cast<size_t>(y) * width_ + x] = max_val;
        }
    }
    data_ = std::move(result);
}

void Selection::contract(i32 pixels) {
    if (pixels <= 0) return;
    std::vector<f32> result(data_.size(), 0.0f);
    for (i32 y = 0; y < height_; ++y) {
        for (i32 x = 0; x < width_; ++x) {
            f32 min_val = 1.0f;
            for (i32 dy = -pixels; dy <= pixels; ++dy) {
                for (i32 dx = -pixels; dx <= pixels; ++dx) {
                    if (dx * dx + dy * dy > pixels * pixels) continue;
                    i32 nx = x + dx, ny = y + dy;
                    if (nx >= 0 && nx < width_ && ny >= 0 && ny < height_) {
                        min_val = std::min(min_val, data_[static_cast<size_t>(ny) * width_ + nx]);
                    } else {
                        min_val = 0.0f;
                    }
                }
            }
            result[static_cast<size_t>(y) * width_ + x] = min_val;
        }
    }
    data_ = std::move(result);
}

std::shared_ptr<Selection> Selection::from_rect(i32 w, i32 h, i32 x, i32 y, i32 rw, i32 rh) {
    auto sel = create(w, h);
    for (i32 ry = y; ry < y + rh && ry < h; ++ry) {
        if (ry < 0) continue;
        for (i32 rx = x; rx < x + rw && rx < w; ++rx) {
            if (rx < 0) continue;
            sel->data_[static_cast<size_t>(ry) * w + rx] = 1.0f;
        }
    }
    return sel;
}

std::shared_ptr<Selection> Selection::from_ellipse(i32 w, i32 h, i32 cx, i32 cy, i32 rx, i32 ry) {
    auto sel = create(w, h);
    if (rx <= 0 || ry <= 0) return sel;
    f32 frx = static_cast<f32>(rx);
    f32 fry = static_cast<f32>(ry);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 dx = static_cast<f32>(x - cx) / frx;
            f32 dy = static_cast<f32>(y - cy) / fry;
            f32 dist_sq = dx * dx + dy * dy;
            if (dist_sq <= 1.0f) {
                sel->data_[static_cast<size_t>(y) * w + x] = 1.0f;
            } else if (dist_sq <= 1.02f) {
                // Slight anti-aliasing at edge
                f32 t = (dist_sq - 1.0f) / 0.02f;
                sel->data_[static_cast<size_t>(y) * w + x] = std::max(0.0f, 1.0f - t);
            }
        }
    }
    return sel;
}

std::shared_ptr<Selection> Selection::from_path(i32 w, i32 h, const geo::Path& path) {
    auto sel = create(w, h);
    // Flatten path to line segments, then use scanline fill
    auto flat = path.flatten(0.5f);
    const auto& pts = flat.points();
    const auto& cmds = flat.commands();
    if (pts.empty()) return sel;

    // Collect edges from the flattened path
    struct Edge { f32 x0, y0, x1, y1; };
    std::vector<Edge> edges;
    algo::Vec2 current{0, 0};
    algo::Vec2 subpath_start{0, 0};
    size_t pt_idx = 0;

    for (auto cmd : cmds) {
        switch (cmd) {
        case geo::PathCmd::MoveTo:
            current = pts[pt_idx++];
            subpath_start = current;
            break;
        case geo::PathCmd::LineTo: {
            auto next = pts[pt_idx++];
            edges.push_back({current.x, current.y, next.x, next.y});
            current = next;
            break;
        }
        case geo::PathCmd::Close:
            if (current.x != subpath_start.x || current.y != subpath_start.y) {
                edges.push_back({current.x, current.y, subpath_start.x, subpath_start.y});
            }
            current = subpath_start;
            break;
        default:
            break;
        }
    }

    // Scanline fill using even-odd rule
    for (i32 y = 0; y < h; ++y) {
        f32 scan_y = static_cast<f32>(y) + 0.5f;
        std::vector<f32> intersections;
        for (const auto& e : edges) {
            f32 y0 = e.y0, y1 = e.y1;
            if ((scan_y < y0 && scan_y < y1) || (scan_y >= y0 && scan_y >= y1)) continue;
            f32 t = (scan_y - y0) / (y1 - y0);
            f32 ix = e.x0 + t * (e.x1 - e.x0);
            intersections.push_back(ix);
        }
        std::sort(intersections.begin(), intersections.end());
        for (size_t i = 0; i + 1 < intersections.size(); i += 2) {
            i32 x0 = std::max(0, static_cast<i32>(std::ceil(intersections[i])));
            i32 x1 = std::min(w - 1, static_cast<i32>(std::floor(intersections[i + 1])));
            for (i32 x = x0; x <= x1; ++x) {
                sel->data_[static_cast<size_t>(y) * w + x] = 1.0f;
            }
        }
    }
    return sel;
}

std::shared_ptr<Selection> Selection::from_color(const Image& image, i32 x, i32 y, f32 tolerance) {
    auto sel = create(image.width(), image.height());
    if (x < 0 || x >= image.width() || y < 0 || y >= image.height()) return sel;

    const auto& info = image.format_info();
    i32 bpp = info.bytes_per_pixel;

    // Get reference color
    f32 ref_r, ref_g, ref_b, ref_a;
    unpack_pixel(image.row(y) + x * bpp, image.format(), ref_r, ref_g, ref_b, ref_a);

    // Flood fill using BFS
    i32 w = image.width(), h = image.height();
    std::vector<bool> visited(static_cast<size_t>(w) * h, false);
    std::queue<std::pair<i32, i32>> queue;
    queue.push({x, y});
    visited[static_cast<size_t>(y) * w + x] = true;

    while (!queue.empty()) {
        auto [cx, cy] = queue.front();
        queue.pop();

        f32 cr, cg, cb, ca;
        unpack_pixel(image.row(cy) + cx * bpp, image.format(), cr, cg, cb, ca);

        f32 diff = std::abs(cr - ref_r) + std::abs(cg - ref_g) + std::abs(cb - ref_b);
        if (diff <= tolerance * 3.0f) {
            sel->data_[static_cast<size_t>(cy) * w + cx] = 1.0f;

            // Add neighbors
            const i32 dx[] = {-1, 1, 0, 0};
            const i32 dy[] = {0, 0, -1, 1};
            for (i32 d = 0; d < 4; ++d) {
                i32 nx = cx + dx[d], ny = cy + dy[d];
                if (nx >= 0 && nx < w && ny >= 0 && ny < h &&
                    !visited[static_cast<size_t>(ny) * w + nx]) {
                    visited[static_cast<size_t>(ny) * w + nx] = true;
                    queue.push({nx, ny});
                }
            }
        }
    }
    return sel;
}

Result<std::shared_ptr<Image>> Selection::apply_to(const Image& image) const {
    if (image.width() != width_ || image.height() != height_)
        return Status::invalid_argument("Selection and image dimensions must match", "img");

    auto res = Image::create(width_, height_, image.format());
    if (!res.ok()) return res.error();
    auto out = res.value();

    const auto& info = image.format_info();
    i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < height_; ++y) {
        const u8* src_row = image.row(y);
        u8* dst_row = out->row(y);
        for (i32 x = 0; x < width_; ++x) {
            f32 r, g, b, a;
            unpack_pixel(src_row + x * bpp, image.format(), r, g, b, a);
            const f32 sel_val = algo::clamp(data_[static_cast<size_t>(y) * width_ + x], 0.0f, 1.0f);
            if (info.has_alpha) {
                // Preserve straight color for alpha-capable formats and attenuate coverage only.
                a *= sel_val;
            } else {
                // Formats without alpha need the stored sample values attenuated directly.
                r *= sel_val;
                g *= sel_val;
                b *= sel_val;
            }
            pack_pixel(r, g, b, a, image.format(), dst_row + x * bpp);
        }
    }
    return out;
}

std::shared_ptr<Image> Selection::to_image() const {
    auto res = Image::create(width_, height_, PixelFormat::RGBA8);
    if (!res.ok()) return nullptr;
    auto img = res.value();
    const auto& info = img->format_info();
    i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < height_; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < width_; ++x) {
            f32 v = data_[static_cast<size_t>(y) * width_ + x];
            pack_pixel(v, v, v, 1.0f, img->format(), row + x * bpp);
        }
    }
    return img;
}

Selection::BBox Selection::bounding_box() const {
    i32 min_x = width_, min_y = height_, max_x = -1, max_y = -1;
    for (i32 y = 0; y < height_; ++y) {
        for (i32 x = 0; x < width_; ++x) {
            if (data_[static_cast<size_t>(y) * width_ + x] > 0.0f) {
                min_x = std::min(min_x, x);
                min_y = std::min(min_y, y);
                max_x = std::max(max_x, x);
                max_y = std::max(max_y, y);
            }
        }
    }
    if (max_x < 0) return {0, 0, 0, 0};
    return {min_x, min_y, max_x - min_x + 1, max_y - min_y + 1};
}

bool Selection::is_empty() const {
    for (const auto& v : data_) {
        if (v > 0.0f) return false;
    }
    return true;
}

f32 Selection::selected_percentage() const {
    if (data_.empty()) return 0.0f;
    f64 sum = 0.0;
    for (const auto& v : data_) sum += v;
    return static_cast<f32>(sum / static_cast<f64>(data_.size()) * 100.0);
}

} // namespace hola::img
