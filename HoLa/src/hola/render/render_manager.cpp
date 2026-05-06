// hola/render/render_manager.cpp
#include "hola/render/render_manager.h"
#include "hola/effects/effects_common.h"
#include "hola/core/logger.h"
#include <cstring>

namespace hola {

// ---- Render job data structures ----
struct FootageJobData {
    std::string path;
    i32 stream_index = -1;
};

struct ShaderJobData {
    std::string vertex_src;
    std::string fragment_src;
    std::vector<std::pair<std::string, GpuTexturePtr>> input_textures;
};

// ---- BlendJobData: used for multi-track compositing ----
struct BlendJobData {
    BufferPtr   base_layer;     // bottom layer (destination)
    BufferPtr   top_layer;      // top layer (source)
    f32         opacity = 1.0f; // top layer opacity
    // Blend mode: 0=Normal/Over, 1=Add, 2=Multiply, 3=Screen
    i32         blend_mode = 0;
};

// ---- AudioMixJobData: used for multi-track audio mixing ----
struct AudioMixJobData {
    std::vector<BufferPtr> layers;
    std::vector<f32>       volumes;  // per-track volume
};

// ---- RenderProcessor ----

RenderProcessor::RenderProcessor(TicketPtr ticket, GpuDevice* gpu, DecoderCache* decoder_cache)
    : ticket_(std::move(ticket)), gpu_(gpu), decoder_cache_(decoder_cache) {
    set_cancel_token(ticket_->cancel_token());
}

void RenderProcessor::process(TicketPtr ticket, GpuDevice* gpu, DecoderCache* decoder_cache) {
    if (!ticket) return;

    ticket->start();

    RenderProcessor proc(ticket, gpu, decoder_cache);

    auto& vp = ticket->video_params();
    auto& ap = ticket->audio_params();

    NodeGlobals globals;
    globals.video_params = vp.video;
    globals.audio_params = ap.audio;
    globals.time = vp.time;
    globals.range = vp.range;
    proc.set_globals(globals);

    Node* node = vp.node ? vp.node : ap.node;
    if (!node) {
        ticket->finish_with_error("No render node specified");
        return;
    }

    try {
        auto table = proc.generate_table(node, globals.range);

        if (proc.is_cancelled()) {
            return;
        }

        auto result = table.get("_output");
        ticket->finish(result.data);
    } catch (const std::exception& e) {
        ticket->finish_with_error(e.what());
    }
}

void RenderProcessor::process_video_footage(const Node* node, const RenderJob& job,
                                             NodeValueTable& output) {
    if (!decoder_cache_) {
        HOLA_WARN("process_video_footage: no decoder cache");
        return;
    }

    // Extract footage info from job.data
    FootageJobData footage;
    try {
        footage = std::any_cast<FootageJobData>(job.data);
    } catch (...) {
        HOLA_WARN("process_video_footage: invalid job data for node=%s", node->name().c_str());
        return;
    }

    // Get decoder (reused from cache pool)
    auto decoder = decoder_cache_->get(footage.path, footage.stream_index);
    if (!decoder || !decoder->is_open()) {
        HOLA_WARN("process_video_footage: failed to open decoder for %s", footage.path.c_str());
        return;
    }

    // Decode frame at specified time
    Rational decode_time = node->adjust_input_time(globals().time);
    DecodedFrame frame;
    if (!decoder->decode_at(decode_time, frame)) {
        HOLA_WARN("process_video_footage: decode failed at t=%f for %s",
                  decode_time.to_double(), footage.path.c_str());
        decoder_cache_->release(decoder);
        return;
    }

    // If GPU available, upload to texture
    if (gpu_ && frame.data) {
        auto texture = gpu_->create_texture(frame.width, frame.height, frame.format);
        if (texture) {
            texture->upload(frame.data->data(), frame.data->size());
            output.push("_output", NodeValue(ValueType::Texture, texture));
        }
    } else if (frame.data) {
        // No GPU: output CPU buffer directly
        output.push("_output", NodeValue(ValueType::Texture, frame.data));
    }

    decoder_cache_->release(decoder);
    HOLA_TRACE("process_video_footage: node=%s t=%f", node->name().c_str(), decode_time.to_double());
}

void RenderProcessor::process_audio_footage(const Node* node, const RenderJob& job,
                                             NodeValueTable& output) {
    if (!decoder_cache_) return;

    FootageJobData footage;
    try {
        footage = std::any_cast<FootageJobData>(job.data);
    } catch (...) {
        HOLA_WARN("process_audio_footage: invalid job data for node=%s", node->name().c_str());
        return;
    }

    auto decoder = decoder_cache_->get(footage.path, footage.stream_index);
    if (!decoder || !decoder->is_open()) {
        HOLA_WARN("process_audio_footage: failed to open decoder for %s", footage.path.c_str());
        return;
    }

    // Decode audio range
    Rational decode_time = node->adjust_input_time(globals().time);
    DecodedFrame frame;
    if (decoder->decode_at(decode_time, frame) && frame.data) {
        output.push("_output", NodeValue(ValueType::Samples, frame.data));
    }

    decoder_cache_->release(decoder);
    HOLA_TRACE("process_audio_footage: node=%s", node->name().c_str());
}

void RenderProcessor::process_shader(const Node* node, const RenderJob& job,
                                      NodeValueTable& output) {
    if (!gpu_) {
        HOLA_WARN("process_shader: no GPU device");
        return;
    }

    // Get shader code from node
    std::string frag_src = node->shader_code();
    if (frag_src.empty()) {
        HOLA_WARN("process_shader: node=%s has no shader code", node->name().c_str());
        return;
    }

    // Default fullscreen vertex shader
    static const std::string default_vertex_src = R"(
        #version 330 core
        layout(location = 0) in vec2 a_pos;
        layout(location = 1) in vec2 a_uv;
        out vec2 v_uv;
        void main() {
            gl_Position = vec4(a_pos, 0.0, 1.0);
            v_uv = a_uv;
        }
    )";

    auto& vp = globals().video_params;
    i32 w = vp.width > 0 ? vp.width : 1920;
    i32 h = vp.height > 0 ? vp.height : 1080;
    PixelFormat fmt = vp.format != PixelFormat::None ? vp.format : PixelFormat::RGBA8;

    // Compile shader
    auto shader = gpu_->compile_shader(node->name(), default_vertex_src, frag_src);
    if (!shader) {
        HOLA_WARN("process_shader: failed to compile shader for node=%s", node->name().c_str());
        return;
    }

    // Create framebuffer
    auto fbo = gpu_->create_framebuffer(w, h, fmt);
    if (!fbo) {
        HOLA_WARN("process_shader: failed to create framebuffer");
        return;
    }

    // Bind input textures (from job.data)
    try {
        auto shader_data = std::any_cast<ShaderJobData>(job.data);
        for (i32 i = 0; i < static_cast<i32>(shader_data.input_textures.size()); ++i) {
            auto& [name, tex] = shader_data.input_textures[i];
            shader->set_texture(name, tex, i);
        }
    } catch (...) {
        // No extra input textures, continue
    }

    // Render
    auto cmd = gpu_->create_command_buffer();
    cmd->begin();
    cmd->draw_fullscreen(shader, fbo);
    cmd->end();
    cmd->submit_and_wait();

    // Output texture
    auto result_tex = fbo->color_attachment(0);
    if (result_tex) {
        output.push("_output", NodeValue(ValueType::Texture, result_tex));
    }

    HOLA_TRACE("process_shader: node=%s %dx%d", node->name().c_str(), w, h);
}

void RenderProcessor::process_samples(const Node* node, const RenderJob& job,
                                       NodeValueTable& output) {
    // Audio sample processing: mix, gain, fade, etc.

    // Check for AudioMixJobData first (multi-track audio mixing)
    try {
        auto mix_data = std::any_cast<AudioMixJobData>(job.data);
        if (mix_data.layers.empty()) return;

        // Use the first layer as the base, determine buffer size
        size_t buf_size = mix_data.layers[0]->size();
        auto mixed = Buffer::Alloc(buf_size);
        std::memset(mixed->data(), 0, buf_size);

        i64 sample_count = static_cast<i64>(buf_size / sizeof(f32));
        f32* dst = reinterpret_cast<f32*>(mixed->data());

        // Additive mixing with per-track volume
        for (size_t t = 0; t < mix_data.layers.size(); ++t) {
            if (!mix_data.layers[t]) continue;

            const f32* src = reinterpret_cast<const f32*>(mix_data.layers[t]->data());
            f32 vol = (t < mix_data.volumes.size()) ? mix_data.volumes[t] : 1.0f;
            i64 src_samples = static_cast<i64>(mix_data.layers[t]->size() / sizeof(f32));
            i64 count = std::min(sample_count, src_samples);

            for (i64 i = 0; i < count; ++i) {
                dst[i] += src[i] * vol;
            }
        }

        output.push("_output", NodeValue(ValueType::Samples, mixed));
        HOLA_TRACE("process_samples: node=%s (audio mix, %zu tracks)",
                   node->name().c_str(), mix_data.layers.size());
        return;
    } catch (...) {
        // Not AudioMixJobData, try single buffer passthrough
    }

    // Single buffer passthrough
    BufferPtr samples;
    try {
        samples = std::any_cast<BufferPtr>(job.data);
    } catch (...) {
        HOLA_WARN("process_samples: invalid job data for node=%s", node->name().c_str());
        return;
    }

    if (samples) {
        // Currently passthrough; audio effects can be added here later
        output.push("_output", NodeValue(ValueType::Samples, samples));
    }

    HOLA_TRACE("process_samples: node=%s", node->name().c_str());
}

void RenderProcessor::process_color_transform(const Node* node, const RenderJob& job,
                                               NodeValueTable& output) {
    // Color transform: OCIO or manual matrix
    GpuTexturePtr input_tex;
    try {
        input_tex = std::any_cast<GpuTexturePtr>(job.data);
    } catch (...) {
        // Try as BufferPtr
        try {
            auto buf = std::any_cast<BufferPtr>(job.data);
            if (buf && gpu_) {
                // Upload CPU buffer to GPU for color transform
                auto& vp = globals().video_params;
                input_tex = gpu_->create_texture(vp.width, vp.height, vp.format);
                if (input_tex) {
                    input_tex->upload(buf->data(), buf->size());
                }
            }
        } catch (...) {
            HOLA_WARN("process_color_transform: invalid job data for node=%s", node->name().c_str());
            return;
        }
    }

    if (input_tex) {
        // TODO: Apply OCIO color transform
        // Currently passthrough
        output.push("_output", NodeValue(ValueType::Texture, input_tex));
    }

    HOLA_TRACE("process_color_transform: node=%s", node->name().c_str());
}

void RenderProcessor::process_generate(const Node* node, const RenderJob& job,
                                        NodeValueTable& output) {
    auto& vp = globals().video_params;
    i32 w = vp.width > 0 ? vp.width : 1920;
    i32 h = vp.height > 0 ? vp.height : 1080;

    // RGBA f32 buffer (16 bytes per pixel)
    size_t frame_bytes = static_cast<size_t>(w) * h * 4 * sizeof(f32);

    // Try BlendJobData first (multi-track compositing)
    try {
        auto blend_data = std::any_cast<BlendJobData>(job.data);

        // We need both layers to composite
        if (!blend_data.base_layer || !blend_data.top_layer) {
            // If only one layer exists, pass it through
            if (blend_data.base_layer) {
                output.push("_output", NodeValue(ValueType::Texture, blend_data.base_layer));
            } else if (blend_data.top_layer) {
                output.push("_output", NodeValue(ValueType::Texture, blend_data.top_layer));
            }
            return;
        }

        // Allocate output buffer
        auto result = Buffer::Alloc(frame_bytes);
        const f32* base = reinterpret_cast<const f32*>(blend_data.base_layer->data());
        const f32* top  = reinterpret_cast<const f32*>(blend_data.top_layer->data());
        f32* dst = reinterpret_cast<f32*>(result->data());

        f32 opacity = blend_data.opacity;
        i64 pixel_count = static_cast<i64>(w) * h;

        switch (blend_data.blend_mode) {
        case 1: // Additive
            for (i64 i = 0; i < pixel_count; ++i) {
                i64 idx = i * 4;
                f32 src_a = top[idx + 3] * opacity;
                dst[idx + 0] = base[idx + 0] + top[idx + 0] * src_a;
                dst[idx + 1] = base[idx + 1] + top[idx + 1] * src_a;
                dst[idx + 2] = base[idx + 2] + top[idx + 2] * src_a;
                dst[idx + 3] = std::min(1.0f, base[idx + 3] + src_a);
            }
            break;

        case 2: // Multiply
            for (i64 i = 0; i < pixel_count; ++i) {
                i64 idx = i * 4;
                f32 src_a = top[idx + 3] * opacity;
                f32 inv_a = 1.0f - src_a;
                dst[idx + 0] = base[idx + 0] * (inv_a + top[idx + 0] * src_a);
                dst[idx + 1] = base[idx + 1] * (inv_a + top[idx + 1] * src_a);
                dst[idx + 2] = base[idx + 2] * (inv_a + top[idx + 2] * src_a);
                dst[idx + 3] = base[idx + 3] + src_a * (1.0f - base[idx + 3]);
            }
            break;

        case 3: // Screen
            for (i64 i = 0; i < pixel_count; ++i) {
                i64 idx = i * 4;
                f32 src_a = top[idx + 3] * opacity;
                f32 inv_a = 1.0f - src_a;
                f32 sr = top[idx + 0], sg = top[idx + 1], sb = top[idx + 2];
                f32 br = base[idx + 0], bg = base[idx + 1], bb = base[idx + 2];
                // Screen: 1 - (1-a)(1-b), blended with opacity
                dst[idx + 0] = br * inv_a + (1.0f - (1.0f - br) * (1.0f - sr)) * src_a;
                dst[idx + 1] = bg * inv_a + (1.0f - (1.0f - bg) * (1.0f - sg)) * src_a;
                dst[idx + 2] = bb * inv_a + (1.0f - (1.0f - bb) * (1.0f - sb)) * src_a;
                dst[idx + 3] = base[idx + 3] + src_a * (1.0f - base[idx + 3]);
            }
            break;

        default: // Normal (Porter-Duff Source Over)
            for (i64 i = 0; i < pixel_count; ++i) {
                i64 idx = i * 4;
                f32 src_a = top[idx + 3] * opacity;
                f32 inv_a = 1.0f - src_a;
                dst[idx + 0] = top[idx + 0] * src_a + base[idx + 0] * inv_a;
                dst[idx + 1] = top[idx + 1] * src_a + base[idx + 1] * inv_a;
                dst[idx + 2] = top[idx + 2] * src_a + base[idx + 2] * inv_a;
                dst[idx + 3] = src_a + base[idx + 3] * inv_a;
            }
            break;
        }

        output.push("_output", NodeValue(ValueType::Texture, result));
        HOLA_TRACE("process_generate: node=%s %dx%d (blend mode=%d)",
                   node->name().c_str(), w, h, blend_data.blend_mode);
        return;
    } catch (...) {
        // Not BlendJobData, continue
    }

    // Try GenerateJobData (effect node CPU processing)
    try {
        auto gen_data = std::any_cast<GenerateJobData>(job.data);

        // Use input buffer or allocate new one
        BufferPtr buffer;
        if (gen_data.input_buffer && gen_data.input_buffer->size() >= frame_bytes) {
            buffer = gen_data.input_buffer->make_writable();
        } else {
            buffer = Buffer::Alloc(frame_bytes);
            std::memset(buffer->data(), 0, frame_bytes);
        }

        // Call the effect node's processing function
        if (gen_data.process_fn) {
            gen_data.process_fn(reinterpret_cast<f32*>(buffer->data()), w, h);
        }

        output.push("_output", NodeValue(ValueType::Texture, buffer));
        HOLA_TRACE("process_generate: node=%s %dx%d (effect)", node->name().c_str(), w, h);
        return;
    } catch (...) {
        // Not GenerateJobData, fall through to default
    }

    // Default: allocate black frame
    auto buffer = Buffer::Alloc(frame_bytes);
    std::memset(buffer->data(), 0, frame_bytes);
    output.push("_output", NodeValue(ValueType::Texture, buffer));

    HOLA_TRACE("process_generate: node=%s %dx%d", node->name().c_str(), w, h);
}

// ---- PreviewAutoCacher ----

PreviewAutoCacher::PreviewAutoCacher() = default;
PreviewAutoCacher::~PreviewAutoCacher() { cancel_all(); }

void PreviewAutoCacher::set_project(NodeGraph* graph) {
    graph_ = graph;
    copier_.set_source(graph);
}

void PreviewAutoCacher::set_playhead(const Rational& time) {
    playhead_ = time;
    schedule_background_cache();
}

void PreviewAutoCacher::set_range(const TimeRange& visible_range) {
    visible_range_ = visible_range;
}

TicketPtr PreviewAutoCacher::request_frame(Node* viewer, const Rational& time,
                                            const VideoParams& params) {
    // Process any pending graph updates first
    if (copier_.has_pending_updates()) {
        copier_.process_updates();
    }

    // Find the corresponding node in the copy graph
    Node* copy_node = copier_.get_copy(viewer);
    if (!copy_node) copy_node = viewer; // fallback

    RenderVideoParams vp;
    vp.node = copy_node;
    vp.time = time;
    vp.range = TimeRange(time, Rational(1, params.width > 0 ? 24 : 1)); // single frame
    vp.video = params;

    return RenderManager::instance().render_frame(vp);
}

TicketPtr PreviewAutoCacher::request_audio(Node* viewer, const TimeRange& range,
                                            const AudioParams& params) {
    if (copier_.has_pending_updates()) {
        copier_.process_updates();
    }

    Node* copy_node = copier_.get_copy(viewer);
    if (!copy_node) copy_node = viewer;

    RenderAudioParams ap;
    ap.node = copy_node;
    ap.range = range;
    ap.audio = params;

    return RenderManager::instance().render_audio(ap);
}

void PreviewAutoCacher::force_cache_range(const TimeRange& range) {
    HOLA_DEBUG("Force cache range: [%f, %f)", range.in().to_double(), range.out().to_double());

    if (!graph_) return;

    // Process pending graph updates
    if (copier_.has_pending_updates()) {
        copier_.process_updates();
    }

    // Get the output node from the graph copy
    NodeGraph* copy_graph = copier_.copied_graph();
    Node* output_node = copy_graph ? copy_graph->output() : graph_->output();
    if (!output_node) return;

    // Determine frame rate: try to read from video params, default to 24fps
    // frame_duration = 1/fps as a Rational
    Rational frame_duration(1, 24);

    // Split range into individual frames
    Rational current = range.in();
    Rational range_end = range.out();

    std::vector<TicketPtr> new_tickets;

    while (current < range_end) {
        // Build cache key to check if already cached
        CacheKey key;
        key.node_id = output_node->instance_id();
        key.time_num = current.num();
        key.time_den = current.den();

        // Only submit if not already in the render cache
        if (!RenderManager::instance().render_cache()->has(key)) {
            RenderVideoParams vp;
            vp.node = output_node;
            vp.time = current;
            vp.range = TimeRange(current, frame_duration);

            auto ticket = RenderManager::instance().render_frame(vp);
            if (ticket) {
                new_tickets.push_back(ticket);
            }
        }

        current = current + frame_duration;
    }

    // Store all tickets
    if (!new_tickets.empty()) {
        std::lock_guard<std::mutex> lock(tickets_mutex_);
        for (auto& t : new_tickets) {
            active_tickets_.push_back(std::move(t));
        }
    }
}

void PreviewAutoCacher::set_paused(bool paused) {
    paused_ = paused;
    if (!paused) schedule_background_cache();
}

void PreviewAutoCacher::cancel_all() {
    std::lock_guard<std::mutex> lock(tickets_mutex_);
    for (auto& t : active_tickets_) {
        if (t) t->cancel();
    }
    active_tickets_.clear();
}

void PreviewAutoCacher::on_cache_invalidated(const TimeRange& range) {
    if (!paused_) {
        schedule_background_cache();
    }
}

void PreviewAutoCacher::schedule_background_cache() {
    if (paused_ || !graph_) return;

    // Process pending graph updates
    if (copier_.has_pending_updates()) {
        copier_.process_updates();
    }

    // Get the output node from the graph copy
    NodeGraph* copy_graph = copier_.copied_graph();
    Node* output_node = copy_graph ? copy_graph->output() : graph_->output();
    if (!output_node) return;

    // Determine frame rate (default 24fps)
    Rational frame_duration(1, 24);

    // Clean up completed/cancelled tickets first
    {
        std::lock_guard<std::mutex> lock(tickets_mutex_);
        active_tickets_.erase(
            std::remove_if(active_tickets_.begin(), active_tickets_.end(),
                [](const TicketPtr& t) {
                    return !t || t->is_finished() || t->is_cancelled();
                }),
            active_tickets_.end());
    }

    // Determine the caching window:
    // - Start from the current playhead frame
    // - Cache up to 30 frames ahead, but don't exceed visible_range end
    static constexpr i32 kMaxLookahead = 30;

    Rational cache_start = playhead_;
    Rational cache_end = playhead_ + frame_duration * Rational(kMaxLookahead, 1);

    // Clamp to visible range if set
    if (!visible_range_.duration().is_zero()) {
        if (cache_end > visible_range_.out()) {
            cache_end = visible_range_.out();
        }
    }

    // Schedule frames: current frame first (highest priority), then ahead
    std::vector<TicketPtr> new_tickets;
    Rational current = cache_start;

    while (current < cache_end) {
        // Check render cache
        CacheKey key;
        key.node_id = output_node->instance_id();
        key.time_num = current.num();
        key.time_den = current.den();

        if (!RenderManager::instance().render_cache()->has(key)) {
            RenderVideoParams vp;
            vp.node = output_node;
            vp.time = current;
            vp.range = TimeRange(current, frame_duration);

            auto ticket = RenderManager::instance().render_frame(vp);
            if (ticket) {
                new_tickets.push_back(ticket);
            }
        }

        current = current + frame_duration;
    }

    // Store new tickets
    if (!new_tickets.empty()) {
        std::lock_guard<std::mutex> lock(tickets_mutex_);
        for (auto& t : new_tickets) {
            active_tickets_.push_back(std::move(t));
        }
    }
}

// ---- RenderManager ----

RenderManager& RenderManager::instance() {
    static RenderManager s;
    return s;
}

RenderManager::RenderManager() = default;
RenderManager::~RenderManager() { shutdown(); }

void RenderManager::init(GpuDevice* gpu) {
    gpu_ = gpu;
    auto_cacher_.set_gpu(gpu);
    auto_cacher_.set_decoder_cache(&decoder_cache_);
    initialized_ = true;
    HOLA_INFO("RenderManager initialized");
}

void RenderManager::shutdown() {
    if (!initialized_) return;
    auto_cacher_.cancel_all();
    video_pool_.wait_all();
    audio_pool_.wait_all();
    decoder_cache_.flush();
    render_cache_.clear();
    initialized_ = false;
    HOLA_INFO("RenderManager shutdown");
}

TicketPtr RenderManager::render_frame(const RenderVideoParams& params) {
    auto ticket = std::make_shared<RenderTicket>();
    ticket->set_video_params(params);

    video_pool_.submit([this, ticket]() {
        process_ticket(ticket);
    });

    return ticket;
}

TicketPtr RenderManager::render_audio(const RenderAudioParams& params) {
    auto ticket = std::make_shared<RenderTicket>();
    ticket->set_audio_params(params);

    audio_pool_.submit([this, ticket]() {
        process_ticket(ticket);
    });

    return ticket;
}

bool RenderManager::cancel_ticket(TicketPtr ticket) {
    if (!ticket) return false;
    ticket->cancel();
    return true;
}

void RenderManager::process_ticket(TicketPtr ticket) {
    // Check cache
    auto& vp = ticket->video_params();
    if (vp.node) {
        CacheKey key;
        key.node_id = vp.node->instance_id();
        key.time_num = vp.time.num();
        key.time_den = vp.time.den();

        auto cached = render_cache_.get(key);
        if (cached) {
            ticket->finish(std::any(cached));
            return;
        }
    }

    RenderProcessor::process(ticket, gpu_, &decoder_cache_);

    // Store in cache
    if (ticket->has_result() && vp.node) {
        CacheKey key;
        key.node_id = vp.node->instance_id();
        key.time_num = vp.time.num();
        key.time_den = vp.time.den();

        try {
            auto result = std::any_cast<BufferPtr>(ticket->result());
            if (result) {
                render_cache_.put(key, result);
            }
        } catch (...) {
            // Result is not BufferPtr, skip caching
        }
    }
}

} // namespace hola
