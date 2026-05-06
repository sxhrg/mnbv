// hola/effects/transform_effects.cpp - 变换效果节点实现
#include "hola/effects/transform_effects.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>
#include <array>

namespace hola {

// ---- helpers ----
static f32 read_f32(const Node* node, const char* id, f32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<f32>(); } catch (...) {}
    return def;
}
static i32 read_i32(const Node* node, const char* id, i32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<i32>(); } catch (...) {}
    return def;
}
static bool read_bool(const Node* node, const char* id, bool def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<bool>(); } catch (...) {}
    return def;
}

// ============================================================================
// TransformNode - 2D 仿射变换 (平移/缩放/旋转/锚点)
// ============================================================================

TransformNode::TransformNode() {
    add_input({"translate_x", "Translate X", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"translate_y", "Translate Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"scale_x", "Scale X", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"scale_y", "Scale Y", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"rotation", "Rotation", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"anchor_x", "Anchor X", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"anchor_y", "Anchor Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
}

NodePtr TransformNode::copy() const {
    return std::make_shared<TransformNode>();
}

void TransformNode::value(const NodeValueTable& input_values,
                           const NodeGlobals& globals,
                           NodeValueTable& output) const {
    f32 tx      = read_f32(this, "translate_x", 0.0f);
    f32 ty      = read_f32(this, "translate_y", 0.0f);
    f32 sx      = fx::clampf(read_f32(this, "scale_x", 1.0f), 0.01f, 10.0f);
    f32 sy      = fx::clampf(read_f32(this, "scale_y", 1.0f), 0.01f, 10.0f);
    f32 rot_deg = read_f32(this, "rotation", 0.0f);
    f32 ax      = fx::clampf(read_f32(this, "anchor_x", 0.5f), 0.0f, 1.0f);
    f32 ay      = fx::clampf(read_f32(this, "anchor_y", 0.5f), 0.0f, 1.0f);

    GenerateJobData job_data;
    job_data.process_fn = [tx, ty, sx, sy, rot_deg, ax, ay](f32* data, i32 w, i32 h) {
        constexpr f32 PI = 3.14159265358979f;
        f32 rad = rot_deg * PI / 180.0f;
        f32 cos_r = std::cos(rad);
        f32 sin_r = std::sin(rad);

        // Anchor in pixel coordinates
        f32 anchor_px = ax * static_cast<f32>(w);
        f32 anchor_py = ay * static_cast<f32>(h);

        // Build forward affine matrix:
        //   1. Translate so anchor is at origin
        //   2. Scale
        //   3. Rotate
        //   4. Translate anchor back
        //   5. Apply user translation offset
        //
        // Forward: P' = R * S * (P - anchor) + anchor + translate
        //
        // For inverse mapping (output pixel -> source pixel):
        //   P_src = S^-1 * R^-1 * (P_out - anchor - translate) + anchor
        //
        // Inverse rotation: transpose of rotation matrix
        // Inverse scale: 1/sx, 1/sy

        f32 inv_sx = 1.0f / sx;
        f32 inv_sy = 1.0f / sy;

        // Inverse rotation components
        f32 ir00 =  cos_r;  // cos(-r) = cos(r)
        f32 ir01 =  sin_r;  // sin(-r) negated, but transposed: R^T
        f32 ir10 = -sin_r;
        f32 ir11 =  cos_r;

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> dst(pixel_count * 4, 0.0f);

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                // Step 1: subtract anchor and translation
                f32 px = static_cast<f32>(ox) - anchor_px - tx;
                f32 py = static_cast<f32>(oy) - anchor_py - ty;

                // Step 2: inverse rotation
                f32 rx = ir00 * px + ir01 * py;
                f32 ry = ir10 * px + ir11 * py;

                // Step 3: inverse scale
                f32 src_x = rx * inv_sx + anchor_px;
                f32 src_y = ry * inv_sy + anchor_py;

                // Bounds check: out-of-bounds -> transparent
                if (src_x < 0.0f || src_x > static_cast<f32>(w - 1) ||
                    src_y < 0.0f || src_y > static_cast<f32>(h - 1)) {
                    // dst already zeroed (transparent)
                    continue;
                }

                // Bilinear sample from source
                i64 dst_idx = (static_cast<i64>(oy) * w + ox) * 4;
                fx::sample_bilinear(data, w, h, src_x, src_y, &dst[dst_idx]);
            }
        }

        std::memcpy(data, dst.data(), pixel_count * 4 * sizeof(f32));
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// CropNode - 裁剪 (归一化边距 + 可选羽化软边)
// ============================================================================

CropNode::CropNode() {
    add_input({"left", "Left", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"right", "Right", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"top", "Top", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"bottom", "Bottom", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"feather", "Feather", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
}

NodePtr CropNode::copy() const {
    return std::make_shared<CropNode>();
}

void CropNode::value(const NodeValueTable& input_values,
                      const NodeGlobals& globals,
                      NodeValueTable& output) const {
    f32 left   = fx::clampf(read_f32(this, "left",   0.0f), 0.0f, 1.0f);
    f32 right  = fx::clampf(read_f32(this, "right",  0.0f), 0.0f, 1.0f);
    f32 top    = fx::clampf(read_f32(this, "top",    0.0f), 0.0f, 1.0f);
    f32 bottom = fx::clampf(read_f32(this, "bottom", 0.0f), 0.0f, 1.0f);
    f32 feather = fx::clampf(read_f32(this, "feather", 0.0f), 0.0f, 100.0f);

    GenerateJobData job_data;
    job_data.process_fn = [left, right, top, bottom, feather](f32* data, i32 w, i32 h) {
        // Crop boundaries in pixel coordinates
        f32 crop_left   = left   * static_cast<f32>(w);
        f32 crop_right  = (1.0f - right) * static_cast<f32>(w);
        f32 crop_top    = top    * static_cast<f32>(h);
        f32 crop_bottom = (1.0f - bottom) * static_cast<f32>(h);

        // Feather distance in pixels
        f32 feath = feather;

        fx::for_each_pixel_xy(data, w, h,
            [crop_left, crop_right, crop_top, crop_bottom, feath]
            (i32 x, i32 y, f32& r, f32& g, f32& b, f32& a) {
                f32 px = static_cast<f32>(x);
                f32 py = static_cast<f32>(y);

                // Distance from each crop edge (positive = inside, negative = outside)
                f32 dist_left   = px - crop_left;
                f32 dist_right  = crop_right - px;
                f32 dist_top    = py - crop_top;
                f32 dist_bottom = crop_bottom - py;

                // Minimum distance to any crop edge
                f32 min_dist = std::min({dist_left, dist_right, dist_top, dist_bottom});

                if (min_dist < 0.0f) {
                    // Outside crop region: fully transparent
                    r = 0.0f; g = 0.0f; b = 0.0f; a = 0.0f;
                } else if (feath > 0.0f && min_dist < feath) {
                    // In feather zone: smoothstep fade
                    f32 alpha = fx::smoothstep(0.0f, feath, min_dist);
                    r *= alpha;
                    g *= alpha;
                    b *= alpha;
                    a *= alpha;
                }
                // else: fully inside, keep original pixel
            });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// FlipNode - 翻转 (水平/垂直镜像)
// ============================================================================

FlipNode::FlipNode() {
    add_input({"flip_h", "Flip Horizontal", ValueType::Bool,
               NodeValue(ValueType::Bool, false), false, true, false});
    add_input({"flip_v", "Flip Vertical", ValueType::Bool,
               NodeValue(ValueType::Bool, false), false, true, false});
}

NodePtr FlipNode::copy() const {
    return std::make_shared<FlipNode>();
}

void FlipNode::value(const NodeValueTable& input_values,
                      const NodeGlobals& globals,
                      NodeValueTable& output) const {
    bool flip_h = read_bool(this, "flip_h", false);
    bool flip_v = read_bool(this, "flip_v", false);

    GenerateJobData job_data;
    job_data.process_fn = [flip_h, flip_v](f32* data, i32 w, i32 h) {
        if (!flip_h && !flip_v) return;

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> dst(pixel_count * 4);

        for (i32 y = 0; y < h; ++y) {
            // Source row: flip vertically if needed
            i32 src_y = flip_v ? (h - 1 - y) : y;

            for (i32 x = 0; x < w; ++x) {
                // Source column: flip horizontally if needed
                i32 src_x = flip_h ? (w - 1 - x) : x;

                i64 dst_idx = (static_cast<i64>(y) * w + x) * 4;
                i64 src_idx = (static_cast<i64>(src_y) * w + src_x) * 4;

                dst[dst_idx]     = data[src_idx];
                dst[dst_idx + 1] = data[src_idx + 1];
                dst[dst_idx + 2] = data[src_idx + 2];
                dst[dst_idx + 3] = data[src_idx + 3];
            }
        }

        std::memcpy(data, dst.data(), pixel_count * 4 * sizeof(f32));
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// CornerPinNode - 四角钉 (透视变换, 3x3 单应性矩阵)
// ============================================================================

CornerPinNode::CornerPinNode() {
    // Top-left corner (normalized 0-1)
    add_input({"tl_x", "Top-Left X", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"tl_y", "Top-Left Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    // Top-right corner
    add_input({"tr_x", "Top-Right X", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"tr_y", "Top-Right Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    // Bottom-left corner
    add_input({"bl_x", "Bottom-Left X", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"bl_y", "Bottom-Left Y", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    // Bottom-right corner
    add_input({"br_x", "Bottom-Right X", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"br_y", "Bottom-Right Y", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
}

NodePtr CornerPinNode::copy() const {
    return std::make_shared<CornerPinNode>();
}

void CornerPinNode::value(const NodeValueTable& input_values,
                           const NodeGlobals& globals,
                           NodeValueTable& output) const {
    f32 tl_x = fx::clampf(read_f32(this, "tl_x", 0.0f), 0.0f, 1.0f);
    f32 tl_y = fx::clampf(read_f32(this, "tl_y", 0.0f), 0.0f, 1.0f);
    f32 tr_x = fx::clampf(read_f32(this, "tr_x", 1.0f), 0.0f, 1.0f);
    f32 tr_y = fx::clampf(read_f32(this, "tr_y", 0.0f), 0.0f, 1.0f);
    f32 bl_x = fx::clampf(read_f32(this, "bl_x", 0.0f), 0.0f, 1.0f);
    f32 bl_y = fx::clampf(read_f32(this, "bl_y", 1.0f), 0.0f, 1.0f);
    f32 br_x = fx::clampf(read_f32(this, "br_x", 1.0f), 0.0f, 1.0f);
    f32 br_y = fx::clampf(read_f32(this, "br_y", 1.0f), 0.0f, 1.0f);

    GenerateJobData job_data;
    job_data.process_fn = [tl_x, tl_y, tr_x, tr_y, bl_x, bl_y, br_x, br_y]
                          (f32* data, i32 w, i32 h) {
        f32 fw = static_cast<f32>(w);
        f32 fh = static_cast<f32>(h);

        // Destination corners in pixel coordinates (where the source corners map to)
        f32 dx0 = tl_x * fw, dy0 = tl_y * fh;  // top-left
        f32 dx1 = tr_x * fw, dy1 = tr_y * fh;  // top-right
        f32 dx2 = br_x * fw, dy2 = br_y * fh;  // bottom-right
        f32 dx3 = bl_x * fw, dy3 = bl_y * fh;  // bottom-left

        // Source corners (original image corners)
        f32 sx0 = 0.0f,    sy0 = 0.0f;      // top-left
        f32 sx1 = fw,      sy1 = 0.0f;      // top-right
        f32 sx2 = fw,      sy2 = fh;        // bottom-right
        f32 sx3 = 0.0f,    sy3 = fh;        // bottom-left

        // Compute 3x3 homography: dst -> src (inverse mapping)
        // We need to find H such that for each correspondence:
        //   [sx]     [h0 h1 h2] [dx]
        //   [sy]  =  [h3 h4 h5] [dy]
        //   [sw]     [h6 h7  1] [ 1]
        //
        // This gives us the system (for each point pair):
        //   sx * (h6*dx + h7*dy + 1) = h0*dx + h1*dy + h2
        //   sy * (h6*dx + h7*dy + 1) = h3*dx + h4*dy + h5
        //
        // Rearranged into Ah = b form (8 equations, 8 unknowns h0..h7):
        //   dx  dy  1   0   0   0  -sx*dx  -sx*dy  = sx
        //    0   0  0  dx  dy   1  -sy*dx  -sy*dy  = sy

        // Build 8x9 augmented matrix [A|b]
        std::array<std::array<f64, 9>, 8> M = {};

        auto set_row_pair = [&](i32 row, f64 dxi, f64 dyi, f64 sxi, f64 syi) {
            // Row for sx equation
            M[row][0] = dxi;  M[row][1] = dyi;  M[row][2] = 1.0;
            M[row][3] = 0.0;  M[row][4] = 0.0;  M[row][5] = 0.0;
            M[row][6] = -sxi * dxi;  M[row][7] = -sxi * dyi;
            M[row][8] = sxi;  // b

            // Row for sy equation
            M[row+1][0] = 0.0;  M[row+1][1] = 0.0;  M[row+1][2] = 0.0;
            M[row+1][3] = dxi;  M[row+1][4] = dyi;  M[row+1][5] = 1.0;
            M[row+1][6] = -syi * dxi;  M[row+1][7] = -syi * dyi;
            M[row+1][8] = syi;  // b
        };

        set_row_pair(0, dx0, dy0, sx0, sy0);
        set_row_pair(2, dx1, dy1, sx1, sy1);
        set_row_pair(4, dx2, dy2, sx2, sy2);
        set_row_pair(6, dx3, dy3, sx3, sy3);

        // Gaussian elimination with partial pivoting to solve 8x8 system
        for (i32 col = 0; col < 8; ++col) {
            // Find pivot row
            i32 pivot = col;
            f64 max_val = std::abs(M[col][col]);
            for (i32 row = col + 1; row < 8; ++row) {
                f64 val = std::abs(M[row][col]);
                if (val > max_val) {
                    max_val = val;
                    pivot = row;
                }
            }

            // Swap rows if needed
            if (pivot != col) {
                std::swap(M[col], M[pivot]);
            }

            // Check for singular matrix
            if (std::abs(M[col][col]) < 1e-12) {
                // Degenerate configuration, skip transform
                return;
            }

            // Eliminate below
            f64 inv_diag = 1.0 / M[col][col];
            for (i32 row = col + 1; row < 8; ++row) {
                f64 factor = M[row][col] * inv_diag;
                for (i32 k = col; k < 9; ++k) {
                    M[row][k] -= factor * M[col][k];
                }
            }
        }

        // Back substitution
        std::array<f64, 8> hh = {};
        for (i32 row = 7; row >= 0; --row) {
            f64 sum = M[row][8];
            for (i32 k = row + 1; k < 8; ++k) {
                sum -= M[row][k] * hh[k];
            }
            hh[row] = sum / M[row][row];
        }

        // Homography matrix H (dst -> src): h8 = 1.0
        f64 h0 = hh[0], h1 = hh[1], h2 = hh[2];
        f64 h3 = hh[3], h4 = hh[4], h5 = hh[5];
        f64 h6 = hh[6], h7 = hh[7];

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> dst(pixel_count * 4, 0.0f);

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                f64 dx_p = static_cast<f64>(ox);
                f64 dy_p = static_cast<f64>(oy);

                // Apply inverse homography: dst pixel -> src pixel
                f64 denom = h6 * dx_p + h7 * dy_p + 1.0;
                if (std::abs(denom) < 1e-12) continue;

                f64 inv_denom = 1.0 / denom;
                f64 src_x = (h0 * dx_p + h1 * dy_p + h2) * inv_denom;
                f64 src_y = (h3 * dx_p + h4 * dy_p + h5) * inv_denom;

                // Bounds check
                if (src_x < 0.0 || src_x > static_cast<f64>(w - 1) ||
                    src_y < 0.0 || src_y > static_cast<f64>(h - 1)) {
                    continue;
                }

                i64 dst_idx = (static_cast<i64>(oy) * w + ox) * 4;
                fx::sample_bilinear(data, w, h,
                                    static_cast<f32>(src_x),
                                    static_cast<f32>(src_y),
                                    &dst[dst_idx]);
            }
        }

        std::memcpy(data, dst.data(), pixel_count * 4 * sizeof(f32));
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// TileNode - 平铺 (重复/镜像)
// ============================================================================

TileNode::TileNode() {
    add_input({"tile_x", "Tile X", ValueType::Int,
               NodeValue(ValueType::Int, 2), false, true, false});
    add_input({"tile_y", "Tile Y", ValueType::Int,
               NodeValue(ValueType::Int, 2), false, true, false});
    add_input({"mirror_x", "Mirror X", ValueType::Bool,
               NodeValue(ValueType::Bool, false), false, true, false});
    add_input({"mirror_y", "Mirror Y", ValueType::Bool,
               NodeValue(ValueType::Bool, false), false, true, false});
}

NodePtr TileNode::copy() const {
    return std::make_shared<TileNode>();
}

void TileNode::value(const NodeValueTable& input_values,
                      const NodeGlobals& globals,
                      NodeValueTable& output) const {
    i32 tile_x   = std::max(1, std::min(read_i32(this, "tile_x", 2), 64));
    i32 tile_y   = std::max(1, std::min(read_i32(this, "tile_y", 2), 64));
    bool mirror_x = read_bool(this, "mirror_x", false);
    bool mirror_y = read_bool(this, "mirror_y", false);

    GenerateJobData job_data;
    job_data.process_fn = [tile_x, tile_y, mirror_x, mirror_y](f32* data, i32 w, i32 h) {
        if (tile_x <= 1 && tile_y <= 1) return;

        // Make a copy of the original image to sample from
        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src(data, data + pixel_count * 4);

        // Size of each tile in pixels
        f32 tile_w = static_cast<f32>(w) / static_cast<f32>(tile_x);
        f32 tile_h = static_cast<f32>(h) / static_cast<f32>(tile_y);

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                f32 px = static_cast<f32>(ox);
                f32 py = static_cast<f32>(oy);

                // Which tile are we in?
                i32 tx_idx = static_cast<i32>(px / tile_w);
                i32 ty_idx = static_cast<i32>(py / tile_h);

                // Clamp tile index (edge case when px == w or py == h)
                tx_idx = std::min(tx_idx, tile_x - 1);
                ty_idx = std::min(ty_idx, tile_y - 1);

                // Position within the tile, normalized to [0, 1)
                f32 local_x = (px - static_cast<f32>(tx_idx) * tile_w) / tile_w;
                f32 local_y = (py - static_cast<f32>(ty_idx) * tile_h) / tile_h;

                // Mirror alternate tiles if enabled
                if (mirror_x && (tx_idx % 2 == 1)) {
                    local_x = 1.0f - local_x;
                }
                if (mirror_y && (ty_idx % 2 == 1)) {
                    local_y = 1.0f - local_y;
                }

                // Map back to source image coordinates
                f32 src_x = local_x * static_cast<f32>(w - 1);
                f32 src_y = local_y * static_cast<f32>(h - 1);

                src_x = fx::clampf(src_x, 0.0f, static_cast<f32>(w - 1));
                src_y = fx::clampf(src_y, 0.0f, static_cast<f32>(h - 1));

                i64 dst_idx = (static_cast<i64>(oy) * w + ox) * 4;
                fx::sample_bilinear(src.data(), w, h, src_x, src_y, &data[dst_idx]);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
