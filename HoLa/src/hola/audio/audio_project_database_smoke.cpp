#include "hola/audio/audio_project_database.h"
#include "hola/audio/audio_project_model_internal.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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
std::string json_id_array(const std::vector<Id>& ids) {
    std::string json = "[";
    for (size_t index = 0; index < ids.size(); ++index) {
        if (index > 0) {
            json += ",";
        }
        json += "\"" + ids[index].to_string() + "\"";
    }
    json += "]";
    return json;
}

template <typename Id>
std::string reversed_json_id_array(const std::vector<Id>& ids) {
    std::vector<Id> reversed = ids;
    std::reverse(reversed.begin(), reversed.end());
    return json_id_array(reversed);
}

std::string replace_first_after(std::string text,
                                const std::string& anchor,
                                const std::string& from,
                                const std::string& to) {
    const size_t anchor_pos = text.find(anchor);
    if (anchor_pos == std::string::npos) {
        fail("snapshot replacement anchor not found: " + anchor);
    }
    const size_t target_pos = text.find(from, anchor_pos);
    if (target_pos == std::string::npos) {
        fail("snapshot replacement target not found after anchor: " + from);
    }
    text.replace(target_pos, from.size(), to);
    return text;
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

void require_formal_export_blocked(Result<AudioExportManifest> result, const std::string& label) {
    require(!result.ok(), label + " should be rejected until the formal project scope is approved");
    require(result.error().code() == StatusCode::FailedPrecondition,
            label + " should fail with failed-precondition");
}

void require_same_manifest_registry_order(const AudioExportManifest& actual,
                                          const AudioExportManifest& expected,
                                          const std::string& label) {
    require(actual.request.id == expected.request.id, label + " export id mismatch");
    require(actual.database_id == expected.database_id, label + " database id mismatch");
    require(actual.request.project_version_id == expected.request.project_version_id,
            label + " request project version mismatch");
    require(actual.project_version_id == expected.project_version_id,
            label + " project version mismatch");
    require(actual.request.destination_path == expected.request.destination_path,
            label + " destination mismatch");
    require(actual.request.include_all_media_references == expected.request.include_all_media_references,
            label + " media inclusion mismatch");
    require(actual.track_ids == expected.track_ids, label + " track registry mismatch");
    require(actual.track_version_ids == expected.track_version_ids,
            label + " track version registry mismatch");
    require(actual.clip_ids == expected.clip_ids, label + " clip registry mismatch");
    require(actual.clip_version_ids == expected.clip_version_ids,
            label + " clip version registry mismatch");
    require(actual.media_reference_ids == expected.media_reference_ids,
            label + " media reference registry mismatch");
    require(actual.media_reference_version_ids == expected.media_reference_version_ids,
            label + " media reference version registry mismatch");
    require(actual.media_source_ids == expected.media_source_ids,
            label + " media source registry mismatch");
    require(actual.media_source_version_ids == expected.media_source_version_ids,
            label + " media source version registry mismatch");
}

void assert_formal_audio_project_database() {
    const fs::path root = fs::temp_directory_path() / "hola_audio_project_database_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Audio Formal Project";
    project_info.owner = "audio-owner";
    project_info.notes = "formal audio project database smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");
    require_ok(database.validate(), "project validation failed after initialization");
    const AudioIdentityRef initial_project_ref =
        require_ok(database.project_ref(), "initial project ref failed");
    require(initial_project_ref.display_name == project_info.name,
            "initial project ref should expose the formal project name");
    const AudioProjectVersionSnapshot initial_project_snapshot =
        require_ok(database.project_version_snapshot(), "initial project snapshot failed");
    require(initial_project_snapshot.name == project_info.name,
            "initial project snapshot should preserve the formal project name");
    require(initial_project_snapshot.owner == project_info.owner,
            "initial project snapshot should preserve the formal project owner");
    require(initial_project_snapshot.notes == project_info.notes,
            "initial project snapshot should preserve the formal project notes");
    require(initial_project_snapshot.governance.require_formal_object_export ==
                project_info.rules.require_formal_object_export,
            "initial project snapshot should preserve the formal governance rules");

    const AudioTimelineBinding session_binding = make_binding(AudioTimelineObjectKind::Session);
    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = session_binding;
    session_info.owner = "session-owner";
    session_info.notes = "main mix session";
    session_info.settings.name = "Mix Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 0;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    const AudioTimelineBinding track_binding = make_binding(AudioTimelineObjectKind::Track);
    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = track_binding;
    track_info.name = "DX 1";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 1;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioTrackCreateInfo duplicate_track = track_info;
    duplicate_track.name = "Duplicate Binding";
    auto duplicate_track_res = database.create_track(duplicate_track);
    require(!duplicate_track_res.ok(), "duplicate timeline binding should be rejected");
    require(duplicate_track_res.error().code() == StatusCode::AlreadyExists,
            "duplicate timeline binding should fail with already-exists");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "voice_take_01.wav";
    media_import.source_path = (root / "media" / "voice_take_01.wav").string();
    media_import.sample_rate = 48000;
    media_import.channel_count = 1;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Mono;
    media_import.total_samples = 96000;
    media_import.codec = "pcm_f32le";
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");
    const AudioVersionId source_version_id =
        require_ok(database.media_source_ref(source_id), "media source ref failed").version_id;
    AudioImportReceipt import_receipt =
        require_ok(database.build_import_receipt(source_id), "import receipt build failed");
    require_ok(import_receipt.validate(), "import receipt model validation failed");
    require(import_receipt.media_source.object.kind == AudioProjectObjectKind::MediaSource,
            "import receipt should target a formal media source");
    require(import_receipt.media_source.version_id == source_version_id,
            "import receipt should resolve the formal media source version");
    require(import_receipt.project_asset_id == media_import.project_asset_id,
            "import receipt should preserve the formal project asset id");
    require(import_receipt.policy == AudioTransferPolicy::FormalObjectsOnly,
            "import receipt should preserve the formal transfer policy");
    require(require_ok(database.media_source_for_project_asset(media_import.project_asset_id),
                       "project asset lookup should resolve the imported media source") == source_id,
            "project asset lookup should resolve the canonical formal media source");
    const AudioImportReceipt asset_receipt =
        require_ok(database.build_import_receipt_for_project_asset(media_import.project_asset_id),
                   "project asset receipt build failed");
    require(asset_receipt.media_source.object.id == source_id.raw(),
            "project asset receipt should target the canonical formal media source");
    require(asset_receipt.media_source.version_id == source_version_id,
            "project asset receipt should resolve the canonical formal media source version");
    require_ok(database.validate_formal_import_receipt(import_receipt),
               "formal import receipt validation failed");
    const fs::path import_receipt_path = root / "imports" / "voice_take_01_receipt.json";
    require_ok(database.import_receipt_to_file(source_id, import_receipt_path.string()),
               "import receipt file write failed");
    const AudioImportReceipt import_receipt_from_file =
        require_ok(database.validate_formal_import_receipt_file(import_receipt_path.string()),
                   "import receipt file validation failed");
    require(import_receipt_from_file.media_source.object.id == source_id.raw(),
            "validated import receipt file should preserve the formal media source id");
    require(import_receipt_from_file.media_source.version_id == source_version_id,
            "validated import receipt file should preserve the formal media source version");
    require(import_receipt_from_file.project_asset_id == media_import.project_asset_id,
            "validated import receipt file should preserve the formal project asset id");
    require(import_receipt_from_file.sample_rate == media_import.sample_rate,
            "validated import receipt file should preserve the formal sample rate");
    std::ifstream import_receipt_stream(import_receipt_path, std::ios::binary);
    require(import_receipt_stream.good(), "import receipt file open failed");
    const std::string import_receipt_json((std::istreambuf_iterator<char>(import_receipt_stream)),
                                          std::istreambuf_iterator<char>());
    require(import_receipt_json.find("\"schema\":\"hola.audio.import_receipt\"") !=
                std::string::npos,
            "import receipt file should persist the formal schema");
    const fs::path forged_import_receipt_path =
        root / "imports" / "voice_take_01_receipt_forged.json";
    const std::string forged_import_receipt_json =
        replace_first_after(import_receipt_json,
                            "\"receipt\":",
                            "\"sample_rate\":48000",
                            "\"sample_rate\":44100");
    {
        std::ofstream forged_import_receipt_stream(forged_import_receipt_path, std::ios::binary);
        require(forged_import_receipt_stream.good(), "forged import receipt file open failed");
        forged_import_receipt_stream << forged_import_receipt_json;
    }
    auto forged_import_receipt_file_res =
        database.validate_formal_import_receipt_file(forged_import_receipt_path.string());
    require(!forged_import_receipt_file_res.ok(),
            "forged import receipt file should be rejected");
    require(forged_import_receipt_file_res.error().code() == StatusCode::FailedPrecondition,
            "forged import receipt file should fail with failed-precondition");
    AudioMediaImportSpec duplicate_asset_import = media_import;
    duplicate_asset_import.display_name = "voice_take_duplicate.wav";
    duplicate_asset_import.source_path = (root / "media" / "voice_take_duplicate.wav").string();
    auto duplicate_asset_import_res = database.import_media(duplicate_asset_import);
    require(!duplicate_asset_import_res.ok(),
            "duplicate project asset imports should be rejected");
    require(duplicate_asset_import_res.error().code() == StatusCode::AlreadyExists,
            "duplicate project asset imports should fail with already-exists");
    AudioImportReceipt forged_nonformal_import_receipt = import_receipt;
    forged_nonformal_import_receipt.policy = static_cast<AudioTransferPolicy>(99);
    auto forged_nonformal_import_receipt_res = forged_nonformal_import_receipt.validate();
    require(!forged_nonformal_import_receipt_res.ok(),
            "import receipt model validation should reject non-formal transfer policies");
    require(forged_nonformal_import_receipt_res.error().code() == StatusCode::FailedPrecondition,
            "non-formal import receipt policy should fail with failed-precondition");
    AudioImportReceipt forged_import_receipt = import_receipt;
    forged_import_receipt.checksum = "forged-checksum";
    auto forged_import_receipt_res = database.validate_formal_import_receipt(forged_import_receipt);
    require(!forged_import_receipt_res.ok(),
            "database should reject forged import receipt metadata");
    require(forged_import_receipt_res.error().code() == StatusCode::FailedPrecondition,
            "forged import receipt metadata should fail with failed-precondition");

    const AudioTimelineBinding clip_binding = make_binding(AudioTimelineObjectKind::Clip);
    const AudioTimelineBinding primary_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = clip_binding;
    clip_info.primary_media_reference_binding = primary_reference_binding;
    clip_info.name = "Line 01";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 1200;
    clip_info.rate_scalar = 1.0;
    clip_info.preserve_pitch = true;
    const AudioClipId clip_id = require_ok(database.create_clip(clip_info), "clip creation failed");

    require(database.session_count() == 1, "unexpected session count");
    require(database.track_count() == 1, "unexpected track count");
    require(database.clip_count() == 1, "unexpected clip count");
    require(database.media_source_count() == 1, "unexpected media source count");
    require(database.media_reference_count() == 1, "unexpected media reference count");
    require(database.active_session_id() == session_id, "active session mismatch");

    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    require(!clip->primary_media_reference_id.is_nil(), "clip primary media reference missing");
    const AudioMediaReferenceId primary_reference_id = clip->primary_media_reference_id;
    const AudioVersionId clip_version_id =
        require_ok(database.clip_ref(clip_id), "clip ref failed").version_id;
    AudioClipVersionSnapshot missing_formal_media_reference_snapshot =
        require_ok(database.clip_version_snapshot(clip_id, clip_version_id),
                   "clip version snapshot lookup failed");
    missing_formal_media_reference_snapshot.primary_media_reference = {};
    missing_formal_media_reference_snapshot.media_references.clear();
    auto missing_formal_media_reference_res = missing_formal_media_reference_snapshot.validate();
    require(!missing_formal_media_reference_res.ok(),
            "clip version without formal media references should be rejected");
    require(missing_formal_media_reference_res.error().code() == StatusCode::FailedPrecondition,
            "clip version without formal media references should fail with failed-precondition");
    require(missing_formal_media_reference_res.error().message().find("formal media reference") !=
                std::string::npos,
            "clip version without formal media references should report formal media reference semantics");
    AudioClipVersionSnapshot mismatched_primary_media_reference_snapshot =
        require_ok(database.clip_version_snapshot(clip_id, clip_version_id),
                   "clip version snapshot lookup for primary version matching failed");
    mismatched_primary_media_reference_snapshot.primary_media_reference.version_id =
        AudioVersionId::generate();
    auto mismatched_primary_media_reference_res =
        mismatched_primary_media_reference_snapshot.validate();
    require(!mismatched_primary_media_reference_res.ok(),
            "clip version with a mismatched primary media reference version should be rejected");
    require(mismatched_primary_media_reference_res.error().code() ==
                StatusCode::FailedPrecondition,
            "mismatched primary media reference version should fail with failed-precondition");
    require(mismatched_primary_media_reference_res.error().message().find(
                "exact formal media reference version") != std::string::npos,
            "mismatched primary media reference version should report strict version semantics");

    const auto session_owner = database.find_timeline_owner(session_binding.timeline_object_id);
    const auto track_owner = database.find_timeline_owner(track_binding.timeline_object_id);
    const auto clip_owner = database.find_timeline_owner(clip_binding.timeline_object_id);
    const auto reference_owner =
        database.find_timeline_owner(primary_reference_binding.timeline_object_id);
    require(session_owner.kind == AudioProjectObjectKind::Session && session_owner.id == session_id.raw(),
            "session timeline owner mismatch");
    require(track_owner.kind == AudioProjectObjectKind::Track && track_owner.id == track_id.raw(),
            "track timeline owner mismatch");
    require(clip_owner.kind == AudioProjectObjectKind::Clip && clip_owner.id == clip_id.raw(),
            "clip timeline owner mismatch");
    require(reference_owner.kind == AudioProjectObjectKind::MediaReference &&
                reference_owner.id == primary_reference_id.raw(),
            "media reference timeline owner mismatch");

    const AudioVersionId session_version_id =
        require_ok(database.session_ref(session_id), "session ref failed").version_id;
    AudioSessionVersionSnapshot duplicate_track_binding_snapshot =
        require_ok(database.session_version_snapshot(session_id, session_version_id),
                   "session version snapshot lookup failed");
    AudioVersionedObjectLink duplicate_track_binding_link =
        duplicate_track_binding_snapshot.tracks.front();
    duplicate_track_binding_link.object.id = AudioTrackId::generate().raw();
    duplicate_track_binding_snapshot.tracks.push_back(duplicate_track_binding_link);
    auto duplicate_track_binding_res = duplicate_track_binding_snapshot.validate();
    require(!duplicate_track_binding_res.ok(),
            "session version snapshot with duplicate timeline bindings should be rejected");
    require(duplicate_track_binding_res.error().code() == StatusCode::FailedPrecondition,
            "duplicate timeline bindings in a session version snapshot should fail with failed-precondition");
    require(duplicate_track_binding_res.error().message().find("timeline object binding") !=
                std::string::npos,
            "session version snapshot duplicate timeline bindings should report formal binding semantics");

    auto session_graph =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "session identity graph build failed");
    require(session_graph.tracks.size() == 1, "session graph track count mismatch");
    require(session_graph.tracks.front().clips.size() == 1, "session graph clip count mismatch");
    require(session_graph.tracks.front().clips.front().media_references.size() == 1,
            "session graph media reference count mismatch");
    require(session_graph.tracks.front().clips.front().media_reference_source_bindings.size() == 1,
            "session graph media reference to source binding count mismatch");
    require(session_graph.media_sources.size() == 1, "session graph media source count mismatch");
    require_ok(session_graph.validate(), "session identity graph validation failed");
    require(session_graph.tracks.front().clips.front().media_reference_source_bindings.front()
                .media_reference.object.id == primary_reference_id.raw(),
            "session graph media reference to source binding reference mismatch");
    require(session_graph.tracks.front().clips.front().media_reference_source_bindings.front()
                .media_source.object.id == source_id.raw(),
            "session graph media reference to source binding source mismatch");
    AudioClipIdentityNode duplicate_clip_binding_node = session_graph.tracks.front().clips.front();
    duplicate_clip_binding_node.media_references.front().timeline_binding.timeline_object_id =
        duplicate_clip_binding_node.clip.timeline_binding.timeline_object_id;
    auto duplicate_clip_binding_res = duplicate_clip_binding_node.validate();
    require(!duplicate_clip_binding_res.ok(),
            "clip identity node with duplicate timeline bindings should be rejected");
    require(duplicate_clip_binding_res.error().code() == StatusCode::FailedPrecondition,
            "duplicate timeline bindings in a clip identity node should fail with failed-precondition");
    require(duplicate_clip_binding_res.error().message().find("timeline object binding") !=
                std::string::npos,
            "clip identity node duplicate timeline bindings should report formal binding semantics");
    AudioClipIdentityNode missing_clip_reference_node = session_graph.tracks.front().clips.front();
    missing_clip_reference_node.media_references.clear();
    require(!missing_clip_reference_node.validate().ok(),
            "clip identity node without formal media references should be rejected");
    AudioSessionIdentityGraph missing_bound_source_graph = session_graph;
    missing_bound_source_graph.tracks.front()
        .clips.front()
        .media_reference_source_bindings.front()
        .media_source.object.id = AudioMediaSourceId::generate().raw();
    auto missing_bound_source_res = missing_bound_source_graph.validate();
    require(!missing_bound_source_res.ok(),
            "session identity graph with a media reference pointing to a missing source should be rejected");
    require(missing_bound_source_res.error().code() == StatusCode::FailedPrecondition,
            "missing bound source should fail with failed-precondition");
    require(missing_bound_source_res.error().message() ==
                internal::kAudioSessionIdentityGraphMissingMediaSourceMessage,
            "missing bound source should hit the missing-media-source branch");
    AudioSessionIdentityGraph ambiguous_source_binding_graph = session_graph;
    ambiguous_source_binding_graph.tracks.front()
        .clips.front()
        .media_reference_source_bindings.front()
        .media_source.version_id = AudioVersionId::generate();
    auto ambiguous_source_binding_res = ambiguous_source_binding_graph.validate();
    require(!ambiguous_source_binding_res.ok(),
            "session identity graph with ambiguous media reference to source mapping should be rejected");
    require(ambiguous_source_binding_res.error().code() == StatusCode::FailedPrecondition,
            "ambiguous media source binding should fail with failed-precondition");
    require(ambiguous_source_binding_res.error().message() ==
                internal::kAudioSessionIdentityGraphAmbiguousMediaSourceMappingMessage,
            "ambiguous media source binding should hit the ambiguous-mapping branch");
    AudioSessionIdentityGraph missing_media_source_graph = session_graph;
    missing_media_source_graph.media_sources.clear();
    auto missing_media_source_res = missing_media_source_graph.validate();
    require(!missing_media_source_res.ok(),
            "session identity graph without formal media sources should be rejected");
    require(missing_media_source_res.error().code() == StatusCode::FailedPrecondition,
            "missing formal media sources should fail with failed-precondition");
    require(missing_media_source_res.error().message() ==
                internal::kAudioSessionIdentityGraphMissingFormalMediaSourcesMessage,
            "missing formal media sources should hit the empty-media-sources branch");
    AudioSessionIdentityGraph orphan_media_source_graph = session_graph;
    AudioIdentityRef orphan_media_source = orphan_media_source_graph.media_sources.front();
    orphan_media_source.object.id = AudioMediaSourceId::generate().raw();
    orphan_media_source.version_id = AudioVersionId::generate();
    orphan_media_source.display_name = "orphan_voice_take_02.wav";
    orphan_media_source_graph.media_sources.push_back(std::move(orphan_media_source));
    auto orphan_media_source_res = orphan_media_source_graph.validate();
    require(!orphan_media_source_res.ok(),
            "session identity graph with a declared but unused media source should be rejected");
    require(orphan_media_source_res.error().code() == StatusCode::FailedPrecondition,
            "orphan media source should fail with failed-precondition");
    require(orphan_media_source_res.error().message() ==
                internal::kAudioSessionIdentityGraphOrphanMediaSourceMessage,
            "orphan media source should hit the declared-but-unused source branch");

    auto project_graph =
        require_ok(database.build_project_identity_graph({}, true),
                   "project identity graph build failed");
    require(project_graph.sessions.size() == 1, "project graph session count mismatch");
    require(project_graph.active_session_id == session_id, "project graph active session mismatch");
    auto session_binding_catalog =
        require_ok(database.build_session_timeline_binding_catalog(session_id, {}, {}, true),
                   "session timeline binding catalog build failed");
    require_ok(session_binding_catalog.validate(),
               "session timeline binding catalog validation failed");
    require(session_binding_catalog.active_session_id.is_nil(),
            "session-scoped timeline binding catalog should not claim project active-session state");
    require(session_binding_catalog.records.size() == 4,
            "session timeline binding catalog should expose session, track, clip, and media reference");
    require(session_binding_catalog.records[0].object.object.kind == AudioProjectObjectKind::Session,
            "session timeline binding catalog first record should be the session");
    require(session_binding_catalog.records[1].object.object.kind == AudioProjectObjectKind::Track,
            "session timeline binding catalog second record should be the track");
    require(session_binding_catalog.records[2].object.object.kind == AudioProjectObjectKind::Clip,
            "session timeline binding catalog third record should be the clip");
    require(session_binding_catalog.records[3].object.object.kind ==
                AudioProjectObjectKind::MediaReference,
            "session timeline binding catalog fourth record should be the media reference");
    require(session_binding_catalog.records[3].clip_id == clip_id,
            "media reference timeline binding catalog record should keep its clip scope");
    require(session_binding_catalog.records[3].track_id == track_id,
            "media reference timeline binding catalog record should keep its track scope");
    auto project_binding_catalog =
        require_ok(database.build_project_timeline_binding_catalog({}, true),
                   "project timeline binding catalog build failed");
    require_ok(project_binding_catalog.validate(),
               "project timeline binding catalog validation failed");
    require(project_binding_catalog.active_session_id == session_id,
            "project timeline binding catalog should preserve active session identity");
    require(project_binding_catalog.records.size() == session_binding_catalog.records.size(),
            "single-session project binding catalog should match the session binding catalog");
    AudioTimelineBindingCatalog duplicate_binding_catalog = project_binding_catalog;
    duplicate_binding_catalog.records.push_back(project_binding_catalog.records.back());
    auto duplicate_binding_catalog_res = duplicate_binding_catalog.validate();
    require(!duplicate_binding_catalog_res.ok(),
            "timeline binding catalog should reject duplicate formal bindings");
    require(duplicate_binding_catalog_res.error().code() == StatusCode::FailedPrecondition,
            "duplicate timeline binding catalog entries should fail with failed-precondition");
    require(duplicate_binding_catalog_res.error().message().find("timeline object bindings") !=
                std::string::npos,
            "duplicate timeline binding catalog entries should report binding semantics");

    AudioMediaImportSpec secondary_media_import = media_import;
    secondary_media_import.project_asset_id = StableId::generate();
    secondary_media_import.display_name = "voice_take_01_alt.wav";
    secondary_media_import.source_path = (root / "media" / "voice_take_01_alt.wav").string();
    secondary_media_import.total_samples = 120000;
    const AudioMediaSourceId secondary_source_id =
        require_ok(database.import_media(secondary_media_import), "secondary media import failed");

    AudioMediaReferenceCreateInfo secondary_reference_info;
    secondary_reference_info.session_id = session_id;
    secondary_reference_info.track_id = track_id;
    secondary_reference_info.clip_id = clip_id;
    secondary_reference_info.media_source_id = secondary_source_id;
    secondary_reference_info.timeline_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    secondary_reference_info.role = "alt_source";
    secondary_reference_info.source_in_samples = 2400;
    secondary_reference_info.source_duration_samples = clip_info.duration_samples;
    secondary_reference_info.rate_scalar = 1.0;
    secondary_reference_info.preserve_pitch = true;
    const AudioMediaReferenceId secondary_reference_id =
        require_ok(database.create_media_reference(secondary_reference_info),
                   "secondary media reference creation failed");

    const AudioObjectHandle clip_subject{AudioProjectObjectKind::Clip, clip_id.raw()};
    const auto require_session_graph_formal_membership =
        [&](const AudioSessionIdentityGraph& graph, bool include_all_media_references, const std::string& label) {
            require(graph.tracks.size() == 1, label + " track count mismatch");
            require(graph.tracks.front().clips.size() == 1, label + " clip count mismatch");
            const auto& clip_node = graph.tracks.front().clips.front();
            const size_t expected_count = include_all_media_references ? 2u : 1u;
            require(clip_node.media_references.size() == expected_count,
                    label + " media reference count mismatch");
            require(clip_node.media_reference_source_bindings.size() == expected_count,
                    label + " media reference binding count mismatch");
            require(graph.media_sources.size() == expected_count, label + " media source count mismatch");

            bool has_primary_reference = false;
            bool has_secondary_reference = false;
            for (const auto& reference : clip_node.media_references) {
                has_primary_reference = has_primary_reference ||
                                        reference.object.id == primary_reference_id.raw();
                has_secondary_reference = has_secondary_reference ||
                                          reference.object.id == secondary_reference_id.raw();
            }
            require(has_primary_reference, label + " should include the primary media reference");
            require(has_secondary_reference == include_all_media_references,
                    label + " secondary media reference membership mismatch");

            bool has_primary_source = false;
            bool has_secondary_source = false;
            for (const auto& source : graph.media_sources) {
                has_primary_source = has_primary_source || source.object.id == source_id.raw();
                has_secondary_source = has_secondary_source || source.object.id == secondary_source_id.raw();
            }
            require(has_primary_source, label + " should include the primary media source");
            require(has_secondary_source == include_all_media_references,
                    label + " secondary media source membership mismatch");
        };
    const auto require_manifest_formal_membership =
        [&](const AudioExportManifest& manifest, bool include_all_media_references, const std::string& label) {
            require(manifest.track_ids.size() == 1, label + " track count mismatch");
            require(manifest.clip_ids.size() == 1, label + " clip count mismatch");
            const size_t expected_count = include_all_media_references ? 2u : 1u;
            require(manifest.media_reference_ids.size() == expected_count,
                    label + " media reference count mismatch");
            require(manifest.media_source_ids.size() == expected_count,
                    label + " media source count mismatch");

            bool has_primary_reference = false;
            bool has_secondary_reference = false;
            for (const auto& reference_id : manifest.media_reference_ids) {
                has_primary_reference = has_primary_reference || reference_id == primary_reference_id;
                has_secondary_reference = has_secondary_reference || reference_id == secondary_reference_id;
            }
            require(has_primary_reference, label + " should include the primary media reference");
            require(has_secondary_reference == include_all_media_references,
                    label + " secondary media reference membership mismatch");

            bool has_primary_source = false;
            bool has_secondary_source = false;
            for (const auto& manifest_source_id : manifest.media_source_ids) {
                has_primary_source = has_primary_source || manifest_source_id == source_id;
                has_secondary_source =
                    has_secondary_source || manifest_source_id == secondary_source_id;
            }
            require(has_primary_source, label + " should include the primary media source");
            require(has_secondary_source == include_all_media_references,
                    label + " secondary media source membership mismatch");
        };

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "primary media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, secondary_source_id.raw()},
                              "secondary media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference,
                               primary_reference_id.raw()},
                              "primary media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference,
                               secondary_reference_id.raw()},
                              "secondary media reference");
    const AudioIdentityRef deliverable_media_reference_ref =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "media reference deliverable ref failed");

    auto deliverable_clip_version =
        require_ok(database.latest_deliverable_version({AudioProjectObjectKind::Clip, clip_id.raw()}),
                   "clip deliverable lookup failed");
    require(deliverable_clip_version == require_ok(database.clip_ref(clip_id), "clip ref failed").version_id,
            "deliverable clip version should match the clip head");
    const AudioVersionId deliverable_track_version =
        require_ok(database.track_ref(track_id), "track deliverable ref failed").version_id;
    const AudioVersionId deliverable_session_version =
        require_ok(database.session_ref(session_id), "session deliverable ref failed").version_id;
    const AudioVersionId deliverable_project_version =
        require_ok(database.project_ref(), "project deliverable ref failed").version_id;
    require(initial_project_ref.version_id != deliverable_project_version,
            "formal project version should advance after structural audio edits");

    AudioFormalObjectCatalog session_formal_catalog =
        require_ok(database.build_session_formal_object_catalog(session_id, {}, {}, true),
                   "session formal object catalog build failed");
    require_ok(session_formal_catalog.validate(),
               "session formal object catalog validation failed");
    require(session_formal_catalog.records.size() == 8,
            "session formal object catalog should expose project, session, track, clip, media references, and sources");

    AudioFormalObjectCatalog historical_project_formal_catalog = session_formal_catalog;
    historical_project_formal_catalog.records.push_back({initial_project_ref, {}, {}, {}});
    require_ok(historical_project_formal_catalog.validate(),
               "formal object catalog should allow multiple versions of the same formal object");
    AudioFormalObjectCatalog missing_root_project_version_catalog =
        historical_project_formal_catalog;
    missing_root_project_version_catalog.records.erase(
        std::remove_if(missing_root_project_version_catalog.records.begin(),
                       missing_root_project_version_catalog.records.end(),
                       [&](const AudioFormalObjectRecord& record) {
                           return record.object.matches_subject(
                                      missing_root_project_version_catalog.project.object) &&
                                  record.object.version_id ==
                                      missing_root_project_version_catalog.project.version_id;
                       }),
        missing_root_project_version_catalog.records.end());
    auto missing_root_project_version_res =
        missing_root_project_version_catalog.validate();
    require(!missing_root_project_version_res.ok(),
            "formal object catalog should reject catalogs missing the root project version");
    require(missing_root_project_version_res.error().code() ==
                StatusCode::FailedPrecondition,
            "missing root project version should fail with failed-precondition");
    require(missing_root_project_version_res.error().message().find(
                "project object version") != std::string::npos,
            "missing root project version should report versioned project root semantics");
    AudioFormalObjectCatalog duplicate_formal_object_catalog = historical_project_formal_catalog;
    duplicate_formal_object_catalog.records.push_back(historical_project_formal_catalog.records.back());
    auto duplicate_formal_object_catalog_res = duplicate_formal_object_catalog.validate();
    require(!duplicate_formal_object_catalog_res.ok(),
            "formal object catalog should reject duplicate formal object versions");
    require(duplicate_formal_object_catalog_res.error().code() == StatusCode::FailedPrecondition,
            "duplicate formal object catalog versions should fail with failed-precondition");
    AudioFormalObjectCatalog missing_parent_session_catalog = session_formal_catalog;
    missing_parent_session_catalog.records.erase(
        std::remove_if(missing_parent_session_catalog.records.begin(),
                       missing_parent_session_catalog.records.end(),
                       [](const AudioFormalObjectRecord& record) {
                           return record.object.object.kind == AudioProjectObjectKind::Session;
                       }),
        missing_parent_session_catalog.records.end());
    auto missing_parent_session_catalog_res = missing_parent_session_catalog.validate();
    require(!missing_parent_session_catalog_res.ok(),
            "formal object catalog should reject tracks without a cataloged parent session");
    require(missing_parent_session_catalog_res.error().code() == StatusCode::FailedPrecondition,
            "missing catalog parent session should fail with failed-precondition");
    require(missing_parent_session_catalog_res.error().message().find("track scope") !=
                std::string::npos,
            "missing catalog parent session should report track scope semantics");
    AudioFormalObjectCatalog missing_parent_track_catalog = session_formal_catalog;
    missing_parent_track_catalog.records.erase(
        std::remove_if(missing_parent_track_catalog.records.begin(),
                       missing_parent_track_catalog.records.end(),
                       [](const AudioFormalObjectRecord& record) {
                           return record.object.object.kind == AudioProjectObjectKind::Track;
                       }),
        missing_parent_track_catalog.records.end());
    auto missing_parent_track_catalog_res = missing_parent_track_catalog.validate();
    require(!missing_parent_track_catalog_res.ok(),
            "formal object catalog should reject clips without a cataloged parent track");
    require(missing_parent_track_catalog_res.error().code() == StatusCode::FailedPrecondition,
            "missing catalog parent track should fail with failed-precondition");
    require(missing_parent_track_catalog_res.error().message().find("clip scope") !=
                std::string::npos,
            "missing catalog parent track should report clip scope semantics");
    AudioFormalObjectCatalog missing_parent_clip_catalog = session_formal_catalog;
    missing_parent_clip_catalog.records.erase(
        std::remove_if(missing_parent_clip_catalog.records.begin(),
                       missing_parent_clip_catalog.records.end(),
                       [](const AudioFormalObjectRecord& record) {
                           return record.object.object.kind == AudioProjectObjectKind::Clip;
                       }),
        missing_parent_clip_catalog.records.end());
    auto missing_parent_clip_catalog_res = missing_parent_clip_catalog.validate();
    require(!missing_parent_clip_catalog_res.ok(),
            "formal object catalog should reject media references without a cataloged parent clip");
    require(missing_parent_clip_catalog_res.error().code() == StatusCode::FailedPrecondition,
            "missing catalog parent clip should fail with failed-precondition");
    require(missing_parent_clip_catalog_res.error().message().find("media reference scope") !=
                std::string::npos,
            "missing catalog parent clip should report media reference scope semantics");

    const size_t clip_version_count_before = database.versions_for_subject(clip_subject).size();
    require(clip_version_count_before >= 2, "clip should already have formal revisions");

    AudioVersionCreateInfo clip_revision;
    clip_revision.subject = clip_subject;
    clip_revision.label = "clip_gain_adjust";
    clip_revision.note = "clip revision appended through the formal version tree";
    clip_revision.approval_state = AudioApprovalState::Approved;
    clip_revision.delivery_state = AudioDeliveryState::ReadyForDelivery;
    const AudioVersionId clip_revision_id =
        require_ok(database.append_version(clip_revision), "clip revision append failed");
    require(!clip_revision_id.is_nil(), "clip revision id should not be nil");
    require(database.versions_for_subject(clip_subject).size() == clip_version_count_before + 1,
            "clip version count did not advance");
    require(database.branch_heads_for_subject(clip_subject).size() == 1,
            "clip should have a single branch head after linear revision");

    AudioVersionCreateInfo clip_branch_revision;
    clip_branch_revision.subject = clip_subject;
    clip_branch_revision.parent_id = deliverable_clip_version;
    clip_branch_revision.label = "clip_alt_picture_sync";
    clip_branch_revision.branch_name = "alt_sync";
    clip_branch_revision.note = "branch away from the deliverable cut without replacing the main head";
    clip_branch_revision.approval_state = AudioApprovalState::ChangesRequested;
    clip_branch_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId clip_branch_revision_id =
        require_ok(database.append_version(clip_branch_revision),
                   "clip branch revision append failed");
    require(!clip_branch_revision_id.is_nil(), "clip branch revision id should not be nil");
    require(database.versions_for_subject(clip_subject).size() == clip_version_count_before + 2,
            "clip branch revision should advance the formal version count");
    require(database.branch_heads_for_subject(clip_subject).size() == 2,
            "clip should expose both branch heads after the alternate revision");
    const std::vector<AudioVersionId> clip_branch_lineage =
        database.version_lineage(clip_branch_revision_id);
    require(clip_branch_lineage.size() >= 2,
            "clip branch lineage should contain the split version and branch head");
    require(clip_branch_lineage[clip_branch_lineage.size() - 2] == deliverable_clip_version,
            "clip branch lineage should split from the deliverable clip version");
    require(clip_branch_lineage.back() == clip_branch_revision_id,
            "clip branch lineage should end at the branch head");

    const AudioVersionTree clip_version_tree =
        require_ok(database.build_version_tree(clip_subject), "clip version tree build failed");
    require_ok(clip_version_tree.validate(), "clip version tree validation failed");
    require(clip_version_tree.subject.kind == clip_subject.kind &&
                clip_version_tree.subject.id == clip_subject.id,
            "clip version tree subject should match the formal clip");
    require(clip_version_tree.root_version_id == clip_branch_lineage.front(),
            "clip version tree root should match the formal branch lineage root");
    require(clip_version_tree.head_version_id == clip_branch_revision_id,
            "clip version tree head should point at the latest branch revision");
    require(clip_version_tree.latest_approved_version_id == clip_revision_id,
            "clip version tree latest approved version should stay on the main branch");
    require(clip_version_tree.latest_deliverable_version_id == clip_revision_id,
            "clip version tree latest deliverable version should stay on the main branch");
    require(clip_version_tree.branch_head_ids.size() == 2,
            "clip version tree should list both branch heads");

    const auto find_tree_node = [&](AudioVersionId id) -> const AudioVersionTreeNode* {
        const auto it =
            std::find_if(clip_version_tree.nodes.begin(),
                         clip_version_tree.nodes.end(),
                         [&](const AudioVersionTreeNode& node) {
                             return node.version.version_id == id;
                         });
        return it == clip_version_tree.nodes.end() ? nullptr : &(*it);
    };
    const AudioVersionTreeNode* deliverable_split_node = find_tree_node(deliverable_clip_version);
    const AudioVersionTreeNode* main_head_node = find_tree_node(clip_revision_id);
    const AudioVersionTreeNode* branch_head_node = find_tree_node(clip_branch_revision_id);
    require(deliverable_split_node != nullptr, "clip version tree split node lookup failed");
    require(main_head_node != nullptr, "clip version tree main-head node lookup failed");
    require(branch_head_node != nullptr, "clip version tree branch-head node lookup failed");
    require(!deliverable_split_node->is_branch_head && !deliverable_split_node->is_head_version,
            "clip version tree split node should no longer be a branch head after branching");
    require(main_head_node->is_branch_head && !main_head_node->is_head_version,
            "clip version tree main revision should remain a non-head branch head");
    require(main_head_node->parent_id == deliverable_clip_version,
            "clip version tree main revision should branch from the deliverable split version");
    require(main_head_node->is_latest_approved && main_head_node->is_latest_deliverable,
            "clip version tree main revision should carry approved and deliverable markers");
    require(branch_head_node->is_branch_head && branch_head_node->is_head_version,
            "clip version tree branch revision should be the latest branch head");
    require(branch_head_node->parent_id == deliverable_clip_version,
            "clip version tree alternate revision should branch from the deliverable split version");
    require(!branch_head_node->is_latest_approved && !branch_head_node->is_latest_deliverable,
            "clip version tree branch revision should not inherit approved or deliverable markers");

    const AudioVersionId propagated_track_head_after_clip_append =
        require_ok(database.track_ref(track_id), "track ref after clip append failed").version_id;
    const AudioVersionId propagated_session_head_after_clip_append =
        require_ok(database.session_ref(session_id), "session ref after clip append failed").version_id;
    const AudioVersionId propagated_project_head_after_clip_append =
        require_ok(database.project_ref(), "project ref after clip append failed").version_id;
    require(propagated_track_head_after_clip_append != deliverable_track_version,
            "track head should advance when clip append_version moves the clip head");
    require(propagated_session_head_after_clip_append != deliverable_session_version,
            "session head should advance when clip append_version moves the clip head");
    require(propagated_project_head_after_clip_append != deliverable_project_version,
            "project head should advance when clip append_version moves the clip head");
    const AudioTrackVersionSnapshot propagated_track_snapshot_after_clip_append =
        require_ok(database.track_version_snapshot(track_id, propagated_track_head_after_clip_append),
                   "track snapshot after clip append failed");
    require(propagated_track_snapshot_after_clip_append.clips.front().version_id == clip_branch_revision_id,
            "track snapshot should point at the appended clip branch head");
    const AudioSessionVersionSnapshot propagated_session_snapshot_after_clip_append =
        require_ok(database.session_version_snapshot(session_id, propagated_session_head_after_clip_append),
                   "session snapshot after clip append failed");
    require(propagated_session_snapshot_after_clip_append.tracks.front().version_id ==
                propagated_track_head_after_clip_append,
            "session snapshot should point at the propagated track head after clip append");
    const AudioProjectVersionSnapshot propagated_project_snapshot_after_clip_append =
        require_ok(database.project_version_snapshot(propagated_project_head_after_clip_append),
                   "project snapshot after clip append failed");
    require(propagated_project_snapshot_after_clip_append.sessions.front().version_id ==
                propagated_session_head_after_clip_append,
            "project snapshot should point at the propagated session head after clip append");

    const AudioVersionId branch_clip_head_before_switch =
        require_ok(database.clip_ref(clip_id), "clip ref before head switch failed").version_id;
    const AudioVersionId branch_track_head_before_switch =
        require_ok(database.track_ref(track_id), "track ref before head switch failed").version_id;
    const AudioVersionId branch_session_head_before_switch =
        require_ok(database.session_ref(session_id), "session ref before head switch failed").version_id;
    const AudioVersionId branch_project_head_before_switch =
        require_ok(database.project_ref(), "project ref before head switch failed").version_id;
    require(branch_clip_head_before_switch == clip_branch_revision_id,
            "clip head should start on the alternate branch");

    auto non_branch_head_switch_res =
        database.set_subject_head_version(clip_subject, deliverable_clip_version);
    require(!non_branch_head_switch_res.ok(),
            "clip head switch should reject non-branch-head revisions");
    require(non_branch_head_switch_res.error().code() == StatusCode::FailedPrecondition,
            "non-branch-head clip selection should fail with failed-precondition");
    require(require_ok(database.clip_ref(clip_id), "clip ref after rejected head switch failed").version_id ==
                clip_branch_revision_id,
            "rejected clip head switch should preserve the existing branch head");

    require_ok(database.set_subject_head_version(clip_subject, clip_revision_id),
               "clip head switch back to the main branch failed");
    const AudioVersionId selected_clip_head =
        require_ok(database.clip_ref(clip_id), "clip ref after head switch failed").version_id;
    const AudioVersionId selected_track_head =
        require_ok(database.track_ref(track_id), "track ref after head switch failed").version_id;
    const AudioVersionId selected_session_head =
        require_ok(database.session_ref(session_id), "session ref after head switch failed").version_id;
    const AudioVersionId selected_project_head =
        require_ok(database.project_ref(), "project ref after head switch failed").version_id;
    require(selected_clip_head == clip_revision_id,
            "clip head switch should select the requested main branch head");
    require(selected_track_head != branch_track_head_before_switch,
            "track head should advance after the clip head switch");
    require(selected_session_head != branch_session_head_before_switch,
            "session head should advance after the clip head switch");
    require(selected_project_head != branch_project_head_before_switch,
            "project head should advance after the clip head switch");

    const AudioTrackVersionSnapshot selected_track_snapshot =
        require_ok(database.track_version_snapshot(track_id, selected_track_head),
                   "selected track snapshot lookup failed");
    require(selected_track_snapshot.clips.size() == 1,
            "selected track snapshot should still expose one clip");
    require(selected_track_snapshot.clips.front().version_id == clip_revision_id,
            "selected track snapshot should point at the selected clip head");
    const AudioSessionVersionSnapshot selected_session_snapshot =
        require_ok(database.session_version_snapshot(session_id, selected_session_head),
                   "selected session snapshot lookup failed");
    require(selected_session_snapshot.tracks.size() == 1,
            "selected session snapshot should still expose one track");
    require(selected_session_snapshot.tracks.front().version_id == selected_track_head,
            "selected session snapshot should point at the refreshed track head");
    const AudioProjectVersionSnapshot selected_project_snapshot =
        require_ok(database.project_version_snapshot(selected_project_head),
                   "selected project snapshot lookup failed");
    require(selected_project_snapshot.sessions.size() == 1,
            "selected project snapshot should still expose one session");
    require(selected_project_snapshot.sessions.front().version_id == selected_session_head,
            "selected project snapshot should point at the refreshed session head");

    const AudioVersionTree selected_clip_version_tree =
        require_ok(database.build_version_tree(clip_subject),
                   "clip version tree rebuild after head switch failed");
    require_ok(selected_clip_version_tree.validate(),
               "clip version tree validation after head switch failed");
    require(selected_clip_version_tree.head_version_id == clip_revision_id,
            "clip version tree head should move to the selected main branch head");
    const auto find_selected_tree_node = [&](AudioVersionId id) -> const AudioVersionTreeNode* {
        const auto it =
            std::find_if(selected_clip_version_tree.nodes.begin(),
                         selected_clip_version_tree.nodes.end(),
                         [&](const AudioVersionTreeNode& node) {
                             return node.version.version_id == id;
                         });
        return it == selected_clip_version_tree.nodes.end() ? nullptr : &(*it);
    };
    const AudioVersionTreeNode* selected_main_head_node = find_selected_tree_node(clip_revision_id);
    const AudioVersionTreeNode* deselected_branch_head_node =
        find_selected_tree_node(clip_branch_revision_id);
    require(selected_main_head_node != nullptr,
            "selected clip version tree main-head node lookup failed");
    require(deselected_branch_head_node != nullptr,
            "selected clip version tree branch-head node lookup failed");
    require(selected_main_head_node->is_head_version,
            "selected clip version tree main branch should become the head");
    require(!deselected_branch_head_node->is_head_version,
            "selected clip version tree alternate branch should stop being the head");

    auto selected_session_graph =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "selected session identity graph build failed");
    require(selected_session_graph.project.version_id == selected_project_head,
            "selected session graph should resolve the refreshed project head");
    require(selected_session_graph.session.version_id == selected_session_head,
            "selected session graph should resolve the refreshed session head");
    require(selected_session_graph.tracks.size() == 1,
            "selected session graph should keep one track before later edits");
    require(selected_session_graph.tracks.front().track.version_id == selected_track_head,
            "selected session graph should resolve the refreshed track head");
    require(selected_session_graph.tracks.front().clips.size() == 1,
            "selected session graph should keep one clip before later edits");
    require(selected_session_graph.tracks.front().clips.front().clip.version_id == clip_revision_id,
            "selected session graph should resolve the selected clip head");

    const AudioObjectHandle primary_reference_subject{AudioProjectObjectKind::MediaReference,
                                                      primary_reference_id.raw()};
    const size_t primary_reference_version_count_before =
        database.versions_for_subject(primary_reference_subject).size();
    require(primary_reference_version_count_before >= 1,
            "primary media reference should already have a formal version");

    AudioVersionCreateInfo primary_reference_revision;
    primary_reference_revision.subject = primary_reference_subject;
    primary_reference_revision.label = "primary_reference_conform";
    primary_reference_revision.note = "primary reference revision appended through the formal version tree";
    primary_reference_revision.approval_state = AudioApprovalState::Approved;
    primary_reference_revision.delivery_state = AudioDeliveryState::ReadyForDelivery;
    const AudioVersionId primary_reference_revision_id =
        require_ok(database.append_version(primary_reference_revision),
                   "primary media reference revision append failed");
    require(!primary_reference_revision_id.is_nil(),
            "primary media reference revision id should not be nil");
    require(database.versions_for_subject(primary_reference_subject).size() ==
                primary_reference_version_count_before + 1,
            "primary media reference version count did not advance");
    require(database.branch_heads_for_subject(primary_reference_subject).size() == 1,
            "primary media reference should have one branch head after linear revision");

    AudioVersionCreateInfo primary_reference_branch_revision;
    primary_reference_branch_revision.subject = primary_reference_subject;
    primary_reference_branch_revision.parent_id = deliverable_media_reference_ref.version_id;
    primary_reference_branch_revision.label = "primary_reference_alt_trim";
    primary_reference_branch_revision.branch_name = "alt_trim";
    primary_reference_branch_revision.note =
        "branch away from the deliverable primary media reference without replacing the main head";
    primary_reference_branch_revision.approval_state = AudioApprovalState::ChangesRequested;
    primary_reference_branch_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId primary_reference_branch_revision_id =
        require_ok(database.append_version(primary_reference_branch_revision),
                   "primary media reference branch revision append failed");
    require(!primary_reference_branch_revision_id.is_nil(),
            "primary media reference branch revision id should not be nil");
    require(database.versions_for_subject(primary_reference_subject).size() ==
                primary_reference_version_count_before + 2,
            "primary media reference branch revision should advance the formal version count");
    require(database.branch_heads_for_subject(primary_reference_subject).size() == 2,
            "primary media reference should expose both branch heads after branching");

    const AudioVersionTree primary_reference_version_tree =
        require_ok(database.build_version_tree(primary_reference_subject),
                   "primary media reference version tree build failed");
    require_ok(primary_reference_version_tree.validate(),
               "primary media reference version tree validation failed");
    require(primary_reference_version_tree.head_version_id == primary_reference_branch_revision_id,
            "primary media reference version tree head should point at the alternate revision");
    require(primary_reference_version_tree.latest_approved_version_id == primary_reference_revision_id,
            "primary media reference version tree latest approved version should stay on the main branch");
    require(primary_reference_version_tree.latest_deliverable_version_id ==
                primary_reference_revision_id,
            "primary media reference version tree latest deliverable version should stay on the main branch");

    const AudioVersionId propagated_clip_head_after_reference_append =
        require_ok(database.clip_ref(clip_id), "clip ref after media reference append failed").version_id;
    const AudioVersionId propagated_source_head_after_reference_append =
        require_ok(database.media_source_ref(source_id),
                   "media source ref after media reference append failed")
            .version_id;
    const AudioVersionId propagated_track_head_after_reference_append =
        require_ok(database.track_ref(track_id), "track ref after media reference append failed").version_id;
    const AudioVersionId propagated_session_head_after_reference_append =
        require_ok(database.session_ref(session_id),
                   "session ref after media reference append failed")
            .version_id;
    const AudioVersionId propagated_project_head_after_reference_append =
        require_ok(database.project_ref(), "project ref after media reference append failed").version_id;
    require(propagated_clip_head_after_reference_append != selected_clip_head,
            "clip head should advance when media reference append_version moves the reference head");
    require(propagated_track_head_after_reference_append != selected_track_head,
            "track head should advance when media reference append_version moves the reference head");
    require(propagated_session_head_after_reference_append != selected_session_head,
            "session head should advance when media reference append_version moves the reference head");
    require(propagated_project_head_after_reference_append != selected_project_head,
            "project head should advance when media reference append_version moves the reference head");
    const AudioClipVersionSnapshot propagated_clip_snapshot_after_reference_append =
        require_ok(database.clip_version_snapshot(clip_id, propagated_clip_head_after_reference_append),
                   "clip snapshot after media reference append failed");
    require(propagated_clip_snapshot_after_reference_append.primary_media_reference.version_id ==
                primary_reference_branch_revision_id,
            "clip snapshot should point at the appended media reference branch head");
    const AudioMediaSourceVersionSnapshot propagated_source_snapshot_after_reference_append =
        require_ok(database.media_source_version_snapshot(source_id,
                                                         propagated_source_head_after_reference_append),
                   "media source snapshot after media reference append failed");
    const auto propagated_reference_link_after_reference_append =
        std::find_if(propagated_source_snapshot_after_reference_append.references.begin(),
                     propagated_source_snapshot_after_reference_append.references.end(),
                     [&](const AudioVersionedObjectLink& link) {
                         return link.object.id == primary_reference_id.raw();
                     });
    require(propagated_reference_link_after_reference_append !=
                propagated_source_snapshot_after_reference_append.references.end(),
            "media source snapshot should retain the appended media reference link");
    require(propagated_reference_link_after_reference_append->version_id ==
                primary_reference_branch_revision_id,
            "media source snapshot should point at the appended media reference branch head");

    const AudioVersionId clip_head_before_reference_switch =
        require_ok(database.clip_ref(clip_id), "clip ref before media reference head switch failed")
            .version_id;
    const AudioVersionId source_head_before_reference_switch =
        require_ok(database.media_source_ref(source_id),
                   "media source ref before media reference head switch failed")
            .version_id;
    const AudioVersionId track_head_before_reference_switch =
        require_ok(database.track_ref(track_id), "track ref before media reference head switch failed")
            .version_id;
    const AudioVersionId session_head_before_reference_switch =
        require_ok(database.session_ref(session_id),
                   "session ref before media reference head switch failed")
            .version_id;
    const AudioVersionId project_head_before_reference_switch =
        require_ok(database.project_ref(), "project ref before media reference head switch failed")
            .version_id;
    require(require_ok(database.media_reference_ref(primary_reference_id),
                       "primary media reference ref before head switch failed")
                    .version_id == primary_reference_branch_revision_id,
            "primary media reference head should start on the alternate branch");

    auto non_branch_reference_switch_res =
        database.set_subject_head_version(primary_reference_subject,
                                          deliverable_media_reference_ref.version_id);
    require(!non_branch_reference_switch_res.ok(),
            "primary media reference head switch should reject non-branch-head revisions");
    require(non_branch_reference_switch_res.error().code() == StatusCode::FailedPrecondition,
            "non-branch-head media reference selection should fail with failed-precondition");
    require(require_ok(database.media_reference_ref(primary_reference_id),
                       "primary media reference ref after rejected head switch failed")
                    .version_id == primary_reference_branch_revision_id,
            "rejected media reference head switch should preserve the existing branch head");

    require_ok(database.set_subject_head_version(primary_reference_subject,
                                                 primary_reference_revision_id),
               "primary media reference head switch back to the main branch failed");
    const AudioIdentityRef selected_primary_reference_ref =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "primary media reference ref after head switch failed");
    const AudioVersionId selected_primary_reference_head = selected_primary_reference_ref.version_id;
    const AudioVersionId selected_clip_head_after_reference_switch =
        require_ok(database.clip_ref(clip_id), "clip ref after media reference head switch failed")
            .version_id;
    const AudioVersionId selected_source_head_after_reference_switch =
        require_ok(database.media_source_ref(source_id),
                   "media source ref after media reference head switch failed")
            .version_id;
    const AudioVersionId selected_track_head_after_reference_switch =
        require_ok(database.track_ref(track_id), "track ref after media reference head switch failed")
            .version_id;
    const AudioVersionId selected_session_head_after_reference_switch =
        require_ok(database.session_ref(session_id),
                   "session ref after media reference head switch failed")
            .version_id;
    const AudioVersionId selected_project_head_after_reference_switch =
        require_ok(database.project_ref(), "project ref after media reference head switch failed")
            .version_id;
    require(selected_primary_reference_head == primary_reference_revision_id,
            "media reference head switch should select the requested main branch head");
    require(selected_clip_head_after_reference_switch != clip_head_before_reference_switch,
            "clip head should advance after the media reference head switch");
    require(selected_source_head_after_reference_switch != source_head_before_reference_switch,
            "media source head should advance after the media reference head switch");
    require(selected_track_head_after_reference_switch != track_head_before_reference_switch,
            "track head should advance after the media reference head switch");
    require(selected_session_head_after_reference_switch != session_head_before_reference_switch,
            "session head should advance after the media reference head switch");
    require(selected_project_head_after_reference_switch != project_head_before_reference_switch,
            "project head should advance after the media reference head switch");

    const AudioClipVersionSnapshot clip_snapshot_after_reference_switch =
        require_ok(database.clip_version_snapshot(clip_id, selected_clip_head_after_reference_switch),
                   "clip snapshot after media reference head switch failed");
    require(clip_snapshot_after_reference_switch.primary_media_reference.version_id ==
                primary_reference_revision_id,
            "clip snapshot should point at the selected primary media reference head");

    const AudioMediaSourceVersionSnapshot source_snapshot_after_reference_switch =
        require_ok(database.media_source_version_snapshot(source_id,
                                                         selected_source_head_after_reference_switch),
                   "media source snapshot after media reference head switch failed");
    const auto selected_reference_link =
        std::find_if(source_snapshot_after_reference_switch.references.begin(),
                     source_snapshot_after_reference_switch.references.end(),
                     [&](const AudioVersionedObjectLink& link) {
                         return link.object.id == primary_reference_id.raw();
                     });
    require(selected_reference_link != source_snapshot_after_reference_switch.references.end(),
            "media source snapshot should retain the primary media reference link");
    require(selected_reference_link->version_id == primary_reference_revision_id,
            "media source snapshot should point at the selected primary media reference head");

    const AudioVersionTree selected_primary_reference_version_tree =
        require_ok(database.build_version_tree(primary_reference_subject),
                   "primary media reference version tree rebuild after head switch failed");
    require_ok(selected_primary_reference_version_tree.validate(),
               "primary media reference version tree validation after head switch failed");
    require(selected_primary_reference_version_tree.head_version_id == primary_reference_revision_id,
            "primary media reference version tree head should move to the selected main branch head");

    auto session_graph_after_reference_switch =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "session identity graph after media reference head switch failed");
    require(session_graph_after_reference_switch.session.version_id ==
                selected_session_head_after_reference_switch,
            "session graph should resolve the refreshed session head after media reference switch");
    require(session_graph_after_reference_switch.project.version_id ==
                selected_project_head_after_reference_switch,
            "session graph should resolve the refreshed project head after media reference switch");
    require(session_graph_after_reference_switch.tracks.size() == 1,
            "session graph after media reference head switch should keep one track");
    require(session_graph_after_reference_switch.tracks.front().clips.size() == 1,
            "session graph after media reference head switch should keep one clip");
    require(session_graph_after_reference_switch.tracks.front().clips.front().media_references.front()
                .version_id == primary_reference_revision_id,
            "session graph should resolve the selected primary media reference head");

    const AudioObjectHandle source_subject{AudioProjectObjectKind::MediaSource, source_id.raw()};
    const size_t source_version_count_before =
        database.versions_for_subject(source_subject).size();
    require(source_version_count_before >= 1,
            "media source should already have a formal version");

    AudioVersionCreateInfo source_revision;
    source_revision.subject = source_subject;
    source_revision.label = "source_reconform";
    source_revision.note = "media source revision appended through the formal version tree";
    source_revision.approval_state = AudioApprovalState::InReview;
    source_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId source_revision_id =
        require_ok(database.append_version(source_revision),
                   "media source revision append failed");
    require(!source_revision_id.is_nil(), "media source revision id should not be nil");
    require(database.versions_for_subject(source_subject).size() == source_version_count_before + 1,
            "media source version count did not advance");
    require(database.branch_heads_for_subject(source_subject).size() == 1,
            "media source should have one branch head after linear revision");
    promote_version_to_delivery_ready(database, source_revision_id, "media source revision");

    AudioVersionCreateInfo source_branch_revision;
    source_branch_revision.subject = source_subject;
    source_branch_revision.parent_id = selected_source_head_after_reference_switch;
    source_branch_revision.label = "source_alt_conform";
    source_branch_revision.branch_name = "alt_source";
    source_branch_revision.note =
        "branch away from the deliverable media source without replacing the main head";
    source_branch_revision.approval_state = AudioApprovalState::ChangesRequested;
    source_branch_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId source_branch_revision_id =
        require_ok(database.append_version(source_branch_revision),
                   "media source branch revision append failed");
    require(!source_branch_revision_id.is_nil(),
            "media source branch revision id should not be nil");
    require(database.versions_for_subject(source_subject).size() == source_version_count_before + 2,
            "media source branch revision should advance the formal version count");
    require(database.branch_heads_for_subject(source_subject).size() == 2,
            "media source should expose both branch heads after branching");

    const AudioVersionTree source_version_tree =
        require_ok(database.build_version_tree(source_subject),
                   "media source version tree build failed");
    require_ok(source_version_tree.validate(),
               "media source version tree validation failed");
    require(source_version_tree.head_version_id == source_branch_revision_id,
            "media source version tree head should point at the alternate revision");
    require(source_version_tree.latest_approved_version_id == source_revision_id,
            "media source version tree latest approved version should stay on the main branch");
    require(source_version_tree.latest_deliverable_version_id == source_revision_id,
            "media source version tree latest deliverable version should stay on the main branch");

    const AudioVersionId propagated_reference_head_after_source_append =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "primary media reference ref after media source append failed")
            .version_id;
    const AudioVersionId propagated_clip_head_after_source_append =
        require_ok(database.clip_ref(clip_id), "clip ref after media source append failed").version_id;
    const AudioVersionId propagated_track_head_after_source_append =
        require_ok(database.track_ref(track_id), "track ref after media source append failed").version_id;
    const AudioVersionId propagated_session_head_after_source_append =
        require_ok(database.session_ref(session_id),
                   "session ref after media source append failed")
            .version_id;
    const AudioVersionId propagated_project_head_after_source_append =
        require_ok(database.project_ref(), "project ref after media source append failed").version_id;
    require(propagated_reference_head_after_source_append != selected_primary_reference_head,
            "media reference head should advance when media source append_version moves the source head");
    require(propagated_clip_head_after_source_append != selected_clip_head_after_reference_switch,
            "clip head should advance when media source append_version moves the source head");
    require(propagated_track_head_after_source_append != selected_track_head_after_reference_switch,
            "track head should advance when media source append_version moves the source head");
    require(propagated_session_head_after_source_append != selected_session_head_after_reference_switch,
            "session head should advance when media source append_version moves the source head");
    require(propagated_project_head_after_source_append != selected_project_head_after_reference_switch,
            "project head should advance when media source append_version moves the source head");
    const AudioMediaReferenceVersionSnapshot propagated_reference_snapshot_after_source_append =
        require_ok(database.media_reference_version_snapshot(primary_reference_id,
                                                            propagated_reference_head_after_source_append),
                   "media reference snapshot after media source append failed");
    require(propagated_reference_snapshot_after_source_append.media_source.version_id ==
                source_branch_revision_id,
            "media reference snapshot should point at the appended media source branch head");

    const AudioVersionId reference_head_before_source_switch =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "primary media reference ref before media source head switch failed")
            .version_id;
    const AudioVersionId clip_head_before_source_switch =
        require_ok(database.clip_ref(clip_id), "clip ref before media source head switch failed")
            .version_id;
    const AudioVersionId track_head_before_source_switch =
        require_ok(database.track_ref(track_id), "track ref before media source head switch failed")
            .version_id;
    const AudioVersionId session_head_before_source_switch =
        require_ok(database.session_ref(session_id),
                   "session ref before media source head switch failed")
            .version_id;
    const AudioVersionId project_head_before_source_switch =
        require_ok(database.project_ref(), "project ref before media source head switch failed")
            .version_id;
    require(require_ok(database.media_source_ref(source_id),
                       "media source ref before head switch failed")
                    .version_id == source_branch_revision_id,
            "media source head should start on the alternate branch");

    auto non_branch_source_switch_res =
        database.set_subject_head_version(source_subject, selected_source_head_after_reference_switch);
    require(!non_branch_source_switch_res.ok(),
            "media source head switch should reject non-branch-head revisions");
    require(non_branch_source_switch_res.error().code() == StatusCode::FailedPrecondition,
            "non-branch-head media source selection should fail with failed-precondition");
    require(require_ok(database.media_source_ref(source_id),
                       "media source ref after rejected head switch failed")
                    .version_id == source_branch_revision_id,
            "rejected media source head switch should preserve the existing branch head");

    require_ok(database.set_subject_head_version(source_subject, source_revision_id),
               "media source head switch back to the main branch failed");
    const AudioVersionId selected_source_head_after_source_switch =
        require_ok(database.media_source_ref(source_id),
                   "media source ref after head switch failed")
            .version_id;
    const AudioVersionId selected_reference_head_after_source_switch =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "primary media reference ref after media source head switch failed")
            .version_id;
    const AudioVersionId selected_clip_head_after_source_switch =
        require_ok(database.clip_ref(clip_id), "clip ref after media source head switch failed")
            .version_id;
    const AudioVersionId selected_track_head_after_source_switch =
        require_ok(database.track_ref(track_id), "track ref after media source head switch failed")
            .version_id;
    const AudioVersionId selected_session_head_after_source_switch =
        require_ok(database.session_ref(session_id),
                   "session ref after media source head switch failed")
            .version_id;
    const AudioVersionId selected_project_head_after_source_switch =
        require_ok(database.project_ref(), "project ref after media source head switch failed")
            .version_id;
    require(selected_source_head_after_source_switch == source_revision_id,
            "media source head switch should select the requested main branch head");
    require(selected_reference_head_after_source_switch != reference_head_before_source_switch,
            "media reference head should advance after the media source head switch");
    require(selected_clip_head_after_source_switch != clip_head_before_source_switch,
            "clip head should advance after the media source head switch");
    require(selected_track_head_after_source_switch != track_head_before_source_switch,
            "track head should advance after the media source head switch");
    require(selected_session_head_after_source_switch != session_head_before_source_switch,
            "session head should advance after the media source head switch");
    require(selected_project_head_after_source_switch != project_head_before_source_switch,
            "project head should advance after the media source head switch");

    const AudioMediaReferenceVersionSnapshot reference_snapshot_after_source_switch =
        require_ok(database.media_reference_version_snapshot(primary_reference_id,
                                                            selected_reference_head_after_source_switch),
                   "media reference snapshot after media source head switch failed");
    require(reference_snapshot_after_source_switch.media_source.version_id == source_revision_id,
            "media reference snapshot should point at the selected media source head");

    const AudioClipVersionSnapshot clip_snapshot_after_source_switch =
        require_ok(database.clip_version_snapshot(clip_id, selected_clip_head_after_source_switch),
                   "clip snapshot after media source head switch failed");
    require(clip_snapshot_after_source_switch.primary_media_reference.version_id ==
                selected_reference_head_after_source_switch,
            "clip snapshot should point at the refreshed media reference head");

    const AudioVersionTree selected_source_version_tree =
        require_ok(database.build_version_tree(source_subject),
                   "media source version tree rebuild after head switch failed");
    require_ok(selected_source_version_tree.validate(),
               "media source version tree validation after head switch failed");
    require(selected_source_version_tree.head_version_id == source_revision_id,
            "media source version tree head should move to the selected main branch head");

    auto session_graph_after_source_switch =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "session identity graph after media source head switch failed");
    require(session_graph_after_source_switch.session.version_id ==
                selected_session_head_after_source_switch,
            "session graph should resolve the refreshed session head after media source switch");
    require(session_graph_after_source_switch.project.version_id ==
                selected_project_head_after_source_switch,
            "session graph should resolve the refreshed project head after media source switch");
    require(session_graph_after_source_switch.tracks.front().clips.front().media_references.front()
                .version_id == selected_reference_head_after_source_switch,
            "session graph should resolve the refreshed media reference head after media source switch");
    require(session_graph_after_source_switch.tracks.front()
                .clips.front()
                .media_reference_source_bindings.front()
                .media_source.version_id == source_revision_id,
            "session graph should resolve the selected media source head");

    const AudioObjectHandle track_subject{AudioProjectObjectKind::Track, track_id.raw()};
    const size_t track_version_count_before =
        database.versions_for_subject(track_subject).size();
    require(track_version_count_before >= 1,
            "track should already have a formal version");

    AudioVersionCreateInfo track_revision;
    track_revision.subject = track_subject;
    track_revision.label = "track_bus_rebalance";
    track_revision.note = "track revision appended through the formal version tree";
    track_revision.approval_state = AudioApprovalState::InReview;
    track_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId track_revision_id =
        require_ok(database.append_version(track_revision), "track revision append failed");
    require(!track_revision_id.is_nil(), "track revision id should not be nil");
    require(database.versions_for_subject(track_subject).size() == track_version_count_before + 1,
            "track version count did not advance");
    require(database.branch_heads_for_subject(track_subject).size() == 1,
            "track should have one branch head after linear revision");
    promote_version_to_delivery_ready(database, track_revision_id, "track revision");

    AudioVersionCreateInfo track_branch_revision;
    track_branch_revision.subject = track_subject;
    track_branch_revision.parent_id = selected_track_head_after_source_switch;
    track_branch_revision.label = "track_alt_balance";
    track_branch_revision.branch_name = "alt_balance";
    track_branch_revision.note =
        "branch away from the deliverable track without replacing the main head";
    track_branch_revision.approval_state = AudioApprovalState::ChangesRequested;
    track_branch_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId track_branch_revision_id =
        require_ok(database.append_version(track_branch_revision),
                   "track branch revision append failed");
    require(!track_branch_revision_id.is_nil(),
            "track branch revision id should not be nil");
    require(database.versions_for_subject(track_subject).size() == track_version_count_before + 2,
            "track branch revision should advance the formal version count");
    require(database.branch_heads_for_subject(track_subject).size() == 2,
            "track should expose both branch heads after branching");

    const AudioVersionTree track_version_tree =
        require_ok(database.build_version_tree(track_subject), "track version tree build failed");
    require_ok(track_version_tree.validate(), "track version tree validation failed");
    require(track_version_tree.head_version_id == track_branch_revision_id,
            "track version tree head should point at the alternate revision");
    require(track_version_tree.latest_approved_version_id == track_revision_id,
            "track version tree latest approved version should stay on the main branch");
    require(track_version_tree.latest_deliverable_version_id == track_revision_id,
            "track version tree latest deliverable version should stay on the main branch");
    require(track_version_tree.branch_head_ids.size() == 2,
            "track version tree should list both branch heads");

    const AudioVersionId propagated_session_head_after_track_append =
        require_ok(database.session_ref(session_id), "session ref after track append failed").version_id;
    const AudioVersionId propagated_project_head_after_track_append =
        require_ok(database.project_ref(), "project ref after track append failed").version_id;
    require(propagated_session_head_after_track_append != selected_session_head_after_source_switch,
            "session head should advance when track append_version moves the track head");
    require(propagated_project_head_after_track_append != selected_project_head_after_source_switch,
            "project head should advance when track append_version moves the track head");
    const AudioSessionVersionSnapshot propagated_session_snapshot_after_track_append =
        require_ok(database.session_version_snapshot(session_id, propagated_session_head_after_track_append),
                   "session snapshot after track append failed");
    require(propagated_session_snapshot_after_track_append.tracks.front().version_id ==
                track_branch_revision_id,
            "session snapshot should point at the appended track branch head");
    const AudioProjectVersionSnapshot propagated_project_snapshot_after_track_append =
        require_ok(database.project_version_snapshot(propagated_project_head_after_track_append),
                   "project snapshot after track append failed");
    require(propagated_project_snapshot_after_track_append.sessions.front().version_id ==
                propagated_session_head_after_track_append,
            "project snapshot should point at the propagated session head after track append");

    const AudioVersionId clip_head_before_track_switch =
        require_ok(database.clip_ref(clip_id), "clip ref before track head switch failed").version_id;
    const AudioVersionId session_head_before_track_switch =
        require_ok(database.session_ref(session_id), "session ref before track head switch failed")
            .version_id;
    const AudioVersionId project_head_before_track_switch =
        require_ok(database.project_ref(), "project ref before track head switch failed").version_id;
    require(require_ok(database.track_ref(track_id), "track ref before head switch failed").version_id ==
                track_branch_revision_id,
            "track head should start on the alternate branch");

    auto non_branch_track_switch_res =
        database.set_subject_head_version(track_subject, selected_track_head_after_source_switch);
    require(!non_branch_track_switch_res.ok(),
            "track head switch should reject non-branch-head revisions");
    require(non_branch_track_switch_res.error().code() == StatusCode::FailedPrecondition,
            "non-branch-head track selection should fail with failed-precondition");
    require(require_ok(database.track_ref(track_id), "track ref after rejected head switch failed").version_id ==
                track_branch_revision_id,
            "rejected track head switch should preserve the existing branch head");

    require_ok(database.set_subject_head_version(track_subject, track_revision_id),
               "track head switch back to the main branch failed");
    const AudioVersionId selected_track_head_after_track_switch =
        require_ok(database.track_ref(track_id), "track ref after head switch failed").version_id;
    const AudioVersionId selected_session_head_after_track_switch =
        require_ok(database.session_ref(session_id), "session ref after track head switch failed")
            .version_id;
    const AudioVersionId selected_project_head_after_track_switch =
        require_ok(database.project_ref(), "project ref after track head switch failed").version_id;
    require(selected_track_head_after_track_switch == track_revision_id,
            "track head switch should select the requested main branch head");
    require(selected_session_head_after_track_switch != session_head_before_track_switch,
            "session head should advance after the track head switch");
    require(selected_project_head_after_track_switch != project_head_before_track_switch,
            "project head should advance after the track head switch");
    require(require_ok(database.clip_ref(clip_id), "clip ref after track head switch failed").version_id ==
                clip_head_before_track_switch,
            "clip head should remain stable after the track head switch");

    const AudioSessionVersionSnapshot session_snapshot_after_track_switch =
        require_ok(database.session_version_snapshot(session_id, selected_session_head_after_track_switch),
                   "session snapshot after track head switch failed");
    require(session_snapshot_after_track_switch.tracks.size() == 1,
            "session snapshot after track head switch should keep one track");
    require(session_snapshot_after_track_switch.tracks.front().version_id == track_revision_id,
            "session snapshot should point at the selected track head");

    const AudioProjectVersionSnapshot project_snapshot_after_track_switch =
        require_ok(database.project_version_snapshot(selected_project_head_after_track_switch),
                   "project snapshot after track head switch failed");
    require(project_snapshot_after_track_switch.sessions.size() == 1,
            "project snapshot after track head switch should keep one session");
    require(project_snapshot_after_track_switch.sessions.front().version_id ==
                selected_session_head_after_track_switch,
            "project snapshot should point at the refreshed session head");

    const AudioVersionTree selected_track_version_tree =
        require_ok(database.build_version_tree(track_subject),
                   "track version tree rebuild after head switch failed");
    require_ok(selected_track_version_tree.validate(),
               "track version tree validation after head switch failed");
    require(selected_track_version_tree.head_version_id == track_revision_id,
            "track version tree head should move to the selected main branch head");

    auto session_graph_after_track_switch =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "session identity graph after track head switch failed");
    require(session_graph_after_track_switch.session.version_id == selected_session_head_after_track_switch,
            "session graph should resolve the refreshed session head after track switch");
    require(session_graph_after_track_switch.project.version_id == selected_project_head_after_track_switch,
            "session graph should resolve the refreshed project head after track switch");
    require(session_graph_after_track_switch.tracks.size() == 1,
            "session graph after track head switch should keep one track");
    require(session_graph_after_track_switch.tracks.front().track.version_id == track_revision_id,
            "session graph should resolve the selected track head");
    require(session_graph_after_track_switch.tracks.front().clips.front().clip.version_id ==
                clip_head_before_track_switch,
            "session graph should preserve the current clip head after track switch");

    const AudioObjectHandle session_subject{AudioProjectObjectKind::Session, session_id.raw()};
    const size_t session_version_count_before =
        database.versions_for_subject(session_subject).size();
    require(session_version_count_before >= 1,
            "session should already have a formal version");

    AudioVersionCreateInfo session_revision;
    session_revision.subject = session_subject;
    session_revision.label = "session_stem_layout";
    session_revision.note = "session revision appended through the formal version tree";
    session_revision.approval_state = AudioApprovalState::InReview;
    session_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId session_revision_id =
        require_ok(database.append_version(session_revision), "session revision append failed");
    require(!session_revision_id.is_nil(), "session revision id should not be nil");
    require(database.versions_for_subject(session_subject).size() == session_version_count_before + 1,
            "session version count did not advance");
    require(database.branch_heads_for_subject(session_subject).size() == 1,
            "session should have one branch head after linear revision");
    promote_version_to_delivery_ready(database, session_revision_id, "session revision");

    AudioVersionCreateInfo session_branch_revision;
    session_branch_revision.subject = session_subject;
    session_branch_revision.parent_id = selected_session_head_after_track_switch;
    session_branch_revision.label = "session_alt_layout";
    session_branch_revision.branch_name = "alt_session";
    session_branch_revision.note =
        "branch away from the deliverable session without replacing the main head";
    session_branch_revision.approval_state = AudioApprovalState::ChangesRequested;
    session_branch_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId session_branch_revision_id =
        require_ok(database.append_version(session_branch_revision),
                   "session branch revision append failed");
    require(!session_branch_revision_id.is_nil(),
            "session branch revision id should not be nil");
    require(database.versions_for_subject(session_subject).size() ==
                session_version_count_before + 2,
            "session branch revision should advance the formal version count");
    require(database.branch_heads_for_subject(session_subject).size() == 2,
            "session should expose both branch heads after branching");

    const AudioVersionTree session_version_tree =
        require_ok(database.build_version_tree(session_subject), "session version tree build failed");
    require_ok(session_version_tree.validate(), "session version tree validation failed");
    require(session_version_tree.head_version_id == session_branch_revision_id,
            "session version tree head should point at the alternate revision");
    require(session_version_tree.latest_approved_version_id == session_revision_id,
            "session version tree latest approved version should stay on the main branch");
    require(session_version_tree.latest_deliverable_version_id == session_revision_id,
            "session version tree latest deliverable version should stay on the main branch");
    require(session_version_tree.branch_head_ids.size() == 2,
            "session version tree should list both branch heads");

    const AudioVersionId propagated_project_head_after_session_append =
        require_ok(database.project_ref(), "project ref after session append failed").version_id;
    require(propagated_project_head_after_session_append != selected_project_head_after_track_switch,
            "project head should advance when session append_version moves the session head");
    const AudioProjectVersionSnapshot propagated_project_snapshot_after_session_append =
        require_ok(database.project_version_snapshot(propagated_project_head_after_session_append),
                   "project snapshot after session append failed");
    require(propagated_project_snapshot_after_session_append.sessions.front().version_id ==
                session_branch_revision_id,
            "project snapshot should point at the appended session branch head");
    auto session_graph_after_session_append =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "session identity graph after session append failed");
    require(session_graph_after_session_append.session.version_id == session_branch_revision_id,
            "session graph should resolve the appended session branch head");
    require(session_graph_after_session_append.project.version_id ==
                propagated_project_head_after_session_append,
            "session graph should resolve the propagated project head after session append");

    const AudioVersionId track_head_before_session_switch =
        require_ok(database.track_ref(track_id), "track ref before session head switch failed").version_id;
    const AudioVersionId project_head_before_session_switch =
        require_ok(database.project_ref(), "project ref before session head switch failed").version_id;
    require(require_ok(database.session_ref(session_id), "session ref before head switch failed").version_id ==
                session_branch_revision_id,
            "session head should start on the alternate branch");

    auto non_branch_session_switch_res =
        database.set_subject_head_version(session_subject, selected_session_head_after_track_switch);
    require(!non_branch_session_switch_res.ok(),
            "session head switch should reject non-branch-head revisions");
    require(non_branch_session_switch_res.error().code() == StatusCode::FailedPrecondition,
            "non-branch-head session selection should fail with failed-precondition");
    require(require_ok(database.session_ref(session_id), "session ref after rejected head switch failed")
                    .version_id == session_branch_revision_id,
            "rejected session head switch should preserve the existing branch head");

    require_ok(database.set_subject_head_version(session_subject, session_revision_id),
               "session head switch back to the main branch failed");
    const AudioVersionId selected_session_head_after_session_switch =
        require_ok(database.session_ref(session_id), "session ref after head switch failed").version_id;
    const AudioVersionId selected_project_head_after_session_switch =
        require_ok(database.project_ref(), "project ref after session head switch failed").version_id;
    require(selected_session_head_after_session_switch == session_revision_id,
            "session head switch should select the requested main branch head");
    require(selected_project_head_after_session_switch != project_head_before_session_switch,
            "project head should advance after the session head switch");
    require(require_ok(database.track_ref(track_id), "track ref after session head switch failed").version_id ==
                track_head_before_session_switch,
            "track head should remain stable after the session head switch");

    const AudioProjectVersionSnapshot project_snapshot_after_session_switch =
        require_ok(database.project_version_snapshot(selected_project_head_after_session_switch),
                   "project snapshot after session head switch failed");
    require(project_snapshot_after_session_switch.sessions.size() == 1,
            "project snapshot after session head switch should keep one session");
    require(project_snapshot_after_session_switch.sessions.front().version_id == session_revision_id,
            "project snapshot should point at the selected session head");

    const AudioVersionTree selected_session_version_tree =
        require_ok(database.build_version_tree(session_subject),
                   "session version tree rebuild after head switch failed");
    require_ok(selected_session_version_tree.validate(),
               "session version tree validation after head switch failed");
    require(selected_session_version_tree.head_version_id == session_revision_id,
            "session version tree head should move to the selected main branch head");

    auto session_graph_after_session_switch =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "session identity graph after session head switch failed");
    require(session_graph_after_session_switch.session.version_id ==
                selected_session_head_after_session_switch,
            "session graph should resolve the refreshed session head after session switch");
    require(session_graph_after_session_switch.project.version_id ==
                selected_project_head_after_session_switch,
            "session graph should resolve the refreshed project head after session switch");
    require(session_graph_after_session_switch.tracks.front().track.version_id ==
                track_head_before_session_switch,
            "session graph should preserve the current track head after session switch");

    const AudioObjectHandle project_subject{AudioProjectObjectKind::Project,
                                            database.project_id().raw()};
    const size_t project_version_count_before =
        database.versions_for_subject(project_subject).size();
    require(project_version_count_before >= 1,
            "project should already have a formal version");

    AudioVersionCreateInfo project_revision;
    project_revision.subject = project_subject;
    project_revision.label = "project_delivery_freeze";
    project_revision.note = "project revision appended through the formal version tree";
    project_revision.approval_state = AudioApprovalState::InReview;
    project_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId project_revision_id =
        require_ok(database.append_version(project_revision), "project revision append failed");
    require(!project_revision_id.is_nil(), "project revision id should not be nil");
    require(database.versions_for_subject(project_subject).size() == project_version_count_before + 1,
            "project version count did not advance");
    require(database.branch_heads_for_subject(project_subject).size() == 1,
            "project should have one branch head after linear revision");
    promote_version_to_delivery_ready(database, project_revision_id, "project revision");

    AudioVersionCreateInfo project_branch_revision;
    project_branch_revision.subject = project_subject;
    project_branch_revision.parent_id = selected_project_head_after_session_switch;
    project_branch_revision.label = "project_alt_delivery";
    project_branch_revision.branch_name = "alt_project";
    project_branch_revision.note =
        "branch away from the deliverable project without replacing the main head";
    project_branch_revision.approval_state = AudioApprovalState::InReview;
    project_branch_revision.delivery_state = AudioDeliveryState::Working;
    const AudioVersionId project_branch_revision_id =
        require_ok(database.append_version(project_branch_revision),
                   "project branch revision append failed");
    require(!project_branch_revision_id.is_nil(),
            "project branch revision id should not be nil");
    require(database.versions_for_subject(project_subject).size() ==
                project_version_count_before + 2,
            "project branch revision should advance the formal version count");
    require(database.branch_heads_for_subject(project_subject).size() == 2,
            "project should expose both branch heads after branching");

    const AudioVersionTree project_version_tree =
        require_ok(database.build_version_tree(project_subject), "project version tree build failed");
    require_ok(project_version_tree.validate(), "project version tree validation failed");
    require(project_version_tree.head_version_id == project_branch_revision_id,
            "project version tree head should point at the alternate revision");
    require(project_version_tree.latest_approved_version_id == project_revision_id,
            "project version tree latest approved version should stay on the main branch");
    require(project_version_tree.latest_deliverable_version_id == project_revision_id,
            "project version tree latest deliverable version should stay on the main branch");
    require(project_version_tree.branch_head_ids.size() == 2,
            "project version tree should list both branch heads");

    const AudioVersionId session_head_before_project_switch =
        require_ok(database.session_ref(session_id), "session ref before project head switch failed")
            .version_id;
    require(require_ok(database.project_ref(), "project ref before head switch failed").version_id ==
                project_branch_revision_id,
            "project head should start on the alternate branch");

    auto non_branch_project_switch_res =
        database.set_subject_head_version(project_subject, selected_project_head_after_session_switch);
    require(!non_branch_project_switch_res.ok(),
            "project head switch should reject non-branch-head revisions");
    require(non_branch_project_switch_res.error().code() == StatusCode::FailedPrecondition,
            "non-branch-head project selection should fail with failed-precondition");
    require(require_ok(database.project_ref(), "project ref after rejected head switch failed").version_id ==
                project_branch_revision_id,
            "rejected project head switch should preserve the existing branch head");

    require_ok(database.set_subject_head_version(project_subject, project_revision_id),
               "project head switch back to the main branch failed");
    const AudioVersionId selected_project_head_after_project_switch =
        require_ok(database.project_ref(), "project ref after project head switch failed").version_id;
    require(selected_project_head_after_project_switch == project_revision_id,
            "project head switch should select the requested main branch head");
    require(require_ok(database.session_ref(session_id), "session ref after project head switch failed")
                    .version_id == session_head_before_project_switch,
            "session head should remain stable after the project head switch");

    const AudioProjectVersionSnapshot project_snapshot_after_project_switch =
        require_ok(database.project_version_snapshot(selected_project_head_after_project_switch),
                   "project snapshot after project head switch failed");
    require(project_snapshot_after_project_switch.sessions.size() == 1,
            "project snapshot after project head switch should keep one session");
    require(project_snapshot_after_project_switch.sessions.front().version_id ==
                session_head_before_project_switch,
            "project snapshot should preserve the current session head after project switch");

    const AudioVersionTree selected_project_version_tree =
        require_ok(database.build_version_tree(project_subject),
                   "project version tree rebuild after head switch failed");
    require_ok(selected_project_version_tree.validate(),
               "project version tree validation after head switch failed");
    require(selected_project_version_tree.head_version_id == project_revision_id,
            "project version tree head should move to the selected main branch head");

    auto project_graph_after_project_switch =
        require_ok(database.build_project_identity_graph({}, true),
                   "project identity graph after project head switch failed");
    require(project_graph_after_project_switch.project.version_id ==
                selected_project_head_after_project_switch,
            "project graph should resolve the refreshed project head after project switch");
    require(project_graph_after_project_switch.sessions.size() == 1,
            "project graph after project head switch should keep one session");
    require(project_graph_after_project_switch.sessions.front().session.version_id ==
                session_head_before_project_switch,
            "project graph should preserve the current session head after project switch");

    AudioTrackCreateInfo track2_info;
    track2_info.session_id = session_id;
    track2_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track2_info.name = "FX 1";
    track2_info.role = AudioTrackRole::Effects;
    track2_info.channel_count = 1;
    const AudioTrackId track2_id =
        require_ok(database.create_track(track2_info), "second track creation failed");

    AudioMediaImportSpec media_import_2 = media_import;
    media_import_2.project_asset_id = StableId::generate();
    media_import_2.display_name = "fx_hit_01.wav";
    media_import_2.source_path = (root / "media" / "fx_hit_01.wav").string();
    media_import_2.total_samples = 24000;
    const AudioMediaSourceId source2_id =
        require_ok(database.import_media(media_import_2), "second media import failed");

    AudioClipCreateInfo clip2_info;
    clip2_info.session_id = session_id;
    clip2_info.track_id = track2_id;
    clip2_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip2_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    clip2_info.name = "Hit";
    clip2_info.media_source_id = source2_id;
    clip2_info.timeline_start_samples = 48000;
    clip2_info.duration_samples = 12000;
    clip2_info.source_in_samples = 0;
    clip2_info.rate_scalar = 1.0;
    clip2_info.preserve_pitch = false;
    const AudioClipId clip2_id =
        require_ok(database.create_clip(clip2_info), "second clip creation failed");
    require(!clip2_id.is_nil(), "second clip id should not be nil");

    const AudioSessionVersionSnapshot historical_session_snapshot =
        require_ok(database.session_version_snapshot(session_id, deliverable_session_version),
                   "historical session snapshot lookup failed");
    require(historical_session_snapshot.tracks.size() == 1,
            "historical session snapshot should keep exactly one track");
    require(historical_session_snapshot.tracks.front().object.id == track_id.raw(),
            "historical session snapshot should preserve the original track");
    const AudioTrackVersionSnapshot historical_track_snapshot =
        require_ok(database.track_version_snapshot(track_id, historical_session_snapshot.tracks.front().version_id),
                   "historical track snapshot lookup failed");
    require(historical_track_snapshot.clips.size() == 1,
            "historical track snapshot should keep exactly one clip");
    require(historical_track_snapshot.clips.front().version_id == deliverable_clip_version,
            "historical track snapshot should preserve the deliverable clip version");

    const AudioProjectVersionSnapshot historical_project_snapshot =
        require_ok(database.project_version_snapshot(deliverable_project_version),
                   "historical project snapshot lookup failed");
    require(historical_project_snapshot.sessions.size() == 1,
            "historical project snapshot should keep exactly one session");
    require(historical_project_snapshot.sessions.front().version_id == deliverable_session_version,
            "historical project snapshot should preserve the deliverable session version");

    auto deliverable_primary_session_graph =
        require_ok(database.build_session_identity_graph(session_id, deliverable_session_version, false),
                   "deliverable primary-only session identity graph build failed");
    require(deliverable_primary_session_graph.project.version_id == deliverable_project_version,
            "deliverable primary-only session graph should resolve the matching project version");
    require_session_graph_formal_membership(deliverable_primary_session_graph,
                                            false,
                                            "deliverable primary-only session graph");

    auto historical_session_graph =
        require_ok(database.build_session_identity_graph(session_id, deliverable_session_version, true),
                   "historical session identity graph build failed");
    require(historical_session_graph.project.version_id == deliverable_project_version,
            "historical session graph should resolve the matching project version");
    require_session_graph_formal_membership(historical_session_graph,
                                            true,
                                            "historical session graph");

    auto historical_project_graph =
        require_ok(database.build_project_identity_graph(deliverable_project_version, true),
                   "historical project identity graph build failed");
    require(historical_project_graph.sessions.size() == 1,
            "historical project graph session count mismatch");
    require(historical_project_graph.sessions.front().tracks.size() == 1,
            "historical project graph should not include later tracks");

    AudioSessionCreateInfo session_b_info = session_info;
    session_b_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_b_info.owner = "session-owner-b";
    session_b_info.notes = "alt mix session";
    session_b_info.settings.name = "Alt Mix Session";
    session_b_info.settings.start_sample = 48000;
    const AudioSessionId session_b_id =
        require_ok(database.create_session(session_b_info), "second session creation failed");
    require(database.session_count() == 2, "unexpected session count after second session");
    require(database.active_session_id() == session_id,
            "active session should remain session A before the switch");
    auto clear_active_session_res = database.set_active_session({});
    require(!clear_active_session_res.ok(),
            "clearing the active session while sessions exist should be rejected");
    require(clear_active_session_res.error().code() == StatusCode::FailedPrecondition,
            "clearing the active session should fail with failed-precondition");
    require(database.active_session_id() == session_id,
            "rejected active session clear should preserve session A");

    const AudioVersionId old_project_version =
        require_ok(database.project_ref(),
                   "project ref before active session switch failed")
            .version_id;
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "session B historical project scope");
    require_ok(database.set_active_session(session_b_id), "active session switch failed");
    const AudioVersionId new_project_version =
        require_ok(database.project_ref(),
                   "project ref after active session switch failed")
            .version_id;
    require(old_project_version != new_project_version,
            "project head version should advance after switching the active session");

    const AudioProjectVersionSnapshot old_project_snapshot =
        require_ok(database.project_version_snapshot(old_project_version),
                   "old project snapshot lookup failed");
    require(old_project_snapshot.active_session_id == session_id,
            "old project snapshot should preserve session A as active");
    const AudioProjectVersionSnapshot new_project_snapshot =
        require_ok(database.project_version_snapshot(new_project_version),
                   "new project snapshot lookup failed");
    require(new_project_snapshot.active_session_id == session_b_id,
            "new project snapshot should preserve session B as active");

    auto old_active_session_graph =
        require_ok(database.build_project_identity_graph(old_project_version, true),
                   "old active-session project graph build failed");
    require(old_active_session_graph.active_session_id == session_id,
            "old project graph should preserve session A as active");
    auto new_active_session_graph =
        require_ok(database.build_project_identity_graph(new_project_version, true),
                   "new active-session project graph build failed");
    require(new_active_session_graph.active_session_id == session_b_id,
            "new project graph should preserve session B as active");
    const AudioVersionId session_b_version =
        require_ok(database.session_ref(session_b_id), "session B ref failed").version_id;
    auto latest_session_b_graph =
        require_ok(database.build_session_identity_graph(session_b_id, session_b_version, true),
                   "latest session B identity graph build failed");
    require(latest_session_b_graph.project.version_id == new_project_version,
            "default session graph should resolve the latest containing project version");
    auto old_project_scoped_session_b_graph = require_ok(
        database.build_session_identity_graph_for_project(
            session_b_id, session_b_version, old_project_version, true),
        "old project-scoped session B graph build failed");
    require(old_project_scoped_session_b_graph.project.version_id == old_project_version,
            "project-scoped session graph should preserve the requested old project version");
    require(old_project_scoped_session_b_graph.session.version_id == session_b_version,
            "project-scoped session graph should preserve the requested session version");
    auto new_project_scoped_session_b_graph = require_ok(
        database.build_session_identity_graph_for_project(
            session_b_id, session_b_version, new_project_version, true),
        "new project-scoped session B graph build failed");
    require(new_project_scoped_session_b_graph.project.version_id == new_project_version,
            "project-scoped session graph should preserve the requested new project version");
    auto missing_project_scoped_session_b_graph =
        database.build_session_identity_graph_for_project(
            session_b_id, session_b_version, deliverable_project_version, true);
    require(!missing_project_scoped_session_b_graph.ok(),
            "project-scoped session graph should reject project versions that do not contain the session");
    require(missing_project_scoped_session_b_graph.error().code() == StatusCode::FailedPrecondition,
            "missing project-scoped session membership should fail with failed-precondition");

    const auto graph_has_session = [](const AudioProjectIdentityGraph& graph,
                                      AudioSessionId expected_session_id) {
        for (const auto& session_graph : graph.sessions) {
            if (session_graph.session.object.id == expected_session_id.raw()) {
                return true;
            }
        }
        return false;
    };
    require(old_active_session_graph.sessions.size() == 2,
            "old project graph should preserve both sessions");
    require(graph_has_session(old_active_session_graph, session_id),
            "old project graph should include session A");
    require(graph_has_session(old_active_session_graph, session_b_id),
            "old project graph should include session B");
    require(new_active_session_graph.sessions.size() == 2,
            "new project graph should preserve both sessions");
    require(graph_has_session(new_active_session_graph, session_id),
            "new project graph should include session A");
    require(graph_has_session(new_active_session_graph, session_b_id),
            "new project graph should include session B");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_b_id.raw()},
                              "session B");
    const fs::path session_b_export_path = root / "exports" / "session_b_mix.wav";
    AudioExportRequest session_b_latest_export_request;
    session_b_latest_export_request.session_id = session_b_id;
    session_b_latest_export_request.version_id = session_b_version;
    session_b_latest_export_request.destination_path = session_b_export_path.string();
    session_b_latest_export_request.container = "wav";
    require_formal_export_blocked(database.build_export_manifest(session_b_latest_export_request),
                                  "latest project-scoped session B export manifest before project re-approval");

    AudioExportRequest session_b_old_project_export_request = session_b_latest_export_request;
    session_b_old_project_export_request.project_version_id = old_project_version;
    const AudioExportManifest session_b_old_project_manifest =
        require_ok(database.build_export_manifest(session_b_old_project_export_request),
                   "old project-scoped session B export manifest build failed");
    require_ok(session_b_old_project_manifest.validate(),
               "old project-scoped session B export manifest validation failed");
    require(session_b_old_project_manifest.request.project_version_id == old_project_version,
            "old project-scoped session B export request should preserve the requested project version");
    require(session_b_old_project_manifest.project_version_id == old_project_version,
            "old project-scoped session B export manifest should preserve the requested project version");
    const AudioExportManifest repeated_session_b_old_project_manifest =
        require_ok(database.build_export_manifest(session_b_old_project_export_request),
                   "repeated old project-scoped session B export manifest build failed");
    require(repeated_session_b_old_project_manifest.request.id ==
                session_b_old_project_manifest.request.id,
            "same old project-scoped session B export request should reuse the same export id");
    AudioExportRequest repeated_session_b_old_project_request_with_id =
        session_b_old_project_export_request;
    repeated_session_b_old_project_request_with_id.id = session_b_old_project_manifest.request.id;
    const AudioExportManifest repeated_session_b_old_project_manifest_with_id =
        require_ok(database.build_export_manifest(repeated_session_b_old_project_request_with_id),
                   "same old project-scoped session B export request with explicit id failed");
    require(repeated_session_b_old_project_manifest_with_id.request.id ==
                session_b_old_project_manifest.request.id,
            "same old project-scoped session B export request with explicit id should reuse the registered export id");
    AudioExportRequest conflicting_session_b_old_project_export_request =
        session_b_old_project_export_request;
    conflicting_session_b_old_project_export_request.id = AudioExportId::generate();
    auto conflicting_session_b_old_project_export_res =
        database.build_export_manifest(conflicting_session_b_old_project_export_request);
    require(!conflicting_session_b_old_project_export_res.ok(),
            "same old project-scoped session B export request should reject a conflicting explicit export id");
    require(conflicting_session_b_old_project_export_res.error().code() ==
                StatusCode::FailedPrecondition,
            "conflicting explicit export id should fail with failed-precondition");
    require(conflicting_session_b_old_project_export_res.error().message().find(
                "different export id") != std::string::npos,
            "conflicting explicit export id should report export-id uniqueness");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "session B latest project scope");
    const AudioExportManifest session_b_latest_manifest =
        require_ok(database.build_export_manifest(session_b_latest_export_request),
                   "latest project-scoped session B export manifest build failed");
    require_ok(session_b_latest_manifest.validate(),
               "latest project-scoped session B export manifest validation failed");
    require(session_b_latest_manifest.request.project_version_id == new_project_version,
            "default session B export request should resolve the latest containing project version");
    require(session_b_latest_manifest.project_version_id == new_project_version,
            "default session B export manifest should resolve the latest containing project version");
    require(session_b_old_project_manifest.request.id != session_b_latest_manifest.request.id,
            "different project-scoped session B export requests should not reuse the same export id");

    AudioExportRequest invalid_session_b_project_export_request = session_b_latest_export_request;
    invalid_session_b_project_export_request.project_version_id = deliverable_project_version;
    auto invalid_session_b_project_export_res =
        database.build_export_manifest(invalid_session_b_project_export_request);
    require(!invalid_session_b_project_export_res.ok(),
            "session B export manifest should reject project versions that do not contain the session");
    require(invalid_session_b_project_export_res.error().code() == StatusCode::FailedPrecondition,
            "invalid session B project-scoped export manifest should fail with failed-precondition");

    require_ok(database.validate(), "database validation failed before export");

    AudioExportRequest export_request;
    export_request.session_id = session_id;
    export_request.version_id = deliverable_session_version;
    export_request.destination_path = (root / "exports" / "mix_session.wav").string();
    export_request.container = "wav";
    const AudioExportManifest manifest =
        require_ok(database.build_export_manifest(export_request), "export manifest build failed");
    require_ok(manifest.validate(), "export manifest model validation failed");
    require(manifest.database_id == database.database_id(), "manifest database id mismatch");
    require(manifest.session_id == session_id, "manifest session id mismatch");
    require_manifest_formal_membership(manifest, false, "primary-only export manifest");
    AudioExportManifest forged_nonformal_manifest = manifest;
    forged_nonformal_manifest.request.policy = static_cast<AudioTransferPolicy>(99);
    auto forged_nonformal_manifest_res = forged_nonformal_manifest.validate();
    require(!forged_nonformal_manifest_res.ok(),
            "export manifest model validation should reject non-formal transfer policies");
    require(forged_nonformal_manifest_res.error().code() == StatusCode::FailedPrecondition,
            "non-formal export manifest policy should fail with failed-precondition");

    AudioExportRequest all_media_export_request = export_request;
    all_media_export_request.include_all_media_references = true;
    all_media_export_request.destination_path =
        (root / "exports" / "mix_session_deliverable.wav").string();
    const AudioExportManifest all_media_manifest =
        require_ok(database.build_export_manifest(all_media_export_request),
                   "all-media export manifest build failed");
    require_ok(all_media_manifest.validate(), "all-media export manifest model validation failed");
    require_manifest_formal_membership(all_media_manifest, true, "all-media export manifest");
    require(database.export_manifest_count() == 4, "registered export manifest count mismatch");
    const std::vector<AudioExportId> export_ids = database.export_manifest_ids();
    require(export_ids.size() == 4, "registered export manifest id count mismatch");
    std::vector<AudioExportId> expected_export_ids{session_b_latest_manifest.request.id,
                                                   session_b_old_project_manifest.request.id,
                                                   manifest.request.id,
                                                   all_media_manifest.request.id};
    std::sort(expected_export_ids.begin(), expected_export_ids.end());
    require(export_ids == expected_export_ids,
            "registered export manifest ids should be stable and sorted");
    const AudioExportManifest registered_manifest =
        require_ok(database.registered_export_manifest(all_media_manifest.request.id),
                   "registered export manifest lookup failed");
    require(registered_manifest.request.id == all_media_manifest.request.id,
            "registered export manifest id mismatch");
    require(registered_manifest.request.destination_path == all_media_manifest.request.destination_path,
            "registered export manifest destination mismatch");
    auto missing_export_manifest =
        database.registered_export_manifest(AudioExportId::generate());
    require(!missing_export_manifest.ok(),
            "unknown registered export manifest lookup should fail");

    const fs::path manifest_path = root / "exports" / "mix_session_manifest.json";
    const size_t export_manifest_count_before_file_write = database.export_manifest_count();
    require_ok(database.export_manifest_to_file(export_request, manifest_path.string()),
               "export manifest file write failed");
    require(database.export_manifest_count() == export_manifest_count_before_file_write,
            "writing export manifest file should not register a new formal export manifest");
    require(database.export_manifest_ids() == export_ids,
            "writing export manifest file should preserve registered formal export manifest ids");
    require(fs::exists(manifest_path), "export manifest file missing");
    std::ifstream manifest_stream(manifest_path, std::ios::binary);
    require(manifest_stream.good(), "export manifest file open failed");
    const std::string manifest_json((std::istreambuf_iterator<char>(manifest_stream)),
                                    std::istreambuf_iterator<char>());
    require(manifest_json.find("\"version\":6") != std::string::npos,
            "export manifest schema version should advance to 6");
    require(manifest_json.find("\"database_id\":\"" + database.database_id().to_string() + "\"") !=
                std::string::npos,
            "export manifest should persist the formal project database id");
    require(manifest_json.find("\"project_version_id\":\"" + manifest.project_version_id.to_string() + "\"") !=
                std::string::npos,
            "export manifest should persist the scoped formal project version");
    require(manifest_json.find("\"policy\":0") != std::string::npos,
            "export manifest should persist the formal transfer policy");
    const AudioExportManifest manifest_from_file =
        require_ok(database.validate_formal_export_manifest_file(manifest_path.string()),
                   "formal export manifest file validation failed");
    require_same_manifest_registry_order(manifest_from_file,
                                         manifest,
                                         "validated export manifest file");

    const fs::path forged_manifest_path = root / "exports" / "mix_session_manifest_forged.json";
    const std::string forged_manifest_json =
        replace_first_after(manifest_json,
                            "\"export_id\":\"" + manifest.request.id.to_string() + "\"",
                            "\"project_name\":\"" + manifest.project_name + "\"",
                            "\"project_name\":\"Forged Direction06 Project\"");
    {
        std::ofstream forged_manifest_stream(forged_manifest_path, std::ios::binary);
        require(forged_manifest_stream.good(), "forged export manifest file open failed");
        forged_manifest_stream << forged_manifest_json;
    }
    auto forged_manifest_res =
        database.validate_formal_export_manifest_file(forged_manifest_path.string());
    require(!forged_manifest_res.ok(),
            "forged export manifest file should be rejected");
    require(forged_manifest_res.error().code() == StatusCode::FailedPrecondition,
            "forged export manifest file should fail with failed-precondition");

    const fs::path snapshot_path = root / "state" / "audio_project_snapshot.json";
    require_ok(database.save_snapshot(snapshot_path.string()), "snapshot save failed");
    require(fs::exists(snapshot_path), "snapshot file missing");
    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "snapshot serialization failed");
    require(snapshot_json.find("\"policy\":0") != std::string::npos,
            "snapshot should persist the formal export transfer policy");
    const std::string all_media_manifest_anchor =
        "\"export_id\":\"" + all_media_manifest.request.id.to_string() + "\"";
    std::string reordered_manifest_snapshot = snapshot_json;
    reordered_manifest_snapshot = replace_first_after(
        reordered_manifest_snapshot,
        all_media_manifest_anchor,
        "\"media_reference_ids\":" + json_id_array(all_media_manifest.media_reference_ids),
        "\"media_reference_ids\":" + reversed_json_id_array(all_media_manifest.media_reference_ids));
    reordered_manifest_snapshot = replace_first_after(
        reordered_manifest_snapshot,
        all_media_manifest_anchor,
        "\"media_reference_version_ids\":" +
            json_id_array(all_media_manifest.media_reference_version_ids),
        "\"media_reference_version_ids\":" +
            reversed_json_id_array(all_media_manifest.media_reference_version_ids));
    reordered_manifest_snapshot = replace_first_after(
        reordered_manifest_snapshot,
        all_media_manifest_anchor,
        "\"media_source_ids\":" + json_id_array(all_media_manifest.media_source_ids),
        "\"media_source_ids\":" + reversed_json_id_array(all_media_manifest.media_source_ids));
    reordered_manifest_snapshot = replace_first_after(
        reordered_manifest_snapshot,
        all_media_manifest_anchor,
        "\"media_source_version_ids\":" + json_id_array(all_media_manifest.media_source_version_ids),
        "\"media_source_version_ids\":" +
            reversed_json_id_array(all_media_manifest.media_source_version_ids));
    AudioProjectDatabase reordered_manifest_restore;
    require_ok(reordered_manifest_restore.deserialize_snapshot(reordered_manifest_snapshot),
               "snapshot load with reordered formal export registries failed");
    const AudioExportManifest reordered_registered_manifest =
        require_ok(reordered_manifest_restore.registered_export_manifest(all_media_manifest.request.id),
                   "reordered snapshot registered export manifest lookup failed");
    require_same_manifest_registry_order(reordered_registered_manifest,
                                         all_media_manifest,
                                         "reordered snapshot all-media export manifest");
    const AudioExportManifest reordered_validated_manifest =
        require_ok(reordered_manifest_restore.validate_formal_export_manifest(all_media_manifest),
                   "reordered snapshot formal export manifest validation failed");
    require_same_manifest_registry_order(reordered_validated_manifest,
                                         all_media_manifest,
                                         "validated reordered snapshot all-media export manifest");
    const std::string corrupted_snapshot = replace_first_after(
        snapshot_json,
        "\"id\":\"" + deliverable_project_version.to_string() + "\"",
        "\"version_id\":\"" + deliverable_session_version.to_string() + "\"",
        "\"version_id\":\"" + deliverable_track_version.to_string() + "\"");
    AudioProjectDatabase corrupted;
    auto corrupted_load_res = corrupted.deserialize_snapshot(corrupted_snapshot);
    require(!corrupted_load_res.ok(), "corrupted snapshot should be rejected");
    AudioVersionId root_project_version;
    for (const auto* version : database.versions_for_subject(
             {AudioProjectObjectKind::Project, database.project_id().raw()})) {
        if (version != nullptr && version->parent_id.is_nil()) {
            root_project_version = version->id;
            break;
        }
    }
    require(!root_project_version.is_nil(), "project root version lookup failed");
    const std::string cyclic_version_snapshot = replace_first_after(
        snapshot_json,
        "\"id\":\"" + root_project_version.to_string() + "\"",
        "\"parent_id\":\"00000000-0000-0000-0000-000000000000\"",
        "\"parent_id\":\"" + new_project_version.to_string() + "\"");
    AudioProjectDatabase cyclic_versions;
    auto cyclic_versions_res = cyclic_versions.deserialize_snapshot(cyclic_version_snapshot);
    require(!cyclic_versions_res.ok(),
            "snapshot with a cyclic audio version tree should be rejected");
    require(cyclic_versions_res.error().code() == StatusCode::FailedPrecondition,
            "cyclic audio version tree should fail with failed-precondition");
    require(cyclic_versions_res.error().message().find("cycle") != std::string::npos,
            "cyclic audio version tree should report cycle semantics");
    const std::string missing_active_session_snapshot = replace_first_after(
        snapshot_json,
        "\"project\":{",
        "\"active_session_id\":\"" + database.active_session_id().to_string() + "\"",
        "\"active_session_id\":\"00000000-0000-0000-0000-000000000000\"");
    AudioProjectDatabase missing_active_session;
    auto missing_active_session_res =
        missing_active_session.deserialize_snapshot(missing_active_session_snapshot);
    require(!missing_active_session_res.ok(),
            "snapshot with sessions but no active session should be rejected");
    const std::string mismatched_binding_snapshot = replace_first_after(
        snapshot_json,
        "\"id\":\"" + primary_reference_id.to_string() + "\",\"project_id\":\"" +
            database.project_id().to_string() + "\"",
        "\"timeline_object_id\":\"" + primary_reference_binding.timeline_object_id.to_string() + "\"",
        "\"timeline_object_id\":\"" + clip_binding.timeline_object_id.to_string() + "\"");
    AudioProjectDatabase mismatched_binding;
    auto mismatched_binding_res = mismatched_binding.deserialize_snapshot(mismatched_binding_snapshot);
    require(!mismatched_binding_res.ok(),
            "snapshot with mismatched media reference timeline binding should be rejected");
    require(mismatched_binding_res.error().code() == StatusCode::FailedPrecondition,
            "duplicate restored timeline binding should fail with failed-precondition");
    require(mismatched_binding_res.error().message().find("formal timeline object binding") !=
                std::string::npos,
            "duplicate restored timeline binding should report formal binding semantics");

    const std::string duplicate_project_asset_snapshot = replace_first_after(
        snapshot_json,
        "\"id\":\"" + secondary_source_id.to_string() + "\",\"project_id\":\"" +
            database.project_id().to_string() + "\"",
        "\"project_asset_id\":\"" + secondary_media_import.project_asset_id.to_string() + "\"",
        "\"project_asset_id\":\"" + media_import.project_asset_id.to_string() + "\"");
    AudioProjectDatabase duplicate_project_asset;
    auto duplicate_project_asset_res =
        duplicate_project_asset.deserialize_snapshot(duplicate_project_asset_snapshot);
    require(!duplicate_project_asset_res.ok(),
            "snapshot with duplicate project asset media sources should be rejected");
    require(duplicate_project_asset_res.error().code() == StatusCode::FailedPrecondition,
            "duplicate restored project asset binding should fail with failed-precondition");
    require(duplicate_project_asset_res.error().message().find("project asset id") !=
                std::string::npos,
            "duplicate restored project asset binding should report project asset semantics");

    AudioProjectDatabase restored;
    require_ok(restored.load_snapshot(snapshot_path.string()), "snapshot load failed");
    require_ok(restored.validate(), "restored database validation failed");
    require(restored.project_id() == database.project_id(), "restored project id mismatch");
    require(restored.database_id() == database.database_id(), "restored database id mismatch");
    require(restored.active_session_id() == database.active_session_id(), "restored active session mismatch");
    require(restored.session_count() == database.session_count(), "restored session count mismatch");
    require(restored.track_count() == database.track_count(), "restored track count mismatch");
    require(restored.clip_count() == database.clip_count(), "restored clip count mismatch");
    require(restored.media_reference_count() == database.media_reference_count(),
            "restored media reference count mismatch");
    require(restored.version_count() == database.version_count(), "restored version count mismatch");
    require(restored.export_manifest_count() == database.export_manifest_count(),
            "restored export manifest count mismatch");
    const std::vector<AudioExportId> restored_export_ids = restored.export_manifest_ids();
    require(restored_export_ids == export_ids,
            "restored export manifest ids should preserve stable registry order");
    const AudioExportManifest restored_manifest =
        require_ok(restored.build_export_manifest(export_request),
                   "restored primary-only export manifest build failed");
    require_manifest_formal_membership(restored_manifest,
                                       false,
                                       "restored primary-only export manifest");
    const AudioExportManifest restored_all_media_manifest =
        require_ok(restored.build_export_manifest(all_media_export_request),
                   "restored all-media export manifest build failed");
    require_manifest_formal_membership(restored_all_media_manifest,
                                       true,
                                       "restored all-media export manifest");
    const AudioExportManifest restored_registered_manifest =
        require_ok(restored.validate_formal_export_manifest(all_media_manifest),
                   "restored formal export manifest validation failed");
    require(restored_registered_manifest.request.id == all_media_manifest.request.id,
            "restored formal export id mismatch");
    require(restored_registered_manifest.database_id == database.database_id(),
            "restored formal export database id mismatch");
    const AudioExportManifest restored_registered_lookup =
        require_ok(restored.registered_export_manifest(all_media_manifest.request.id),
                   "restored registered export manifest lookup failed");
    require(restored_registered_lookup.request.destination_path ==
                all_media_manifest.request.destination_path,
            "restored registered export manifest destination mismatch");
    AudioExportManifest restored_forged_manifest = all_media_manifest;
    restored_forged_manifest.project_name = "Forged Project Name";
    auto restored_forged_res = restored.validate_formal_export_manifest(restored_forged_manifest);
    require(!restored_forged_res.ok(),
            "restored database should reject forged registered manifests");
    AudioExportManifest restored_forged_database_manifest = all_media_manifest;
    restored_forged_database_manifest.database_id = AudioDatabaseId::generate();
    auto restored_forged_database_res =
        restored.validate_formal_export_manifest(restored_forged_database_manifest);
    require(!restored_forged_database_res.ok(),
            "restored database should reject forged project database ids on formal manifests");
    const AudioIdentityRef restored_reference_owner =
        require_ok(restored.timeline_owner_ref(primary_reference_binding.timeline_object_id),
                   "restored media reference timeline owner lookup failed");
    require(restored_reference_owner.object.kind == AudioProjectObjectKind::MediaReference &&
                restored_reference_owner.object.id == primary_reference_id.raw(),
            "restored media reference owner mismatch");
    const AudioIdentityRef current_primary_reference_ref =
        require_ok(database.media_reference_ref(primary_reference_id),
                   "current media reference ref before restore comparison failed");
    const AudioIdentityRef restored_media_reference_ref =
        require_ok(restored.media_reference_ref(primary_reference_id),
                   "restored media reference ref failed");
    require(restored_media_reference_ref.version_id == current_primary_reference_ref.version_id,
            "restored media reference version mismatch");
    require(restored_media_reference_ref.approval_state ==
                current_primary_reference_ref.approval_state &&
                restored_media_reference_ref.delivery_state ==
                    current_primary_reference_ref.delivery_state,
            "restored media reference status mismatch");
    require(restored_media_reference_ref.timeline_binding.timeline_object_id ==
                primary_reference_binding.timeline_object_id &&
                restored_media_reference_ref.timeline_binding.timeline_kind ==
                    AudioTimelineObjectKind::MediaReference,
            "restored media reference binding mismatch");

    fs::remove_all(root, ec);
}

void assert_session_delivery_readiness_tracks_formal_state_blockers() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_database_readiness_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Delivery Readiness Project";
    project_info.owner = "audio-owner";
    project_info.notes = "delivery readiness smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.notes = "readiness session";
    session_info.settings.name = "Readiness Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
    session_info.settings.frame_rate = Rational(24, 1);
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "Readiness Track";
    track_info.role = AudioTrackRole::Music;
    track_info.channel_count = 2;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "delivery_readiness_take.wav";
    media_import.source_path = (root / "media" / "delivery_readiness_take.wav").string();
    media_import.sample_rate = 48000;
    media_import.channel_count = 2;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Stereo;
    media_import.total_samples = 144000;
    media_import.codec = "pcm_f32le";
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Readiness Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 96000;
    clip_info.source_in_samples = 0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");

    const auto has_blocker_for_kind = [](const AudioSessionDeliveryReadiness& readiness,
                                         AudioProjectObjectKind kind) {
        for (const auto& blocker : readiness.blockers) {
            if (blocker.object.object.kind == kind) {
                return true;
            }
        }
        return false;
    };

    const AudioSessionDeliveryReadiness pending_readiness =
        require_ok(database.session_delivery_readiness(session_id),
                   "pending readiness lookup failed");
    require_ok(pending_readiness.validate(), "pending readiness validation failed");
    require(!pending_readiness.export_ready, "pending readiness should not be export-ready");
    require(pending_readiness.blockers.size() == 6,
            "pending readiness should report blockers for every formal object in the session graph");
    require(has_blocker_for_kind(pending_readiness, AudioProjectObjectKind::Project),
            "pending readiness should include a project blocker");
    require(has_blocker_for_kind(pending_readiness, AudioProjectObjectKind::Session),
            "pending readiness should include a session blocker");
    require(has_blocker_for_kind(pending_readiness, AudioProjectObjectKind::Track),
            "pending readiness should include a track blocker");
    require(has_blocker_for_kind(pending_readiness, AudioProjectObjectKind::Clip),
            "pending readiness should include a clip blocker");
    require(has_blocker_for_kind(pending_readiness, AudioProjectObjectKind::MediaReference),
            "pending readiness should include a media reference blocker");
    require(has_blocker_for_kind(pending_readiness, AudioProjectObjectKind::MediaSource),
            "pending readiness should include a media source blocker");

    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId reference_id = clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "readiness primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "readiness media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "readiness clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "readiness track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "readiness session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "readiness project");

    const AudioVersionId deliverable_session_version =
        require_ok(database.session_ref(session_id), "deliverable session ref failed").version_id;
    const AudioVersionId deliverable_project_version =
        require_ok(database.project_ref(), "deliverable project ref failed").version_id;

    const AudioSessionDeliveryReadiness deliverable_readiness =
        require_ok(database.session_delivery_readiness_for_project(session_id,
                                                                  deliverable_session_version,
                                                                  deliverable_project_version,
                                                                  false),
                   "deliverable readiness lookup failed");
    require_ok(deliverable_readiness.validate(), "deliverable readiness validation failed");
    require(deliverable_readiness.export_ready, "deliverable readiness should report export-ready");
    require(deliverable_readiness.blockers.empty(),
            "deliverable readiness should not report blockers");
    require(deliverable_readiness.project_version_id == deliverable_project_version,
            "deliverable readiness should preserve the requested project version");
    require(deliverable_readiness.session_version_id == deliverable_session_version,
            "deliverable readiness should preserve the requested session version");

    AudioClipUpdateInfo clip_update;
    clip_update.name = "Readiness Clip Revised";
    clip_update.author = "clip-editor";
    clip_update.note = "clip metadata changed after delivery approval";
    require_ok(database.update_clip(clip_id, clip_update), "clip update failed");

    const AudioSessionDeliveryReadiness live_readiness =
        require_ok(database.session_delivery_readiness(session_id), "live readiness lookup failed");
    require_ok(live_readiness.validate(), "live readiness validation failed");
    require(!live_readiness.export_ready,
            "live readiness should fall out of export-ready after a formal clip edit");
    require(has_blocker_for_kind(live_readiness, AudioProjectObjectKind::Project),
            "live readiness should include the propagated project blocker");
    require(has_blocker_for_kind(live_readiness, AudioProjectObjectKind::Session),
            "live readiness should include the propagated session blocker");
    require(has_blocker_for_kind(live_readiness, AudioProjectObjectKind::Track),
            "live readiness should include the propagated track blocker");
    require(has_blocker_for_kind(live_readiness, AudioProjectObjectKind::Clip),
            "live readiness should include the edited clip blocker");

    const AudioSessionDeliveryReadiness historical_readiness =
        require_ok(database.session_delivery_readiness_for_project(session_id,
                                                                  deliverable_session_version,
                                                                  deliverable_project_version,
                                                                  false),
                   "historical readiness lookup failed after live edit");
    require_ok(historical_readiness.validate(), "historical readiness validation failed");
    require(historical_readiness.export_ready,
            "historical readiness should preserve the approved delivery-ready session graph");
    require(historical_readiness.blockers.empty(),
            "historical readiness should remain blocker-free after a later live edit");

    AudioExportRequest historical_export_request;
    historical_export_request.session_id = session_id;
    historical_export_request.version_id = deliverable_session_version;
    historical_export_request.project_version_id = deliverable_project_version;
    historical_export_request.destination_path = (root / "exports" / "historical_ready_mix.wav").string();
    historical_export_request.container = "wav";
    require_ok(database.build_export_manifest(historical_export_request),
               "historical export manifest should still succeed for the ready snapshot");

    AudioExportRequest live_export_request;
    live_export_request.session_id = session_id;
    live_export_request.destination_path = (root / "exports" / "live_not_ready_mix.wav").string();
    live_export_request.container = "wav";
    require_formal_export_blocked(database.build_export_manifest(live_export_request),
                                  "live export manifest after readiness regression");

    fs::remove_all(root, ec);
}

void assert_session_identity_graph_preserves_same_source_distinct_versions() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_database_same_source_versions_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Audio Source Version Graph";
    project_info.owner = "audio-owner";
    project_info.notes = "same source distinct versions smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.settings.name = "Versioned Source Session";
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "DX";
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "shared_take.wav";
    media_import.source_path = (root / "media" / "shared_take.wav").string();
    media_import.sample_rate = 48000;
    media_import.channel_count = 1;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Mono;
    media_import.total_samples = 96000;
    media_import.codec = "pcm_f32le";
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");
    const AudioImportReceipt source_receipt_a =
        require_ok(database.build_import_receipt(source_id), "source receipt build failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Shared Source Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 0;
    clip_info.rate_scalar = 1.0;
    const AudioClipId clip_id = require_ok(database.create_clip(clip_info), "clip creation failed");
    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId primary_reference_id = clip->primary_media_reference_id;
    const AudioVersionId source_version_a =
        require_ok(database.media_reference_version_snapshot(primary_reference_id),
                   "primary media reference snapshot failed")
            .media_source.version_id;

    AudioVersionCreateInfo source_revision_info;
    source_revision_info.subject = {AudioProjectObjectKind::MediaSource, source_id.raw()};
    source_revision_info.label = "metadata_refresh";
    source_revision_info.note = "advance source head without revising the first reference";
    require_ok(database.append_version(source_revision_info), "source version append failed");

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
                   "secondary media reference creation failed");
    const AudioVersionId source_version_b =
        require_ok(database.media_reference_version_snapshot(secondary_reference_id),
                   "secondary media reference snapshot failed")
            .media_source.version_id;
    require(source_version_b != source_version_a,
            "secondary media reference should capture a newer shared-source version");

    AudioClipCreateInfo receipt_clip_info;
    receipt_clip_info.session_id = session_id;
    receipt_clip_info.track_id = track_id;
    receipt_clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    receipt_clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    receipt_clip_info.name = "Receipt Pinned Clip";
    receipt_clip_info.media_source_receipt = source_receipt_a;
    receipt_clip_info.timeline_start_samples = 60000;
    receipt_clip_info.duration_samples = 12000;
    receipt_clip_info.source_in_samples = 1200;
    receipt_clip_info.rate_scalar = 1.0;
    const AudioClipId receipt_clip_id =
        require_ok(database.create_clip(receipt_clip_info), "receipt-pinned clip creation failed");
    const auto* receipt_clip = database.find_clip(receipt_clip_id);
    require(receipt_clip != nullptr, "receipt-pinned clip lookup failed");
    const AudioMediaReferenceId receipt_clip_primary_reference_id =
        receipt_clip->primary_media_reference_id;
    const AudioVersionId receipt_clip_source_version =
        require_ok(database.media_reference_version_snapshot(receipt_clip_primary_reference_id),
                   "receipt-pinned clip primary media reference snapshot failed")
            .media_source.version_id;
    require(receipt_clip_source_version == source_version_a,
            "clip created from a formal import receipt should preserve the imported source version");

    AudioMediaReferenceCreateInfo receipt_reference_info;
    receipt_reference_info.session_id = session_id;
    receipt_reference_info.track_id = track_id;
    receipt_reference_info.clip_id = clip_id;
    receipt_reference_info.media_source_receipt = source_receipt_a;
    receipt_reference_info.timeline_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    receipt_reference_info.role = "receipt_source";
    receipt_reference_info.source_in_samples = 3600;
    receipt_reference_info.source_duration_samples = 12000;
    receipt_reference_info.rate_scalar = 1.0;
    const AudioMediaReferenceId receipt_reference_id =
        require_ok(database.create_media_reference(receipt_reference_info),
                   "receipt-pinned media reference creation failed");
    const AudioVersionId receipt_reference_source_version =
        require_ok(database.media_reference_version_snapshot(receipt_reference_id),
                   "receipt-pinned media reference snapshot failed")
            .media_source.version_id;
    require(receipt_reference_source_version == source_version_a,
            "media reference created from a formal import receipt should preserve the imported source version");

    AudioMediaSourceUpdateInfo source_update;
    source_update.display_name = "shared_take_v2.wav";
    source_update.source_path = (root / "media" / "shared_take_v2.wav").string();
    source_update.total_samples = 128000;
    source_update.codec = "pcm_f32le+metadata";
    source_update.author = "source-owner";
    source_update.note = "advance live source metadata without repinning receipt-based references";
    const AudioVersionId source_version_c =
        require_ok(database.update_media_source(source_id, source_update),
                   "shared-source media source update failed");
    require(source_version_c != source_version_b,
            "live source update should advance to a third formal source version");
    require(require_ok(database.media_reference_version_snapshot(primary_reference_id),
                       "primary media reference snapshot after source update failed")
                    .media_source.version_id == source_version_a,
            "primary media reference should stay pinned to its original source version after source update");
    require(require_ok(database.media_reference_version_snapshot(secondary_reference_id),
                       "secondary media reference snapshot after source update failed")
                    .media_source.version_id == source_version_b,
            "secondary media reference should stay pinned to its explicit source head after source update");
    require(require_ok(database.media_reference_version_snapshot(receipt_clip_primary_reference_id),
                       "receipt-pinned clip media reference snapshot after source update failed")
                    .media_source.version_id == source_version_a,
            "receipt-pinned clip media reference should stay pinned to the imported source version after source update");
    require(require_ok(database.media_reference_version_snapshot(receipt_reference_id),
                       "receipt-pinned media reference snapshot after source update failed")
                    .media_source.version_id == source_version_a,
            "receipt-pinned media reference should stay pinned to the imported source version after source update");

    const AudioSessionIdentityGraph session_graph =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "same-source versioned session graph build failed");
    require_ok(session_graph.validate(), "same-source versioned session graph validation failed");
    require(session_graph.media_sources.size() == 2,
            "session graph should retain only the formal source versions referenced by the current media references");

    bool saw_source_version_a = false;
    bool saw_source_version_b = false;
    bool saw_source_version_c = false;
    for (const auto& source_ref : session_graph.media_sources) {
        require(source_ref.object.id == source_id.raw(),
                "same-source versioned session graph should only surface the shared source object");
        saw_source_version_a = saw_source_version_a || source_ref.version_id == source_version_a;
        saw_source_version_b = saw_source_version_b || source_ref.version_id == source_version_b;
        saw_source_version_c = saw_source_version_c || source_ref.version_id == source_version_c;
    }
    require(saw_source_version_a, "session graph should preserve the older shared-source version");
    require(saw_source_version_b, "session graph should preserve the newer shared-source version");
    require(!saw_source_version_c,
            "session graph should not silently drift receipt-pinned media references to the updated source head");

    const auto& clip_node = session_graph.tracks.front().clips.front();
    require(clip_node.media_reference_source_bindings.size() == 3,
            "shared-source clip should retain the explicit id and receipt-based media reference bindings");
    bool binding_to_source_version_a = false;
    bool binding_to_source_version_b = false;
    for (const auto& binding : clip_node.media_reference_source_bindings) {
        binding_to_source_version_a =
            binding_to_source_version_a || binding.media_source.version_id == source_version_a;
        binding_to_source_version_b =
            binding_to_source_version_b || binding.media_source.version_id == source_version_b;
    }
    require(binding_to_source_version_a,
            "media reference bindings should keep the older shared-source version");
    require(binding_to_source_version_b,
            "media reference bindings should keep the newer shared-source version");

    const AudioProjectIdentityGraph project_graph =
        require_ok(database.build_project_identity_graph({}, true),
                   "same-source versioned project graph build failed");
    require(project_graph.sessions.size() == 1,
            "project graph should contain the single versioned-source session");
    require(project_graph.sessions.front().media_sources.size() == 2,
            "project graph should retain both shared-source versions through the session graph");

    promote_version_to_delivery_ready(database,
                                      source_version_a,
                                      "shared-source older media source version");
    promote_version_to_delivery_ready(database,
                                      source_version_b,
                                      "shared-source newer media source version");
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
                              {AudioProjectObjectKind::Clip, receipt_clip_id.raw()},
                              "receipt-pinned shared-source clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, primary_reference_id.raw()},
                              "shared-source primary media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, secondary_reference_id.raw()},
                              "shared-source secondary media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, receipt_clip_primary_reference_id.raw()},
                              "receipt-pinned clip primary media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, receipt_reference_id.raw()},
                              "receipt-pinned media reference");

    AudioExportRequest export_request;
    export_request.session_id = session_id;
    export_request.version_id = require_ok(database.session_ref(session_id),
                                           "shared-source session ref failed")
                                   .version_id;
    export_request.destination_path = (root / "exports" / "shared_source_mix.wav").string();
    export_request.container = "wav";
    export_request.include_all_media_references = true;
    const AudioExportManifest manifest =
        require_ok(database.build_export_manifest(export_request),
                   "same-source versioned export manifest build failed");
    require_ok(manifest.validate(), "same-source versioned export manifest validation failed");
    require(manifest.media_source_ids.size() == 2,
            "export manifest should retain both shared-source versions");
    require(manifest.media_source_version_ids.size() == 2,
            "export manifest should retain two shared-source version ids");
    require(manifest.media_source_ids[0] == source_id && manifest.media_source_ids[1] == source_id,
            "export manifest should keep the shared source id for both formal versions");
    require(manifest.media_source_version_ids[0] == source_version_a,
            "export manifest should preserve the older shared-source version");
    require(manifest.media_source_version_ids[1] == source_version_b,
            "export manifest should preserve the newer shared-source version");

    fs::remove_all(root, ec);
}

void assert_project_version_identity_survives_project_rename() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_database_project_name_history_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Historical Project";
    project_info.owner = "audio-owner";
    project_info.notes = "project rename history smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.settings.name = "Rename Session";
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "VO";
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "rename_take.wav";
    media_import.source_path = (root / "media" / "rename_take.wav").string();
    media_import.sample_rate = 48000;
    media_import.channel_count = 1;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Mono;
    media_import.total_samples = 96000;
    media_import.codec = "pcm_f32le";
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Rename Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 0;
    clip_info.rate_scalar = 1.0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");
    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId reference_id = clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "rename smoke primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "rename smoke source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "rename smoke clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "rename smoke track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "rename smoke session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "rename smoke project");

    const std::string historical_project_name = project_info.name;
    const std::string renamed_project_name = historical_project_name + " Renamed";
    const AudioVersionId historical_project_version =
        require_ok(database.project_ref(), "historical project ref failed").version_id;
    const AudioVersionId historical_session_version =
        require_ok(database.session_ref(session_id), "historical session ref failed").version_id;

    AudioProjectCreateInfo updated_project_info = project_info;
    updated_project_info.name = renamed_project_name;
    updated_project_info.owner = "audio-owner-v2";
    updated_project_info.notes = "renamed project metadata";
    updated_project_info.rules.require_formal_object_export = false;
    require_ok(database.initialize_project(updated_project_info), "project metadata update failed");
    require(database.project_name() == renamed_project_name,
            "project rename should update the live project name");

    const AudioIdentityRef renamed_project_ref =
        require_ok(database.project_ref(), "renamed project ref failed");
    require(renamed_project_ref.display_name == renamed_project_name,
            "latest project ref should expose the renamed project name");
    const AudioVersionId renamed_project_version = renamed_project_ref.version_id;
    require(renamed_project_version != historical_project_version,
            "project metadata update should advance the formal project version");
    const AudioProjectVersionSnapshot renamed_project_snapshot =
        require_ok(database.project_version_snapshot(renamed_project_version),
                   "renamed project snapshot failed");
    require(renamed_project_snapshot.owner == updated_project_info.owner,
            "renamed project snapshot should preserve the updated owner");
    require(renamed_project_snapshot.notes == updated_project_info.notes,
            "renamed project snapshot should preserve the updated notes");
    require(renamed_project_snapshot.governance.require_formal_object_export ==
                updated_project_info.rules.require_formal_object_export,
            "renamed project snapshot should preserve the updated governance rules");

    const AudioIdentityRef historical_project_ref =
        require_ok(database.project_ref(historical_project_version),
                   "historical project ref after rename failed");
    require(historical_project_ref.display_name == historical_project_name,
            "historical project ref should preserve the original project name");
    const AudioProjectVersionSnapshot historical_project_snapshot =
        require_ok(database.project_version_snapshot(historical_project_version),
                   "historical project snapshot after rename failed");
    require(historical_project_snapshot.owner == project_info.owner,
            "historical project snapshot should preserve the original owner");
    require(historical_project_snapshot.notes == project_info.notes,
            "historical project snapshot should preserve the original notes");
    require(historical_project_snapshot.governance.require_formal_object_export ==
                project_info.rules.require_formal_object_export,
            "historical project snapshot should preserve the original governance rules");

    const AudioProjectIdentityGraph historical_project_graph =
        require_ok(database.build_project_identity_graph(historical_project_version, false),
                   "historical project identity graph after rename failed");
    require(historical_project_graph.project.display_name == historical_project_name,
            "historical project graph should preserve the original project name");

    AudioExportRequest historical_export_request;
    historical_export_request.session_id = session_id;
    historical_export_request.version_id = historical_session_version;
    historical_export_request.project_version_id = historical_project_version;
    historical_export_request.destination_path = (root / "exports" / "rename_session.wav").string();
    historical_export_request.container = "wav";
    const AudioExportManifest historical_manifest =
        require_ok(database.build_export_manifest(historical_export_request),
                   "historical project-scoped export manifest build failed");
    require_ok(historical_manifest.validate(),
               "historical project-scoped export manifest model validation failed");
    require(historical_manifest.project_name == historical_project_name,
            "historical export manifest should preserve the original project name");
    require_ok(database.validate_formal_export_manifest(historical_manifest),
               "historical project-scoped export manifest formal validation failed");

    const std::string snapshot_json =
        require_ok(database.serialize_snapshot(), "historical project snapshot serialization failed");
    AudioProjectDatabase restored;
    require_ok(restored.deserialize_snapshot(snapshot_json),
               "historical project snapshot restore failed");
    const AudioIdentityRef restored_historical_project_ref =
        require_ok(restored.project_ref(historical_project_version),
                   "restored historical project ref failed");
    require(restored_historical_project_ref.display_name == historical_project_name,
            "restored historical project ref should preserve the original project name");
    const AudioExportManifest restored_historical_manifest =
        require_ok(restored.validate_formal_export_manifest(historical_manifest),
                   "restored historical export manifest validation failed");
    require(restored_historical_manifest.project_name == historical_project_name,
            "restored historical export manifest should preserve the original project name");

    std::string legacy_snapshot = replace_first_after(snapshot_json,
                                                      "\"schema\":\"hola.audio.project_database.snapshot\"",
                                                      "\"version\":8",
                                                      "\"version\":6");
    legacy_snapshot = replace_first_after(legacy_snapshot,
                                          "\"id\":\"" + historical_project_version.to_string() + "\"",
                                          "\"project_snapshot\":{\"name\":\"" +
                                              historical_project_name + "\",",
                                          "\"project_snapshot\":{");
    legacy_snapshot = replace_first_after(legacy_snapshot,
                                          "\"id\":\"" + renamed_project_version.to_string() + "\"",
                                          "\"project_snapshot\":{\"name\":\"" + renamed_project_name + "\",",
                                          "\"project_snapshot\":{");

    AudioProjectDatabase legacy_restored;
    require_ok(legacy_restored.deserialize_snapshot(legacy_snapshot),
               "legacy historical project snapshot restore failed");
    const AudioIdentityRef legacy_historical_project_ref =
        require_ok(legacy_restored.project_ref(historical_project_version),
                   "legacy historical project ref failed");
    require(legacy_historical_project_ref.display_name == renamed_project_name,
            "legacy project snapshots without names should backfill the live project name");
    const AudioIdentityRef legacy_latest_project_ref =
        require_ok(legacy_restored.project_ref(renamed_project_version),
                   "legacy latest project ref failed");
    require(legacy_latest_project_ref.display_name == renamed_project_name,
            "legacy latest project ref should keep the live project name");
    const AudioExportManifest legacy_registered_historical_manifest =
        require_ok(legacy_restored.registered_export_manifest(historical_manifest.request.id),
                   "legacy historical export manifest lookup failed");
    require(legacy_registered_historical_manifest.project_name == renamed_project_name,
            "legacy export manifest replay should canonicalize to the backfilled live project name");
    const AudioExportManifest legacy_validated_historical_manifest =
        require_ok(legacy_restored.validate_formal_export_manifest(legacy_registered_historical_manifest),
                   "legacy historical export manifest validation failed");
    require(legacy_validated_historical_manifest.project_name == renamed_project_name,
            "legacy validated historical export manifest should preserve the canonical live project name");

    fs::remove_all(root, ec);
}

void assert_session_version_identity_survives_session_update() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_database_session_update_history_smoke";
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
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");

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
    const AudioProjectVersionSnapshot live_project_snapshot =
        require_ok(database.project_version_snapshot(), "live project snapshot after session update failed");
    require(live_project_snapshot.sessions.front().version_id == updated_session_version,
            "live project snapshot should point at the updated session version");
    const AudioSessionVersionSnapshot live_session_snapshot =
        require_ok(database.session_version_snapshot(session_id), "live session snapshot after update failed");
    require(live_session_snapshot.owner == update_info.owner,
            "live session snapshot should preserve the updated owner");
    require(live_session_snapshot.notes == update_info.notes,
            "live session snapshot should preserve the updated notes");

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
    require(historical_session_snapshot.owner == session_info.owner,
            "historical session snapshot should preserve the original owner");
    require(historical_session_snapshot.notes == session_info.notes,
            "historical session snapshot should preserve the original notes");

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
    require(restored_historical_session_snapshot.owner == session_info.owner,
            "restored historical session snapshot should preserve the original owner");
    require(restored_historical_session_snapshot.notes == session_info.notes,
            "restored historical session snapshot should preserve the original notes");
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

void assert_object_update_identity_survives_metadata_updates() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_project_database_object_update_history_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Object Update History Project";
    project_info.owner = "audio-owner";
    project_info.notes = "object update history smoke";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.notes = "session before object updates";
    session_info.settings.name = "Dialogue Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 1;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Mono;
    session_info.settings.frame_rate = Rational(24, 1);
    session_info.settings.start_sample = 0;
    const AudioSessionId session_id =
        require_ok(database.create_session(session_info), "session creation failed");

    AudioTrackCreateInfo track_info;
    track_info.session_id = session_id;
    track_info.timeline_binding = make_binding(AudioTimelineObjectKind::Track);
    track_info.name = "Dialogue Stem";
    track_info.role = AudioTrackRole::Dialogue;
    track_info.channel_count = 1;
    track_info.record_enabled = false;
    const AudioTrackId track_id =
        require_ok(database.create_track(track_info), "track creation failed");

    AudioMediaImportSpec media_import;
    media_import.project_asset_id = StableId::generate();
    media_import.display_name = "line_take_v1.wav";
    media_import.source_path = (root / "media" / "line_take_v1.wav").string();
    media_import.conformed_path = (root / "conform" / "line_take_v1.wav").string();
    media_import.checksum = "sha256:line-take-v1";
    media_import.codec = "pcm_f32le";
    media_import.origin = AudioMediaOrigin::ImportedFile;
    media_import.sample_rate = 48000;
    media_import.channel_count = 1;
    media_import.sample_format = SampleFormat::F32P;
    media_import.channel_layout = AudioChannelLayout::Mono;
    media_import.total_samples = 192000;
    const AudioMediaSourceId source_id =
        require_ok(database.import_media(media_import), "media import failed");

    AudioClipCreateInfo clip_info;
    clip_info.session_id = session_id;
    clip_info.track_id = track_id;
    clip_info.timeline_binding = make_binding(AudioTimelineObjectKind::Clip);
    clip_info.primary_media_reference_binding = make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Line Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 48000;
    clip_info.source_in_samples = 2400;
    clip_info.rate_scalar = 1.0;
    clip_info.locked_to_picture = true;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");
    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");
    const AudioMediaReferenceId reference_id = clip->primary_media_reference_id;

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "object update history primary reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "object update history media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "object update history clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "object update history track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "object update history session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "object update history project");

    const AudioVersionId historical_project_version =
        require_ok(database.project_ref(), "historical project ref failed").version_id;
    const AudioVersionId historical_session_version =
        require_ok(database.session_ref(session_id), "historical session ref failed").version_id;
    const AudioVersionId historical_track_version =
        require_ok(database.track_ref(track_id), "historical track ref failed").version_id;
    const AudioVersionId historical_clip_version =
        require_ok(database.clip_ref(clip_id), "historical clip ref failed").version_id;
    const AudioVersionId historical_source_version =
        require_ok(database.media_source_ref(source_id), "historical media source ref failed").version_id;
    const AudioVersionId historical_reference_version =
        require_ok(database.media_reference_ref(reference_id), "historical media reference ref failed")
            .version_id;
    const AudioImportReceipt historical_source_receipt =
        require_ok(database.build_import_receipt(source_id, historical_source_version),
                   "historical source receipt build failed");

    AudioMediaSourceUpdateInfo source_update;
    source_update.display_name = "line_take_v2.wav";
    source_update.source_path = (root / "media" / "line_take_v2.wav").string();
    source_update.conformed_path = (root / "conform" / "line_take_v2.wav").string();
    source_update.checksum = "sha256:line-take-v2";
    source_update.codec = "pcm_f32le+conformed";
    source_update.origin = AudioMediaOrigin::ConformedFile;
    source_update.total_samples = 196000;
    source_update.label = "media_source_conform";
    source_update.author = "conform-owner";
    source_update.note = "media source metadata updated after conform";
    const AudioVersionId updated_source_version =
        require_ok(database.update_media_source(source_id, source_update),
                   "media source update failed");
    require(updated_source_version != historical_source_version,
            "media source update should advance the formal source version");

    AudioMediaReferenceUpdateInfo reference_update;
    reference_update.media_source_receipt = historical_source_receipt;
    reference_update.role = "comped_take";
    reference_update.source_in_samples = 9600;
    reference_update.source_duration_samples = 30000;
    reference_update.rate_scalar = 0.95;
    reference_update.preserve_pitch = true;
    reference_update.label = "reference_retarget";
    reference_update.author = "dialogue-editor";
    reference_update.note = "media reference retimed while pinning the original source receipt";
    const AudioVersionId updated_reference_version =
        require_ok(database.update_media_reference(reference_id, reference_update),
                   "media reference update failed");
    require(updated_reference_version != historical_reference_version,
            "media reference update should advance the formal reference version");

    AudioClipUpdateInfo clip_update;
    clip_update.name = "Line Clip Revised";
    clip_update.timeline_start_samples = 12000;
    clip_update.duration_samples = 36000;
    clip_update.locked_to_picture = false;
    clip_update.label = "clip_retime";
    clip_update.author = "dialogue-editor";
    clip_update.note = "clip timing updated";
    const AudioVersionId updated_clip_version =
        require_ok(database.update_clip(clip_id, clip_update), "clip update failed");
    require(updated_clip_version != historical_clip_version,
            "clip update should advance the formal clip version");

    AudioTrackUpdateInfo track_update;
    track_update.name = "Lead Dialogue Stem";
    track_update.role = AudioTrackRole::VoiceOver;
    track_update.muted = true;
    track_update.record_enabled = true;
    track_update.locked = true;
    track_update.label = "track_mix_revision";
    track_update.author = "mix-owner";
    track_update.note = "track metadata updated";
    const AudioVersionId updated_track_version =
        require_ok(database.update_track(track_id, track_update), "track update failed");
    require(updated_track_version != historical_track_version,
            "track update should advance the formal track version");

    require_ok(database.validate(), "database validation after object updates failed");

    const AudioIdentityRef live_source_ref_before_promotion =
        require_ok(database.media_source_ref(source_id), "live media source ref before promotion failed");
    require(live_source_ref_before_promotion.display_name == *source_update.display_name,
            "live media source ref should expose the updated display name");
    require(live_source_ref_before_promotion.version_id != historical_source_version,
            "live media source ref should not resolve to the historical source version");

    const AudioIdentityRef historical_track_ref =
        require_ok(database.track_ref(track_id, historical_track_version),
                   "historical track ref after updates failed");
    require(historical_track_ref.display_name == track_info.name,
            "historical track ref should preserve the original track name");
    const AudioIdentityRef historical_clip_ref =
        require_ok(database.clip_ref(clip_id, historical_clip_version),
                   "historical clip ref after updates failed");
    require(historical_clip_ref.display_name == clip_info.name,
            "historical clip ref should preserve the original clip name");
    const AudioIdentityRef historical_source_ref =
        require_ok(database.media_source_ref(source_id, historical_source_version),
                   "historical source ref after updates failed");
    require(historical_source_ref.display_name == media_import.display_name,
            "historical source ref should preserve the original source name");
    const AudioIdentityRef historical_reference_ref =
        require_ok(database.media_reference_ref(reference_id, historical_reference_version),
                   "historical reference ref after updates failed");
    require(historical_reference_ref.display_name == "source",
            "historical media reference ref should preserve the original role");

    const AudioTrackVersionSnapshot live_track_snapshot =
        require_ok(database.track_version_snapshot(track_id), "live track snapshot failed");
    require(live_track_snapshot.name == *track_update.name,
            "live track snapshot should preserve the updated track name");
    require(live_track_snapshot.role == *track_update.role,
            "live track snapshot should preserve the updated track role");
    require(live_track_snapshot.muted == *track_update.muted,
            "live track snapshot should preserve the updated muted state");
    require(live_track_snapshot.record_enabled == *track_update.record_enabled,
            "live track snapshot should preserve the updated record state");
    require(live_track_snapshot.locked == *track_update.locked,
            "live track snapshot should preserve the updated lock state");
    const AudioTrackVersionSnapshot historical_track_snapshot =
        require_ok(database.track_version_snapshot(track_id, historical_track_version),
                   "historical track snapshot after updates failed");
    require(historical_track_snapshot.name == track_info.name,
            "historical track snapshot should preserve the original track name");
    require(historical_track_snapshot.role == track_info.role,
            "historical track snapshot should preserve the original track role");
    require(!historical_track_snapshot.muted && !historical_track_snapshot.record_enabled &&
                !historical_track_snapshot.locked,
            "historical track snapshot should preserve the original track flags");

    const AudioClipVersionSnapshot live_clip_snapshot =
        require_ok(database.clip_version_snapshot(clip_id), "live clip snapshot failed");
    require(live_clip_snapshot.name == *clip_update.name,
            "live clip snapshot should preserve the updated clip name");
    require(live_clip_snapshot.timeline_start_samples == *clip_update.timeline_start_samples,
            "live clip snapshot should preserve the updated timeline start");
    require(live_clip_snapshot.duration_samples == *clip_update.duration_samples,
            "live clip snapshot should preserve the updated duration");
    require(live_clip_snapshot.locked_to_picture == *clip_update.locked_to_picture,
            "live clip snapshot should preserve the updated picture lock state");
    const AudioClipVersionSnapshot historical_clip_snapshot =
        require_ok(database.clip_version_snapshot(clip_id, historical_clip_version),
                   "historical clip snapshot after updates failed");
    require(historical_clip_snapshot.name == clip_info.name,
            "historical clip snapshot should preserve the original clip name");
    require(historical_clip_snapshot.timeline_start_samples == clip_info.timeline_start_samples,
            "historical clip snapshot should preserve the original timeline start");
    require(historical_clip_snapshot.duration_samples == clip_info.duration_samples,
            "historical clip snapshot should preserve the original duration");
    require(historical_clip_snapshot.locked_to_picture == clip_info.locked_to_picture,
            "historical clip snapshot should preserve the original picture lock state");

    const AudioMediaSourceVersionSnapshot live_source_snapshot =
        require_ok(database.media_source_version_snapshot(source_id), "live media source snapshot failed");
    require(live_source_snapshot.display_name == *source_update.display_name,
            "live media source snapshot should preserve the updated display name");
    require(live_source_snapshot.source_path == *source_update.source_path,
            "live media source snapshot should preserve the updated source path");
    require(live_source_snapshot.conformed_path == *source_update.conformed_path,
            "live media source snapshot should preserve the updated conformed path");
    require(live_source_snapshot.checksum == *source_update.checksum,
            "live media source snapshot should preserve the updated checksum");
    require(live_source_snapshot.codec == *source_update.codec,
            "live media source snapshot should preserve the updated codec");
    require(live_source_snapshot.origin == *source_update.origin,
            "live media source snapshot should preserve the updated origin");
    require(live_source_snapshot.total_samples == *source_update.total_samples,
            "live media source snapshot should preserve the updated sample count");
    const AudioMediaSourceVersionSnapshot historical_source_snapshot =
        require_ok(database.media_source_version_snapshot(source_id, historical_source_version),
                   "historical media source snapshot after updates failed");
    require(historical_source_snapshot.display_name == media_import.display_name,
            "historical media source snapshot should preserve the original display name");
    require(historical_source_snapshot.source_path == media_import.source_path,
            "historical media source snapshot should preserve the original source path");
    require(historical_source_snapshot.conformed_path == media_import.conformed_path,
            "historical media source snapshot should preserve the original conformed path");
    require(historical_source_snapshot.checksum == media_import.checksum,
            "historical media source snapshot should preserve the original checksum");
    require(historical_source_snapshot.codec == media_import.codec,
            "historical media source snapshot should preserve the original codec");
    require(historical_source_snapshot.origin == media_import.origin,
            "historical media source snapshot should preserve the original origin");
    require(historical_source_snapshot.total_samples == media_import.total_samples,
            "historical media source snapshot should preserve the original sample count");

    const AudioIdentityRef live_reference_ref =
        require_ok(database.media_reference_ref(reference_id), "live media reference ref failed");
    require(live_reference_ref.version_id == updated_reference_version,
            "live media reference ref should resolve to the updated reference version");
    require(live_reference_ref.display_name == *reference_update.role,
            "live media reference ref should expose the updated role");
    const AudioMediaReferenceVersionSnapshot live_reference_snapshot =
        require_ok(database.media_reference_version_snapshot(reference_id),
                   "live media reference snapshot failed");
    require(live_reference_snapshot.role == *reference_update.role,
            "live media reference snapshot should preserve the updated role");
    require(live_reference_snapshot.source_in_samples == *reference_update.source_in_samples,
            "live media reference snapshot should preserve the updated source in point");
    require(live_reference_snapshot.source_duration_samples == *reference_update.source_duration_samples,
            "live media reference snapshot should preserve the updated source duration");
    require(live_reference_snapshot.rate_scalar == *reference_update.rate_scalar,
            "live media reference snapshot should preserve the updated rate scalar");
    require(live_reference_snapshot.preserve_pitch == *reference_update.preserve_pitch,
            "live media reference snapshot should preserve the updated preserve-pitch flag");
    require(live_reference_snapshot.media_source.object.id == source_id.raw(),
            "live media reference snapshot should still target the same media source object");
    require(live_reference_snapshot.media_source.version_id == historical_source_version,
            "live media reference snapshot should pin the original source version from the receipt");
    const AudioMediaReferenceVersionSnapshot historical_reference_snapshot =
        require_ok(database.media_reference_version_snapshot(reference_id, historical_reference_version),
                   "historical media reference snapshot after updates failed");
    require(historical_reference_snapshot.role == "source",
            "historical media reference snapshot should preserve the original role");
    require(historical_reference_snapshot.source_in_samples == clip_info.source_in_samples,
            "historical media reference snapshot should preserve the original source in point");
    require(historical_reference_snapshot.source_duration_samples == clip_info.duration_samples,
            "historical media reference snapshot should preserve the original source duration");
    require(historical_reference_snapshot.rate_scalar == clip_info.rate_scalar,
            "historical media reference snapshot should preserve the original rate scalar");
    require(!historical_reference_snapshot.preserve_pitch,
            "historical media reference snapshot should preserve the original preserve-pitch flag");
    require(historical_reference_snapshot.media_source.version_id == historical_source_version,
            "historical media reference snapshot should preserve the original source version");

    const AudioSessionIdentityGraph historical_graph =
        require_ok(database.build_session_identity_graph_for_project(session_id,
                                                                     historical_session_version,
                                                                     historical_project_version,
                                                                     true),
                   "historical object-update session graph build failed");
    require_ok(historical_graph.validate(), "historical object-update session graph validation failed");
    require(historical_graph.tracks.size() == 1,
            "historical object-update session graph should contain one track");
    require(historical_graph.tracks.front().track.display_name == track_info.name,
            "historical session graph should preserve the original track name");
    require(historical_graph.tracks.front().clips.size() == 1,
            "historical object-update session graph should contain one clip");
    require(historical_graph.tracks.front().clips.front().clip.display_name == clip_info.name,
            "historical session graph should preserve the original clip name");
    require(historical_graph.tracks.front().clips.front().media_references.size() == 1,
            "historical object-update session graph should contain one media reference");
    require(historical_graph.tracks.front().clips.front().media_references.front().display_name == "source",
            "historical session graph should preserve the original media reference role");
    require(historical_graph.media_sources.size() == 1,
            "historical object-update session graph should contain one media source");
    require(historical_graph.media_sources.front().display_name == media_import.display_name,
            "historical session graph should preserve the original media source name");
    require(historical_graph.media_sources.front().version_id == historical_source_version,
            "historical session graph should preserve the original media source version");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                              "updated object history media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "updated object history media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "updated object history clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "updated object history track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "updated object history session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "updated object history project");

    require_ok(database.validate(), "database validation after updated-head promotion failed");

    const AudioIdentityRef current_source_ref =
        require_ok(database.media_source_ref(source_id), "current source ref after promotion failed");
    require(current_source_ref.display_name == *source_update.display_name,
            "current source ref after promotion should preserve the updated source name");
    require(current_source_ref.version_id != historical_source_version,
            "current source ref after promotion should still differ from the historical source version");

    const AudioSessionIdentityGraph live_graph =
        require_ok(database.build_session_identity_graph(session_id, {}, true),
                   "live object-update session graph build failed");
    require_ok(live_graph.validate(), "live object-update session graph validation failed");
    require(live_graph.tracks.size() == 1, "live object-update session graph should contain one track");
    require(live_graph.tracks.front().track.display_name == *track_update.name,
            "live session graph should expose the updated track name");
    require(live_graph.tracks.front().clips.size() == 1,
            "live object-update session graph should contain one clip");
    require(live_graph.tracks.front().clips.front().clip.display_name == *clip_update.name,
            "live session graph should expose the updated clip name");
    require(live_graph.tracks.front().clips.front().media_references.size() == 1,
            "live object-update session graph should contain one media reference");
    require(live_graph.tracks.front().clips.front().media_references.front().display_name ==
                *reference_update.role,
            "live session graph should expose the updated media reference role");
    require(live_graph.media_sources.size() == 1,
            "live object-update session graph should still contain one media source");
    require(live_graph.media_sources.front().display_name == media_import.display_name,
            "live session graph should pin the original source display name from the receipt version");
    require(live_graph.media_sources.front().version_id == historical_source_version,
            "live session graph should pin the original source version from the receipt");

    AudioExportRequest live_export_request;
    live_export_request.session_id = session_id;
    live_export_request.destination_path = (root / "exports" / "line_clip_live.wav").string();
    live_export_request.container = "wav";
    const AudioExportManifest live_manifest =
        require_ok(database.build_export_manifest(live_export_request),
                   "live object-update export manifest build failed");
    require_ok(live_manifest.validate(), "live object-update export manifest validation failed");
    require(live_manifest.session_version_id ==
                require_ok(database.session_ref(session_id), "live session ref for export failed").version_id,
            "live export manifest should resolve the current session version");
    require(live_manifest.track_version_ids.size() == 1 &&
                live_manifest.track_version_ids.front() == updated_track_version,
            "live export manifest should preserve the updated track version");
    require(live_manifest.clip_version_ids.size() == 1 &&
                live_manifest.clip_version_ids.front() == updated_clip_version,
            "live export manifest should preserve the updated clip version");
    require(live_manifest.media_reference_version_ids.size() == 1 &&
                live_manifest.media_reference_version_ids.front() == updated_reference_version,
            "live export manifest should preserve the updated media reference version");
    require(live_manifest.media_source_ids.size() == 1 &&
                live_manifest.media_source_ids.front() == source_id,
            "live export manifest should still target the same media source object");
    require(live_manifest.media_source_version_ids.size() == 1 &&
                live_manifest.media_source_version_ids.front() == historical_source_version,
            "live export manifest should pin the historical source version from the receipt");
    require(live_manifest.media_source_version_ids.front() != current_source_ref.version_id,
            "live export manifest should not silently drift to the latest source head");

    AudioExportRequest historical_export_request;
    historical_export_request.session_id = session_id;
    historical_export_request.version_id = historical_session_version;
    historical_export_request.project_version_id = historical_project_version;
    historical_export_request.destination_path = (root / "exports" / "line_clip_historical.wav").string();
    historical_export_request.container = "wav";
    const AudioExportManifest historical_manifest =
        require_ok(database.build_export_manifest(historical_export_request),
                   "historical object-update export manifest build failed");
    require_ok(historical_manifest.validate(),
               "historical object-update export manifest validation failed");
    require(historical_manifest.project_version_id == historical_project_version,
            "historical export manifest should preserve the historical project version");
    require(historical_manifest.session_version_id == historical_session_version,
            "historical export manifest should preserve the historical session version");
    require(historical_manifest.track_version_ids.size() == 1 &&
                historical_manifest.track_version_ids.front() == historical_track_version,
            "historical export manifest should preserve the original track version");
    require(historical_manifest.clip_version_ids.size() == 1 &&
                historical_manifest.clip_version_ids.front() == historical_clip_version,
            "historical export manifest should preserve the original clip version");
    require(historical_manifest.media_reference_version_ids.size() == 1 &&
                historical_manifest.media_reference_version_ids.front() == historical_reference_version,
            "historical export manifest should preserve the original media reference version");
    require(historical_manifest.media_source_version_ids.size() == 1 &&
                historical_manifest.media_source_version_ids.front() == historical_source_version,
            "historical export manifest should preserve the original media source version");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_formal_audio_project_database();
        assert_session_delivery_readiness_tracks_formal_state_blockers();
        assert_session_identity_graph_preserves_same_source_distinct_versions();
        assert_project_version_identity_survives_project_rename();
        assert_session_version_identity_survives_session_update();
        assert_object_update_identity_survives_metadata_updates();
        std::cout << "audio_project_database_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
