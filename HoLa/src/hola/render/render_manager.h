#pragma once

#include "hola/core/thread_pool.h"
#include "hola/gpu/gpu_device.h"
#include "hola/media/media_io.h"
#include "hola/node/graph.h"
#include "hola/node/traverser.h"
#include "hola/render/render_cache.h"
#include "hola/render/render_ticket.h"
#include <queue>

namespace hola {

class RenderProcessor : public NodeTraverser {
public:
    static void process(TicketPtr ticket, GpuDevice* gpu, DecoderCache* decoder_cache);

protected:
    void process_video_footage(const Node* node, const RenderJob& job,
                               NodeValueTable& output) override;
    void process_audio_footage(const Node* node, const RenderJob& job,
                               NodeValueTable& output) override;
    void process_shader(const Node* node, const RenderJob& job,
                        NodeValueTable& output) override;
    void process_samples(const Node* node, const RenderJob& job,
                         NodeValueTable& output) override;
    void process_color_transform(const Node* node, const RenderJob& job,
                                 NodeValueTable& output) override;
    void process_generate(const Node* node, const RenderJob& job,
                          NodeValueTable& output) override;
    bool use_cache() const override { return true; }

private:
    RenderProcessor(TicketPtr ticket, GpuDevice* gpu, DecoderCache* decoder_cache);

    TicketPtr ticket_;
    GpuDevice* gpu_;
    DecoderCache* decoder_cache_;
};

class PreviewAutoCacher {
public:
    PreviewAutoCacher();
    ~PreviewAutoCacher();

    void set_project(NodeGraph* graph);
    void set_playhead(const Rational& time);
    void set_range(const TimeRange& visible_range);

    TicketPtr request_frame(Node* viewer, const Rational& time, const VideoParams& params);
    TicketPtr request_audio(Node* viewer, const TimeRange& range, const AudioParams& params);

    void force_cache_range(const TimeRange& range);

    void set_paused(bool paused);
    bool is_paused() const { return paused_; }

    void cancel_all();

    void set_gpu(GpuDevice* gpu) { gpu_ = gpu; }
    void set_decoder_cache(DecoderCache* cache) { decoder_cache_ = cache; }

private:
    void on_cache_invalidated(const TimeRange& range);
    void schedule_background_cache();

    NodeGraph* graph_ = nullptr;
    ProjectCopier copier_;
    GpuDevice* gpu_ = nullptr;
    DecoderCache* decoder_cache_ = nullptr;

    Rational playhead_;
    TimeRange visible_range_;
    bool paused_ = false;

    std::vector<TicketPtr> active_tickets_;
    std::mutex tickets_mutex_;
};

class RenderManager {
public:
    static RenderManager& instance();

    void init(GpuDevice* gpu);
    void shutdown();

    TicketPtr render_frame(const RenderVideoParams& params);
    TicketPtr render_audio(const RenderAudioParams& params);

    bool cancel_ticket(TicketPtr ticket);

    PreviewAutoCacher* auto_cacher() { return &auto_cacher_; }
    DecoderCache* decoder_cache() { return &decoder_cache_; }
    RenderCache* render_cache() { return &render_cache_; }

private:
    RenderManager();
    ~RenderManager();

    void process_ticket(TicketPtr ticket);

    GpuDevice* gpu_ = nullptr;
    ThreadPool video_pool_{2};
    ThreadPool audio_pool_{1};
    DecoderCache decoder_cache_{32};
    RenderCache render_cache_;
    PreviewAutoCacher auto_cacher_;
    bool initialized_ = false;
};

} // namespace hola
