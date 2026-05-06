// hola/vis/framebuffer.cpp - CPU 帧缓冲区实现
#include "hola/vis/framebuffer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cassert>

namespace hola::vis {

// ============================================================
// 内部辅助
// ============================================================

static inline f64 fpart(f64 x)  { return x - std::floor(x); }
static inline f64 rfpart(f64 x) { return 1.0 - fpart(x); }

// ============================================================
// 构造 / resize
// ============================================================

FrameBuffer::FrameBuffer() = default;

FrameBuffer::FrameBuffer(i32 width, i32 height) {
    resize(width, height);
}

void FrameBuffer::resize(i32 width, i32 height) {
    width_  = (width  > 0) ? width  : 0;
    height_ = (height > 0) ? height : 0;
    pixels_.assign(byte_size(), 0xFF); // 默认白色
    clip_enabled_ = false;
}

// ============================================================
// 清除
// ============================================================

void FrameBuffer::clear(VisColor color) {
    if (empty()) return;
    const u8 r = to_u8(color.r);
    const u8 g = to_u8(color.g);
    const u8 b = to_u8(color.b);
    const u8 a = to_u8(color.a);

    // 如果是不透明纯色，用 memset 快速路径
    if (r == g && g == b && b == a) {
        std::memset(pixels_.data(), r, byte_size());
        return;
    }

    u8* p = pixels_.data();
    const size_t n = pixel_count();
    for (size_t i = 0; i < n; ++i, p += 4) {
        p[0] = r; p[1] = g; p[2] = b; p[3] = a;
    }
}

// ============================================================
// 静态辅助
// ============================================================

u8 FrameBuffer::to_u8(f32 v) {
    if (v <= 0.0f) return 0;
    if (v >= 1.0f) return 255;
    return static_cast<u8>(v * 255.0f + 0.5f);
}

// Porter-Duff source-over 单通道混合（预乘外部处理）
u8 FrameBuffer::blend_channel(u8 dst, u8 src, u8 alpha) {
    return static_cast<u8>((static_cast<u32>(src) * alpha +
                            static_cast<u32>(dst) * (255 - alpha) + 127) / 255);
}

// ============================================================
// 边界 / 裁剪
// ============================================================

bool FrameBuffer::in_bounds(i32 x, i32 y) const {
    return x >= 0 && x < width_ && y >= 0 && y < height_;
}

bool FrameBuffer::in_clip(i32 x, i32 y) const {
    if (!clip_enabled_) return true;
    return x >= clip_x_ && x < clip_x_ + clip_w_ &&
           y >= clip_y_ && y < clip_y_ + clip_h_;
}

size_t FrameBuffer::pixel_offset(i32 x, i32 y) const {
    return (static_cast<size_t>(y) * static_cast<size_t>(width_) +
            static_cast<size_t>(x)) * 4;
}

void FrameBuffer::set_clip(i32 x, i32 y, i32 w, i32 h) {
    clip_enabled_ = true;
    clip_x_ = x; clip_y_ = y; clip_w_ = w; clip_h_ = h;
}

void FrameBuffer::clear_clip() {
    clip_enabled_ = false;
}

// ============================================================
// 像素读写
// ============================================================

void FrameBuffer::set_pixel(i32 x, i32 y, VisColor color) {
    if (!in_bounds(x, y) || !in_clip(x, y)) return;
    u8* p = pixels_.data() + pixel_offset(x, y);
    p[0] = to_u8(color.r);
    p[1] = to_u8(color.g);
    p[2] = to_u8(color.b);
    p[3] = to_u8(color.a);
}

VisColor FrameBuffer::get_pixel(i32 x, i32 y) const {
    if (!in_bounds(x, y)) return {};
    const u8* p = pixels_.data() + pixel_offset(x, y);
    return VisColor{
        p[0] / 255.0f,
        p[1] / 255.0f,
        p[2] / 255.0f,
        p[3] / 255.0f
    };
}

// source-over alpha 混合
void FrameBuffer::blend_pixel(i32 x, i32 y, VisColor color) {
    if (!in_bounds(x, y) || !in_clip(x, y)) return;
    blend_pixel_unsafe(x, y, color);
}

void FrameBuffer::blend_pixel_unsafe(i32 x, i32 y, VisColor color) {
    u8* p = pixels_.data() + pixel_offset(x, y);
    const u8 sa = to_u8(color.a);
    if (sa == 255) {
        p[0] = to_u8(color.r);
        p[1] = to_u8(color.g);
        p[2] = to_u8(color.b);
        p[3] = 255;
        return;
    }
    if (sa == 0) return;

    // source-over: out_a = sa + da*(1-sa/255)
    const u32 da  = p[3];
    const u32 isa = 255 - sa;
    const u32 out_a = sa + (da * isa + 127) / 255;
    if (out_a == 0) { p[0]=p[1]=p[2]=p[3]=0; return; }

    p[0] = static_cast<u8>((to_u8(color.r) * sa + p[0] * da * isa / 255 + out_a/2) / out_a);
    p[1] = static_cast<u8>((to_u8(color.g) * sa + p[1] * da * isa / 255 + out_a/2) / out_a);
    p[2] = static_cast<u8>((to_u8(color.b) * sa + p[2] * da * isa / 255 + out_a/2) / out_a);
    p[3] = static_cast<u8>(out_a > 255 ? 255 : out_a);
}

void FrameBuffer::plot_aa(i32 x, i32 y, VisColor color, f64 coverage) {
    if (coverage <= 0.0) return;
    if (coverage >= 1.0) { blend_pixel(x, y, color); return; }
    blend_pixel(x, y, color.with_alpha(color.a * static_cast<f32>(coverage)));
}

// ============================================================
// 矩形填充
// ============================================================

void FrameBuffer::fill_rect(i32 x, i32 y, i32 w, i32 h, VisColor color) {
    if (empty() || w <= 0 || h <= 0) return;

    i32 x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    if (clip_enabled_) {
        x0 = std::max(x0, clip_x_);
        y0 = std::max(y0, clip_y_);
        x1 = std::min(x1, clip_x_ + clip_w_);
        y1 = std::min(y1, clip_y_ + clip_h_);
    }
    x0 = std::max(x0, 0); y0 = std::max(y0, 0);
    x1 = std::min(x1, width_); y1 = std::min(y1, height_);
    if (x0 >= x1 || y0 >= y1) return;

    const u8 r = to_u8(color.r), g = to_u8(color.g),
             b = to_u8(color.b), a = to_u8(color.a);

    if (a == 255) {
        for (i32 row = y0; row < y1; ++row) {
            u8* p = pixels_.data() + pixel_offset(x0, row);
            for (i32 col = x0; col < x1; ++col, p += 4) {
                p[0]=r; p[1]=g; p[2]=b; p[3]=255;
            }
        }
    } else {
        for (i32 row = y0; row < y1; ++row)
            for (i32 col = x0; col < x1; ++col)
                blend_pixel_unsafe(col, row, color);
    }
}

// ============================================================
// 直线
// ============================================================

void FrameBuffer::draw_hline(i32 x0, i32 x1, i32 y, VisColor color) {
    if (y < 0 || y >= height_) return;
    if (x0 > x1) std::swap(x0, x1);
    if (clip_enabled_) {
        x0 = std::max(x0, clip_x_);
        x1 = std::min(x1, clip_x_ + clip_w_ - 1);
        if (y < clip_y_ || y >= clip_y_ + clip_h_) return;
    }
    x0 = std::max(x0, 0);
    x1 = std::min(x1, width_ - 1);
    if (x0 > x1) return;

    const u8 r = to_u8(color.r), g = to_u8(color.g),
             b = to_u8(color.b), a = to_u8(color.a);
    u8* p = pixels_.data() + pixel_offset(x0, y);
    if (a == 255) {
        for (i32 x = x0; x <= x1; ++x, p += 4) {
            p[0]=r; p[1]=g; p[2]=b; p[3]=255;
        }
    } else {
        for (i32 x = x0; x <= x1; ++x, p += 4)
            blend_pixel_unsafe(x, y, color);
    }
}

void FrameBuffer::draw_vline(i32 x, i32 y0, i32 y1, VisColor color) {
    if (x < 0 || x >= width_) return;
    if (y0 > y1) std::swap(y0, y1);
    if (clip_enabled_) {
        y0 = std::max(y0, clip_y_);
        y1 = std::min(y1, clip_y_ + clip_h_ - 1);
        if (x < clip_x_ || x >= clip_x_ + clip_w_) return;
    }
    y0 = std::max(y0, 0);
    y1 = std::min(y1, height_ - 1);
    if (y0 > y1) return;

    for (i32 y = y0; y <= y1; ++y)
        blend_pixel_unsafe(x, y, color);
}

// Bresenham 直线
void FrameBuffer::draw_line(i32 x0, i32 y0, i32 x1, i32 y1, VisColor color, f64 width) {
    const i32 half = static_cast<i32>(width * 0.5);

    const i32 dx = std::abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
    const i32 dy = std::abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
    i32 err = dx - dy;

    while (true) {
        if (half <= 0) {
            blend_pixel(x0, y0, color);
        } else {
            // 宽线：沿垂直方向偏移
            if (dx >= dy) {
                for (i32 t = -half; t <= half; ++t)
                    blend_pixel(x0, y0 + t, color);
            } else {
                for (i32 t = -half; t <= half; ++t)
                    blend_pixel(x0 + t, y0, color);
            }
        }
        if (x0 == x1 && y0 == y1) break;
        const i32 e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

// Wu 抗锯齿直线
void FrameBuffer::draw_line_aa(f64 x0, f64 y0, f64 x1, f64 y1, VisColor color, f64 width) {
    const bool steep = std::abs(y1 - y0) > std::abs(x1 - x0);
    if (steep) { std::swap(x0, y0); std::swap(x1, y1); }
    if (x0 > x1) { std::swap(x0, x1); std::swap(y0, y1); }

    const f64 dx = x1 - x0;
    const f64 dy = y1 - y0;
    const f64 gradient = (dx == 0.0) ? 1.0 : dy / dx;

    // 第一端点
    f64 xend = std::round(x0);
    f64 yend = y0 + gradient * (xend - x0);
    f64 xgap = rfpart(x0 + 0.5);
    const i32 xpxl1 = static_cast<i32>(xend);
    const i32 ypxl1 = static_cast<i32>(std::floor(yend));
    if (steep) {
        plot_aa(ypxl1,     xpxl1, color, rfpart(yend) * xgap);
        plot_aa(ypxl1 + 1, xpxl1, color,  fpart(yend) * xgap);
    } else {
        plot_aa(xpxl1, ypxl1,     color, rfpart(yend) * xgap);
        plot_aa(xpxl1, ypxl1 + 1, color,  fpart(yend) * xgap);
    }
    f64 intery = yend + gradient;

    // 第二端点
    xend = std::round(x1);
    yend = y1 + gradient * (xend - x1);
    xgap = fpart(x1 + 0.5);
    const i32 xpxl2 = static_cast<i32>(xend);
    const i32 ypxl2 = static_cast<i32>(std::floor(yend));
    if (steep) {
        plot_aa(ypxl2,     xpxl2, color, rfpart(yend) * xgap);
        plot_aa(ypxl2 + 1, xpxl2, color,  fpart(yend) * xgap);
    } else {
        plot_aa(xpxl2, ypxl2,     color, rfpart(yend) * xgap);
        plot_aa(xpxl2, ypxl2 + 1, color,  fpart(yend) * xgap);
    }

    // 中间像素
    const i32 half_w = static_cast<i32>(width * 0.5);
    for (i32 x = xpxl1 + 1; x < xpxl2; ++x) {
        const i32 iy = static_cast<i32>(std::floor(intery));
        if (steep) {
            plot_aa(iy,     x, color, rfpart(intery));
            plot_aa(iy + 1, x, color,  fpart(intery));
            for (i32 t = 1; t <= half_w; ++t) {
                plot_aa(iy - t, x, color, 1.0);
                plot_aa(iy + 1 + t, x, color, 1.0);
            }
        } else {
            plot_aa(x, iy,     color, rfpart(intery));
            plot_aa(x, iy + 1, color,  fpart(intery));
            for (i32 t = 1; t <= half_w; ++t) {
                plot_aa(x, iy - t, color, 1.0);
                plot_aa(x, iy + 1 + t, color, 1.0);
            }
        }
        intery += gradient;
    }
}

// ============================================================
// 圆
// ============================================================

void FrameBuffer::draw_circle(i32 cx, i32 cy, i32 radius, VisColor color) {
    if (radius <= 0) { blend_pixel(cx, cy, color); return; }
    i32 x = 0, y = radius, d = 1 - radius;
    auto plot8 = [&](i32 px, i32 py) {
        blend_pixel(cx + px, cy + py, color);
        blend_pixel(cx - px, cy + py, color);
        blend_pixel(cx + px, cy - py, color);
        blend_pixel(cx - px, cy - py, color);
        blend_pixel(cx + py, cy + px, color);
        blend_pixel(cx - py, cy + px, color);
        blend_pixel(cx + py, cy - px, color);
        blend_pixel(cx - py, cy - px, color);
    };
    while (x <= y) {
        plot8(x, y);
        if (d < 0) { d += 2 * x + 3; }
        else       { d += 2 * (x - y) + 5; --y; }
        ++x;
    }
}

void FrameBuffer::fill_circle(i32 cx, i32 cy, i32 radius, VisColor color) {
    if (radius <= 0) { blend_pixel(cx, cy, color); return; }
    const i32 r2 = radius * radius;
    for (i32 dy = -radius; dy <= radius; ++dy) {
        const i32 y = cy + dy;
        if (y < 0 || y >= height_) continue;
        const i32 dx = static_cast<i32>(std::sqrt(static_cast<f64>(r2 - dy * dy)));
        draw_hline(cx - dx, cx + dx, y, color);
    }
}

// 抗锯齿圆（逐像素覆盖率）
void FrameBuffer::draw_circle_aa(f64 cx, f64 cy, f64 radius, VisColor color, f64 width) {
    const f64 r_outer = radius + width * 0.5;
    const f64 r_inner = radius - width * 0.5;
    const i32 y0 = static_cast<i32>(std::floor(cy - r_outer));
    const i32 y1 = static_cast<i32>(std::ceil (cy + r_outer));
    const i32 x0 = static_cast<i32>(std::floor(cx - r_outer));
    const i32 x1 = static_cast<i32>(std::ceil (cx + r_outer));

    for (i32 py = y0; py <= y1; ++py) {
        for (i32 px = x0; px <= x1; ++px) {
            const f64 dx = px - cx, dy = py - cy;
            const f64 dist = std::sqrt(dx*dx + dy*dy);
            f64 cov = 0.0;
            if (dist <= r_inner - 1.0) {
                cov = 0.0;
            } else if (dist >= r_outer + 1.0) {
                cov = 0.0;
            } else {
                // 外边缘
                const f64 outer_cov = std::clamp(r_outer + 0.5 - dist, 0.0, 1.0);
                // 内边缘
                const f64 inner_cov = (r_inner > 0.0)
                    ? std::clamp(dist - (r_inner - 0.5), 0.0, 1.0)
                    : 1.0;
                cov = outer_cov * inner_cov;
            }
            if (cov > 0.0) plot_aa(px, py, color, cov);
        }
    }
}

void FrameBuffer::fill_circle_aa(f64 cx, f64 cy, f64 radius, VisColor color) {
    const i32 y0 = static_cast<i32>(std::floor(cy - radius - 1.0));
    const i32 y1 = static_cast<i32>(std::ceil (cy + radius + 1.0));

    for (i32 py = y0; py <= y1; ++py) {
        const f64 dy = py - cy;
        // 扫描线与圆的交点
        const f64 disc = radius * radius - dy * dy;
        if (disc < 0.0) continue;
        const f64 half_chord = std::sqrt(disc);
        const f64 lx = cx - half_chord;
        const f64 rx = cx + half_chord;

        const i32 ix0 = static_cast<i32>(std::ceil (lx));
        const i32 ix1 = static_cast<i32>(std::floor(rx));

        // 左边缘抗锯齿
        plot_aa(ix0 - 1, py, color, fpart(lx) > 0.0 ? 1.0 - fpart(lx) : 0.0);
        // 中间完全覆盖
        draw_hline(ix0, ix1, py, color);
        // 右边缘抗锯齿
        plot_aa(ix1 + 1, py, color, fpart(rx));
    }
}

// ============================================================
// 矩形边框
// ============================================================

void FrameBuffer::draw_rect(i32 x, i32 y, i32 w, i32 h, VisColor color, f64 line_width) {
    if (w <= 0 || h <= 0) return;
    const i32 lw = std::max(1, static_cast<i32>(line_width));
    // 四条边
    fill_rect(x,           y,           w,  lw, color); // top
    fill_rect(x,           y + h - lw,  w,  lw, color); // bottom
    fill_rect(x,           y,           lw, h,  color); // left
    fill_rect(x + w - lw,  y,           lw, h,  color); // right
}

// ============================================================
// 三角形（扫描线填充）
// ============================================================

void FrameBuffer::fill_triangle(Point2D p0, Point2D p1, Point2D p2, VisColor color) {
    // 按 y 排序
    if (p0.y > p1.y) std::swap(p0, p1);
    if (p1.y > p2.y) std::swap(p1, p2);
    if (p0.y > p1.y) std::swap(p0, p1);

    const i32 y_top = static_cast<i32>(std::ceil (p0.y));
    const i32 y_mid = static_cast<i32>(std::ceil (p1.y));
    const i32 y_bot = static_cast<i32>(std::floor(p2.y));

    auto edge_x = [](const Point2D& a, const Point2D& b, f64 y) -> f64 {
        if (std::abs(b.y - a.y) < 1e-10) return a.x;
        return a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
    };

    // 上半三角形 [y_top, y_mid)
    for (i32 y = y_top; y < y_mid; ++y) {
        f64 xa = edge_x(p0, p2, static_cast<f64>(y));
        f64 xb = edge_x(p0, p1, static_cast<f64>(y));
        if (xa > xb) std::swap(xa, xb);
        draw_hline(static_cast<i32>(std::ceil(xa)),
                   static_cast<i32>(std::floor(xb)), y, color);
    }

    // 下半三角形 [y_mid, y_bot]
    for (i32 y = y_mid; y <= y_bot; ++y) {
        f64 xa = edge_x(p0, p2, static_cast<f64>(y));
        f64 xb = edge_x(p1, p2, static_cast<f64>(y));
        if (xa > xb) std::swap(xa, xb);
        draw_hline(static_cast<i32>(std::ceil(xa)),
                   static_cast<i32>(std::floor(xb)), y, color);
    }
}

// ============================================================
// Blit
// ============================================================

void FrameBuffer::blit(const FrameBuffer& src, i32 dst_x, i32 dst_y) {
    blit_region(src, 0, 0, src.width_, src.height_, dst_x, dst_y);
}

void FrameBuffer::blit_region(const FrameBuffer& src,
                               i32 src_x, i32 src_y, i32 w, i32 h,
                               i32 dst_x, i32 dst_y) {
    if (src.empty() || empty() || w <= 0 || h <= 0) return;

    // 裁剪源区域
    if (src_x < 0) { dst_x -= src_x; w += src_x; src_x = 0; }
    if (src_y < 0) { dst_y -= src_y; h += src_y; src_y = 0; }
    w = std::min(w, src.width_  - src_x);
    h = std::min(h, src.height_ - src_y);

    // 裁剪目标区域
    if (dst_x < 0) { src_x -= dst_x; w += dst_x; dst_x = 0; }
    if (dst_y < 0) { src_y -= dst_y; h += dst_y; dst_y = 0; }
    w = std::min(w, width_  - dst_x);
    h = std::min(h, height_ - dst_y);

    if (w <= 0 || h <= 0) return;

    for (i32 row = 0; row < h; ++row) {
        const u8* sp = src.pixels_.data() + src.pixel_offset(src_x, src_y + row);
        const i32 dy = dst_y + row;
        for (i32 col = 0; col < w; ++col) {
            const i32 dx = dst_x + col;
            if (!in_clip(dx, dy)) { sp += 4; continue; }
            VisColor c{
                sp[0] / 255.0f,
                sp[1] / 255.0f,
                sp[2] / 255.0f,
                sp[3] / 255.0f
            };
            blend_pixel_unsafe(dx, dy, c);
            sp += 4;
        }
    }
}

} // namespace hola::vis
