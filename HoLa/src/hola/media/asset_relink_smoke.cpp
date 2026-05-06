#include "hola/core/path_utils.h"
#include "hola/media/asset_relink.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/sha256.h"

#include <cmath>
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

AssetInfo build_asset_info(const std::string& name,
                           const fs::path& source_path,
                           std::string proxy_path = {}) {
    auto probe_result = MediaProbe::probe_result(source_path.string());
    require(probe_result.ok(), "MediaProbe failed for " + source_path.string());

    AssetInfo asset;
    asset.name = name;
    asset.source_path = hola::path::normalize(source_path.generic_string());
    asset.proxy_path = std::move(proxy_path);
    asset.checksum = compute_sha256(source_path);
    asset.file_size = static_cast<i64>(fs::file_size(source_path));
    asset.duration_seconds = probe_result.value().duration.to_double();
    asset.media_type = "audio";
    asset.codec = probe_result.value().format_name;

    const StreamInfo* audio = probe_result.value().first_audio_stream();
    require(audio != nullptr, "expected WAV audio stream");
    asset.sample_rate = audio->sample_rate;
    asset.channels = audio->channels;
    return asset;
}

void move_file(const fs::path& from, const fs::path& to) {
    fs::create_directories(to.parent_path());
    std::error_code ec;
    fs::rename(from, to, ec);
    require(!ec, "failed to move file from " + from.string() + " to " + to.string());
}

const AssetRelinkEntry* find_entry(const AssetRelinkResult& result,
                                   const StableId& asset_id,
                                   AssetRelinkPathKind kind) {
    for (const auto& entry : result.entries) {
        if (entry.asset_id == asset_id && entry.path_kind == kind) {
            return &entry;
        }
    }
    return nullptr;
}

bool close_f64(f64 lhs, f64 rhs) {
    return std::abs(lhs - rhs) <= 0.01;
}

void assert_asset_relink_updates_registry() {
    const fs::path root = fs::temp_directory_path() / "hola_asset_relink_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    try {
        AssetRegistry registry;

        const fs::path source_a = root / "staging" / "clip_a.wav";
        const fs::path source_b = root / "staging" / "scene_b.wav";
        const fs::path source_c = root / "sources" / "clip_c.wav";
        const fs::path source_d = root / "staging" / "missing.wav";

        write_binary(source_a, build_wav(16000, 0x11));
        write_binary(source_b, build_wav(18000, 0x22));
        write_binary(source_c, build_wav(14000, 0x33));
        write_binary(source_d, build_wav(15000, 0x44));

        AssetInfo asset_a = build_asset_info("ClipA", source_a);
        const AssetInfo expected_a = asset_a;
        asset_a.media_type = "media";
        asset_a.checksum = "deadbeef";
        asset_a.file_size = 1;
        asset_a.duration_seconds = 0.0;
        asset_a.sample_rate = 44100;
        asset_a.channels = 1;
        asset_a.codec = "unknown";
        AssetInfo asset_b = build_asset_info("ClipB", source_b);
        AssetInfo asset_c = build_asset_info(
            "ClipC",
            source_c,
            hola::path::normalize((root / "offline" / "clip_c_proxy.wav").generic_string()));
        AssetInfo asset_d = build_asset_info("ClipD", source_d);

        const StableId asset_a_id = registry.register_asset(asset_a);
        const StableId asset_b_id = registry.register_asset(asset_b);
        const StableId asset_c_id = registry.register_asset(asset_c);
        const StableId asset_d_id = registry.register_asset(asset_d);

        const fs::path moved_a = root / "search" / "day01" / "clip_a.wav";
        const fs::path moved_b = root / "search" / "recover" / "scene_b_recovered.wav";
        const fs::path alt_b = root / "search" / "recover" / "scene_b_alt.wav";
        const fs::path proxy_c = root / "search" / "proxies" / "clip_c_proxy.wav";

        move_file(source_a, moved_a);
        move_file(source_b, moved_b);
        move_file(source_d, root / "orphaned" / "missing.wav");
        write_binary(alt_b, build_wav(18000, 0x23));
        write_binary(proxy_c, build_wav(14000, 0x34));

        AssetRelinkRequest request;
        request.search_roots.push_back((root / "search").string());

        auto result = AssetRelinker::run(registry, request, nullptr, nullptr);
        if (!result.ok()) {
            throw std::runtime_error("AssetRelinker::run failed: " + result.error().to_string());
        }

        require(result.value().assets_scanned == 4, "asset scan count mismatch");
        require(result.value().offline_paths_scanned == 4, "offline path count mismatch");
        require(result.value().offline_paths_matched == 3, "matched path count mismatch");
        require(result.value().offline_paths_updated == 3, "updated path count mismatch");
        require(result.value().source_paths_updated == 2, "source update count mismatch");
        require(result.value().proxy_paths_updated == 1, "proxy update count mismatch");

        const AssetInfo* updated_a = registry.find(asset_a_id);
        const AssetInfo* updated_b = registry.find(asset_b_id);
        const AssetInfo* updated_c = registry.find(asset_c_id);
        const AssetInfo* updated_d = registry.find(asset_d_id);

        require(updated_a != nullptr, "asset A missing from registry");
        require(updated_b != nullptr, "asset B missing from registry");
        require(updated_c != nullptr, "asset C missing from registry");
        require(updated_d != nullptr, "asset D missing from registry");

        require(updated_a->source_path == hola::path::normalize(moved_a.generic_string()),
                "asset A source path was not relinked");
        require(updated_a->media_type == expected_a.media_type,
                "asset A media type was not refreshed");
        require(updated_a->checksum == expected_a.checksum,
                "asset A checksum was not refreshed");
        require(updated_a->file_size == expected_a.file_size,
                "asset A file size was not refreshed");
        require(close_f64(updated_a->duration_seconds, expected_a.duration_seconds),
                "asset A duration was not refreshed");
        require(updated_a->sample_rate == expected_a.sample_rate,
                "asset A sample rate was not refreshed");
        require(updated_a->channels == expected_a.channels,
                "asset A channel count was not refreshed");
        require(updated_a->codec == expected_a.codec,
                "asset A codec was not refreshed");
        require(updated_b->source_path == hola::path::normalize(moved_b.generic_string()),
                "asset B renamed source was not relinked");
        require(updated_c->proxy_path == hola::path::normalize(proxy_c.generic_string()),
                "asset C proxy path was not relinked");
        require(updated_d->source_path == asset_d.source_path,
                "asset D should remain unresolved");

        const AssetRelinkEntry* entry_a =
            find_entry(result.value(), asset_a_id, AssetRelinkPathKind::Source);
        const AssetRelinkEntry* entry_b =
            find_entry(result.value(), asset_b_id, AssetRelinkPathKind::Source);
        const AssetRelinkEntry* entry_c =
            find_entry(result.value(), asset_c_id, AssetRelinkPathKind::Proxy);
        const AssetRelinkEntry* entry_d =
            find_entry(result.value(), asset_d_id, AssetRelinkPathKind::Source);

        require(entry_a != nullptr && entry_a->updated, "asset A relink entry missing");
        require(entry_b != nullptr && entry_b->updated, "asset B relink entry missing");
        require(entry_c != nullptr && entry_c->updated, "asset C proxy relink entry missing");
        require(entry_d != nullptr && entry_d->resolved_path.empty(),
                "asset D should remain unresolved in the result");

        require(!entry_b->candidates.empty(), "asset B should have ranked candidates");
        require(entry_b->candidates.front().checksum_match,
                "asset B should use checksum to select the renamed file");

        fs::remove_all(root, ec);
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }
}

void assert_asset_relink_can_target_specific_assets() {
    const fs::path root = fs::temp_directory_path() / "hola_asset_relink_smoke_filter";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    try {
        AssetRegistry registry;

        const fs::path source_a = root / "staging" / "only_a.wav";
        const fs::path source_b = root / "staging" / "only_b.wav";
        write_binary(source_a, build_wav(12000, 0x51));
        write_binary(source_b, build_wav(14000, 0x61));

        AssetInfo asset_a = build_asset_info("OnlyA", source_a);
        AssetInfo asset_b = build_asset_info("OnlyB", source_b);

        const StableId asset_a_id = registry.register_asset(asset_a);
        const StableId asset_b_id = registry.register_asset(asset_b);

        const fs::path moved_a = root / "search" / "only_a.wav";
        const fs::path moved_b = root / "search" / "only_b.wav";
        move_file(source_a, moved_a);
        move_file(source_b, moved_b);

        AssetRelinkRequest request;
        request.asset_ids.push_back(asset_b_id);
        request.search_roots.push_back((root / "search").string());

        auto result = AssetRelinker::run(registry, request, nullptr, nullptr);
        if (!result.ok()) {
            throw std::runtime_error("filtered AssetRelinker::run failed: " +
                                     result.error().to_string());
        }

        require(result.value().assets_scanned == 1, "filtered asset scan count mismatch");
        require(result.value().offline_paths_scanned == 1, "filtered offline path count mismatch");
        require(result.value().offline_paths_matched == 1, "filtered matched path count mismatch");
        require(result.value().offline_paths_updated == 1, "filtered updated path count mismatch");
        require(result.value().source_paths_updated == 1, "filtered source update count mismatch");
        require(result.value().proxy_paths_updated == 0, "filtered proxy update count mismatch");
        require(find_entry(result.value(), asset_a_id, AssetRelinkPathKind::Source) == nullptr,
                "filtered result should not include asset A");
        require(find_entry(result.value(), asset_b_id, AssetRelinkPathKind::Source) != nullptr,
                "filtered result should include asset B");

        const AssetInfo* updated_a = registry.find(asset_a_id);
        const AssetInfo* updated_b = registry.find(asset_b_id);
        require(updated_a != nullptr, "filtered asset A missing from registry");
        require(updated_b != nullptr, "filtered asset B missing from registry");
        require(updated_a->source_path == asset_a.source_path,
                "filtered relink should not update asset A");
        require(updated_b->source_path == hola::path::normalize(moved_b.generic_string()),
                "filtered relink should update asset B");

        fs::remove_all(root, ec);
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }
}

} // namespace

int main() {
    try {
        assert_asset_relink_updates_registry();
        assert_asset_relink_can_target_specific_assets();
        std::cout << "asset_relink_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "asset_relink_smoke_failed: " << error.what() << std::endl;
        return 1;
    }
}
