#include "hola/audio/audio_project_database.h"

#include "hola/core/path_utils.h"

#include <cstdlib>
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

AudioTimelineBinding make_binding(AudioTimelineObjectKind kind) {
    AudioTimelineBinding binding;
    binding.timeline_object_id = StableId::generate();
    binding.timeline_kind = kind;
    return binding;
}

template <typename Id>
AudioVersionId require_manifest_member_version(const std::vector<Id>& ids,
                                               const std::vector<AudioVersionId>& versions,
                                               Id id,
                                               const std::string& label) {
    require(ids.size() == versions.size(), label + " manifest ids/versions size mismatch");
    for (size_t index = 0; index < ids.size(); ++index) {
        if (ids[index] == id) {
            return versions[index];
        }
    }
    fail(label + " manifest member not found");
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

void require_reapproval_after_formal_edit(const AudioIdentityRef& ref, const std::string& label) {
    require(ref.approval_state == AudioApprovalState::ChangesRequested,
            label + " should return to changes-requested after a formal edit");
    require(ref.delivery_state == AudioDeliveryState::Working,
            label + " should return to working delivery after a formal edit");
}

void require_formal_export_blocked(Result<AudioExportManifest> result, const std::string& label) {
    require(!result.ok(), label + " should be rejected until the edited graph is re-approved");
    require(result.error().code() == StatusCode::FailedPrecondition,
            label + " should fail with failed-precondition");
}

void assert_session_version_identity_survives_session_update() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_session_update_history_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Session History Project";
    project_info.owner = "audio-owner";
    project_info.notes = "session update history smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.notes = "original mix session";
    session_info.settings.name = "Original Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 0;
    session_info.settings.tempo_milli_bpm = 120000;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "Music";
    track_info.role = AudioTrackRole::Music;
    track_info.channel_count = 2;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "session_history_take.wav";
    media_import.source_path = (root / "media" / "session_history_take.wav").string();
    media_import.sample_rate = 48000;
    media_import.channel_count = 2;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Stereo;
    media_import.total_samples = 192000;
    media_import.codec = "pcm_f32le";
    const std::string normalized_media_source_path = path::normalize(media_import.source_path);
    const std::string normalized_media_conformed_path = path::normalize(media_import.conformed_path);
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");
    AudioMediaImportSpec alternate_media_import = media_import;
    alternate_media_import.project_asset_id = StableId::generate();
    alternate_media_import.display_name = "track_reference_alt_take.flac";
    alternate_media_import.source_path = (root / "media" / "track_reference_alt_take.flac").string();
    alternate_media_import.conformed_path = (root / "cache" / "track_reference_alt_take.flac").string();
    alternate_media_import.total_samples = 288000;
    alternate_media_import.codec = "flac";
    const AudioMediaSourceId alternate_source_id =
        require_ok(database.import_media(alternate_media_import), "alternate media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Session History Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 96000;
    clip_info.source_in_samples = 0;
    clip_info.rate_scalar = 1.0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");
    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId reference_id = clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "session update smoke primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "session update smoke source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "session update smoke clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "session update smoke track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "session update smoke session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "session update smoke project");

    const AudioVersionId historical_project_version =
        require_ok(database.project_ref(), "historical project ref failed").version_id;
    const AudioVersionId historical_session_version =
        require_ok(database.session_ref(session_id), "historical session ref failed").version_id;

    AudioSessionUpdateInfo update_info;
    update_info.settings = session_info.settings;
    update_info.settings.name = "Updated Session";
    update_info.settings.sample_rate = 96000;
    update_info.settings.frame_rate = Rational(30000, 1001);
    update_info.settings.start_sample = 4096;
    update_info.settings.tempo_milli_bpm = 132000;
    update_info.owner = "session-owner-v2";
    update_info.notes = "updated mix session";
    update_info.label = "session_retime";
    update_info.author = "session-owner-v2";
    update_info.note = "session settings updated through the formal database";
    const AudioVersionId updated_session_version =
        require_ok(database.update_session(session_id, update_info), "session update failed");
    require(updated_session_version != historical_session_version,
            "session update should advance the formal session version");

    const AudioIdentityRef live_session_ref =
        require_ok(database.session_ref(session_id), "live session ref after update failed");
    require(live_session_ref.version_id == updated_session_version,
            "live session ref should resolve to the updated session version");
    require(live_session_ref.display_name == update_info.settings.name,
            "live session ref should expose the updated session name");
    require_reapproval_after_formal_edit(live_session_ref, "live session ref after update");

    const AudioFormatDescriptor live_session_format =
        require_ok(database.session_format(session_id), "live session format failed");
    require(live_session_format.sample_rate == update_info.settings.sample_rate,
            "live session format should expose the updated sample rate");
    require(live_session_format.channel_count == update_info.settings.channel_count,
            "live session format should preserve the updated channel count");
    const AudioTimeContext live_time_context =
        require_ok(database.session_time_context(session_id), "live session time context failed");
    require(live_time_context.frame_rate == update_info.settings.frame_rate,
            "live session time context should expose the updated frame rate");
    require(live_time_context.session_start_sample == update_info.settings.start_sample,
            "live session time context should expose the updated start sample");

    const AudioIdentityRef live_project_ref =
        require_ok(database.project_ref(), "live project ref after session update failed");
    require(live_project_ref.version_id != historical_project_version,
            "session update should propagate a new project version");
    require_reapproval_after_formal_edit(live_project_ref,
                                         "live project ref after session update");
    const AudioProjectVersionSnapshot live_project_snapshot =
        require_ok(database.project_version_snapshot(), "live project snapshot after session update failed");
    require(!live_project_snapshot.sessions.empty(),
            "live project snapshot should still contain the updated session");
    require(live_project_snapshot.sessions.front().version_id == updated_session_version,
            "live project snapshot should point at the updated session version");

    const AudioIdentityRef historical_session_ref =
        require_ok(database.session_ref(session_id, historical_session_version),
                   "historical session ref after update failed");
    require(historical_session_ref.display_name == session_info.settings.name,
            "historical session ref should preserve the original session name");
    const AudioSessionVersionSnapshot historical_session_snapshot =
        require_ok(database.session_version_snapshot(session_id, historical_session_version),
                   "historical session snapshot after update failed");
    require(historical_session_snapshot.settings.name == session_info.settings.name,
            "historical session snapshot should preserve the original session name");
    require(historical_session_snapshot.settings.sample_rate == session_info.settings.sample_rate,
            "historical session snapshot should preserve the original sample rate");
    require(historical_session_snapshot.settings.frame_rate == session_info.settings.frame_rate,
            "historical session snapshot should preserve the original frame rate");
    require(historical_session_snapshot.settings.start_sample == session_info.settings.start_sample,
            "historical session snapshot should preserve the original start sample");
    require(historical_session_snapshot.settings.tempo_milli_bpm == session_info.settings.tempo_milli_bpm,
            "historical session snapshot should preserve the original tempo");

    const AudioSessionIdentityGraph historical_session_graph =
        require_ok(database.build_session_identity_graph_for_project(session_id,
                                                                     historical_session_version,
                                                                     historical_project_version,
                                                                     false),
                   "historical session graph after update failed");
    require(historical_session_graph.session.display_name == session_info.settings.name,
            "historical session graph should preserve the original session name");
    require(historical_session_graph.session_format.sample_rate == session_info.settings.sample_rate,
            "historical session graph should preserve the original sample rate");
    require(historical_session_graph.session_time_context.frame_rate == session_info.settings.frame_rate,
            "historical session graph should preserve the original frame rate");
    require(historical_session_graph.session_time_context.session_start_sample ==
                session_info.settings.start_sample,
            "historical session graph should preserve the original start sample");

    AudioExportRequest historical_export_request;
    historical_export_request.session_id = session_id;
    historical_export_request.version_id = historical_session_version;
    historical_export_request.project_version_id = historical_project_version;
    historical_export_request.destination_path = (root / "exports" / "historical_session.wav").string();
    historical_export_request.container = "wav";
    const AudioExportManifest historical_manifest =
        require_ok(database.build_export_manifest(historical_export_request),
                   "historical session export manifest build failed");
    require_ok(historical_manifest.validate(),
               "historical session export manifest model validation failed");
    require(historical_manifest.session_version_id == historical_session_version,
            "historical session export manifest should preserve the requested session version");
    require(historical_manifest.project_version_id == historical_project_version,
            "historical session export manifest should preserve the requested project version");
    require(historical_manifest.session_format.sample_rate == session_info.settings.sample_rate,
            "historical session export manifest should preserve the original sample rate");
    require(historical_manifest.session_time_context.frame_rate == session_info.settings.frame_rate,
            "historical session export manifest should preserve the original frame rate");
    require(historical_manifest.session_time_context.session_start_sample ==
                session_info.settings.start_sample,
            "historical session export manifest should preserve the original start sample");
    require_ok(database.validate_formal_export_manifest(historical_manifest),
               "historical session export manifest formal validation failed");

    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "session update snapshot serialization failed");
    AudioProjectDatabase restored;
    require_ok(restored.deserialize_snapshot(snapshot_json), "session update snapshot restore failed");

    const AudioIdentityRef restored_historical_session_ref =
        require_ok(restored.session_ref(session_id, historical_session_version),
                   "restored historical session ref failed");
    require(restored_historical_session_ref.display_name == session_info.settings.name,
            "restored historical session ref should preserve the original session name");
    const AudioSessionVersionSnapshot restored_historical_session_snapshot =
        require_ok(restored.session_version_snapshot(session_id, historical_session_version),
                   "restored historical session snapshot failed");
    require(restored_historical_session_snapshot.settings.sample_rate == session_info.settings.sample_rate,
            "restored historical session snapshot should preserve the original sample rate");
    require(restored_historical_session_snapshot.settings.frame_rate == session_info.settings.frame_rate,
            "restored historical session snapshot should preserve the original frame rate");
    require(restored_historical_session_snapshot.settings.start_sample ==
                session_info.settings.start_sample,
            "restored historical session snapshot should preserve the original start sample");
    const AudioExportManifest restored_historical_manifest =
        require_ok(restored.validate_formal_export_manifest(historical_manifest),
                   "restored historical session export manifest validation failed");
    require(restored_historical_manifest.session_format.sample_rate == session_info.settings.sample_rate,
            "restored historical session export manifest should preserve the original sample rate");
    require(restored_historical_manifest.session_time_context.frame_rate ==
                session_info.settings.frame_rate,
            "restored historical session export manifest should preserve the original frame rate");

    fs::remove_all(root, ec);
}

void assert_project_history_survives_formal_update() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_formal_update_history_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Project Update";
    project_info.owner = "audio-owner";
    project_info.notes = "project update history smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo primary_session_info;
    primary_session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    primary_session_info.owner = "session-owner-a";
    primary_session_info.notes = "primary mix session";
    primary_session_info.settings.name = "Primary Mix";
    const AudioSessionId primary_session_id =
        require_ok(database.create_session(primary_session_info), "primary session creation failed");

    AudioSessionCreateInfo alternate_session_info;
    alternate_session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    alternate_session_info.owner = "session-owner-b";
    alternate_session_info.notes = "alternate mix session";
    alternate_session_info.settings.name = "Alternate Mix";
    alternate_session_info.settings.start_sample = 96000;
    const AudioSessionId alternate_session_id =
        require_ok(database.create_session(alternate_session_info),
                   "alternate session creation failed");

    require(database.active_session_id() == primary_session_id,
            "first created session should remain active before project update");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "project update smoke project");

    const AudioVersionId historical_project_version =
        require_ok(database.project_ref(), "historical project ref failed").version_id;

    AudioProjectUpdateInfo update_info;
    update_info.name = "Direction06 Project Update Revised";
    update_info.owner = "audio-owner-v2";
    update_info.notes = "project metadata updated through the formal audio database";
    AudioGovernanceRules updated_rules = project_info.rules;
    updated_rules.require_formal_object_export = false;
    update_info.rules = updated_rules;
    update_info.active_session_id = alternate_session_id;
    update_info.label = "project_metadata_refresh";
    update_info.author = "audio-owner-v2";
    update_info.note = "project metadata and routing updated through the formal audio database";
    const AudioVersionId updated_project_version =
        require_ok(database.update_project(update_info), "project update failed");
    require(updated_project_version != historical_project_version,
            "project update should advance the formal project version");

    require(database.project_name() == *update_info.name,
            "live project should expose the updated project name");
    require(database.project().owner == *update_info.owner,
            "live project should expose the updated owner");
    require(database.project().notes == *update_info.notes,
            "live project should expose the updated notes");
    require(database.rules().require_formal_object_export ==
                update_info.rules->require_formal_object_export,
            "live project should expose the updated governance rules");
    require(database.active_session_id() == alternate_session_id,
            "live project should expose the updated active session");

    const AudioIdentityRef live_project_ref =
        require_ok(database.project_ref(), "live project ref after update failed");
    require(live_project_ref.version_id == updated_project_version,
            "live project ref should resolve to the updated project version");
    require(live_project_ref.display_name == *update_info.name,
            "live project ref should expose the updated project name");
    require_reapproval_after_formal_edit(live_project_ref, "live project ref after update");

    const AudioProjectVersionSnapshot live_project_snapshot =
        require_ok(database.project_version_snapshot(), "live project snapshot after update failed");
    require(live_project_snapshot.owner == *update_info.owner,
            "live project snapshot should expose the updated owner");
    require(live_project_snapshot.notes == *update_info.notes,
            "live project snapshot should expose the updated notes");
    require(live_project_snapshot.governance.require_formal_object_export ==
                update_info.rules->require_formal_object_export,
            "live project snapshot should expose the updated governance rules");
    require(live_project_snapshot.active_session_id == alternate_session_id,
            "live project snapshot should expose the updated active session");
    require(live_project_snapshot.sessions.size() == 2,
            "live project snapshot should still contain both sessions");

    const AudioIdentityRef historical_project_ref =
        require_ok(database.project_ref(historical_project_version),
                   "historical project ref after update failed");
    require(historical_project_ref.display_name == project_info.name,
            "historical project ref should preserve the original project name");
    const AudioProjectVersionSnapshot historical_project_snapshot =
        require_ok(database.project_version_snapshot(historical_project_version),
                   "historical project snapshot after update failed");
    require(historical_project_snapshot.owner == project_info.owner,
            "historical project snapshot should preserve the original owner");
    require(historical_project_snapshot.notes == project_info.notes,
            "historical project snapshot should preserve the original notes");
    require(historical_project_snapshot.governance.require_formal_object_export ==
                project_info.rules.require_formal_object_export,
            "historical project snapshot should preserve the original governance rules");
    require(historical_project_snapshot.active_session_id == primary_session_id,
            "historical project snapshot should preserve the original active session");

    const AudioProjectIdentityGraph historical_project_graph =
        require_ok(database.build_project_identity_graph(historical_project_version, false),
                   "historical project graph after update failed");
    require(historical_project_graph.project.display_name == project_info.name,
            "historical project graph should preserve the original project name");
    require(historical_project_graph.active_session_id == primary_session_id,
            "historical project graph should preserve the original active session");
    require(historical_project_graph.sessions.size() == 2,
            "historical project graph should still contain both sessions");

    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "project update snapshot serialization failed");
    AudioProjectDatabase restored;
    require_ok(restored.deserialize_snapshot(snapshot_json),
               "project update snapshot restore failed");
    const AudioIdentityRef restored_historical_project_ref =
        require_ok(restored.project_ref(historical_project_version),
                   "restored historical project ref failed");
    require(restored_historical_project_ref.display_name == project_info.name,
            "restored historical project ref should preserve the original project name");
    const AudioProjectVersionSnapshot restored_historical_project_snapshot =
        require_ok(restored.project_version_snapshot(historical_project_version),
                   "restored historical project snapshot failed");
    require(restored_historical_project_snapshot.active_session_id == primary_session_id,
            "restored historical project snapshot should preserve the original active session");
    require(restored_historical_project_snapshot.governance.require_formal_object_export ==
                project_info.rules.require_formal_object_export,
            "restored historical project snapshot should preserve the original governance rules");

    fs::remove_all(root, ec);
}

void assert_track_and_media_reference_history_survives_formal_updates() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_track_reference_update_history_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Track Reference History Project";
    project_info.owner = "audio-owner";
    project_info.notes = "track and media reference update history smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.notes = "formal update history session";
    session_info.settings.name = "Update Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 0;
    session_info.settings.tempo_milli_bpm = 120000;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo dialogue_track_info;
    dialogue_track_info.session_id = session_id;
    dialogue_track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    dialogue_track_info.name = "Dialogue";
    dialogue_track_info.role = AudioTrackRole::Dialogue;
    dialogue_track_info.channel_count = 1;
    const AudioTrackId dialogue_track_id =
        require_ok(database.create_track(dialogue_track_info), "dialogue track creation failed");

    AudioTrackCreateInfo effects_track_info;
    effects_track_info.session_id = session_id;
    effects_track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    effects_track_info.name = "Effects";
    effects_track_info.role = AudioTrackRole::Effects;
    effects_track_info.channel_count = 2;
    const AudioTrackId effects_track_id =
        require_ok(database.create_track(effects_track_info), "effects track creation failed");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "track_reference_take.wav";
    media_import.source_path = (root / "media" / "track_reference_take.wav").string();
    media_import.sample_rate = 48000;
    media_import.channel_count = 2;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Stereo;
    media_import.total_samples = 192000;
    media_import.codec = "pcm_f32le";
    const std::string normalized_media_source_path = path::normalize(media_import.source_path);
    const std::string normalized_media_conformed_path = path::normalize(media_import.conformed_path);
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");
    AudioMediaImportSpec alternate_media_import = media_import;
    alternate_media_import.project_asset_id = StableId::generate();
    alternate_media_import.display_name = "track_reference_alt_take.flac";
    alternate_media_import.source_path = (root / "media" / "track_reference_alt_take.flac").string();
    alternate_media_import.conformed_path = (root / "cache" / "track_reference_alt_take.flac").string();
    alternate_media_import.total_samples = 288000;
    alternate_media_import.codec = "flac";
    const AudioMediaSourceId alternate_source_id =
        require_ok(database.import_media(alternate_media_import), "alternate media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = dialogue_track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Dialogue Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 12000;
    clip_info.duration_samples = 96000;
    clip_info.source_in_samples = 0;
    clip_info.rate_scalar = 1.0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");
    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId reference_id = clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "track/reference smoke primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "track/reference smoke source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, alternate_source_id.raw()},
                              "track/reference smoke alternate source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "track/reference smoke clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, dialogue_track_id.raw()},
                              "track/reference smoke dialogue track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, effects_track_id.raw()},
                              "track/reference smoke effects track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "track/reference smoke session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "track/reference smoke project");

    const AudioVersionId track_history_project_version =
        require_ok(database.project_ref(), "track history project ref failed").version_id;
    const AudioVersionId track_history_session_version =
        require_ok(database.session_ref(session_id), "track history session ref failed").version_id;
    const AudioVersionId historical_track_version =
        require_ok(database.track_ref(dialogue_track_id), "historical track ref failed").version_id;
    const AudioVersionId historical_effects_track_version =
        require_ok(database.track_ref(effects_track_id), "historical effects track ref failed").version_id;
    const AudioVersionId historical_reference_version =
        require_ok(database.media_reference_ref(reference_id), "historical reference ref failed").version_id;

    const AudioSessionVersionSnapshot historical_track_order_snapshot =
        require_ok(database.session_version_snapshot(session_id, track_history_session_version),
                   "historical track-order session snapshot failed");
    require(historical_track_order_snapshot.tracks.size() == 2,
            "historical track-order snapshot should contain two tracks");
    require(historical_track_order_snapshot.tracks[0].object.id == dialogue_track_id.raw(),
            "historical track-order snapshot should keep dialogue first");
    require(historical_track_order_snapshot.tracks[1].object.id == effects_track_id.raw(),
            "historical track-order snapshot should keep effects second");
    const AudioTrackVersionSnapshot historical_track_snapshot =
        require_ok(database.track_version_snapshot(dialogue_track_id, historical_track_version),
                   "historical track snapshot failed");
    require(historical_track_snapshot.name == dialogue_track_info.name,
            "historical track snapshot should preserve the original name");
    require(historical_track_snapshot.role == dialogue_track_info.role,
            "historical track snapshot should preserve the original role");
    require(historical_track_snapshot.channel_count == dialogue_track_info.channel_count,
            "historical track snapshot should preserve the original channel count");
    require(historical_track_snapshot.order == 0,
            "historical track snapshot should preserve the original order");

    AudioTrackUpdateInfo track_update;
    track_update.name = "Dialogue Lead";
    track_update.role = AudioTrackRole::VoiceOver;
    track_update.channel_count = 2;
    track_update.order = 1;
    track_update.muted = true;
    track_update.record_enabled = true;
    track_update.locked = true;
    track_update.author = "track-editor";
    track_update.note = "track promoted through the formal audio database";
    const AudioVersionId updated_track_version =
        require_ok(database.update_track(dialogue_track_id, track_update), "track update failed");
    require(updated_track_version != historical_track_version,
            "track update should advance the track version");

    const auto* updated_track = database.find_track(dialogue_track_id);
    require(updated_track != nullptr, "updated track lookup failed");
    require(updated_track->name == *track_update.name,
            "updated track should expose the new name");
    require(updated_track->role == *track_update.role,
            "updated track should expose the new role");
    require(updated_track->channel_count == *track_update.channel_count,
            "updated track should expose the new channel count");
    require(updated_track->order == *track_update.order,
            "updated track should expose the new order");
    require(updated_track->muted == *track_update.muted,
            "updated track should expose the new mute state");
    require(updated_track->record_enabled == *track_update.record_enabled,
            "updated track should expose the new record-enable state");
    require(updated_track->locked == *track_update.locked,
            "updated track should expose the new lock state");

    const AudioIdentityRef live_track_ref =
        require_ok(database.track_ref(dialogue_track_id), "live track ref after update failed");
    require(live_track_ref.version_id == updated_track_version,
            "live track ref should resolve to the updated track version");
    require(live_track_ref.display_name == *track_update.name,
            "live track ref should expose the updated track name");
    require_reapproval_after_formal_edit(live_track_ref, "live track ref after update");
    const AudioIdentityRef live_effects_track_ref =
        require_ok(database.track_ref(effects_track_id), "live effects track ref after reorder failed");
    require(live_effects_track_ref.version_id != historical_effects_track_version,
            "sibling track reorder should advance the affected track version");
    require_reapproval_after_formal_edit(live_effects_track_ref,
                                         "live sibling track ref after reorder");

    const AudioSessionVersionSnapshot live_track_order_snapshot =
        require_ok(database.session_version_snapshot(session_id),
                   "live track-order session snapshot failed");
    require(live_track_order_snapshot.tracks.size() == 2,
            "live track-order snapshot should contain two tracks");
    require(live_track_order_snapshot.tracks[0].object.id == effects_track_id.raw(),
            "live track-order snapshot should move effects to the first slot");
    require(live_track_order_snapshot.tracks[1].object.id == dialogue_track_id.raw(),
            "live track-order snapshot should move dialogue to the second slot");
    require(live_track_order_snapshot.tracks[0].version_id == live_effects_track_ref.version_id,
            "live track-order snapshot should point at the updated sibling track version");
    require(live_track_order_snapshot.tracks[1].version_id == updated_track_version,
            "live track-order snapshot should point at the updated track version");

    const AudioIdentityRef propagated_track_project_ref =
        require_ok(database.project_ref(), "project ref after track update failed");
    require(propagated_track_project_ref.version_id != track_history_project_version,
            "track update should propagate a new project version");
    require_reapproval_after_formal_edit(propagated_track_project_ref,
                                         "project ref after track update");
    const AudioIdentityRef historical_track_ref =
        require_ok(database.track_ref(dialogue_track_id, historical_track_version),
                   "historical track ref after update failed");
    require(historical_track_ref.display_name == dialogue_track_info.name,
            "historical track ref should preserve the original name");
    const AudioSessionIdentityGraph historical_track_graph =
        require_ok(database.build_session_identity_graph_for_project(session_id,
                                                                     track_history_session_version,
                                                                     track_history_project_version,
                                                                     false),
                   "historical track graph after update failed");
    require(historical_track_graph.tracks.size() == 2,
            "historical track graph should still contain two tracks");
    require(historical_track_graph.tracks[0].track.object.id == dialogue_track_id.raw(),
            "historical track graph should keep the original ordering");
    require(historical_track_graph.tracks[0].track.version_id == historical_track_version,
            "historical track graph should keep the original track version");
    const AudioIdentityRef live_timeline_track_ref =
        require_ok(database.timeline_owner_ref(dialogue_track_info.timeline_binding.timeline_object_id),
                   "live dialogue track timeline lookup failed");
    require(live_timeline_track_ref.object.kind == AudioProjectObjectKind::Track,
            "live dialogue track timeline lookup should resolve a track");
    require(live_timeline_track_ref.object.id == dialogue_track_id.raw(),
            "live dialogue track timeline lookup should resolve the dialogue track");
    require(live_timeline_track_ref.version_id == updated_track_version,
            "live dialogue track timeline lookup should resolve the updated track version");
    const AudioIdentityRef historical_timeline_track_ref =
        require_ok(database.timeline_owner_ref_for_session(
                       dialogue_track_info.timeline_binding.timeline_object_id,
                       session_id,
                       track_history_session_version,
                       track_history_project_version),
                   "historical dialogue track timeline lookup failed");
    require(historical_timeline_track_ref.version_id == historical_track_version,
            "historical dialogue track timeline lookup should preserve the original track version");
    require(historical_timeline_track_ref.display_name == dialogue_track_info.name,
            "historical dialogue track timeline lookup should preserve the original track name");
    const AudioIdentityRef historical_project_timeline_track_ref =
        require_ok(database.timeline_owner_ref_for_project(
                       dialogue_track_info.timeline_binding.timeline_object_id,
                       track_history_project_version),
                   "historical project-scoped dialogue track timeline lookup failed");
    require(historical_project_timeline_track_ref.version_id == historical_track_version,
            "historical project-scoped dialogue track timeline lookup should preserve the original track version");

    AudioExportRequest track_history_export_request;
    track_history_export_request.session_id = session_id;
    track_history_export_request.version_id = track_history_session_version;
    track_history_export_request.project_version_id = track_history_project_version;
    track_history_export_request.destination_path =
        (root / "exports" / "track_history.wav").string();
    track_history_export_request.container = "wav";
    const AudioExportManifest historical_track_manifest =
        require_ok(database.build_export_manifest(track_history_export_request),
                   "historical track export manifest build failed");
    require_ok(historical_track_manifest.validate(),
               "historical track export manifest model validation failed");
    require(historical_track_manifest.track_ids.size() == 2,
            "historical track export manifest should contain two tracks");
    require(historical_track_manifest.track_ids[0] == dialogue_track_id,
            "historical track export manifest should keep the original track ordering");
    require(require_manifest_member_version(historical_track_manifest.track_ids,
                                            historical_track_manifest.track_version_ids,
                                            dialogue_track_id,
                                            "historical track") == historical_track_version,
            "historical track export manifest should preserve the original track version");

    const AudioVersionId reference_history_project_version =
        require_ok(database.project_ref(), "reference history project ref failed").version_id;
    const AudioVersionId reference_history_session_version =
        require_ok(database.session_ref(session_id), "reference history session ref failed").version_id;
    const AudioVersionId historical_clip_version =
        require_ok(database.clip_ref(clip_id), "historical clip ref failed").version_id;
    const AudioVersionId historical_source_version =
        require_ok(database.media_source_ref(source_id), "historical source ref failed").version_id;
    const AudioVersionId historical_alternate_source_version =
        require_ok(database.media_source_ref(alternate_source_id),
                   "historical alternate source ref failed")
            .version_id;
    const AudioImportReceipt alternate_source_receipt =
        require_ok(database.build_import_receipt(alternate_source_id, historical_alternate_source_version),
                   "alternate source import receipt failed");

    AudioMediaReferenceUpdateInfo reference_update;
    reference_update.media_source_receipt = alternate_source_receipt;
    reference_update.role = "alt_take";
    reference_update.source_in_samples = 24000;
    reference_update.source_duration_samples = 48000;
    reference_update.rate_scalar = 0.5;
    reference_update.preserve_pitch = true;
    reference_update.author = "reference-editor";
    reference_update.note = "media reference updated through the formal audio database";
    const AudioVersionId updated_reference_version =
        require_ok(database.update_media_reference(reference_id, reference_update),
                   "media reference update failed");
    require(updated_reference_version != historical_reference_version,
            "media reference update should advance the reference version");

    const AudioIdentityRef live_reference_ref =
        require_ok(database.media_reference_ref(reference_id), "live media reference ref failed");
    require(live_reference_ref.version_id == updated_reference_version,
            "live media reference ref should resolve to the updated version");
    require(live_reference_ref.display_name == *reference_update.role,
            "live media reference ref should expose the updated role");
    require_reapproval_after_formal_edit(live_reference_ref, "live media reference ref after update");
    const AudioMediaReferenceVersionSnapshot live_reference_snapshot =
        require_ok(database.media_reference_version_snapshot(reference_id),
                   "live media reference snapshot failed");
    require(live_reference_snapshot.role == *reference_update.role,
            "live media reference snapshot should expose the updated role");
    require(live_reference_snapshot.source_in_samples == *reference_update.source_in_samples,
            "live media reference snapshot should expose the updated source-in");
    require(live_reference_snapshot.source_duration_samples ==
                *reference_update.source_duration_samples,
            "live media reference snapshot should expose the updated duration");
    require(live_reference_snapshot.rate_scalar == *reference_update.rate_scalar,
            "live media reference snapshot should expose the updated rate");
    require(live_reference_snapshot.preserve_pitch == *reference_update.preserve_pitch,
            "live media reference snapshot should expose the updated pitch flag");
    require(live_reference_snapshot.media_source.object.id == alternate_source_id.raw(),
            "live media reference snapshot should rebind to the alternate source");
    require(live_reference_snapshot.media_source.version_id == historical_alternate_source_version,
            "live media reference snapshot should preserve the requested alternate source version");

    const AudioIdentityRef live_clip_ref =
        require_ok(database.clip_ref(clip_id), "live clip ref after media reference update failed");
    require(live_clip_ref.version_id != historical_clip_version,
            "media reference update should propagate a new clip version");
    require_reapproval_after_formal_edit(live_clip_ref,
                                         "live clip ref after media reference update");
    const AudioIdentityRef live_source_ref =
        require_ok(database.media_source_ref(source_id),
                   "live media source ref after media reference update failed");
    require(live_source_ref.version_id != historical_source_version,
            "media reference update should propagate a new media source version");
    require_reapproval_after_formal_edit(live_source_ref,
                                         "live media source ref after media reference update");
    const AudioIdentityRef live_alternate_source_ref =
        require_ok(database.media_source_ref(alternate_source_id),
                   "live alternate media source ref after media reference update failed");
    require(live_alternate_source_ref.version_id != historical_alternate_source_version,
            "media reference rebind should propagate a new alternate media source version");
    require_reapproval_after_formal_edit(live_alternate_source_ref,
                                         "live alternate media source ref after media reference update");
    const AudioIdentityRef live_project_ref_after_reference =
        require_ok(database.project_ref(), "project ref after media reference update failed");
    require(live_project_ref_after_reference.version_id != reference_history_project_version,
            "media reference update should propagate a new project version");
    require_reapproval_after_formal_edit(live_project_ref_after_reference,
                                         "project ref after media reference update");
    const AudioMediaSourceVersionSnapshot live_source_snapshot =
        require_ok(database.media_source_version_snapshot(source_id),
                   "live media source snapshot after media reference update failed");
    require(live_source_snapshot.references.empty(),
            "live original media source snapshot should no longer reference the rebound reference");
    const AudioMediaSourceVersionSnapshot live_alternate_source_snapshot =
        require_ok(database.media_source_version_snapshot(alternate_source_id),
                   "live alternate media source snapshot after media reference update failed");
    require(live_alternate_source_snapshot.references.size() == 1,
            "live alternate media source snapshot should include the rebound reference");
    require(live_alternate_source_snapshot.references.front().object.id == reference_id.raw(),
            "live alternate media source snapshot should point at the rebound reference");

    const AudioMediaReferenceVersionSnapshot historical_reference_snapshot =
        require_ok(database.media_reference_version_snapshot(reference_id, historical_reference_version),
                   "historical media reference snapshot after update failed");
    require(historical_reference_snapshot.media_source.object.id == source_id.raw(),
            "historical media reference snapshot should preserve the original source");
    require(historical_reference_snapshot.media_source.version_id == historical_source_version,
            "historical media reference snapshot should preserve the original source version");
    require(historical_reference_snapshot.role == "source",
            "historical media reference snapshot should preserve the original role");
    require(historical_reference_snapshot.source_in_samples == 0,
            "historical media reference snapshot should preserve the original source-in");
    require(historical_reference_snapshot.source_duration_samples == clip_info.duration_samples,
            "historical media reference snapshot should preserve the original duration");
    require(historical_reference_snapshot.rate_scalar == 1.0,
            "historical media reference snapshot should preserve the original rate");
    require(!historical_reference_snapshot.preserve_pitch,
            "historical media reference snapshot should preserve the original pitch flag");
    const AudioClipVersionSnapshot historical_clip_snapshot =
        require_ok(database.clip_version_snapshot(clip_id, historical_clip_version),
                   "historical clip snapshot after media reference update failed");
    require(historical_clip_snapshot.primary_media_reference.version_id == historical_reference_version,
            "historical clip snapshot should keep the original primary media reference version");
    const AudioMediaSourceVersionSnapshot historical_alternate_source_snapshot =
        require_ok(database.media_source_version_snapshot(alternate_source_id,
                                                         historical_alternate_source_version),
                   "historical alternate source snapshot after update failed");
    require(historical_alternate_source_snapshot.references.empty(),
            "historical alternate source snapshot should preserve the pre-rebind empty membership");
    const AudioSessionIdentityGraph historical_reference_graph =
        require_ok(database.build_session_identity_graph_for_project(session_id,
                                                                     reference_history_session_version,
                                                                     reference_history_project_version,
                                                                     false),
                   "historical reference graph after update failed");
    require(historical_reference_graph.tracks.size() == 2,
            "historical reference graph should still contain two tracks");
    require(historical_reference_graph.tracks[1].clips.size() == 1,
            "historical reference graph should preserve the updated track ordering");
    require(historical_reference_graph.tracks[1].clips[0].media_references.size() == 1,
            "historical reference graph should still expose the single media reference");
    require(historical_reference_graph.tracks[1]
                .clips[0]
                .media_references[0]
                .version_id == historical_reference_version,
            "historical reference graph should preserve the original media reference version");
    const AudioIdentityRef live_timeline_reference_ref =
        require_ok(database.timeline_owner_ref(clip_info.primary_media_reference_binding.timeline_object_id),
                   "live media reference timeline lookup failed");
    require(live_timeline_reference_ref.object.kind == AudioProjectObjectKind::MediaReference,
            "live media reference timeline lookup should resolve a media reference");
    require(live_timeline_reference_ref.object.id == reference_id.raw(),
            "live media reference timeline lookup should resolve the primary reference");
    require(live_timeline_reference_ref.version_id == updated_reference_version,
            "live media reference timeline lookup should resolve the updated reference version");
    const AudioIdentityRef historical_timeline_reference_ref =
        require_ok(database.timeline_owner_ref_for_session(
                       clip_info.primary_media_reference_binding.timeline_object_id,
                       session_id,
                       reference_history_session_version,
                       reference_history_project_version),
                   "historical media reference timeline lookup failed");
    require(historical_timeline_reference_ref.version_id == historical_reference_version,
            "historical media reference timeline lookup should preserve the original reference version");
    require(historical_timeline_reference_ref.display_name == "source",
            "historical media reference timeline lookup should preserve the original role");
    const AudioIdentityRef historical_project_timeline_reference_ref =
        require_ok(database.timeline_owner_ref_for_project(
                       clip_info.primary_media_reference_binding.timeline_object_id,
                       reference_history_project_version),
                   "historical project-scoped media reference timeline lookup failed");
    require(historical_project_timeline_reference_ref.version_id == historical_reference_version,
            "historical project-scoped media reference timeline lookup should preserve the original reference version");

    AudioExportRequest reference_history_export_request;
    reference_history_export_request.session_id = session_id;
    reference_history_export_request.version_id = reference_history_session_version;
    reference_history_export_request.project_version_id = reference_history_project_version;
    reference_history_export_request.destination_path =
        (root / "exports" / "reference_history.wav").string();
    reference_history_export_request.container = "wav";
    const AudioExportManifest historical_reference_manifest =
        require_ok(database.build_export_manifest(reference_history_export_request),
                   "historical reference export manifest build failed");
    require_ok(historical_reference_manifest.validate(),
               "historical reference export manifest model validation failed");
    require(require_manifest_member_version(historical_reference_manifest.media_reference_ids,
                                            historical_reference_manifest.media_reference_version_ids,
                                            reference_id,
                                            "historical media reference") ==
                historical_reference_version,
            "historical reference export manifest should preserve the original reference version");
    require(require_manifest_member_version(historical_reference_manifest.media_source_ids,
                                            historical_reference_manifest.media_source_version_ids,
                                            source_id,
                                            "historical source") == historical_source_version,
            "historical reference export manifest should preserve the original source version");
    require(std::find(historical_reference_manifest.media_source_ids.begin(),
                      historical_reference_manifest.media_source_ids.end(),
                      alternate_source_id) ==
                historical_reference_manifest.media_source_ids.end(),
            "historical reference export manifest should exclude the future alternate source");
    require(require_manifest_member_version(historical_reference_manifest.track_ids,
                                            historical_reference_manifest.track_version_ids,
                                            dialogue_track_id,
                                            "historical updated-order track") ==
                updated_track_version,
            "historical reference export manifest should preserve the track version current at that point");

    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "track/reference snapshot serialization failed");
    AudioProjectDatabase restored;
    require_ok(restored.deserialize_snapshot(snapshot_json),
               "track/reference snapshot restore failed");

    const AudioTrackVersionSnapshot restored_historical_track_snapshot =
        require_ok(restored.track_version_snapshot(dialogue_track_id, historical_track_version),
                   "restored historical track snapshot failed");
    require(restored_historical_track_snapshot.name == dialogue_track_info.name,
            "restored historical track snapshot should preserve the original name");
    require(restored_historical_track_snapshot.order == 0,
            "restored historical track snapshot should preserve the original order");
    const AudioMediaReferenceVersionSnapshot restored_historical_reference_snapshot =
        require_ok(restored.media_reference_version_snapshot(reference_id, historical_reference_version),
                   "restored historical media reference snapshot failed");
    require(restored_historical_reference_snapshot.media_source.object.id == source_id.raw(),
            "restored historical media reference snapshot should preserve the original source");
    require(restored_historical_reference_snapshot.media_source.version_id == historical_source_version,
            "restored historical media reference snapshot should preserve the original source version");
    require(restored_historical_reference_snapshot.role == "source",
            "restored historical media reference snapshot should preserve the original role");
    require(restored_historical_reference_snapshot.source_duration_samples == clip_info.duration_samples,
            "restored historical media reference snapshot should preserve the original duration");
    const AudioIdentityRef restored_historical_timeline_track_ref =
        require_ok(restored.timeline_owner_ref_for_project(
                       dialogue_track_info.timeline_binding.timeline_object_id,
                       track_history_project_version),
                   "restored historical project-scoped dialogue track timeline lookup failed");
    require(restored_historical_timeline_track_ref.version_id == historical_track_version,
            "restored historical project-scoped dialogue track timeline lookup should preserve the original track version");
    const AudioIdentityRef restored_historical_timeline_reference_ref =
        require_ok(restored.timeline_owner_ref_for_project(
                       clip_info.primary_media_reference_binding.timeline_object_id,
                       reference_history_project_version),
                   "restored historical project-scoped media reference timeline lookup failed");
    require(restored_historical_timeline_reference_ref.version_id == historical_reference_version,
            "restored historical project-scoped media reference timeline lookup should preserve the original reference version");
    const AudioMediaSourceVersionSnapshot restored_historical_alternate_source_snapshot =
        require_ok(restored.media_source_version_snapshot(alternate_source_id,
                                                         historical_alternate_source_version),
                   "restored historical alternate source snapshot failed");
    require(restored_historical_alternate_source_snapshot.references.empty(),
            "restored historical alternate source snapshot should preserve the pre-rebind membership");
    const AudioExportManifest restored_historical_reference_manifest =
        require_ok(restored.validate_formal_export_manifest(historical_reference_manifest),
                   "restored historical reference export manifest validation failed");
    require(require_manifest_member_version(restored_historical_reference_manifest.media_reference_ids,
                                            restored_historical_reference_manifest.media_reference_version_ids,
                                            reference_id,
                                            "restored historical media reference") ==
                historical_reference_version,
            "restored historical reference export manifest should preserve the original reference version");

    fs::remove_all(root, ec);
}

void assert_media_source_history_survives_formal_update() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_media_source_update_history_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Media Source History Project";
    project_info.owner = "audio-owner";
    project_info.notes = "media source update history smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.notes = "media source update history session";
    session_info.settings.name = "Media Source Update Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 0;
    session_info.settings.tempo_milli_bpm = 120000;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "Dialogue";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 1;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "source_update_take.wav";
    media_import.source_path = (root / "media" / "source_update_take.wav").string();
    media_import.conformed_path = (root / "cache" / "source_update_take.wav").string();
    media_import.sample_rate = 48000;
    media_import.channel_count = 2;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Stereo;
    media_import.total_samples = 192000;
    media_import.codec = "pcm_f32le";
    const std::string normalized_media_source_path = path::normalize(media_import.source_path);
    const std::string normalized_media_conformed_path = path::normalize(media_import.conformed_path);
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Media Source Update Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 12000;
    clip_info.duration_samples = 96000;
    clip_info.source_in_samples = 0;
    clip_info.rate_scalar = 1.0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");
    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId reference_id = clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "media source update smoke reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "media source update smoke source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "media source update smoke clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "media source update smoke track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "media source update smoke session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "media source update smoke project");

    const AudioVersionId historical_project_version =
        require_ok(database.project_ref(), "historical project ref failed").version_id;
    const AudioVersionId historical_session_version =
        require_ok(database.session_ref(session_id), "historical session ref failed").version_id;
    const AudioVersionId historical_track_version =
        require_ok(database.track_ref(track_id), "historical track ref failed").version_id;
    const AudioVersionId historical_clip_version =
        require_ok(database.clip_ref(clip_id), "historical clip ref failed").version_id;
    const AudioVersionId historical_reference_version =
        require_ok(database.media_reference_ref(reference_id), "historical reference ref failed").version_id;
    const AudioVersionId historical_source_version =
        require_ok(database.media_source_ref(source_id), "historical source ref failed").version_id;

    const AudioImportReceipt historical_receipt =
        require_ok(database.build_import_receipt(source_id, historical_source_version),
                   "historical import receipt failed");
    require_ok(database.validate_formal_import_receipt(historical_receipt),
               "historical import receipt formal validation failed");
    const AudioMediaSourceVersionSnapshot historical_source_snapshot =
        require_ok(database.media_source_version_snapshot(source_id, historical_source_version),
                   "historical media source snapshot failed");
    require(historical_source_snapshot.display_name == media_import.display_name,
            "historical media source snapshot should preserve the original display name");
    require(historical_source_snapshot.source_path == normalized_media_source_path,
            "historical media source snapshot should preserve the original source path");
    require(historical_source_snapshot.sample_rate == media_import.sample_rate,
            "historical media source snapshot should preserve the original sample rate");

    AudioMediaSourceUpdateInfo source_update;
    source_update.display_name = "source_update_take_conformed.flac";
    source_update.source_path = (root / "media" / "source_update_take_v2.flac").string();
    source_update.conformed_path = (root / "cache" / "source_update_take_v2.mono.flac").string();
    source_update.checksum = "updated-media-source-checksum";
    source_update.codec = "flac";
    source_update.origin = AudioMediaOrigin::ConformedFile;
    source_update.sample_rate = 96000;
    source_update.channel_count = 1;
    source_update.total_samples = 288000;
    source_update.sample_format = SampleFormat::S16P;
    source_update.channel_layout = AudioChannelLayout::Mono;
    source_update.author = "source-editor";
    source_update.note = "media source updated through the formal audio database";
    const std::string normalized_updated_source_path = path::normalize(*source_update.source_path);
    const std::string normalized_updated_conformed_path =
        path::normalize(*source_update.conformed_path);
    const AudioVersionId updated_source_version =
        require_ok(database.update_media_source(source_id, source_update), "media source update failed");
    require(updated_source_version != historical_source_version,
            "media source update should advance the source version");

    const auto* updated_source = database.find_media_source(source_id);
    require(updated_source != nullptr, "updated media source lookup failed");
    require(updated_source->display_name == *source_update.display_name,
            "updated media source should expose the new display name");
    require(updated_source->source_path == normalized_updated_source_path,
            "updated media source should expose the new source path");
    require(updated_source->conformed_path == normalized_updated_conformed_path,
            "updated media source should expose the new conformed path");
    require(updated_source->checksum == *source_update.checksum,
            "updated media source should expose the new checksum");
    require(updated_source->codec == *source_update.codec,
            "updated media source should expose the new codec");
    require(updated_source->origin == *source_update.origin,
            "updated media source should expose the new origin");
    require(updated_source->sample_rate == *source_update.sample_rate,
            "updated media source should expose the new sample rate");
    require(updated_source->channel_count == *source_update.channel_count,
            "updated media source should expose the new channel count");
    require(updated_source->total_samples == *source_update.total_samples,
            "updated media source should expose the new sample count");
    require(updated_source->sample_format == *source_update.sample_format,
            "updated media source should expose the new sample format");
    require(updated_source->channel_layout == *source_update.channel_layout,
            "updated media source should expose the new channel layout");

    const AudioIdentityRef live_source_ref =
        require_ok(database.media_source_ref(source_id), "live source ref after update failed");
    require(live_source_ref.version_id == updated_source_version,
            "live source ref should resolve to the updated source version");
    require(live_source_ref.display_name == *source_update.display_name,
            "live source ref should expose the updated source display name");
    require_reapproval_after_formal_edit(live_source_ref, "live source ref after update");

    const AudioMediaSourceVersionSnapshot live_source_snapshot =
        require_ok(database.media_source_version_snapshot(source_id),
                   "live media source snapshot after update failed");
    require(live_source_snapshot.display_name == *source_update.display_name,
            "live media source snapshot should expose the updated display name");
    require(live_source_snapshot.source_path == normalized_updated_source_path,
            "live media source snapshot should expose the updated source path");
    require(live_source_snapshot.conformed_path == normalized_updated_conformed_path,
            "live media source snapshot should expose the updated conformed path");
    require(live_source_snapshot.sample_rate == *source_update.sample_rate,
            "live media source snapshot should expose the updated sample rate");
    require(live_source_snapshot.channel_count == *source_update.channel_count,
            "live media source snapshot should expose the updated channel count");
    require(live_source_snapshot.sample_format == *source_update.sample_format,
            "live media source snapshot should expose the updated sample format");
    require(live_source_snapshot.channel_layout == *source_update.channel_layout,
            "live media source snapshot should expose the updated channel layout");

    const AudioFormatDescriptor live_source_format =
        require_ok(database.media_source_format(source_id), "live media source format failed");
    require(live_source_format.sample_rate == *source_update.sample_rate,
            "live media source format should expose the updated sample rate");
    require(live_source_format.channel_count == *source_update.channel_count,
            "live media source format should expose the updated channel count");
    require(live_source_format.sample_format == *source_update.sample_format,
            "live media source format should expose the updated sample format");
    require(live_source_format.channel_layout == *source_update.channel_layout,
            "live media source format should expose the updated channel layout");

    const AudioImportReceipt live_receipt =
        require_ok(database.build_import_receipt(source_id), "live import receipt after update failed");
    require(live_receipt.media_source.version_id == updated_source_version,
            "live import receipt should resolve to the updated source version");
    require(live_receipt.display_name == *source_update.display_name,
            "live import receipt should expose the updated display name");
    require(live_receipt.source_path == normalized_updated_source_path,
            "live import receipt should expose the updated source path");
    require(live_receipt.conformed_path == normalized_updated_conformed_path,
            "live import receipt should expose the updated conformed path");
    require(live_receipt.codec == *source_update.codec,
            "live import receipt should expose the updated codec");
    require(live_receipt.origin == *source_update.origin,
            "live import receipt should expose the updated origin");
    require(live_receipt.sample_rate == *source_update.sample_rate,
            "live import receipt should expose the updated sample rate");
    require(live_receipt.channel_count == *source_update.channel_count,
            "live import receipt should expose the updated channel count");
    require(live_receipt.total_samples == *source_update.total_samples,
            "live import receipt should expose the updated sample count");
    require(live_receipt.sample_format == *source_update.sample_format,
            "live import receipt should expose the updated sample format");
    require(live_receipt.channel_layout == *source_update.channel_layout,
            "live import receipt should expose the updated channel layout");
    require_ok(database.validate_formal_import_receipt(live_receipt),
               "live import receipt formal validation failed");

    const AudioImportReceipt live_receipt_by_asset =
        require_ok(database.build_import_receipt_for_project_asset(media_import.project_asset_id),
                   "live import receipt by project asset failed");
    require(live_receipt_by_asset.media_source.version_id == updated_source_version,
            "project asset receipt should resolve to the updated source version");
    require(live_receipt_by_asset.display_name == *source_update.display_name,
            "project asset receipt should expose the updated display name");

    const AudioIdentityRef live_reference_ref =
        require_ok(database.media_reference_ref(reference_id), "live reference ref after source update failed");
    require(live_reference_ref.version_id != historical_reference_version,
            "media source update should propagate a new media reference version");
    require_reapproval_after_formal_edit(live_reference_ref,
                                         "live reference ref after source update");
    const AudioIdentityRef live_clip_ref =
        require_ok(database.clip_ref(clip_id), "live clip ref after source update failed");
    require(live_clip_ref.version_id != historical_clip_version,
            "media source update should propagate a new clip version");
    require_reapproval_after_formal_edit(live_clip_ref, "live clip ref after source update");
    const AudioIdentityRef live_track_ref =
        require_ok(database.track_ref(track_id), "live track ref after source update failed");
    require(live_track_ref.version_id != historical_track_version,
            "media source update should propagate a new track version");
    require_reapproval_after_formal_edit(live_track_ref, "live track ref after source update");
    const AudioIdentityRef live_session_ref =
        require_ok(database.session_ref(session_id), "live session ref after source update failed");
    require(live_session_ref.version_id != historical_session_version,
            "media source update should propagate a new session version");
    require_reapproval_after_formal_edit(live_session_ref,
                                         "live session ref after source update");
    const AudioIdentityRef live_project_ref =
        require_ok(database.project_ref(), "live project ref after source update failed");
    require(live_project_ref.version_id != historical_project_version,
            "media source update should propagate a new project version");
    require_reapproval_after_formal_edit(live_project_ref,
                                         "live project ref after source update");

    AudioExportRequest live_export_request;
    live_export_request.session_id = session_id;
    live_export_request.destination_path = (root / "exports" / "media_source_live.wav").string();
    live_export_request.container = "wav";
    require_formal_export_blocked(database.build_export_manifest(live_export_request),
                                  "live media source export manifest before re-approval");

    AudioExportRequest historical_export_request;
    historical_export_request.session_id = session_id;
    historical_export_request.version_id = historical_session_version;
    historical_export_request.project_version_id = historical_project_version;
    historical_export_request.destination_path =
        (root / "exports" / "media_source_history.wav").string();
    historical_export_request.container = "wav";
    const AudioExportManifest historical_manifest =
        require_ok(database.build_export_manifest(historical_export_request),
                   "historical media source export manifest build failed");
    require_ok(historical_manifest.validate(),
               "historical media source export manifest model validation failed");
    require(require_manifest_member_version(historical_manifest.media_source_ids,
                                            historical_manifest.media_source_version_ids,
                                            source_id,
                                            "historical media source") == historical_source_version,
            "historical media source export manifest should preserve the original source version");
    require_ok(database.validate_formal_export_manifest(historical_manifest),
               "historical media source export manifest formal validation failed");

    const AudioMediaSourceVersionSnapshot historical_source_snapshot_after_update =
        require_ok(database.media_source_version_snapshot(source_id, historical_source_version),
                   "historical media source snapshot after update failed");
    require(historical_source_snapshot_after_update.display_name == media_import.display_name,
            "historical media source snapshot should preserve the original display name");
    require(historical_source_snapshot_after_update.source_path == normalized_media_source_path,
            "historical media source snapshot should preserve the original source path");
    require(historical_source_snapshot_after_update.conformed_path == normalized_media_conformed_path,
            "historical media source snapshot should preserve the original conformed path");
    require(historical_source_snapshot_after_update.codec == media_import.codec,
            "historical media source snapshot should preserve the original codec");
    require(historical_source_snapshot_after_update.sample_rate == media_import.sample_rate,
            "historical media source snapshot should preserve the original sample rate");
    require(historical_source_snapshot_after_update.channel_count == media_import.channel_count,
            "historical media source snapshot should preserve the original channel count");
    require(historical_source_snapshot_after_update.total_samples == media_import.total_samples,
            "historical media source snapshot should preserve the original sample count");

    const AudioImportReceipt historical_receipt_after_update =
        require_ok(database.build_import_receipt(source_id, historical_source_version),
                   "historical import receipt after update failed");
    require(historical_receipt_after_update.display_name == media_import.display_name,
            "historical import receipt should preserve the original display name");
    require(historical_receipt_after_update.source_path == normalized_media_source_path,
            "historical import receipt should preserve the original source path");
    require(historical_receipt_after_update.conformed_path == normalized_media_conformed_path,
            "historical import receipt should preserve the original conformed path");
    require(historical_receipt_after_update.codec == media_import.codec,
            "historical import receipt should preserve the original codec");
    require(historical_receipt_after_update.sample_rate == media_import.sample_rate,
            "historical import receipt should preserve the original sample rate");
    require(historical_receipt_after_update.channel_count == media_import.channel_count,
            "historical import receipt should preserve the original channel count");
    require_ok(database.validate_formal_import_receipt(historical_receipt_after_update),
               "historical import receipt after update formal validation failed");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "media source update smoke updated source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "media source update smoke updated reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "media source update smoke updated clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "media source update smoke updated track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "media source update smoke updated session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "media source update smoke updated project");

    const AudioExportManifest live_manifest =
        require_ok(database.build_export_manifest(live_export_request),
                   "live media source export manifest build failed");
    require_ok(live_manifest.validate(), "live media source export manifest model validation failed");
    require(require_manifest_member_version(live_manifest.media_source_ids,
                                            live_manifest.media_source_version_ids,
                                            source_id,
                                            "live media source") == updated_source_version,
            "live media source export manifest should use the updated source version");

    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "media source update snapshot serialization failed");
    AudioProjectDatabase restored;
    require_ok(restored.deserialize_snapshot(snapshot_json),
               "media source update snapshot restore failed");

    const AudioImportReceipt restored_live_receipt =
        require_ok(restored.validate_formal_import_receipt(live_receipt),
                   "restored live import receipt validation failed");
    require(restored_live_receipt.media_source.version_id == updated_source_version,
            "restored live import receipt should preserve the updated source version");
    const AudioImportReceipt restored_historical_receipt =
        require_ok(restored.validate_formal_import_receipt(historical_receipt_after_update),
                   "restored historical import receipt validation failed");
    require(restored_historical_receipt.media_source.version_id == historical_source_version,
            "restored historical import receipt should preserve the original source version");
    const AudioExportManifest restored_historical_manifest =
        require_ok(restored.validate_formal_export_manifest(historical_manifest),
                   "restored historical media source export manifest validation failed");
    require(require_manifest_member_version(restored_historical_manifest.media_source_ids,
                                            restored_historical_manifest.media_source_version_ids,
                                            source_id,
                                            "restored historical media source") ==
                historical_source_version,
            "restored historical media source export manifest should preserve the original source version");

    fs::remove_all(root, ec);
}

void assert_clip_history_survives_formal_updates() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_clip_update_history_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Clip History Project";
    project_info.owner = "audio-owner";
    project_info.notes = "clip update history smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.notes = "clip history session";
    session_info.settings.name = "Clip History Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 0;
    session_info.settings.tempo_milli_bpm = 120000;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "Dialogue";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 2;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec primary_media_import;
    primary_media_import.project_asset_id = StableId::generate();
    primary_media_import.display_name = "primary_take.wav";
    primary_media_import.source_path = (root / "media" / "primary_take.wav").string();
    primary_media_import.sample_rate = 48000;
    primary_media_import.channel_count = 2;
    primary_media_import.sample_format = SampleFormat::F32P;
    primary_media_import.channel_layout = AudioChannelLayout::Stereo;
    primary_media_import.total_samples = 192000;
    primary_media_import.codec = "pcm_f32le";
    const AudioMediaSourceId primary_source_id =
        require_ok(database.import_media(primary_media_import), "primary media import failed");

    AudioClipCreateInfo target_clip_info;
    target_clip_info.session_id = session_id;
    target_clip_info.track_id = track_id;
    target_clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    target_clip_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    target_clip_info.name = "Target Clip";
    target_clip_info.media_source_id = primary_source_id;
    target_clip_info.timeline_start_samples = 96000;
    target_clip_info.duration_samples = 48000;
    target_clip_info.source_in_samples = 0;
    target_clip_info.rate_scalar = 1.0;
    target_clip_info.locked_to_picture = true;
    const AudioClipId target_clip_id =
        require_ok(database.create_clip(target_clip_info), "target clip creation failed");

    const auto* target_clip = database.find_clip(target_clip_id);
    require(target_clip != nullptr, "target clip lookup failed");
    const AudioMediaReferenceId original_primary_reference_id = target_clip->primary_media_reference_id;

    AudioMediaImportSpec alternate_media_import;
    alternate_media_import.project_asset_id = StableId::generate();
    alternate_media_import.display_name = "alternate_take.wav";
    alternate_media_import.source_path = (root / "media" / "alternate_take.wav").string();
    alternate_media_import.sample_rate = 48000;
    alternate_media_import.channel_count = 2;
    alternate_media_import.sample_format = SampleFormat::F32P;
    alternate_media_import.channel_layout = AudioChannelLayout::Stereo;
    alternate_media_import.total_samples = 192000;
    alternate_media_import.codec = "pcm_f32le";
    const AudioMediaSourceId alternate_source_id =
        require_ok(database.import_media(alternate_media_import), "alternate media import failed");

    AudioMediaReferenceCreateInfo alternate_reference_info;
    alternate_reference_info.session_id = session_id;
    alternate_reference_info.track_id = track_id;
    alternate_reference_info.clip_id = target_clip_id;
    alternate_reference_info.media_source_id = alternate_source_id;
    alternate_reference_info.timeline_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    alternate_reference_info.role = "alternate_take";
    alternate_reference_info.source_in_samples = 12000;
    alternate_reference_info.source_duration_samples = 48000;
    alternate_reference_info.rate_scalar = 1.0;
    alternate_reference_info.preserve_pitch = false;
    const AudioMediaReferenceId alternate_reference_id =
        require_ok(database.create_media_reference(alternate_reference_info),
                   "alternate media reference creation failed");

    AudioMediaImportSpec anchor_media_import;
    anchor_media_import.project_asset_id = StableId::generate();
    anchor_media_import.display_name = "anchor_take.wav";
    anchor_media_import.source_path = (root / "media" / "anchor_take.wav").string();
    anchor_media_import.sample_rate = 48000;
    anchor_media_import.channel_count = 2;
    anchor_media_import.sample_format = SampleFormat::F32P;
    anchor_media_import.channel_layout = AudioChannelLayout::Stereo;
    anchor_media_import.total_samples = 192000;
    anchor_media_import.codec = "pcm_f32le";
    const AudioMediaSourceId anchor_source_id =
        require_ok(database.import_media(anchor_media_import), "anchor media import failed");

    AudioClipCreateInfo anchor_clip_info;
    anchor_clip_info.session_id = session_id;
    anchor_clip_info.track_id = track_id;
    anchor_clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    anchor_clip_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    anchor_clip_info.name = "Anchor Clip";
    anchor_clip_info.media_source_id = anchor_source_id;
    anchor_clip_info.timeline_start_samples = 24000;
    anchor_clip_info.duration_samples = 24000;
    anchor_clip_info.source_in_samples = 0;
    anchor_clip_info.rate_scalar = 1.0;
    const AudioClipId anchor_clip_id =
        require_ok(database.create_clip(anchor_clip_info), "anchor clip creation failed");

    const auto* anchor_clip = database.find_clip(anchor_clip_id);
    require(anchor_clip != nullptr, "anchor clip lookup failed");
    const AudioMediaReferenceId anchor_reference_id = anchor_clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, original_primary_reference_id.raw()},
                              "clip update smoke original primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, alternate_reference_id.raw()},
                              "clip update smoke alternate reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, anchor_reference_id.raw()},
                              "clip update smoke anchor reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, primary_source_id.raw()},
                              "clip update smoke primary source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, alternate_source_id.raw()},
                              "clip update smoke alternate source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, anchor_source_id.raw()},
                              "clip update smoke anchor source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, target_clip_id.raw()},
                              "clip update smoke target clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, anchor_clip_id.raw()},
                              "clip update smoke anchor clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "clip update smoke track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "clip update smoke session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "clip update smoke project");

    const AudioVersionId historical_project_version =
        require_ok(database.project_ref(), "historical project ref failed").version_id;
    const AudioVersionId historical_session_version =
        require_ok(database.session_ref(session_id), "historical session ref failed").version_id;
    const AudioVersionId historical_track_version =
        require_ok(database.track_ref(track_id), "historical track ref failed").version_id;
    const AudioVersionId historical_target_clip_version =
        require_ok(database.clip_ref(target_clip_id), "historical target clip ref failed").version_id;
    const AudioVersionId historical_anchor_clip_version =
        require_ok(database.clip_ref(anchor_clip_id), "historical anchor clip ref failed").version_id;

    const AudioTrackVersionSnapshot historical_track_snapshot =
        require_ok(database.track_version_snapshot(track_id, historical_track_version),
                   "historical track snapshot before clip update failed");
    require(historical_track_snapshot.clips.size() == 2,
            "historical track snapshot should contain two clips before update");
    require(historical_track_snapshot.clips[0].object.id == anchor_clip_id.raw(),
            "historical track snapshot should keep anchor clip first");
    require(historical_track_snapshot.clips[1].object.id == target_clip_id.raw(),
            "historical track snapshot should keep target clip second");

    AudioClipUpdateInfo clip_update;
    clip_update.name = "Target Clip Alt";
    clip_update.timeline_start_samples = 0;
    clip_update.duration_samples = 36000;
    clip_update.locked_to_picture = false;
    clip_update.primary_media_reference_id = alternate_reference_id;
    clip_update.author = "clip-editor";
    clip_update.note = "clip moved and alternate take selected";
    const AudioVersionId updated_target_clip_version =
        require_ok(database.update_clip(target_clip_id, clip_update), "clip update failed");
    require(updated_target_clip_version != historical_target_clip_version,
            "clip update should advance the clip version");

    const auto* updated_target_clip = database.find_clip(target_clip_id);
    require(updated_target_clip != nullptr, "updated target clip lookup failed");
    require(updated_target_clip->name == *clip_update.name,
            "updated target clip should expose the new name");
    require(updated_target_clip->timeline_start_samples == *clip_update.timeline_start_samples,
            "updated target clip should expose the new timeline start");
    require(updated_target_clip->duration_samples == *clip_update.duration_samples,
            "updated target clip should expose the new duration");
    require(updated_target_clip->locked_to_picture == *clip_update.locked_to_picture,
            "updated target clip should expose the new picture lock");
    require(updated_target_clip->primary_media_reference_id == alternate_reference_id,
            "updated target clip should expose the selected alternate primary reference");

    const AudioIdentityRef live_target_clip_ref =
        require_ok(database.clip_ref(target_clip_id), "live clip ref after clip update failed");
    require(live_target_clip_ref.version_id == updated_target_clip_version,
            "live clip ref should resolve to the updated clip version");
    require(live_target_clip_ref.display_name == *clip_update.name,
            "live clip ref should expose the updated clip name");
    require_reapproval_after_formal_edit(live_target_clip_ref, "live clip ref after clip update");

    const AudioTrackVersionSnapshot live_track_snapshot =
        require_ok(database.track_version_snapshot(track_id), "live track snapshot after clip update failed");
    require(live_track_snapshot.clips.size() == 2,
            "live track snapshot should still contain two clips after update");
    require(live_track_snapshot.clips[0].object.id == target_clip_id.raw(),
            "live track snapshot should move the target clip to the first slot");
    require(live_track_snapshot.clips[1].object.id == anchor_clip_id.raw(),
            "live track snapshot should move the anchor clip to the second slot");
    require(live_track_snapshot.clips[0].version_id == updated_target_clip_version,
            "live track snapshot should point at the updated clip version");
    require(live_track_snapshot.clips[1].version_id == historical_anchor_clip_version,
            "live track snapshot should preserve the anchor clip version");

    const AudioIdentityRef live_session_ref =
        require_ok(database.session_ref(session_id), "live session ref after clip update failed");
    require(live_session_ref.version_id != historical_session_version,
            "clip update should propagate a new session version");
    require_reapproval_after_formal_edit(live_session_ref, "live session ref after clip update");
    const AudioIdentityRef live_project_ref =
        require_ok(database.project_ref(), "live project ref after clip update failed");
    require(live_project_ref.version_id != historical_project_version,
            "clip update should propagate a new project version");
    require_reapproval_after_formal_edit(live_project_ref, "live project ref after clip update");

    const AudioClipVersionSnapshot live_target_clip_snapshot =
        require_ok(database.clip_version_snapshot(target_clip_id), "live clip snapshot after clip update failed");
    require(live_target_clip_snapshot.name == *clip_update.name,
            "live clip snapshot should expose the updated clip name");
    require(live_target_clip_snapshot.timeline_start_samples == *clip_update.timeline_start_samples,
            "live clip snapshot should expose the updated timeline start");
    require(live_target_clip_snapshot.duration_samples == *clip_update.duration_samples,
            "live clip snapshot should expose the updated duration");
    require(!live_target_clip_snapshot.locked_to_picture,
            "live clip snapshot should expose the updated picture lock");
    require(live_target_clip_snapshot.primary_media_reference.object.id == alternate_reference_id.raw(),
            "live clip snapshot should point at the selected alternate primary reference");

    const AudioClipVersionSnapshot historical_target_clip_snapshot =
        require_ok(database.clip_version_snapshot(target_clip_id, historical_target_clip_version),
                   "historical target clip snapshot after update failed");
    require(historical_target_clip_snapshot.name == target_clip_info.name,
            "historical target clip snapshot should preserve the original name");
    require(historical_target_clip_snapshot.timeline_start_samples == target_clip_info.timeline_start_samples,
            "historical target clip snapshot should preserve the original timeline start");
    require(historical_target_clip_snapshot.duration_samples == target_clip_info.duration_samples,
            "historical target clip snapshot should preserve the original duration");
    require(historical_target_clip_snapshot.locked_to_picture == target_clip_info.locked_to_picture,
            "historical target clip snapshot should preserve the original picture lock");
    require(historical_target_clip_snapshot.primary_media_reference.object.id ==
                original_primary_reference_id.raw(),
            "historical target clip snapshot should preserve the original primary reference selection");

    const AudioSessionIdentityGraph historical_session_graph =
        require_ok(database.build_session_identity_graph_for_project(session_id,
                                                                     historical_session_version,
                                                                     historical_project_version,
                                                                     false),
                   "historical session graph after clip update failed");
    require(historical_session_graph.tracks.size() == 1,
            "historical session graph should still contain one track");
    require(historical_session_graph.tracks.front().clips.size() == 2,
            "historical session graph should still contain two clips");
    require(historical_session_graph.tracks.front().clips[0].clip.object.id == anchor_clip_id.raw(),
            "historical session graph should keep the anchor clip first");
    require(historical_session_graph.tracks.front().clips[1].clip.object.id == target_clip_id.raw(),
            "historical session graph should keep the target clip second");
    require(historical_session_graph.tracks.front().clips[1].clip.version_id ==
                historical_target_clip_version,
            "historical session graph should preserve the original target clip version");
    require(historical_session_graph.tracks.front().clips[1].media_references.size() == 1,
            "historical session graph should keep the original single selected media reference");
    require(historical_session_graph.tracks.front().clips[1].media_references.front().object.id ==
                original_primary_reference_id.raw(),
            "historical session graph should preserve the original primary reference selection");

    AudioExportRequest live_export_request;
    live_export_request.session_id = session_id;
    live_export_request.destination_path = (root / "exports" / "clip_live.wav").string();
    live_export_request.container = "wav";
    require_formal_export_blocked(database.build_export_manifest(live_export_request),
                                  "live clip export manifest before re-approval");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, target_clip_id.raw()},
                              "clip update smoke updated target clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "clip update smoke updated track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "clip update smoke updated session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "clip update smoke updated project");

    const AudioExportManifest live_manifest = require_ok(database.build_export_manifest(live_export_request),
                                                         "live clip export manifest build failed");
    require_ok(live_manifest.validate(), "live clip export manifest model validation failed");
    require(std::find(live_manifest.media_reference_ids.begin(),
                      live_manifest.media_reference_ids.end(),
                      alternate_reference_id) != live_manifest.media_reference_ids.end(),
            "live clip export manifest should select the alternate primary reference");
    require(std::find(live_manifest.media_reference_ids.begin(),
                      live_manifest.media_reference_ids.end(),
                      original_primary_reference_id) == live_manifest.media_reference_ids.end(),
            "live clip export manifest should drop the superseded primary reference");
    require(std::find(live_manifest.media_source_ids.begin(),
                      live_manifest.media_source_ids.end(),
                      alternate_source_id) != live_manifest.media_source_ids.end(),
            "live clip export manifest should select the alternate primary source");
    require(std::find(live_manifest.media_source_ids.begin(),
                      live_manifest.media_source_ids.end(),
                      primary_source_id) == live_manifest.media_source_ids.end(),
            "live clip export manifest should drop the superseded primary source");

    AudioExportRequest historical_export_request;
    historical_export_request.session_id = session_id;
    historical_export_request.version_id = historical_session_version;
    historical_export_request.project_version_id = historical_project_version;
    historical_export_request.destination_path = (root / "exports" / "clip_history.wav").string();
    historical_export_request.container = "wav";
    const AudioExportManifest historical_manifest =
        require_ok(database.build_export_manifest(historical_export_request),
                   "historical clip export manifest build failed");
    require_ok(historical_manifest.validate(), "historical clip export manifest model validation failed");
    require(std::find(historical_manifest.media_reference_ids.begin(),
                      historical_manifest.media_reference_ids.end(),
                      original_primary_reference_id) != historical_manifest.media_reference_ids.end(),
            "historical clip export manifest should preserve the original primary reference");
    require(std::find(historical_manifest.media_reference_ids.begin(),
                      historical_manifest.media_reference_ids.end(),
                      alternate_reference_id) == historical_manifest.media_reference_ids.end(),
            "historical clip export manifest should exclude the future alternate primary reference");
    require(require_manifest_member_version(historical_manifest.clip_ids,
                                            historical_manifest.clip_version_ids,
                                            target_clip_id,
                                            "historical target clip") == historical_target_clip_version,
            "historical clip export manifest should preserve the original target clip version");
    require_ok(database.validate_formal_export_manifest(historical_manifest),
               "historical clip export manifest formal validation failed");

    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "clip update snapshot serialization failed");
    AudioProjectDatabase restored;
    require_ok(restored.deserialize_snapshot(snapshot_json), "clip update snapshot restore failed");

    const AudioClipVersionSnapshot restored_historical_target_clip_snapshot =
        require_ok(restored.clip_version_snapshot(target_clip_id, historical_target_clip_version),
                   "restored historical target clip snapshot failed");
    require(restored_historical_target_clip_snapshot.name == target_clip_info.name,
            "restored historical target clip snapshot should preserve the original name");
    require(restored_historical_target_clip_snapshot.primary_media_reference.object.id ==
                original_primary_reference_id.raw(),
            "restored historical target clip snapshot should preserve the original primary reference");
    const AudioExportManifest restored_historical_manifest =
        require_ok(restored.validate_formal_export_manifest(historical_manifest),
                   "restored historical clip export manifest validation failed");
    require(std::find(restored_historical_manifest.media_reference_ids.begin(),
                      restored_historical_manifest.media_reference_ids.end(),
                      original_primary_reference_id) !=
                restored_historical_manifest.media_reference_ids.end(),
            "restored historical clip export manifest should preserve the original primary reference");
    require(std::find(restored_historical_manifest.media_reference_ids.begin(),
                      restored_historical_manifest.media_reference_ids.end(),
                      alternate_reference_id) ==
                restored_historical_manifest.media_reference_ids.end(),
            "restored historical clip export manifest should exclude the future alternate primary reference");

    fs::remove_all(root, ec);
}

void assert_clip_atomic_primary_reference_update_survives_history() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_clip_atomic_primary_reference_update_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Atomic Clip Update";
    project_info.owner = "audio-owner";
    project_info.notes = "atomic clip primary media reference update smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.notes = "atomic clip update session";
    session_info.settings.name = "Atomic Session";
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "Atomic Dialogue";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 1;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec primary_media_import;
    primary_media_import.project_asset_id = StableId::generate();
    primary_media_import.display_name = "atomic_primary_take.wav";
    primary_media_import.source_path = (root / "media" / "atomic_primary_take.wav").string();
    primary_media_import.sample_rate = 48000;
    primary_media_import.channel_count = 1;
    primary_media_import.sample_format = SampleFormat::F32P;
    primary_media_import.channel_layout = AudioChannelLayout::Mono;
    primary_media_import.total_samples = 192000;
    primary_media_import.codec = "pcm_f32le";
    const AudioMediaSourceId primary_source_id =
        require_ok(database.import_media(primary_media_import), "primary media import failed");

    AudioMediaImportSpec alternate_media_import = primary_media_import;
    alternate_media_import.project_asset_id = StableId::generate();
    alternate_media_import.display_name = "atomic_alternate_take.wav";
    alternate_media_import.source_path = (root / "media" / "atomic_alternate_take.wav").string();
    alternate_media_import.total_samples = 288000;
    const AudioMediaSourceId alternate_source_id =
        require_ok(database.import_media(alternate_media_import), "alternate media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Atomic Clip";
    clip_info.media_source_id = primary_source_id;
    clip_info.timeline_start_samples = 24000;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 1024;
    clip_info.rate_scalar = 1.0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");

    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId primary_reference_id = clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, primary_reference_id.raw()},
                              "atomic clip update primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, primary_source_id.raw()},
                              "atomic clip update primary source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, alternate_source_id.raw()},
                              "atomic clip update alternate source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "atomic clip update clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "atomic clip update track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "atomic clip update session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "atomic clip update project");

    const AudioVersionId historical_project_version =
        require_ok(database.project_ref(), "historical project ref failed").version_id;
    const AudioVersionId historical_session_version =
        require_ok(database.session_ref(session_id), "historical session ref failed").version_id;
    const AudioVersionId historical_clip_version =
        require_ok(database.clip_ref(clip_id), "historical clip ref failed").version_id;
    const AudioVersionId historical_reference_version =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "historical media reference ref failed")
            .version_id;

    AudioClipUpdateInfo clip_update;
    clip_update.name = "Atomic Clip Alt";
    clip_update.timeline_start_samples = 12000;
    clip_update.duration_samples = 72000;
    clip_update.locked_to_picture = false;
    clip_update.primary_media_source_id = alternate_source_id;
    clip_update.primary_source_in_samples = 4096;
    clip_update.primary_source_duration_samples = 0;
    clip_update.primary_rate_scalar = 0.5;
    clip_update.primary_preserve_pitch = true;
    clip_update.author = "clip-editor";
    clip_update.note = "clip body and primary source updated atomically";
    const AudioVersionId updated_clip_version =
        require_ok(database.update_clip(clip_id, clip_update), "atomic clip update failed");
    require(updated_clip_version != historical_clip_version,
            "atomic clip update should advance the clip version");

    const auto* updated_clip = database.find_clip(clip_id);
    require(updated_clip != nullptr, "updated clip lookup failed");
    require(updated_clip->name == *clip_update.name, "updated clip should expose the new name");
    require(updated_clip->timeline_start_samples == *clip_update.timeline_start_samples,
            "updated clip should expose the new timeline start");
    require(updated_clip->duration_samples == *clip_update.duration_samples,
            "updated clip should expose the new duration");
    require(updated_clip->locked_to_picture == *clip_update.locked_to_picture,
            "updated clip should expose the updated picture lock");
    require(updated_clip->primary_media_reference_id == primary_reference_id,
            "atomic clip update should preserve the primary media reference object");

    const auto* updated_reference = database.find_media_reference(primary_reference_id);
    require(updated_reference != nullptr, "updated primary media reference lookup failed");
    require(updated_reference->media_source_id == alternate_source_id,
            "atomic clip update should retarget the primary media reference source");
    require(updated_reference->source_in_samples == *clip_update.primary_source_in_samples,
            "atomic clip update should preserve the new primary source in point");
    require(updated_reference->source_duration_samples == *clip_update.duration_samples,
            "atomic clip update should default the primary source duration to the updated clip duration");
    require(updated_reference->rate_scalar == *clip_update.primary_rate_scalar,
            "atomic clip update should preserve the new primary playback rate");
    require(updated_reference->preserve_pitch == *clip_update.primary_preserve_pitch,
            "atomic clip update should preserve the new primary preserve-pitch flag");

    const AudioIdentityRef live_clip_ref =
        require_ok(database.clip_ref(clip_id), "live clip ref after atomic update failed");
    require(live_clip_ref.version_id == updated_clip_version,
            "live clip ref should resolve to the updated clip version");
    require_reapproval_after_formal_edit(live_clip_ref, "live clip ref after atomic update");

    const AudioIdentityRef live_reference_ref =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "live media reference ref after atomic update failed");
    require(live_reference_ref.version_id != historical_reference_version,
            "atomic clip update should advance the primary media reference version");
    require_reapproval_after_formal_edit(live_reference_ref,
                                         "live media reference ref after atomic update");

    const AudioClipVersionSnapshot live_clip_snapshot =
        require_ok(database.clip_version_snapshot(clip_id), "live clip snapshot after atomic update failed");
    require(live_clip_snapshot.name == *clip_update.name,
            "live clip snapshot should expose the updated clip name");
    require(live_clip_snapshot.timeline_start_samples == *clip_update.timeline_start_samples,
            "live clip snapshot should expose the updated timeline start");
    require(live_clip_snapshot.duration_samples == *clip_update.duration_samples,
            "live clip snapshot should expose the updated duration");
    require(live_clip_snapshot.primary_media_reference.object.id == primary_reference_id.raw(),
            "live clip snapshot should still point at the same primary media reference object");
    require(live_clip_snapshot.primary_media_reference.version_id == live_reference_ref.version_id,
            "live clip snapshot should advance to the updated primary media reference version");

    const AudioMediaReferenceVersionSnapshot live_reference_snapshot =
        require_ok(database.media_reference_version_snapshot(primary_reference_id),
                   "live media reference snapshot after atomic update failed");
    require(live_reference_snapshot.media_source.object.id == alternate_source_id.raw(),
            "live media reference snapshot should point at the alternate source");
    require(live_reference_snapshot.source_in_samples == *clip_update.primary_source_in_samples,
            "live media reference snapshot should expose the updated source in point");
    require(live_reference_snapshot.source_duration_samples == *clip_update.duration_samples,
            "live media reference snapshot should expose the updated source duration");
    require(live_reference_snapshot.rate_scalar == *clip_update.primary_rate_scalar,
            "live media reference snapshot should expose the updated rate scalar");
    require(live_reference_snapshot.preserve_pitch == *clip_update.primary_preserve_pitch,
            "live media reference snapshot should expose the updated preserve-pitch flag");

    const AudioClipVersionSnapshot historical_clip_snapshot =
        require_ok(database.clip_version_snapshot(clip_id, historical_clip_version),
                   "historical clip snapshot after atomic update failed");
    require(historical_clip_snapshot.name == clip_info.name,
            "historical clip snapshot should preserve the original clip name");
    require(historical_clip_snapshot.timeline_start_samples == clip_info.timeline_start_samples,
            "historical clip snapshot should preserve the original timeline start");
    require(historical_clip_snapshot.duration_samples == clip_info.duration_samples,
            "historical clip snapshot should preserve the original duration");
    require(historical_clip_snapshot.primary_media_reference.object.id == primary_reference_id.raw(),
            "historical clip snapshot should preserve the original primary media reference object");
    require(historical_clip_snapshot.primary_media_reference.version_id == historical_reference_version,
            "historical clip snapshot should preserve the original primary media reference version");

    const AudioMediaReferenceVersionSnapshot historical_reference_snapshot =
        require_ok(database.media_reference_version_snapshot(primary_reference_id,
                                                            historical_reference_version),
                   "historical media reference snapshot after atomic update failed");
    require(historical_reference_snapshot.media_source.object.id == primary_source_id.raw(),
            "historical media reference snapshot should preserve the original source");
    require(historical_reference_snapshot.source_in_samples == clip_info.source_in_samples,
            "historical media reference snapshot should preserve the original source in point");
    require(historical_reference_snapshot.source_duration_samples == clip_info.duration_samples,
            "historical media reference snapshot should preserve the original source duration");
    require(historical_reference_snapshot.rate_scalar == clip_info.rate_scalar,
            "historical media reference snapshot should preserve the original rate scalar");
    require(!historical_reference_snapshot.preserve_pitch,
            "historical media reference snapshot should preserve the original preserve-pitch flag");

    AudioExportRequest live_export_request;
    live_export_request.session_id = session_id;
    live_export_request.destination_path = (root / "exports" / "atomic_live.wav").string();
    live_export_request.container = "wav";
    require_formal_export_blocked(database.build_export_manifest(live_export_request),
                                  "atomic live export manifest before re-approval");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, primary_reference_id.raw()},
                              "atomic clip update updated primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "atomic clip update updated clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "atomic clip update updated track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "atomic clip update updated session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "atomic clip update updated project");

    const AudioExportManifest live_manifest =
        require_ok(database.build_export_manifest(live_export_request),
                   "atomic live export manifest build failed");
    require_ok(live_manifest.validate(), "atomic live export manifest validation failed");
    require(require_manifest_member_version(live_manifest.clip_ids,
                                            live_manifest.clip_version_ids,
                                            clip_id,
                                            "atomic live clip") == updated_clip_version,
            "atomic live export manifest should preserve the updated clip version");
    require(require_manifest_member_version(live_manifest.media_reference_ids,
                                            live_manifest.media_reference_version_ids,
                                            primary_reference_id,
                                            "atomic live primary reference") ==
                live_reference_ref.version_id,
            "atomic live export manifest should preserve the updated primary media reference version");
    require(std::find(live_manifest.media_source_ids.begin(),
                      live_manifest.media_source_ids.end(),
                      alternate_source_id) != live_manifest.media_source_ids.end(),
            "atomic live export manifest should select the alternate source");
    require(std::find(live_manifest.media_source_ids.begin(),
                      live_manifest.media_source_ids.end(),
                      primary_source_id) == live_manifest.media_source_ids.end(),
            "atomic live export manifest should drop the superseded source");

    AudioExportRequest historical_export_request;
    historical_export_request.session_id = session_id;
    historical_export_request.version_id = historical_session_version;
    historical_export_request.project_version_id = historical_project_version;
    historical_export_request.destination_path = (root / "exports" / "atomic_history.wav").string();
    historical_export_request.container = "wav";
    const AudioExportManifest historical_manifest =
        require_ok(database.build_export_manifest(historical_export_request),
                   "atomic historical export manifest build failed");
    require_ok(historical_manifest.validate(), "atomic historical export manifest validation failed");
    require(require_manifest_member_version(historical_manifest.clip_ids,
                                            historical_manifest.clip_version_ids,
                                            clip_id,
                                            "atomic historical clip") == historical_clip_version,
            "atomic historical export manifest should preserve the original clip version");
    require(require_manifest_member_version(historical_manifest.media_reference_ids,
                                            historical_manifest.media_reference_version_ids,
                                            primary_reference_id,
                                            "atomic historical primary reference") ==
                historical_reference_version,
            "atomic historical export manifest should preserve the original media reference version");
    require(std::find(historical_manifest.media_source_ids.begin(),
                      historical_manifest.media_source_ids.end(),
                      primary_source_id) != historical_manifest.media_source_ids.end(),
            "atomic historical export manifest should preserve the original source");
    require(std::find(historical_manifest.media_source_ids.begin(),
                      historical_manifest.media_source_ids.end(),
                      alternate_source_id) == historical_manifest.media_source_ids.end(),
            "atomic historical export manifest should exclude the future alternate source");
    require_ok(database.validate_formal_export_manifest(historical_manifest),
               "atomic historical export manifest formal validation failed");

    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "atomic clip update snapshot serialization failed");
    AudioProjectDatabase restored;
    require_ok(restored.deserialize_snapshot(snapshot_json),
               "atomic clip update snapshot restore failed");

    const AudioMediaReferenceVersionSnapshot restored_historical_reference_snapshot =
        require_ok(restored.media_reference_version_snapshot(primary_reference_id,
                                                            historical_reference_version),
                   "restored historical media reference snapshot after atomic update failed");
    require(restored_historical_reference_snapshot.media_source.object.id == primary_source_id.raw(),
            "restored historical media reference snapshot should preserve the original source");
    const AudioExportManifest restored_historical_manifest =
        require_ok(restored.validate_formal_export_manifest(historical_manifest),
                   "restored atomic historical export manifest validation failed");
    require(std::find(restored_historical_manifest.media_source_ids.begin(),
                      restored_historical_manifest.media_source_ids.end(),
                      primary_source_id) != restored_historical_manifest.media_source_ids.end(),
            "restored atomic historical export manifest should preserve the original source");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_session_version_identity_survives_session_update();
        assert_project_history_survives_formal_update();
        assert_track_and_media_reference_history_survives_formal_updates();
        assert_media_source_history_survives_formal_update();
        assert_clip_history_survives_formal_updates();
        assert_clip_atomic_primary_reference_update_survives_history();
        std::cout << "audio_project_session_update_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
