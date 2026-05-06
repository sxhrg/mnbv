#include "hola/media/asset_monitor.h"

#include "hola/core/path_utils.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/media_fmt/sha256.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <system_error>

namespace hola::media {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kDomain = "media.asset_monitor";
constexpr std::size_t kDigestBlockBytes = 1024 * 1024;

enum class MediaFamily : i32 {
    Unknown = 0,
    Visual,
    Audio,
};

Result<void> check_cancelled(CancelToken* cancel) {
    if (cancel != nullptr && cancel->is_cancelled()) {
        const std::string reason = cancel->cancel_reason();
        return Status::cancelled(
            reason.empty() ? "Asset monitor cancelled"
                           : "Asset monitor cancelled: " + reason,
            std::string(kDomain));
    }
    return {};
}

void emit_progress(Signal<AssetMonitorProgress>* progress,
                   i32 asset_index,
                   i32 asset_count,
                   const AssetInfo& asset,
                   AssetMonitorPathKind path_kind,
                   std::string current_path,
                   std::string message) {
    if (progress == nullptr) {
        return;
    }

    AssetMonitorProgress state;
    state.asset_index = asset_index;
    state.asset_count = asset_count;
    state.asset_id = asset.id;
    state.path_kind = path_kind;
    state.asset_name = asset.name;
    state.current_path = std::move(current_path);
    state.message = std::move(message);
    progress->emit(state);
}

std::string to_lower_ascii(std::string_view text) {
    std::string lowered(text);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return lowered;
}

bool equal_folded(std::string_view lhs, std::string_view rhs) {
    return to_lower_ascii(lhs) == to_lower_ascii(rhs);
}

std::string format_i64(i64 value) {
    return std::to_string(value);
}

std::string format_f64(f64 value) {
    std::string text = std::to_string(value);
    while (!text.empty() && text.back() == '0') {
        text.pop_back();
    }
    if (!text.empty() && text.back() == '.') {
        text.push_back('0');
    }
    return text.empty() ? "0.0" : text;
}

bool duration_matches(f64 expected_seconds, f64 actual_seconds) {
    if (!(expected_seconds > 0.0) || !(actual_seconds > 0.0)) {
        return true;
    }

    const f64 diff = std::abs(expected_seconds - actual_seconds);
    const f64 tolerance = std::max(0.05, std::max(expected_seconds, actual_seconds) * 0.01);
    return diff <= tolerance;
}

bool rate_matches(f64 expected, f64 actual) {
    if (!(expected > 0.0) || !(actual > 0.0)) {
        return true;
    }
    return std::abs(expected - actual) <= std::max(0.1, expected * 0.01);
}

void mark_updated_field(AssetMonitorEntry& entry, std::string_view field_name) {
    const auto it = std::find(entry.updated_fields.begin(), entry.updated_fields.end(), field_name);
    if (it == entry.updated_fields.end()) {
        entry.updated_fields.emplace_back(field_name);
    }
}

void add_finding(AssetMonitorResult& result,
                 AssetMonitorEntry& entry,
                 AssetMonitorFindingKind kind,
                 AssetMonitorPathKind path_kind,
                 StatusCode code,
                 std::string path_value,
                 std::string field,
                 std::string expected_value,
                 std::string actual_value,
                 std::string detail) {
    AssetMonitorFinding finding;
    finding.kind = kind;
    finding.path_kind = path_kind;
    finding.code = code;
    finding.path = std::move(path_value);
    finding.field = std::move(field);
    finding.expected_value = std::move(expected_value);
    finding.actual_value = std::move(actual_value);
    finding.detail = std::move(detail);
    entry.findings.push_back(std::move(finding));

    switch (kind) {
        case AssetMonitorFindingKind::EmptyPath:
        case AssetMonitorFindingKind::MissingPath:
            ++result.missing_paths;
            break;
        case AssetMonitorFindingKind::ProbeFailed:
            ++result.probe_failures;
            break;
        case AssetMonitorFindingKind::FileSizeMismatch:
        case AssetMonitorFindingKind::ChecksumMismatch:
        case AssetMonitorFindingKind::MetadataMismatch:
            ++result.mismatch_count;
            break;
        case AssetMonitorFindingKind::InspectionFailed:
        default:
            break;
    }
}

Result<std::string> compute_file_sha256(std::string_view file_path) {
    std::ifstream input(path::to_native(file_path), std::ios::binary);
    if (!input.is_open()) {
        return Status::io_error(
            "Failed to open file for hashing: " + std::string(file_path),
            std::string(kDomain));
    }

    media_fmt::Sha256 sha;
    std::vector<char> buffer(kDigestBlockBytes);
    while (input.good()) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize read_count = input.gcount();
        if (read_count > 0) {
            sha.update(buffer.data(), static_cast<std::size_t>(read_count));
        }
    }

    if (!input.eof()) {
        return Status::io_error(
            "Failed while hashing file: " + std::string(file_path),
            std::string(kDomain));
    }

    return sha.final_hex();
}

std::vector<AssetInfo> select_assets(const AssetRegistry& registry,
                                     const AssetMonitorRequest& request) {
    std::vector<AssetInfo> selected;
    if (!request.asset_ids.empty()) {
        selected.reserve(request.asset_ids.size());
        for (const StableId& asset_id : request.asset_ids) {
            if (const AssetInfo* asset = registry.find(asset_id); asset != nullptr) {
                selected.push_back(*asset);
            }
        }
        return selected;
    }

    auto all_assets = registry.all_assets();
    selected.reserve(all_assets.size());
    for (const AssetInfo* asset : all_assets) {
        if (asset != nullptr) {
            selected.push_back(*asset);
        }
    }

    std::sort(selected.begin(), selected.end(), [](const AssetInfo& lhs, const AssetInfo& rhs) {
        if (lhs.source_path != rhs.source_path) {
            return lhs.source_path < rhs.source_path;
        }
        if (lhs.name != rhs.name) {
            return lhs.name < rhs.name;
        }
        return lhs.id.to_string() < rhs.id.to_string();
    });
    return selected;
}

MediaFamily media_family_of(std::string_view media_type) {
    const std::string lowered = to_lower_ascii(media_type);
    if (lowered == "audio") {
        return MediaFamily::Audio;
    }
    if (lowered == "video" || lowered == "image" || lowered == "image_sequence") {
        return MediaFamily::Visual;
    }
    return MediaFamily::Unknown;
}

std::string derive_media_type(std::string_view file_path, const MediaInfo& info) {
    const auto format = media_fmt::detect_by_extension(file_path);
    if (format.is_image) {
        return "image";
    }
    if (format.is_audio) {
        return "audio";
    }
    if (format.is_video) {
        return "video";
    }
    if (info.first_audio_stream() != nullptr && info.first_video_stream() == nullptr) {
        return "audio";
    }
    if (info.first_video_stream() != nullptr) {
        return "video";
    }
    return "media";
}

bool media_type_matches(std::string_view expected, std::string_view actual) {
    if (expected.empty() || actual.empty()) {
        return true;
    }

    const std::string lhs = to_lower_ascii(expected);
    const std::string rhs = to_lower_ascii(actual);
    if (lhs == rhs) {
        return true;
    }

    return lhs == "image_sequence" && rhs == "image";
}

std::string derive_stored_codec(const MediaInfo& info) {
    std::string codec = info.format_name;
    if (const StreamInfo* video = info.first_video_stream();
        video != nullptr && !video->codec_name.empty()) {
        codec = video->codec_name;
    } else if (codec.empty()) {
        if (const StreamInfo* audio = info.first_audio_stream(); audio != nullptr) {
            codec = audio->codec_name;
        }
    }
    return codec;
}

template <typename Value>
bool apply_field_update(AssetMonitorEntry& entry,
                        Value& field,
                        const Value& value,
                        std::string_view field_name) {
    if (field == value) {
        return false;
    }
    field = value;
    mark_updated_field(entry, field_name);
    return true;
}

bool apply_probe_updates(const MediaInfo& info,
                         std::string_view source_path,
                         AssetInfo& asset,
                         AssetMonitorEntry& entry) {
    bool changed = false;

    std::string actual_media_type = derive_media_type(source_path, info);
    if (!asset.media_type.empty() && to_lower_ascii(asset.media_type) == "image_sequence") {
        actual_media_type = "image_sequence";
    }
    changed |= apply_field_update(entry, asset.media_type, actual_media_type, "media_type");

    changed |= apply_field_update(entry, asset.duration_seconds, info.duration.to_double(),
                                  "duration_seconds");

    const StreamInfo* video = info.first_video_stream();
    const StreamInfo* audio = info.first_audio_stream();

    if (video != nullptr) {
        changed |= apply_field_update(entry, asset.width, video->width, "width");
        changed |= apply_field_update(entry, asset.height, video->height, "height");
        changed |= apply_field_update(entry, asset.frame_rate, video->frame_rate.to_double(),
                                      "frame_rate");
    } else {
        changed |= apply_field_update(entry, asset.width, 0, "width");
        changed |= apply_field_update(entry, asset.height, 0, "height");
        changed |= apply_field_update(entry, asset.frame_rate, 0.0, "frame_rate");
    }

    if (audio != nullptr) {
        changed |= apply_field_update(entry, asset.sample_rate, audio->sample_rate, "sample_rate");
        changed |= apply_field_update(entry, asset.channels, audio->channels, "channels");
    } else {
        changed |= apply_field_update(entry, asset.sample_rate, 0, "sample_rate");
        changed |= apply_field_update(entry, asset.channels, 0, "channels");
    }

    const std::string codec = derive_stored_codec(info);
    changed |= apply_field_update(entry, asset.codec, codec, "codec");

    return changed;
}

void compare_source_metadata(const AssetInfo& asset,
                             const MediaInfo& info,
                             AssetMonitorResult& result,
                             AssetMonitorEntry& entry) {
    const std::string actual_media_type = derive_media_type(entry.source_path, info);
    if (!asset.media_type.empty() && !media_type_matches(asset.media_type, actual_media_type)) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::MetadataMismatch,
                    AssetMonitorPathKind::Source,
                    StatusCode::DataLoss,
                    entry.source_path,
                    "media_type",
                    asset.media_type,
                    actual_media_type,
                    "Stored media type does not match source file probe");
    }

    if (asset.duration_seconds > 0.0 && !duration_matches(asset.duration_seconds, info.duration.to_double())) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::MetadataMismatch,
                    AssetMonitorPathKind::Source,
                    StatusCode::DataLoss,
                    entry.source_path,
                    "duration_seconds",
                    format_f64(asset.duration_seconds),
                    format_f64(info.duration.to_double()),
                    "Stored duration does not match source file probe");
    }

    if (const StreamInfo* video = info.first_video_stream(); video != nullptr) {
        if (asset.width > 0 && video->width > 0 && asset.width != video->width) {
            add_finding(result,
                        entry,
                        AssetMonitorFindingKind::MetadataMismatch,
                        AssetMonitorPathKind::Source,
                        StatusCode::DataLoss,
                        entry.source_path,
                        "width",
                        format_i64(asset.width),
                        format_i64(video->width),
                        "Stored width does not match source file probe");
        }
        if (asset.height > 0 && video->height > 0 && asset.height != video->height) {
            add_finding(result,
                        entry,
                        AssetMonitorFindingKind::MetadataMismatch,
                        AssetMonitorPathKind::Source,
                        StatusCode::DataLoss,
                        entry.source_path,
                        "height",
                        format_i64(asset.height),
                        format_i64(video->height),
                        "Stored height does not match source file probe");
        }
        if (asset.frame_rate > 0.0 && !rate_matches(asset.frame_rate, video->frame_rate.to_double())) {
            add_finding(result,
                        entry,
                        AssetMonitorFindingKind::MetadataMismatch,
                        AssetMonitorPathKind::Source,
                        StatusCode::DataLoss,
                        entry.source_path,
                        "frame_rate",
                        format_f64(asset.frame_rate),
                        format_f64(video->frame_rate.to_double()),
                        "Stored frame rate does not match source file probe");
        }
    }

    if (const StreamInfo* audio = info.first_audio_stream(); audio != nullptr) {
        if (asset.sample_rate > 0 && audio->sample_rate > 0 && asset.sample_rate != audio->sample_rate) {
            add_finding(result,
                        entry,
                        AssetMonitorFindingKind::MetadataMismatch,
                        AssetMonitorPathKind::Source,
                        StatusCode::DataLoss,
                        entry.source_path,
                        "sample_rate",
                        format_i64(asset.sample_rate),
                        format_i64(audio->sample_rate),
                        "Stored sample rate does not match source file probe");
        }
        if (asset.channels > 0 && audio->channels > 0 && asset.channels != audio->channels) {
            add_finding(result,
                        entry,
                        AssetMonitorFindingKind::MetadataMismatch,
                        AssetMonitorPathKind::Source,
                        StatusCode::DataLoss,
                        entry.source_path,
                        "channels",
                        format_i64(asset.channels),
                        format_i64(audio->channels),
                        "Stored channel count does not match source file probe");
        }
    }

    const std::string actual_codec = derive_stored_codec(info);
    if (!asset.codec.empty() && !actual_codec.empty() && !equal_folded(asset.codec, actual_codec)) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::MetadataMismatch,
                    AssetMonitorPathKind::Source,
                    StatusCode::DataLoss,
                    entry.source_path,
                    "codec",
                    asset.codec,
                    actual_codec,
                    "Stored codec does not match source file probe");
    }
}

void inspect_source_asset(const AssetMonitorRequest& request,
                          AssetMonitorResult& result,
                          AssetMonitorEntry& entry,
                          const AssetInfo& original,
                          AssetInfo& updated) {
    ++result.source_paths_scanned;
    entry.source_path = path::normalize(original.source_path);

    if (entry.source_path.empty()) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::EmptyPath,
                    AssetMonitorPathKind::Source,
                    StatusCode::InvalidArgument,
                    {},
                    "source_path",
                    {},
                    {},
                    "Asset is missing source_path");
        return;
    }

    std::error_code ec;
    const fs::path file_path(path::to_native(entry.source_path));
    if (!fs::exists(file_path, ec) || !fs::is_regular_file(file_path, ec)) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::MissingPath,
                    AssetMonitorPathKind::Source,
                    StatusCode::NotFound,
                    entry.source_path,
                    "source_path",
                    entry.source_path,
                    {},
                    "Source asset file is offline or missing");
        return;
    }
    entry.source_present = true;

    const i64 actual_size = static_cast<i64>(fs::file_size(file_path, ec));
    if (ec) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::InspectionFailed,
                    AssetMonitorPathKind::Source,
                    StatusCode::IoError,
                    entry.source_path,
                    "file_size",
                    {},
                    {},
                    "Failed to query source file size");
        return;
    }

    if (request.verify_file_size && original.file_size > 0 && original.file_size != actual_size) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::FileSizeMismatch,
                    AssetMonitorPathKind::Source,
                    StatusCode::DataLoss,
                    entry.source_path,
                    "file_size",
                    format_i64(original.file_size),
                    format_i64(actual_size),
                    "Stored source file size does not match the file on disk");
    }
    if (request.apply_source_metadata_updates) {
        apply_field_update(entry, updated.file_size, actual_size, "file_size");
    }

    const bool want_checksum =
        request.verify_checksum || (request.apply_source_metadata_updates && !original.checksum.empty());
    if (want_checksum) {
        auto digest = compute_file_sha256(entry.source_path);
        if (!digest.ok()) {
            add_finding(result,
                        entry,
                        AssetMonitorFindingKind::InspectionFailed,
                        AssetMonitorPathKind::Source,
                        digest.error().code(),
                        entry.source_path,
                        "checksum",
                        original.checksum,
                        {},
                        digest.error().to_string());
        } else {
            if (request.verify_checksum && !original.checksum.empty() &&
                !equal_folded(original.checksum, digest.value())) {
                add_finding(result,
                            entry,
                            AssetMonitorFindingKind::ChecksumMismatch,
                            AssetMonitorPathKind::Source,
                            StatusCode::DataLoss,
                            entry.source_path,
                            "checksum",
                            original.checksum,
                            digest.value(),
                            "Stored checksum does not match the source file");
            }
            if (request.apply_source_metadata_updates) {
                apply_field_update(entry, updated.checksum, digest.value(), "checksum");
            }
        }
    }

    const bool want_probe = request.probe_source_media || request.apply_source_metadata_updates;
    if (!want_probe) {
        return;
    }

    auto probe = MediaProbe::probe_result(entry.source_path);
    if (!probe.ok()) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::ProbeFailed,
                    AssetMonitorPathKind::Source,
                    probe.error().code(),
                    entry.source_path,
                    "media_probe",
                    {},
                    {},
                    probe.error().to_string());
        return;
    }

    if (request.probe_source_media) {
        compare_source_metadata(original, probe.value(), result, entry);
    }
    if (request.apply_source_metadata_updates) {
        apply_probe_updates(probe.value(), entry.source_path, updated, entry);
    }
}

void inspect_proxy_asset(const AssetMonitorRequest& request,
                         AssetMonitorResult& result,
                         AssetMonitorEntry& entry,
                         const AssetInfo& asset) {
    if (asset.proxy_path.empty()) {
        return;
    }

    ++result.proxy_paths_scanned;
    entry.proxy_path = path::normalize(asset.proxy_path);

    std::error_code ec;
    const fs::path file_path(path::to_native(entry.proxy_path));
    if (!fs::exists(file_path, ec) || !fs::is_regular_file(file_path, ec)) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::MissingPath,
                    AssetMonitorPathKind::Proxy,
                    StatusCode::NotFound,
                    entry.proxy_path,
                    "proxy_path",
                    entry.proxy_path,
                    {},
                    "Proxy asset file is offline or missing");
        return;
    }
    entry.proxy_present = true;

    if (!request.probe_proxy_media) {
        return;
    }

    auto probe = MediaProbe::probe_result(entry.proxy_path);
    if (!probe.ok()) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::ProbeFailed,
                    AssetMonitorPathKind::Proxy,
                    probe.error().code(),
                    entry.proxy_path,
                    "media_probe",
                    {},
                    {},
                    probe.error().to_string());
        return;
    }

    const MediaFamily expected_family = media_family_of(asset.media_type);
    const std::string actual_media_type = derive_media_type(entry.proxy_path, probe.value());
    const MediaFamily actual_family = media_family_of(actual_media_type);
    if (expected_family != MediaFamily::Unknown &&
        actual_family != MediaFamily::Unknown &&
        expected_family != actual_family) {
        add_finding(result,
                    entry,
                    AssetMonitorFindingKind::MetadataMismatch,
                    AssetMonitorPathKind::Proxy,
                    StatusCode::DataLoss,
                    entry.proxy_path,
                    "media_type",
                    asset.media_type,
                    actual_media_type,
                    "Proxy media family does not match the registered asset");
    }
}

} // namespace

std::string_view asset_monitor_path_kind_name(AssetMonitorPathKind kind) {
    switch (kind) {
        case AssetMonitorPathKind::Source: return "source";
        case AssetMonitorPathKind::Proxy: return "proxy";
        default: return "unknown";
    }
}

std::string_view asset_monitor_finding_kind_name(AssetMonitorFindingKind kind) {
    switch (kind) {
        case AssetMonitorFindingKind::EmptyPath: return "empty_path";
        case AssetMonitorFindingKind::MissingPath: return "missing_path";
        case AssetMonitorFindingKind::InspectionFailed: return "inspection_failed";
        case AssetMonitorFindingKind::FileSizeMismatch: return "file_size_mismatch";
        case AssetMonitorFindingKind::ChecksumMismatch: return "checksum_mismatch";
        case AssetMonitorFindingKind::MetadataMismatch: return "metadata_mismatch";
        case AssetMonitorFindingKind::ProbeFailed: return "probe_failed";
        default: return "unknown";
    }
}

Result<AssetMonitorResult> AssetMonitor::run(AssetRegistry& registry,
                                             const AssetMonitorRequest& request,
                                             Signal<AssetMonitorProgress>* progress,
                                             CancelToken* cancel) {
    if (!request.include_source_paths && !request.include_proxy_paths) {
        return Status::invalid_argument(
            "Asset monitor requires source or proxy monitoring to be enabled",
            std::string(kDomain));
    }

    std::vector<AssetInfo> assets = select_assets(registry, request);
    if (!request.asset_ids.empty() && assets.size() != request.asset_ids.size()) {
        return Status::not_found("Asset monitor request referenced unknown asset ids",
                                 std::string(kDomain));
    }

    AssetMonitorResult result;
    result.entries.reserve(assets.size());

    const i32 asset_count = static_cast<i32>(assets.size());
    for (i32 index = 0; index < asset_count; ++index) {
        HOLA_TRY(check_cancelled(cancel));

        const AssetInfo& original = assets[static_cast<std::size_t>(index)];
        AssetInfo updated = original;

        AssetMonitorEntry entry;
        entry.asset_id = original.id;
        entry.asset_name = original.name;
        entry.source_path = path::normalize(original.source_path);
        entry.proxy_path = path::normalize(original.proxy_path);

        if (request.include_source_paths) {
            emit_progress(progress,
                          index + 1,
                          asset_count,
                          original,
                          AssetMonitorPathKind::Source,
                          entry.source_path,
                          "Inspecting source asset path");
            HOLA_TRY(check_cancelled(cancel));
            inspect_source_asset(request, result, entry, original, updated);
        }

        if (request.include_proxy_paths && !original.proxy_path.empty()) {
            emit_progress(progress,
                          index + 1,
                          asset_count,
                          original,
                          AssetMonitorPathKind::Proxy,
                          entry.proxy_path,
                          "Inspecting proxy asset path");
            HOLA_TRY(check_cancelled(cancel));
            inspect_proxy_asset(request, result, entry, original);
        }

        if (request.apply_source_metadata_updates && !entry.updated_fields.empty()) {
            HOLA_TRY(registry.update(original.id, updated));
            entry.registry_updated = true;
            ++result.assets_updated;
        }

        ++result.assets_scanned;
        if (entry.findings.empty()) {
            ++result.healthy_assets;
        }
        result.entries.push_back(std::move(entry));
    }

    return result;
}

} // namespace hola::media
