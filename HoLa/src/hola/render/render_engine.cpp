// hola/render/render_engine.cpp - Unified render engine implementation
#include "hola/render/render_engine.h"

#include "hola/node/graph.h"
#include "hola/node/node_evaluator.h"

#include <algorithm>
#include <chrono>
#include <functional>

namespace hola {

namespace {

u64 hash_combine(u64 seed, u64 value) {
    return seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2));
}

u64 make_request_signature(const RenderRequest& request) {
    u64 signature = static_cast<u64>(request.width);
    signature = hash_combine(signature, static_cast<u64>(request.height));
    signature = hash_combine(signature, static_cast<u64>(request.format));
    signature = hash_combine(signature, static_cast<u64>(request.quality));
    signature = hash_combine(signature, request.has_region ? 1ULL : 0ULL);
    signature = hash_combine(signature, static_cast<u64>(request.region_x));
    signature = hash_combine(signature, static_cast<u64>(request.region_y));
    signature = hash_combine(signature, static_cast<u64>(request.region_w));
    signature = hash_combine(signature, static_cast<u64>(request.region_h));
    return signature;
}

u64 make_composite_signature(const std::vector<rhi::CompositeLayer>& layers) {
    u64 signature = static_cast<u64>(layers.size());
    for (const auto& layer : layers) {
        signature = hash_combine(signature, std::hash<const void*>{}(layer.image.get()));
        signature = hash_combine(signature, layer.image ? static_cast<u64>(layer.image->width()) : 0ULL);
        signature = hash_combine(signature, layer.image ? static_cast<u64>(layer.image->height()) : 0ULL);
        signature = hash_combine(
            signature,
            layer.image ? static_cast<u64>(layer.image->format()) : 0ULL);
        signature = hash_combine(signature, std::hash<float>{}(layer.opacity));
        signature = hash_combine(signature, static_cast<u64>(layer.blend_mode));
        signature = hash_combine(signature, layer.visible ? 1ULL : 0ULL);
        signature = hash_combine(signature, std::hash<float>{}(layer.translate_x));
        signature = hash_combine(signature, std::hash<float>{}(layer.translate_y));
        signature = hash_combine(signature, std::hash<float>{}(layer.scale_x));
        signature = hash_combine(signature, std::hash<float>{}(layer.scale_y));
        signature = hash_combine(signature, std::hash<float>{}(layer.rotation_deg));
        signature = hash_combine(signature, std::hash<float>{}(layer.anchor_x));
        signature = hash_combine(signature, std::hash<float>{}(layer.anchor_y));
        signature = hash_combine(signature, layer.has_crop ? 1ULL : 0ULL);
        signature = hash_combine(signature, std::hash<float>{}(layer.crop_left));
        signature = hash_combine(signature, std::hash<float>{}(layer.crop_top));
        signature = hash_combine(signature, std::hash<float>{}(layer.crop_right));
        signature = hash_combine(signature, std::hash<float>{}(layer.crop_bottom));
    }
    return signature;
}

i32 resolve_output_node_index(const NodeGraph& graph, i32 requested_output_node_id) {
    if (requested_output_node_id >= 0 &&
        requested_output_node_id < static_cast<i32>(graph.nodes().size())) {
        return requested_output_node_id;
    }

    Node* output = graph.output();
    if (!output) {
        return -1;
    }

    for (i32 i = 0; i < static_cast<i32>(graph.nodes().size()); ++i) {
        if (graph.nodes()[i].get() == output) {
            return i;
        }
    }
    return -1;
}

bool scene3d_result_has_observable_background_state(
    const scene3d::SceneRenderResult& result) {
    if (result.snapshot.backend_runtime == nullptr) {
        return false;
    }
    if (result.deferred
        || !result.batch_id.is_nil()
        || result.batch_task_id.has_value()
        || result.batch_record.has_value()) {
        return true;
    }

    const auto& workflow_report = result.snapshot.backend_selection.workflow_report;
    if (!workflow_report.has_value()) {
        return false;
    }
    return !workflow_report->batch_id.is_nil()
        || workflow_report->batch_task_id.has_value()
        || workflow_report->diagnostics_task_id.has_value()
        || workflow_report->recovery_task_id.has_value()
        || workflow_report->batch_task.has_value()
        || workflow_report->diagnostics_task.has_value()
        || workflow_report->recovery_task.has_value();
}

} // namespace

RenderEngine::RenderEngine()
    : cancel_token_(std::make_shared<CancelToken>()) {}

RenderEngine::~RenderEngine() {
    std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
    disconnect_scene3d_result_document_locked();
}

void RenderEngine::set_source_provider(SourceProvider provider) {
    source_provider_ = std::move(provider);
    clear_cache();
}

void RenderEngine::set_node_graph(NodeGraph* graph) {
    if (node_graph_ == graph) {
        return;
    }
    node_graph_ = graph;
    clear_cache();
}

bool RenderEngine::apply_scene3d_deferred_status_locked(
    std::optional<scene3d::SceneRenderDeferredStatusView> next_status,
    std::optional<scene3d::SceneRenderDeferredStatusView>& emitted_status) {
    if (!scene3d::deferred_scene_render_status_view_changed(
            latest_scene3d_deferred_status_,
            next_status)) {
        return false;
    }
    latest_scene3d_deferred_status_ = std::move(next_status);
    emitted_status = latest_scene3d_deferred_status_;
    return true;
}

Result<RenderResult> RenderEngine::render_frame(const RenderRequest& request) {
    auto start = std::chrono::steady_clock::now();
    const CacheKey cache_key{
        CacheKind::SourceFrame,
        request.time,
        request.width,
        request.height,
        request.format,
        request.quality,
        request.has_region,
        request.region_x,
        request.region_y,
        request.region_w,
        request.region_h,
        0,
        make_request_signature(request),
    };

    // Check cancellation
    if (cancel_token_->is_cancelled()) {
        return Status::cancelled("Render cancelled", "render_engine");
    }

    // Check cache first
    if (cache_enabled_) {
        auto cached = check_cache(cache_key);
        if (cached) {
            RenderResult result;
            result.image = cached;
            result.time = request.time;
            result.render_time_ms = 0;
            result.from_cache = true;
            ++cache_hits_;
            ++total_frames_;
            std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
            const bool emit_status = clear_latest_scene3d_result(emitted_status);
            on_frame_rendered.emit(result);
            if (emit_status) {
                on_scene3d_deferred_status_changed.emit(emitted_status);
            }
            return result;
        }
    }

    // Need a source provider to render
    if (!source_provider_) {
        return Status::failed_precondition(
            "No source provider set", "render_engine");
    }

    // Use source provider to get the frame
    auto frame_result = source_provider_(
        "", request.time, request.width, request.height);
    if (!frame_result.ok()) {
        return frame_result.error();
    }

    auto image = std::move(frame_result).value();

    // Cache the result
    if (cache_enabled_ && image) {
        add_to_cache(cache_key, image);
    }

    auto end = std::chrono::steady_clock::now();
    f64 elapsed_ms = std::chrono::duration<f64, std::milli>(end - start).count();

    RenderResult result;
    result.image = image;
    result.time = request.time;
    result.render_time_ms = elapsed_ms;
    result.from_cache = false;

    ++total_frames_;
    total_render_ms_ += elapsed_ms;

    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    const bool emit_status = clear_latest_scene3d_result(emitted_status);
    on_frame_rendered.emit(result);
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
    return result;
}

Result<scene3d::SceneRenderResult> RenderEngine::render_scene3d(
    const scene3d::SceneRenderRequest& request) {
    if (cancel_token_->is_cancelled()) {
        return Status::cancelled("Render cancelled", "render_engine");
    }

    auto rendered = scene3d::render_scene_request(request);
    if (!rendered.ok()) {
        return rendered.error();
    }

    const auto scene_result = rendered.value();

    if (scene_result.image) {
        ++total_frames_;
        total_render_ms_ += scene_result.render_time_ms;

        RenderResult frame_result;
        frame_result.image = scene_result.image;
        frame_result.time = scene_result.time;
        frame_result.render_time_ms = scene_result.render_time_ms;
        frame_result.from_cache = false;
        on_frame_rendered.emit(frame_result);
    }

    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
        latest_scene3d_result_ = scene_result;
        ++scene3d_result_generation_;
        observe_scene3d_result_locked(scene_result);
        emit_status = apply_scene3d_deferred_status_locked(
            scene3d::describe_scene_render_deferred_status(scene_result),
            emitted_status);
    }

    on_scene3d_rendered.emit(scene_result);
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }

    return scene_result;
}

Result<scene3d::SceneRenderResult> RenderEngine::render_scene3d(
    const scene3d::SceneRenderSnapshot& snapshot) {
    if (cancel_token_->is_cancelled()) {
        return Status::cancelled("Render cancelled", "render_engine");
    }

    auto rendered = scene3d::render_scene_snapshot(snapshot);
    if (!rendered.ok()) {
        return rendered.error();
    }

    const auto scene_result = rendered.value();

    if (scene_result.image) {
        ++total_frames_;
        total_render_ms_ += scene_result.render_time_ms;

        RenderResult frame_result;
        frame_result.image = scene_result.image;
        frame_result.time = scene_result.time;
        frame_result.render_time_ms = scene_result.render_time_ms;
        frame_result.from_cache = false;
        on_frame_rendered.emit(frame_result);
    }

    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
        latest_scene3d_result_ = scene_result;
        ++scene3d_result_generation_;
        observe_scene3d_result_locked(scene_result);
        emit_status = apply_scene3d_deferred_status_locked(
            scene3d::describe_scene_render_deferred_status(scene_result),
            emitted_status);
    }

    on_scene3d_rendered.emit(scene_result);
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }

    return scene_result;
}

std::optional<scene3d::SceneRenderResult> RenderEngine::latest_scene3d_result() const {
    std::optional<scene3d::SceneRenderResult> current_result;
    {
        std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
        current_result = latest_scene3d_result_;
    }

    if (!current_result.has_value()) {
        return std::nullopt;
    }
    return scene3d::refresh_scene_render_result(*current_result);
}

std::optional<scene3d::SceneRenderDeferredStatusView>
RenderEngine::cached_scene3d_deferred_status() const {
    std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
    return latest_scene3d_deferred_status_;
}

std::optional<scene3d::SceneRenderDeferredStatusView> RenderEngine::latest_scene3d_deferred_status() const {
    auto current_result = latest_scene3d_result();
    if (!current_result.has_value()) {
        return std::nullopt;
    }
    return scene3d::describe_scene_render_deferred_status(*current_result);
}

std::optional<scene3d::SceneRenderResult> RenderEngine::refresh_latest_scene3d_result(
    bool emit_update) {
    std::optional<scene3d::SceneRenderResult> current_result;
    u64 result_generation = 0;
    std::optional<scene3d::SceneRenderResult> emitted_result;
    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
        current_result = latest_scene3d_result_;
        result_generation = scene3d_result_generation_;
    }

    if (!current_result.has_value()) {
        return std::nullopt;
    }

    auto refreshed = scene3d::refresh_scene_render_result(*current_result);
    auto refreshed_status = scene3d::describe_scene_render_deferred_status(refreshed);
    {
        std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
        if (scene3d_result_generation_ == result_generation) {
            const bool status_changed =
                scene3d::deferred_scene_render_status_changed(*current_result, refreshed);
            latest_scene3d_result_ = refreshed;
            observe_scene3d_result_locked(refreshed);
            if (status_changed) {
                ++scene3d_result_generation_;
                emitted_result = latest_scene3d_result_;
            }
            emit_status = apply_scene3d_deferred_status_locked(
                std::move(refreshed_status),
                emitted_status);
        }
        current_result = latest_scene3d_result_;
    }

    if (emit_update && emitted_result.has_value()) {
        on_scene3d_rendered.emit(*emitted_result);
    }
    if (emit_update && emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
    return current_result;
}

std::optional<scene3d::SceneRenderDeferredStatusView>
RenderEngine::refresh_latest_scene3d_deferred_status(bool emit_update) {
    auto current_result = refresh_latest_scene3d_result(emit_update);
    if (!current_result.has_value()) {
        return std::nullopt;
    }
    return scene3d::describe_scene_render_deferred_status(*current_result);
}

scene3d::SceneRenderResult RenderEngine::refresh_scene3d_result(
    const scene3d::SceneRenderResult& result,
    bool emit_update) {
    auto refreshed = scene3d::refresh_scene_render_result(result);
    if (emit_update && scene3d::deferred_scene_render_status_changed(result, refreshed)) {
        on_scene3d_rendered.emit(refreshed);
        on_scene3d_deferred_status_changed.emit(
            scene3d::describe_scene_render_deferred_status(refreshed));
    }
    return refreshed;
}

Result<RenderResult> RenderEngine::render_composite(
    const std::vector<rhi::CompositeLayer>& layers,
    const RenderRequest& request) {

    auto start = std::chrono::steady_clock::now();
    const CacheKey cache_key{
        CacheKind::Composite,
        request.time,
        request.width,
        request.height,
        request.format,
        request.quality,
        request.has_region,
        request.region_x,
        request.region_y,
        request.region_w,
        request.region_h,
        0,
        hash_combine(make_request_signature(request), make_composite_signature(layers)),
    };

    if (cancel_token_->is_cancelled()) {
        return Status::cancelled("Render cancelled", "render_engine");
    }

    // Check cache
    if (cache_enabled_) {
        auto cached = check_cache(cache_key);
        if (cached) {
            RenderResult result;
            result.image = cached;
            result.time = request.time;
            result.render_time_ms = 0;
            result.from_cache = true;
            ++cache_hits_;
            ++total_frames_;
            std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
            const bool emit_status = clear_latest_scene3d_result(emitted_status);
            on_frame_rendered.emit(result);
            if (emit_status) {
                on_scene3d_deferred_status_changed.emit(emitted_status);
            }
            return result;
        }
    }

    // Create compositor and add layers
    rhi::Compositor compositor(request.width, request.height, &pool_);
    compositor.set_background(0.0f, 0.0f, 0.0f, 1.0f);

    for (auto& layer : layers) {
        if (layer.visible) {
            compositor.add_layer(layer);
        }
    }

    // Execute compositing
    auto comp_result = compositor.composite(cancel_token_);
    if (!comp_result.ok()) {
        return comp_result.error();
    }

    auto image = std::move(comp_result).value();

    // Cache the result
    if (cache_enabled_ && image) {
        add_to_cache(cache_key, image);
    }

    auto end = std::chrono::steady_clock::now();
    f64 elapsed_ms = std::chrono::duration<f64, std::milli>(end - start).count();

    RenderResult result;
    result.image = image;
    result.time = request.time;
    result.render_time_ms = elapsed_ms;
    result.from_cache = false;

    ++total_frames_;
    total_render_ms_ += elapsed_ms;

    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    const bool emit_status = clear_latest_scene3d_result(emitted_status);
    on_frame_rendered.emit(result);
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
    return result;
}

Result<RenderResult> RenderEngine::render_node_graph(
    i32 output_node_id,
    const RenderRequest& request) {
    auto start = std::chrono::steady_clock::now();

    if (cancel_token_->is_cancelled()) {
        return Status::cancelled("Render cancelled", "render_engine");
    }
    if (!node_graph_) {
        return Status::failed_precondition(
            "No node graph set",
            "render_engine");
    }
    if (!node_graph_->validate()) {
        return Status::failed_precondition(
            "Node graph is invalid",
            "render_engine");
    }

    const i32 resolved_output_node_id = resolve_output_node_index(*node_graph_, output_node_id);
    if (resolved_output_node_id < 0) {
        return Status::not_found(
            "Output node was not found in the attached graph",
            "render_engine");
    }

    NodeEvaluator evaluator(*node_graph_);
    evaluator.set_time(request.time.to_double());
    evaluator.set_resolution(request.width, request.height);

    auto evaluated = evaluator.evaluate(resolved_output_node_id, cancel_token_);
    if (!evaluated.ok()) {
        return evaluated.error();
    }
    if (!evaluated.value().image) {
        return Status::not_found(
            "Output node did not produce an image",
            "render_engine");
    }

    auto end = std::chrono::steady_clock::now();
    const f64 elapsed_ms =
        std::chrono::duration<f64, std::milli>(end - start).count();

    RenderResult result;
    result.image = evaluated.value().image;
    result.time = request.time;
    result.render_time_ms = elapsed_ms;
    result.from_cache = false;

    ++total_frames_;
    total_render_ms_ += elapsed_ms;

    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    const bool emit_status = clear_latest_scene3d_result(emitted_status);
    on_frame_rendered.emit(result);
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
    return result;
}

void RenderEngine::clear_cache() {
    cache_.clear();
}

bool RenderEngine::clear_latest_scene3d_result(
    std::optional<scene3d::SceneRenderDeferredStatusView>& emitted_status) {
    std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
    if (!latest_scene3d_result_.has_value() && !latest_scene3d_deferred_status_.has_value()) {
        return false;
    }
    disconnect_scene3d_result_document_locked();
    latest_scene3d_result_.reset();
    ++scene3d_result_generation_;
    return apply_scene3d_deferred_status_locked(std::nullopt, emitted_status);
}

void RenderEngine::disconnect_scene3d_result_document_locked() {
    if (scene3d_result_document_connection_ != 0) {
        if (auto document = scene3d_result_document_.lock()) {
            document->on_background_task_updated.disconnect(scene3d_result_document_connection_);
        }
        scene3d_result_document_connection_ = 0;
    }
    scene3d_result_document_.reset();
    scene3d_document_refresh_active_ = false;
    scene3d_document_refresh_pending_ = false;
}

void RenderEngine::observe_scene3d_result_locked(const scene3d::SceneRenderResult& result) {
    if (!scene3d_result_has_observable_background_state(result)
        || result.snapshot.backend_runtime == nullptr) {
        disconnect_scene3d_result_document_locked();
        return;
    }

    auto document = result.snapshot.backend_runtime->document();
    if (!document) {
        disconnect_scene3d_result_document_locked();
        return;
    }

    if (scene3d_result_document_connection_ != 0) {
        if (auto existing = scene3d_result_document_.lock()) {
            if (existing.get() == document.get()) {
                return;
            }
            existing->on_background_task_updated.disconnect(scene3d_result_document_connection_);
        }
    }

    scene3d_result_document_ = document;
    scene3d_result_document_connection_ =
        document->on_background_task_updated.connect(
            [this](const render::DeviceBackendBackgroundTask& task) {
                handle_scene3d_background_task_updated(task);
            });
}

void RenderEngine::handle_scene3d_background_task_updated(
    const render::DeviceBackendBackgroundTask&) {
    for (;;) {
        {
            std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
            if (scene3d_document_refresh_active_) {
                scene3d_document_refresh_pending_ = true;
                return;
            }
            scene3d_document_refresh_active_ = true;
            scene3d_document_refresh_pending_ = false;
        }

        refresh_latest_scene3d_result(true);

        {
            std::lock_guard<std::mutex> lock(scene3d_result_mutex_);
            if (!scene3d_document_refresh_pending_) {
                scene3d_document_refresh_active_ = false;
                return;
            }
            scene3d_document_refresh_pending_ = false;
        }
    }
}

i32 RenderEngine::cache_size() const {
    return static_cast<i32>(cache_.size());
}

f64 RenderEngine::average_render_time_ms() const {
    i64 non_cached = total_frames_ - cache_hits_;
    if (non_cached <= 0) return 0;
    return total_render_ms_ / static_cast<f64>(non_cached);
}

void RenderEngine::cancel() {
    cancel_token_->cancel();
    // Create a fresh token for future renders
    cancel_token_ = std::make_shared<CancelToken>();
}

std::shared_ptr<img::Image> RenderEngine::check_cache(const CacheKey& key) {
    for (auto& entry : cache_) {
        if (entry.key.kind == key.kind &&
            entry.key.time == key.time &&
            entry.key.width == key.width &&
            entry.key.height == key.height &&
            entry.key.format == key.format &&
            entry.key.quality == key.quality &&
            entry.key.has_region == key.has_region &&
            entry.key.region_x == key.region_x &&
            entry.key.region_y == key.region_y &&
            entry.key.region_w == key.region_w &&
            entry.key.region_h == key.region_h &&
            entry.key.aux_id == key.aux_id &&
            entry.key.signature == key.signature) {
            ++entry.access_count;
            return entry.image;
        }
    }
    return nullptr;
}

void RenderEngine::add_to_cache(const CacheKey& key, std::shared_ptr<img::Image> image) {
    // Check if already cached
    for (auto& entry : cache_) {
        if (entry.key.kind == key.kind &&
            entry.key.time == key.time &&
            entry.key.width == key.width &&
            entry.key.height == key.height &&
            entry.key.format == key.format &&
            entry.key.quality == key.quality &&
            entry.key.has_region == key.has_region &&
            entry.key.region_x == key.region_x &&
            entry.key.region_y == key.region_y &&
            entry.key.region_w == key.region_w &&
            entry.key.region_h == key.region_h &&
            entry.key.aux_id == key.aux_id &&
            entry.key.signature == key.signature) {
            entry.image = image;
            return;
        }
    }

    // Evict oldest (least accessed) if at capacity
    if (static_cast<i32>(cache_.size()) >= max_cache_size_) {
        auto oldest = std::min_element(cache_.begin(), cache_.end(),
            [](const CacheEntry& a, const CacheEntry& b) {
                return a.access_count < b.access_count;
            });
        if (oldest != cache_.end()) {
            cache_.erase(oldest);
        }
    }

    CacheEntry entry;
    entry.key = key;
    entry.image = std::move(image);
    entry.access_count = 0;
    cache_.push_back(std::move(entry));
}

} // namespace hola
