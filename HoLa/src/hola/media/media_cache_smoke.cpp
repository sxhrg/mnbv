#include "hola/img/image.h"
#include "hola/img/io.h"
#include "hola/media/media_cache.h"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

using namespace hola::media;

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void push_u16_le(std::vector<hola::u8>& bytes, hola::u16 value) {
    bytes.push_back(static_cast<hola::u8>(value & 0xFFu));
    bytes.push_back(static_cast<hola::u8>((value >> 8) & 0xFFu));
}

void push_u32_le(std::vector<hola::u8>& bytes, hola::u32 value) {
    bytes.push_back(static_cast<hola::u8>(value & 0xFFu));
    bytes.push_back(static_cast<hola::u8>((value >> 8) & 0xFFu));
    bytes.push_back(static_cast<hola::u8>((value >> 16) & 0xFFu));
    bytes.push_back(static_cast<hola::u8>((value >> 24) & 0xFFu));
}

void append_tiff_ifd_entry(std::vector<hola::u8>& bytes,
                           hola::u16 tag,
                           hola::u16 type,
                           hola::u32 count,
                           hola::u32 value_or_offset) {
    push_u16_le(bytes, tag);
    push_u16_le(bytes, type);
    push_u32_le(bytes, count);
    push_u32_le(bytes, value_or_offset);
}

CacheKey make_key(std::size_t seed) {
    CacheKey key;
    key.source_path_hash = seed;
    key.frame_number = static_cast<hola::i64>(seed);
    key.width = 64;
    key.height = 64;
    key.format = 1;
    return key;
}

std::shared_ptr<hola::u8[]> make_buffer(std::size_t size, hola::u8 fill) {
    auto buffer = std::shared_ptr<hola::u8[]>(new hola::u8[size]);
    std::memset(buffer.get(), fill, size);
    return buffer;
}

fs::path create_two_tone_bmp(const fs::path& root) {
    fs::create_directories(root);
    const fs::path image_path = root / "two_tone.bmp";

    auto image_result = hola::img::Image::create(256, 128, hola::PixelFormat::RGBA8);
    require(image_result.ok(), "failed to allocate smoke image");

    auto image = image_result.value();
    for (hola::i32 y = 0; y < image->height(); ++y) {
        auto* row = image->row(y);
        for (hola::i32 x = 0; x < image->width(); ++x) {
            hola::u8* pixel = row + x * 4;
            const bool left_half = x < image->width() / 2;
            pixel[0] = left_half ? 255 : 0;
            pixel[1] = left_half ? 0 : 255;
            pixel[2] = 0;
            pixel[3] = 255;
        }
    }

    auto save_result = hola::img::save_bmp(*image, image_path.string());
    require(save_result.ok(), "failed to write smoke bmp");
    return image_path;
}

fs::path create_two_tone_dng(const fs::path& root,
                             hola::i32 width,
                             hola::i32 height,
                             hola::i32 orientation) {
    require(width > 0 && height > 0, "dng fixture dimensions must be positive");
    require(orientation > 0 && orientation <= 8, "dng fixture orientation must be valid");

    fs::create_directories(root);
    const fs::path image_path = root / "two_tone.dng";

    constexpr hola::u16 kIfd0EntryCount = 11u;
    constexpr hola::u32 kIfd0Offset = 8u;
    constexpr hola::u32 kIfd0Bytes = 2u + static_cast<hola::u32>(kIfd0EntryCount) * 12u + 4u;
    constexpr hola::u32 kBitsPerSampleOffset = kIfd0Offset + kIfd0Bytes;
    const hola::u32 pixel_offset = kBitsPerSampleOffset + 6u;
    const hola::u32 pixel_bytes =
        static_cast<hola::u32>(width) * static_cast<hola::u32>(height) * 3u;

    std::vector<hola::u8> bytes;
    bytes.reserve(static_cast<std::size_t>(pixel_offset + pixel_bytes));

    bytes.push_back('I');
    bytes.push_back('I');
    push_u16_le(bytes, 42u);
    push_u32_le(bytes, kIfd0Offset);

    push_u16_le(bytes, kIfd0EntryCount);
    append_tiff_ifd_entry(bytes, 0x0100u, 4u, 1u, static_cast<hola::u32>(width));
    append_tiff_ifd_entry(bytes, 0x0101u, 4u, 1u, static_cast<hola::u32>(height));
    append_tiff_ifd_entry(bytes, 0x0102u, 3u, 3u, kBitsPerSampleOffset);
    append_tiff_ifd_entry(bytes, 0x0103u, 3u, 1u, 1u);
    append_tiff_ifd_entry(bytes, 0x0106u, 3u, 1u, 2u);
    append_tiff_ifd_entry(bytes, 0x0111u, 4u, 1u, pixel_offset);
    append_tiff_ifd_entry(bytes, 0x0112u, 3u, 1u, static_cast<hola::u32>(orientation));
    append_tiff_ifd_entry(bytes, 0x0115u, 3u, 1u, 3u);
    append_tiff_ifd_entry(bytes, 0x0116u, 4u, 1u, static_cast<hola::u32>(height));
    append_tiff_ifd_entry(bytes, 0x0117u, 4u, 1u, pixel_bytes);
    append_tiff_ifd_entry(bytes, 0x011Cu, 3u, 1u, 1u);
    push_u32_le(bytes, 0u);

    push_u16_le(bytes, 8u);
    push_u16_le(bytes, 8u);
    push_u16_le(bytes, 8u);

    for (hola::i32 y = 0; y < height; ++y) {
        for (hola::i32 x = 0; x < width; ++x) {
            const bool left_half = x < width / 2;
            bytes.push_back(left_half ? 255u : 0u);
            bytes.push_back(left_half ? 0u : 255u);
            bytes.push_back(0u);
        }
    }

    std::ofstream out(image_path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open smoke dng");
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    require(out.good(), "failed to write smoke dng");
    return image_path;
}

void require_red_green_split(const hola::u8* pixels,
                             hola::i32 width,
                             hola::i32 height,
                             hola::i32 left_x,
                             hola::i32 right_x,
                             hola::i32 sample_y,
                             const std::string& context) {
    const hola::u8* left = pixels + ((sample_y * width) + left_x) * 4;
    const hola::u8* right = pixels + ((sample_y * width) + right_x) * 4;

    require(left[0] > 200 && left[1] < 40 && left[2] < 40,
            context + ": expected red sample on the left");
    require(right[1] > 200 && right[0] < 40 && right[2] < 40,
            context + ": expected green sample on the right");
}

void assert_thumbnail_uses_source_pixels() {
    const fs::path root = fs::temp_directory_path() / "hola_media_cache_smoke_thumbnail";
    fs::remove_all(root);

    const fs::path image_path = create_two_tone_bmp(root);
    ThumbnailGenerator generator;
    hola::i32 width = 0;
    hola::i32 height = 0;
    auto thumbnail = generator.generate(image_path.string(), 0.0, ThumbnailSize::Small, width, height);

    require(thumbnail != nullptr, "thumbnail generation should succeed for bmp input");
    require(width == 96, "thumbnail width should fit the configured bound");
    require(height == 48, "thumbnail height should preserve aspect ratio");
    require_red_green_split(thumbnail.get(), width, height, width / 4, (width * 3) / 4, height / 2,
                            "single thumbnail");

    fs::remove_all(root);
}

void assert_dng_thumbnail_applies_orientation() {
    const fs::path root = fs::temp_directory_path() / "hola_media_cache_smoke_dng_thumbnail";
    fs::remove_all(root);

    const fs::path image_path = create_two_tone_dng(root, 4, 2, 6);
    ThumbnailGenerator generator;
    hola::i32 width = 0;
    hola::i32 height = 0;
    auto thumbnail = generator.generate(image_path.string(), 0.0, ThumbnailSize::Small, width, height);

    require(thumbnail != nullptr, "thumbnail generation should succeed for dng input");
    require(width == 2, "dng thumbnail width should reflect applied orientation");
    require(height == 4, "dng thumbnail height should reflect applied orientation");

    const hola::u8* top = thumbnail.get() + ((0 * width) + 0) * 4;
    const hola::u8* bottom = thumbnail.get() + (((height - 1) * width) + 0) * 4;
    require(top[0] > 200 && top[1] < 40 && top[2] < 40,
            "dng thumbnail top sample should remain red after rotation");
    require(bottom[1] > 200 && bottom[0] < 40 && bottom[2] < 40,
            "dng thumbnail bottom sample should remain green after rotation");

    fs::remove_all(root);
}

void assert_thumbnail_strip_tiles_content() {
    const fs::path root = fs::temp_directory_path() / "hola_media_cache_smoke_strip";
    fs::remove_all(root);

    const fs::path image_path = create_two_tone_bmp(root);
    ThumbnailGenerator generator;
    hola::i32 width = 0;
    hola::i32 height = 0;
    auto strip = generator.generate_strip(image_path.string(), 3, ThumbnailSize::Small, width, height);

    require(strip != nullptr, "thumbnail strip generation should succeed");
    require(width == 96 * 3, "strip width should allocate one cell per thumbnail");
    require(height == 96, "strip height should equal the thumbnail cell size");

    for (hola::i32 cell = 0; cell < 3; ++cell) {
        const hola::i32 base_x = cell * 96;
        require_red_green_split(strip.get(), width, height, base_x + 24, base_x + 72, height / 2,
                                "thumbnail strip");
    }

    fs::remove_all(root);
}

void assert_disk_cache_budget_evicts_oldest_entry() {
    const fs::path root = fs::temp_directory_path() / "hola_media_cache_smoke_budget";
    fs::remove_all(root);

    DiskCache cache((root / "disk").string(), 250);
    auto first = make_buffer(128, 0x11);
    auto second = make_buffer(128, 0x22);

    require(cache.put(make_key(1), first.get(), 128), "first disk cache write should succeed");
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    require(cache.put(make_key(2), second.get(), 128), "second disk cache write should succeed");
    require(cache.get_total_size() <= 250, "disk cache should trim itself to the configured budget");

    std::size_t first_size = 0;
    std::size_t second_size = 0;
    auto first_hit = cache.get(make_key(1), first_size);
    auto second_hit = cache.get(make_key(2), second_size);

    require(first_hit == nullptr, "oldest disk cache entry should be evicted under budget pressure");
    require(second_hit != nullptr && second_size == 128,
            "most recent disk cache entry should remain readable");

    fs::remove_all(root);
}

void assert_two_level_cache_memory_hits_report_size() {
    const fs::path root = fs::temp_directory_path() / "hola_media_cache_smoke_two_level";
    fs::remove_all(root);

    TwoLevelCache cache(4096, (root / "cache").string(), 4096);
    auto data = make_buffer(64, 0x5A);
    cache.put(make_key(3), data, 64);

    std::size_t out_size = 0;
    auto hit = cache.get(make_key(3), out_size);
    require(hit != nullptr, "two-level cache should return a just-written entry");
    require(out_size == 64, "memory cache hits should preserve the cached payload size");

    fs::remove_all(root);
}

void assert_media_cache_manager_clear_all_resets_usage() {
    const fs::path root = fs::temp_directory_path() / "hola_media_cache_smoke_manager";
    fs::remove_all(root);

    MediaCacheManager manager;
    manager.set_disk_path((root / "managed").string());
    manager.set_memory_limit(4096);
    manager.set_disk_limit(4096);

    auto data = make_buffer(96, 0x33);
    manager.thumbnail_cache().put(make_key(9), data, 96);

    const CacheStats before = manager.get_stats();
    require(before.memory_used > 0 || before.disk_used > 0,
            "manager stats should reflect cached thumbnail usage");

    manager.clear_all();
    const CacheStats after = manager.get_stats();
    require(after.memory_used == 0 && after.disk_used == 0,
            "clear_all should remove cached thumbnail storage");

    fs::remove_all(root);
}

} // namespace

int main() {
    try {
        assert_thumbnail_uses_source_pixels();
        assert_dng_thumbnail_applies_orientation();
        assert_thumbnail_strip_tiles_content();
        assert_disk_cache_budget_evicts_oldest_entry();
        assert_two_level_cache_memory_hits_report_size();
        assert_media_cache_manager_clear_all_resets_usage();
        std::cout << "media_cache_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "media_cache_smoke_failed: " << error.what() << std::endl;
        return 1;
    }
}
