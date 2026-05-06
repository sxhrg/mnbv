#pragma once

#include "hola/audio/audio_project_model.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace hola::audio {

class AudioProjectDatabase;

struct AudioRenderTransformExplanation {
    AudioFormatDescriptor source_format;
    AudioFormatDescriptor target_format;
    std::string reason;

    Result<void> validate() const;
};

struct AudioRenderRequirements {
    bool requires_resample = false;
    bool requires_source_to_track_channel_mapping = false;
    bool requires_track_to_session_channel_mapping = false;
    bool requires_playback_rate_scaling = false;
    bool requires_length_fit = false;
    bool requires_pitch_preservation = false;
    bool use_conformed_media = false;
    std::optional<AudioRenderTransformExplanation> resample_explanation;
    std::optional<AudioRenderTransformExplanation> source_to_track_channel_mapping_explanation;
    std::optional<AudioRenderTransformExplanation> track_to_session_channel_mapping_explanation;

    bool requires_signal_processing() const;
    Result<void> validate() const;
};

struct AudioRenderReferencePlan {
    AudioMediaReferenceId media_reference_id;
    AudioVersionId media_reference_version_id;
    AudioMediaSourceId media_source_id;
    AudioVersionId media_source_version_id;
    StableId project_asset_id;
    std::string role = "source";
    std::string display_name;
    std::string source_path;
    std::string conformed_path;
    std::string resolved_path;
    std::string codec;
    AudioMediaOrigin origin = AudioMediaOrigin::ImportedFile;
    AudioFormatDescriptor source_format;
    i64 source_total_samples = 0;
    i64 source_in_samples = 0;
    i64 source_out_samples = 0;
    i64 source_duration_samples = 0;
    f64 rate_scalar = 1.0;
    bool preserve_pitch = false;

    bool has_resolved_path() const { return !resolved_path.empty(); }
    Result<void> validate() const;
};

struct AudioRenderSegment {
    AudioTrackId track_id;
    AudioVersionId track_version_id;
    AudioClipId clip_id;
    AudioVersionId clip_version_id;
    std::string clip_name = "Clip";
    i64 timeline_start_samples = 0;
    i64 timeline_end_samples = 0;
    i64 absolute_start_sample = 0;
    i64 absolute_end_sample = 0;
    i64 clip_duration_samples = 0;
    bool locked_to_picture = true;
    AudioRenderReferencePlan reference;
    AudioRenderRequirements requirements;

    Result<void> validate() const;
};

struct AudioTrackRenderPlan {
    AudioTrackId track_id;
    AudioVersionId track_version_id;
    std::string name = "Track";
    AudioTrackRole role = AudioTrackRole::Dialogue;
    i32 order = 0;
    i32 channel_count = 1;
    bool muted = false;
    bool solo = false;
    bool record_enabled = false;
    bool locked = false;
    i64 timeline_start_samples = 0;
    i64 timeline_end_samples = 0;
    std::vector<AudioRenderSegment> segments;

    Result<void> validate(const AudioFormatDescriptor& session_format,
                          const AudioTimeContext& session_time_context) const;
};

struct AudioSessionRenderPlan {
    AudioExportManifest manifest;
    i64 timeline_start_samples = 0;
    i64 timeline_end_samples = 0;
    i64 total_duration_samples = 0;
    size_t resample_segment_count = 0;
    size_t source_to_track_channel_mapping_segment_count = 0;
    size_t track_to_session_channel_mapping_segment_count = 0;
    size_t playback_rate_segment_count = 0;
    size_t length_fit_segment_count = 0;
    size_t pitch_preserved_segment_count = 0;
    bool has_solo_tracks = false;
    std::vector<AudioTrackRenderPlan> tracks;

    Result<void> validate() const;
};

class AudioRenderPlanner {
public:
    Result<AudioSessionRenderPlan> build(const AudioProjectDatabase& database,
                                         const AudioExportRequest& request) const;
    Result<AudioSessionRenderPlan> build_from_manifest(const AudioProjectDatabase& database,
                                                       const AudioExportManifest& manifest) const;
};

} // namespace hola::audio
