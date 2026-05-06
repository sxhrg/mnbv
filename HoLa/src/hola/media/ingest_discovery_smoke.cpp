#include "hola/media/ingest_discovery.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace hola;
using namespace hola::media;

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

const media_fmt::VolumeFileEntry* find_volume_entry(const media_fmt::VolumeInventory& inventory,
                                                    std::string_view relative_path) {
    const auto it = std::find_if(inventory.entries.begin(), inventory.entries.end(),
                                 [&](const media_fmt::VolumeFileEntry& entry) {
                                     return entry.relative_path == relative_path;
                                 });
    return it == inventory.entries.end() ? nullptr : &*it;
}

bool has_issue_code(const media_fmt::VolumeInventory& inventory,
                    media_fmt::VolumeIssueCode code) {
    return std::any_of(inventory.issues.begin(), inventory.issues.end(),
                       [&](const media_fmt::VolumeIssue& issue) {
                           return issue.code == code;
                       });
}

void write_binary(const fs::path& path, const std::vector<u8>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open output file: " + path.string());
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    require(out.good(), "failed to write output file: " + path.string());
}

void write_text(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open output file: " + path.string());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    require(out.good(), "failed to write output file: " + path.string());
}

std::string normalized_absolute(const fs::path& path_value) {
    std::error_code ec;
    fs::path absolute = fs::absolute(path_value, ec);
    if (ec) {
        absolute = path_value.lexically_normal();
    } else {
        absolute = absolute.lexically_normal();
    }
    return hola::path::normalize(absolute.generic_string());
}

const DiscoveredVolume& require_volume(const DiscoverySnapshot& snapshot, const fs::path& root_path) {
    const std::string expected_root = normalized_absolute(root_path);
    const auto it = std::find_if(snapshot.volumes.begin(), snapshot.volumes.end(),
                                 [&](const DiscoveredVolume& volume) {
                                     return volume.root_path == expected_root;
                                 });
    if (it == snapshot.volumes.end()) {
        fail("expected discovered volume: " + expected_root);
    }
    return *it;
}

void require_marker(const media_fmt::VolumeInventory& inventory,
                    std::string_view marker,
                    const std::string& message) {
    require(std::find(inventory.detected_markers.begin(),
                      inventory.detected_markers.end(),
                      marker) != inventory.detected_markers.end(),
            message);
}

void push_u16_le(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>(value & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
}

void push_u32_le(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>(value & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFF));
}

void push_str(std::vector<u8>& bytes, const char* value) {
    while (*value) {
        bytes.push_back(static_cast<u8>(*value++));
    }
}

std::vector<u8> build_wav() {
    const u16 channels = 2;
    const u32 sample_rate = 48000;
    const u16 bits_per_sample = 16;
    const u32 sample_count = 24000;
    const u16 block_align = static_cast<u16>(channels * (bits_per_sample / 8));
    const u32 byte_rate = sample_rate * block_align;
    const u32 data_size = sample_count * block_align;

    std::vector<u8> wav;
    push_str(wav, "RIFF");
    push_u32_le(wav, 36 + data_size);
    push_str(wav, "WAVE");
    push_str(wav, "fmt ");
    push_u32_le(wav, 16);
    push_u16_le(wav, 1);
    push_u16_le(wav, channels);
    push_u32_le(wav, sample_rate);
    push_u32_le(wav, byte_rate);
    push_u16_le(wav, block_align);
    push_u16_le(wav, bits_per_sample);
    push_str(wav, "data");
    push_u32_le(wav, data_size);
    wav.resize(wav.size() + data_size, 0);
    return wav;
}

std::vector<u8> build_png() {
    return {
        0x89, 'P',  'N',  'G',  0x0D, 0x0A, 0x1A, 0x0A,
        0x00, 0x00, 0x00, 0x0D, 'I',  'H',  'D',  'R',
        0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
        0x08, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00,
    };
}

void assert_scan_refresh_and_queue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0001.WAV", build_wav());
    write_binary(root / "watch" / "field_ssd" / "STILLS" / "SHOT_A_0001.PNG", build_png());
    write_binary(root / "watch" / "field_ssd" / "STILLS" / "SHOT_A_0002.PNG", build_png());
    fs::create_directories(root / "watch" / "empty");

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        10,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 2, "expected two discovered volumes");
    const DiscoveredVolume& audio_volume = require_volume(snapshot, root / "watch" / "audio_card");
    require(audio_volume.inventory.kind == media_fmt::VolumeKind::AudioCard,
            "expected audio card classification");
    const DiscoveredVolume& field_volume = require_volume(snapshot, root / "watch" / "field_ssd");
    require(field_volume.inventory.kind == media_fmt::VolumeKind::FieldSsd,
            "expected field ssd classification");
    require(field_volume.inventory.has_image_sequences,
            "expected image sequence detection");

    IngestQueue queue;
    auto apply_result = queue.apply(snapshot);
    if (!apply_result.ok()) {
        fail("queue apply failed: " + apply_result.error().to_string());
    }
    require(queue.pending_count() == 2, "expected two pending queue items");

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("queue claim failed: " + claimed.error().to_string());
    }
    require(claimed.value().priority == 10, "unexpected queue priority");

    auto complete_result = queue.mark_completed(claimed.value().queue_id, "done");
    if (!complete_result.ok()) {
        fail("queue completion failed: " + complete_result.error().to_string());
    }

    write_binary(root / "watch" / "field_ssd" / "STILLS" / "SHOT_A_0003.PNG", build_png());

    auto refresh_result = IngestDiscovery::refresh(request, snapshot, nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("discovery refresh failed: " + refresh_result.error().to_string());
    }

    const auto& refresh_events = refresh_result.value().events;
    require(refresh_events.size() == 1,
            "expected one refresh event, got " + std::to_string(refresh_events.size()) +
                (refresh_events.empty()
                     ? std::string()
                     : " first_reason=" + refresh_events.front().reason));
    require(refresh_events[0].kind == DiscoveryEventKind::Modified,
            "expected modified discovery event");
    require(refresh_result.value().events[0].current_volume.root_path ==
                normalized_absolute(root / "watch" / "field_ssd"),
            "expected refresh event to remain attached to the field ssd root volume");

    fs::remove_all(root, ec);
}

void assert_supported_extension_discovery() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_extensions";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0001.AIFF", build_wav());
    write_binary(root / "watch" / "raw_ssd" / "RAW" / "A001_C001_0001.CRM", build_wav());
    write_binary(root / "watch" / "braw_ssd" / "REEL_A" / "A001_C001_0001GW.BRAW", build_wav());
    write_binary(root / "watch" / "r3d_ssd" / "REEL_A" / "A001_C001_0001.R3D", build_wav());
    write_binary(root / "watch" / "arri_ssd" / "REEL_A" / "A001_C001_0001.ARI", build_wav());
    write_binary(root / "watch" / "camera_card" / "DCIM" / "100CANON" / "IMG_0001.CR3", build_png());

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        6,
        10,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("extension discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 6, "expected six extension-discovered volumes");

    const DiscoveredVolume& audio_volume = require_volume(snapshot, root / "watch" / "audio_card");
    require(audio_volume.inventory.kind == media_fmt::VolumeKind::AudioCard,
            "expected AIFF volume to classify as audio card");

    const DiscoveredVolume& raw_volume = require_volume(snapshot, root / "watch" / "raw_ssd");
    require(raw_volume.inventory.kind == media_fmt::VolumeKind::FieldSsd,
            "expected CRM volume to classify as field ssd");
    require(raw_volume.inventory.layout == media_fmt::VolumeLayoutKind::CanonCrm,
            "expected CRM volume to classify as Canon CRM layout");

    const DiscoveredVolume& braw_volume = require_volume(snapshot, root / "watch" / "braw_ssd");
    require(braw_volume.inventory.kind == media_fmt::VolumeKind::FieldSsd,
            "expected BRAW volume to classify as field ssd");
    require(braw_volume.inventory.layout == media_fmt::VolumeLayoutKind::BlackmagicRaw,
            "expected BRAW volume to classify as Blackmagic RAW layout");

    const DiscoveredVolume& r3d_volume = require_volume(snapshot, root / "watch" / "r3d_ssd");
    require(r3d_volume.inventory.kind == media_fmt::VolumeKind::FieldSsd,
            "expected R3D volume to classify as field ssd");
    require(r3d_volume.inventory.layout == media_fmt::VolumeLayoutKind::RedcodeRaw,
            "expected R3D volume to classify as REDCODE RAW layout");

    const DiscoveredVolume& arri_volume = require_volume(snapshot, root / "watch" / "arri_ssd");
    require(arri_volume.inventory.kind == media_fmt::VolumeKind::FieldSsd,
            "expected ARRIRAW volume to classify as field ssd");
    require(arri_volume.inventory.layout == media_fmt::VolumeLayoutKind::ArriRaw,
            "expected ARRIRAW volume to classify as ARRIRAW layout");

    const DiscoveredVolume& camera_volume = require_volume(snapshot, root / "watch" / "camera_card");
    require(camera_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected CR3 DCIM volume to classify as camera card");
    require(camera_volume.inventory.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected CR3 DCIM volume to classify as DCIM camera layout");

    fs::remove_all(root, ec);
}

void assert_professional_layout_marker_discovery() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_layouts";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "p2_card" / "CONTENTS" / "VIDEO" / "0001AB.MXF",
                 {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01});
    write_text(root / "watch" / "p2_card" / "CONTENTS" / "CLIP" / "0001AB.XML", "<clip/>\n");
    write_text(root / "watch" / "p2_card" / "LASTCLIP.TXT", "0001AB\n");

    write_binary(root / "watch" / "recorder_card" / "PROJECTS" / "DAY01" / "TAKE0001.WAV", build_wav());

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        8,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("layout marker discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 2, "expected two marker-discovered volumes");

    const DiscoveredVolume& p2_volume = require_volume(snapshot, root / "watch" / "p2_card");
    require(p2_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected P2 volume to classify as camera card");
    require(p2_volume.inventory.layout == media_fmt::VolumeLayoutKind::PanasonicP2,
            "expected P2 volume to classify as Panasonic P2");
    require(std::find(p2_volume.inventory.detected_markers.begin(),
                      p2_volume.inventory.detected_markers.end(),
                      "CONTENTS/VIDEO") != p2_volume.inventory.detected_markers.end(),
            "expected P2 markers to include video bucket");
    require(std::find(p2_volume.inventory.detected_markers.begin(),
                      p2_volume.inventory.detected_markers.end(),
                      "LASTCLIP.TXT") != p2_volume.inventory.detected_markers.end(),
            "expected P2 markers to include LASTCLIP.TXT");

    const DiscoveredVolume& recorder_volume = require_volume(snapshot, root / "watch" / "recorder_card");
    require(recorder_volume.inventory.kind == media_fmt::VolumeKind::AudioCard,
            "expected recorder volume to classify as audio card");
    require(recorder_volume.inventory.layout == media_fmt::VolumeLayoutKind::AudioRecorder,
            "expected recorder volume to classify as audio recorder");
    require(std::find(recorder_volume.inventory.detected_markers.begin(),
                      recorder_volume.inventory.detected_markers.end(),
                      "PROJECTS") != recorder_volume.inventory.detected_markers.end(),
            "expected recorder markers to include PROJECTS");

    fs::remove_all(root, ec);
}

void assert_camera_card_layout_discovery_queue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_camera_cards";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "xdcam_card" / "XDROOT" / "CLIP" / "C0001.MXF",
                 {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01});
    write_text(root / "watch" / "xdcam_card" / "XDROOT" / "CLIP" / "C0001M01.XML",
               "<metadata clip=\"C0001\"/>\n");
    write_text(root / "watch" / "xdcam_card" / "XDROOT" / "SUB" / "C0001.XML",
               "<subclip id=\"C0001\"/>\n");

    write_binary(root / "watch" / "avchd_card" / "PRIVATE" / "AVCHD" / "BDMV" / "STREAM" / "00000.MTS",
                 {0x47, 0x40, 0x11, 0x10, 0x00, 0x00, 0xB0, 0x0D});
    write_text(root / "watch" / "avchd_card" / "PRIVATE" / "AVCHD" / "BDMV" / "CLIPINF" / "00000.CPI",
               "<clipinfo id=\"00000\"/>\n");
    write_text(root / "watch" / "avchd_card" / "PRIVATE" / "AVCHD" / "BDMV" / "PLAYLIST" / "00000.MPL",
               "<playlist id=\"00000\"/>\n");

    write_binary(root / "watch" / "bdmv_card" / "BDMV" / "STREAM" / "00001.MTS",
                 {0x47, 0x40, 0x11, 0x10, 0x00, 0x00, 0xB0, 0x0D});
    write_text(root / "watch" / "bdmv_card" / "BDMV" / "CLIPINF" / "00001.CPI",
               "<clipinfo id=\"00001\"/>\n");
    write_text(root / "watch" / "bdmv_card" / "BDMV" / "PLAYLIST" / "00001.MPL",
               "<playlist id=\"00001\"/>\n");

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        9,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("camera card layout discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 3, "expected three camera-card layout volumes");

    const DiscoveredVolume& xdcam_volume = require_volume(snapshot, root / "watch" / "xdcam_card");
    require(xdcam_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected XDCAM discovery volume to classify as camera card");
    require(xdcam_volume.inventory.layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected XDCAM discovery volume layout");
    require_marker(xdcam_volume.inventory,
                   "XDROOT/CLIP",
                   "expected XDCAM discovery markers to include XDROOT/CLIP");
    require(xdcam_volume.inventory.clip_count == 1, "expected one XDCAM discovery clip package");
    require(xdcam_volume.inventory.sidecar_file_count == 2,
            "expected two XDCAM discovery sidecar files");

    const DiscoveredVolume& avchd_volume = require_volume(snapshot, root / "watch" / "avchd_card");
    require(avchd_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected AVCHD discovery volume to classify as camera card");
    require(avchd_volume.inventory.layout == media_fmt::VolumeLayoutKind::Avchd,
            "expected AVCHD discovery volume layout");
    require_marker(avchd_volume.inventory,
                   "PRIVATE/AVCHD/BDMV/STREAM",
                   "expected AVCHD discovery markers to include PRIVATE/AVCHD/BDMV/STREAM");
    require(avchd_volume.inventory.clip_count == 1, "expected one AVCHD discovery clip package");
    require(avchd_volume.inventory.sidecar_file_count == 2,
            "expected two AVCHD discovery sidecar files");

    const DiscoveredVolume& bdmv_volume = require_volume(snapshot, root / "watch" / "bdmv_card");
    require(bdmv_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected root BDMV discovery volume to classify as camera card");
    require(bdmv_volume.inventory.layout == media_fmt::VolumeLayoutKind::Avchd,
            "expected root BDMV discovery volume layout");
    require_marker(bdmv_volume.inventory,
                   "BDMV/STREAM",
                   "expected root BDMV discovery markers to include BDMV/STREAM");
    require(bdmv_volume.inventory.clip_count == 1, "expected one root BDMV discovery clip package");
    require(bdmv_volume.inventory.sidecar_file_count == 2,
            "expected two root BDMV discovery sidecar files");

    IngestQueue queue;
    auto apply_result = queue.apply(snapshot);
    if (!apply_result.ok()) {
        fail("camera card layout queue apply failed: " + apply_result.error().to_string());
    }

    require(queue.pending_count() == 3, "expected three pending camera-card queue items");

    auto xdcam_item = queue.find_by_root((root / "watch" / "xdcam_card").string());
    if (!xdcam_item.ok()) {
        fail("expected queued XDCAM discovery volume: " + xdcam_item.error().to_string());
    }
    require(xdcam_item.value().state == IngestQueueItemState::Pending,
            "expected queued XDCAM discovery volume to remain pending");
    require(xdcam_item.value().kind == media_fmt::VolumeKind::CameraCard,
            "expected queued XDCAM discovery volume kind");
    require(xdcam_item.value().layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected queued XDCAM discovery layout");
    require(xdcam_item.value().clip_count == 1, "expected queued XDCAM discovery clip count");

    auto avchd_item = queue.find_by_root((root / "watch" / "avchd_card").string());
    if (!avchd_item.ok()) {
        fail("expected queued AVCHD discovery volume: " + avchd_item.error().to_string());
    }
    require(avchd_item.value().state == IngestQueueItemState::Pending,
            "expected queued AVCHD discovery volume to remain pending");
    require(avchd_item.value().kind == media_fmt::VolumeKind::CameraCard,
            "expected queued AVCHD discovery volume kind");
    require(avchd_item.value().layout == media_fmt::VolumeLayoutKind::Avchd,
            "expected queued AVCHD discovery layout");
    require(avchd_item.value().clip_count == 1, "expected queued AVCHD discovery clip count");

    auto bdmv_item = queue.find_by_root((root / "watch" / "bdmv_card").string());
    if (!bdmv_item.ok()) {
        fail("expected queued root BDMV discovery volume: " + bdmv_item.error().to_string());
    }
    require(bdmv_item.value().state == IngestQueueItemState::Pending,
            "expected queued root BDMV discovery volume to remain pending");
    require(bdmv_item.value().kind == media_fmt::VolumeKind::CameraCard,
            "expected queued root BDMV discovery volume kind");
    require(bdmv_item.value().layout == media_fmt::VolumeLayoutKind::Avchd,
            "expected queued root BDMV discovery layout");
    require(bdmv_item.value().clip_count == 1, "expected queued root BDMV discovery clip count");

    fs::remove_all(root, ec);
}

void assert_xdcam_top_level_metadata_discovery_preserved() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_xdcam_top_level_metadata";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "xdcam_card" / "XDROOT" / "CLIP" / "C0001.MXF",
                 {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01});
    write_text(root / "watch" / "xdcam_card" / "XDROOT" / "CLIP" / "C0001M01.XML",
               "<metadata clip=\"C0001\"/>\n");
    write_text(root / "watch" / "xdcam_card" / "XDROOT" / "SUB" / "C0001.XML",
               "<subclip id=\"C0001\"/>\n");
    write_text(root / "watch" / "xdcam_card" / "XDROOT" / "DISCMETA.XML",
               "<disc metadata=\"xdcam\"/>\n");

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        9,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("xdcam top-level metadata discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 1, "expected one XDCAM top-level metadata discovery volume");

    const DiscoveredVolume& xdcam_volume = require_volume(snapshot, root / "watch" / "xdcam_card");
    require(xdcam_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected XDCAM top-level metadata discovery volume to classify as camera card");
    require(xdcam_volume.inventory.layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected XDCAM top-level metadata discovery volume layout");
    require(xdcam_volume.inventory.clip_count == 1,
            "expected one XDCAM top-level metadata discovery clip package");
    require(xdcam_volume.inventory.sidecar_file_count == 2,
            "expected only clip-local XDCAM sidecars to count as discovery companions");
    require(!has_issue_code(xdcam_volume.inventory, media_fmt::VolumeIssueCode::OrphanCompanionGroup),
            "XDCAM top-level metadata should not report an orphan companion issue during discovery");
    require(xdcam_volume.inventory.clips.size() == 1,
            "unexpected XDCAM top-level metadata discovery clip count");

    const media_fmt::VolumeClipCandidate& planned_clip = xdcam_volume.inventory.clips[0];
    require(planned_clip.companion_paths.size() == 2,
            "expected two clip-local XDCAM discovery companion paths");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "XDROOT/DISCMETA.XML") == planned_clip.companion_paths.end(),
            "XDCAM top-level metadata must not attach to the discovered clip package");

    const media_fmt::VolumeFileEntry* preserved_entry =
        find_volume_entry(xdcam_volume.inventory, "XDROOT/DISCMETA.XML");
    require(preserved_entry != nullptr,
            "expected XDCAM top-level metadata to remain visible in discovery entries");
    require(!preserved_entry->is_directory, "XDCAM top-level metadata discovery entry should be a file");
    require(!preserved_entry->is_media, "XDCAM top-level metadata discovery entry should remain non-media");

    fs::remove_all(root, ec);
}

void assert_sony_xavcs_layout_discovery_queue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_sony_xavcs";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "sony_xavcs_card" / "PRIVATE" / "M4ROOT" / "CLIP" / "C0001.MP4",
                 {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70});

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        9,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("sony xavc s discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 1, "expected one Sony XAVC S discovery volume");

    const DiscoveredVolume& xavcs_volume = require_volume(snapshot, root / "watch" / "sony_xavcs_card");
    require(xavcs_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected Sony XAVC S discovery volume to classify as camera card");
    require(xavcs_volume.inventory.layout == media_fmt::VolumeLayoutKind::SonyXavcS,
            "expected Sony XAVC S discovery volume layout");
    require_marker(xavcs_volume.inventory,
                   "PRIVATE/M4ROOT/CLIP",
                   "expected Sony XAVC S discovery markers to include PRIVATE/M4ROOT/CLIP");
    require(xavcs_volume.inventory.clip_count == 1, "expected one Sony XAVC S discovery clip package");
    require(xavcs_volume.inventory.sidecar_file_count == 0,
            "expected minimal Sony XAVC S discovery fixture to avoid companion files");
    require(xavcs_volume.inventory.clips.size() == 1, "unexpected Sony XAVC S planned clip count");

    const media_fmt::VolumeClipCandidate& planned_clip = xavcs_volume.inventory.clips[0];
    require(planned_clip.clip_name == "C0001", "unexpected Sony XAVC S planned clip name");
    require(planned_clip.media_class == media_fmt::VolumeMediaClass::Video,
            "expected Sony XAVC S planned clip media class");
    require(planned_clip.primary_paths.size() == 1, "expected one Sony XAVC S planned primary path");
    require(planned_clip.companion_paths.empty(),
            "expected minimal Sony XAVC S planned clip to omit companion paths");
    require(planned_clip.primary_paths[0] == "PRIVATE/M4ROOT/CLIP/C0001.MP4",
            "unexpected Sony XAVC S planned primary member");
    require(planned_clip.relative_path == "PRIVATE/M4ROOT/CLIP/C0001.MP4",
            "unexpected Sony XAVC S planned relative path");

    IngestQueue queue;
    auto apply_result = queue.apply(snapshot);
    if (!apply_result.ok()) {
        fail("sony xavc s queue apply failed: " + apply_result.error().to_string());
    }

    require(queue.pending_count() == 1, "expected one pending Sony XAVC S queue item");

    auto xavcs_item = queue.find_by_root((root / "watch" / "sony_xavcs_card").string());
    if (!xavcs_item.ok()) {
        fail("expected queued Sony XAVC S discovery volume: " + xavcs_item.error().to_string());
    }
    require(xavcs_item.value().state == IngestQueueItemState::Pending,
            "expected queued Sony XAVC S discovery volume to remain pending");
    require(xavcs_item.value().kind == media_fmt::VolumeKind::CameraCard,
            "expected queued Sony XAVC S discovery volume kind");
    require(xavcs_item.value().layout == media_fmt::VolumeLayoutKind::SonyXavcS,
            "expected queued Sony XAVC S discovery layout");
    require(xavcs_item.value().clip_count == 1, "expected queued Sony XAVC S discovery clip count");

    fs::remove_all(root, ec);
}

void assert_canon_xf_layout_discovery_queue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_canon_xf";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "canon_xf_card" / "CONTENTS" / "CLIPS001" / "AA0001.MXF",
                 {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01});
    write_text(root / "watch" / "canon_xf_card" / "CONTENTS" / "CLIPS001" / "AA0001.XML",
               "<metadata clip=\"AA0001\"/>\n");
    write_binary(root / "watch" / "canon_xf_card" / "CONTENTS" / "CLIPS001" / "AA0001.CIF",
                 {'C', 'I', 'F', 0x01});

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        9,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("canon xf discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 1, "expected one Canon XF discovery volume");

    const DiscoveredVolume& canon_xf_volume = require_volume(snapshot, root / "watch" / "canon_xf_card");
    require(canon_xf_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected Canon XF discovery volume to classify as camera card");
    require(canon_xf_volume.inventory.layout == media_fmt::VolumeLayoutKind::CanonXf,
            "expected Canon XF discovery volume layout");
    require_marker(canon_xf_volume.inventory,
                   "CONTENTS/CLIPS001",
                   "expected Canon XF discovery markers to include CONTENTS/CLIPS001");
    require(canon_xf_volume.inventory.clip_count == 1, "expected one Canon XF discovery clip package");
    require(canon_xf_volume.inventory.sidecar_file_count == 2,
            "expected two Canon XF discovery sidecar files");
    require(canon_xf_volume.inventory.clips.size() == 1, "unexpected Canon XF planned clip count");

    const media_fmt::VolumeClipCandidate& planned_clip = canon_xf_volume.inventory.clips[0];
    require(planned_clip.clip_name == "AA0001", "unexpected Canon XF planned clip name");
    require(planned_clip.media_class == media_fmt::VolumeMediaClass::Video,
            "expected Canon XF planned clip media class");
    require(planned_clip.primary_paths.size() == 1, "expected one Canon XF planned primary path");
    require(planned_clip.companion_paths.size() == 2, "expected two Canon XF planned companion paths");
    require(planned_clip.primary_paths[0] == "CONTENTS/CLIPS001/AA0001.MXF",
            "unexpected Canon XF planned primary member");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "CONTENTS/CLIPS001/AA0001.XML") != planned_clip.companion_paths.end(),
            "missing Canon XF planned clip metadata companion");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "CONTENTS/CLIPS001/AA0001.CIF") != planned_clip.companion_paths.end(),
            "missing Canon XF planned clip index companion");
    require(planned_clip.relative_path == "CONTENTS/CLIPS001/AA0001.MXF",
            "unexpected Canon XF planned relative path");

    IngestQueue queue;
    auto apply_result = queue.apply(snapshot);
    if (!apply_result.ok()) {
        fail("canon xf queue apply failed: " + apply_result.error().to_string());
    }

    require(queue.pending_count() == 1, "expected one pending Canon XF queue item");

    auto canon_xf_item = queue.find_by_root((root / "watch" / "canon_xf_card").string());
    if (!canon_xf_item.ok()) {
        fail("expected queued Canon XF discovery volume: " + canon_xf_item.error().to_string());
    }
    require(canon_xf_item.value().state == IngestQueueItemState::Pending,
            "expected queued Canon XF discovery volume to remain pending");
    require(canon_xf_item.value().kind == media_fmt::VolumeKind::CameraCard,
            "expected queued Canon XF discovery volume kind");
    require(canon_xf_item.value().layout == media_fmt::VolumeLayoutKind::CanonXf,
            "expected queued Canon XF discovery layout");
    require(canon_xf_item.value().clip_count == 1, "expected queued Canon XF discovery clip count");

    fs::remove_all(root, ec);
}

void assert_sony_bpav_clpr_layout_discovery_queue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_sony_bpav_clpr";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.MP4",
                 {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70});
    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.SMI",
                 {'S', 'M', 'I', 0x01});
    write_text(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XML",
               "<metadata clip=\"C0001_01\"/>\n");
    write_text(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XMP",
               "<xmp clip=\"C0001_01\"/>\n");
    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01R01.BIM",
                 {'B', 'I', 'M', 0x01});
    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01I01.PPN",
                 {'P', 'P', 'N', 0x01});

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        9,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("sony bpav clpr discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 1, "expected one Sony BPAV/CLPR discovery volume");

    const DiscoveredVolume& bpav_volume = require_volume(snapshot, root / "watch" / "sony_bpav_card");
    require(bpav_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected Sony BPAV/CLPR discovery volume to classify as camera card");
    require(bpav_volume.inventory.layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected Sony BPAV/CLPR discovery volume layout to reuse Sony XDCAM");
    require_marker(bpav_volume.inventory,
                   "BPAV/CLPR",
                   "expected Sony BPAV/CLPR discovery markers to include BPAV/CLPR");
    require(bpav_volume.inventory.clip_count == 1, "expected one Sony BPAV/CLPR discovery clip package");
    require(bpav_volume.inventory.sidecar_file_count == 5,
            "expected five Sony BPAV/CLPR discovery sidecar files");
    require(bpav_volume.inventory.clips.size() == 1, "unexpected Sony BPAV/CLPR planned clip count");

    const media_fmt::VolumeClipCandidate& planned_clip = bpav_volume.inventory.clips[0];
    require(planned_clip.clip_name == "C0001_01", "unexpected Sony BPAV/CLPR planned clip name");
    require(planned_clip.primary_paths.size() == 1, "expected one Sony BPAV/CLPR planned primary path");
    require(planned_clip.companion_paths.size() == 5,
            "expected five Sony BPAV/CLPR planned companion paths");
    require(planned_clip.primary_paths[0] == "BPAV/CLPR/C0001_01/C0001_01.MP4",
            "unexpected Sony BPAV/CLPR planned primary member");
    require_marker(bpav_volume.inventory,
                   "BPAV/CLPR",
                   "expected Sony BPAV/CLPR discovery markers to remain present");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "BPAV/CLPR/C0001_01/C0001_01.SMI") != planned_clip.companion_paths.end(),
            "missing Sony BPAV/CLPR planned clip index companion");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "BPAV/CLPR/C0001_01/C0001_01M01.XML") != planned_clip.companion_paths.end(),
            "missing Sony BPAV/CLPR planned clip metadata companion");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "BPAV/CLPR/C0001_01/C0001_01M01.XMP") != planned_clip.companion_paths.end(),
            "missing Sony BPAV/CLPR planned xmp companion");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "BPAV/CLPR/C0001_01/C0001_01R01.BIM") != planned_clip.companion_paths.end(),
            "missing Sony BPAV/CLPR planned bim companion");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "BPAV/CLPR/C0001_01/C0001_01I01.PPN") != planned_clip.companion_paths.end(),
            "missing Sony BPAV/CLPR planned ppn companion");

    IngestQueue queue;
    auto apply_result = queue.apply(snapshot);
    if (!apply_result.ok()) {
        fail("sony bpav clpr queue apply failed: " + apply_result.error().to_string());
    }

    require(queue.pending_count() == 1, "expected one pending Sony BPAV/CLPR queue item");

    const std::vector<IngestQueueItem> pending_items = queue.items(IngestQueueItemState::Pending);
    require(pending_items.size() == 1, "expected exactly one pending Sony BPAV/CLPR queue entry");
    require(pending_items[0].root_path == normalized_absolute(root / "watch" / "sony_bpav_card"),
            "expected the pending Sony BPAV/CLPR queue entry to match the discovered root");

    auto bpav_item = queue.find_by_root((root / "watch" / "sony_bpav_card").string());
    if (!bpav_item.ok()) {
        fail("expected queued Sony BPAV/CLPR discovery volume: " + bpav_item.error().to_string());
    }
    require(bpav_item.value().state == IngestQueueItemState::Pending,
            "expected queued Sony BPAV/CLPR discovery volume to remain pending");
    require(bpav_item.value().kind == media_fmt::VolumeKind::CameraCard,
            "expected queued Sony BPAV/CLPR discovery volume kind");
    require(bpav_item.value().layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected queued Sony BPAV/CLPR discovery layout");
    require(bpav_item.value().clip_count == 1, "expected queued Sony BPAV/CLPR discovery clip count");

    fs::remove_all(root, ec);
}

void assert_sony_bpav_top_level_metadata_discovery_preserved() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_sony_bpav_top_level_metadata";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.MP4",
                 {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70});
    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.SMI",
                 {'S', 'M', 'I', 0x01});
    write_text(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XML",
               "<metadata clip=\"C0001_01\"/>\n");
    write_text(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XMP",
               "<xmp clip=\"C0001_01\"/>\n");
    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01R01.BIM",
                 {'B', 'I', 'M', 0x01});
    write_binary(root / "watch" / "sony_bpav_card" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01I01.PPN",
                 {'P', 'P', 'N', 0x01});
    write_text(root / "watch" / "sony_bpav_card" / "BPAV" / "MEDIAPRO.XML",
               "<mediapro profile=\"BPAV\"/>\n");

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        9,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("sony bpav top-level metadata discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 1, "expected one Sony BPAV top-level metadata discovery volume");

    const DiscoveredVolume& bpav_volume = require_volume(snapshot, root / "watch" / "sony_bpav_card");
    require(bpav_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected Sony BPAV top-level metadata discovery volume to classify as camera card");
    require(bpav_volume.inventory.layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected Sony BPAV top-level metadata discovery layout to reuse Sony XDCAM");
    require(bpav_volume.inventory.clip_count == 1,
            "expected one Sony BPAV top-level metadata discovery clip package");
    require(bpav_volume.inventory.sidecar_file_count == 5,
            "expected only clip-local Sony BPAV sidecars to count as discovery companions");
    require(!has_issue_code(bpav_volume.inventory, media_fmt::VolumeIssueCode::OrphanCompanionGroup),
            "BPAV top-level metadata should not report an orphan companion issue during discovery");
    require(bpav_volume.inventory.clips.size() == 1, "unexpected Sony BPAV top-level metadata clip count");

    const media_fmt::VolumeClipCandidate& planned_clip = bpav_volume.inventory.clips[0];
    require(planned_clip.companion_paths.size() == 5,
            "expected five clip-local Sony BPAV discovery companion paths");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "BPAV/MEDIAPRO.XML") == planned_clip.companion_paths.end(),
            "BPAV top-level metadata must not attach to the discovered clip package");

    const media_fmt::VolumeFileEntry* preserved_entry =
        find_volume_entry(bpav_volume.inventory, "BPAV/MEDIAPRO.XML");
    require(preserved_entry != nullptr,
            "expected BPAV top-level metadata to remain visible in discovery entries");
    require(!preserved_entry->is_directory, "BPAV top-level metadata discovery entry should be a file");
    require(!preserved_entry->is_media, "BPAV top-level metadata discovery entry should remain non-media");

    fs::remove_all(root, ec);
}

void assert_canon_xf_top_level_metadata_discovery_preserved() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_canon_xf_top_level_metadata";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "canon_xf_card" / "CONTENTS" / "CLIPS001" / "AA0001.MXF",
                 {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01});
    write_text(root / "watch" / "canon_xf_card" / "CONTENTS" / "CLIPS001" / "AA0001.XML",
               "<clip metadata=\"AA0001\"/>\n");
    write_binary(root / "watch" / "canon_xf_card" / "CONTENTS" / "CLIPS001" / "AA0001.CIF",
                 {'C', 'I', 'F', 0x01});
    write_text(root / "watch" / "canon_xf_card" / "CONTENTS" / "CARDMETA.XML",
               "<card metadata=\"canon_xf\"/>\n");

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        4,
        9,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("canon xf top-level metadata discovery scan failed: " + scan_result.error().to_string());
    }

    const DiscoverySnapshot& snapshot = scan_result.value();
    require(snapshot.volumes.size() == 1, "expected one Canon XF top-level metadata discovery volume");

    const DiscoveredVolume& canon_xf_volume = require_volume(snapshot, root / "watch" / "canon_xf_card");
    require(canon_xf_volume.inventory.kind == media_fmt::VolumeKind::CameraCard,
            "expected Canon XF top-level metadata discovery volume to classify as camera card");
    require(canon_xf_volume.inventory.layout == media_fmt::VolumeLayoutKind::CanonXf,
            "expected Canon XF top-level metadata discovery volume layout");
    require(canon_xf_volume.inventory.clip_count == 1,
            "expected one Canon XF top-level metadata discovery clip package");
    require(canon_xf_volume.inventory.sidecar_file_count == 2,
            "expected only clip-local Canon XF sidecars to count as discovery companions");
    require(!has_issue_code(canon_xf_volume.inventory, media_fmt::VolumeIssueCode::OrphanCompanionGroup),
            "Canon XF top-level metadata should not report an orphan companion issue during discovery");
    require(canon_xf_volume.inventory.clips.size() == 1,
            "unexpected Canon XF top-level metadata discovery clip count");

    const media_fmt::VolumeClipCandidate& planned_clip = canon_xf_volume.inventory.clips[0];
    require(planned_clip.companion_paths.size() == 2,
            "expected two clip-local Canon XF discovery companion paths");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "CONTENTS/CARDMETA.XML") == planned_clip.companion_paths.end(),
            "Canon XF top-level metadata must not attach to the discovered clip package");

    const media_fmt::VolumeFileEntry* preserved_entry =
        find_volume_entry(canon_xf_volume.inventory, "CONTENTS/CARDMETA.XML");
    require(preserved_entry != nullptr,
            "expected Canon XF top-level metadata to remain visible in discovery entries");
    require(!preserved_entry->is_directory, "Canon XF top-level metadata discovery entry should be a file");
    require(!preserved_entry->is_media, "Canon XF top-level metadata discovery entry should remain non-media");

    fs::remove_all(root, ec);
}

void assert_same_size_rewrite_refresh() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_rewrite";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path media_path = root / "watch" / "audio_card" / "AUDIO" / "TAKE0001.WAV";
    std::vector<u8> original = build_wav();
    write_binary(media_path, original);

    DiscoveryRequest request;
    request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("rewrite baseline discovery scan failed: " + scan_result.error().to_string());
    }
    require(scan_result.value().volumes.size() == 1, "expected one baseline volume");

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    std::vector<u8> rewritten = original;
    rewritten.back() = static_cast<u8>(rewritten.back() ^ 0x5Au);
    write_binary(media_path, rewritten);

    auto refresh_result = IngestDiscovery::refresh(request, scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("rewrite refresh failed: " + refresh_result.error().to_string());
    }

    const auto& refresh_events = refresh_result.value().events;
    require(refresh_events.size() == 1,
            "expected one refresh event after same-size rewrite, got " +
                std::to_string(refresh_events.size()));
    require(refresh_events[0].kind == DiscoveryEventKind::Modified,
            "expected modified event after same-size rewrite");
    require(refresh_events[0].reason == "fingerprint_changed",
            "expected fingerprint change reason after same-size rewrite");
    require(refresh_result.value().events[0].current_volume.root_path ==
                normalized_absolute(root / "watch" / "audio_card"),
            "expected same-size rewrite to stay bound to the audio card root volume");

    fs::remove_all(root, ec);
}

void assert_refresh_enables_auto_queue_items() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_auto_queue";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0001.WAV", build_wav());

    DiscoveryRequest initial_request;
    initial_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        false,
        2,
        4,
    });

    auto scan_result = IngestDiscovery::scan(initial_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("auto-queue baseline discovery scan failed: " + scan_result.error().to_string());
    }
    require(scan_result.value().volumes.size() == 1, "expected one auto-queue baseline volume");

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("auto-queue baseline queue apply failed: " + apply_result.error().to_string());
    }

    require(queue.pending_count() == 0, "auto-queue disabled volume should not be pending");
    const auto initial_items = queue.items();
    require(initial_items.size() == 1, "expected one auto-queue baseline queue item");
    require(initial_items[0].state == IngestQueueItemState::Ignored,
            "auto-queue disabled volume should be ignored");
    require(initial_items[0].note == "auto_queue_disabled",
            "auto-queue disabled volume should carry the policy note");

    DiscoveryRequest enabled_request = initial_request;
    enabled_request.roots[0].auto_queue = true;

    auto refresh_result = IngestDiscovery::refresh(enabled_request, scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("auto-queue refresh failed: " + refresh_result.error().to_string());
    }

    require(refresh_result.value().events.size() == 1,
            "expected one auto-queue refresh event");
    require(refresh_result.value().events[0].kind == DiscoveryEventKind::Modified,
            "expected auto-queue refresh to report a modified volume");
    require(refresh_result.value().events[0].reason == "queue_policy_changed",
            "expected auto-queue refresh to report queue policy change");

    auto refresh_apply = queue.apply(refresh_result.value());
    if (!refresh_apply.ok()) {
        fail("auto-queue refresh queue apply failed: " + refresh_apply.error().to_string());
    }

    require(queue.pending_count() == 1, "auto-queue enabled volume should become pending");
    const auto updated_items = queue.items();
    require(updated_items.size() == 1, "expected one auto-queue refreshed queue item");
    require(updated_items[0].state == IngestQueueItemState::Pending,
            "auto-queue enabled volume should move to pending");
    require(updated_items[0].note == "queue_policy_changed",
            "auto-queue enabled volume should record the policy change");

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("auto-queue enabled queue claim failed: " + claimed.error().to_string());
    }
    require(claimed.value().queue_id == initial_items[0].queue_id,
            "auto-queue refresh should preserve the existing queue item");
    require(claimed.value().state == IngestQueueItemState::Claimed,
            "claimed auto-queue item should move to claimed");

    fs::remove_all(root, ec);
}

void assert_reappeared_claimed_volume_is_requeued() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_reappeared_claimed";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path watch_root = root / "watch";
    const fs::path volume_root = watch_root / "audio_card";
    const fs::path media_path = volume_root / "AUDIO" / "TAKE0001.WAV";
    const std::vector<u8> wav = build_wav();
    write_binary(media_path, wav);

    DiscoveryRequest request;
    request.roots.push_back({
        watch_root.string(),
        false,
        true,
        false,
        true,
        true,
        2,
        8,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("reappeared-claimed scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("reappeared-claimed queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("reappeared-claimed queue claim failed: " + claimed.error().to_string());
    }

    fs::remove_all(volume_root, ec);

    auto removed_refresh = IngestDiscovery::refresh(request, scan_result.value(), nullptr, nullptr);
    if (!removed_refresh.ok()) {
        fail("reappeared-claimed removal refresh failed: " + removed_refresh.error().to_string());
    }
    require(removed_refresh.value().events.size() == 1,
            "expected one removal refresh event");
    require(removed_refresh.value().events[0].kind == DiscoveryEventKind::Removed,
            "expected removal refresh to report removed");

    auto removed_apply = queue.apply(removed_refresh.value());
    if (!removed_apply.ok()) {
        fail("reappeared-claimed removal apply failed: " + removed_apply.error().to_string());
    }

    auto missing_item = queue.find(claimed.value().queue_id);
    if (!missing_item.ok()) {
        fail("reappeared-claimed queue lookup after removal failed: " +
             missing_item.error().to_string());
    }
    require(!missing_item.value().present, "expected claimed queue item to be marked missing");
    require(missing_item.value().state == IngestQueueItemState::Claimed,
            "missing claimed item should remain claimed until the volume reappears");

    write_binary(media_path, wav);

    auto reappeared_refresh =
        IngestDiscovery::refresh(request, removed_refresh.value().snapshot, nullptr, nullptr);
    if (!reappeared_refresh.ok()) {
        fail("reappeared-claimed add refresh failed: " + reappeared_refresh.error().to_string());
    }
    require(reappeared_refresh.value().events.size() == 1,
            "expected one reappeared refresh event");
    require(reappeared_refresh.value().events[0].kind == DiscoveryEventKind::Added,
            "expected reappeared refresh to report added");

    auto reappeared_apply = queue.apply(reappeared_refresh.value());
    if (!reappeared_apply.ok()) {
        fail("reappeared-claimed add apply failed: " + reappeared_apply.error().to_string());
    }

    auto reappeared_item = queue.find(claimed.value().queue_id);
    if (!reappeared_item.ok()) {
        fail("reappeared-claimed queue lookup after reappearance failed: " +
             reappeared_item.error().to_string());
    }
    require(reappeared_item.value().present, "reappeared volume should be present again");
    require(reappeared_item.value().state == IngestQueueItemState::Pending,
            "reappeared claimed volume should be requeued");
    require(reappeared_item.value().note == "volume_reappeared",
            "reappeared claimed volume should explain the stale-claim recovery");
    require(queue.pending_count() == 1,
            "reappeared claimed volume should contribute one pending queue item");

    auto reclaimed = queue.claim_next();
    if (!reclaimed.ok()) {
        fail("reappeared-claimed reclaim failed: " + reclaimed.error().to_string());
    }
    require(reclaimed.value().queue_id == claimed.value().queue_id,
            "reappeared claimed volume should preserve the queue item identity");

    fs::remove_all(root, ec);
}

void assert_root_path_change_preserves_identity() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_root_change";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path watch_root = root / "watch";
    const fs::path original_root = watch_root / "audio_card_a";
    const fs::path relocated_root = watch_root / "audio_card_b";
    const fs::path media_path = original_root / "AUDIO" / "TAKE0001.WAV";
    write_binary(media_path, build_wav());

    DiscoveryRequest request;
    request.roots.push_back({
        watch_root.string(),
        false,
        true,
        false,
        true,
        true,
        2,
        7,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("root-change baseline scan failed: " + scan_result.error().to_string());
    }
    require(scan_result.value().volumes.size() == 1,
            "expected one baseline volume before root change");

    const auto baseline = require_volume(scan_result.value(), original_root);

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("root-change baseline queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("root-change baseline claim failed: " + claimed.error().to_string());
    }

    auto complete_result = queue.mark_completed(claimed.value().queue_id, "already_ingested");
    if (!complete_result.ok()) {
        fail("root-change completion failed: " + complete_result.error().to_string());
    }

    fs::rename(original_root, relocated_root, ec);
    require(!ec, "failed to rename volume root for root-change smoke");

    auto refresh_result = IngestDiscovery::refresh(request, scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("root-change refresh failed: " + refresh_result.error().to_string());
    }

    require(refresh_result.value().events.size() == 1,
            "expected one root-change refresh event");
    const DiscoveryEvent& event = refresh_result.value().events[0];
    require(event.kind == DiscoveryEventKind::Modified,
            "expected root-change refresh to report modified");
    require(event.reason == "root_path_changed",
            "expected root-change refresh reason to be root_path_changed");
    require(event.previous_volume.root_path == normalized_absolute(original_root),
            "expected root-change refresh to preserve previous root");
    require(event.current_volume.root_path == normalized_absolute(relocated_root),
            "expected root-change refresh to report relocated root");
    require(event.current_volume.discovery_id == baseline.discovery_id,
            "expected root-change refresh to preserve discovery identity");

    auto refresh_apply = queue.apply(refresh_result.value());
    if (!refresh_apply.ok()) {
        fail("root-change refresh queue apply failed: " + refresh_apply.error().to_string());
    }

    auto relocated_item = queue.find(claimed.value().queue_id);
    if (!relocated_item.ok()) {
        fail("root-change queue lookup failed: " + relocated_item.error().to_string());
    }
    require(relocated_item.value().root_path == normalized_absolute(relocated_root),
            "expected relocated queue item root path to update");
    require(relocated_item.value().discovery_id == baseline.discovery_id,
            "expected relocated queue item discovery id to stay stable");
    require(relocated_item.value().state == IngestQueueItemState::Completed,
            "completed queue item should stay completed after root change");
    require(relocated_item.value().note == "already_ingested",
            "completed queue item note should survive root change");
    require(queue.pending_count() == 0,
            "completed relocated item should not become pending");

    auto lookup_by_new_root = queue.find_by_root(relocated_root.string());
    if (!lookup_by_new_root.ok()) {
        fail("root-change lookup by relocated root failed: " +
             lookup_by_new_root.error().to_string());
    }
    require(lookup_by_new_root.value().queue_id == claimed.value().queue_id,
            "root-change lookup should preserve queue identity");

    fs::remove_all(root, ec);
}

void assert_root_path_change_requeues_claimed_volume() {
    const fs::path root =
        fs::temp_directory_path() / "hola_ingest_discovery_smoke_root_change_claimed";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path watch_root = root / "watch";
    const fs::path original_root = watch_root / "audio_card_a";
    const fs::path relocated_root = watch_root / "audio_card_b";
    write_binary(original_root / "AUDIO" / "TAKE0001.WAV", build_wav());

    DiscoveryRequest request;
    request.roots.push_back({
        watch_root.string(),
        false,
        true,
        false,
        true,
        true,
        2,
        7,
    });

    auto scan_result = IngestDiscovery::scan(request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("root-change-claimed baseline scan failed: " +
             scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("root-change-claimed baseline queue apply failed: " +
             apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("root-change-claimed claim failed: " + claimed.error().to_string());
    }

    fs::rename(original_root, relocated_root, ec);
    require(!ec, "failed to rename claimed volume root for root-change smoke");

    auto refresh_result = IngestDiscovery::refresh(request, scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("root-change-claimed refresh failed: " + refresh_result.error().to_string());
    }
    require(refresh_result.value().events.size() == 1,
            "expected one root-change-claimed refresh event");
    require(refresh_result.value().events[0].kind == DiscoveryEventKind::Modified,
            "expected root-change-claimed refresh to report modified");
    require(refresh_result.value().events[0].reason == "root_path_changed",
            "expected root-change-claimed refresh to report root path change");

    auto refresh_apply = queue.apply(refresh_result.value());
    if (!refresh_apply.ok()) {
        fail("root-change-claimed queue apply failed: " +
             refresh_apply.error().to_string());
    }

    auto relocated_item = queue.find(claimed.value().queue_id);
    if (!relocated_item.ok()) {
        fail("root-change-claimed queue lookup failed: " +
             relocated_item.error().to_string());
    }
    require(relocated_item.value().root_path == normalized_absolute(relocated_root),
            "expected claimed relocated queue item root path to update");
    require(relocated_item.value().state == IngestQueueItemState::Pending,
            "claimed relocated volume should be requeued");
    require(relocated_item.value().note == "volume_reappeared",
            "claimed relocated volume should explain stale claim recovery");

    auto reclaimed = queue.claim_next();
    if (!reclaimed.ok()) {
        fail("root-change-claimed reclaim failed: " + reclaimed.error().to_string());
    }
    require(reclaimed.value().queue_id == claimed.value().queue_id,
            "claimed relocated volume should preserve queue identity");

    fs::remove_all(root, ec);
}

void assert_watcher_root_path_change_preserves_claimed_identity() {
    const fs::path root =
        fs::temp_directory_path() / "hola_ingest_discovery_smoke_watcher_root_change";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path watch_root = root / "watch";
    const fs::path original_root = watch_root / "audio_card_a";
    const fs::path relocated_root = watch_root / "audio_card_b";
    write_binary(original_root / "AUDIO" / "TAKE0001.WAV", build_wav());

    DiscoveryWatchRequest request;
    request.discovery_request.roots.push_back({
        watch_root.string(),
        false,
        true,
        false,
        true,
        true,
        2,
        7,
    });
    request.poll_interval_ms = 50;

    IngestQueue queue;
    IngestDiscoveryWatcher watcher;

    std::mutex mutex;
    std::condition_variable cv;
    std::vector<DiscoveryWatchUpdate> updates;
    std::vector<Status> errors;

    watcher.on_update.connect([&](DiscoveryWatchUpdate update) {
        std::lock_guard<std::mutex> lock(mutex);
        updates.push_back(std::move(update));
        cv.notify_all();
    });
    watcher.on_error.connect([&](Status status) {
        std::lock_guard<std::mutex> lock(mutex);
        errors.push_back(std::move(status));
        cv.notify_all();
    });

    auto start_result = watcher.start(request, &queue);
    if (!start_result.ok()) {
        fail("watcher root-change start failed: " + start_result.error().to_string());
    }

    auto wait_for_updates = [&](size_t minimum_updates, const std::string& label) {
        std::unique_lock<std::mutex> lock(mutex);
        const bool ready = cv.wait_for(lock, std::chrono::seconds(5), [&]() {
            return updates.size() >= minimum_updates || !errors.empty();
        });
        require(ready, "timed out waiting for " + label);
        if (!errors.empty()) {
            watcher.stop();
            fail("watcher error while waiting for " + label + ": " + errors.front().to_string());
        }
    };

    wait_for_updates(1, "watcher root-change initial scan");

    DiscoveryWatchUpdate initial_update;
    {
        std::lock_guard<std::mutex> lock(mutex);
        initial_update = updates.front();
    }
    require(initial_update.initial_scan, "expected watcher root-change initial update");
    require(initial_update.refresh_index == 0,
            "expected watcher root-change initial refresh index to be zero");
    require(initial_update.snapshot.volumes.size() == 1,
            "expected one watcher root-change volume on initial scan");
    require(initial_update.queue_size == 1, "expected watcher root-change queue size to be one");
    require(initial_update.pending_queue_items == 1,
            "expected one pending watcher root-change queue item");

    const auto baseline = require_volume(initial_update.snapshot, original_root);

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        watcher.stop();
        fail("watcher root-change claim failed: " + claimed.error().to_string());
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    fs::rename(original_root, relocated_root, ec);
    require(!ec, "failed to rename watcher volume root for root-change smoke");

    wait_for_updates(2, "watcher root-change refresh");

    DiscoveryWatchUpdate refresh_update;
    {
        std::lock_guard<std::mutex> lock(mutex);
        refresh_update = updates.back();
    }
    require(!refresh_update.initial_scan, "expected watcher root-change refresh update");
    require(refresh_update.refresh_index >= 1,
            "expected watcher root-change refresh index to advance");
    require(refresh_update.events.size() == 1,
            "expected one watcher root-change refresh event");
    require(refresh_update.events[0].kind == DiscoveryEventKind::Modified,
            "expected watcher root-change refresh to report modified volume");
    require(refresh_update.events[0].reason == "root_path_changed",
            "expected watcher root-change refresh to report root path change");
    require(refresh_update.events[0].previous_volume.root_path ==
                normalized_absolute(original_root),
            "expected watcher root-change refresh to preserve previous root");
    require(refresh_update.events[0].current_volume.root_path ==
                normalized_absolute(relocated_root),
            "expected watcher root-change refresh to report relocated root");
    require(refresh_update.events[0].current_volume.discovery_id == baseline.discovery_id,
            "expected watcher root-change refresh to preserve discovery identity");
    require(refresh_update.queue_size == 1,
            "expected watcher root-change queue size to remain one");
    require(refresh_update.pending_queue_items == 1,
            "expected watcher root-change refresh to requeue the claimed item");

    auto relocated_item = queue.find(claimed.value().queue_id);
    if (!relocated_item.ok()) {
        watcher.stop();
        fail("watcher root-change queue lookup failed: " +
             relocated_item.error().to_string());
    }
    require(relocated_item.value().root_path == normalized_absolute(relocated_root),
            "expected watcher root-change queue item root path to update");
    require(relocated_item.value().discovery_id == baseline.discovery_id,
            "expected watcher root-change queue item discovery id to stay stable");
    require(relocated_item.value().state == IngestQueueItemState::Pending,
            "expected watcher root-change queue item to be pending again");
    require(relocated_item.value().note == "volume_reappeared",
            "expected watcher root-change queue item to explain stale-claim recovery");

    auto lookup_by_new_root = queue.find_by_root(relocated_root.string());
    if (!lookup_by_new_root.ok()) {
        watcher.stop();
        fail("watcher root-change lookup by relocated root failed: " +
             lookup_by_new_root.error().to_string());
    }
    require(lookup_by_new_root.value().queue_id == claimed.value().queue_id,
            "expected watcher root-change lookup to preserve queue identity");

    auto watcher_snapshot = watcher.snapshot();
    if (!watcher_snapshot.ok()) {
        watcher.stop();
        fail("watcher root-change snapshot query failed: " + watcher_snapshot.error().to_string());
    }
    require(watcher_snapshot.value().volumes.size() == 1,
            "expected watcher root-change snapshot to retain one volume");
    require(watcher_snapshot.value().volumes[0].root_path == normalized_absolute(relocated_root),
            "expected watcher root-change snapshot to report relocated root");
    require(watcher_snapshot.value().volumes[0].discovery_id == baseline.discovery_id,
            "expected watcher root-change snapshot to preserve discovery identity");

    const DiscoveryWatchState state = watcher.state();
    require(state.running, "expected watcher root-change state to report running before stop");
    require(state.refresh_index >= refresh_update.refresh_index,
            "expected watcher root-change state refresh index to include the rename refresh");
    require(state.queue_size == 1, "expected watcher root-change state queue size");
    require(state.pending_queue_items == 1,
            "expected watcher root-change state pending count to reflect the last refresh");
    require(state.last_error.ok(), "expected watcher root-change state last_error to be clear");

    auto reclaimed = queue.claim_next();
    if (!reclaimed.ok()) {
        watcher.stop();
        fail("watcher root-change reclaim failed: " + reclaimed.error().to_string());
    }
    require(reclaimed.value().queue_id == claimed.value().queue_id,
            "expected watcher root-change reclaim to preserve queue identity");

    watcher.stop();
    require(!watcher.running(), "expected watcher root-change to stop cleanly");
    require(!watcher.state().running,
            "expected stopped watcher root-change state to report not running");

    fs::remove_all(root, ec);
}

void assert_watcher_requeues_modified_volume() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_discovery_smoke_watcher";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path media_path = root / "watch" / "audio_card" / "AUDIO" / "TAKE0001.WAV";
    std::vector<u8> original = build_wav();
    write_binary(media_path, original);

    DiscoveryWatchRequest request;
    request.discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        6,
    });
    request.poll_interval_ms = 50;

    IngestQueue queue;
    IngestDiscoveryWatcher watcher;

    std::mutex mutex;
    std::condition_variable cv;
    std::vector<DiscoveryWatchUpdate> updates;
    std::vector<Status> errors;

    watcher.on_update.connect([&](DiscoveryWatchUpdate update) {
        std::lock_guard<std::mutex> lock(mutex);
        updates.push_back(std::move(update));
        cv.notify_all();
    });
    watcher.on_error.connect([&](Status status) {
        std::lock_guard<std::mutex> lock(mutex);
        errors.push_back(std::move(status));
        cv.notify_all();
    });

    auto start_result = watcher.start(request, &queue);
    if (!start_result.ok()) {
        fail("watcher start failed: " + start_result.error().to_string());
    }

    auto wait_for_updates = [&](size_t minimum_updates, const std::string& label) {
        std::unique_lock<std::mutex> lock(mutex);
        const bool ready = cv.wait_for(lock, std::chrono::seconds(5), [&]() {
            return updates.size() >= minimum_updates || !errors.empty();
        });
        require(ready, "timed out waiting for " + label);
        if (!errors.empty()) {
            fail("watcher error while waiting for " + label + ": " + errors.front().to_string());
        }
    };

    wait_for_updates(1, "watcher initial scan");

    DiscoveryWatchUpdate initial_update;
    {
        std::lock_guard<std::mutex> lock(mutex);
        initial_update = updates.front();
    }
    require(initial_update.initial_scan, "expected watcher initial update");
    require(initial_update.refresh_index == 0, "expected watcher initial refresh index to be zero");
    require(initial_update.snapshot.volumes.size() == 1, "expected one watcher-discovered volume");
    require(initial_update.queue_size == 1, "expected watcher queue size to be one");
    require(initial_update.pending_queue_items == 1, "expected one pending watcher queue item");

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        watcher.stop();
        fail("watcher queue claim failed: " + claimed.error().to_string());
    }

    auto complete_result = queue.mark_completed(claimed.value().queue_id, "done");
    if (!complete_result.ok()) {
        watcher.stop();
        fail("watcher queue completion failed: " + complete_result.error().to_string());
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    std::vector<u8> rewritten = original;
    rewritten.back() = static_cast<u8>(rewritten.back() ^ 0x33u);
    write_binary(media_path, rewritten);

    wait_for_updates(2, "watcher refresh after rewrite");

    DiscoveryWatchUpdate refresh_update;
    {
        std::lock_guard<std::mutex> lock(mutex);
        refresh_update = updates.back();
    }
    require(!refresh_update.initial_scan, "expected watcher refresh update after rewrite");
    require(refresh_update.refresh_index >= 1, "expected watcher refresh index to advance");
    require(refresh_update.events.size() == 1, "expected one watcher refresh event");
    require(refresh_update.events[0].kind == DiscoveryEventKind::Modified,
            "expected watcher refresh to report modified volume");
    require(refresh_update.events[0].reason == "fingerprint_changed",
            "expected watcher refresh to report fingerprint change");
    require(refresh_update.queue_size == 1, "expected watcher queue size to remain one");
    require(refresh_update.pending_queue_items == 1,
            "expected watcher refresh to requeue the completed item");

    auto updated_item = queue.find(claimed.value().queue_id);
    if (!updated_item.ok()) {
        watcher.stop();
        fail("watcher queue lookup failed: " + updated_item.error().to_string());
    }
    require(updated_item.value().state == IngestQueueItemState::Pending,
            "expected modified watcher queue item to be pending again");
    require(updated_item.value().note == "volume_updated",
            "expected modified watcher queue item to note volume_updated");

    auto watcher_snapshot = watcher.snapshot();
    if (!watcher_snapshot.ok()) {
        watcher.stop();
        fail("watcher snapshot query failed: " + watcher_snapshot.error().to_string());
    }
    require(watcher_snapshot.value().volumes.size() == 1, "expected watcher snapshot to retain one volume");

    const DiscoveryWatchState state = watcher.state();
    require(state.running, "expected watcher state to report running before stop");
    require(state.refresh_index >= refresh_update.refresh_index,
            "expected watcher state refresh index to include the rewrite refresh");
    require(state.queue_size == 1, "expected watcher state queue size");
    require(state.pending_queue_items == 1, "expected watcher state pending count");
    require(state.last_error.ok(), "expected watcher state last_error to be clear");

    watcher.stop();
    require(!watcher.running(), "expected watcher to stop cleanly");
    require(!watcher.state().running, "expected stopped watcher state to report not running");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_watcher_root_path_change_preserves_claimed_identity();
        assert_watcher_requeues_modified_volume();
        assert_scan_refresh_and_queue();
        assert_supported_extension_discovery();
        assert_professional_layout_marker_discovery();
        assert_camera_card_layout_discovery_queue();
        assert_xdcam_top_level_metadata_discovery_preserved();
        assert_sony_xavcs_layout_discovery_queue();
        assert_canon_xf_layout_discovery_queue();
        assert_canon_xf_top_level_metadata_discovery_preserved();
        assert_sony_bpav_clpr_layout_discovery_queue();
        assert_sony_bpav_top_level_metadata_discovery_preserved();
        assert_same_size_rewrite_refresh();
        assert_refresh_enables_auto_queue_items();
        assert_root_path_change_preserves_identity();
        assert_root_path_change_requeues_claimed_volume();
        assert_reappeared_claimed_volume_is_requeued();
        std::cout << "ingest_discovery_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        fail(std::string("unexpected exception: ") + e.what());
    }
}
