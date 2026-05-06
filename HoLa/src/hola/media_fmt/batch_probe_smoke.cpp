#include "hola/media_fmt/batch_probe.h"

#include "hola/media_fmt/media_cache.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using namespace hola;
using namespace hola::media_fmt;

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void push_u16_le(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>(value & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
}

void push_u32_le(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>(value & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFFu));
}

std::vector<u8> make_bmp(i32 width, i32 height) {
    require(width > 0 && height > 0, "bmp fixture dimensions must be positive");

    const u32 row_stride = static_cast<u32>(((width * 3) + 3) & ~3);
    const u32 pixel_bytes = row_stride * static_cast<u32>(height);
    const u32 file_size = 54u + pixel_bytes;

    std::vector<u8> bytes;
    bytes.reserve(file_size);
    bytes.push_back('B');
    bytes.push_back('M');
    push_u32_le(bytes, file_size);
    push_u16_le(bytes, 0u);
    push_u16_le(bytes, 0u);
    push_u32_le(bytes, 54u);

    push_u32_le(bytes, 40u);
    push_u32_le(bytes, static_cast<u32>(width));
    push_u32_le(bytes, static_cast<u32>(height));
    push_u16_le(bytes, 1u);
    push_u16_le(bytes, 24u);
    push_u32_le(bytes, 0u);
    push_u32_le(bytes, pixel_bytes);
    push_u32_le(bytes, 2835u);
    push_u32_le(bytes, 2835u);
    push_u32_le(bytes, 0u);
    push_u32_le(bytes, 0u);

    bytes.resize(file_size, 0u);
    return bytes;
}

void write_binary_file(const fs::path& path_value, const std::vector<u8>& bytes) {
    fs::create_directories(path_value.parent_path());
    std::ofstream out(path_value, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open output file: " + path_value.string());
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    require(out.good(), "failed to write output file: " + path_value.string());
}

void assert_batch_probe_tracks_cache_hits_and_failures(const fs::path& root) {
    const fs::path first_path = root / "one.bmp";
    const fs::path missing_path = root / "missing.bmp";
    write_binary_file(first_path, make_bmp(8, 4));

    BatchProbeRequest request;
    request.paths = {
        first_path.string(),
        missing_path.string(),
        first_path.string(),
    };
    request.continue_on_error = true;

    MediaInfoCache cache;
    std::vector<BatchProbeProgress> updates;
    Signal<BatchProbeProgress> progress;
    progress.connect([&](const BatchProbeProgress& update) {
        updates.push_back(update);
    });

    auto result = BatchProbe::run(request, &cache, &progress, nullptr);
    require(result.ok(), "batch probe should continue across recoverable failures");

    const BatchProbeResult& batch = result.value();
    require(batch.requested_count == 3, "requested count mismatch");
    require(batch.processed_count == 3, "processed count mismatch");
    require(batch.success_count == 2, "success count mismatch");
    require(batch.failure_count == 1, "failure count mismatch");
    require(batch.entries.size() == 3, "entry count mismatch");

    require(batch.entries[0].ok(), "first entry should succeed");
    require(!batch.entries[0].cache_hit, "first entry should be a cache miss");
    require(batch.entries[0].metadata.container == ContainerFormat::BMP, "first entry format mismatch");
    require(batch.entries[1].status.code() == StatusCode::IoError, "missing entry should surface io error");
    require(batch.entries[2].ok(), "duplicate entry should succeed");
    require(batch.entries[2].cache_hit, "duplicate entry should hit cache");

    require(updates.size() == 3, "progress update count mismatch");
    require(updates.back().completed == 3, "progress completed mismatch");
    require(updates.back().success_count == 2, "progress success count mismatch");
    require(updates.back().failure_count == 1, "progress failure count mismatch");
    require(updates.back().cache_hit, "duplicate progress update should report cache hit");
}

void assert_batch_probe_stops_when_cancelled(const fs::path& root) {
    const fs::path first_path = root / "cancel_a.bmp";
    const fs::path second_path = root / "cancel_b.bmp";
    write_binary_file(first_path, make_bmp(2, 2));
    write_binary_file(second_path, make_bmp(4, 4));

    BatchProbeRequest request;
    request.paths = {
        first_path.string(),
        second_path.string(),
    };

    CancelToken cancel;
    Signal<BatchProbeProgress> progress;
    progress.connect([&](const BatchProbeProgress&) {
        cancel.cancel_with_reason("smoke");
    });

    auto result = BatchProbe::run(request, nullptr, &progress, &cancel);
    require(!result.ok(), "cancelled batch probe should fail");
    require(result.error().code() == StatusCode::Cancelled, "cancelled batch probe status mismatch");
}

void assert_batch_probe_fails_fast_when_requested(const fs::path& root) {
    const fs::path first_path = root / "fast.bmp";
    write_binary_file(first_path, make_bmp(3, 1));

    BatchProbeRequest request;
    request.paths = {
        first_path.string(),
        (root / "missing_fast.bmp").string(),
    };
    request.continue_on_error = false;

    auto result = BatchProbe::run(request, nullptr, nullptr, nullptr);
    require(!result.ok(), "fail-fast batch probe should return an error");
    require(result.error().code() == StatusCode::IoError, "fail-fast error code mismatch");
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "hola_media_fmt_batch_probe_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    try {
        assert_batch_probe_tracks_cache_hits_and_failures(root);
        assert_batch_probe_stops_when_cancelled(root);
        assert_batch_probe_fails_fast_when_requested(root);

        fs::remove_all(root, ec);
        std::cout << "batch_probe_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& error) {
        fs::remove_all(root, ec);
        std::cerr << "batch_probe_smoke_failed: " << error.what() << std::endl;
        return 1;
    }
}
