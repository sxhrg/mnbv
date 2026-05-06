#include "hola/audio/audio_session_renderer.h"
#include "hola/audio/audio_project_database.h"

#include "hola/dsp/audio_buffer.h"
#include "hola/dsp/wav_io.h"

#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

using namespace hola;
using namespace hola::audio;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

AudioFormatDescriptor make_format(i32 sample_rate,
                                  i32 channel_count,
                                  SampleFormat sample_format = SampleFormat::F32P) {
    AudioFormatDescriptor format;
    format.sample_rate = sample_rate;
    format.channel_count = channel_count;
    format.sample_format = sample_format;
    format.channel_layout = infer_channel_layout(channel_count);
    return format;
}

bool same_format(const AudioFormatDescriptor& lhs, const AudioFormatDescriptor& rhs) {
    return lhs.sample_rate == rhs.sample_rate &&
           lhs.channel_count == rhs.channel_count &&
           lhs.sample_format == rhs.sample_format &&
           lhs.channel_layout == rhs.channel_layout;
}

void require_format(const AudioFormatDescriptor& actual,
                    const AudioFormatDescriptor& expected,
                    const std::string& message) {
    require(same_format(actual, expected), message);
}

AudioTimelineBinding make_binding(AudioTimelineObjectKind kind) {
    AudioTimelineBinding binding;
    binding.timeline_kind = kind;
    binding.timeline_object_id = StableId::generate();
    return binding;
}

void promote_to_delivery_ready(AudioProjectDatabase& database,
                               const AudioObjectHandle& subject,
                               const std::string& label) {
    require_ok(database.update_subject_head_status(
                   subject,
                   AudioApprovalState::InReview,
                   AudioDeliveryState::Working),
               label + " review promotion failed");
    require_ok(database.update_subject_head_status(
                   subject,
                   AudioApprovalState::Approved,
                   AudioDeliveryState::ReadyForDelivery),
               label + " delivery promotion failed");
}

void write_source_wav(const fs::path& path,
                      i32 sample_rate,
                      i32 channel_count,
                      i32 sample_count) {
    auto buffer = dsp::AudioBuffer::create(channel_count, sample_count, sample_rate);
    require(buffer != nullptr, "failed to allocate source WAV buffer");

    for (i32 channel = 0; channel < channel_count; ++channel) {
        const f32 base_frequency = 220.0f + static_cast<f32>(channel * 55.0f);
        for (i32 frame = 0; frame < sample_count; ++frame) {
            const f32 phase = static_cast<f32>(2.0 * 3.14159265358979323846 *
                                               base_frequency *
                                               static_cast<f64>(frame) /
                                               static_cast<f64>(sample_rate));
            buffer->set_sample(channel, frame, std::sin(phase) * 0.2f);
        }
    }

    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    require(!ec, "failed to create source WAV directory");
    require_ok(dsp::wav_save_float(*buffer, path.string()), "failed to write source WAV");
}

void assert_transform_provenance(const AudioSessionRenderPlan& plan,
                                 const AudioTrackRenderPlan& track_plan,
                                 const AudioRenderSegment& segment,
                                 const AudioFormatDescriptor& expected_source_format,
                                 const AudioFormatDescriptor& expected_track_format,
                                 const AudioFormatDescriptor& expected_session_format) {
    require(track_plan.channel_count == expected_track_format.channel_count,
            "track plan should preserve target track channel count");
    require_format(plan.manifest.session_format,
                   expected_session_format,
                   "plan should preserve target session format");
    require_format(segment.reference.source_format,
                   expected_source_format,
                   "segment should preserve source format provenance");

    require(segment.requirements.resample_explanation.has_value(),
            "segment should preserve a resample explanation");
    require_format(segment.requirements.resample_explanation->source_format,
                   expected_source_format,
                   "resample explanation should preserve source format");
    require_format(segment.requirements.resample_explanation->target_format,
                   expected_track_format,
                   "resample explanation should preserve target track format");
    require(segment.requirements.resample_explanation->reason ==
                "source sample rate 44100 Hz does not match target track sample rate 48000 Hz",
            "resample explanation reason mismatch");

    require(!segment.requirements.source_to_track_channel_mapping_explanation.has_value(),
            "segment should not preserve a source-to-track explanation when mapping is unnecessary");

    require(segment.requirements.track_to_session_channel_mapping_explanation.has_value(),
            "segment should preserve a track-to-session explanation");
    require_format(segment.requirements.track_to_session_channel_mapping_explanation->source_format,
                   expected_track_format,
                   "track-to-session explanation should preserve track format");
    require_format(segment.requirements.track_to_session_channel_mapping_explanation->target_format,
                   expected_session_format,
                   "track-to-session explanation should preserve session format");
    require(segment.requirements.track_to_session_channel_mapping_explanation->reason ==
                "track channel count 1 does not match session channel count 2",
            "track-to-session explanation reason mismatch");

    require_format(segment.requirements.resample_explanation->target_format,
                   segment.requirements.track_to_session_channel_mapping_explanation->source_format,
                   "segment should keep track-format provenance consistent across transforms");
}

AudioExportManifest make_manual_manifest(const fs::path& export_path,
                                         AudioSessionId session_id,
                                         AudioVersionId session_version_id,
                                         AudioTrackId track_id,
                                         AudioVersionId track_version_id,
                                         AudioClipId clip_id,
                                         AudioVersionId clip_version_id,
                                         AudioMediaReferenceId reference_id,
                                         AudioVersionId reference_version_id,
                                         AudioMediaSourceId source_id,
                                         AudioVersionId source_version_id) {
    AudioExportManifest manifest;
    manifest.request.id = AudioExportId::generate();
    manifest.request.session_id = session_id;
    manifest.request.version_id = session_version_id;
    manifest.request.destination_path = export_path.string();
    manifest.request.container = "wav";
    manifest.request.include_all_media_references = true;
    manifest.database_id = AudioDatabaseId::generate();
    manifest.project_id = ProjectId::generate();
    manifest.project_name = "Audio Session Renderer Smoke";
    manifest.session_id = session_id;
    manifest.session_version_id = session_version_id;
    manifest.session_format = make_format(48000, 2);
    manifest.session_time_context.sample_rate = manifest.session_format.sample_rate;
    manifest.session_time_context.frame_rate = Rational(24, 1);
    manifest.session_time_context.session_start_sample = 0;
    manifest.track_ids = {track_id};
    manifest.track_version_ids = {track_version_id};
    manifest.clip_ids = {clip_id};
    manifest.clip_version_ids = {clip_version_id};
    manifest.media_reference_ids = {reference_id};
    manifest.media_reference_version_ids = {reference_version_id};
    manifest.media_source_ids = {source_id};
    manifest.media_source_version_ids = {source_version_id};
    return manifest;
}

void assert_audio_session_renderer_normalizes_manual_plan_summary() {
    const fs::path root = fs::temp_directory_path() / "hola_audio_session_renderer_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "media", ec);
    require(!ec, "failed to create smoke root");

    const fs::path source_path = root / "media" / "source.wav";
    write_source_wav(source_path, 44100, 1, 60000);

    const AudioSessionId session_id = AudioSessionId::generate();
    const AudioVersionId session_version_id = AudioVersionId::generate();
    const AudioTrackId track_id = AudioTrackId::generate();
    const AudioVersionId track_version_id = AudioVersionId::generate();
    const AudioClipId clip_id = AudioClipId::generate();
    const AudioVersionId clip_version_id = AudioVersionId::generate();
    const AudioMediaReferenceId reference_id = AudioMediaReferenceId::generate();
    const AudioVersionId reference_version_id = AudioVersionId::generate();
    const AudioMediaSourceId source_id = AudioMediaSourceId::generate();
    const AudioVersionId source_version_id = AudioVersionId::generate();

    AudioSessionRenderPlan plan;
    plan.manifest = make_manual_manifest(root / "exports" / "mix.wav",
                                         session_id,
                                         session_version_id,
                                         track_id,
                                         track_version_id,
                                         clip_id,
                                         clip_version_id,
                                         reference_id,
                                         reference_version_id,
                                         source_id,
                                         source_version_id);
    plan.timeline_start_samples = 0;
    plan.timeline_end_samples = 48000;
    plan.total_duration_samples = 48000;

    AudioTrackRenderPlan track;
    track.track_id = track_id;
    track.track_version_id = track_version_id;
    track.name = "Dialogue";
    track.role = AudioTrackRole::Dialogue;
    track.order = 0;
    track.channel_count = 1;
    track.timeline_start_samples = 0;
    track.timeline_end_samples = 48000;

    AudioRenderSegment segment;
    segment.track_id = track_id;
    segment.track_version_id = track_version_id;
    segment.clip_id = clip_id;
    segment.clip_version_id = clip_version_id;
    segment.clip_name = "Lead";
    segment.timeline_start_samples = 0;
    segment.timeline_end_samples = 48000;
    segment.absolute_start_sample = 0;
    segment.absolute_end_sample = 48000;
    segment.clip_duration_samples = 48000;
    segment.locked_to_picture = true;

    segment.reference.media_reference_id = reference_id;
    segment.reference.media_reference_version_id = reference_version_id;
    segment.reference.media_source_id = source_id;
    segment.reference.media_source_version_id = source_version_id;
    segment.reference.project_asset_id = StableId::generate();
    segment.reference.role = "source";
    segment.reference.display_name = "Lead Source";
    segment.reference.source_path = source_path.string();
    segment.reference.resolved_path = source_path.string();
    segment.reference.codec = "pcm_f32le";
    segment.reference.origin = AudioMediaOrigin::ImportedFile;
    segment.reference.source_format = make_format(44100, 1);
    segment.reference.source_total_samples = 60000;
    segment.reference.source_in_samples = 1000;
    segment.reference.source_duration_samples = 22050;
    segment.reference.source_out_samples =
        segment.reference.source_in_samples + segment.reference.source_duration_samples;
    segment.reference.rate_scalar = 0.5;
    segment.reference.preserve_pitch = true;

    segment.requirements.requires_resample = true;
    segment.requirements.requires_source_to_track_channel_mapping = false;
    segment.requirements.requires_track_to_session_channel_mapping = true;
    segment.requirements.requires_playback_rate_scaling = true;
    segment.requirements.requires_length_fit = true;
    segment.requirements.requires_pitch_preservation = true;
    segment.requirements.use_conformed_media = false;
    segment.requirements.resample_explanation = AudioRenderTransformExplanation{
        segment.reference.source_format,
        make_format(48000, 1),
        "source sample rate 44100 Hz does not match target track sample rate 48000 Hz"};
    segment.requirements.track_to_session_channel_mapping_explanation =
        AudioRenderTransformExplanation{
            make_format(48000, 1),
            plan.manifest.session_format,
            "track channel count 1 does not match session channel count 2"};

    track.segments.push_back(segment);
    plan.tracks.push_back(track);

    require(!plan.validate().ok(),
            "manual plan should fail validation before renderer canonicalization");

    AudioSessionRenderer renderer;
    const AudioSessionMixdown mixdown =
        require_ok(renderer.render_plan(plan), "manual render plan execution failed");

    require_ok(mixdown.validate(), "rendered mixdown validation failed");
    require(mixdown.rendered_track_count == 1, "rendered track count mismatch");
    require(mixdown.rendered_segment_count == 1, "rendered segment count mismatch");
    require(mixdown.mix_buffer != nullptr, "rendered mix should include a buffer");
    require(!mixdown.has_formal_export_provenance,
            "manual render plan should not receive formal export provenance");
    require(mixdown.plan.resample_segment_count == 1, "resample summary mismatch");
    require(mixdown.plan.source_to_track_channel_mapping_segment_count == 0,
            "source-to-track summary mismatch");
    require(mixdown.plan.track_to_session_channel_mapping_segment_count == 1,
            "track-to-session summary mismatch");
    require(mixdown.plan.playback_rate_segment_count == 1, "playback-rate summary mismatch");
    require(mixdown.plan.length_fit_segment_count == 1, "length-fit summary mismatch");
    require(mixdown.plan.pitch_preserved_segment_count == 1,
            "pitch-preserved summary mismatch");
    require(!mixdown.plan.has_solo_tracks, "solo summary mismatch");
    require(mixdown.mix_buffer->sample_rate() == 48000, "mix sample rate mismatch");
    require(mixdown.mix_buffer->channels() == 2, "mix channel count mismatch");
    require(mixdown.mix_buffer->sample_count() == 48000, "mix sample count mismatch");
    require(mixdown.loudness.true_peak_dbtp > -70.0, "loudness result should update");

    auto export_res = renderer.export_mix(mixdown);
    require(!export_res.ok(), "manual render plan export should be rejected");
    require(export_res.error().code() == StatusCode::FailedPrecondition,
            "manual render plan export should fail with failed-precondition");
    require(export_res.error().message().find("non-formal export objects cannot be written to disk") !=
                std::string::npos,
            "manual render plan export should report the formal-export contract");
    require(!fs::exists(root / "exports" / "mix.wav"),
            "manual render plan export should not create an output file");

    fs::remove_all(root, ec);
}

void assert_audio_session_renderer_requires_registered_formal_manifest() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_session_renderer_manifest_registry_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "media", ec);
    fs::create_directories(root / "cache", ec);
    require(!ec, "failed to create registered manifest smoke root");

    const fs::path primary_source_path = root / "media" / "lead_take_44k.wav";
    const fs::path primary_conformed_path = root / "cache" / "lead_take_48k.wav";
    const fs::path secondary_source_path = root / "media" / "lead_take_alt_44k.wav";
    const fs::path secondary_conformed_path = root / "cache" / "lead_take_alt_48k.wav";
    write_source_wav(primary_source_path, 44100, 1, 120000);
    write_source_wav(primary_conformed_path, 48000, 1, 131072);
    write_source_wav(secondary_source_path, 44100, 1, 120000);
    write_source_wav(secondary_conformed_path, 48000, 1, 131072);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Renderer Registry";
    require_ok(database.initialize_project(project_info), "registered project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "mix-owner";
    session_info.settings.name = "Registry Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 96000;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "registered session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "VO";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 1;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "registered track creation failed");

    AudioMediaImportSpec media_info;
    media_info.project_asset_id = StableId::generate();
    media_info.display_name = "lead_take.wav";
    media_info.source_path = primary_source_path.string();
    media_info.conformed_path = primary_conformed_path.string();
    media_info.sample_rate = 44100;
    media_info.channel_count = 1;
    media_info.sample_format = SampleFormat::F32P;
    media_info.channel_layout = AudioChannelLayout::Mono;
    media_info.total_samples = 120000;
    media_info.codec = "pcm_f32le";
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_info), "registered media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Registered Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 24000;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 1200;
    clip_info.rate_scalar = 0.5;
    clip_info.preserve_pitch = true;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "registered clip creation failed");

    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "registered clip lookup failed");
    require(!clip->primary_media_reference_id.is_nil(),
            "registered clip primary media reference missing");
    const AudioMediaReferenceId primary_reference_id = clip->primary_media_reference_id;

    AudioMediaImportSpec secondary_media_info = media_info;
    secondary_media_info.project_asset_id = StableId::generate();
    secondary_media_info.display_name = "lead_take_alt.wav";
    secondary_media_info.source_path = secondary_source_path.string();
    secondary_media_info.conformed_path = secondary_conformed_path.string();
    const AudioMediaSourceId secondary_source_id =
        require_ok(database.import_media(secondary_media_info), "secondary media import failed");

    AudioMediaReferenceCreateInfo secondary_reference_info;
    secondary_reference_info.session_id = session_id;
    secondary_reference_info.track_id = track_id;
    secondary_reference_info.clip_id = clip_id;
    secondary_reference_info.media_source_id = secondary_source_id;
    secondary_reference_info.timeline_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    secondary_reference_info.role = "alt_source";
    secondary_reference_info.source_in_samples = 2400;
    secondary_reference_info.source_duration_samples = clip_info.duration_samples;
    secondary_reference_info.rate_scalar = 0.5;
    secondary_reference_info.preserve_pitch = true;
    const AudioMediaReferenceId secondary_reference_id =
        require_ok(database.create_media_reference(secondary_reference_info),
                   "secondary media reference creation failed");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "registered session");
    AudioExportRequest blocked_request;
    blocked_request.session_id = session_id;
    blocked_request.version_id =
        require_ok(database.session_ref(session_id), "partially promoted session ref failed").version_id;
    blocked_request.destination_path = (root / "exports" / "blocked_mix.wav").string();
    blocked_request.container = "wav";
    auto blocked_manifest_res = database.build_export_manifest(blocked_request);
    require(!blocked_manifest_res.ok(),
            "draft track, clip, media source, or media reference should block formal export");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "registered track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "registered clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "registered media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, secondary_source_id.raw()},
                              "registered secondary media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference,
                               primary_reference_id.raw()},
                              "registered media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference,
                               secondary_reference_id.raw()},
                              "registered secondary media reference");

    const AudioVersionId deliverable_session_version =
        require_ok(database.session_ref(session_id), "registered session ref failed").version_id;

    AudioExportRequest primary_request;
    primary_request.session_id = session_id;
    primary_request.version_id = deliverable_session_version;
    primary_request.destination_path = (root / "exports" / "registered_mix.wav").string();
    primary_request.container = "wav";

    AudioExportRequest all_media_request = primary_request;
    all_media_request.include_all_media_references = true;
    all_media_request.destination_path = (root / "exports" / "registered_mix_all_media.wav").string();

    const AudioFormatDescriptor expected_source_format = make_format(44100, 1);
    const AudioFormatDescriptor expected_track_format = make_format(48000, 1);
    const AudioFormatDescriptor expected_session_format = make_format(48000, 2);

    const auto require_manifest_selection = [&](const AudioExportManifest& manifest,
                                                bool include_all_media_references,
                                                const std::string& label) {
        require(manifest.database_id == database.database_id(),
                label + " database id mismatch");
        require(manifest.request.version_id == deliverable_session_version,
                label + " session version mismatch");
        require(manifest.request.include_all_media_references == include_all_media_references,
                label + " include-all flag mismatch");
        require(manifest.track_ids.size() == 1, label + " track count mismatch");
        require(manifest.clip_ids.size() == 1, label + " clip count mismatch");

        const size_t expected_segment_count = include_all_media_references ? 2u : 1u;
        require(manifest.media_reference_ids.size() == expected_segment_count,
                label + " media reference count mismatch");
        require(manifest.media_source_ids.size() == expected_segment_count,
                label + " media source count mismatch");

        if (!include_all_media_references) {
            require(manifest.media_reference_ids.front() == primary_reference_id,
                    label + " primary media reference mismatch");
            require(manifest.media_source_ids.front() == source_id,
                    label + " primary media source mismatch");
            return;
        }

        bool has_primary_reference = false;
        bool has_secondary_reference = false;
        for (const auto reference_id : manifest.media_reference_ids) {
            has_primary_reference = has_primary_reference || reference_id == primary_reference_id;
            has_secondary_reference = has_secondary_reference || reference_id == secondary_reference_id;
        }
        require(has_primary_reference, label + " should include the primary media reference");
        require(has_secondary_reference, label + " should include the secondary media reference");

        bool has_primary_source = false;
        bool has_secondary_source = false;
        for (const auto media_source_id : manifest.media_source_ids) {
            has_primary_source = has_primary_source || media_source_id == source_id;
            has_secondary_source = has_secondary_source || media_source_id == secondary_source_id;
        }
        require(has_primary_source, label + " should include the primary media source");
        require(has_secondary_source, label + " should include the secondary media source");
    };

    const auto require_segment_selection =
        [&](const AudioRenderSegment& segment,
            const AudioTrackRenderPlan& track_plan,
            const AudioSessionRenderPlan& plan,
            AudioMediaReferenceId expected_reference_id,
            AudioMediaSourceId expected_source_id,
            i64 expected_source_in_samples,
            const std::string& label) {
            require(segment.clip_id == clip_id, label + " clip id mismatch");
            require(segment.timeline_start_samples == 24000, label + " timeline start mismatch");
            require(segment.timeline_end_samples == 72000, label + " timeline end mismatch");
            require(segment.absolute_start_sample == 120000, label + " absolute start mismatch");
            require(segment.absolute_end_sample == 168000, label + " absolute end mismatch");
            require(segment.clip_duration_samples == 48000, label + " duration mismatch");
            require(segment.locked_to_picture, label + " should be locked to picture");
            require(segment.reference.media_reference_id == expected_reference_id,
                    label + " media reference mismatch");
            require(segment.reference.media_source_id == expected_source_id,
                    label + " media source mismatch");
            require(segment.reference.source_in_samples == expected_source_in_samples,
                    label + " source-in mismatch");
            require(segment.reference.source_out_samples == expected_source_in_samples + 48000,
                    label + " source-out mismatch");
            require(segment.reference.source_duration_samples == 48000,
                    label + " source duration mismatch");
            require(segment.reference.source_total_samples == 120000,
                    label + " source total mismatch");
            require(segment.reference.resolved_path == segment.reference.conformed_path,
                    label + " should prefer conformed media");
            require(std::abs(segment.reference.rate_scalar - 0.5) < 1e-9,
                    label + " playback rate mismatch");
            require(segment.reference.preserve_pitch, label + " should preserve pitch");
            require(segment.requirements.requires_signal_processing(),
                    label + " should require signal processing");
            require(segment.requirements.requires_resample, label + " should require resampling");
            require(!segment.requirements.requires_source_to_track_channel_mapping,
                    label + " should not require source-to-track mapping");
            require(segment.requirements.requires_track_to_session_channel_mapping,
                    label + " should require track-to-session mapping");
            require(segment.requirements.requires_playback_rate_scaling,
                    label + " should require playback-rate scaling");
            require(segment.requirements.requires_length_fit, label + " should require length fit");
            require(segment.requirements.requires_pitch_preservation,
                    label + " should require pitch preservation");
            require(segment.requirements.use_conformed_media,
                    label + " should select conformed media");
            assert_transform_provenance(plan,
                                        track_plan,
                                        segment,
                                        expected_source_format,
                                        expected_track_format,
                                        expected_session_format);
        };

    const auto require_plan_selection = [&](const AudioSessionRenderPlan& plan,
                                            bool include_all_media_references,
                                            const std::string& label) {
        require_ok(plan.validate(), label + " validation failed");
        require_manifest_selection(plan.manifest, include_all_media_references, label + " manifest");
        require(plan.tracks.size() == 1, label + " should contain one track");
        require(plan.timeline_start_samples == 24000, label + " timeline start mismatch");
        require(plan.timeline_end_samples == 72000, label + " timeline end mismatch");
        require(plan.total_duration_samples == 48000, label + " duration mismatch");
        const size_t expected_segment_count = include_all_media_references ? 2u : 1u;
        require(plan.resample_segment_count == expected_segment_count,
                label + " resample count mismatch");
        require(plan.source_to_track_channel_mapping_segment_count == 0,
                label + " source-to-track mapping count mismatch");
        require(plan.track_to_session_channel_mapping_segment_count == expected_segment_count,
                label + " track-to-session mapping count mismatch");
        require(plan.playback_rate_segment_count == expected_segment_count,
                label + " playback-rate count mismatch");
        require(plan.length_fit_segment_count == expected_segment_count,
                label + " length-fit count mismatch");
        require(plan.pitch_preserved_segment_count == expected_segment_count,
                label + " pitch-preserved count mismatch");
        require(!plan.has_solo_tracks, label + " solo summary should remain false");

        const AudioTrackRenderPlan& track_plan = plan.tracks.front();
        require(track_plan.track_id == track_id, label + " track id mismatch");
        require(track_plan.channel_count == 1, label + " track channel count mismatch");
        require(track_plan.segments.size() == expected_segment_count,
                label + " segment count mismatch");
        require(track_plan.timeline_start_samples == 24000,
                label + " track timeline start mismatch");
        require(track_plan.timeline_end_samples == 72000,
                label + " track timeline end mismatch");

        if (!include_all_media_references) {
            require_segment_selection(track_plan.segments.front(),
                                      track_plan,
                                      plan,
                                      primary_reference_id,
                                      source_id,
                                      1200,
                                      label + " primary segment");
            return;
        }

        const AudioMediaReferenceId first_reference_id =
            primary_reference_id < secondary_reference_id ? primary_reference_id
                                                          : secondary_reference_id;
        const AudioMediaReferenceId second_reference_id =
            primary_reference_id < secondary_reference_id ? secondary_reference_id
                                                          : primary_reference_id;
        const AudioMediaSourceId first_source_id =
            first_reference_id == primary_reference_id ? source_id : secondary_source_id;
        const AudioMediaSourceId second_source_id =
            second_reference_id == primary_reference_id ? source_id : secondary_source_id;
        const i64 first_source_in_samples =
            first_reference_id == primary_reference_id ? 1200 : 2400;
        const i64 second_source_in_samples =
            second_reference_id == primary_reference_id ? 1200 : 2400;

        require_segment_selection(track_plan.segments[0],
                                  track_plan,
                                  plan,
                                  first_reference_id,
                                  first_source_id,
                                  first_source_in_samples,
                                  label + " first segment");
        require_segment_selection(track_plan.segments[1],
                                  track_plan,
                                  plan,
                                  second_reference_id,
                                  second_source_id,
                                  second_source_in_samples,
                                  label + " second segment");
    };

    const auto require_mixdown_selection = [&](const AudioSessionMixdown& mixdown,
                                               bool include_all_media_references,
                                               const std::string& label) {
        require_ok(mixdown.validate(), label + " validation failed");
        require_plan_selection(mixdown.plan, include_all_media_references, label + " plan");
        require(mixdown.has_formal_export_provenance,
                label + " should carry formal export provenance");
        require(mixdown.rendered_track_count == 1, label + " rendered track count mismatch");
        require(mixdown.rendered_segment_count == (include_all_media_references ? 2u : 1u),
                label + " rendered segment count mismatch");
        require(mixdown.mix_buffer != nullptr, label + " mix buffer should be present");
        require(mixdown.mix_buffer->sample_rate() == 48000, label + " mix sample rate mismatch");
        require(mixdown.mix_buffer->channels() == 2, label + " mix channel count mismatch");
        require(mixdown.mix_buffer->sample_count() == 48000,
                label + " mix sample count mismatch");
    };

    const AudioExportManifest primary_manifest =
        require_ok(database.build_export_manifest(primary_request), "primary export manifest build failed");
    require_manifest_selection(primary_manifest, false, "primary manifest");

    const AudioExportManifest all_media_manifest =
        require_ok(database.build_export_manifest(all_media_request),
                   "all-media export manifest build failed");
    require_manifest_selection(all_media_manifest, true, "all-media manifest");
    require(all_media_manifest.request.destination_path != primary_manifest.request.destination_path,
            "formal export requests should keep distinct destinations");
    require(all_media_manifest.request.id != primary_manifest.request.id,
            "formal export requests should register distinct export ids");

    AudioSessionRenderer renderer;
    const auto require_exported_mix_file = [&](const AudioSessionMixdown& mixdown,
                                               const std::string& label) {
        require_ok(renderer.export_mix(database, mixdown), label + " export failed");

        const fs::path export_path(mixdown.plan.manifest.request.destination_path);
        require(fs::exists(export_path), label + " exported WAV is missing");

        const dsp::WavInfo info =
            require_ok(dsp::wav_probe(export_path.string()), label + " exported WAV probe failed");
        require(info.sample_rate == mixdown.plan.manifest.session_format.sample_rate,
                label + " exported WAV sample rate mismatch");
        require(info.channels == mixdown.plan.manifest.session_format.channel_count,
                label + " exported WAV channel count mismatch");
        require(info.total_samples == mixdown.plan.total_duration_samples,
                label + " exported WAV sample count mismatch");
    };

    const AudioSessionMixdown primary_render =
        require_ok(renderer.render(database, primary_request), "primary formal render failed");
    require_mixdown_selection(primary_render, false, "primary formal render");
    require_exported_mix_file(primary_render, "primary formal render");

    AudioSessionMixdown tampered_primary_render = primary_render;
    tampered_primary_render.plan.manifest.request.destination_path =
        (root / "exports" / "tampered_registered_mix.wav").string();
    auto tampered_export_res = renderer.export_mix(database, tampered_primary_render);
    require(!tampered_export_res.ok(),
            "tampered formal mixdown should be rejected during export");
    require(tampered_export_res.error().code() == StatusCode::FailedPrecondition,
            "tampered formal mixdown export should fail with failed-precondition");
    require(tampered_export_res.error().message().find("formal manifest") != std::string::npos,
            "tampered formal mixdown export should mention manifest validation");
    require(!fs::exists(root / "exports" / "tampered_registered_mix.wav"),
            "tampered formal mixdown export should not create an output file");

    const AudioSessionMixdown primary_manifest_render =
        require_ok(renderer.render_from_manifest(database, primary_manifest),
                   "primary manifest render failed");
    require_mixdown_selection(primary_manifest_render, false, "primary manifest render");
    require_exported_mix_file(primary_manifest_render, "primary manifest render");

    const AudioSessionMixdown all_media_render =
        require_ok(renderer.render(database, all_media_request), "all-media formal render failed");
    require_mixdown_selection(all_media_render, true, "all-media formal render");
    require_exported_mix_file(all_media_render, "all-media formal render");

    const AudioSessionMixdown all_media_manifest_render =
        require_ok(renderer.render_from_manifest(database, all_media_manifest),
                   "all-media manifest render failed");
    require_mixdown_selection(all_media_manifest_render, true, "all-media manifest render");
    require_exported_mix_file(all_media_manifest_render, "all-media manifest render");

    AudioExportManifest forged_manifest = primary_manifest;
    forged_manifest.request.destination_path = (root / "exports" / "forged_mix.wav").string();
    auto forged_render = renderer.render_from_manifest(database, forged_manifest);
    require(!forged_render.ok(),
            "forged external manifest should be rejected by the renderer");

    const fs::path late_source_path = root / "media" / "fx_hit.wav";
    write_source_wav(late_source_path, 48000, 2, 24000);

    AudioTrackCreateInfo late_track_info;
    late_track_info.session_id = session_id;
    late_track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    late_track_info.name = "FX Late";
    late_track_info.role = AudioTrackRole::Effects;
    late_track_info.channel_count = 2;
    const AudioTrackId late_track_id =
        require_ok(database.create_track(late_track_info), "late track creation failed");

    AudioMediaImportSpec late_media = media_info;
    late_media.project_asset_id = StableId::generate();
    late_media.display_name = "fx_hit.wav";
    late_media.source_path = late_source_path.string();
    late_media.conformed_path.clear();
    late_media.sample_rate = 48000;
    late_media.channel_count = 2;
    late_media.channel_layout = AudioChannelLayout::Stereo;
    late_media.total_samples = 24000;
    const AudioMediaSourceId late_source_id =
        require_ok(database.import_media(late_media), "late media import failed");

    AudioClipCreateInfo late_clip_info;
    late_clip_info.session_id = session_id;
    late_clip_info.track_id = late_track_id;
    late_clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    late_clip_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    late_clip_info.name = "FX Hit";
    late_clip_info.media_source_id = late_source_id;
    late_clip_info.timeline_start_samples = 96000;
    late_clip_info.duration_samples = 12000;
    late_clip_info.source_in_samples = 0;
    late_clip_info.rate_scalar = 1.0;
    late_clip_info.preserve_pitch = false;
    const AudioClipId late_clip_id =
        require_ok(database.create_clip(late_clip_info), "late clip creation failed");
    require(!late_track_id.is_nil(), "late track id should not be nil");
    require(!late_source_id.is_nil(), "late source id should not be nil");
    require(!late_clip_id.is_nil(), "late clip id should not be nil");

    const AudioSessionMixdown primary_manifest_replay =
        require_ok(renderer.render_from_manifest(database, primary_manifest),
                   "primary historical manifest render failed");
    require_mixdown_selection(primary_manifest_replay, false, "primary historical manifest render");
    require_exported_mix_file(primary_manifest_replay, "primary historical manifest render");

    const AudioSessionMixdown all_media_manifest_replay =
        require_ok(renderer.render_from_manifest(database, all_media_manifest),
                   "all-media historical manifest render failed");
    require_mixdown_selection(all_media_manifest_replay,
                              true,
                              "all-media historical manifest render");
    require_exported_mix_file(all_media_manifest_replay, "all-media historical manifest render");

    const AudioSessionMixdown primary_render_replay =
        require_ok(renderer.render(database, primary_request), "primary historical render failed");
    require_mixdown_selection(primary_render_replay, false, "primary historical render");

    const AudioSessionMixdown all_media_render_replay =
        require_ok(renderer.render(database, all_media_request), "all-media historical render failed");
    require_mixdown_selection(all_media_render_replay, true, "all-media historical render");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_audio_session_renderer_normalizes_manual_plan_summary();
        assert_audio_session_renderer_requires_registered_formal_manifest();
        std::cout << "audio_session_renderer_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
