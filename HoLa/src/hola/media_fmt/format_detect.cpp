// hola/media_fmt/format_detect.cpp - file format detection implementation
#include "hola/media_fmt/format_detect.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <unordered_map>

namespace hola::media_fmt {

namespace {

// Static format info table
struct FormatEntry {
    ContainerFormat format;
    const char* name;
    const char* mime_type;
    bool is_video;
    bool is_audio;
    bool is_image;
    bool is_sequence;
    bool is_project;
};

constexpr FormatEntry k_format_table[] = {
    {ContainerFormat::Unknown, "Unknown",       "application/octet-stream", false, false, false, false, false},
    {ContainerFormat::MP4,     "MPEG-4",        "video/mp4",               true,  true,  false, false, false},
    {ContainerFormat::MOV,     "QuickTime",     "video/quicktime",         true,  true,  false, false, false},
    {ContainerFormat::MKV,     "Matroska",      "video/x-matroska",        true,  true,  false, false, false},
    {ContainerFormat::AVI,     "AVI",           "video/x-msvideo",        true,  true,  false, false, false},
    {ContainerFormat::WebM,    "WebM",          "video/webm",             true,  true,  false, false, false},
    {ContainerFormat::MXF,     "MXF",           "application/mxf",        true,  true,  false, false, false},
    {ContainerFormat::MPEGTS,  "MPEG-TS",       "video/mp2t",             true,  true,  false, false, false},
    {ContainerFormat::CRM,     "Canon CRM",     "video/x-canon-crm",      true,  false, false, false, false},
    {ContainerFormat::R3D,     "REDCODE RAW",   "video/x-redcode-r3d",    true,  false, false, false, false},
    {ContainerFormat::BRAW,    "Blackmagic RAW","video/x-blackmagic-braw", true, false, false, false, false},
    {ContainerFormat::ARI,     "ARRIRAW",       "video/x-arriraw",        true,  false, false, false, false},
    {ContainerFormat::WAV,     "WAV",           "audio/wav",              false, true,  false, false, false},
    {ContainerFormat::AAC,     "AAC",           "audio/aac",              false, true,  false, false, false},
    {ContainerFormat::FLAC,    "FLAC",          "audio/flac",             false, true,  false, false, false},
    {ContainerFormat::MP3,     "MP3",           "audio/mpeg",             false, true,  false, false, false},
    {ContainerFormat::OGG,     "Ogg",           "audio/ogg",             false, true,  false, false, false},
    {ContainerFormat::AIFF,    "AIFF",          "audio/aiff",            false, true,  false, false, false},
    {ContainerFormat::PNG,     "PNG",           "image/png",             false, false, true,  true,  false},
    {ContainerFormat::JPEG,    "JPEG",          "image/jpeg",            false, false, true,  true,  false},
    {ContainerFormat::TIFF,    "TIFF",          "image/tiff",            false, false, true,  true,  false},
    {ContainerFormat::EXR,     "OpenEXR",       "image/x-exr",           false, false, true,  true,  false},
    {ContainerFormat::BMP,     "BMP",           "image/bmp",             false, false, true,  false, false},
    {ContainerFormat::WebP,    "WebP",          "image/webp",            false, false, true,  false, false},
    {ContainerFormat::DPX,     "DPX",           "image/x-dpx",           false, false, true,  true,  false},
    {ContainerFormat::TGA,     "TGA",           "image/x-tga",           false, false, true,  true,  false},
    {ContainerFormat::GIF,     "GIF",           "image/gif",             false, false, true,  false, false},
    {ContainerFormat::PSD,     "PSD",           "image/vnd.adobe.photoshop", false, false, true, false, false},
    {ContainerFormat::SVG,     "SVG",           "image/svg+xml",         false, false, true,  false, false},
    {ContainerFormat::HEIF,    "HEIF",          "image/heif",            false, false, true,  false, false},
    {ContainerFormat::CR2,     "Canon CR2",     "image/x-canon-cr2",     false, false, true,  true,  false},
    {ContainerFormat::CR3,     "Canon CR3",     "image/x-canon-cr3",     false, false, true,  true,  false},
    {ContainerFormat::NEF,     "Nikon NEF",     "image/x-nikon-nef",     false, false, true,  true,  false},
    {ContainerFormat::ARW,     "Sony ARW",      "image/x-sony-arw",      false, false, true,  true,  false},
    {ContainerFormat::DNG,     "Adobe DNG",     "image/x-adobe-dng",     false, false, true,  true,  false},
    {ContainerFormat::PDF,     "PDF",           "application/pdf",       false, false, false, false, false},
    {ContainerFormat::EDL,     "EDL",           "text/plain",            false, false, false, false, true},
    {ContainerFormat::AAF,     "AAF",           "application/x-aaf",     false, false, false, false, true},
    {ContainerFormat::XML,     "XML",           "application/xml",       false, false, false, false, true},
};

constexpr size_t k_format_count = sizeof(k_format_table) / sizeof(k_format_table[0]);

FormatInfo make_info(const FormatEntry& e) {
    FormatInfo info;
    info.format      = e.format;
    info.name        = e.name;
    info.mime_type   = e.mime_type;
    info.is_video    = e.is_video;
    info.is_audio    = e.is_audio;
    info.is_image    = e.is_image;
    info.is_sequence = e.is_sequence;
    info.is_project  = e.is_project;
    return info;
}

const FormatEntry& find_entry(ContainerFormat fmt) {
    for (size_t i = 0; i < k_format_count; ++i) {
        if (k_format_table[i].format == fmt) return k_format_table[i];
    }
    return k_format_table[0]; // Unknown
}

bool mem_eq(const u8* data, const char* str, size_t len) {
    return std::memcmp(data, str, len) == 0;
}

std::string to_lower(std::string_view sv) {
    std::string s(sv);
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// MXF key: 06 0E 2B 34 02 05 01 01 0D 01 02 01 01 02
constexpr u8 k_mxf_key[] = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01,
                             0x0D, 0x01, 0x02, 0x01, 0x01, 0x02};

// Check if data contains a substring within the first `limit` bytes
bool contains_str(const u8* data, size_t size, const char* needle, size_t limit) {
    size_t check = std::min(size, limit);
    size_t needle_len = std::strlen(needle);
    if (check < needle_len) return false;
    for (size_t i = 0; i <= check - needle_len; ++i) {
        if (std::memcmp(data + i, needle, needle_len) == 0) return true;
    }
    return false;
}

const std::unordered_map<std::string, ContainerFormat>& extension_map() {
    static const std::unordered_map<std::string, ContainerFormat> map = {
        {".mp4", ContainerFormat::MP4},  {".m4v", ContainerFormat::MP4},  {".m4a", ContainerFormat::MP4},
        {".mov", ContainerFormat::MOV},
        {".mkv", ContainerFormat::MKV},  {".mka", ContainerFormat::MKV},  {".mks", ContainerFormat::MKV},
        {".avi", ContainerFormat::AVI},
        {".webm", ContainerFormat::WebM},
        {".mxf", ContainerFormat::MXF},
        {".mts", ContainerFormat::MPEGTS}, {".m2ts", ContainerFormat::MPEGTS},
        {".crm", ContainerFormat::CRM},
        {".r3d", ContainerFormat::R3D},
        {".braw", ContainerFormat::BRAW},
        {".ari", ContainerFormat::ARI},
        {".wav", ContainerFormat::WAV},  {".bwf", ContainerFormat::WAV},
        {".aac", ContainerFormat::AAC},
        {".flac", ContainerFormat::FLAC},
        {".mp3", ContainerFormat::MP3},
        {".ogg", ContainerFormat::OGG},  {".oga", ContainerFormat::OGG}, {".opus", ContainerFormat::OGG},
        {".aiff", ContainerFormat::AIFF}, {".aif", ContainerFormat::AIFF}, {".aifc", ContainerFormat::AIFF},
        {".png", ContainerFormat::PNG},
        {".jpg", ContainerFormat::JPEG}, {".jpeg", ContainerFormat::JPEG},
        {".tif", ContainerFormat::TIFF}, {".tiff", ContainerFormat::TIFF},
        {".exr", ContainerFormat::EXR},
        {".bmp", ContainerFormat::BMP},
        {".webp", ContainerFormat::WebP},
        {".dpx", ContainerFormat::DPX},
        {".tga", ContainerFormat::TGA},
        {".gif", ContainerFormat::GIF},
        {".psd", ContainerFormat::PSD},
        {".svg", ContainerFormat::SVG},
        {".heif", ContainerFormat::HEIF}, {".heic", ContainerFormat::HEIF},
        {".cr2", ContainerFormat::CR2},
        {".cr3", ContainerFormat::CR3},
        {".nef", ContainerFormat::NEF},
        {".arw", ContainerFormat::ARW},
        {".dng", ContainerFormat::DNG},
        {".pdf", ContainerFormat::PDF},
        {".edl", ContainerFormat::EDL},
        {".aaf", ContainerFormat::AAF},
        {".xml", ContainerFormat::XML},
    };
    return map;
}

bool should_prefer_extension_format(ContainerFormat from_bytes,
                                    ContainerFormat from_extension) {
    switch (from_extension) {
        case ContainerFormat::CRM:
        case ContainerFormat::R3D:
        case ContainerFormat::BRAW:
        case ContainerFormat::ARI:
            return from_bytes == ContainerFormat::Unknown ||
                   from_bytes == ContainerFormat::MP4 ||
                   from_bytes == ContainerFormat::MOV;
        case ContainerFormat::CR2:
            return from_bytes == ContainerFormat::Unknown ||
                   from_bytes == ContainerFormat::TIFF;
        case ContainerFormat::CR3:
            return from_bytes == ContainerFormat::Unknown ||
                   from_bytes == ContainerFormat::MP4 ||
                   from_bytes == ContainerFormat::HEIF;
        case ContainerFormat::NEF:
        case ContainerFormat::ARW:
        case ContainerFormat::DNG:
            return from_bytes == ContainerFormat::Unknown ||
                   from_bytes == ContainerFormat::TIFF;
        case ContainerFormat::WebM:
            return from_bytes == ContainerFormat::MKV;
        case ContainerFormat::AAC:
            return from_bytes == ContainerFormat::Unknown ||
                   from_bytes == ContainerFormat::MP3;
        default:
            return false;
    }
}

bool looks_like_adts(const u8* data, size_t size) {
    if (size < 7) {
        return false;
    }

    if (data[0] != 0xFFu || (data[1] & 0xF0u) != 0xF0u) {
        return false;
    }

    const u32 layer = (data[1] >> 1) & 0x3u;
    const u32 sampling_frequency_index = (data[2] >> 2) & 0xFu;
    const u32 channel_configuration =
        ((static_cast<u32>(data[2]) & 0x1u) << 2) | ((static_cast<u32>(data[3]) >> 6) & 0x3u);
    const u32 frame_length =
        ((static_cast<u32>(data[3]) & 0x3u) << 11) |
        (static_cast<u32>(data[4]) << 3) |
        ((static_cast<u32>(data[5]) >> 5) & 0x7u);
    const bool protection_absent = (data[1] & 0x1u) != 0u;
    const u32 header_size = protection_absent ? 7u : 9u;

    return layer == 0u &&
           sampling_frequency_index != 0xFu &&
           channel_configuration > 0u &&
           frame_length >= header_size;
}

} // anonymous namespace

const FormatInfo& get_format_info(ContainerFormat fmt) {
    // Use a static vector so we return stable references
    static const auto infos = [] {
        std::vector<FormatInfo> v;
        v.reserve(k_format_count);
        for (size_t i = 0; i < k_format_count; ++i) {
            v.push_back(make_info(k_format_table[i]));
        }
        return v;
    }();

    for (auto& info : infos) {
        if (info.format == fmt) return info;
    }
    return infos[0]; // Unknown
}

FormatInfo detect_from_bytes(const u8* data, size_t size) {
    if (!data || size < 2) return get_format_info(ContainerFormat::Unknown);

    // PNG: 89 50 4E 47 0D 0A 1A 0A
    if (size >= 8) {
        constexpr u8 png_sig[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
        if (std::memcmp(data, png_sig, 8) == 0)
            return get_format_info(ContainerFormat::PNG);
    }

    // JPEG: FF D8
    if (data[0] == 0xFF && data[1] == 0xD8)
        return get_format_info(ContainerFormat::JPEG);

    // BMP: "BM"
    if (size >= 2 && mem_eq(data, "BM", 2))
        return get_format_info(ContainerFormat::BMP);

    // GIF: "GIF87a" or "GIF89a"
    if (size >= 6 && (mem_eq(data, "GIF87a", 6) || mem_eq(data, "GIF89a", 6)))
        return get_format_info(ContainerFormat::GIF);

    // PSD: "8BPS"
    if (size >= 4 && mem_eq(data, "8BPS", 4))
        return get_format_info(ContainerFormat::PSD);

    // PDF: "%PDF"
    if (size >= 4 && mem_eq(data, "%PDF", 4))
        return get_format_info(ContainerFormat::PDF);

    // RIFF/FORM-based: AVI, WAV, WebP, AIFF, AIFC
    if (size >= 12) {
        if (mem_eq(data, "RIFF", 4)) {
            if (mem_eq(data + 8, "AVI ", 4)) return get_format_info(ContainerFormat::AVI);
            if (mem_eq(data + 8, "WAVE", 4)) return get_format_info(ContainerFormat::WAV);
            if (mem_eq(data + 8, "WEBP", 4)) return get_format_info(ContainerFormat::WebP);
        }
        if (mem_eq(data, "FORM", 4)) {
            if (mem_eq(data + 8, "AIFF", 4) || mem_eq(data + 8, "AIFC", 4)) {
                return get_format_info(ContainerFormat::AIFF);
            }
        }
    }

    // MP4/MOV/HEIF: bytes 4-7 = "ftyp"
    if (size >= 8 && mem_eq(data + 4, "ftyp", 4)) {
        // Distinguish MP4 vs MOV vs HEIF by brand
        if (size >= 12) {
            if (mem_eq(data + 8, "qt  ", 4))
                return get_format_info(ContainerFormat::MOV);
            if (mem_eq(data + 8, "heic", 4) || mem_eq(data + 8, "heix", 4) ||
                mem_eq(data + 8, "hevc", 4) || mem_eq(data + 8, "mif1", 4))
                return get_format_info(ContainerFormat::HEIF);
        }
        return get_format_info(ContainerFormat::MP4);
    }

    // MKV/WebM: EBML header 0x1A45DFA3
    if (size >= 4 && data[0] == 0x1A && data[1] == 0x45 && data[2] == 0xDF && data[3] == 0xA3) {
        // WebM is a subset of MKV; we'd need to parse DocType to distinguish.
        // Default to MKV; detect_format can refine via extension.
        return get_format_info(ContainerFormat::MKV);
    }

    // EXR: 76 2F 31 01
    if (size >= 4 && data[0] == 0x76 && data[1] == 0x2F && data[2] == 0x31 && data[3] == 0x01)
        return get_format_info(ContainerFormat::EXR);

    // TIFF: "II" (little-endian) or "MM" (big-endian) followed by 42
    if (size >= 4) {
        if ((mem_eq(data, "II", 2) && data[2] == 42 && data[3] == 0) ||
            (mem_eq(data, "MM", 2) && data[2] == 0 && data[3] == 42))
            return get_format_info(ContainerFormat::TIFF);
    }

    // FLAC: "fLaC"
    if (size >= 4 && mem_eq(data, "fLaC", 4))
        return get_format_info(ContainerFormat::FLAC);

    // OGG: "OggS"
    if (size >= 4 && mem_eq(data, "OggS", 4))
        return get_format_info(ContainerFormat::OGG);

    // AAC ADTS
    if (looks_like_adts(data, size))
        return get_format_info(ContainerFormat::AAC);

    // MP3: ID3 tag or frame sync
    if (size >= 3 && mem_eq(data, "ID3", 3))
        return get_format_info(ContainerFormat::MP3);
    if (size >= 2 && data[0] == 0xFF && (data[1] & 0xE0) == 0xE0)
        return get_format_info(ContainerFormat::MP3);

    // MXF
    if (size >= 14 && std::memcmp(data, k_mxf_key, 14) == 0)
        return get_format_info(ContainerFormat::MXF);

    // DPX: "SDPX" or "XPDS"
    if (size >= 4) {
        if (mem_eq(data, "SDPX", 4) || mem_eq(data, "XPDS", 4))
            return get_format_info(ContainerFormat::DPX);
    }

    // SVG: check for "<?xml" or "<svg" in first 1024 bytes
    if (size >= 4) {
        if (contains_str(data, size, "<?xml", 1024) ||
            contains_str(data, size, "<svg", 1024))
            return get_format_info(ContainerFormat::SVG);
    }

    return get_format_info(ContainerFormat::Unknown);
}

FormatInfo detect_by_extension(std::string_view file_path) {
    auto ext_sv = path::extension(file_path);
    if (ext_sv.empty()) return get_format_info(ContainerFormat::Unknown);

    std::string ext = to_lower(ext_sv);
    auto& map = extension_map();
    auto it = map.find(ext);
    if (it != map.end()) return get_format_info(it->second);

    return get_format_info(ContainerFormat::Unknown);
}

Result<FormatInfo> detect_format(std::string_view file_path) {
    std::string path_str(file_path);
    std::ifstream file(path_str, std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Cannot open file: " + path_str, "media_fmt");
    }

    // Read up to 1024 bytes for SVG detection
    std::array<u8, 1024> buf{};
    file.read(reinterpret_cast<char*>(buf.data()), buf.size());
    auto bytes_read = static_cast<size_t>(file.gcount());

    FormatInfo info = detect_from_bytes(buf.data(), bytes_read);
    const FormatInfo extension_info = detect_by_extension(file_path);

    if (should_prefer_extension_format(info.format, extension_info.format)) {
        info = extension_info;
    }

    // If magic bytes didn't identify it, fall back to extension
    if (info.format == ContainerFormat::Unknown) {
        info = extension_info;
    }

    return info;
}

std::vector<std::string> supported_extensions(bool video, bool audio, bool image) {
    std::vector<std::string> result;
    auto& map = extension_map();
    for (auto& [ext, fmt] : map) {
        auto& info = get_format_info(fmt);
        if ((video && info.is_video) ||
            (audio && info.is_audio) ||
            (image && info.is_image)) {
            result.push_back(ext);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

bool is_media_file(std::string_view path) {
    auto ext_sv = path::extension(path);
    if (ext_sv.empty()) return false;

    std::string ext = to_lower(ext_sv);
    auto& map = extension_map();
    auto it = map.find(ext);
    if (it == map.end()) return false;

    auto& info = get_format_info(it->second);
    return info.is_video || info.is_audio || info.is_image;
}

} // namespace hola::media_fmt
