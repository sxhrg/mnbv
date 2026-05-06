// tests/test_media_fmt_deep2.cpp - Tests for media cache and batch probe
#include "test_framework.h"
#include "hola/media_fmt/media_cache.h"
#include "hola/media_fmt/batch_probe.h"
#include "hola/core/cancel_token.h"
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

// Helper: create a minimal valid WAV file for testing
static fs::path create_test_wav(const std::string& name) {
    fs::path tmp = fs::temp_directory_path() / "hola_media_cache_test";
    fs::create_directories(tmp);
    fs::path wav_path = tmp / name;

    std::ofstream ofs(wav_path, std::ios::binary);
    // RIFF header
    ofs.write("RIFF", 4);
    hola::u32 file_size = 36 + 8; // header + fmt chunk + data chunk header + 8 bytes data
    ofs.write(reinterpret_cast<const char*>(&file_size), 4);
    ofs.write("WAVE", 4);

    // fmt chunk
    ofs.write("fmt ", 4);
    hola::u32 fmt_size = 16;
    ofs.write(reinterpret_cast<const char*>(&fmt_size), 4);
    hola::u16 audio_format = 1; // PCM
    ofs.write(reinterpret_cast<const char*>(&audio_format), 2);
    hola::u16 channels = 2;
    ofs.write(reinterpret_cast<const char*>(&channels), 2);
    hola::u32 sample_rate = 44100;
    ofs.write(reinterpret_cast<const char*>(&sample_rate), 4);
    hola::u32 byte_rate = 44100 * 2 * 2;
    ofs.write(reinterpret_cast<const char*>(&byte_rate), 4);
    hola::u16 block_align = 4;
    ofs.write(reinterpret_cast<const char*>(&block_align), 2);
    hola::u16 bits_per_sample = 16;
    ofs.write(reinterpret_cast<const char*>(&bits_per_sample), 2);

    // data chunk
    ofs.write("data", 4);
    hola::u32 data_size = 8;
    ofs.write(reinterpret_cast<const char*>(&data_size), 4);
    // 8 bytes of silence
    char silence[8] = {};
    ofs.write(silence, 8);

    ofs.close();
    return wav_path;
}

// Helper: create a minimal valid BMP file
static fs::path create_test_bmp(const std::string& name) {
    fs::path tmp = fs::temp_directory_path() / "hola_media_cache_test";
    fs::create_directories(tmp);
    fs::path bmp_path = tmp / name;

    std::ofstream ofs(bmp_path, std::ios::binary);
    // BMP file header (14 bytes)
    ofs.write("BM", 2);
    hola::u32 fsize = 14 + 40 + 4 * 4; // header + DIB + 4 pixels (2x2 24bpp padded)
    ofs.write(reinterpret_cast<const char*>(&fsize), 4);
    hola::u16 reserved = 0;
    ofs.write(reinterpret_cast<const char*>(&reserved), 2);
    ofs.write(reinterpret_cast<const char*>(&reserved), 2);
    hola::u32 offset = 14 + 40;
    ofs.write(reinterpret_cast<const char*>(&offset), 4);

    // DIB header (BITMAPINFOHEADER, 40 bytes)
    hola::u32 dib_size = 40;
    ofs.write(reinterpret_cast<const char*>(&dib_size), 4);
    hola::i32 width = 2, height = 2;
    ofs.write(reinterpret_cast<const char*>(&width), 4);
    ofs.write(reinterpret_cast<const char*>(&height), 4);
    hola::u16 planes = 1;
    ofs.write(reinterpret_cast<const char*>(&planes), 2);
    hola::u16 bpp = 24;
    ofs.write(reinterpret_cast<const char*>(&bpp), 2);
    hola::u32 compression = 0;
    ofs.write(reinterpret_cast<const char*>(&compression), 4);
    hola::u32 img_size = 0;
    ofs.write(reinterpret_cast<const char*>(&img_size), 4);
    hola::i32 ppm = 2835;
    ofs.write(reinterpret_cast<const char*>(&ppm), 4);
    ofs.write(reinterpret_cast<const char*>(&ppm), 4);
    hola::u32 colors = 0;
    ofs.write(reinterpret_cast<const char*>(&colors), 4);
    ofs.write(reinterpret_cast<const char*>(&colors), 4);

    // Pixel data: 2x2 at 24bpp, each row padded to 4 bytes
    // Row = 2 pixels * 3 bytes = 6 bytes, padded to 8
    char row[8] = {0, 0, (char)0xFF, 0, (char)0xFF, 0, 0, 0};
    ofs.write(row, 8);
    ofs.write(row, 8);

    ofs.close();
    return bmp_path;
}

// ============================================================
// MediaInfoCache tests
// ============================================================

TEST(media_cache_probe_and_retrieve) {
    auto wav = create_test_wav("cache_test.wav");

    hola::media_fmt::MediaInfoCache cache;
    auto result = cache.cache_probe(wav.string());
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().container, hola::media_fmt::ContainerFormat::WAV);

    // Second call should be a cache hit
    auto result2 = cache.cache_probe(wav.string());
    ASSERT_TRUE(result2.ok());
    ASSERT_EQ(cache.hit_count(), 1);
    ASSERT_EQ(cache.miss_count(), 1);
    ASSERT_EQ(cache.entry_count(), 1);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(media_cache_get_cached_miss) {
    hola::media_fmt::MediaInfoCache cache;
    auto* ptr = cache.get_cached("/nonexistent/file.wav");
    ASSERT_TRUE(ptr == nullptr);
    ASSERT_EQ(cache.miss_count(), 1);
    return true;
}

TEST(media_cache_get_cached_hit) {
    auto wav = create_test_wav("cache_hit.wav");

    hola::media_fmt::MediaInfoCache cache;
    cache.cache_probe(wav.string());

    auto* ptr = cache.get_cached(wav.string());
    ASSERT_TRUE(ptr != nullptr);
    ASSERT_EQ(ptr->container, hola::media_fmt::ContainerFormat::WAV);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(media_cache_invalidate_single) {
    auto wav = create_test_wav("cache_inv.wav");

    hola::media_fmt::MediaInfoCache cache;
    cache.cache_probe(wav.string());
    ASSERT_EQ(cache.entry_count(), 1);

    cache.invalidate(wav.string());
    ASSERT_EQ(cache.entry_count(), 0);
    ASSERT_TRUE(cache.get_cached(wav.string()) == nullptr);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(media_cache_invalidate_all) {
    auto wav1 = create_test_wav("inv_all_1.wav");
    auto wav2 = create_test_wav("inv_all_2.wav");

    hola::media_fmt::MediaInfoCache cache;
    cache.cache_probe(wav1.string());
    cache.cache_probe(wav2.string());
    ASSERT_EQ(cache.entry_count(), 2);

    cache.invalidate_all();
    ASSERT_EQ(cache.entry_count(), 0);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(media_cache_save_and_load_roundtrip) {
    auto wav = create_test_wav("cache_persist.wav");

    hola::media_fmt::MediaInfoCache cache;
    cache.cache_probe(wav.string());

    fs::path cache_file = fs::temp_directory_path() / "hola_media_cache_test" / "cache.json";
    auto save_result = cache.save_cache(cache_file.string());
    ASSERT_TRUE(save_result.ok());
    ASSERT_TRUE(fs::exists(cache_file));

    // Load into a fresh cache
    hola::media_fmt::MediaInfoCache cache2;
    auto load_result = cache2.load_cache(cache_file.string());
    ASSERT_TRUE(load_result.ok());
    ASSERT_EQ(load_result.value(), 1);
    ASSERT_EQ(cache2.entry_count(), 1);

    auto* entry = cache2.get_cached(wav.string());
    ASSERT_TRUE(entry != nullptr);
    ASSERT_EQ(entry->file_path, wav.string());

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(media_cache_expire_old_entries) {
    hola::media_fmt::MediaInfoCache cache;
    cache.set_expire_days(0); // expire everything immediately

    auto wav = create_test_wav("cache_expire.wav");
    cache.cache_probe(wav.string());
    ASSERT_EQ(cache.entry_count(), 1);

    // With 0 days, all entries should be expired
    hola::i32 removed = cache.expire_old_entries();
    ASSERT_EQ(removed, 1);
    ASSERT_EQ(cache.entry_count(), 0);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(media_cache_stats_tracking) {
    hola::media_fmt::MediaInfoCache cache;
    ASSERT_EQ(cache.hit_count(), 0);
    ASSERT_EQ(cache.miss_count(), 0);

    cache.get_cached("nonexistent1");
    cache.get_cached("nonexistent2");
    ASSERT_EQ(cache.miss_count(), 2);

    cache.clear_stats();
    ASSERT_EQ(cache.hit_count(), 0);
    ASSERT_EQ(cache.miss_count(), 0);
    return true;
}

// ============================================================
// batch_probe tests
// ============================================================

TEST(batch_probe_multiple_files) {
    auto wav = create_test_wav("batch1.wav");
    auto bmp = create_test_bmp("batch1.bmp");

    std::vector<std::string> paths = {wav.string(), bmp.string()};
    auto results = hola::media_fmt::batch_probe(paths);

    ASSERT_EQ(static_cast<int>(results.size()), 2);
    ASSERT_TRUE(results[0].success);
    ASSERT_EQ(results[0].metadata.container, hola::media_fmt::ContainerFormat::WAV);
    ASSERT_TRUE(results[1].success);
    ASSERT_EQ(results[1].metadata.container, hola::media_fmt::ContainerFormat::BMP);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(batch_probe_with_invalid_file) {
    auto wav = create_test_wav("batch_ok.wav");
    std::vector<std::string> paths = {wav.string(), "/nonexistent/file.wav"};

    auto results = hola::media_fmt::batch_probe(paths);
    ASSERT_EQ(static_cast<int>(results.size()), 2);
    ASSERT_TRUE(results[0].success);
    ASSERT_TRUE(!results[1].success);
    ASSERT_TRUE(!results[1].error_message.empty());

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(batch_probe_progress_signal) {
    auto wav = create_test_wav("batch_prog.wav");
    auto bmp = create_test_bmp("batch_prog.bmp");

    std::vector<std::string> paths = {wav.string(), bmp.string()};

    hola::Signal<hola::media_fmt::ProbeProgress> progress_signal;
    int progress_count = 0;
    hola::media_fmt::ProbeProgress last_progress;

    progress_signal.connect([&](hola::media_fmt::ProbeProgress p) {
        ++progress_count;
        last_progress = p;
    });

    auto results = hola::media_fmt::batch_probe(paths, &progress_signal);
    ASSERT_EQ(progress_count, 2);
    ASSERT_EQ(last_progress.current, 2);
    ASSERT_EQ(last_progress.total, 2);
    ASSERT_NEAR(last_progress.percent, 100.0, 0.1);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(batch_probe_cancel_token) {
    auto wav1 = create_test_wav("batch_cancel1.wav");
    auto wav2 = create_test_wav("batch_cancel2.wav");
    auto wav3 = create_test_wav("batch_cancel3.wav");

    std::vector<std::string> paths = {wav1.string(), wav2.string(), wav3.string()};

    hola::CancelToken cancel;
    hola::Signal<hola::media_fmt::ProbeProgress> progress_signal;

    // Cancel after first file
    progress_signal.connect([&](hola::media_fmt::ProbeProgress p) {
        if (p.current >= 1) cancel.cancel();
    });

    auto results = hola::media_fmt::batch_probe(paths, &progress_signal, &cancel);
    // Should have stopped early (1 or 2 results depending on timing)
    ASSERT_TRUE(static_cast<int>(results.size()) < 3);

    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}

TEST(batch_probe_empty_list) {
    std::vector<std::string> paths;
    auto results = hola::media_fmt::batch_probe(paths);
    ASSERT_EQ(static_cast<int>(results.size()), 0);
    return true;
}

TEST(batch_probe_directory_nonexistent) {
    auto results = hola::media_fmt::batch_probe_directory("/nonexistent/dir/xyz");
    ASSERT_EQ(static_cast<int>(results.size()), 0);
    return true;
}

TEST(batch_probe_directory_with_files) {
    fs::path tmp = fs::temp_directory_path() / "hola_batch_dir_test";
    fs::create_directories(tmp);

    // Create test files in the directory
    {
        auto wav = create_test_wav("dir_test.wav");
        fs::copy_file(wav, tmp / "test.wav", fs::copy_options::overwrite_existing);
    }
    {
        auto bmp = create_test_bmp("dir_test.bmp");
        fs::copy_file(bmp, tmp / "test.bmp", fs::copy_options::overwrite_existing);
    }

    auto results = hola::media_fmt::batch_probe_directory(tmp.string(), false);
    // Should find at least the files we created (bmp and wav are media files)
    ASSERT_TRUE(static_cast<int>(results.size()) >= 2);

    fs::remove_all(tmp);
    fs::remove_all(fs::temp_directory_path() / "hola_media_cache_test");
    return true;
}
