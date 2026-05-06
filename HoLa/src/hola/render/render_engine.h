#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/img/image.h"
#include "hola/rhi/compositor.h"
#include "hola/rhi/resource_pool.h"
#include "hola/scene3d/renderer_bridge.h"
#include <memory>
#include <functional>
#include <mutex>
#include <optional>
#include <vector>

namespace hola {

class NodeGraph;

// A render request
struct RenderRequest {
    Rational time;                  // timeline time to render
    i32 width = 1920;
    i32 height = 1080;
    PixelFormat format = PixelFormat::RGBA8;

    enum class Quality { Draft, Preview, Full } quality = Quality::Preview;

    // Optional: specific region to render (for partial updates)
    bool has_region = false;
    i32 region_x = 0, region_y = 0, region_w = 0, region_h = 0;
};

// Result of a render
struct RenderResult {
    std::shared_ptr<img::Image> image;
    Rational time;
    f64 render_time_ms = 0;
    bool from_cache = false;
};

// Source provider: given a media ID and time, returns a frame
using SourceProvider = std::function<Result<std::shared_ptr<img::Image>>(
    std::string_view media_id, const Rational& time, i32 width, i32 height)>;

// The main render engine
class RenderEngine {
public:
    RenderEngine();
    ~RenderEngine();

    // Set the source provider (how to get media frames)
    void set_source_provider(SourceProvider provider);

    // Attach a node graph for render_node_graph().
    void set_node_graph(NodeGraph* graph);
    NodeGraph* node_graph() const { return node_graph_; }

    // Render a single frame
    Result<RenderResult> render_frame(const RenderRequest& request);

    // Render a Scene3D frame via the formal SceneRenderPlan execution bridge.
    Result<scene3d::SceneRenderResult> render_scene3d(
        const scene3d::SceneRenderRequest& request);
    Result<scene3d::SceneRenderResult> render_scene3d(
        const scene3d::SceneRenderSnapshot& snapshot);
    // Deferred Scene3D results refresh backend batch/task metadata on access when possible.
    std::optional<scene3d::SceneRenderResult> latest_scene3d_result() const;
    std::optional<scene3d::SceneRenderDeferredStatusView> cached_scene3d_deferred_status() const;
    std::optional<scene3d::SceneRenderDeferredStatusView> latest_scene3d_deferred_status() const;
    std::optional<scene3d::SceneRenderResult> refresh_latest_scene3d_result(
        bool emit_update = true);
    std::optional<scene3d::SceneRenderDeferredStatusView> refresh_latest_scene3d_deferred_status(
        bool emit_update = true);
    scene3d::SceneRenderResult refresh_scene3d_result(
        const scene3d::SceneRenderResult& result,
        bool emit_update = true);

    // Render with layers (compositor mode)
    Result<RenderResult> render_composite(
        const std::vector<rhi::CompositeLayer>& layers,
        const RenderRequest& request);

    // Render from a node graph
    Result<RenderResult> render_node_graph(
        i32 output_node_id,
        const RenderRequest& request);

    // Cache management
    void enable_cache(bool enabled) { cache_enabled_ = enabled; }
    bool cache_enabled() const { return cache_enabled_; }
    void clear_cache();
    i32 cache_size() const;

    // Resource pool
    rhi::ResourcePool& resource_pool() { return pool_; }

    // Stats
    f64 average_render_time_ms() const;
    i64 total_frames_rendered() const { return total_frames_; }
    i64 cache_hits() const { return cache_hits_; }

    // Cancel current render
    void cancel();
    CancelTokenPtr cancel_token() const { return cancel_token_; }

    // Signals
    Signal<RenderResult> on_frame_rendered;
    Signal<scene3d::SceneRenderResult> on_scene3d_rendered;
    Signal<std::optional<scene3d::SceneRenderDeferredStatusView>> on_scene3d_deferred_status_changed;

private:
    enum class CacheKind : i32 {
        SourceFrame = 0,
        Composite = 1,
    };

    struct CacheKey {
        CacheKind kind = CacheKind::SourceFrame;
        Rational time;
        i32 width = 0;
        i32 height = 0;
        PixelFormat format = PixelFormat::RGBA8;
        RenderRequest::Quality quality = RenderRequest::Quality::Preview;
        bool has_region = false;
        i32 region_x = 0;
        i32 region_y = 0;
        i32 region_w = 0;
        i32 region_h = 0;
        i32 aux_id = 0;
        u64 signature = 0;
    };

    SourceProvider source_provider_;
    NodeGraph* node_graph_ = nullptr;
    rhi::ResourcePool pool_;
    CancelTokenPtr cancel_token_;
    bool cache_enabled_ = true;

    struct CacheEntry {
        CacheKey key;
        std::shared_ptr<img::Image> image;
        i64 access_count = 0;
    };
    std::vector<CacheEntry> cache_;
    i32 max_cache_size_ = 30;  // frames

    mutable std::mutex scene3d_result_mutex_;
    std::optional<scene3d::SceneRenderResult> latest_scene3d_result_;
    std::optional<scene3d::SceneRenderDeferredStatusView> latest_scene3d_deferred_status_;
    u64 scene3d_result_generation_ = 0;
    std::weak_ptr<render::DeviceBackendDocument> scene3d_result_document_;
    ConnectionId scene3d_result_document_connection_ = 0;
    bool scene3d_document_refresh_active_ = false;
    bool scene3d_document_refresh_pending_ = false;

    // Stats
    i64 total_frames_ = 0;
    i64 cache_hits_ = 0;
    f64 total_render_ms_ = 0;

    std::shared_ptr<img::Image> check_cache(const CacheKey& key);
    void add_to_cache(const CacheKey& key, std::shared_ptr<img::Image> image);
    bool apply_scene3d_deferred_status_locked(
        std::optional<scene3d::SceneRenderDeferredStatusView> next_status,
        std::optional<scene3d::SceneRenderDeferredStatusView>& emitted_status);
    bool clear_latest_scene3d_result(
        std::optional<scene3d::SceneRenderDeferredStatusView>& emitted_status);
    void disconnect_scene3d_result_document_locked();
    void observe_scene3d_result_locked(const scene3d::SceneRenderResult& result);
    void handle_scene3d_background_task_updated(const render::DeviceBackendBackgroundTask& task);
};

} // namespace hola
