#include "hola/audio/audio_project_database.h"
#include "hola/audio/audio_render_plan.h"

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

void promote_version_to_delivery_ready(AudioProjectDatabase& database,
                                       AudioVersionId version_id,
                                       const std::string& label) {
    require_ok(database.update_version_state(version_id,
                                            AudioApprovalState::InReview,
                                            AudioDeliveryState::Working),
               label + " review promotion failed");
    require_ok(database.update_version_state(version_id,
                                            AudioApprovalState::Approved,
                                            AudioDeliveryState::ReadyForDelivery),
               label + " delivery promotion failed");
}

void assert_audio_render_planner() {
    const fs::path root = fs::temp_directory_path() / "hola_audio_render_plan_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Audio Render Plan";
    project_info.owner = "render-owner";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "mix-owner";
    session_info.settings.name = "Main Mix";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 96000;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "DX Lead";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 1;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec media_info;
    media_info.project_asset_id = StableId::generate();
    media_info.display_name = "lead_take.wav";
    media_info.source_path = (root / "media" / "lead_take_44k.wav").string();
    media_info.conformed_path = (root / "cache" / "lead_take_48k.wav").string();
    media_info.sample_rate = 44100;
    media_info.channel_count = 1;
    media_info.sample_format = SampleFormat::F32P;
    media_info.channel_layout = AudioChannelLayout::Mono;
    media_info.total_samples = 120000;
    media_info.codec = "pcm_f32le";
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_info), "media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Line A";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 24000;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 1200;
    clip_info.rate_scalar = 0.5;
    clip_info.preserve_pitch = true;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");

    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    require(!clip->primary_media_reference_id.is_nil(), "clip primary media reference missing");
    const AudioMediaReferenceId primary_reference_id = clip->primary_media_reference_id;

    AudioMediaImportSpec secondary_media_info = media_info;
    secondary_media_info.project_asset_id = StableId::generate();
    secondary_media_info.display_name = "lead_take_alt.wav";
    secondary_media_info.source_path = (root / "media" / "lead_take_alt_44k.wav").string();
    secondary_media_info.conformed_path = (root / "cache" / "lead_take_alt_48k.wav").string();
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

    AudioRenderPlanner planner;
    const AudioIdentityRef draft_session_ref =
        require_ok(database.session_ref(session_id), "draft session ref failed");
    const AudioIdentityRef draft_track_ref =
        require_ok(database.track_ref(track_id), "draft track ref failed");
    const AudioIdentityRef draft_clip_ref =
        require_ok(database.clip_ref(clip_id), "draft clip ref failed");
    const AudioIdentityRef draft_media_source_ref =
        require_ok(database.media_source_ref(source_id), "draft media source ref failed");
    const AudioIdentityRef draft_media_reference_ref =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "draft media reference ref failed");

    AudioExportManifest draft_manifest;
    draft_manifest.request.id = AudioExportId::generate();
    draft_manifest.request.session_id = session_id;
    draft_manifest.request.version_id = draft_session_ref.version_id;
    draft_manifest.request.destination_path = (root / "exports" / "draft_mix.wav").string();
    draft_manifest.request.container = "wav";
    draft_manifest.database_id = database.database_id();
    draft_manifest.project_id = database.project_id();
    draft_manifest.project_name = database.project_name();
    draft_manifest.session_id = session_id;
    draft_manifest.session_version_id = draft_session_ref.version_id;
    draft_manifest.session_format =
        require_ok(database.session_format(session_id), "draft session format failed");
    draft_manifest.session_time_context =
        require_ok(database.session_time_context(session_id), "draft session time context failed");
    draft_manifest.approval_state = draft_session_ref.approval_state;
    draft_manifest.delivery_state = draft_session_ref.delivery_state;
    draft_manifest.track_ids = {track_id};
    draft_manifest.track_version_ids = {draft_track_ref.version_id};
    draft_manifest.clip_ids = {clip_id};
    draft_manifest.clip_version_ids = {draft_clip_ref.version_id};
    draft_manifest.media_reference_ids = {primary_reference_id};
    draft_manifest.media_reference_version_ids = {draft_media_reference_ref.version_id};
    draft_manifest.media_source_ids = {source_id};
    draft_manifest.media_source_version_ids = {draft_media_source_ref.version_id};
    auto draft_plan_res = planner.build_from_manifest(database, draft_manifest);
    require(!draft_plan_res.ok(),
            "draft manual manifest should not bypass formal export validation");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "session");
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
                              "track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, secondary_source_id.raw()},
                              "secondary media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference,
                               primary_reference_id.raw()},
                              "media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference,
                               secondary_reference_id.raw()},
                              "secondary media reference");

    const AudioVersionId deliverable_session_version =
        require_ok(database.session_ref(session_id), "session deliverable ref failed").version_id;

    AudioExportRequest primary_request;
    primary_request.session_id = session_id;
    primary_request.version_id = deliverable_session_version;
    primary_request.destination_path = (root / "exports" / "mix.wav").string();
    primary_request.container = "wav";

    AudioExportRequest all_media_request = primary_request;
    all_media_request.include_all_media_references = true;
    all_media_request.destination_path = (root / "exports" / "mix_all_media.wav").string();

    const AudioFormatDescriptor expected_source_format = make_format(44100, 1);
    const AudioFormatDescriptor expected_track_format = make_format(48000, 1);
    const AudioFormatDescriptor expected_session_format = make_format(48000, 2);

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
        require(plan.manifest.database_id == database.database_id(),
                label + " database id mismatch");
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

    const AudioExportManifest primary_manifest =
        require_ok(database.build_export_manifest(primary_request), "primary manifest build failed");
    require(primary_manifest.database_id == database.database_id(),
            "primary manifest database id mismatch");
    require(primary_manifest.request.version_id == deliverable_session_version,
            "primary manifest session version mismatch");
    require(!primary_manifest.request.include_all_media_references,
            "primary manifest should default to primary-only references");
    require(primary_manifest.track_ids.size() == 1, "primary manifest track count mismatch");
    require(primary_manifest.clip_ids.size() == 1, "primary manifest clip count mismatch");
    require(primary_manifest.media_reference_ids.size() == 1,
            "primary manifest media reference count mismatch");
    require(primary_manifest.media_reference_ids.front() == primary_reference_id,
            "primary manifest should only include the primary media reference");
    require(primary_manifest.media_source_ids.size() == 1,
            "primary manifest media source count mismatch");
    require(primary_manifest.media_source_ids.front() == source_id,
            "primary manifest should only include the primary media source");

    const AudioExportManifest all_media_manifest =
        require_ok(database.build_export_manifest(all_media_request),
                   "all-media manifest build failed");
    require(all_media_manifest.database_id == database.database_id(),
            "all-media manifest database id mismatch");
    require(all_media_manifest.request.version_id == deliverable_session_version,
            "all-media manifest session version mismatch");
    require(all_media_manifest.request.include_all_media_references,
            "all-media manifest should include all media references");
    require(all_media_manifest.request.destination_path != primary_manifest.request.destination_path,
            "formal export requests should keep distinct destinations");
    require(all_media_manifest.request.id != primary_manifest.request.id,
            "formal export requests should register distinct export ids");
    require(all_media_manifest.track_ids.size() == 1, "all-media manifest track count mismatch");
    require(all_media_manifest.clip_ids.size() == 1, "all-media manifest clip count mismatch");
    require(all_media_manifest.media_reference_ids.size() == 2,
            "all-media manifest media reference count mismatch");
    require(all_media_manifest.media_source_ids.size() == 2,
            "all-media manifest media source count mismatch");

    bool all_media_has_primary_reference = false;
    bool all_media_has_secondary_reference = false;
    for (const auto reference_id : all_media_manifest.media_reference_ids) {
        all_media_has_primary_reference =
            all_media_has_primary_reference || reference_id == primary_reference_id;
        all_media_has_secondary_reference =
            all_media_has_secondary_reference || reference_id == secondary_reference_id;
    }
    require(all_media_has_primary_reference,
            "all-media manifest should include the primary media reference");
    require(all_media_has_secondary_reference,
            "all-media manifest should include the secondary media reference");

    bool all_media_has_primary_source = false;
    bool all_media_has_secondary_source = false;
    for (const auto manifest_source_id : all_media_manifest.media_source_ids) {
        all_media_has_primary_source = all_media_has_primary_source || manifest_source_id == source_id;
        all_media_has_secondary_source =
            all_media_has_secondary_source || manifest_source_id == secondary_source_id;
    }
    require(all_media_has_primary_source,
            "all-media manifest should include the primary media source");
    require(all_media_has_secondary_source,
            "all-media manifest should include the secondary media source");

    const AudioSessionRenderPlan primary_plan =
        require_ok(planner.build(database, primary_request), "primary render plan build failed");
    require_plan_selection(primary_plan, false, "primary render plan");

    const AudioSessionRenderPlan primary_manifest_plan =
        require_ok(planner.build_from_manifest(database, primary_manifest),
                   "primary manifest render plan build failed");
    require_plan_selection(primary_manifest_plan, false, "primary manifest render plan");

    const AudioSessionRenderPlan all_media_plan =
        require_ok(planner.build(database, all_media_request), "all-media render plan build failed");
    require_plan_selection(all_media_plan, true, "all-media render plan");

    const AudioSessionRenderPlan all_media_manifest_plan =
        require_ok(planner.build_from_manifest(database, all_media_manifest),
                   "all-media manifest render plan build failed");
    require_plan_selection(all_media_manifest_plan, true, "all-media manifest render plan");

    AudioExportManifest forged_manifest = primary_manifest;
    forged_manifest.request.destination_path = (root / "exports" / "forged_mix.wav").string();
    auto forged_plan_res = planner.build_from_manifest(database, forged_manifest);
    require(!forged_plan_res.ok(),
            "forged external manifest should not bypass the formal export registry");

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
    late_media.source_path = (root / "media" / "fx_hit.wav").string();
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

    const AudioSessionRenderPlan primary_replay_plan =
        require_ok(planner.build_from_manifest(database, primary_manifest),
                   "primary historical render plan replay failed");
    require_plan_selection(primary_replay_plan, false, "primary historical render plan");

    const AudioSessionRenderPlan all_media_replay_plan =
        require_ok(planner.build_from_manifest(database, all_media_manifest),
                   "all-media historical render plan replay failed");
    require_plan_selection(all_media_replay_plan, true, "all-media historical render plan");

    const AudioSessionRenderPlan rebuilt_primary_plan =
        require_ok(planner.build(database, primary_request),
                   "primary historical render plan rebuild failed");
    require_plan_selection(rebuilt_primary_plan, false, "primary rebuilt render plan");

    const AudioSessionRenderPlan rebuilt_all_media_plan =
        require_ok(planner.build(database, all_media_request),
                   "all-media historical render plan rebuild failed");
    require_plan_selection(rebuilt_all_media_plan, true, "all-media rebuilt render plan");

    fs::remove_all(root, ec);
}

void assert_audio_render_planner_preserves_shared_source_versions() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_render_plan_shared_source_versions_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Audio Render Shared Source";
    project_info.owner = "render-owner";
    require_ok(database.initialize_project(project_info), "shared-source project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "mix-owner";
    session_info.settings.name = "Shared Source Mix";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 0;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "shared-source session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "DX Shared";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 2;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "shared-source track creation failed");

    AudioMediaImportSpec media_info;
    media_info.project_asset_id = StableId::generate();
    media_info.display_name = "shared_source.wav";
    media_info.source_path = (root / "media" / "shared_source.wav").string();
    media_info.sample_rate = 48000;
    media_info.channel_count = 2;
    media_info.sample_format = SampleFormat::F32P;
    media_info.channel_layout = AudioChannelLayout::Stereo;
    media_info.total_samples = 96000;
    media_info.codec = "pcm_f32le";
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_info), "shared-source media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Shared Source Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 0;
    clip_info.rate_scalar = 1.0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "shared-source clip creation failed");

    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "shared-source clip lookup failed");
    const AudioMediaReferenceId primary_reference_id = clip->primary_media_reference_id;
    require(!primary_reference_id.is_nil(), "shared-source primary media reference missing");
    const AudioVersionId primary_reference_version =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "shared-source primary media reference lookup failed")
            .version_id;
    const AudioVersionId source_version_a =
        require_ok(database.media_reference_version_snapshot(primary_reference_id),
                   "shared-source primary media reference snapshot failed")
            .media_source.version_id;

    AudioVersionCreateInfo source_revision_info;
    source_revision_info.subject = {AudioProjectObjectKind::MediaSource, source_id.raw()};
    source_revision_info.label = "metadata_refresh";
    source_revision_info.note = "advance source head before the second formal media reference";
    require_ok(database.append_version(source_revision_info), "shared-source version append failed");

    AudioMediaReferenceCreateInfo secondary_reference_info;
    secondary_reference_info.session_id = session_id;
    secondary_reference_info.track_id = track_id;
    secondary_reference_info.clip_id = clip_id;
    secondary_reference_info.media_source_id = source_id;
    secondary_reference_info.timeline_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    secondary_reference_info.role = "alt_source";
    secondary_reference_info.source_in_samples = 2400;
    secondary_reference_info.source_duration_samples = 24000;
    secondary_reference_info.rate_scalar = 1.0;
    const AudioMediaReferenceId secondary_reference_id =
        require_ok(database.create_media_reference(secondary_reference_info),
                   "shared-source secondary media reference creation failed");
    const AudioVersionId source_version_b =
        require_ok(database.media_reference_version_snapshot(secondary_reference_id),
                   "shared-source secondary media reference snapshot failed")
            .media_source.version_id;
    require(source_version_a != source_version_b,
            "shared-source media references should capture distinct source versions");

    promote_version_to_delivery_ready(database,
                                      source_version_a,
                                      "shared-source older media source version");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "shared-source session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "shared-source track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "shared-source clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "shared-source current media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, primary_reference_id.raw()},
                              "shared-source primary media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, secondary_reference_id.raw()},
                              "shared-source secondary media reference");

    AudioExportRequest request;
    request.session_id = session_id;
    request.version_id =
        require_ok(database.session_ref(session_id), "shared-source session ref failed").version_id;
    request.destination_path = (root / "exports" / "shared_source_mix.wav").string();
    request.container = "wav";
    request.include_all_media_references = true;

    AudioRenderPlanner planner;
    const AudioExportManifest manifest =
        require_ok(database.build_export_manifest(request), "shared-source manifest build failed");
    require_ok(manifest.validate(), "shared-source manifest validation failed");
    require(manifest.media_source_ids.size() == 2,
            "shared-source manifest should preserve both formal media-source entries");
    require(manifest.media_source_version_ids.size() == 2,
            "shared-source manifest should preserve both formal media-source versions");
    require(manifest.media_source_ids[0] == source_id && manifest.media_source_ids[1] == source_id,
            "shared-source manifest should keep the shared source id for both versions");

    const auto require_shared_source_versions = [&](const AudioSessionRenderPlan& plan,
                                                    const std::string& label) {
        require_ok(plan.validate(), label + " validation failed");
        require(plan.manifest.media_source_ids.size() == 2,
                label + " manifest should preserve both source entries");
        require(plan.tracks.size() == 1, label + " should contain one track");
        require(plan.tracks.front().segments.size() == 2, label + " should contain two segments");

        bool saw_version_a = false;
        bool saw_version_b = false;
        for (const auto& segment : plan.tracks.front().segments) {
            require(segment.reference.media_source_id == source_id,
                    label + " segment should retain the shared source id");
            saw_version_a = saw_version_a || segment.reference.media_source_version_id == source_version_a;
            saw_version_b = saw_version_b || segment.reference.media_source_version_id == source_version_b;
        }
        require(saw_version_a, label + " should preserve the older shared-source version");
        require(saw_version_b, label + " should preserve the newer shared-source version");
    };

    const AudioSessionRenderPlan direct_plan =
        require_ok(planner.build(database, request), "shared-source render plan build failed");
    require_shared_source_versions(direct_plan, "shared-source direct render plan");

    const AudioSessionRenderPlan manifest_plan =
        require_ok(planner.build_from_manifest(database, manifest),
                   "shared-source manifest render plan build failed");
    require_shared_source_versions(manifest_plan, "shared-source manifest render plan");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_audio_render_planner();
        assert_audio_render_planner_preserves_shared_source_versions();
        std::cout << "audio_render_plan_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
