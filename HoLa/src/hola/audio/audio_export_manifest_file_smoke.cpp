#include "hola/audio/audio_project_database.h"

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

std::string replace_first_after(std::string text,
                                const std::string& anchor,
                                const std::string& from,
                                const std::string& to) {
    const size_t anchor_pos = text.find(anchor);
    if (anchor_pos == std::string::npos) {
        fail("manifest replacement anchor not found: " + anchor);
    }
    const size_t target_pos = text.find(from, anchor_pos);
    if (target_pos == std::string::npos) {
        fail("manifest replacement target not found after anchor: " + from);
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

void assert_export_manifest_file_round_trip() {
    const fs::path root =
        fs::temp_directory_path() / "hola_audio_export_manifest_file_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    AudioProjectDatabase database;

    AudioProjectCreateInfo project_info;
    project_info.project_id = ProjectId::generate();
    project_info.name = "Direction06 Export Manifest File";
    project_info.owner = "audio-owner";
    require_ok(database.initialize_project(project_info), "project initialization failed");

    AudioSessionCreateInfo session_info;
    session_info.timeline_binding = make_binding(AudioTimelineObjectKind::Session);
    session_info.owner = "session-owner";
    session_info.settings.name = "File Validation Session";
    session_info.settings.sample_rate = 48000;
    session_info.settings.channel_count = 2;
    session_info.settings.sample_format = SampleFormat::F32P;
    session_info.settings.channel_layout = AudioChannelLayout::Stereo;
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
    media_import.display_name = "formal_mix_take.wav";
    media_import.source_path = (root / "media" / "formal_mix_take.wav").string();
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
    clip_info.primary_media_reference_binding =
        make_binding(AudioTimelineObjectKind::MediaReference);
    clip_info.name = "Formal Mix Clip";
    clip_info.media_source_id = source_id;
    clip_info.timeline_start_samples = 0;
    clip_info.duration_samples = 96000;
    clip_info.source_in_samples = 0;
    const AudioClipId clip_id =
        require_ok(database.create_clip(clip_info), "clip creation failed");
    const auto* clip = database.find_clip(clip_id);
    require(clip != nullptr, "clip lookup failed");

    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaReference,
                               clip->primary_media_reference_id.raw()},
                              "primary media reference");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::MediaSource, source_id.raw()},
                              "media source");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Clip, clip_id.raw()},
                              "clip");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Track, track_id.raw()},
                              "track");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Session, session_id.raw()},
                              "session");
    promote_to_delivery_ready(database,
                              {AudioProjectObjectKind::Project, database.project_id().raw()},
                              "project");

    AudioExportRequest export_request;
    export_request.session_id = session_id;
    export_request.destination_path = (root / "exports" / "formal_mix.wav").string();
    export_request.container = "wav";
    const AudioExportManifest manifest =
        require_ok(database.build_export_manifest(export_request),
                   "export manifest build failed");
    require_ok(manifest.validate(), "export manifest model validation failed");

    const fs::path manifest_path = root / "exports" / "formal_mix_manifest.json";
    require_ok(database.export_manifest_to_file(export_request, manifest_path.string()),
               "export manifest file write failed");
    const AudioExportManifest manifest_from_file =
        require_ok(database.validate_formal_export_manifest_file(manifest_path.string()),
                   "export manifest file validation failed");
    require(manifest_from_file.request.id == manifest.request.id,
            "validated export manifest should preserve the formal export id");
    require(manifest_from_file.project_version_id == manifest.project_version_id,
            "validated export manifest should preserve the formal project version");
    require(manifest_from_file.media_reference_ids == manifest.media_reference_ids,
            "validated export manifest should preserve formal media reference membership");
    require(manifest_from_file.media_source_version_ids == manifest.media_source_version_ids,
            "validated export manifest should preserve formal media source versions");

    std::ifstream manifest_stream(manifest_path, std::ios::binary);
    require(manifest_stream.good(), "export manifest file open failed");
    const std::string manifest_json((std::istreambuf_iterator<char>(manifest_stream)),
                                    std::istreambuf_iterator<char>());
    require(manifest_json.find("\"schema\":\"hola.audio.export_manifest\"") != std::string::npos,
            "export manifest file should persist the formal schema");

    const fs::path forged_manifest_path = root / "exports" / "formal_mix_manifest_forged.json";
    const std::string forged_manifest_json =
        replace_first_after(manifest_json,
                            "\"export_id\":\"" + manifest.request.id.to_string() + "\"",
                            "\"project_name\":\"" + manifest.project_name + "\"",
                            "\"project_name\":\"Forged Direction06 Export\"");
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

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_export_manifest_file_round_trip();
        std::cout << "audio_export_manifest_file_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
