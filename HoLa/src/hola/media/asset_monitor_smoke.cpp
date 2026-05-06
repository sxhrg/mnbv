#include "hola/media/asset_monitor.h"

#include "hola/core/path_utils.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/sha256.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;

using namespace hola;
using namespace hola::media;

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void write_binary(const fs::path& path_value, const std::vector<u8>& bytes) {
    fs::create_directories(path_value.parent_path());
    std::ofstream out(path_value, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open output file: " + path_value.string());
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    require(out.good(), "failed to write output file: " + path_value.string());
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

void push_u64_le(std::vector<u8>& bytes, u64 value) {
    for (i32 shift = 0; shift <= 56; shift += 8) {
        bytes.push_back(static_cast<u8>((value >> shift) & 0xFFu));
    }
}

void push_str(std::vector<u8>& bytes, const char* value) {
    while (*value) {
        bytes.push_back(static_cast<u8>(*value++));
    }
}

std::vector<u8> build_wav(u32 sample_count, u8 seed) {
    const u16 channels = 2;
    const u32 sample_rate = 48000;
    const u16 bits_per_sample = 16;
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

    for (std::size_t index = 44; index < wav.size(); ++index) {
        wav[index] = static_cast<u8>((seed + index) & 0xFFu);
    }
    return wav;
}

void append_ogg_page(std::vector<u8>& bytes,
                     u8 header_type,
                     u64 granule_position,
                     u32 serial,
                     u32 sequence,
                     const std::vector<u8>& payload) {
    require(payload.size() <= 255u, "ogg smoke fixture only supports single-segment pages");

    push_str(bytes, "OggS");
    bytes.push_back(0u);
    bytes.push_back(header_type);
    push_u64_le(bytes, granule_position);
    push_u32_le(bytes, serial);
    push_u32_le(bytes, sequence);
    push_u32_le(bytes, 0u);
    bytes.push_back(1u);
    bytes.push_back(static_cast<u8>(payload.size()));
    bytes.insert(bytes.end(), payload.begin(), payload.end());
}

std::vector<u8> build_ogg_opus(u8 channels,
                               u32 original_sample_rate,
                               u16 pre_skip,
                               u64 total_samples) {
    require(channels > 0u, "ogg opus fixture channels must be positive");

    std::vector<u8> ident;
    ident.insert(ident.end(), {'O', 'p', 'u', 's', 'H', 'e', 'a', 'd'});
    ident.push_back(1u);
    ident.push_back(channels);
    push_u16_le(ident, pre_skip);
    push_u32_le(ident, original_sample_rate);
    push_u16_le(ident, 0u);
    ident.push_back(0u);

    std::vector<u8> audio_packet = {0xF8u, 0xFFu, 0xFEu};

    std::vector<u8> bytes;
    append_ogg_page(bytes, 0x02u, 0u, 1u, 0u, ident);
    append_ogg_page(bytes, 0x04u, total_samples + static_cast<u64>(pre_skip), 1u, 1u, audio_packet);
    return bytes;
}

std::string compute_sha256(const fs::path& path_value) {
    std::ifstream input(path_value, std::ios::binary);
    require(input.is_open(), "failed to open hash input: " + path_value.string());

    media_fmt::Sha256 sha;
    std::vector<char> buffer(64 * 1024);
    while (input.good()) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize read_count = input.gcount();
        if (read_count > 0) {
            sha.update(buffer.data(), static_cast<std::size_t>(read_count));
        }
    }

    require(input.eof(), "failed while hashing: " + path_value.string());
    return sha.final_hex();
}

const AssetMonitorEntry* find_entry(const AssetMonitorResult& result, const StableId& asset_id) {
    for (const auto& entry : result.entries) {
        if (entry.asset_id == asset_id) {
            return &entry;
        }
    }
    return nullptr;
}

bool contains_finding(const AssetMonitorEntry& entry,
                      AssetMonitorFindingKind kind,
                      AssetMonitorPathKind path_kind,
                      std::string_view field = {}) {
    for (const auto& finding : entry.findings) {
        if (finding.kind == kind &&
            finding.path_kind == path_kind &&
            (field.empty() || finding.field == field)) {
            return true;
        }
    }
    return false;
}

void assert_monitor_updates_registry_and_reports_offline_paths() {
    const fs::path root = fs::temp_directory_path() / "hola_asset_monitor_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    try {
        const fs::path live_source = root / "assets" / "take_a.wav";
        const fs::path missing_source = root / "assets" / "missing.wav";
        const fs::path missing_proxy = root / "proxy" / "take_a_proxy.wav";

        write_binary(live_source, build_wav(48000, 0x10));

        AssetRegistry registry;

        AssetInfo asset_a;
        asset_a.name = "TakeA";
        asset_a.source_path = path::normalize(live_source.generic_string());
        asset_a.proxy_path = path::normalize(missing_proxy.generic_string());
        asset_a.checksum = "deadbeef";
        asset_a.file_size = 1;
        asset_a.media_type = "audio";
        asset_a.duration_seconds = 1.0;
        asset_a.sample_rate = 44100;
        asset_a.channels = 1;
        asset_a.codec = "unknown";

        AssetInfo asset_b;
        asset_b.name = "MissingTake";
        asset_b.source_path = path::normalize(missing_source.generic_string());
        asset_b.media_type = "audio";

        const StableId asset_a_id = registry.register_asset(asset_a);
        const StableId asset_b_id = registry.register_asset(asset_b);

        AssetMonitorRequest request;
        request.include_source_paths = true;
        request.include_proxy_paths = true;
        request.verify_file_size = true;
        request.verify_checksum = true;
        request.probe_source_media = true;
        request.apply_source_metadata_updates = true;

        auto result = AssetMonitor::run(registry, request, nullptr, nullptr);
        if (!result.ok()) {
            throw std::runtime_error("AssetMonitor::run failed: " + result.error().to_string());
        }

        require(result.value().assets_scanned == 2, "asset scan count mismatch");
        require(result.value().healthy_assets == 0, "expected no healthy assets");
        require(result.value().source_paths_scanned == 2, "source scan count mismatch");
        require(result.value().proxy_paths_scanned == 1, "proxy scan count mismatch");
        require(result.value().missing_paths == 2, "missing path count mismatch");
        require(result.value().assets_updated == 1, "expected one registry update");

        const AssetMonitorEntry* entry_a = find_entry(result.value(), asset_a_id);
        const AssetMonitorEntry* entry_b = find_entry(result.value(), asset_b_id);
        require(entry_a != nullptr, "missing entry for asset A");
        require(entry_b != nullptr, "missing entry for asset B");

        require(entry_a->source_present, "asset A source should be online");
        require(!entry_a->proxy_present, "asset A proxy should be offline");
        require(entry_a->registry_updated, "asset A should update the registry");
        require(contains_finding(*entry_a, AssetMonitorFindingKind::MissingPath,
                                 AssetMonitorPathKind::Proxy, "proxy_path"),
                "asset A should report missing proxy");
        require(contains_finding(*entry_a, AssetMonitorFindingKind::FileSizeMismatch,
                                 AssetMonitorPathKind::Source, "file_size"),
                "asset A should report file size drift");
        require(contains_finding(*entry_a, AssetMonitorFindingKind::ChecksumMismatch,
                                 AssetMonitorPathKind::Source, "checksum"),
                "asset A should report checksum drift");
        require(contains_finding(*entry_a, AssetMonitorFindingKind::MetadataMismatch,
                                 AssetMonitorPathKind::Source, "sample_rate"),
                "asset A should report sample-rate drift");
        require(contains_finding(*entry_a, AssetMonitorFindingKind::MetadataMismatch,
                                 AssetMonitorPathKind::Source, "channels"),
                "asset A should report channel drift");

        require(!entry_b->source_present, "asset B source should be offline");
        require(!entry_b->registry_updated, "asset B should not update the registry");
        require(contains_finding(*entry_b, AssetMonitorFindingKind::MissingPath,
                                 AssetMonitorPathKind::Source, "source_path"),
                "asset B should report missing source");

        const AssetInfo* updated_a = registry.find(asset_a_id);
        require(updated_a != nullptr, "updated asset A missing from registry");
        require(updated_a->file_size == static_cast<i64>(fs::file_size(live_source)),
                "asset A file size was not refreshed");
        require(updated_a->checksum == compute_sha256(live_source),
                "asset A checksum was not refreshed");
        require(updated_a->sample_rate == 48000, "asset A sample rate was not refreshed");
        require(updated_a->channels == 2, "asset A channel count was not refreshed");
        require(updated_a->codec == "WAV", "asset A codec was not refreshed");
        require(updated_a->duration_seconds > 0.99 && updated_a->duration_seconds < 1.01,
                "asset A duration was not refreshed");

        fs::remove_all(root, ec);
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }
}

void assert_monitor_honors_cancellation() {
    const fs::path root = fs::temp_directory_path() / "hola_asset_monitor_smoke_cancel";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    try {
        const fs::path source_a = root / "assets" / "cancel_a.wav";
        const fs::path source_b = root / "assets" / "cancel_b.wav";
        write_binary(source_a, build_wav(12000, 0x31));
        write_binary(source_b, build_wav(12000, 0x32));

        AssetRegistry registry;

        AssetInfo asset_a;
        asset_a.name = "CancelA";
        asset_a.source_path = path::normalize(source_a.generic_string());
        asset_a.media_type = "audio";

        AssetInfo asset_b;
        asset_b.name = "CancelB";
        asset_b.source_path = path::normalize(source_b.generic_string());
        asset_b.media_type = "audio";

        registry.register_asset(asset_a);
        registry.register_asset(asset_b);

        AssetMonitorRequest request;
        request.include_source_paths = true;
        request.include_proxy_paths = false;
        request.probe_source_media = true;

        CancelToken cancel;
        Signal<AssetMonitorProgress> progress;
        progress.connect([&](const AssetMonitorProgress& state) {
            if (!cancel.is_cancelled() &&
                state.asset_index >= 2 &&
                state.path_kind == AssetMonitorPathKind::Source) {
                cancel.cancel_with_reason("asset_monitor_smoke_cancel");
            }
        });

        auto result = AssetMonitor::run(registry, request, &progress, &cancel);
        require(!result.ok(), "expected asset monitor cancellation");
        require(result.error().code() == StatusCode::Cancelled,
                "unexpected cancellation status");

        fs::remove_all(root, ec);
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }
}

void assert_monitor_accepts_container_codec_for_compressed_audio() {
    const fs::path root = fs::temp_directory_path() / "hola_asset_monitor_smoke_compressed_codec";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    try {
        const fs::path ogg_path = root / "assets" / "take_compressed.ogg";
        write_binary(ogg_path, build_ogg_opus(2u, 48000u, 312u, 48000u));

        auto probe = MediaProbe::probe_result(ogg_path.string());
        require(probe.ok(), "expected MediaProbe to probe OGG media");
        require(probe.value().format_name == "Ogg", "expected OGG container name");
        require(probe.value().first_audio_stream() != nullptr,
                "expected OGG fixture to expose an audio stream");
        require(probe.value().first_audio_stream()->codec_name == "opus",
                "expected OGG fixture to expose opus stream codec");

        AssetRegistry registry;
        AssetInfo asset;
        asset.name = "CompressedTake";
        asset.source_path = path::normalize(ogg_path.generic_string());
        asset.file_size = static_cast<i64>(fs::file_size(ogg_path));
        asset.media_type = "audio";
        asset.duration_seconds = probe.value().duration.to_double();
        asset.sample_rate = probe.value().first_audio_stream()->sample_rate;
        asset.channels = probe.value().first_audio_stream()->channels;
        asset.codec = probe.value().format_name;

        const StableId asset_id = registry.register_asset(asset);

        AssetMonitorRequest request;
        request.include_source_paths = true;
        request.include_proxy_paths = false;
        request.verify_file_size = true;
        request.probe_source_media = true;
        request.apply_source_metadata_updates = true;

        auto result = AssetMonitor::run(registry, request, nullptr, nullptr);
        if (!result.ok()) {
            throw std::runtime_error("AssetMonitor::run failed for compressed codec: " +
                                     result.error().to_string());
        }

        require(result.value().assets_scanned == 1, "compressed codec scan count mismatch");
        require(result.value().healthy_assets == 1, "compressed codec asset should stay healthy");
        require(result.value().mismatch_count == 0, "compressed codec asset should not drift");

        const AssetMonitorEntry* entry = find_entry(result.value(), asset_id);
        require(entry != nullptr, "missing compressed codec asset entry");
        require(entry->source_present, "compressed codec source should be online");
        require(!entry->registry_updated, "compressed codec asset should not require registry updates");
        require(!contains_finding(*entry,
                                  AssetMonitorFindingKind::MetadataMismatch,
                                  AssetMonitorPathKind::Source,
                                  "codec"),
                "compressed codec asset should not report codec mismatch");

        const AssetInfo* updated = registry.find(asset_id);
        require(updated != nullptr, "updated compressed codec asset missing from registry");
        require(updated->codec == "Ogg", "compressed codec asset should preserve container codec");

        fs::remove_all(root, ec);
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }
}

} // namespace

int main() {
    try {
        assert_monitor_updates_registry_and_reports_offline_paths();
        assert_monitor_accepts_container_codec_for_compressed_audio();
        assert_monitor_honors_cancellation();
        std::cout << "asset_monitor_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "asset_monitor_smoke_failed: " << error.what() << std::endl;
        return 1;
    }
}
