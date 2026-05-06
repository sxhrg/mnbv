// hola/media_fmt/format_detect.h - file format detection by magic bytes and extension
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>

namespace hola::media_fmt {

enum class ContainerFormat {
    Unknown,
    // Video containers
    MP4,        // .mp4, .m4v, .m4a
    MOV,        // .mov (QuickTime)
    MKV,        // .mkv, .mka, .mks
    AVI,        // .avi
    WebM,       // .webm
    MXF,        // .mxf (broadcast)
    MPEGTS,     // .mts, .m2ts (transport stream)
    CRM,        // .crm (Canon RAW movie)
    R3D,        // .r3d (REDCODE RAW)
    BRAW,       // .braw (Blackmagic RAW)
    ARI,        // .ari (ARRIRAW)
    // Audio containers
    WAV,        // .wav
    AAC,        // .aac (ADTS)
    FLAC,       // .flac
    MP3,        // .mp3
    OGG,        // .ogg, .oga, .opus
    AIFF,       // .aiff, .aif, .aifc
    // Image formats
    PNG,        // .png
    JPEG,       // .jpg, .jpeg
    TIFF,       // .tif, .tiff
    EXR,        // .exr (OpenEXR)
    BMP,        // .bmp
    WebP,       // .webp
    DPX,        // .dpx
    TGA,        // .tga
    GIF,        // .gif
    PSD,        // .psd (Photoshop)
    SVG,        // .svg
    HEIF,       // .heif, .heic
    CR2,        // .cr2 (Canon RAW still)
    CR3,        // .cr3 (Canon RAW still)
    NEF,        // .nef (Nikon RAW still)
    ARW,        // .arw (Sony RAW still)
    DNG,        // .dng (Digital Negative still)
    // Document
    PDF,        // .pdf
    // Project/exchange
    EDL,        // .edl
    AAF,        // .aaf
    XML,        // .xml (FCP XML)
};

struct FormatInfo {
    ContainerFormat format = ContainerFormat::Unknown;
    std::string name;           // human-readable name
    std::string mime_type;      // MIME type
    bool is_video = false;
    bool is_audio = false;
    bool is_image = false;
    bool is_sequence = false;   // image sequence capable
    bool is_project = false;    // project/exchange format
};

// Detect format by reading magic bytes from file
Result<FormatInfo> detect_format(std::string_view file_path);

// Detect format by extension only (faster, less reliable)
FormatInfo detect_by_extension(std::string_view file_path);

// Detect format from magic bytes in memory
FormatInfo detect_from_bytes(const u8* data, size_t size);

// Get format info for a known format
const FormatInfo& get_format_info(ContainerFormat fmt);

// Get list of supported file extensions for a category
std::vector<std::string> supported_extensions(bool video, bool audio, bool image);

// Check if a file extension is a known media format
bool is_media_file(std::string_view path);

} // namespace hola::media_fmt
