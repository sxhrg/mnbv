// tests/test_media_fmt_deep.cpp - deep tests for exif, thumbnail, enhanced format_detect
#include "test_framework.h"
#include "hola/media_fmt/exif.h"
#include "hola/media_fmt/thumbnail.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/img/image.h"

#include <algorithm>
#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::media_fmt;

// ============================================================
// Helper: build TIFF-structured EXIF data in memory
// ============================================================

namespace {

struct TiffBuilder {
    std::vector<u8> buf;
    bool big_endian = false;

    void push_u8(u8 v) { buf.push_back(v); }

    void push_u16(u16 v) {
        if (big_endian) {
            buf.push_back(static_cast<u8>((v >> 8) & 0xFF));
            buf.push_back(static_cast<u8>(v & 0xFF));
        } else {
            buf.push_back(static_cast<u8>(v & 0xFF));
            buf.push_back(static_cast<u8>((v >> 8) & 0xFF));
        }
    }

    void push_u32(u32 v) {
        if (big_endian) {
            buf.push_back(static_cast<u8>((v >> 24) & 0xFF));
            buf.push_back(static_cast<u8>((v >> 16) & 0xFF));
            buf.push_back(static_cast<u8>((v >> 8) & 0xFF));
            buf.push_back(static_cast<u8>(v & 0xFF));
        } else {
            buf.push_back(static_cast<u8>(v & 0xFF));
            buf.push_back(static_cast<u8>((v >> 8) & 0xFF));
            buf.push_back(static_cast<u8>((v >> 16) & 0xFF));
            buf.push_back(static_cast<u8>((v >> 24) & 0xFF));
        }
    }

    // Write an IFD entry where value fits in 4 bytes (inline)
    void push_ifd_entry_short(u16 tag, u16 value) {
        push_u16(tag);          // tag
        push_u16(3);            // type = SHORT
        push_u32(1);            // count
        push_u16(value);        // value (inline)
        push_u16(0);            // padding
    }

    void push_ifd_entry_long(u16 tag, u32 value) {
        push_u16(tag);          // tag
        push_u16(4);            // type = LONG
        push_u32(1);            // count
        push_u32(value);        // value (inline)
    }

    // Write an IFD entry pointing to an ASCII string at a given offset
    void push_ifd_entry_ascii(u16 tag, u32 count, u32 offset) {
        push_u16(tag);          // tag
        push_u16(2);            // type = ASCII
        push_u32(count);        // count (includes null)
        push_u32(offset);       // offset to string data
    }

    // Write an IFD entry pointing to a RATIONAL at a given offset
    void push_ifd_entry_rational(u16 tag, u32 offset) {
        push_u16(tag);          // tag
        push_u16(5);            // type = RATIONAL
        push_u32(1);            // count
        push_u32(offset);       // offset to rational data
    }

    size_t size() const { return buf.size(); }
};

// Build a minimal valid TIFF/EXIF block with known tags:
//   Make = "TestCam", Model = "X100", Orientation = 6,
//   ImageWidth = 4000, ImageHeight = 3000,
//   ExposureTime = 1/125 (via EXIF sub-IFD), FNumber = 2.8
std::vector<u8> build_test_exif() {
    TiffBuilder tb;
    tb.big_endian = false; // little-endian

    // --- TIFF header (8 bytes) ---
    tb.push_u8('I'); tb.push_u8('I');   // byte order
    tb.push_u16(42);                     // magic
    tb.push_u32(8);                      // IFD0 offset (right after header)

    // --- IFD0 starts at offset 8 ---
    // We'll have 6 entries in IFD0:
    //   Make(0x010F), Model(0x0110), Orientation(0x0112),
    //   ImageWidth(0x0100), ImageHeight(0x0101),
    //   ExifIFD pointer(0x8769)
    u16 ifd0_count = 6;
    tb.push_u16(ifd0_count);

    // Each IFD entry is 12 bytes. IFD0 data area starts after:
    //   header(8) + count(2) + entries(6*12=72) + next_ifd(4) = 86
    u32 ifd0_data_start = 8 + 2 + ifd0_count * 12 + 4;

    // String data layout (at ifd0_data_start):
    //   offset+0:  "TestCam\0" (8 bytes)
    //   offset+8:  "X100\0"    (5 bytes, padded to 6)
    // EXIF sub-IFD at offset ifd0_data_start + 14
    u32 make_offset = ifd0_data_start;
    u32 model_offset = ifd0_data_start + 8;
    u32 exif_ifd_offset = ifd0_data_start + 14;

    // Entry 1: Make (ASCII, 8 bytes including null)
    tb.push_ifd_entry_ascii(0x010F, 8, make_offset);
    // Entry 2: Model (ASCII, 5 bytes including null)
    tb.push_ifd_entry_ascii(0x0110, 5, model_offset);
    // Entry 3: Orientation (SHORT, value=6 = rotate 90 CW)
    tb.push_ifd_entry_short(0x0112, 6);
    // Entry 4: ImageWidth (LONG, value=4000)
    tb.push_ifd_entry_long(0x0100, 4000);
    // Entry 5: ImageHeight (LONG, value=3000)
    tb.push_ifd_entry_long(0x0101, 3000);
    // Entry 6: ExifIFD pointer (LONG, offset to EXIF sub-IFD)
    tb.push_ifd_entry_long(0x8769, exif_ifd_offset);

    // Next IFD offset = 0 (no more IFDs)
    tb.push_u32(0);

    // --- String data ---
    // "TestCam\0"
    const char* make_str = "TestCam";
    for (int i = 0; i < 8; ++i) tb.push_u8(static_cast<u8>(make_str[i]));
    // "X100\0" + 1 pad byte
    const char* model_str = "X100";
    for (int i = 0; i < 5; ++i) tb.push_u8(static_cast<u8>(model_str[i]));
    tb.push_u8(0); // pad to even

    // --- EXIF sub-IFD ---
    // 2 entries: ExposureTime(0x829A), FNumber(0x829D)
    u16 exif_entry_count = 2;
    tb.push_u16(exif_entry_count);

    // Rational data will follow after EXIF IFD entries:
    //   exif_ifd_offset + 2 + 2*12 + 4 = exif_ifd_offset + 30
    u32 rational_data_start = exif_ifd_offset + 2 + exif_entry_count * 12 + 4;
    u32 exposure_rational_offset = rational_data_start;
    u32 fnumber_rational_offset = rational_data_start + 8;

    // ExposureTime = 1/125
    tb.push_ifd_entry_rational(0x829A, exposure_rational_offset);
    // FNumber = 28/10 = 2.8
    tb.push_ifd_entry_rational(0x829D, fnumber_rational_offset);

    // Next IFD = 0
    tb.push_u32(0);

    // --- Rational data ---
    // ExposureTime: numerator=1, denominator=125
    tb.push_u32(1);
    tb.push_u32(125);
    // FNumber: numerator=28, denominator=10
    tb.push_u32(28);
    tb.push_u32(10);

    return tb.buf;
}

} // anonymous namespace

// ============================================================
// EXIF tests
// ============================================================

TEST(exif_parse_bytes_basic) {
    auto data = build_test_exif();
    auto result = parse_exif_bytes(data.data(), data.size());
    ASSERT_TRUE(result.ok());

    auto& exif = result.value();
    ASSERT_EQ(exif.camera_make(), std::string("TestCam"));
    ASSERT_EQ(exif.camera_model(), std::string("X100"));
    ASSERT_EQ(exif.orientation(), 6);
    ASSERT_EQ(exif.image_width(), 4000);
    ASSERT_EQ(exif.image_height(), 3000);

    return true;
}

TEST(exif_parse_bytes_rational_tags) {
    auto data = build_test_exif();
    auto result = parse_exif_bytes(data.data(), data.size());
    ASSERT_TRUE(result.ok());

    auto& exif = result.value();
    ASSERT_NEAR(exif.exposure_time(), 1.0 / 125.0, 0.0001);
    ASSERT_NEAR(exif.f_number(), 2.8, 0.0001);

    return true;
}

TEST(exif_parse_bytes_has_and_get) {
    auto data = build_test_exif();
    auto result = parse_exif_bytes(data.data(), data.size());
    ASSERT_TRUE(result.ok());

    auto& exif = result.value();
    ASSERT_TRUE(exif.has("Make"));
    ASSERT_TRUE(exif.has("Model"));
    ASSERT_TRUE(exif.has("Orientation"));
    ASSERT_TRUE(!exif.has("LensModel"));
    ASSERT_TRUE(!exif.has("ISOSpeedRatings"));

    ASSERT_EQ(exif.get_string("Make"), std::string("TestCam"));
    ASSERT_EQ(exif.get_string("NonExistent", "fallback"), std::string("fallback"));
    ASSERT_EQ(exif.get_int("Orientation"), 6);
    ASSERT_EQ(exif.get_int("NonExistent", -1), -1);
    ASSERT_NEAR(exif.get_double("ExposureTime"), 1.0 / 125.0, 0.0001);
    ASSERT_NEAR(exif.get_double("NonExistent", 99.0), 99.0, 0.0001);

    return true;
}

TEST(exif_parse_bytes_big_endian) {
    // Build a minimal big-endian TIFF with just Orientation=3
    TiffBuilder tb;
    tb.big_endian = true;
    tb.push_u8('M'); tb.push_u8('M');
    tb.push_u16(42);
    tb.push_u32(8); // IFD0 at offset 8

    tb.push_u16(1); // 1 entry
    // Orientation = 3 (rotate 180)
    tb.push_ifd_entry_short(0x0112, 3);
    tb.push_u32(0); // next IFD

    auto result = parse_exif_bytes(tb.buf.data(), tb.buf.size());
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().orientation(), 3);

    return true;
}

TEST(exif_parse_bytes_invalid_too_small) {
    u8 tiny[] = {0x49, 0x49, 0x2A, 0x00};
    auto result = parse_exif_bytes(tiny, 4);
    // 4 bytes is too small (need at least 8 for header)
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(exif_parse_bytes_invalid_magic) {
    u8 bad[] = {0x49, 0x49, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00};
    auto result = parse_exif_bytes(bad, sizeof(bad));
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(exif_parse_bytes_invalid_byte_order) {
    u8 bad[] = {0x58, 0x58, 0x2A, 0x00, 0x08, 0x00, 0x00, 0x00};
    auto result = parse_exif_bytes(bad, sizeof(bad));
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(exif_defaults_when_missing) {
    // Minimal valid TIFF with zero entries
    TiffBuilder tb;
    tb.big_endian = false;
    tb.push_u8('I'); tb.push_u8('I');
    tb.push_u16(42);
    tb.push_u32(8);
    tb.push_u16(0); // 0 entries
    tb.push_u32(0); // next IFD

    auto result = parse_exif_bytes(tb.buf.data(), tb.buf.size());
    ASSERT_TRUE(result.ok());

    auto& exif = result.value();
    ASSERT_EQ(exif.camera_make(), std::string(""));
    ASSERT_EQ(exif.orientation(), 1); // default
    ASSERT_EQ(exif.iso_speed(), 0);
    ASSERT_NEAR(exif.gps_latitude(), 0.0, 0.0001);
    ASSERT_NEAR(exif.gps_longitude(), 0.0, 0.0001);

    return true;
}

// ============================================================
// Thumbnail tests
// ============================================================

TEST(thumbnail_from_image_respects_max_dims) {
    // Create a 400x200 RGBA8 image
    auto src_result = img::Image::create(400, 200, PixelFormat::RGBA8);
    ASSERT_TRUE(src_result.ok());
    auto& src = src_result.value();
    src->fill(1.0f, 0.0f, 0.0f, 1.0f);

    ThumbnailParams params;
    params.max_width = 100;
    params.max_height = 100;
    params.maintain_aspect = true;

    auto result = generate_thumbnail_from_image(*src, params);
    ASSERT_TRUE(result.ok());

    auto& thumb = result.value();
    // 400x200 scaled to fit 100x100 with aspect ratio:
    // scale = min(100/400, 100/200) = min(0.25, 0.5) = 0.25
    // result: 100x50
    ASSERT_EQ(thumb->width(), 100);
    ASSERT_EQ(thumb->height(), 50);

    return true;
}

TEST(thumbnail_from_image_no_upscale) {
    // Create a 50x30 image, request 256x256 thumbnail
    auto src_result = img::Image::create(50, 30, PixelFormat::RGBA8);
    ASSERT_TRUE(src_result.ok());
    auto& src = src_result.value();

    ThumbnailParams params;
    params.max_width = 256;
    params.max_height = 256;
    params.maintain_aspect = true;

    auto result = generate_thumbnail_from_image(*src, params);
    ASSERT_TRUE(result.ok());

    auto& thumb = result.value();
    // Should not upscale: stays at 50x30
    ASSERT_EQ(thumb->width(), 50);
    ASSERT_EQ(thumb->height(), 30);

    return true;
}

TEST(thumbnail_from_image_no_aspect) {
    auto src_result = img::Image::create(400, 200, PixelFormat::RGBA8);
    ASSERT_TRUE(src_result.ok());

    ThumbnailParams params;
    params.max_width = 100;
    params.max_height = 80;
    params.maintain_aspect = false;

    auto result = generate_thumbnail_from_image(*src_result.value(), params);
    ASSERT_TRUE(result.ok());

    auto& thumb = result.value();
    ASSERT_EQ(thumb->width(), 100);
    ASSERT_EQ(thumb->height(), 80);

    return true;
}

TEST(thumbnail_apply_orientation_identity) {
    auto src_result = img::Image::create(10, 5, PixelFormat::RGBA8);
    ASSERT_TRUE(src_result.ok());
    auto& src = src_result.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f);

    auto result = apply_orientation(*src, 1);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    ASSERT_EQ(out->width(), 10);
    ASSERT_EQ(out->height(), 5);

    return true;
}

TEST(thumbnail_apply_orientation_rotate90cw) {
    // Orientation 6 = rotate 90 CW: swaps width and height
    auto src_result = img::Image::create(10, 5, PixelFormat::RGBA8);
    ASSERT_TRUE(src_result.ok());
    auto& src = src_result.value();
    src->fill(0.0f, 0.0f, 0.0f, 1.0f);

    // Set pixel (0,0) to red so we can verify rotation
    u8* px = src->row(0);
    px[0] = 255; px[1] = 0; px[2] = 0; px[3] = 255;

    auto result = apply_orientation(*src, 6);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    // 10x5 rotated 90 CW -> 5x10
    ASSERT_EQ(out->width(), 5);
    ASSERT_EQ(out->height(), 10);

    // After 90 CW rotation, src(0,0) -> dst(height-1-0, 0) = dst(4, 0)
    const u8* rotated_px = out->row(0) + 4 * 4; // x=4, bpp=4
    ASSERT_EQ(rotated_px[0], 255); // R
    ASSERT_EQ(rotated_px[1], 0);   // G
    ASSERT_EQ(rotated_px[2], 0);   // B

    return true;
}

TEST(thumbnail_apply_orientation_rotate180) {
    auto src_result = img::Image::create(4, 3, PixelFormat::RGBA8);
    ASSERT_TRUE(src_result.ok());
    auto& src = src_result.value();
    src->fill(0.0f, 0.0f, 0.0f, 1.0f);

    // Mark pixel (0,0) as green
    u8* px = src->row(0);
    px[0] = 0; px[1] = 255; px[2] = 0; px[3] = 255;

    auto result = apply_orientation(*src, 3); // rotate 180
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    ASSERT_EQ(out->width(), 4);
    ASSERT_EQ(out->height(), 3);

    // After 180 rotation, src(0,0) -> dst(3,2)
    const u8* rotated_px = out->row(2) + 3 * 4;
    ASSERT_EQ(rotated_px[0], 0);
    ASSERT_EQ(rotated_px[1], 255);
    ASSERT_EQ(rotated_px[2], 0);

    return true;
}

TEST(thumbnail_apply_orientation_invalid) {
    auto src_result = img::Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(src_result.ok());

    auto r0 = apply_orientation(*src_result.value(), 0);
    ASSERT_TRUE(!r0.ok());

    auto r9 = apply_orientation(*src_result.value(), 9);
    ASSERT_TRUE(!r9.ok());

    return true;
}

TEST(thumbnail_filmstrip_basic) {
    // Create 3 small frames
    std::vector<std::shared_ptr<img::Image>> frames;
    for (int i = 0; i < 3; ++i) {
        auto r = img::Image::create(20, 10, PixelFormat::RGBA8);
        ASSERT_TRUE(r.ok());
        f32 c = static_cast<f32>(i) / 2.0f;
        r.value()->fill(c, c, c, 1.0f);
        frames.push_back(r.value());
    }

    FilmstripParams fp;
    fp.frame_count = 8; // more than available, should clamp
    fp.frame_width = 16;
    fp.frame_height = 9;
    fp.spacing = 2;

    auto result = generate_filmstrip(frames, fp);
    ASSERT_TRUE(result.ok());

    auto& strip = result.value();
    // 3 frames used (clamped from 8): width = 3*16 + 2*2 = 52, height = 9
    ASSERT_EQ(strip->width(), 52);
    ASSERT_EQ(strip->height(), 9);

    return true;
}

TEST(thumbnail_filmstrip_empty) {
    std::vector<std::shared_ptr<img::Image>> empty;
    auto result = generate_filmstrip(empty);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ============================================================
// Enhanced format_detect tests
// ============================================================

TEST(format_detect_gif_from_bytes) {
    u8 gif87a[] = {'G', 'I', 'F', '8', '7', 'a', 0x00, 0x00};
    auto info = detect_from_bytes(gif87a, sizeof(gif87a));
    ASSERT_EQ(info.format, ContainerFormat::GIF);
    ASSERT_TRUE(info.is_image);

    u8 gif89a[] = {'G', 'I', 'F', '8', '9', 'a', 0x00, 0x00};
    info = detect_from_bytes(gif89a, sizeof(gif89a));
    ASSERT_EQ(info.format, ContainerFormat::GIF);

    return true;
}

TEST(format_detect_psd_from_bytes) {
    u8 psd[] = {'8', 'B', 'P', 'S', 0x00, 0x01};
    auto info = detect_from_bytes(psd, sizeof(psd));
    ASSERT_EQ(info.format, ContainerFormat::PSD);
    ASSERT_TRUE(info.is_image);
    return true;
}

TEST(format_detect_pdf_from_bytes) {
    u8 pdf[] = {'%', 'P', 'D', 'F', '-', '1', '.', '4'};
    auto info = detect_from_bytes(pdf, sizeof(pdf));
    ASSERT_EQ(info.format, ContainerFormat::PDF);
    ASSERT_TRUE(!info.is_image);
    ASSERT_TRUE(!info.is_video);
    ASSERT_TRUE(!info.is_audio);
    return true;
}

TEST(format_detect_heif_from_bytes) {
    // ftyp box with "heic" brand
    u8 heic[12] = {};
    // box size (big-endian u32)
    heic[0] = 0; heic[1] = 0; heic[2] = 0; heic[3] = 24;
    std::memcpy(heic + 4, "ftyp", 4);
    std::memcpy(heic + 8, "heic", 4);
    auto info = detect_from_bytes(heic, sizeof(heic));
    ASSERT_EQ(info.format, ContainerFormat::HEIF);
    ASSERT_TRUE(info.is_image);

    // Also test "mif1" brand
    std::memcpy(heic + 8, "mif1", 4);
    info = detect_from_bytes(heic, sizeof(heic));
    ASSERT_EQ(info.format, ContainerFormat::HEIF);

    return true;
}

TEST(format_detect_svg_from_bytes) {
    // SVG with XML declaration
    const char* svg_xml = "<?xml version=\"1.0\"?><svg xmlns=\"http://www.w3.org/2000/svg\"></svg>";
    auto info = detect_from_bytes(reinterpret_cast<const u8*>(svg_xml), std::strlen(svg_xml));
    ASSERT_EQ(info.format, ContainerFormat::SVG);
    ASSERT_TRUE(info.is_image);

    // SVG without XML declaration
    const char* svg_bare = "<svg width=\"100\" height=\"100\"></svg>";
    info = detect_from_bytes(reinterpret_cast<const u8*>(svg_bare), std::strlen(svg_bare));
    ASSERT_EQ(info.format, ContainerFormat::SVG);

    return true;
}

TEST(format_detect_new_extensions) {
    auto gif = detect_by_extension("anim.gif");
    ASSERT_EQ(gif.format, ContainerFormat::GIF);

    auto psd = detect_by_extension("design.psd");
    ASSERT_EQ(psd.format, ContainerFormat::PSD);

    auto svg = detect_by_extension("icon.svg");
    ASSERT_EQ(svg.format, ContainerFormat::SVG);

    auto heic = detect_by_extension("photo.heic");
    ASSERT_EQ(heic.format, ContainerFormat::HEIF);

    auto heif = detect_by_extension("photo.heif");
    ASSERT_EQ(heif.format, ContainerFormat::HEIF);

    auto pdf = detect_by_extension("doc.pdf");
    ASSERT_EQ(pdf.format, ContainerFormat::PDF);

    return true;
}

TEST(format_detect_supported_extensions_image) {
    auto exts = supported_extensions(false, false, true);
    ASSERT_TRUE(!exts.empty());

    // Should contain common image extensions
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".png") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".jpg") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".bmp") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".gif") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".psd") != exts.end());

    // Should NOT contain audio-only extensions
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".wav") == exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".mp3") == exts.end());

    return true;
}

TEST(format_detect_supported_extensions_video) {
    auto exts = supported_extensions(true, false, false);
    ASSERT_TRUE(!exts.empty());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".mp4") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".mov") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".mkv") != exts.end());
    return true;
}

TEST(format_detect_supported_extensions_audio) {
    auto exts = supported_extensions(false, true, false);
    ASSERT_TRUE(!exts.empty());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".wav") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".mp3") != exts.end());
    ASSERT_TRUE(std::find(exts.begin(), exts.end(), ".flac") != exts.end());
    return true;
}

TEST(format_detect_supported_extensions_sorted) {
    auto exts = supported_extensions(true, true, true);
    ASSERT_TRUE(std::is_sorted(exts.begin(), exts.end()));
    return true;
}

TEST(format_detect_is_media_file) {
    ASSERT_TRUE(is_media_file("video.mp4"));
    ASSERT_TRUE(is_media_file("audio.wav"));
    ASSERT_TRUE(is_media_file("image.png"));
    ASSERT_TRUE(is_media_file("photo.JPEG"));
    ASSERT_TRUE(is_media_file("anim.gif"));
    ASSERT_TRUE(is_media_file("design.psd"));

    // Non-media
    ASSERT_TRUE(!is_media_file("readme.txt"));
    ASSERT_TRUE(!is_media_file("code.cpp"));
    ASSERT_TRUE(!is_media_file("noext"));

    // Project formats are not "media" (not video/audio/image)
    ASSERT_TRUE(!is_media_file("project.edl"));

    // PDF is not video/audio/image
    ASSERT_TRUE(!is_media_file("doc.pdf"));

    return true;
}
