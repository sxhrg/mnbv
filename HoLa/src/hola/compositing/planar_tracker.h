// hola/compositing/planar_tracker.h
// Planar tracking, roto shapes, edge-assisted roto editing, and a roto node.
#pragma once

#include "hola/compositing/compositor.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/types.h"
#include "hola/node/node.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hola {

class Homography {
public:
    std::array<f64, 9> m = {1.0, 0.0, 0.0,
                            0.0, 1.0, 0.0,
                            0.0, 0.0, 1.0};

    Homography() = default;
    explicit Homography(const std::array<f64, 9>& mat) : m(mat) {}

    Homography compose(const Homography& other) const;
    Homography inverse() const;
    void warp_point(f64 x, f64 y, f64& out_x, f64& out_y) const;
    Transform2D decompose_to_affine() const;
    void normalize();
    bool is_identity(f64 eps = 1e-6) const;

    f64& operator()(i32 row, i32 col) { return m[static_cast<size_t>(row) * 3 + col]; }
    f64 operator()(i32 row, i32 col) const { return m[static_cast<size_t>(row) * 3 + col]; }
};

class PlanarTracker {
public:
    enum class TrackMode : i32 {
        Translation = 0,
        Similarity,
        Affine,
        Perspective,
    };

    struct CornerPin {
        std::array<f64, 2> top_left = {0.0, 0.0};
        std::array<f64, 2> top_right = {1.0, 0.0};
        std::array<f64, 2> bottom_right = {1.0, 1.0};
        std::array<f64, 2> bottom_left = {0.0, 1.0};

        std::array<std::array<f64, 2>, 4> as_array() const {
            return {top_left, top_right, bottom_right, bottom_left};
        }

        void from_array(const std::array<std::array<f64, 2>, 4>& points) {
            top_left = points[0];
            top_right = points[1];
            bottom_right = points[2];
            bottom_left = points[3];
        }

        f64 area() const;
    };

    struct TrackResult {
        Rational time;
        Homography homography;
        CornerPin corners;
        f64 confidence = 0.0;
        f64 rms_error = 0.0;
        bool valid = false;
    };

    struct TrackParams {
        TrackMode mode = TrackMode::Perspective;
        i32 max_iterations = 50;
        f64 convergence_eps = 0.001;
        i32 pyramid_levels = 4;
        i32 search_radius = 32;
        f64 min_confidence = 0.3;
        bool use_robust_estimation = true;
        i32 ransac_iterations = 200;
        f64 ransac_threshold = 3.0;
    };

    PlanarTracker();
    ~PlanarTracker();

    void set_reference_frame(const Rational& time, const u8* image_data,
                             i32 width, i32 height, i32 stride);
    void set_corners(const CornerPin& corners);

    TrackResult track_forward(const Rational& time, const u8* image_data,
                              i32 width, i32 height, i32 stride);
    TrackResult track_backward(const Rational& time, const u8* image_data,
                               i32 width, i32 height, i32 stride);

    std::vector<TrackResult> track_range_forward(
        const std::vector<std::pair<Rational, const u8*>>& frames,
        i32 width, i32 height, i32 stride);

    std::vector<TrackResult> track_range_backward(
        const std::vector<std::pair<Rational, const u8*>>& frames,
        i32 width, i32 height, i32 stride);

    std::optional<TrackResult> get_result(const Rational& time) const;
    const std::vector<TrackResult>& results() const { return results_; }

    void clear_results();

    TrackParams& params() { return params_; }
    const TrackParams& params() const { return params_; }

    Signal<const TrackResult&> on_track_result;

    static Homography compute_homography_dlt(
        const std::array<std::array<f64, 2>, 4>& src,
        const std::array<std::array<f64, 2>, 4>& dst);

    static Homography compute_homography_dlt_n(
        const std::vector<std::array<f64, 2>>& src,
        const std::vector<std::array<f64, 2>>& dst);

    static Homography compute_homography_ransac(
        const std::vector<std::array<f64, 2>>& src,
        const std::vector<std::array<f64, 2>>& dst,
        f64 threshold, i32 max_iters,
        std::vector<bool>* inlier_mask = nullptr);

private:
    Homography refine_lk(const u8* ref_data, const u8* cur_data,
                         i32 width, i32 height, i32 stride,
                         const Homography& initial,
                         const CornerPin& region);

    void extract_patch(const u8* image, i32 width, i32 height, i32 stride,
                       const Homography& H, const CornerPin& region,
                       std::vector<f64>& patch, i32 patch_w, i32 patch_h);

    static f64 sample_bilinear(const u8* image, i32 width, i32 height,
                               i32 stride, f64 x, f64 y);

    static std::vector<std::vector<u8>> build_pyramid(
        const u8* image, i32 width, i32 height, i32 stride, i32 levels);

    TrackParams params_;
    CornerPin reference_corners_;
    std::vector<u8> reference_image_;
    i32 ref_width_ = 0;
    i32 ref_height_ = 0;
    i32 ref_stride_ = 0;
    Rational ref_time_;
    std::vector<TrackResult> results_;
    Homography last_homography_;
    std::vector<u8> last_image_;
    i32 last_width_ = 0;
    i32 last_height_ = 0;
    i32 last_stride_ = 0;
    Rational last_time_;
    bool has_last_frame_ = false;
};

class RotoShape {
public:
    struct ControlPoint {
        f64 x = 0.0;
        f64 y = 0.0;
        f64 in_tangent_x = 0.0;
        f64 in_tangent_y = 0.0;
        f64 out_tangent_x = 0.0;
        f64 out_tangent_y = 0.0;
        f64 feather_inner = 0.0;
        f64 feather_outer = 0.0;
        f64 weight = 1.0;
        bool corner = false;
    };

    struct ShapeKeyframe {
        Rational time;
        std::vector<ControlPoint> points;
        bool closed = true;
    };

    enum class InterpMode : i32 {
        Linear = 0,
        Bezier,
        Hold,
    };

    RotoShape();
    explicit RotoShape(const std::string& name);
    ~RotoShape();

    const std::string& name() const { return name_; }
    void set_name(const std::string& name) { name_ = name; }

    void add_keyframe(const ShapeKeyframe& keyframe);
    void remove_keyframe(const Rational& time);
    bool has_keyframe(const Rational& time) const;
    ShapeKeyframe* get_keyframe(const Rational& time);
    const std::vector<ShapeKeyframe>& keyframes() const { return keyframes_; }

    void add_point(const Rational& time, const ControlPoint& point, i32 index = -1);
    void remove_point(const Rational& time, i32 index);
    void move_point(const Rational& time, i32 index, f64 dx, f64 dy);
    void set_tangent(const Rational& time, i32 index,
                     f64 in_tx, f64 in_ty, f64 out_tx, f64 out_ty);
    void set_feather(const Rational& time, i32 index, f64 inner, f64 outer);

    std::vector<ControlPoint> interpolate(const Rational& time) const;

    InterpMode interp_mode() const { return interp_mode_; }
    void set_interp_mode(InterpMode mode) { interp_mode_ = mode; }

    void rasterize(f32* alpha_out, i32 width, i32 height, const Rational& time) const;
    void rasterize_feathered(f32* alpha_out, i32 width, i32 height, const Rational& time) const;

    void edge_snap(const Rational& time, i32 point_index,
                   const u8* image, i32 width, i32 height, i32 stride,
                   f64 snap_radius = 10.0);
    void edge_snap_all(const Rational& time,
                       const u8* image, i32 width, i32 height, i32 stride,
                       f64 snap_radius = 10.0);

    static std::vector<std::array<f64, 2>> tessellate(
        const std::vector<ControlPoint>& points, bool closed, i32 segments_per_curve = 16);

    static void cubic_bezier(f64 t,
                             f64 p0x, f64 p0y, f64 p1x, f64 p1y,
                             f64 p2x, f64 p2y, f64 p3x, f64 p3y,
                             f64& out_x, f64& out_y);

    f64 opacity() const { return opacity_; }
    void set_opacity(f64 opacity) { opacity_ = opacity; }
    bool inverted() const { return inverted_; }
    void set_inverted(bool inverted) { inverted_ = inverted; }

    Signal<> on_shape_changed;

private:
    std::pair<const ShapeKeyframe*, const ShapeKeyframe*> find_surrounding_keyframes(const Rational& time) const;
    static std::vector<i32> compute_correspondence(
        const std::vector<ControlPoint>& a,
        const std::vector<ControlPoint>& b);

    std::string name_;
    std::vector<ShapeKeyframe> keyframes_;
    InterpMode interp_mode_ = InterpMode::Linear;
    f64 opacity_ = 1.0;
    bool inverted_ = false;
};

class EdgeDetector {
public:
    struct Params {
        f64 gaussian_sigma = 1.4;
        i32 gaussian_kernel_size = 5;
        f64 low_threshold = 0.05;
        f64 high_threshold = 0.15;
    };

    EdgeDetector() = default;
    explicit EdgeDetector(const Params& params) : params_(params) {}

    void detect(const u8* input, u8* output, i32 width, i32 height, i32 stride) const;
    void compute_gradients(const u8* input,
                           f64* magnitude, f64* direction,
                           i32 width, i32 height, i32 stride) const;
    bool find_nearest_edge(const u8* edge_map, i32 width, i32 height,
                           f64 x, f64 y, f64 radius,
                           f64& out_x, f64& out_y) const;

    Params& params() { return params_; }
    const Params& params() const { return params_; }

private:
    void gaussian_blur(const u8* input, f64* output, i32 width, i32 height, i32 stride) const;
    void sobel_gradients(const f64* blurred,
                         f64* grad_x, f64* grad_y,
                         f64* magnitude, f64* direction,
                         i32 width, i32 height) const;
    void non_maximum_suppression(const f64* magnitude, const f64* direction,
                                 f64* suppressed, i32 width, i32 height) const;
    void hysteresis_threshold(const f64* suppressed, u8* output,
                              i32 width, i32 height,
                              f64 low, f64 high) const;

    Params params_;
};

class RotoNode : public Node {
public:
    struct ShapeGroup {
        std::string name;
        std::vector<std::shared_ptr<RotoShape>> shapes;
        f64 opacity = 1.0;
        bool enabled = true;
        BlendMode blend_mode = BlendMode::Normal;
    };

    struct MotionBlurParams {
        bool enabled = false;
        f64 shutter_angle = 180.0;
        i32 samples = 8;
    };

    RotoNode();
    explicit RotoNode(const std::string& name);
    ~RotoNode() override;

    std::string id() const override { return "compositing.roto"; }
    std::string name() const override { return node_name_; }
    std::string category() const override { return "Compositing/Roto"; }
    NodePtr copy() const override;
    void value(const NodeValueTable& input_values,
               const NodeGlobals& globals,
               NodeValueTable& output) const override;

    std::shared_ptr<RotoShape> add_shape(const std::string& name = "Shape");
    void remove_shape(i32 index);
    void remove_shape(const std::shared_ptr<RotoShape>& shape);
    std::shared_ptr<RotoShape> get_shape(i32 index) const;
    i32 shape_count() const { return static_cast<i32>(shapes_.size()); }

    i32 add_group(const std::string& name = "Group");
    void remove_group(i32 group_index);
    void add_shape_to_group(i32 group_index, const std::shared_ptr<RotoShape>& shape);
    void remove_shape_from_group(i32 group_index, const std::shared_ptr<RotoShape>& shape);
    const std::vector<ShapeGroup>& groups() const { return groups_; }

    void link_shape_to_tracker(const std::shared_ptr<RotoShape>& shape,
                               const std::shared_ptr<PlanarTracker>& tracker);
    void unlink_shape_from_tracker(const std::shared_ptr<RotoShape>& shape);

    MotionBlurParams& motion_blur() { return motion_blur_; }
    const MotionBlurParams& motion_blur() const { return motion_blur_; }

    void render_mask(f32* alpha_out, i32 width, i32 height, const Rational& time) const;
    void render_mask_motion_blur(f32* alpha_out, i32 width, i32 height, const Rational& time) const;
    void process(const Rational& time);

    Signal<> on_shapes_changed;

private:
    void apply_tracker_transform(RotoShape& shape, const PlanarTracker& tracker, const Rational& time) const;

    std::vector<std::shared_ptr<RotoShape>> shapes_;
    std::vector<ShapeGroup> groups_;
    MotionBlurParams motion_blur_;
    std::string node_name_ = "Roto";

    struct TrackerLink {
        std::shared_ptr<RotoShape> shape;
        std::shared_ptr<PlanarTracker> tracker;
    };
    std::vector<TrackerLink> tracker_links_;
};

void register_compositing_nodes();

} // namespace hola
