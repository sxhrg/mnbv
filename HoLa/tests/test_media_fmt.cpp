// tests/test_media_fmt.cpp - tests for format_detect, metadata probers, image_sequence
#include "test_framework.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/media_fmt/metadata.h"
#include "hola/media_fmt/image_sequence.h"
#include "hola/core/path_utils.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace hola;
using namespace hola::media_fmt;
namespace fs = std::filesystem;

static std::string make_temp_dir(const std::string& name) {
    auto p = fs::temp_directory_path() / ("hola_test_mfmt_" + name);
    fs::create_directories(p);
    return p.string();
}

static void cleanup_dir(const std::string& dir) {
    std::error_code ec;
    fs::remove_all(dir, ec);
}

static void write_bytes(const std::string& path, const std::vector<u8>& data) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(data.data()),
            static_cast<std::streamsize>(data.size()));
}

// helper: push little-endian u16
static void push_u16_le(std::vector<u8>& v, u16 val) {
    v.push_back(static_cast<u8>(val & 0xFF));
    v.push_back(static_cast<u8>((val >> 8) & 0xFF));
}

// helper: push little-endian u32
static void push_u32_le(std::vector<u8>& v, u32 val) {
    v.push_back(static_cast<u8>(val & 0xFF));
    v.push_back(static_cast<u8>((val >> 8) & 0xFF));
    v.push_back(static_cast<u8>((val >> 16) & 0xFF));
    v.push_back(static_cast<u8>((val >> 24) & 0xFF));
}

// helper: push big-endian u32
static void push_u32_be(std::vector<u8>& v, u32 val) {
    v.push_back(static_cast<u8>((val >> 24) & 0xFF));
    v.push_back(static_cast<u8>((val >> 16) & 0xFF));
    v.push_back(static_cast<u8>((val >> 8) & 0xFF));
    v.push_back(static_cast<u8>(val & 0xFF));
}

// helper: push raw string bytes (no null terminator)
static void push_str(std::vector<u8>& v, const char* s) {
    while (*s) v.push_back(static_cast<u8>(*s++));
}

// ============================================================
// format_detect tests
// ============================================================

TEST(format_detect_png_from_bytes) {
    u8 png_data[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
                     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    auto info = detect_from_bytes(png_data, sizeof(png_data));
    ASSERT_EQ(info.format, ContainerFormat::PNG);
    ASSERT_TRUE(info.is_image);
    ASSERT_TRUE(!info.is_audio);
    return true;
}

TEST(format_detect_jpeg_from_bytes) {
    u8 jpeg_data[] = {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10};
    auto info = detect_from_bytes(jpeg_data, sizeof(jpeg_data));
    ASSERT_EQ(info.format, ContainerFormat::JPEG);
    ASSERT_TRUE(info.is_image);
    return true;
}

TEST(format_detect_wav_from_bytes) {
    u8 wav_data[12] = {};
    std::memcpy(wav_data, "RIFF", 4);
    std::memcpy(wav_data + 8, "WAVE", 4);
    auto info = detect_from_bytes(wav_data, sizeof(wav_data));
    ASSERT_EQ(info.format, ContainerFormat::WAV);
    ASSERT_TRUE(info.is_audio);
    ASSERT_TRUE(!info.is_video);
    return true;
}

TEST(format_detect_bmp_from_bytes) {
    u8 bmp_data[] = {'B', 'M', 0x00, 0x00};
    auto info = detect_from_bytes(bmp_data, sizeof(bmp_data));
    ASSERT_EQ(info.format, ContainerFormat::BMP);
    ASSERT_TRUE(info.is_image);
    return true;
}

TEST(format_detect_by_extension) {
    auto png = detect_by_extension("image.png");
    ASSERT_EQ(png.format, ContainerFormat::PNG);

    auto wav = detect_by_extension("audio.wav");
    ASSERT_EQ(wav.format, ContainerFormat::WAV);

    auto mp4 = detect_by_extension("video.mp4");
    ASSERT_EQ(mp4.format, ContainerFormat::MP4);

    auto exr = detect_by_extension("render.EXR");
    ASSERT_EQ(exr.format, ContainerFormat::EXR);

    auto unk = detect_by_extension("file.xyz");
    ASSERT_EQ(unk.format, ContainerFormat::Unknown);

    return true;
}

TEST(format_detect_from_file) {
    auto dir = make_temp_dir("fmt_file");
    auto file = path::join(dir, "test.png");

    // Write a minimal PNG signature
    std::vector<u8> data = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
                            0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52};
    write_bytes(file, data);

    auto result = detect_format(file);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().format, ContainerFormat::PNG);

    cleanup_dir(dir);
    return true;
}

// ============================================================
// probe_wav tests
// ============================================================

static std::vector<u8> build_wav(u16 channels, u32 sample_rate, u16 bits_per_sample, u32 num_samples) {
    u16 block_align = channels * (bits_per_sample / 8);
    u32 byte_rate = sample_rate * block_align;
    u32 data_size = num_samples * block_align;
    u32 riff_size = 4 + (8 + 16) + (8 + data_size); // "WAVE" + fmt chunk + data chunk

    std::vector<u8> wav;
    // RIFF header
    push_str(wav, "RIFF");
    push_u32_le(wav, riff_size);
    push_str(wav, "WAVE");

    // fmt chunk
    push_str(wav, "fmt ");
    push_u32_le(wav, 16);           // chunk size
    push_u16_le(wav, 1);            // PCM format
    push_u16_le(wav, channels);
    push_u32_le(wav, sample_rate);
    push_u32_le(wav, byte_rate);
    push_u16_le(wav, block_align);
    push_u16_le(wav, bits_per_sample);

    // data chunk
    push_str(wav, "data");
    push_u32_le(wav, data_size);
    // Fill with silence
    for (u32 i = 0; i < data_size; ++i) {
        wav.push_back(0);
    }

    return wav;
}

TEST(probe_wav_basic) {
    auto dir = make_temp_dir("probe_wav");
    auto file = path::join(dir, "test.wav");

    // 44100 Hz, stereo, 16-bit, 44100 samples = 1 second
    auto wav = build_wav(2, 44100, 16, 44100);
    write_bytes(file, wav);

    auto result = probe_wav(file);
    ASSERT_TRUE(result.ok());

    auto& meta = result.value();
    ASSERT_EQ(meta.container, ContainerFormat::WAV);
    ASSERT_EQ(meta.audio_stream_count(), 1);
    ASSERT_EQ(meta.video_stream_count(), 0);

    auto* audio = meta.first_audio_stream();
    ASSERT_TRUE(audio != nullptr);
    ASSERT_EQ(audio->sample_rate, 44100);
    ASSERT_EQ(audio->channels, 2);
    ASSERT_EQ(audio->bits_per_sample, 16);
    ASSERT_NEAR(audio->duration_seconds, 1.0, 0.01);

    cleanup_dir(dir);
    return true;
}

TEST(probe_wav_mono_48k) {
    auto dir = make_temp_dir("probe_wav2");
    auto file = path::join(dir, "mono.wav");

    // 48000 Hz, mono, 16-bit, 96000 samples = 2 seconds
    auto wav = build_wav(1, 48000, 16, 96000);
    write_bytes(file, wav);

    auto result = probe_wav(file);
    ASSERT_TRUE(result.ok());

    auto* audio = result.value().first_audio_stream();
    ASSERT_TRUE(audio != nullptr);
    ASSERT_EQ(audio->sample_rate, 48000);
    ASSERT_EQ(audio->channels, 1);
    ASSERT_NEAR(audio->duration_seconds, 2.0, 0.01);

    cleanup_dir(dir);
    return true;
}

TEST(probe_wav_invalid) {
    auto dir = make_temp_dir("probe_wav_bad");
    auto file = path::join(dir, "bad.wav");

    std::vector<u8> bad = {0x00, 0x01, 0x02, 0x03};
    write_bytes(file, bad);

    auto result = probe_wav(file);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::ParseError);

    cleanup_dir(dir);
    return true;
}

// ============================================================
// probe_png tests
// ============================================================

static std::vector<u8> build_png(u32 width, u32 height, u8 bit_depth, u8 color_type) {
    std::vector<u8> png;
    // PNG signature
    u8 sig[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    for (auto b : sig) png.push_back(b);

    // IHDR chunk: length(4) + "IHDR"(4) + data(13) + CRC(4)
    push_u32_be(png, 13);           // IHDR data length
    push_str(png, "IHDR");
    push_u32_be(png, width);
    push_u32_be(png, height);
    png.push_back(bit_depth);
    png.push_back(color_type);
    png.push_back(0);               // compression
    png.push_back(0);               // filter
    png.push_back(0);               // interlace
    // CRC placeholder (4 bytes)
    push_u32_be(png, 0x00000000);

    return png;
}

TEST(probe_png_basic) {
    auto dir = make_temp_dir("probe_png");
    auto file = path::join(dir, "test.png");

    auto png = build_png(1920, 1080, 8, 6); // RGBA
    write_bytes(file, png);

    auto result = probe_png(file);
    ASSERT_TRUE(result.ok());

    auto& meta = result.value();
    ASSERT_EQ(meta.container, ContainerFormat::PNG);
    ASSERT_EQ(meta.video_stream_count(), 1);

    auto* vid = meta.first_video_stream();
    ASSERT_TRUE(vid != nullptr);
    ASSERT_EQ(vid->width, 1920);
    ASSERT_EQ(vid->height, 1080);
    ASSERT_EQ(vid->bit_depth, 8);
    ASSERT_EQ(vid->pixel_format, std::string("rgba"));
    ASSERT_EQ(vid->frame_count, i64(1));

    cleanup_dir(dir);
    return true;
}

TEST(probe_png_grayscale) {
    auto dir = make_temp_dir("probe_png_gray");
    auto file = path::join(dir, "gray.png");

    auto png = build_png(640, 480, 16, 0); // grayscale 16-bit
    write_bytes(file, png);

    auto result = probe_png(file);
    ASSERT_TRUE(result.ok());

    auto* vid = result.value().first_video_stream();
    ASSERT_TRUE(vid != nullptr);
    ASSERT_EQ(vid->width, 640);
    ASSERT_EQ(vid->height, 480);
    ASSERT_EQ(vid->bit_depth, 16);
    ASSERT_EQ(vid->pixel_format, std::string("gray"));

    cleanup_dir(dir);
    return true;
}

TEST(probe_png_invalid) {
    auto dir = make_temp_dir("probe_png_bad");
    auto file = path::join(dir, "bad.png");

    std::vector<u8> bad = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
    write_bytes(file, bad);

    auto result = probe_png(file);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::ParseError);

    cleanup_dir(dir);
    return true;
}

// ============================================================
// probe_bmp tests
// ============================================================

static std::vector<u8> build_bmp(i32 width, i32 height, u16 bpp) {
    u32 row_size = ((bpp * width + 31) / 32) * 4;
    u32 pixel_data_size = row_size * static_cast<u32>(height < 0 ? -height : height);
    u32 file_size = 54 + pixel_data_size;

    std::vector<u8> bmp;
    // File header (14 bytes)
    push_str(bmp, "BM");
    push_u32_le(bmp, file_size);
    push_u16_le(bmp, 0);            // reserved1
    push_u16_le(bmp, 0);            // reserved2
    push_u32_le(bmp, 54);           // data offset

    // DIB header - BITMAPINFOHEADER (40 bytes)
    push_u32_le(bmp, 40);           // header size
    push_u32_le(bmp, static_cast<u32>(width));
    push_u32_le(bmp, static_cast<u32>(height));
    push_u16_le(bmp, 1);            // planes
    push_u16_le(bmp, bpp);
    push_u32_le(bmp, 0);            // compression (BI_RGB)
    push_u32_le(bmp, pixel_data_size);
    push_u32_le(bmp, 2835);         // h resolution (72 DPI)
    push_u32_le(bmp, 2835);         // v resolution
    push_u32_le(bmp, 0);            // colors used
    push_u32_le(bmp, 0);            // important colors

    // Pixel data (zeroed)
    for (u32 i = 0; i < pixel_data_size; ++i) {
        bmp.push_back(0);
    }

    return bmp;
}

TEST(probe_bmp_basic) {
    auto dir = make_temp_dir("probe_bmp");
    auto file = path::join(dir, "test.bmp");

    auto bmp = build_bmp(800, 600, 24);
    write_bytes(file, bmp);

    auto result = probe_bmp(file);
    ASSERT_TRUE(result.ok());

    auto& meta = result.value();
    ASSERT_EQ(meta.container, ContainerFormat::BMP);
    ASSERT_EQ(meta.video_stream_count(), 1);

    auto* vid = meta.first_video_stream();
    ASSERT_TRUE(vid != nullptr);
    ASSERT_EQ(vid->width, 800);
    ASSERT_EQ(vid->height, 600);
    ASSERT_EQ(vid->bit_depth, 24);
    ASSERT_EQ(vid->pixel_format, std::string("bgr24"));

    cleanup_dir(dir);
    return true;
}

TEST(probe_bmp_32bit) {
    auto dir = make_temp_dir("probe_bmp32");
    auto file = path::join(dir, "rgba.bmp");

    auto bmp = build_bmp(256, 128, 32);
    write_bytes(file, bmp);

    auto result = probe_bmp(file);
    ASSERT_TRUE(result.ok());

    auto* vid = result.value().first_video_stream();
    ASSERT_TRUE(vid != nullptr);
    ASSERT_EQ(vid->width, 256);
    ASSERT_EQ(vid->height, 128);
    ASSERT_EQ(vid->bit_depth, 32);
    ASSERT_EQ(vid->pixel_format, std::string("bgra32"));

    cleanup_dir(dir);
    return true;
}

TEST(probe_bmp_invalid) {
    auto dir = make_temp_dir("probe_bmp_bad");
    auto file = path::join(dir, "bad.bmp");

    std::vector<u8> bad = {0x00, 0x01};
    write_bytes(file, bad);

    auto result = probe_bmp(file);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::ParseError);

    cleanup_dir(dir);
    return true;
}

// ============================================================
// general probe tests
// ============================================================

TEST(probe_general_wav) {
    auto dir = make_temp_dir("probe_gen_wav");
    auto file = path::join(dir, "test.wav");

    auto wav = build_wav(1, 22050, 16, 22050); // 1 second mono
    write_bytes(file, wav);

    auto result = probe(file);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().container, ContainerFormat::WAV);
    ASSERT_EQ(result.value().audio_stream_count(), 1);

    cleanup_dir(dir);
    return true;
}

TEST(probe_general_png) {
    auto dir = make_temp_dir("probe_gen_png");
    auto file = path::join(dir, "test.png");

    auto png = build_png(100, 200, 8, 2); // RGB
    write_bytes(file, png);

    auto result = probe(file);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().container, ContainerFormat::PNG);

    auto* vid = result.value().first_video_stream();
    ASSERT_TRUE(vid != nullptr);
    ASSERT_EQ(vid->width, 100);
    ASSERT_EQ(vid->height, 200);
    ASSERT_EQ(vid->pixel_format, std::string("rgb"));

    cleanup_dir(dir);
    return true;
}

TEST(probe_nonexistent_file) {
    auto result = probe("/nonexistent/path/file.wav");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::IoError);
    return true;
}

// ============================================================
// image_sequence tests
// ============================================================

TEST(image_sequence_frame_path) {
    ImageSequence seq;
    seq.directory = "/renders/shot01";
    seq.prefix = "frame_";
    seq.extension = ".exr";
    seq.padding = 4;
    seq.pattern = "frame_%04d.exr";
    seq.first_frame = 1;
    seq.last_frame = 100;

    auto p1 = seq.frame_path(1);
    ASSERT_EQ(p1, std::string("/renders/shot01/frame_0001.exr"));

    auto p42 = seq.frame_path(42);
    ASSERT_EQ(p42, std::string("/renders/shot01/frame_0042.exr"));

    auto p100 = seq.frame_path(100);
    ASSERT_EQ(p100, std::string("/renders/shot01/frame_0100.exr"));

    return true;
}

TEST(image_sequence_frame_path_large_padding) {
    ImageSequence seq;
    seq.directory = "/out";
    seq.prefix = "img";
    seq.extension = ".png";
    seq.padding = 6;

    auto p = seq.frame_path(7);
    ASSERT_EQ(p, std::string("/out/img000007.png"));

    return true;
}

TEST(image_sequence_detect) {
    auto dir = make_temp_dir("seq_detect");

    // Create a sequence: render_0001.png through render_0005.png, skip 0003
    for (int i : {1, 2, 4, 5}) {
        char name[64];
        std::snprintf(name, sizeof(name), "render_%04d.png", i);
        auto file = path::join(dir, name);
        auto png = build_png(320, 240, 8, 6);
        write_bytes(file, png);
    }

    auto sample = path::join(dir, "render_0001.png");
    auto result = detect_sequence(sample);
    ASSERT_TRUE(result.ok());

    auto& seq = result.value();
    ASSERT_EQ(seq.prefix, std::string("render_"));
    ASSERT_EQ(seq.extension, std::string(".png"));
    ASSERT_EQ(seq.padding, 4);
    ASSERT_EQ(seq.first_frame, 1);
    ASSERT_EQ(seq.last_frame, 5);
    ASSERT_EQ(seq.frame_count, 4);
    ASSERT_EQ(seq.missing_frames.size(), size_t(1));
    ASSERT_EQ(seq.missing_frames[0], 3);

    cleanup_dir(dir);
    return true;
}

TEST(image_sequence_scan_directory) {
    auto dir = make_temp_dir("seq_scan");

    // Create two sequences
    for (int i = 0; i < 3; ++i) {
        char name[64];
        std::snprintf(name, sizeof(name), "bg_%02d.png", i);
        auto file = path::join(dir, name);
        auto png = build_png(100, 100, 8, 2);
        write_bytes(file, png);
    }
    for (int i = 10; i < 13; ++i) {
        char name[64];
        std::snprintf(name, sizeof(name), "fg_%02d.png", i);
        auto file = path::join(dir, name);
        auto png = build_png(100, 100, 8, 2);
        write_bytes(file, png);
    }

    auto result = scan_directory(dir);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().size(), size_t(2));

    // Sorted by prefix: bg_ comes before fg_
    ASSERT_EQ(result.value()[0].prefix, std::string("bg_"));
    ASSERT_EQ(result.value()[0].frame_count, 3);
    ASSERT_EQ(result.value()[1].prefix, std::string("fg_"));
    ASSERT_EQ(result.value()[1].frame_count, 3);

    cleanup_dir(dir);
    return true;
}

TEST(image_sequence_detect_non_image) {
    auto dir = make_temp_dir("seq_noimg");
    auto file = path::join(dir, "data_001.txt");
    write_bytes(file, {0x48, 0x65, 0x6C, 0x6C, 0x6F});

    auto result = detect_sequence(file);
    ASSERT_TRUE(!result.ok());

    cleanup_dir(dir);
    return true;
}

TEST(image_sequence_detect_no_digits) {
    auto result = detect_sequence("/some/path/nodigits.png");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::ParseError);
    return true;
}
