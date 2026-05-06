#include "hola/media/proxy_transcode.h"

#include "hola/core/path_utils.h"
#include "hola/img/image.h"
#include "hola/img/io.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {

namespace fs = std::filesystem;

using namespace hola;
using namespace hola::media;

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::shared_ptr<img::Image> make_test_image(i32 width, i32 height, u8 seed) {
    auto image_result = img::Image::create(width, height, PixelFormat::RGBA8);
    require(image_result.ok(), "failed to create test image");

    auto image = image_result.value();
    for (i32 y = 0; y < height; ++y) {
        u8* row = image->row(y);
        for (i32 x = 0; x < width; ++x) {
            row[x * 4 + 0] = static_cast<u8>((seed + x) % 255);
            row[x * 4 + 1] = static_cast<u8>((seed + y) % 255);
            row[x * 4 + 2] = static_cast<u8>((seed + x + y) % 255);
            row[x * 4 + 3] = 255;
        }
    }
    return image;
}

void write_bmp(const fs::path& path_value, i32 width, i32 height, u8 seed) {
    std::error_code ec;
    fs::create_directories(path_value.parent_path(), ec);
    require(!ec, "failed to create parent directories for " + path_value.string());

    auto save_result = img::save_bmp(*make_test_image(width, height, seed), path_value.string());
    require(save_result.ok(), "failed to save bmp: " + save_result.error().to_string());
}

AssetInfo build_image_asset(const std::string& name,
                            const fs::path& path_value,
                            i32 width,
                            i32 height) {
    AssetInfo asset;
    asset.name = name;
    asset.source_path = hola::path::normalize(path_value.generic_string());
    asset.file_size = static_cast<i64>(fs::file_size(path_value));
    asset.media_type = "image";
    asset.width = width;
    asset.height = height;
    asset.codec = "bmp";
    return asset;
}

const ProxyResult* find_result(const ProxyBatchResult& batch, const StableId& asset_id) {
    for (const auto& item : batch.items) {
        if (item.asset_id == asset_id) {
            return &item;
        }
    }
    return nullptr;
}

void assert_proxy_transcode_generates_and_reuses_images() {
    const fs::path root = fs::temp_directory_path() / "hola_proxy_transcode_smoke_single";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    try {
        AssetRegistry registry;

        const fs::path source_path = root / "sources" / "scene_a.bmp";
        write_bmp(source_path, 640, 360, 17);

        AssetInfo asset = build_image_asset("SceneA", source_path, 640, 360);
        const StableId asset_id = registry.register_asset(asset);

        ProxyRequest request;
        request.asset_id = asset_id;
        request.profile.output_root = hola::path::normalize((root / "proxies").generic_string());
        request.profile.max_width = 160;
        request.profile.max_height = 90;

        auto output_path = ProxyTranscoder::make_output_path(request, &registry);
        require(output_path.ok(), "make_output_path failed: " + output_path.error().to_string());

        auto result = ProxyTranscoder::run(request, &registry);
        require(result.ok(), "proxy transcode failed: " + result.error().to_string());
        require(result.value().state == ProxyTaskState::Completed, "expected completed proxy run");
        require(result.value().destination_path == output_path.value(), "output path mismatch");
        require(result.value().output_width == 160, "proxy width mismatch");
        require(result.value().output_height == 90, "proxy height mismatch");
        require(fs::exists(fs::path(result.value().destination_path)), "proxy output was not written");

        auto proxy_image = img::load_image(result.value().destination_path);
        require(proxy_image.ok(), "failed to load proxy image");
        require(proxy_image.value()->width() == 160, "saved proxy width mismatch");
        require(proxy_image.value()->height() == 90, "saved proxy height mismatch");

        const AssetInfo* updated = registry.find(asset_id);
        require(updated != nullptr, "updated asset missing from registry");
        require(updated->proxy_path == result.value().destination_path,
                "registry proxy_path mismatch after single transcode");

        auto second_run = ProxyTranscoder::run(request, &registry);
        require(second_run.ok(), "second proxy transcode failed: " + second_run.error().to_string());
        require(second_run.value().state == ProxyTaskState::Skipped,
                "expected second run to reuse existing proxy");
        require(second_run.value().reused_existing, "existing proxy should be marked reused");

        fs::remove_all(root, ec);
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }
}

void assert_proxy_batch_transcodes_all_registry_assets() {
    const fs::path root = fs::temp_directory_path() / "hola_proxy_transcode_smoke_batch";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    try {
        AssetRegistry registry;

        const fs::path source_a = root / "sources" / "scene_a.bmp";
        const fs::path source_b = root / "sources" / "scene_b.bmp";
        write_bmp(source_a, 640, 360, 31);
        write_bmp(source_b, 320, 320, 91);

        AssetInfo asset_a = build_image_asset("SceneA", source_a, 640, 360);
        AssetInfo asset_b = build_image_asset("SceneB", source_b, 320, 320);
        const StableId asset_a_id = registry.register_asset(asset_a);
        const StableId asset_b_id = registry.register_asset(asset_b);

        ProxyRequest seed_request;
        seed_request.asset_id = asset_a_id;
        seed_request.profile.output_root = hola::path::normalize((root / "proxies").generic_string());
        seed_request.profile.max_width = 160;
        seed_request.profile.max_height = 90;

        auto seed_result = ProxyTranscoder::run(seed_request, &registry);
        require(seed_result.ok(), "seed proxy generation failed: " + seed_result.error().to_string());

        ProxyBatchRequest batch_request;
        batch_request.profile = seed_request.profile;

        auto batch = ProxyTranscoder::run_batch(batch_request, registry);
        require(batch.ok(), "proxy batch failed: " + batch.error().to_string());
        require(batch.value().items.size() == 2, "batch should include both registry assets");
        require(batch.value().completed == 1, "batch completed count mismatch");
        require(batch.value().skipped == 1, "batch skipped count mismatch");
        require(batch.value().failed == 0, "batch failed count mismatch");

        const ProxyResult* result_a = find_result(batch.value(), asset_a_id);
        const ProxyResult* result_b = find_result(batch.value(), asset_b_id);
        require(result_a != nullptr, "missing batch result for asset A");
        require(result_b != nullptr, "missing batch result for asset B");
        require(result_a->state == ProxyTaskState::Skipped, "asset A should reuse existing proxy");
        require(result_b->state == ProxyTaskState::Completed, "asset B should generate a new proxy");
        require(fs::exists(fs::path(result_b->destination_path)), "asset B proxy file missing");

        auto proxy_b = img::load_image(result_b->destination_path);
        require(proxy_b.ok(), "failed to load asset B proxy image");
        require(proxy_b.value()->width() == 90, "asset B proxy width mismatch");
        require(proxy_b.value()->height() == 90, "asset B proxy height mismatch");

        const AssetInfo* updated_b = registry.find(asset_b_id);
        require(updated_b != nullptr, "updated asset B missing from registry");
        require(updated_b->proxy_path == result_b->destination_path,
                "registry proxy_path mismatch after batch transcode");

        fs::remove_all(root, ec);
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }
}

} // namespace

int main() {
    try {
        assert_proxy_transcode_generates_and_reuses_images();
        assert_proxy_batch_transcodes_all_registry_assets();
        std::cout << "proxy_transcode_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "proxy_transcode_smoke_failed: " << error.what() << std::endl;
        return 1;
    }
}
