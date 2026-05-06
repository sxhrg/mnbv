#include "hola/audio/audio_session_renderer.h"

#include "hola/audio/audio_format.h"
#include "hola/audio/audio_project_database.h"
#include "hola/dsp/timestretch.h"
#include "hola/dsp/wav_io.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace hola::audio {
namespace {

constexpr std::string_view kDomain = "audio.session_renderer";
constexpr f64 kUnitRateEpsilon = 1.0e-6;

Status make_error(StatusCode code, std::string message) {
    return Status(code, std::move(message), std::string(kDomain));
}

bool is_unit_rate(f64 value) {
    return std::abs(value - 1.0) <= kUnitRateEpsilon;
}

struct RenderPlanSummary {
    size_t resample_segment_count = 0;
    size_t source_to_track_channel_mapping_segment_count = 0;
    size_t track_to_session_channel_mapping_segment_count = 0;
    size_t playback_rate_segment_count = 0;
    size_t length_fit_segment_count = 0;
    size_t pitch_preserved_segment_count = 0;
    bool has_solo_tracks = false;
};

RenderPlanSummary summarize_plan(const AudioSessionRenderPlan& plan) {
    RenderPlanSummary summary;
    for (const auto& track : plan.tracks) {
        summary.has_solo_tracks = summary.has_solo_tracks || track.solo;
        for (const auto& segment : track.segments) {
            summary.resample_segment_count += segment.requirements.requires_resample ? 1u : 0u;
            summary.source_to_track_channel_mapping_segment_count +=
                segment.requirements.requires_source_to_track_channel_mapping ? 1u : 0u;
            summary.track_to_session_channel_mapping_segment_count +=
                segment.requirements.requires_track_to_session_channel_mapping ? 1u : 0u;
            summary.playback_rate_segment_count +=
                segment.requirements.requires_playback_rate_scaling ? 1u : 0u;
            summary.length_fit_segment_count += segment.requirements.requires_length_fit ? 1u : 0u;
            summary.pitch_preserved_segment_count +=
                segment.requirements.requires_pitch_preservation ? 1u : 0u;
        }
    }
    return summary;
}

void canonicalize_plan_summary(AudioSessionRenderPlan& plan) {
    const auto summary = summarize_plan(plan);
    plan.resample_segment_count = summary.resample_segment_count;
    plan.source_to_track_channel_mapping_segment_count =
        summary.source_to_track_channel_mapping_segment_count;
    plan.track_to_session_channel_mapping_segment_count =
        summary.track_to_session_channel_mapping_segment_count;
    plan.playback_rate_segment_count = summary.playback_rate_segment_count;
    plan.length_fit_segment_count = summary.length_fit_segment_count;
    plan.pitch_preserved_segment_count = summary.pitch_preserved_segment_count;
    plan.has_solo_tracks = summary.has_solo_tracks;
}

Result<i32> narrow_positive_i32(i64 value, std::string_view label) {
    if (value <= 0) {
        return make_error(StatusCode::InvalidArgument, std::string(label) + " must be positive");
    }
    if (value > static_cast<i64>(std::numeric_limits<i32>::max())) {
        return make_error(StatusCode::ResourceExhausted,
                          std::string(label) + " exceeds AudioBuffer limits");
    }
    return static_cast<i32>(value);
}

bool is_wav_path(std::string_view path) {
    std::filesystem::path fs_path{std::string(path)};
    std::string extension = fs_path.extension().string();
    std::transform(extension.begin(),
                   extension.end(),
                   extension.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return extension == ".wav";
}

std::string resolved_segment_path(const AudioRenderReferencePlan& reference) {
    if (!reference.resolved_path.empty()) {
        return reference.resolved_path;
    }
    if (!reference.conformed_path.empty()) {
        return reference.conformed_path;
    }
    return reference.source_path;
}

Result<std::shared_ptr<dsp::AudioBuffer>> clone_buffer(const dsp::AudioBuffer& input) {
    auto clone = input.clone();
    if (!clone) {
        return make_error(StatusCode::Internal, "failed to clone audio buffer");
    }
    return clone;
}

Result<i64> scale_sample_count(i64 sample_count,
                               i32 actual_sample_rate,
                               i32 reference_sample_rate,
                               std::string_view label) {
    if (sample_count < 0) {
        return make_error(StatusCode::InvalidArgument,
                          std::string(label) + " must not be negative");
    }
    if (actual_sample_rate <= 0 || reference_sample_rate <= 0) {
        return make_error(StatusCode::InvalidArgument, "sample rates must be positive");
    }
    if (actual_sample_rate == reference_sample_rate) {
        return sample_count;
    }

    const long double scaled =
        static_cast<long double>(sample_count) *
        static_cast<long double>(actual_sample_rate) /
        static_cast<long double>(reference_sample_rate);
    if (!std::isfinite(static_cast<double>(scaled)) ||
        scaled > static_cast<long double>(std::numeric_limits<i64>::max())) {
        return make_error(StatusCode::ResourceExhausted,
                          std::string(label) + " overflowed while scaling");
    }
    return static_cast<i64>(std::llround(scaled));
}

Result<std::shared_ptr<dsp::AudioBuffer>> map_channels(const dsp::AudioBuffer& input,
                                                       i32 target_channels) {
    if (target_channels <= 0) {
        return make_error(StatusCode::InvalidArgument, "target channel count must be positive");
    }
    if (input.channels() == target_channels) {
        return clone_buffer(input);
    }

    auto output = dsp::AudioBuffer::create(target_channels,
                                           input.sample_count(),
                                           input.sample_rate());
    if (!output) {
        return make_error(StatusCode::Internal, "failed to allocate channel-mapped buffer");
    }

    if (input.channels() == 1) {
        for (i32 frame = 0; frame < input.sample_count(); ++frame) {
            const f32 value = input.sample(0, frame);
            for (i32 channel = 0; channel < target_channels; ++channel) {
                output->set_sample(channel, frame, value);
            }
        }
        return output;
    }

    if (target_channels == 1) {
        const f32 scale = 1.0f / static_cast<f32>(input.channels());
        for (i32 frame = 0; frame < input.sample_count(); ++frame) {
            f32 sum = 0.0f;
            for (i32 channel = 0; channel < input.channels(); ++channel) {
                sum += input.sample(channel, frame);
            }
            output->set_sample(0, frame, sum * scale);
        }
        return output;
    }

    for (i32 frame = 0; frame < input.sample_count(); ++frame) {
        for (i32 channel = 0; channel < target_channels; ++channel) {
            const i32 source_channel = std::min(channel, input.channels() - 1);
            output->set_sample(channel, frame, input.sample(source_channel, frame));
        }
    }
    return output;
}

Result<std::shared_ptr<dsp::AudioBuffer>> fit_length(const dsp::AudioBuffer& input,
                                                     i64 target_sample_count) {
    auto count_res = narrow_positive_i32(target_sample_count, "target sample count");
    if (!count_res.ok()) {
        return count_res.error();
    }

    const i32 target = count_res.value();
    if (input.sample_count() == target) {
        return clone_buffer(input);
    }

    auto output = dsp::AudioBuffer::create(input.channels(), target, input.sample_rate());
    if (!output) {
        return make_error(StatusCode::Internal, "failed to allocate length-fitted buffer");
    }

    const i32 frames_to_copy = std::min(input.sample_count(), target);
    for (i32 frame = 0; frame < frames_to_copy; ++frame) {
        for (i32 channel = 0; channel < input.channels(); ++channel) {
            output->set_sample(channel, frame, input.sample(channel, frame));
        }
    }
    return output;
}

Result<std::shared_ptr<dsp::AudioBuffer>> load_segment_source(const AudioRenderSegment& segment) {
    const std::string path = resolved_segment_path(segment.reference);
    if (path.empty()) {
        return make_error(StatusCode::InvalidArgument, "render segment source path is empty");
    }
    if (!is_wav_path(path)) {
        return make_error(StatusCode::Unsupported, "only WAV media sources are supported");
    }

    auto info_res = dsp::wav_probe(path);
    if (!info_res.ok()) {
        return info_res.error();
    }

    i64 start_sample = segment.reference.source_in_samples;
    i64 duration_samples = segment.reference.source_duration_samples;
    if (duration_samples <= 0) {
        duration_samples = segment.clip_duration_samples;
    }

    auto scaled_start_res = scale_sample_count(start_sample,
                                               info_res.value().sample_rate,
                                               segment.reference.source_format.sample_rate,
                                               "source in");
    if (!scaled_start_res.ok()) {
        return scaled_start_res.error();
    }
    auto scaled_duration_res = scale_sample_count(duration_samples,
                                                  info_res.value().sample_rate,
                                                  segment.reference.source_format.sample_rate,
                                                  "source duration");
    if (!scaled_duration_res.ok()) {
        return scaled_duration_res.error();
    }

    start_sample = scaled_start_res.value();
    duration_samples = scaled_duration_res.value();
    duration_samples = std::min(duration_samples, info_res.value().total_samples - start_sample);
    if (start_sample < 0 || duration_samples <= 0 || start_sample >= info_res.value().total_samples) {
        return make_error(StatusCode::FailedPrecondition,
                          "render segment resolved to an empty media slice");
    }

    return dsp::wav_load_range(path, start_sample, duration_samples);
}

Result<std::shared_ptr<dsp::AudioBuffer>> apply_playback_rate(
    const dsp::AudioBuffer& input,
    const AudioRenderSegment& segment,
    const AudioSessionRendererOptions& options) {
    if (is_unit_rate(segment.reference.rate_scalar)) {
        return clone_buffer(input);
    }

    const f64 time_ratio = 1.0 / segment.reference.rate_scalar;
    if (!segment.reference.preserve_pitch) {
        return dsp::resample_ratio(input, time_ratio, options.resample_quality);
    }

    dsp::TimeStretchParams params;
    params.time_ratio = time_ratio;
    params.fft_size = std::max(16, options.time_stretch_fft_size);
    params.hop_size = std::max(1, options.time_stretch_hop_size);
    return dsp::time_stretch(input, params);
}

Result<std::shared_ptr<dsp::AudioBuffer>> render_segment_buffer(
    const AudioRenderSegment& segment,
    const AudioTrackRenderPlan& track,
    const AudioFormatDescriptor& session_format,
    const AudioSessionRendererOptions& options) {
    auto buffer_res = load_segment_source(segment);
    if (!buffer_res.ok()) {
        return buffer_res.error().with_context("clip '" + segment.clip_name + "'");
    }
    std::shared_ptr<dsp::AudioBuffer> buffer = std::move(buffer_res).value();

    if (buffer->sample_rate() != session_format.sample_rate) {
        auto resampled = dsp::resample(*buffer, session_format.sample_rate, options.resample_quality);
        if (!resampled.ok()) {
            return resampled.error().with_context("clip '" + segment.clip_name + "' resample");
        }
        buffer = std::move(resampled).value();
    }

    if (buffer->channels() != track.channel_count) {
        auto mapped = map_channels(*buffer, track.channel_count);
        if (!mapped.ok()) {
            return mapped.error().with_context("clip '" + segment.clip_name + "' track mapping");
        }
        buffer = std::move(mapped).value();
    }

    if (!is_unit_rate(segment.reference.rate_scalar)) {
        auto rate_changed = apply_playback_rate(*buffer, segment, options);
        if (!rate_changed.ok()) {
            return rate_changed.error().with_context("clip '" + segment.clip_name + "' playback rate");
        }
        buffer = std::move(rate_changed).value();
    }

    if (buffer->sample_count() != segment.clip_duration_samples) {
        auto fitted = fit_length(*buffer, segment.clip_duration_samples);
        if (!fitted.ok()) {
            return fitted.error().with_context("clip '" + segment.clip_name + "' duration fit");
        }
        buffer = std::move(fitted).value();
    }

    if (buffer->channels() != session_format.channel_count) {
        auto mapped = map_channels(*buffer, session_format.channel_count);
        if (!mapped.ok()) {
            return mapped.error().with_context("clip '" + segment.clip_name + "' session mapping");
        }
        buffer = std::move(mapped).value();
    }

    return buffer;
}

Result<void> mix_with_offset(dsp::AudioBuffer& destination,
                             const dsp::AudioBuffer& source,
                             i64 offset_frames) {
    if (destination.channels() != source.channels()) {
        return make_error(StatusCode::InvalidArgument, "mix channel counts do not match");
    }
    if (destination.sample_rate() != source.sample_rate()) {
        return make_error(StatusCode::InvalidArgument, "mix sample rates do not match");
    }
    if (offset_frames < 0 || offset_frames >= destination.sample_count()) {
        return make_error(StatusCode::InvalidArgument, "mix offset is outside the destination buffer");
    }

    const i32 offset = static_cast<i32>(offset_frames);
    const i32 frames_to_mix =
        std::min(source.sample_count(), destination.sample_count() - offset);
    for (i32 frame = 0; frame < frames_to_mix; ++frame) {
        for (i32 channel = 0; channel < destination.channels(); ++channel) {
            destination.set_sample(channel,
                                   offset + frame,
                                   destination.sample(channel, offset + frame) +
                                       source.sample(channel, frame));
        }
    }
    return {};
}

} // namespace

Result<void> AudioSessionRendererOptions::validate() const {
    if (time_stretch_fft_size <= 0 || time_stretch_hop_size <= 0) {
        return make_error(StatusCode::InvalidArgument,
                          "time-stretch FFT and hop sizes must be positive");
    }
    return {};
}

Result<void> AudioSessionMixdown::validate() const {
    HOLA_TRY(plan.validate());

    if (empty()) {
        if (mix_buffer) {
            return make_error(StatusCode::FailedPrecondition,
                              "empty mixdown should not carry a mix buffer");
        }
        return {};
    }

    if (!mix_buffer) {
        return make_error(StatusCode::FailedPrecondition, "mixdown buffer is missing");
    }
    if (mix_buffer->sample_rate() != plan.manifest.session_format.sample_rate ||
        mix_buffer->channels() != plan.manifest.session_format.channel_count ||
        mix_buffer->sample_count() != plan.total_duration_samples) {
        return make_error(StatusCode::FailedPrecondition,
                          "mixdown buffer does not match the render plan");
    }
    return {};
}

AudioSessionRenderer::AudioSessionRenderer(AudioSessionRendererOptions options)
    : options_(std::move(options)) {}

Result<void> AudioSessionRenderer::set_options(const AudioSessionRendererOptions& options) {
    HOLA_TRY(options.validate());
    options_ = options;
    return {};
}

Result<AudioSessionMixdown> AudioSessionRenderer::render(const AudioProjectDatabase& database,
                                                         const AudioExportRequest& request) const {
    AudioRenderPlanner planner;
    auto plan_res = planner.build(database, request);
    if (!plan_res.ok()) {
        return plan_res.error();
    }
    auto mixdown_res = render_plan(plan_res.value());
    if (!mixdown_res.ok()) {
        return mixdown_res.error();
    }

    AudioSessionMixdown mixdown = std::move(mixdown_res).value();
    mixdown.has_formal_export_provenance = true;
    return mixdown;
}

Result<AudioSessionMixdown> AudioSessionRenderer::render_from_manifest(
    const AudioProjectDatabase& database,
    const AudioExportManifest& manifest) const {
    AudioRenderPlanner planner;
    auto plan_res = planner.build_from_manifest(database, manifest);
    if (!plan_res.ok()) {
        return plan_res.error();
    }
    auto mixdown_res = render_plan(plan_res.value());
    if (!mixdown_res.ok()) {
        return mixdown_res.error();
    }

    AudioSessionMixdown mixdown = std::move(mixdown_res).value();
    mixdown.has_formal_export_provenance = true;
    return mixdown;
}

Result<AudioSessionMixdown> AudioSessionRenderer::render_plan(
    const AudioSessionRenderPlan& plan) const {
    HOLA_TRY(options_.validate());
    AudioSessionRenderPlan normalized_plan = plan;
    canonicalize_plan_summary(normalized_plan);
    HOLA_TRY(normalized_plan.validate());

    AudioSessionMixdown mixdown;
    mixdown.plan = normalized_plan;

    std::vector<const AudioTrackRenderPlan*> active_tracks;
    for (const auto& track : normalized_plan.tracks) {
        if (track.muted) {
            continue;
        }
        if (normalized_plan.has_solo_tracks && !track.solo) {
            continue;
        }
        active_tracks.push_back(&track);
        mixdown.rendered_segment_count += track.segments.size();
    }
    mixdown.rendered_track_count = active_tracks.size();

    if (normalized_plan.total_duration_samples <= 0 || active_tracks.empty()) {
        HOLA_TRY(mixdown.validate());
        return mixdown;
    }

    auto mix_length_res =
        narrow_positive_i32(normalized_plan.total_duration_samples, "session mix length");
    if (!mix_length_res.ok()) {
        return mix_length_res.error();
    }

    auto mix_buffer = dsp::AudioBuffer::create(normalized_plan.manifest.session_format.channel_count,
                                               mix_length_res.value(),
                                               normalized_plan.manifest.session_format.sample_rate);
    if (!mix_buffer) {
        return make_error(StatusCode::Internal, "failed to allocate session mix buffer");
    }

    for (const auto* track : active_tracks) {
        for (const auto& segment : track->segments) {
            auto segment_res = render_segment_buffer(segment,
                                                     *track,
                                                     normalized_plan.manifest.session_format,
                                                     options_);
            if (!segment_res.ok()) {
                return segment_res.error();
            }

            const i64 offset = segment.timeline_start_samples - normalized_plan.timeline_start_samples;
            auto mix_status = mix_with_offset(*mix_buffer, *segment_res.value(), offset);
            if (!mix_status.ok()) {
                return mix_status.error().with_context("clip '" + segment.clip_name + "' mix");
            }
        }
    }

    LoudnessMeter meter(normalized_plan.manifest.session_format.sample_rate,
                        normalized_plan.manifest.session_format.channel_count);
    meter.process(*mix_buffer);

    mixdown.mix_buffer = std::move(mix_buffer);
    mixdown.loudness = meter.result();
    HOLA_TRY(mixdown.validate());
    return mixdown;
}

Result<void> AudioSessionRenderer::export_mix(const AudioSessionMixdown& mixdown) const {
    HOLA_TRY(mixdown.validate());

    if (!mixdown.has_formal_export_provenance) {
        return make_error(StatusCode::FailedPrecondition,
                          "non-formal export objects cannot be written to disk");
    }
    return make_error(StatusCode::FailedPrecondition,
                      "formal export database validation is required before writing to disk");
}

Result<void> AudioSessionRenderer::export_mix(const AudioProjectDatabase& database,
                                              const AudioSessionMixdown& mixdown) const {
    HOLA_TRY(mixdown.validate());

    if (!mixdown.has_formal_export_provenance) {
        return make_error(StatusCode::FailedPrecondition,
                          "non-formal export objects cannot be written to disk");
    }

    auto manifest_res = database.validate_formal_export_manifest(mixdown.plan.manifest);
    if (!manifest_res.ok()) {
        return manifest_res.error().with_context("audio mix export formal manifest");
    }
    const AudioExportManifest manifest = manifest_res.value();

    if (!mixdown.mix_buffer) {
        return make_error(StatusCode::FailedPrecondition,
                          "audio mix export requires a rendered buffer");
    }

    const std::string& path = manifest.request.destination_path;
    if (path.empty()) {
        return make_error(StatusCode::InvalidArgument,
                          "audio mix export destination path is required");
    }
    if (!is_wav_path(path)) {
        return make_error(StatusCode::Unsupported, "only WAV export is supported");
    }

    std::error_code ec;
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            return make_error(StatusCode::IoError, "failed to create export directory");
        }
    }

    if (options_.export_float_wav || is_floating_point(manifest.session_format.sample_format)) {
        return dsp::wav_save_float(*mixdown.mix_buffer, path);
    }

    return dsp::wav_save(*mixdown.mix_buffer, path, manifest.session_format.bits_per_sample());
}

} // namespace hola::audio
