// hola/vis/framebuffer.h - CPU 帧缓冲区
#pragma once

#include "hola/core/types.h"
#include "hola/vis/color.h"
#include "hola/vis/vis_types.h"

#include <vector>
#include <cstring>

namespace hola::vis {

// RGBA8 CPU 帧缓冲区，所有绘制操作均在 CPU 上完成
class FrameBuffer {
public:
    FrameBuffer();
    FrameBuffer(i32 width, i32 height);

    // 基本属性
    i32    width()       const { return width_; }
    i32    height()      const { return height_; }
    bool   empty()       const { return width_ <= 0 || height_ <= 0; }
    size_t pixel_count() const { return static_cast<size_t>(width_) * static_cast<size_t>(height_); }
    size_t byte_size()   const { return pixel_count() * 4; }

    // 调整大小（清除内容）
    void resize(i32 width, i32 height);

    // 清除为指定颜色
    void clear(VisColor color = colors::white);

    // 原始像素访问（RGBA8，每像素4字节）
    u8*       data()       { return pixels_.data(); }
    const u8* data() const { return pixels_.data(); }
    u8*       row(i32 y)       { return pixels_.data() + static_cast<size_t>(y) * static_cast<size_t>(width_) * 4; }
    const u8* row(i32 y) const { return pixels_.data() + static_cast<size_t>(y) * static_cast<size_t>(width_) * 4; }

    // 单像素读写
    void     set_pixel(i32 x, i32 y, VisColor color);
    VisColor get_pixel(i32 x, i32 y) const;

    // Alpha 混合写入（source over destination）
    void blend_pixel(i32 x, i32 y, VisColor color);

    // 填充矩形
    void fill_rect(i32 x, i32 y, i32 w, i32 h, VisColor color);

    // 绘制水平线（快速路径）
    void draw_hline(i32 x0, i32 x1, i32 y, VisColor color);

    // 绘制垂直线
    void draw_vline(i32 x, i32 y0, i32 y1, VisColor color);

    // Bresenham 直线
    void draw_line(i32 x0, i32 y0, i32 x1, i32 y1, VisColor color, f64 width = 1.0);

    // 抗锯齿直线（Wu's algorithm）
    void draw_line_aa(f64 x0, f64 y0, f64 x1, f64 y1, VisColor color, f64 width = 1.0);

    // 绘制圆（Midpoint circle algorithm）
    void draw_circle(i32 cx, i32 cy, i32 radius, VisColor color);
    void fill_circle(i32 cx, i32 cy, i32 radius, VisColor color);

    // 抗锯齿圆
    void draw_circle_aa(f64 cx, f64 cy, f64 radius, VisColor color, f64 width = 1.0);
    void fill_circle_aa(f64 cx, f64 cy, f64 radius, VisColor color);

    // 绘制矩形边框
    void draw_rect(i32 x, i32 y, i32 w, i32 h, VisColor color, f64 line_width = 1.0);

    // 填充三角形（扫描线）
    void fill_triangle(Point2D p0, Point2D p1, Point2D p2, VisColor color);

    // 区域复制
    void blit(const FrameBuffer& src, i32 dst_x, i32 dst_y);
    void blit_region(const FrameBuffer& src, i32 src_x, i32 src_y, i32 w, i32 h, i32 dst_x, i32 dst_y);

    // 裁剪区域
    void set_clip(i32 x, i32 y, i32 w, i32 h);
    void clear_clip();
    bool has_clip() const { return clip_enabled_; }

private:
    i32 width_  = 0;
    i32 height_ = 0;
    std::vector<u8> pixels_; // RGBA8

    bool clip_enabled_ = false;
    i32  clip_x_ = 0, clip_y_ = 0, clip_w_ = 0, clip_h_ = 0;

    bool   in_bounds(i32 x, i32 y) const;
    bool   in_clip(i32 x, i32 y)   const;
    size_t pixel_offset(i32 x, i32 y) const;

    static u8 to_u8(f32 v);
    static u8 blend_channel(u8 dst, u8 src, u8 alpha);

    // 内部：对单像素做 blend，不检查边界（调用方保证合法）
    void blend_pixel_unsafe(i32 x, i32 y, VisColor color);
    // 内部：Wu 线算法辅助，按覆盖率混合
    void plot_aa(i32 x, i32 y, VisColor color, f64 coverage);
};

} // namespace hola::vis
