#include "hola/audio/audio_render_plan.h"

#include "hola/audio/audio_project_database.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace hola::audio {
namespace {

constexpr std::string_view kDomain = "audio_render_plan";
constexpr f64 kRateEpsilon = 1e-6;

struct MediaSourceVersionKey {
    AudioMediaSourceId id;
    AudioVersionId version_id;

    bool operator==(const MediaSourceVersionKey& other) const {
        return id == other.id && version_id == other.version_id;
    }
};

struct MediaSourceVersionKeyHash {
    size_t operator()(const MediaSourceVersionKey& key) const {
        size_t hash = TypedIdHash<AudioMediaSourceIdTag>{}(key.id);
        hash ^= TypedIdHash<AudioVersionIdTag>{}(key.version_id) + 0x9e3779b9u + (hash << 6u) +
                (hash >> 2u);
        return hash;
    }
};

Status make_error(StatusCode code, std::string message) {
    return Status(code, std::move(message), std::string(kDomain));
}

Result<i64> add_samples(i64 lhs, i64 rhs) {
    const i64 max = std::numeric_limits<i64>::max();
    const i64 min = std::numeric_limits<i64>::min();
    if ((rhs > 0 && lhs > max - rhs) || (rhs < 0 && lhs < min - rhs)) {
        return make_error(StatusCode::ResourceExhausted,
                          "Audio render plan sample arithmetic overflow");
    }
    return lhs + rhs;
}

template <typename Id, typename Hash>
Result<std::unordered_map<Id, AudioVersionId, Hash>>
make_version_map(const std::vector<Id>& ids,
                 const std::vector<AudioVersionId>& versions,
                 std::string_view label) {
    if (ids.size() != versions.size()) {
        return make_error(StatusCode::InvalidArgument,
                          std::string(label) + " ids and versions must have matching sizes");
    }

    std::unordered_map<Id, AudioVersionId, Hash> result;
    result.reserve(ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
        if (ids[i].is_nil() || versions[i].is_nil()) {
            return make_error(StatusCode::InvalidArgument,
                              std::string(label) + " contains a nil identifier");
        }
        if (!result.emplace(ids[i], versions[i]).second) {
            return make_error(StatusCode::AlreadyExists,
                              std::string(label) + " contains duplicates");
        }
    }
    return result;
}

Result<std::unordered_set<MediaSourceVersionKey, MediaSourceVersionKeyHash>>
make_media_source_version_set(const std::vector<AudioMediaSourceId>& ids,
                              const std::vector<AudioVersionId>& versions,
                              std::string_view label) {
    if (ids.size() != versions.size()) {
        return make_error(StatusCode::InvalidArgument,
                          std::string(label) + " ids and versions must have matching sizes");
    }

    std::unordered_set<MediaSourceVersionKey, MediaSourceVersionKeyHash> result;
    result.reserve(ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
        if (ids[i].is_nil() || versions[i].is_nil()) {
            return make_error(StatusCode::InvalidArgument,
                              std::string(label) + " contains a nil identifier");
        }
        if (!result.insert({ids[i], versions[i]}).second) {
            return make_error(StatusCode::AlreadyExists,
                              std::string(label) +
                                  " contains duplicate identifier/version pairs");
        }
    }
    return result;
}

Result<void> validate_manifest(const AudioExportManifest& manifest) {
    if (manifest.database_id.is_nil() || manifest.project_id.is_nil() || manifest.session_id.is_nil() ||
        manifest.session_version_id.is_nil()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render manifest identity is incomplete");
    }
    if (manifest.request.session_id.is_nil() ||
        manifest.request.session_id != manifest.session_id) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render request session does not match the manifest");
    }
    if (!manifest.request.version_id.is_nil() &&
        manifest.request.version_id != manifest.session_version_id) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render request version does not match the manifest");
    }
    if ((!manifest.request.project_version_id.is_nil() || !manifest.project_version_id.is_nil()) &&
        (manifest.request.project_version_id.is_nil() || manifest.project_version_id.is_nil() ||
         manifest.request.project_version_id != manifest.project_version_id)) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render request project version does not match the manifest");
    }
    if (manifest.request.destination_path.empty()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render destination path is required");
    }
    if (manifest.request.id.is_nil()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render export id is required");
    }
    if (manifest.request.policy != AudioTransferPolicy::FormalObjectsOnly) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render manifest must use formal audio objects only");
    }

    HOLA_TRY(validate_audio_format(manifest.session_format));
    HOLA_TRY(validate_audio_time_context(manifest.session_time_context));
    auto tracks_res = make_version_map<AudioTrackId, TypedIdHash<AudioTrackIdTag>>(
        manifest.track_ids,
        manifest.track_version_ids,
        "Audio render manifest track");
    if (!tracks_res.ok()) return tracks_res.error();
    auto clips_res = make_version_map<AudioClipId, TypedIdHash<AudioClipIdTag>>(
        manifest.clip_ids,
        manifest.clip_version_ids,
        "Audio render manifest clip");
    if (!clips_res.ok()) return clips_res.error();
    auto refs_res = make_version_map<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>>(
        manifest.media_reference_ids,
        manifest.media_reference_version_ids,
        "Audio render manifest media reference");
    if (!refs_res.ok()) return refs_res.error();
    auto sources_res = make_media_source_version_set(
        manifest.media_source_ids,
        manifest.media_source_version_ids,
        "Audio render manifest media source");
    if (!sources_res.ok()) return sources_res.error();
    return {};
}

bool is_unit_rate(f64 rate_scalar) {
    return std::abs(rate_scalar - 1.0) <= kRateEpsilon;
}

Result<i64> rendered_length(i64 source_duration_samples, f64 rate_scalar) {
    if (source_duration_samples < 0 || rate_scalar <= 0.0) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render source duration or playback rate is invalid");
    }
    const long double scaled =
        static_cast<long double>(source_duration_samples) / static_cast<long double>(rate_scalar);
    if (scaled > static_cast<long double>(std::numeric_limits<i64>::max())) {
        return make_error(StatusCode::ResourceExhausted,
                          "Audio render scaled clip duration overflow");
    }
    return static_cast<i64>(std::llround(scaled));
}

bool has_text(std::string_view value) {
    return value.find_first_not_of(" \t\r\n") != std::string_view::npos;
}

bool same_format(const AudioFormatDescriptor& lhs, const AudioFormatDescriptor& rhs) {
    return lhs.sample_rate == rhs.sample_rate &&
           lhs.channel_count == rhs.channel_count &&
           lhs.sample_format == rhs.sample_format &&
           lhs.channel_layout == rhs.channel_layout;
}

AudioFormatDescriptor make_track_format(const AudioFormatDescriptor& session_format,
                                        i32 track_channel_count) {
    AudioFormatDescriptor track_format = session_format;
    track_format.channel_count = track_channel_count;
    track_format.channel_layout = infer_channel_layout(track_channel_count);
    return track_format;
}

AudioRenderTransformExplanation make_transform_explanation(const AudioFormatDescriptor& source_format,
                                                           const AudioFormatDescriptor& target_format,
                                                           std::string reason) {
    AudioRenderTransformExplanation explanation;
    explanation.source_format = source_format;
    explanation.target_format = target_format;
    explanation.reason = std::move(reason);
    return explanation;
}

Result<void> validate_transform_requirement(
    bool required,
    const std::optional<AudioRenderTransformExplanation>& explanation,
    std::string_view label) {
    const std::string label_text(label);
    if (!required) {
        if (explanation.has_value()) {
            return make_error(StatusCode::FailedPrecondition,
                              "Audio render " + label_text +
                                  " explanation must be absent when the transform is not required");
        }
        return {};
    }
    if (!explanation.has_value()) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render " + label_text +
                              " explanation is required when the transform is enabled");
    }
    auto validate_res = explanation->validate();
    if (!validate_res.ok()) {
        return validate_res.error().with_context("audio render " + label_text + " explanation");
    }
    return {};
}

Result<void> validate_transform_explanation_context(
    const AudioRenderTransformExplanation& explanation,
    const AudioFormatDescriptor& expected_source_format,
    const AudioFormatDescriptor& expected_target_format,
    std::string_view label) {
    const std::string label_text(label);
    if (!same_format(explanation.source_format, expected_source_format)) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render " + label_text +
                              " explanation source format does not match the segment provenance");
    }
    if (!same_format(explanation.target_format, expected_target_format)) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render " + label_text +
                              " explanation target format does not match the plan provenance");
    }
    return {};
}

AudioRenderRequirements derive_requirements(const AudioFormatDescriptor& session_format,
                                            const AudioTrackVersionSnapshot& track_snapshot,
                                            const AudioClipVersionSnapshot& clip_snapshot,
                                            const AudioMediaSourceVersionSnapshot& source_snapshot,
                                            const AudioMediaReferenceVersionSnapshot& reference_snapshot) {
    AudioRenderRequirements requirements;
    const AudioFormatDescriptor source_format = {source_snapshot.sample_rate,
                                                 source_snapshot.channel_count,
                                                 source_snapshot.sample_format,
                                                 source_snapshot.channel_layout};
    const AudioFormatDescriptor track_format =
        make_track_format(session_format, track_snapshot.channel_count);
    requirements.requires_resample = source_snapshot.sample_rate != session_format.sample_rate;
    requirements.requires_source_to_track_channel_mapping =
        source_snapshot.channel_count != track_snapshot.channel_count;
    requirements.requires_track_to_session_channel_mapping =
        track_snapshot.channel_count != session_format.channel_count;
    if (requirements.requires_resample) {
        requirements.resample_explanation = make_transform_explanation(
            source_format,
            track_format,
            "source sample rate " + std::to_string(source_format.sample_rate) +
                " Hz does not match target track sample rate " +
                std::to_string(track_format.sample_rate) + " Hz");
    }
    if (requirements.requires_source_to_track_channel_mapping) {
        requirements.source_to_track_channel_mapping_explanation = make_transform_explanation(
            source_format,
            track_format,
            "source channel count " + std::to_string(source_format.channel_count) +
                " does not match target track channel count " +
                std::to_string(track_format.channel_count));
    }
    if (requirements.requires_track_to_session_channel_mapping) {
        requirements.track_to_session_channel_mapping_explanation = make_transform_explanation(
            track_format,
            session_format,
            "track channel count " + std::to_string(track_format.channel_count) +
                " does not match session channel count " +
                std::to_string(session_format.channel_count));
    }
    requirements.requires_playback_rate_scaling = !is_unit_rate(reference_snapshot.rate_scalar);
    const auto rendered_len_res =
        rendered_length(reference_snapshot.source_duration_samples, reference_snapshot.rate_scalar);
    if (rendered_len_res.ok()) {
        requirements.requires_length_fit =
            rendered_len_res.value() != clip_snapshot.duration_samples;
    }
    requirements.requires_pitch_preservation =
        requirements.requires_playback_rate_scaling && reference_snapshot.preserve_pitch;
    requirements.use_conformed_media =
        !source_snapshot.conformed_path.empty() &&
        (source_snapshot.origin == AudioMediaOrigin::ConformedFile || requirements.requires_resample);
    return requirements;
}

Result<void> validate_reference_links(AudioSessionId session_id,
                                      AudioTrackId track_id,
                                      AudioClipId clip_id,
                                      const AudioMediaReferenceVersionSnapshot& snapshot) {
    if (AudioSessionId(snapshot.session.object.id) != session_id ||
        AudioTrackId(snapshot.track.object.id) != track_id ||
        AudioClipId(snapshot.clip.object.id) != clip_id) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render media reference links do not match the clip context");
    }
    if (snapshot.media_source.object.id.is_nil()) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render media reference is missing its media source");
    }
    return {};
}

Result<AudioRenderReferencePlan> build_reference_plan(
    AudioMediaReferenceId reference_id,
    AudioVersionId reference_version_id,
    AudioMediaSourceId source_id,
    AudioVersionId source_version_id,
    const AudioMediaSourceVersionSnapshot& source_snapshot,
    const AudioMediaReferenceVersionSnapshot& reference_snapshot,
    const AudioRenderRequirements& requirements) {
    AudioRenderReferencePlan plan;
    plan.media_reference_id = reference_id;
    plan.media_reference_version_id = reference_version_id;
    plan.media_source_id = source_id;
    plan.media_source_version_id = source_version_id;
    plan.project_asset_id = source_snapshot.project_asset_id;
    plan.role = reference_snapshot.role.empty() ? std::string("source") : reference_snapshot.role;
    plan.display_name = source_snapshot.display_name.empty() ? std::string("Audio Media")
                                                             : source_snapshot.display_name;
    plan.source_path = source_snapshot.source_path;
    plan.conformed_path = source_snapshot.conformed_path;
    plan.codec = source_snapshot.codec;
    plan.origin = source_snapshot.origin;
    plan.source_format = {source_snapshot.sample_rate,
                          source_snapshot.channel_count,
                          source_snapshot.sample_format,
                          source_snapshot.channel_layout};
    plan.source_total_samples = source_snapshot.total_samples;
    plan.source_in_samples = reference_snapshot.source_in_samples;
    plan.source_duration_samples = reference_snapshot.source_duration_samples;
    auto out_res = add_samples(plan.source_in_samples, plan.source_duration_samples);
    if (!out_res.ok()) return out_res.error();
    plan.source_out_samples = out_res.value();
    plan.rate_scalar = reference_snapshot.rate_scalar;
    plan.preserve_pitch = reference_snapshot.preserve_pitch;
    if (requirements.use_conformed_media && !plan.conformed_path.empty()) {
        plan.resolved_path = plan.conformed_path;
    } else if (!plan.source_path.empty()) {
        plan.resolved_path = plan.source_path;
    } else {
        plan.resolved_path = plan.conformed_path;
    }
    HOLA_TRY(plan.validate());
    return plan;
}

bool matches(const AudioVersionedObjectLink& link, StableId object_id, AudioVersionId version_id) {
    return link.object.id == object_id && link.version_id == version_id;
}

} // namespace

bool AudioRenderRequirements::requires_signal_processing() const {
    return requires_resample || requires_source_to_track_channel_mapping ||
           requires_track_to_session_channel_mapping || requires_playback_rate_scaling ||
           requires_length_fit || requires_pitch_preservation;
}

Result<void> AudioRenderTransformExplanation::validate() const {
    HOLA_TRY(validate_audio_format(source_format));
    HOLA_TRY(validate_audio_format(target_format));
    if (!has_text(reason)) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render transform explanation reason must not be empty");
    }
    return {};
}

Result<void> AudioRenderRequirements::validate() const {
    if (requires_pitch_preservation && !requires_playback_rate_scaling) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render cannot preserve pitch without rate scaling");
    }
    HOLA_TRY(validate_transform_requirement(requires_resample,
                                            resample_explanation,
                                            "resample"));
    HOLA_TRY(validate_transform_requirement(requires_source_to_track_channel_mapping,
                                            source_to_track_channel_mapping_explanation,
                                            "source-to-track channel mapping"));
    HOLA_TRY(validate_transform_requirement(requires_track_to_session_channel_mapping,
                                            track_to_session_channel_mapping_explanation,
                                            "track-to-session channel mapping"));
    return {};
}

Result<void> AudioRenderReferencePlan::validate() const {
    if (media_reference_id.is_nil() || media_reference_version_id.is_nil() ||
        media_source_id.is_nil() || media_source_version_id.is_nil()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render reference identifiers are incomplete");
    }
    if (role.empty()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render reference role must not be empty");
    }
    HOLA_TRY(validate_audio_format(source_format));
    if (source_total_samples < 0 || source_in_samples < 0 || source_duration_samples <= 0) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render reference sample range is invalid");
    }
    auto expected_out_res = add_samples(source_in_samples, source_duration_samples);
    if (!expected_out_res.ok()) return expected_out_res.error();
    if (source_out_samples != expected_out_res.value()) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render reference out sample does not match the source duration");
    }
    if (source_total_samples > 0 && source_out_samples > source_total_samples) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render reference exceeds the media source range");
    }
    if (rate_scalar <= 0.0 || resolved_path.empty()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render reference playback rate or path is invalid");
    }
    return {};
}

Result<void> AudioRenderSegment::validate() const {
    if (track_id.is_nil() || track_version_id.is_nil() || clip_id.is_nil() || clip_version_id.is_nil()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render segment identifiers are incomplete");
    }
    if (clip_duration_samples <= 0 || timeline_end_samples < timeline_start_samples ||
        absolute_end_sample < absolute_start_sample) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio render segment time range is invalid");
    }
    auto timeline_end_res = add_samples(timeline_start_samples, clip_duration_samples);
    if (!timeline_end_res.ok()) return timeline_end_res.error();
    auto absolute_end_res = add_samples(absolute_start_sample, clip_duration_samples);
    if (!absolute_end_res.ok()) return absolute_end_res.error();
    if (timeline_end_samples != timeline_end_res.value() ||
        absolute_end_sample != absolute_end_res.value()) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render segment duration does not match the clip duration");
    }
    HOLA_TRY(reference.validate());
    HOLA_TRY(requirements.validate());
    return {};
}

Result<void> AudioTrackRenderPlan::validate(const AudioFormatDescriptor& session_format,
                                            const AudioTimeContext& session_time_context) const {
    if (track_id.is_nil() || track_version_id.is_nil() || channel_count <= 0 || order < 0) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio track render plan metadata is invalid");
    }
    HOLA_TRY(validate_audio_format(session_format));
    HOLA_TRY(validate_audio_time_context(session_time_context));
    const AudioFormatDescriptor track_format = make_track_format(session_format, channel_count);
    HOLA_TRY(validate_audio_format(track_format));
    if (segments.empty()) {
        if (timeline_start_samples != timeline_end_samples) {
            return make_error(StatusCode::FailedPrecondition,
                              "Empty audio track render plans must have an empty range");
        }
        return {};
    }

    i64 range_start = segments.front().timeline_start_samples;
    i64 range_end = segments.front().timeline_end_samples;
    i64 previous_start = std::numeric_limits<i64>::min();
    for (const auto& segment : segments) {
        HOLA_TRY(segment.validate());
        if (segment.track_id != track_id || segment.track_version_id != track_version_id) {
            return make_error(StatusCode::FailedPrecondition,
                              "Audio track render plan contains a segment for another track");
        }
        if (segment.requirements.requires_resample) {
            HOLA_TRY(validate_transform_explanation_context(
                segment.requirements.resample_explanation.value(),
                segment.reference.source_format,
                track_format,
                "resample"));
        }
        if (segment.requirements.requires_source_to_track_channel_mapping) {
            HOLA_TRY(validate_transform_explanation_context(
                segment.requirements.source_to_track_channel_mapping_explanation.value(),
                segment.reference.source_format,
                track_format,
                "source-to-track channel mapping"));
        }
        if (segment.requirements.requires_track_to_session_channel_mapping) {
            HOLA_TRY(validate_transform_explanation_context(
                segment.requirements.track_to_session_channel_mapping_explanation.value(),
                track_format,
                session_format,
                "track-to-session channel mapping"));
        }
        if (segment.timeline_start_samples < previous_start) {
            return make_error(StatusCode::FailedPrecondition,
                              "Audio track render segments must be sorted by timeline start");
        }
        previous_start = segment.timeline_start_samples;
        range_start = std::min(range_start, segment.timeline_start_samples);
        range_end = std::max(range_end, segment.timeline_end_samples);
    }
    if (timeline_start_samples != range_start || timeline_end_samples != range_end) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio track render range does not cover its segments");
    }
    return {};
}

Result<void> AudioSessionRenderPlan::validate() const {
    HOLA_TRY(validate_manifest(manifest));
    if (timeline_end_samples < timeline_start_samples || tracks.size() != manifest.track_ids.size()) {
        return make_error(StatusCode::InvalidArgument,
                          "Audio session render plan range or track count is invalid");
    }
    if (total_duration_samples != timeline_end_samples - timeline_start_samples) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio session render duration does not match the range");
    }

    size_t resample = 0;
    size_t source_to_track = 0;
    size_t track_to_session = 0;
    size_t playback_rate = 0;
    size_t length_fit = 0;
    size_t pitch_preserved = 0;
    bool any_solo = false;
    bool has_segment = false;
    i64 range_start = 0;
    i64 range_end = 0;

    for (size_t i = 0; i < tracks.size(); ++i) {
        const auto& track = tracks[i];
        if (track.track_id != manifest.track_ids[i] ||
            track.track_version_id != manifest.track_version_ids[i]) {
            return make_error(StatusCode::FailedPrecondition,
                              "Audio session render track order does not match the manifest");
        }
        HOLA_TRY(track.validate(manifest.session_format, manifest.session_time_context));
        any_solo = any_solo || track.solo;
        if (!track.segments.empty()) {
            if (!has_segment) {
                range_start = track.timeline_start_samples;
                range_end = track.timeline_end_samples;
                has_segment = true;
            } else {
                range_start = std::min(range_start, track.timeline_start_samples);
                range_end = std::max(range_end, track.timeline_end_samples);
            }
        }
        for (const auto& segment : track.segments) {
            resample += segment.requirements.requires_resample ? 1u : 0u;
            source_to_track += segment.requirements.requires_source_to_track_channel_mapping ? 1u : 0u;
            track_to_session += segment.requirements.requires_track_to_session_channel_mapping ? 1u : 0u;
            playback_rate += segment.requirements.requires_playback_rate_scaling ? 1u : 0u;
            length_fit += segment.requirements.requires_length_fit ? 1u : 0u;
            pitch_preserved += segment.requirements.requires_pitch_preservation ? 1u : 0u;
        }
    }

    if (has_segment && (timeline_start_samples != range_start || timeline_end_samples != range_end)) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio session render range does not cover all segments");
    }
    if (resample_segment_count != resample ||
        source_to_track_channel_mapping_segment_count != source_to_track ||
        track_to_session_channel_mapping_segment_count != track_to_session ||
        playback_rate_segment_count != playback_rate ||
        length_fit_segment_count != length_fit ||
        pitch_preserved_segment_count != pitch_preserved ||
        has_solo_tracks != any_solo) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio session render summary fields do not match the plan");
    }
    return {};
}

Result<AudioSessionRenderPlan> AudioRenderPlanner::build(const AudioProjectDatabase& database,
                                                         const AudioExportRequest& request) const {
    auto manifest_res = database.build_export_manifest(request);
    if (!manifest_res.ok()) return manifest_res.error();
    return build_from_manifest(database, manifest_res.value());
}

Result<AudioSessionRenderPlan> AudioRenderPlanner::build_from_manifest(
    const AudioProjectDatabase& database,
    const AudioExportManifest& input_manifest) const {
    auto official_manifest_res = database.validate_formal_export_manifest(input_manifest);
    if (!official_manifest_res.ok()) {
        return official_manifest_res.error();
    }
    const AudioExportManifest manifest = official_manifest_res.value();

    auto clip_map_res = make_version_map<AudioClipId, TypedIdHash<AudioClipIdTag>>(
        manifest.clip_ids,
        manifest.clip_version_ids,
        "Audio render manifest clip");
    if (!clip_map_res.ok()) return clip_map_res.error();
    auto ref_map_res = make_version_map<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>>(
        manifest.media_reference_ids,
        manifest.media_reference_version_ids,
        "Audio render manifest media reference");
    if (!ref_map_res.ok()) return ref_map_res.error();
    auto source_map_res = make_media_source_version_set(
        manifest.media_source_ids,
        manifest.media_source_version_ids,
        "Audio render manifest media source");
    if (!source_map_res.ok()) return source_map_res.error();

    const auto& clip_map = clip_map_res.value();
    const auto& ref_map = ref_map_res.value();
    const auto& source_map = source_map_res.value();

    auto session_snapshot_res =
        database.session_version_snapshot(manifest.session_id, manifest.session_version_id);
    if (!session_snapshot_res.ok()) return session_snapshot_res.error();
    const AudioSessionVersionSnapshot session_snapshot = session_snapshot_res.value();
    if (session_snapshot.tracks.size() != manifest.track_ids.size()) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render manifest track membership does not match the session version");
    }
    for (size_t i = 0; i < session_snapshot.tracks.size(); ++i) {
        if (!matches(session_snapshot.tracks[i], manifest.track_ids[i].raw(), manifest.track_version_ids[i])) {
            return make_error(StatusCode::FailedPrecondition,
                              "Audio render manifest track order does not match the session version");
        }
    }

    AudioSessionRenderPlan plan;
    plan.manifest = manifest;
    plan.tracks.reserve(manifest.track_ids.size());

    std::unordered_set<AudioClipId, TypedIdHash<AudioClipIdTag>> used_clips;
    std::unordered_set<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>> used_refs;
    std::unordered_set<MediaSourceVersionKey, MediaSourceVersionKeyHash> used_sources;
    bool has_segment = false;
    i64 session_start = 0;
    i64 session_end = 0;

    for (size_t ti = 0; ti < manifest.track_ids.size(); ++ti) {
        const AudioTrackId track_id = manifest.track_ids[ti];
        const AudioVersionId track_version_id = manifest.track_version_ids[ti];
        auto track_snapshot_res = database.track_version_snapshot(track_id, track_version_id);
        if (!track_snapshot_res.ok()) return track_snapshot_res.error();
        const AudioTrackVersionSnapshot track_snapshot = track_snapshot_res.value();

        AudioTrackRenderPlan track_plan;
        track_plan.track_id = track_id;
        track_plan.track_version_id = track_version_id;
        track_plan.name = track_snapshot.name;
        track_plan.role = track_snapshot.role;
        track_plan.order = track_snapshot.order;
        track_plan.channel_count = track_snapshot.channel_count;
        track_plan.muted = track_snapshot.muted;
        track_plan.solo = track_snapshot.solo;
        track_plan.record_enabled = track_snapshot.record_enabled;
        track_plan.locked = track_snapshot.locked;

        for (const auto& clip_link : track_snapshot.clips) {
            const AudioClipId clip_id(clip_link.object.id);
            const auto clip_it = clip_map.find(clip_id);
            if (clip_it == clip_map.end() || clip_it->second != clip_link.version_id) {
                return make_error(StatusCode::FailedPrecondition,
                                  "Audio render manifest clip membership does not match the track snapshot");
            }
            auto clip_snapshot_res = database.clip_version_snapshot(clip_id, clip_link.version_id);
            if (!clip_snapshot_res.ok()) return clip_snapshot_res.error();
            const AudioClipVersionSnapshot clip_snapshot = clip_snapshot_res.value();
            if (!clip_snapshot.primary_media_reference.is_valid()) {
                return make_error(StatusCode::FailedPrecondition,
                                  "Audio render clip is missing a primary media reference");
            }

            auto timeline_end_res =
                add_samples(clip_snapshot.timeline_start_samples, clip_snapshot.duration_samples);
            if (!timeline_end_res.ok()) return timeline_end_res.error();
            auto absolute_start_res = add_samples(manifest.session_time_context.session_start_sample,
                                                  clip_snapshot.timeline_start_samples);
            if (!absolute_start_res.ok()) return absolute_start_res.error();
            auto absolute_end_res = add_samples(absolute_start_res.value(), clip_snapshot.duration_samples);
            if (!absolute_end_res.ok()) return absolute_end_res.error();

            bool clip_has_ref = false;
            const AudioMediaReferenceId primary_ref_id(clip_snapshot.primary_media_reference.object.id);
            if (ref_map.find(primary_ref_id) == ref_map.end()) {
                return make_error(StatusCode::FailedPrecondition,
                                  "Audio render manifest is missing a clip primary media reference");
            }

            for (const auto& ref_link : clip_snapshot.media_references) {
                const AudioMediaReferenceId ref_id(ref_link.object.id);
                const auto ref_it = ref_map.find(ref_id);
                if (ref_it == ref_map.end()) {
                    if (manifest.request.include_all_media_references || ref_id == primary_ref_id) {
                        return make_error(StatusCode::FailedPrecondition,
                                          "Audio render manifest is missing a required media reference");
                    }
                    continue;
                }
                if (ref_it->second != ref_link.version_id) {
                    return make_error(StatusCode::FailedPrecondition,
                                      "Audio render manifest media reference version mismatch");
                }

                auto ref_snapshot_res = database.media_reference_version_snapshot(ref_id, ref_it->second);
                if (!ref_snapshot_res.ok()) return ref_snapshot_res.error();
                const AudioMediaReferenceVersionSnapshot ref_snapshot = ref_snapshot_res.value();
                HOLA_TRY(validate_reference_links(manifest.session_id, track_id, clip_id, ref_snapshot));

                const AudioMediaSourceId source_id(ref_snapshot.media_source.object.id);
                const MediaSourceVersionKey source_key{source_id, ref_snapshot.media_source.version_id};
                if (!source_map.contains(source_key)) {
                    return make_error(StatusCode::FailedPrecondition,
                                      "Audio render manifest media source version mismatch");
                }
                auto source_snapshot_res =
                    database.media_source_version_snapshot(source_id, source_key.version_id);
                if (!source_snapshot_res.ok()) return source_snapshot_res.error();
                const AudioMediaSourceVersionSnapshot source_snapshot = source_snapshot_res.value();

                const AudioRenderRequirements requirements =
                    derive_requirements(manifest.session_format,
                                        track_snapshot,
                                        clip_snapshot,
                                        source_snapshot,
                                        ref_snapshot);
                auto reference_plan_res = build_reference_plan(ref_id,
                                                               ref_it->second,
                                                               source_id,
                                                               source_key.version_id,
                                                               source_snapshot,
                                                               ref_snapshot,
                                                               requirements);
                if (!reference_plan_res.ok()) return reference_plan_res.error();

                AudioRenderSegment segment;
                segment.track_id = track_id;
                segment.track_version_id = track_version_id;
                segment.clip_id = clip_id;
                segment.clip_version_id = clip_link.version_id;
                segment.clip_name = clip_snapshot.name;
                segment.timeline_start_samples = clip_snapshot.timeline_start_samples;
                segment.timeline_end_samples = timeline_end_res.value();
                segment.absolute_start_sample = absolute_start_res.value();
                segment.absolute_end_sample = absolute_end_res.value();
                segment.clip_duration_samples = clip_snapshot.duration_samples;
                segment.locked_to_picture = clip_snapshot.locked_to_picture;
                segment.reference = std::move(reference_plan_res).value();
                segment.requirements = requirements;
                HOLA_TRY(segment.validate());

                plan.resample_segment_count += requirements.requires_resample ? 1u : 0u;
                plan.source_to_track_channel_mapping_segment_count +=
                    requirements.requires_source_to_track_channel_mapping ? 1u : 0u;
                plan.track_to_session_channel_mapping_segment_count +=
                    requirements.requires_track_to_session_channel_mapping ? 1u : 0u;
                plan.playback_rate_segment_count += requirements.requires_playback_rate_scaling ? 1u : 0u;
                plan.length_fit_segment_count += requirements.requires_length_fit ? 1u : 0u;
                plan.pitch_preserved_segment_count += requirements.requires_pitch_preservation ? 1u : 0u;

                used_refs.insert(ref_id);
                used_sources.insert(source_key);
                used_clips.insert(clip_id);
                clip_has_ref = true;
                track_plan.segments.push_back(std::move(segment));
            }

            if (!clip_has_ref) {
                return make_error(StatusCode::FailedPrecondition,
                                  "Audio render clip has no media references selected by the manifest");
            }
        }

        std::sort(track_plan.segments.begin(), track_plan.segments.end(), [](const AudioRenderSegment& a,
                                                                             const AudioRenderSegment& b) {
            if (a.timeline_start_samples != b.timeline_start_samples) {
                return a.timeline_start_samples < b.timeline_start_samples;
            }
            if (a.clip_id != b.clip_id) {
                return a.clip_id < b.clip_id;
            }
            return a.reference.media_reference_id < b.reference.media_reference_id;
        });

        if (!track_plan.segments.empty()) {
            track_plan.timeline_start_samples = track_plan.segments.front().timeline_start_samples;
            track_plan.timeline_end_samples = track_plan.segments.front().timeline_end_samples;
            for (const auto& segment : track_plan.segments) {
                track_plan.timeline_start_samples =
                    std::min(track_plan.timeline_start_samples, segment.timeline_start_samples);
                track_plan.timeline_end_samples =
                    std::max(track_plan.timeline_end_samples, segment.timeline_end_samples);
            }
            if (!has_segment) {
                session_start = track_plan.timeline_start_samples;
                session_end = track_plan.timeline_end_samples;
                has_segment = true;
            } else {
                session_start = std::min(session_start, track_plan.timeline_start_samples);
                session_end = std::max(session_end, track_plan.timeline_end_samples);
            }
        }

        HOLA_TRY(track_plan.validate(manifest.session_format, manifest.session_time_context));
        plan.has_solo_tracks = plan.has_solo_tracks || track_plan.solo;
        plan.tracks.push_back(std::move(track_plan));
    }

    if (used_clips.size() != manifest.clip_ids.size() ||
        used_refs.size() != manifest.media_reference_ids.size() ||
        used_sources.size() != manifest.media_source_ids.size()) {
        return make_error(StatusCode::FailedPrecondition,
                          "Audio render manifest membership does not match the planned output");
    }

    if (has_segment) {
        plan.timeline_start_samples = session_start;
        plan.timeline_end_samples = session_end;
        plan.total_duration_samples = session_end - session_start;
    }

    HOLA_TRY(plan.validate());
    return plan;
}

} // namespace hola::audio
