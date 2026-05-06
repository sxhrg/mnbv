#pragma once

#include "hola/audio/audio_render_plan.h"
#include "hola/audio/loudness.h"
#include "hola/dsp/resample.h"

#include <memory>

namespace hola::audio {

class AudioProjectDatabase;

struct AudioSessionRendererOptions {
    dsp::ResampleQuality resample_quality = dsp::ResampleQuality::Sinc;
    i32 time_stretch_fft_size = 2048;
    i32 time_stretch_hop_size = 512;
    bool export_float_wav = false;

    Result<void> validate() const;
};

struct AudioSessionMixdown {
    AudioSessionRenderPlan plan;
    bool has_formal_export_provenance = false;
    size_t rendered_track_count = 0;
    size_t rendered_segment_count = 0;
    std::shared_ptr<dsp::AudioBuffer> mix_buffer;
    ::hola::LoudnessResult loudness;

    bool empty() const {
        return rendered_track_count == 0 || rendered_segment_count == 0 ||
               plan.total_duration_samples <= 0;
    }

    Result<void> validate() const;
};

class AudioSessionRenderer {
public:
    explicit AudioSessionRenderer(AudioSessionRendererOptions options = {});

    const AudioSessionRendererOptions& options() const { return options_; }
    Result<void> set_options(const AudioSessionRendererOptions& options);

    Result<AudioSessionMixdown> render(const AudioProjectDatabase& database,
                                       const AudioExportRequest& request) const;
    Result<AudioSessionMixdown> render_from_manifest(const AudioProjectDatabase& database,
                                                     const AudioExportManifest& manifest) const;
    Result<AudioSessionMixdown> render_plan(const AudioSessionRenderPlan& plan) const;
    Result<void> export_mix(const AudioProjectDatabase& database,
                            const AudioSessionMixdown& mixdown) const;
    Result<void> export_mix(const AudioSessionMixdown& mixdown) const;

private:
    AudioSessionRendererOptions options_;
};

} // namespace hola::audio
