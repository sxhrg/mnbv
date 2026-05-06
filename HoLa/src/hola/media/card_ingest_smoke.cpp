#include "hola/media/card_ingest.h"
#include "hola/media/ingest_session.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/format_detect.h"

#include "hola/core/file_io.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace hola;
using namespace hola::media;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_path_present(const std::vector<std::string>& values,
                          const std::string& expected,
                          const std::string& message) {
    require(std::find(values.begin(), values.end(), expected) != values.end(), message);
}

size_t count_occurrences(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) {
        return 0;
    }

    size_t count = 0;
    size_t offset = 0;
    while ((offset = haystack.find(needle, offset)) != std::string_view::npos) {
        ++count;
        offset += needle.size();
    }
    return count;
}

const CardIngestFileResult* find_file_result(const std::vector<CardIngestFileResult>& files,
                                             std::string_view relative_path) {
    const auto it = std::find_if(files.begin(), files.end(), [&](const CardIngestFileResult& file) {
        return file.relative_path == relative_path;
    });
    return it == files.end() ? nullptr : &*it;
}

const CardIngestAssetRecord* find_asset_record(const std::vector<CardIngestAssetRecord>& assets,
                                               std::string_view relative_path) {
    const auto it = std::find_if(assets.begin(), assets.end(), [&](const CardIngestAssetRecord& asset) {
        return asset.source_relative_path == relative_path;
    });
    return it == assets.end() ? nullptr : &*it;
}

const media_fmt::VolumeFileEntry* find_volume_entry(const media_fmt::VolumeInventory& volume,
                                                    std::string_view relative_path) {
    const auto it = std::find_if(volume.entries.begin(), volume.entries.end(),
                                 [&](const media_fmt::VolumeFileEntry& entry) {
                                     return entry.relative_path == relative_path;
                                 });
    return it == volume.entries.end() ? nullptr : &*it;
}

bool has_issue_code(const media_fmt::VolumeInventory& volume,
                    media_fmt::VolumeIssueCode code) {
    return std::any_of(volume.issues.begin(), volume.issues.end(),
                       [&](const media_fmt::VolumeIssue& issue) {
                           return issue.code == code;
                       });
}

void write_binary(const fs::path& path, const std::vector<u8>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open output file: " + path.string());
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    require(out.good(), "failed to write output file: " + path.string());
}

void write_text(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open output file: " + path.string());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    require(out.good(), "failed to write output file: " + path.string());
}

std::vector<u8> read_binary(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    require(input.is_open(), "failed to open input file: " + path.string());

    input.seekg(0, std::ios::end);
    const auto size = static_cast<size_t>(input.tellg());
    input.seekg(0, std::ios::beg);

    std::vector<u8> bytes(size);
    if (size > 0) {
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
        require(input.good(), "failed to read input file: " + path.string());
    }
    return bytes;
}

void push_u16_le(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>(value & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
}

void push_u16_be(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
    bytes.push_back(static_cast<u8>(value & 0xFF));
}

void push_u32_le(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>(value & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFF));
}

void push_u32_be(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
    bytes.push_back(static_cast<u8>(value & 0xFF));
}

void push_u64_be(std::vector<u8>& bytes, u64 value) {
    for (i32 shift = 56; shift >= 0; shift -= 8) {
        bytes.push_back(static_cast<u8>((value >> shift) & 0xFFu));
    }
}

void push_u64_le(std::vector<u8>& bytes, u64 value) {
    for (i32 shift = 0; shift <= 56; shift += 8) {
        bytes.push_back(static_cast<u8>((value >> shift) & 0xFFu));
    }
}

void append_tiff_ifd_entry(std::vector<u8>& bytes,
                           u16 tag,
                           u16 type,
                           u32 count,
                           u32 value_or_offset) {
    push_u16_le(bytes, tag);
    push_u16_le(bytes, type);
    push_u32_le(bytes, count);
    push_u32_le(bytes, value_or_offset);
}

void push_str(std::vector<u8>& bytes, const char* value) {
    while (*value) {
        bytes.push_back(static_cast<u8>(*value++));
    }
}

void append_aiff_chunk(std::vector<u8>& bytes,
                       const char* type,
                       const std::vector<u8>& payload) {
    push_str(bytes, type);
    push_u32_be(bytes, static_cast<u32>(payload.size()));
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    if ((payload.size() % 2u) != 0u) {
        bytes.push_back(0u);
    }
}

void push_extended80_be(std::vector<u8>& bytes, long double value) {
    require(value > 0.0L, "extended80 fixture value must be positive");

    i32 exponent = 0;
    const long double fraction = std::frexp(value, &exponent);
    const long double normalized = std::ldexp(fraction, 1);
    const long double mantissa_value = std::ldexp(normalized, 63);
    const u64 mantissa = static_cast<u64>(std::floor(mantissa_value + 0.5L));
    push_u16_be(bytes, static_cast<u16>(exponent - 1 + 16383));
    push_u64_be(bytes, mantissa);
}

void append_bmff_box(std::vector<u8>& bytes, const char* type, const std::vector<u8>& payload) {
    push_u32_be(bytes, static_cast<u32>(8u + payload.size()));
    push_str(bytes, type);
    bytes.insert(bytes.end(), payload.begin(), payload.end());
}

void append_bmff_full_box(std::vector<u8>& bytes,
                          const char* type,
                          u8 version,
                          u32 flags,
                          const std::vector<u8>& body) {
    require((flags & 0xFF000000u) == 0, "bmff full box flags must fit 24 bits");

    std::vector<u8> payload;
    payload.reserve(4u + body.size());
    payload.push_back(version);
    payload.push_back(static_cast<u8>((flags >> 16) & 0xFFu));
    payload.push_back(static_cast<u8>((flags >> 8) & 0xFFu));
    payload.push_back(static_cast<u8>(flags & 0xFFu));
    payload.insert(payload.end(), body.begin(), body.end());
    append_bmff_box(bytes, type, payload);
}

struct BmffStillDimensions {
    u32 width = 0;
    u32 height = 0;
};

std::vector<u8> build_bmff_video_only(const char* brand,
                                      const char* sample_entry_type,
                                      u16 width,
                                      u16 height,
                                      u16 bit_depth,
                                      u32 timescale,
                                      u32 duration);

std::string build_xmp_packet(std::string_view title,
                             std::string_view creator,
                             std::string_view subject,
                             std::string_view create_date) {
    std::string xml;
    xml += "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">";
    xml += "<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">";
    xml += "<rdf:Description xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\" ";
    xml += "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" ";
    xml += "xmp:CreateDate=\"" + std::string(create_date) + "\">";
    xml += "<dc:title><rdf:Alt><rdf:li xml:lang=\"x-default\">" + std::string(title) +
           "</rdf:li></rdf:Alt></dc:title>";
    xml += "<dc:creator><rdf:Seq><rdf:li>" + std::string(creator) +
           "</rdf:li></rdf:Seq></dc:creator>";
    xml += "<dc:subject><rdf:Bag><rdf:li>" + std::string(subject) +
           "</rdf:li></rdf:Bag></dc:subject>";
    xml += "</rdf:Description></rdf:RDF></x:xmpmeta>";
    return xml;
}

std::vector<u8> build_bmff_still_image(const char* brand,
                                       const std::vector<BmffStillDimensions>& properties,
                                       u16 primary_item_id,
                                       u8 primary_property_index,
                                       std::string_view xmp_xml = {},
                                       u16 xmp_item_id = 0u) {
    require(brand != nullptr && std::char_traits<char>::length(brand) == 4,
            "bmff still fixture brand must be four bytes");
    require(!properties.empty(), "bmff still fixture must include at least one image property");
    if (primary_item_id != 0) {
        require(primary_property_index > 0 &&
                    primary_property_index <= static_cast<u8>(properties.size()),
                "bmff still fixture primary property index out of range");
    }
    if (!xmp_xml.empty()) {
        require(xmp_item_id != 0, "bmff still fixture xmp item id must be non-zero");
    }

    std::vector<u8> bytes;
    push_u32_be(bytes, 20u);
    push_str(bytes, "ftyp");
    push_str(bytes, brand);
    push_u32_be(bytes, 0u);
    push_str(bytes, brand);

    std::vector<u8> ipco_payload;
    for (const auto& property : properties) {
        require(property.width > 0 && property.height > 0,
                "bmff still fixture dimensions must be positive");
        std::vector<u8> ispe_body;
        push_u32_be(ispe_body, property.width);
        push_u32_be(ispe_body, property.height);
        append_bmff_full_box(ipco_payload, "ispe", 0, 0, ispe_body);
    }

    std::vector<u8> iprp_payload;
    append_bmff_box(iprp_payload, "ipco", ipco_payload);

    if (primary_item_id != 0) {
        std::vector<u8> ipma_body;
        push_u32_be(ipma_body, 1u);
        push_u16_be(ipma_body, primary_item_id);
        ipma_body.push_back(1u);
        ipma_body.push_back(primary_property_index);
        append_bmff_full_box(iprp_payload, "ipma", 0, 0, ipma_body);
    }

    std::vector<u8> meta_children;
    if (primary_item_id != 0) {
        std::vector<u8> pitm_body;
        push_u16_be(pitm_body, primary_item_id);
        append_bmff_full_box(meta_children, "pitm", 0, 0, pitm_body);
    }
    append_bmff_box(meta_children, "iprp", iprp_payload);

    if (!xmp_xml.empty()) {
        std::vector<u8> infe_body;
        push_u16_be(infe_body, xmp_item_id);
        push_u16_be(infe_body, 0u);
        push_str(infe_body, "mime");
        push_str(infe_body, "XMP");
        infe_body.push_back(0u);
        push_str(infe_body, "application/rdf+xml");
        infe_body.push_back(0u);

        std::vector<u8> iinf_body;
        push_u16_be(iinf_body, 1u);
        append_bmff_full_box(iinf_body, "infe", 2, 0, infe_body);
        append_bmff_full_box(meta_children, "iinf", 0, 0, iinf_body);

        std::vector<u8> iloc_body;
        iloc_body.push_back(0x44u); // offset_size=4, length_size=4
        iloc_body.push_back(0x00u); // base_offset_size=0, index_size=0
        push_u16_be(iloc_body, 1u);
        push_u16_be(iloc_body, xmp_item_id);
        push_u16_be(iloc_body, 0u); // data_reference_index
        push_u16_be(iloc_body, 1u); // extent_count
        const size_t extent_offset_pos = iloc_body.size();
        push_u32_be(iloc_body, 0u);
        push_u32_be(iloc_body, static_cast<u32>(xmp_xml.size()));

        const u32 iloc_box_size = static_cast<u32>(8u + 4u + iloc_body.size());
        const u32 meta_box_size = static_cast<u32>(8u + 4u + meta_children.size() + iloc_box_size);
        const u32 mdat_payload_offset = static_cast<u32>(bytes.size()) + meta_box_size + 8u;
        iloc_body[extent_offset_pos + 0] = static_cast<u8>((mdat_payload_offset >> 24) & 0xFFu);
        iloc_body[extent_offset_pos + 1] = static_cast<u8>((mdat_payload_offset >> 16) & 0xFFu);
        iloc_body[extent_offset_pos + 2] = static_cast<u8>((mdat_payload_offset >> 8) & 0xFFu);
        iloc_body[extent_offset_pos + 3] = static_cast<u8>(mdat_payload_offset & 0xFFu);
        append_bmff_full_box(meta_children, "iloc", 0, 0, iloc_body);
    }

    std::vector<u8> meta_payload(4u, 0u);
    meta_payload.insert(meta_payload.end(), meta_children.begin(), meta_children.end());
    append_bmff_box(bytes, "meta", meta_payload);
    if (!xmp_xml.empty()) {
        std::vector<u8> xmp_payload(xmp_xml.begin(), xmp_xml.end());
        append_bmff_box(bytes, "mdat", xmp_payload);
    }
    return bytes;
}

std::vector<u8> build_bmff_still_image_with_preview_video(const char* brand,
                                                          const std::vector<BmffStillDimensions>& properties,
                                                          u16 primary_item_id,
                                                          u8 primary_property_index,
                                                          u16 preview_width,
                                                          u16 preview_height,
                                                          u32 preview_timescale,
                                                          u32 preview_duration) {
    std::vector<u8> bytes = build_bmff_still_image(brand,
                                                   properties,
                                                   primary_item_id,
                                                   primary_property_index);
    std::vector<u8> preview = build_bmff_video_only(brand,
                                                    "hvc1",
                                                    preview_width,
                                                    preview_height,
                                                    8u,
                                                    preview_timescale,
                                                    preview_duration);
    require(preview.size() > 20u, "bmff preview fixture must include a moov box");
    bytes.insert(bytes.end(), preview.begin() + 20, preview.end());
    return bytes;
}

std::vector<u8> build_bmff_audio_only(const char* brand,
                                      const char* sample_entry_type,
                                      u16 channels,
                                      u16 bits_per_sample,
                                      u32 sample_rate,
                                      u32 timescale,
                                      u32 duration) {
    require(brand != nullptr && std::char_traits<char>::length(brand) == 4,
            "bmff audio fixture brand must be four bytes");
    require(sample_entry_type != nullptr && std::char_traits<char>::length(sample_entry_type) == 4,
            "bmff audio fixture sample entry must be four bytes");
    require(channels > 0, "bmff audio fixture channels must be positive");
    require(bits_per_sample > 0, "bmff audio fixture bit depth must be positive");
    require(sample_rate > 0, "bmff audio fixture sample rate must be positive");
    require(timescale > 0, "bmff audio fixture timescale must be positive");

    std::vector<u8> bytes;
    push_u32_be(bytes, 20u);
    push_str(bytes, "ftyp");
    push_str(bytes, brand);
    push_u32_be(bytes, 0u);
    push_str(bytes, brand);

    std::vector<u8> mvhd_body;
    push_u32_be(mvhd_body, 0u);
    push_u32_be(mvhd_body, 0u);
    push_u32_be(mvhd_body, timescale);
    push_u32_be(mvhd_body, duration);

    std::vector<u8> mdhd_body;
    push_u32_be(mdhd_body, 0u);
    push_u32_be(mdhd_body, 0u);
    push_u32_be(mdhd_body, timescale);
    push_u32_be(mdhd_body, duration);
    push_u16_be(mdhd_body, 0u);
    push_u16_be(mdhd_body, 0u);

    std::vector<u8> hdlr_body;
    push_u32_be(hdlr_body, 0u);
    push_str(hdlr_body, "soun");

    std::vector<u8> sample_entry_payload(16u, 0u);
    push_u16_be(sample_entry_payload, channels);
    push_u16_be(sample_entry_payload, bits_per_sample);
    push_u16_be(sample_entry_payload, 0u);
    push_u16_be(sample_entry_payload, 0u);
    push_u32_be(sample_entry_payload, sample_rate << 16);

    std::vector<u8> stsd_body;
    push_u32_be(stsd_body, 1u);
    append_bmff_box(stsd_body, sample_entry_type, sample_entry_payload);

    std::vector<u8> stbl_payload;
    append_bmff_full_box(stbl_payload, "stsd", 0, 0, stsd_body);

    std::vector<u8> minf_payload;
    append_bmff_box(minf_payload, "stbl", stbl_payload);

    std::vector<u8> mdia_payload;
    append_bmff_full_box(mdia_payload, "mdhd", 0, 0, mdhd_body);
    append_bmff_full_box(mdia_payload, "hdlr", 0, 0, hdlr_body);
    append_bmff_box(mdia_payload, "minf", minf_payload);

    std::vector<u8> trak_payload;
    append_bmff_box(trak_payload, "mdia", mdia_payload);

    std::vector<u8> moov_payload;
    append_bmff_full_box(moov_payload, "mvhd", 0, 0, mvhd_body);
    append_bmff_box(moov_payload, "trak", trak_payload);
    append_bmff_box(bytes, "moov", moov_payload);
    return bytes;
}

std::vector<u8> build_bmff_video_only(const char* brand,
                                      const char* sample_entry_type,
                                      u16 width,
                                      u16 height,
                                      u16 bit_depth,
                                      u32 timescale,
                                      u32 duration) {
    require(brand != nullptr && std::char_traits<char>::length(brand) == 4,
            "bmff video fixture brand must be four bytes");
    require(sample_entry_type != nullptr && std::char_traits<char>::length(sample_entry_type) == 4,
            "bmff video fixture sample entry must be four bytes");
    require(width > 0, "bmff video fixture width must be positive");
    require(height > 0, "bmff video fixture height must be positive");
    require(bit_depth > 0, "bmff video fixture bit depth must be positive");
    require(timescale > 0, "bmff video fixture timescale must be positive");

    std::vector<u8> bytes;
    push_u32_be(bytes, 20u);
    push_str(bytes, "ftyp");
    push_str(bytes, brand);
    push_u32_be(bytes, 0u);
    push_str(bytes, brand);

    std::vector<u8> mvhd_body;
    push_u32_be(mvhd_body, 0u);
    push_u32_be(mvhd_body, 0u);
    push_u32_be(mvhd_body, timescale);
    push_u32_be(mvhd_body, duration);

    std::vector<u8> mdhd_body;
    push_u32_be(mdhd_body, 0u);
    push_u32_be(mdhd_body, 0u);
    push_u32_be(mdhd_body, timescale);
    push_u32_be(mdhd_body, duration);
    push_u16_be(mdhd_body, 0u);
    push_u16_be(mdhd_body, 0u);

    std::vector<u8> hdlr_body;
    push_u32_be(hdlr_body, 0u);
    push_str(hdlr_body, "vide");

    std::vector<u8> sample_entry_payload(78u, 0u);
    sample_entry_payload[24] = static_cast<u8>((width >> 8) & 0xFFu);
    sample_entry_payload[25] = static_cast<u8>(width & 0xFFu);
    sample_entry_payload[26] = static_cast<u8>((height >> 8) & 0xFFu);
    sample_entry_payload[27] = static_cast<u8>(height & 0xFFu);
    sample_entry_payload[74] = static_cast<u8>((bit_depth >> 8) & 0xFFu);
    sample_entry_payload[75] = static_cast<u8>(bit_depth & 0xFFu);

    std::vector<u8> stsd_body;
    push_u32_be(stsd_body, 1u);
    append_bmff_box(stsd_body, sample_entry_type, sample_entry_payload);

    std::vector<u8> stbl_payload;
    append_bmff_full_box(stbl_payload, "stsd", 0, 0, stsd_body);

    std::vector<u8> minf_payload;
    append_bmff_box(minf_payload, "stbl", stbl_payload);

    std::vector<u8> mdia_payload;
    append_bmff_full_box(mdia_payload, "mdhd", 0, 0, mdhd_body);
    append_bmff_full_box(mdia_payload, "hdlr", 0, 0, hdlr_body);
    append_bmff_box(mdia_payload, "minf", minf_payload);

    std::vector<u8> trak_payload;
    append_bmff_box(trak_payload, "mdia", mdia_payload);

    std::vector<u8> moov_payload;
    append_bmff_full_box(moov_payload, "mvhd", 0, 0, mvhd_body);
    append_bmff_box(moov_payload, "trak", trak_payload);
    append_bmff_box(bytes, "moov", moov_payload);
    return bytes;
}

std::vector<u8> build_wav(u16 channels, u32 sample_rate, u16 bits_per_sample, u32 num_samples) {
    const u16 block_align = static_cast<u16>(channels * (bits_per_sample / 8));
    const u32 byte_rate = sample_rate * block_align;
    const u32 data_size = num_samples * block_align;
    const u32 riff_size = 4 + (8 + 16) + (8 + data_size);

    std::vector<u8> wav;
    push_str(wav, "RIFF");
    push_u32_le(wav, riff_size);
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
    return wav;
}

std::vector<u8> build_aiff(u16 channels,
                           u32 sample_rate,
                           u16 bits_per_sample,
                           u32 sample_frames,
                           std::string_view form_type = "AIFF",
                           std::string_view compression_type = "NONE") {
    require(channels > 0, "aiff fixture channels must be positive");
    require(sample_rate > 0, "aiff fixture sample rate must be positive");
    require(bits_per_sample > 0, "aiff fixture bits per sample must be positive");
    require(form_type == "AIFF" || form_type == "AIFC",
            "aiff fixture form type must be AIFF or AIFC");
    require(form_type != "AIFC" || compression_type.size() == 4u,
            "aifc fixture compression type must be four bytes");

    const u32 bytes_per_frame =
        static_cast<u32>(channels) * static_cast<u32>((bits_per_sample + 7u) / 8u);
    const u32 sound_data_bytes = sample_frames * bytes_per_frame;

    std::vector<u8> comm_payload;
    push_u16_be(comm_payload, channels);
    push_u32_be(comm_payload, sample_frames);
    push_u16_be(comm_payload, bits_per_sample);
    push_extended80_be(comm_payload, static_cast<long double>(sample_rate));
    if (form_type == "AIFC") {
        comm_payload.insert(comm_payload.end(), compression_type.begin(), compression_type.end());
    }

    std::vector<u8> ssnd_payload;
    push_u32_be(ssnd_payload, 0u);
    push_u32_be(ssnd_payload, 0u);
    ssnd_payload.resize(ssnd_payload.size() + sound_data_bytes, 0u);

    std::vector<u8> form_payload;
    form_payload.insert(form_payload.end(), form_type.begin(), form_type.end());
    append_aiff_chunk(form_payload, "COMM", comm_payload);
    append_aiff_chunk(form_payload, "SSND", ssnd_payload);

    std::vector<u8> aiff;
    push_str(aiff, "FORM");
    push_u32_be(aiff, static_cast<u32>(form_payload.size()));
    aiff.insert(aiff.end(), form_payload.begin(), form_payload.end());
    return aiff;
}

std::vector<u8> build_flac(u8 channels,
                           u32 sample_rate,
                           u8 bits_per_sample,
                           u64 total_samples,
                           size_t encoded_payload_bytes = 128u) {
    require(channels > 0 && channels <= 8, "flac fixture channels must be in range");
    require(sample_rate > 0 && sample_rate < (1u << 20), "flac fixture sample rate out of range");
    require(bits_per_sample > 0 && bits_per_sample <= 32, "flac fixture bit depth out of range");
    require(total_samples < (1ull << 36), "flac fixture total samples out of range");

    std::vector<u8> streaminfo(34u, 0u);
    streaminfo[0] = 0x10u;
    streaminfo[1] = 0x00u;
    streaminfo[2] = 0x10u;
    streaminfo[3] = 0x00u;
    streaminfo[10] = static_cast<u8>((sample_rate >> 12) & 0xFFu);
    streaminfo[11] = static_cast<u8>((sample_rate >> 4) & 0xFFu);
    streaminfo[12] = static_cast<u8>(((sample_rate & 0x0Fu) << 4)
                                     | ((static_cast<u32>(channels - 1u) & 0x07u) << 1)
                                     | ((static_cast<u32>(bits_per_sample - 1u) >> 4) & 0x01u));
    streaminfo[13] = static_cast<u8>(((static_cast<u32>(bits_per_sample - 1u) & 0x0Fu) << 4)
                                     | ((total_samples >> 32) & 0x0Fu));
    streaminfo[14] = static_cast<u8>((total_samples >> 24) & 0xFFu);
    streaminfo[15] = static_cast<u8>((total_samples >> 16) & 0xFFu);
    streaminfo[16] = static_cast<u8>((total_samples >> 8) & 0xFFu);
    streaminfo[17] = static_cast<u8>(total_samples & 0xFFu);

    std::vector<u8> bytes;
    push_str(bytes, "fLaC");
    bytes.push_back(0x80u);
    bytes.push_back(0x00u);
    bytes.push_back(0x00u);
    bytes.push_back(static_cast<u8>(streaminfo.size()));
    bytes.insert(bytes.end(), streaminfo.begin(), streaminfo.end());
    bytes.resize(bytes.size() + encoded_payload_bytes, 0u);
    return bytes;
}

u8 aac_sample_rate_index(u32 sample_rate) {
    switch (sample_rate) {
        case 96000u: return 0u;
        case 88200u: return 1u;
        case 64000u: return 2u;
        case 48000u: return 3u;
        case 44100u: return 4u;
        case 32000u: return 5u;
        case 24000u: return 6u;
        case 22050u: return 7u;
        case 16000u: return 8u;
        case 12000u: return 9u;
        case 11025u: return 10u;
        case 8000u: return 11u;
        case 7350u: return 12u;
        default:
            require(false, "aac fixture sample rate must match ADTS table");
            return 0u;
    }
}

std::vector<u8> build_aac_adts(u8 channels,
                               u32 sample_rate,
                               u32 frame_count,
                               size_t payload_bytes = 24u) {
    require(channels > 0u && channels <= 7u, "aac fixture channels must be in range");
    require(frame_count > 0u, "aac fixture frame count must be positive");

    const u8 sample_rate_index = aac_sample_rate_index(sample_rate);
    const size_t frame_length = 7u + payload_bytes;
    require(frame_length < (1u << 13), "aac fixture frame length exceeds ADTS limit");

    std::vector<u8> bytes;
    bytes.reserve(frame_length * static_cast<size_t>(frame_count));
    for (u32 frame_index = 0; frame_index < frame_count; ++frame_index) {
        bytes.push_back(0xFFu);
        bytes.push_back(0xF1u);
        bytes.push_back(static_cast<u8>((0x1u << 6)
                                        | (static_cast<u32>(sample_rate_index) << 2)
                                        | ((static_cast<u32>(channels) >> 2) & 0x1u)));
        bytes.push_back(static_cast<u8>(((static_cast<u32>(channels) & 0x3u) << 6)
                                        | ((frame_length >> 11) & 0x3u)));
        bytes.push_back(static_cast<u8>((frame_length >> 3) & 0xFFu));
        bytes.push_back(static_cast<u8>(((frame_length & 0x7u) << 5) | 0x1Fu));
        bytes.push_back(0xFCu);
        bytes.resize(bytes.size() + payload_bytes, static_cast<u8>(frame_index & 0xFFu));
    }
    return bytes;
}

u8 mp3_bitrate_index(u32 bitrate_kbps) {
    switch (bitrate_kbps) {
        case 32u: return 1u;
        case 40u: return 2u;
        case 48u: return 3u;
        case 56u: return 4u;
        case 64u: return 5u;
        case 80u: return 6u;
        case 96u: return 7u;
        case 112u: return 8u;
        case 128u: return 9u;
        case 160u: return 10u;
        case 192u: return 11u;
        case 224u: return 12u;
        case 256u: return 13u;
        case 320u: return 14u;
        default:
            require(false, "mp3 fixture bitrate must match MPEG1 Layer III table");
            return 0u;
    }
}

u8 mp3_sample_rate_index(u32 sample_rate) {
    switch (sample_rate) {
        case 44100u: return 0u;
        case 48000u: return 1u;
        case 32000u: return 2u;
        default:
            require(false, "mp3 fixture sample rate must match MPEG1 table");
            return 0u;
    }
}

std::vector<u8> build_mp3(u8 channels,
                          u32 sample_rate,
                          u32 bitrate_kbps,
                          u32 frame_count) {
    require(channels == 1u || channels == 2u, "mp3 fixture channels must be mono or stereo");
    require(frame_count > 0u, "mp3 fixture frame count must be positive");

    const u8 bitrate_index = mp3_bitrate_index(bitrate_kbps);
    const u8 sample_rate_index = mp3_sample_rate_index(sample_rate);
    const u32 frame_length = (144u * bitrate_kbps * 1000u) / sample_rate;
    require(frame_length > 4u, "mp3 fixture frame length must exceed header size");

    const u32 header = 0xFFE00000u
        | (0x3u << 19)
        | (0x1u << 17)
        | (0x1u << 16)
        | (static_cast<u32>(bitrate_index) << 12)
        | (static_cast<u32>(sample_rate_index) << 10)
        | ((channels == 1u ? 0x3u : 0x0u) << 6);

    std::vector<u8> bytes;
    bytes.reserve(static_cast<size_t>(frame_length) * frame_count);
    for (u32 frame_index = 0; frame_index < frame_count; ++frame_index) {
        push_u32_be(bytes, header);
        bytes.resize(bytes.size() + static_cast<size_t>(frame_length - 4u), 0u);
    }
    return bytes;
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

void append_ebml_id(std::vector<u8>& bytes, u32 id) {
    require(id != 0u, "ebml element id must be non-zero");

    bool started = false;
    for (i32 shift = 24; shift >= 0; shift -= 8) {
        const u8 byte = static_cast<u8>((id >> shift) & 0xFFu);
        if (!started) {
            if (byte == 0u && shift > 0) {
                continue;
            }
            started = true;
        }
        bytes.push_back(byte);
    }
}

void append_ebml_size(std::vector<u8>& bytes, u64 value) {
    for (size_t length = 1; length <= 8; ++length) {
        u64 max_value = 0;
        for (size_t index = 0; index < length; ++index) {
            max_value = (max_value << 7) | 0x7Fu;
        }
        if (value >= max_value) {
            continue;
        }

        std::vector<u8> encoded(length, 0u);
        u64 remaining = value;
        for (size_t index = 0; index < length; ++index) {
            encoded[length - 1 - index] = static_cast<u8>(remaining & 0xFFu);
            remaining >>= 8;
        }
        encoded[0] |= static_cast<u8>(1u << (8u - static_cast<u32>(length)));
        bytes.insert(bytes.end(), encoded.begin(), encoded.end());
        return;
    }

    require(false, "ebml size value is out of range");
}

void append_ebml_element(std::vector<u8>& bytes, u32 id, const std::vector<u8>& payload) {
    append_ebml_id(bytes, id);
    append_ebml_size(bytes, static_cast<u64>(payload.size()));
    bytes.insert(bytes.end(), payload.begin(), payload.end());
}

std::vector<u8> build_ebml_uint(u64 value) {
    std::vector<u8> bytes;
    if (value == 0u) {
        bytes.push_back(0u);
        return bytes;
    }

    bool started = false;
    for (i32 shift = 56; shift >= 0; shift -= 8) {
        const u8 byte = static_cast<u8>((value >> shift) & 0xFFu);
        if (!started) {
            if (byte == 0u && shift > 0) {
                continue;
            }
            started = true;
        }
        bytes.push_back(byte);
    }
    return bytes;
}

std::vector<u8> build_ebml_float64(f64 value) {
    u64 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));

    std::vector<u8> bytes;
    push_u64_be(bytes, bits);
    return bytes;
}

std::vector<u8> build_ebml_string(std::string_view value) {
    return std::vector<u8>(value.begin(), value.end());
}

std::vector<u8> build_matroska_audio_only(std::string_view doc_type,
                                          std::string_view codec_id,
                                          u32 sample_rate,
                                          u8 channels,
                                          u16 bit_depth,
                                          f64 duration_seconds) {
    require(!doc_type.empty(), "matroska fixture doc type must be non-empty");
    require(!codec_id.empty(), "matroska fixture codec id must be non-empty");
    require(sample_rate > 0u, "matroska fixture sample rate must be positive");
    require(channels > 0u, "matroska fixture channels must be positive");
    require(duration_seconds > 0.0, "matroska fixture duration must be positive");

    std::vector<u8> ebml_header;
    append_ebml_element(ebml_header, 0x4286u, build_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F7u, build_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F2u, build_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x42F3u, build_ebml_uint(8u));
    append_ebml_element(ebml_header, 0x4282u, build_ebml_string(doc_type));
    append_ebml_element(ebml_header, 0x4287u, build_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x4285u, build_ebml_uint(2u));

    std::vector<u8> info;
    append_ebml_element(info, 0x2AD7B1u, build_ebml_uint(1000000u));
    append_ebml_element(info, 0x4489u, build_ebml_float64(duration_seconds * 1000.0));

    std::vector<u8> audio;
    append_ebml_element(audio, 0xB5u, build_ebml_float64(static_cast<f64>(sample_rate)));
    append_ebml_element(audio, 0x9Fu, build_ebml_uint(channels));
    append_ebml_element(audio, 0x6264u, build_ebml_uint(bit_depth));

    std::vector<u8> track_entry;
    append_ebml_element(track_entry, 0xD7u, build_ebml_uint(1u));
    append_ebml_element(track_entry, 0x83u, build_ebml_uint(2u));
    append_ebml_element(track_entry, 0x86u, build_ebml_string(codec_id));
    append_ebml_element(track_entry, 0xE1u, audio);

    std::vector<u8> tracks;
    append_ebml_element(tracks, 0xAEu, track_entry);

    std::vector<u8> segment;
    append_ebml_element(segment, 0x1549A966u, info);
    append_ebml_element(segment, 0x1654AE6Bu, tracks);

    std::vector<u8> bytes;
    append_ebml_element(bytes, 0x1A45DFA3u, ebml_header);
    append_ebml_element(bytes, 0x18538067u, segment);
    return bytes;
}

std::vector<u8> build_webm_video_only(std::string_view codec_id,
                                      u32 width,
                                      u32 height,
                                      u64 default_duration_ns,
                                      f64 duration_seconds) {
    require(!codec_id.empty(), "webm fixture codec id must be non-empty");
    require(width > 0u && height > 0u, "webm fixture dimensions must be positive");
    require(default_duration_ns > 0u, "webm fixture default duration must be positive");
    require(duration_seconds > 0.0, "webm fixture duration must be positive");

    std::vector<u8> ebml_header;
    append_ebml_element(ebml_header, 0x4286u, build_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F7u, build_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F2u, build_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x42F3u, build_ebml_uint(8u));
    append_ebml_element(ebml_header, 0x4282u, build_ebml_string("webm"));
    append_ebml_element(ebml_header, 0x4287u, build_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x4285u, build_ebml_uint(2u));

    std::vector<u8> info;
    append_ebml_element(info, 0x2AD7B1u, build_ebml_uint(1000000u));
    append_ebml_element(info, 0x4489u, build_ebml_float64(duration_seconds * 1000.0));

    std::vector<u8> video;
    append_ebml_element(video, 0xB0u, build_ebml_uint(width));
    append_ebml_element(video, 0xBAu, build_ebml_uint(height));

    std::vector<u8> track_entry;
    append_ebml_element(track_entry, 0xD7u, build_ebml_uint(1u));
    append_ebml_element(track_entry, 0x83u, build_ebml_uint(1u));
    append_ebml_element(track_entry, 0x86u, build_ebml_string(codec_id));
    append_ebml_element(track_entry, 0x23E383u, build_ebml_uint(default_duration_ns));
    append_ebml_element(track_entry, 0xE0u, video);

    std::vector<u8> tracks;
    append_ebml_element(tracks, 0xAEu, track_entry);

    std::vector<u8> segment;
    append_ebml_element(segment, 0x1549A966u, info);
    append_ebml_element(segment, 0x1654AE6Bu, tracks);

    std::vector<u8> bytes;
    append_ebml_element(bytes, 0x1A45DFA3u, ebml_header);
    append_ebml_element(bytes, 0x18538067u, segment);
    return bytes;
}

std::vector<u8> build_png(u32 width, u32 height) {
    std::vector<u8> png;
    png.push_back(0x89);
    push_str(png, "PNG");
    png.push_back(0x0D);
    png.push_back(0x0A);
    png.push_back(0x1A);
    png.push_back(0x0A);
    push_u32_be(png, 13);
    push_str(png, "IHDR");
    push_u32_be(png, width);
    push_u32_be(png, height);
    png.push_back(8);
    png.push_back(2);
    png.push_back(0);
    png.push_back(0);
    png.push_back(0);
    push_u32_be(png, 0);
    return png;
}

std::vector<u8> build_jpeg() {
    return {0xFF, 0xD8, 0xFF, 0xD9};
}

std::vector<u8> build_exif_tiff(i32 width,
                                i32 height,
                                i32 orientation,
                                std::string_view make,
                                std::string_view model,
                                std::string_view date_time_original) {
    require(width > 0 && height > 0, "tiff fixture dimensions must be positive");
    require(orientation > 0, "tiff fixture orientation must be positive");

    constexpr u16 kIfd0EntryCount = 7;
    constexpr u16 kExifIfdEntryCount = 1;
    constexpr u32 kIfd0Offset = 8u;
    constexpr u32 kIfd0Bytes = 2u + static_cast<u32>(kIfd0EntryCount) * 12u + 4u;

    const std::string make_text(make);
    const std::string model_text(model);
    const std::string date_text(date_time_original);

    const u32 make_offset = kIfd0Offset + kIfd0Bytes;
    const u32 model_offset = make_offset + static_cast<u32>(make_text.size()) + 1u;
    const u32 exif_ifd_offset = model_offset + static_cast<u32>(model_text.size()) + 1u;
    const u32 exif_ifd_bytes = 2u + static_cast<u32>(kExifIfdEntryCount) * 12u + 4u;
    const u32 date_offset = exif_ifd_offset + exif_ifd_bytes;

    std::vector<u8> bytes;
    bytes.reserve(static_cast<size_t>(date_offset) + date_text.size() + 1u);

    bytes.push_back('I');
    bytes.push_back('I');
    push_u16_le(bytes, 42u);
    push_u32_le(bytes, kIfd0Offset);

    push_u16_le(bytes, kIfd0EntryCount);
    append_tiff_ifd_entry(bytes, 0x0100u, 4u, 1u, static_cast<u32>(width));
    append_tiff_ifd_entry(bytes, 0x0101u, 4u, 1u, static_cast<u32>(height));
    append_tiff_ifd_entry(bytes, 0x0102u, 3u, 1u, 8u);
    append_tiff_ifd_entry(bytes, 0x0112u, 3u, 1u, static_cast<u32>(orientation));
    append_tiff_ifd_entry(bytes, 0x010Fu, 2u, static_cast<u32>(make_text.size()) + 1u, make_offset);
    append_tiff_ifd_entry(bytes, 0x0110u, 2u, static_cast<u32>(model_text.size()) + 1u, model_offset);
    append_tiff_ifd_entry(bytes, 0x8769u, 4u, 1u, exif_ifd_offset);
    push_u32_le(bytes, 0u);

    bytes.insert(bytes.end(), make_text.begin(), make_text.end());
    bytes.push_back(0);
    bytes.insert(bytes.end(), model_text.begin(), model_text.end());
    bytes.push_back(0);

    push_u16_le(bytes, kExifIfdEntryCount);
    append_tiff_ifd_entry(bytes,
                          0x9003u,
                          2u,
                          static_cast<u32>(date_text.size()) + 1u,
                          date_offset);
    push_u32_le(bytes, 0u);

    bytes.insert(bytes.end(), date_text.begin(), date_text.end());
    bytes.push_back(0);
    return bytes;
}

CardCloneTarget make_primary_target(const fs::path& root, std::string folder_name, std::string label) {
    CardCloneTarget target;
    target.root_path = root.string();
    target.folder_name = std::move(folder_name);
    target.label = std::move(label);
    target.primary = true;
    return target;
}

void assert_basic_audio_ingest() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_basic";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    const fs::path source_wav = source_root / "AUDIO" / "TAKE0001.WAV";
    write_binary(source_wav, build_wav(2, 48000, 16, 48000));
    fs::create_directories(source_root / "REPORTS");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_ONE";
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_ONE", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("card ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.clones.size() == 1, "unexpected clone count");
    require(result.clones[0].success, "clone did not succeed");
    require(result.clones[0].verified_files == 1, "expected verified file count");
    require(result.files.size() == 1, "unexpected file result count");
    require(!result.files[0].source_sha256.empty(), "source sha256 missing");
    require(result.assets.size() == 1, "unexpected asset count");
    require(registry.size() == 1, "asset registry size mismatch");
    require(result.assets[0].media_class == "audio", "asset media class mismatch");
    require(result.assets[0].volume_kind == "audio_card", "volume kind mismatch");
    require(result.assets[0].asset.sample_rate == 48000, "sample rate mismatch");
    require(result.assets[0].asset.channels == 2, "channel count mismatch");
    require(result.plan.total_files == 1, "planned file count mismatch");
    require(std::find(result.plan.directories.begin(),
                      result.plan.directories.end(),
                      "REPORTS") != result.plan.directories.end(),
            "planned directories should preserve empty REPORTS directory");

    const fs::path cloned_wav = root / "clones" / "INGEST_ONE" / "AUDIO" / "TAKE0001.WAV";
    const fs::path cloned_reports = root / "clones" / "INGEST_ONE" / "REPORTS";
    require(fs::exists(cloned_wav), "cloned wav missing");
    require(fs::is_directory(cloned_reports), "cloned empty REPORTS directory missing");
    require(result.asset_root == hola::path::normalize((root / "clones" / "INGEST_ONE").generic_string()),
            "asset root mismatch");

    const std::string manifest_json = CardIngest::manifest_json(result);
    require(manifest_json.find("\"plan\":{\"directory_count\":2,\"file_count\":1") != std::string::npos,
            "manifest should encode ingest plan summary");
    require(manifest_json.find("\"directories\":[\"AUDIO\",\"REPORTS\"]") != std::string::npos,
            "manifest should encode preserved directory list");
    const fs::path manifest_path = root / "clones" / "INGEST_ONE" / "hola_ingest_manifest.json";
    require(fs::exists(manifest_path), "ingest manifest file missing");
    auto manifest_text = io::read_text_file(manifest_path.string());
    require(manifest_text.ok(), "failed to read ingest manifest file");
    require(manifest_text.value() == manifest_json,
            "ingest manifest file should match the in-memory manifest");

    IngestSessionRecord session = IngestSession::build(result);
    require(session.state == IngestSessionState::Completed, "ingest session state mismatch");
    require(session.source_fingerprint == result.plan.volume.directory_fingerprint,
            "ingest session fingerprint mismatch");
    require(session.planned_file_count == result.plan.total_files,
            "ingest session planned file count mismatch");
    require(session.planned_total_bytes == result.plan.total_bytes,
            "ingest session planned total bytes mismatch");
    require(session.planned_directories == result.plan.directories,
            "ingest session planned directories mismatch");

    const fs::path session_json = root / "clones" / "INGEST_ONE" / "hola_ingest_session.json";
    auto write_session = IngestSession::write_json(session, session_json.string());
    require(write_session.ok(), "failed to write ingest session json");
    require(fs::exists(session_json), "ingest session json missing");
    auto session_text = io::read_text_file(session_json.string());
    require(session_text.ok(), "failed to read ingest session json");
    require(session_text.value().find("\"plan\":{\"directory_count\":2,\"file_count\":1") != std::string::npos,
            "session json should encode ingest plan summary");
    require(session_text.value().find("\"directories\":[\"AUDIO\",\"REPORTS\"]") != std::string::npos,
            "session json should encode preserved directory list");

    fs::remove_all(root, ec);
}

void assert_audio_recorder_projects_layout_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_recorder_projects";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "recorder_card";
    write_binary(source_root / "PROJECTS" / "DAY01" / "TAKE3001.WAV", build_wav(1, 48000, 16, 12000));

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_RECORDER_PROJECTS";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_RECORDER_PROJECTS", "PRIMARY"));

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("recorder-projects ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::AudioCard,
            "expected recorder-projects volume kind to be audio card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::AudioRecorder,
            "expected recorder-projects volume layout to be audio recorder");
    require(std::find(result.plan.volume.detected_markers.begin(),
                      result.plan.volume.detected_markers.end(),
                      "PROJECTS") != result.plan.volume.detected_markers.end(),
            "expected recorder-projects markers to include PROJECTS");
    require(result.assets.size() == 1, "expected one recorder-projects asset");
    require(result.assets[0].volume_layout == "audio_recorder",
            "expected registered asset to preserve audio recorder layout");

    fs::remove_all(root, ec);
}

void assert_audio_recorder_aiff_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_recorder_aiff";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "recorder_card";
    const fs::path source_path = source_root / "PROJECTS" / "DAY01" / "TAKE3002.AIFF";
    write_binary(source_path, build_aiff(2, 48000, 24, 48000));

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::AIFF,
            "expected AIFF extension detection to classify as AIFF");
    require(detected_format.is_audio, "expected AIFF extension detection to classify as audio");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support AIFF media");

    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe AIFF media");
    require(probe.value().format_name == "AIFF",
            "expected AIFF probe format name to preserve AIFF");
    const StreamInfo* audio_stream = probe.value().first_audio_stream();
    require(audio_stream != nullptr, "expected AIFF probe to expose an audio stream");
    require(audio_stream->sample_rate == 48000, "expected AIFF probe sample rate");
    require(audio_stream->channels == 2, "expected AIFF probe channels");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_RECORDER_AIFF";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_RECORDER_AIFF", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("recorder-aiff ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::AudioCard,
            "expected recorder-aiff volume kind to be audio card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::AudioRecorder,
            "expected recorder-aiff volume layout to be audio recorder");
    require(result.assets.size() == 1, "expected one recorder-aiff asset");
    require(registry.size() == 1, "expected one recorder-aiff registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "audio", "expected AIFF asset media class");
    require(asset.source_relative_path == "PROJECTS/DAY01/TAKE3002.AIFF",
            "unexpected AIFF source path");
    require(asset.volume_layout == "audio_recorder",
            "expected AIFF asset to preserve audio recorder layout");
    require(asset.asset.media_type == "audio", "expected AIFF registry media type");
    require(asset.asset.sample_rate == 48000, "expected AIFF registry sample rate");
    require(asset.asset.channels == 2, "expected AIFF registry channels");
    require(asset.asset.codec == "AIFF", "expected AIFF registry codec");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_AIFF" / "PROJECTS" / "DAY01" / "TAKE3002.AIFF"),
            "missing cloned AIFF file");

    fs::remove_all(root, ec);
}

void assert_audio_recorder_aifc_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_recorder_aifc";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "recorder_card";
    const fs::path source_path = source_root / "PROJECTS" / "DAY01" / "TAKE3009.AIFC";
    write_binary(source_path, build_aiff(2u, 48000u, 16u, 48000u, "AIFC", "sowt"));

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::AIFF,
            "expected AIFC extension detection to classify as AIFF");
    require(detected_format.is_audio, "expected AIFC extension detection to classify as audio");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support AIFC media");

    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe AIFC media");
    require(probe.value().format_name == "AIFF",
            "expected AIFC probe format name to preserve AIFF");
    const StreamInfo* audio_stream = probe.value().first_audio_stream();
    require(audio_stream != nullptr, "expected AIFC probe to expose an audio stream");
    require(audio_stream->sample_rate == 48000, "expected AIFC probe sample rate");
    require(audio_stream->channels == 2, "expected AIFC probe channels");
    require(audio_stream->sample_format == SampleFormat::S16,
            "expected AIFC probe sample format");
    require(audio_stream->codec_name == "aifc", "expected AIFC probe codec");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_RECORDER_AIFC";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_RECORDER_AIFC", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("recorder-aifc ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::AudioCard,
            "expected recorder-aifc volume kind to be audio card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::AudioRecorder,
            "expected recorder-aifc volume layout to be audio recorder");
    require(result.assets.size() == 1, "expected one recorder-aifc asset");
    require(registry.size() == 1, "expected one recorder-aifc registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "audio", "expected AIFC asset media class");
    require(asset.source_relative_path == "PROJECTS/DAY01/TAKE3009.AIFC",
            "unexpected AIFC source path");
    require(asset.volume_layout == "audio_recorder",
            "expected AIFC asset to preserve audio recorder layout");
    require(asset.asset.media_type == "audio", "expected AIFC registry media type");
    require(asset.asset.sample_rate == 48000, "expected AIFC registry sample rate");
    require(asset.asset.channels == 2, "expected AIFC registry channels");
    require(asset.asset.codec == "AIFF", "expected AIFC registry codec");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_AIFC" / "PROJECTS" / "DAY01" / "TAKE3009.AIFC"),
            "missing cloned AIFC file");

    fs::remove_all(root, ec);
}

void assert_audio_recorder_compressed_formats_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_recorder_compressed";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "recorder_card";
    const fs::path flac_path = source_root / "PROJECTS" / "DAY01" / "TAKE3003.FLAC";
    const fs::path mp3_path = source_root / "PROJECTS" / "DAY01" / "TAKE3004.MP3";
    const fs::path ogg_path = source_root / "PROJECTS" / "DAY01" / "TAKE3005.OGG";
    const fs::path m4a_path = source_root / "PROJECTS" / "DAY01" / "TAKE3006.M4A";
    const fs::path mka_path = source_root / "PROJECTS" / "DAY01" / "TAKE3007.MKA";
    const fs::path aac_path = source_root / "PROJECTS" / "DAY01" / "TAKE3008.AAC";
    const fs::path opus_path = source_root / "PROJECTS" / "DAY01" / "TAKE3009.OPUS";

    write_binary(flac_path, build_flac(2u, 48000u, 24u, 48000u));
    write_binary(mp3_path, build_mp3(2u, 48000u, 192u, 42u));
    write_binary(ogg_path, build_ogg_opus(2u, 48000u, 312u, 48000u));
    write_binary(m4a_path, build_bmff_audio_only("M4A ", "mp4a", 2u, 16u, 48000u, 48000u, 48000u));
    write_binary(mka_path, build_matroska_audio_only("matroska", "A_OPUS", 48000u, 2u, 16u, 1.0));
    write_binary(aac_path, build_aac_adts(2u, 48000u, 47u));
    write_binary(opus_path, build_ogg_opus(2u, 48000u, 312u, 48000u));

    require(media_fmt::detect_by_extension(flac_path.string()).format == media_fmt::ContainerFormat::FLAC,
            "expected FLAC extension detection to classify as FLAC");
    require(media_fmt::detect_by_extension(mp3_path.string()).format == media_fmt::ContainerFormat::MP3,
            "expected MP3 extension detection to classify as MP3");
    require(media_fmt::detect_by_extension(ogg_path.string()).format == media_fmt::ContainerFormat::OGG,
            "expected OGG extension detection to classify as OGG");
    require(media_fmt::detect_by_extension(opus_path.string()).format == media_fmt::ContainerFormat::OGG,
            "expected OPUS extension detection to classify as OGG");
    require(media_fmt::detect_by_extension(opus_path.string()).is_audio,
            "expected OPUS extension detection to classify as audio");
    require(media_fmt::detect_by_extension(m4a_path.string()).format == media_fmt::ContainerFormat::MP4,
            "expected M4A extension detection to classify as MP4");
    require(media_fmt::detect_by_extension(m4a_path.string()).is_audio,
            "expected M4A extension detection to classify as audio");
    require(media_fmt::detect_by_extension(mka_path.string()).format == media_fmt::ContainerFormat::MKV,
            "expected MKA extension detection to classify as Matroska");
    require(media_fmt::detect_by_extension(mka_path.string()).is_audio,
            "expected MKA extension detection to classify as audio");
    require(media_fmt::detect_by_extension(aac_path.string()).format == media_fmt::ContainerFormat::AAC,
            "expected AAC extension detection to classify as AAC");
    require(media_fmt::detect_by_extension(aac_path.string()).is_audio,
            "expected AAC extension detection to classify as audio");

    auto flac_probe = MediaProbe::probe_result(flac_path.string());
    require(flac_probe.ok(), "expected MediaProbe to probe FLAC media");
    auto mp3_probe = MediaProbe::probe_result(mp3_path.string());
    require(mp3_probe.ok(), "expected MediaProbe to probe MP3 media");
    auto ogg_probe = MediaProbe::probe_result(ogg_path.string());
    require(ogg_probe.ok(), "expected MediaProbe to probe OGG media");
    auto opus_probe = MediaProbe::probe_result(opus_path.string());
    require(opus_probe.ok(), "expected MediaProbe to probe OPUS media");
    auto m4a_probe = MediaProbe::probe_result(m4a_path.string());
    require(m4a_probe.ok(), "expected MediaProbe to probe M4A media");
    auto mka_probe = MediaProbe::probe_result(mka_path.string());
    require(mka_probe.ok(), "expected MediaProbe to probe MKA media");
    auto aac_probe = MediaProbe::probe_result(aac_path.string());
    require(aac_probe.ok(), "expected MediaProbe to probe AAC media");

    require(flac_probe.value().first_audio_stream() != nullptr &&
                flac_probe.value().first_audio_stream()->sample_rate == 48000 &&
                flac_probe.value().first_audio_stream()->channels == 2,
            "expected FLAC probe audio metadata");
    require(mp3_probe.value().first_audio_stream() != nullptr &&
                mp3_probe.value().first_audio_stream()->sample_rate == 48000 &&
                mp3_probe.value().first_audio_stream()->channels == 2,
            "expected MP3 probe audio metadata");
    require(ogg_probe.value().first_audio_stream() != nullptr &&
                ogg_probe.value().first_audio_stream()->sample_rate == 48000 &&
                ogg_probe.value().first_audio_stream()->channels == 2,
            "expected OGG probe audio metadata");
    require(opus_probe.value().first_audio_stream() != nullptr &&
                opus_probe.value().first_audio_stream()->sample_rate == 48000 &&
                opus_probe.value().first_audio_stream()->channels == 2 &&
                opus_probe.value().first_audio_stream()->codec_name == "opus",
            "expected OPUS probe audio metadata");
    require(m4a_probe.value().first_audio_stream() != nullptr &&
                m4a_probe.value().first_audio_stream()->sample_rate == 48000 &&
                m4a_probe.value().first_audio_stream()->channels == 2 &&
                m4a_probe.value().first_audio_stream()->codec_name == "mp4a",
            "expected M4A probe audio metadata");
    require(mka_probe.value().first_audio_stream() != nullptr &&
                mka_probe.value().first_audio_stream()->sample_rate == 48000 &&
                mka_probe.value().first_audio_stream()->channels == 2 &&
                mka_probe.value().first_audio_stream()->codec_name == "opus",
            "expected MKA probe audio metadata");
    require(aac_probe.value().first_audio_stream() != nullptr &&
                aac_probe.value().first_audio_stream()->sample_rate == 48000 &&
                aac_probe.value().first_audio_stream()->channels == 2 &&
                aac_probe.value().first_audio_stream()->codec_name == "aac",
            "expected AAC probe audio metadata");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_RECORDER_COMPRESSED";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_RECORDER_COMPRESSED", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("recorder-compressed ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::AudioCard,
            "expected recorder-compressed volume kind to be audio card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::AudioRecorder,
            "expected recorder-compressed volume layout to be audio recorder");
    require(result.assets.size() == 7, "expected seven recorder-compressed assets");
    require(registry.size() == 7, "expected seven recorder-compressed registry assets");

    const CardIngestAssetRecord* flac_asset =
        find_asset_record(result.assets, "PROJECTS/DAY01/TAKE3003.FLAC");
    const CardIngestAssetRecord* mp3_asset =
        find_asset_record(result.assets, "PROJECTS/DAY01/TAKE3004.MP3");
    const CardIngestAssetRecord* ogg_asset =
        find_asset_record(result.assets, "PROJECTS/DAY01/TAKE3005.OGG");
    const CardIngestAssetRecord* opus_asset =
        find_asset_record(result.assets, "PROJECTS/DAY01/TAKE3009.OPUS");
    const CardIngestAssetRecord* m4a_asset =
        find_asset_record(result.assets, "PROJECTS/DAY01/TAKE3006.M4A");
    const CardIngestAssetRecord* mka_asset =
        find_asset_record(result.assets, "PROJECTS/DAY01/TAKE3007.MKA");
    const CardIngestAssetRecord* aac_asset =
        find_asset_record(result.assets, "PROJECTS/DAY01/TAKE3008.AAC");

    require(flac_asset != nullptr, "missing FLAC asset record");
    require(mp3_asset != nullptr, "missing MP3 asset record");
    require(ogg_asset != nullptr, "missing OGG asset record");
    require(opus_asset != nullptr, "missing OPUS asset record");
    require(m4a_asset != nullptr, "missing M4A asset record");
    require(mka_asset != nullptr, "missing MKA asset record");
    require(aac_asset != nullptr, "missing AAC asset record");

    require(flac_asset->asset.media_type == "audio" &&
                flac_asset->asset.codec == "FLAC" &&
                flac_asset->asset.sample_rate == 48000 &&
                flac_asset->asset.channels == 2,
            "unexpected FLAC asset metadata");
    require(mp3_asset->asset.media_type == "audio" &&
                mp3_asset->asset.codec == "MP3" &&
                mp3_asset->asset.sample_rate == 48000 &&
                mp3_asset->asset.channels == 2,
            "unexpected MP3 asset metadata");
    require(ogg_asset->asset.media_type == "audio" &&
                ogg_asset->asset.codec == "Ogg" &&
                ogg_asset->asset.sample_rate == 48000 &&
                ogg_asset->asset.channels == 2,
            "unexpected OGG asset metadata");
    require(opus_asset->asset.media_type == "audio" &&
                opus_asset->asset.codec == "Ogg" &&
                opus_asset->asset.sample_rate == 48000 &&
                opus_asset->asset.channels == 2,
            "unexpected OPUS asset metadata");
    require(m4a_asset->asset.media_type == "audio" &&
                m4a_asset->asset.codec == "MPEG-4" &&
                m4a_asset->asset.sample_rate == 48000 &&
                m4a_asset->asset.channels == 2,
            "unexpected M4A asset metadata");
    require(mka_asset->asset.media_type == "audio" &&
                mka_asset->asset.codec == "Matroska" &&
                mka_asset->asset.sample_rate == 48000 &&
                mka_asset->asset.channels == 2,
            "unexpected MKA asset metadata");
    require(aac_asset->asset.media_type == "audio" &&
                aac_asset->asset.codec == "AAC" &&
                aac_asset->asset.sample_rate == 48000 &&
                aac_asset->asset.channels == 2,
            "unexpected AAC asset metadata");

    require(fs::exists(root / "clones" / "INGEST_RECORDER_COMPRESSED" / "PROJECTS" / "DAY01" / "TAKE3003.FLAC"),
            "missing cloned FLAC file");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_COMPRESSED" / "PROJECTS" / "DAY01" / "TAKE3004.MP3"),
            "missing cloned MP3 file");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_COMPRESSED" / "PROJECTS" / "DAY01" / "TAKE3005.OGG"),
            "missing cloned OGG file");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_COMPRESSED" / "PROJECTS" / "DAY01" / "TAKE3009.OPUS"),
            "missing cloned OPUS file");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_COMPRESSED" / "PROJECTS" / "DAY01" / "TAKE3006.M4A"),
            "missing cloned M4A file");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_COMPRESSED" / "PROJECTS" / "DAY01" / "TAKE3007.MKA"),
            "missing cloned MKA file");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_COMPRESSED" / "PROJECTS" / "DAY01" / "TAKE3008.AAC"),
            "missing cloned AAC file");

    fs::remove_all(root, ec);
}

void assert_probe_failures_reported_without_aborting_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_probe_failure";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "recorder_card";
    const fs::path source_path = source_root / "PROJECTS" / "DAY01" / "TAKE3010.AAC";
    const std::vector<u8> invalid_aac = {0x00u, 0x11u, 0x22u, 0x33u};
    write_binary(source_path, invalid_aac);

    auto probe = MediaProbe::probe_result(source_path.string());
    require(!probe.ok(), "expected invalid AAC fixture to fail MediaProbe");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_RECORDER_INVALID_AAC";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_RECORDER_INVALID_AAC", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("invalid-aac ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets_registered, "probe failure should not abort asset registration");
    require(result.assets.size() == 1, "expected one registered invalid AAC asset");
    require(registry.size() == 1, "expected registry entry for invalid AAC asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.source_relative_path == "PROJECTS/DAY01/TAKE3010.AAC",
            "unexpected invalid AAC source path");
    require(asset.asset.media_type == "audio", "invalid AAC fallback asset should keep audio media type");
    require(asset.asset.codec.empty(), "invalid AAC fallback asset should not synthesize codec metadata");
    require(asset.asset.sample_rate == 0, "invalid AAC fallback asset should not synthesize sample rate");
    require(asset.asset.channels == 0, "invalid AAC fallback asset should not synthesize channel count");
    require(fs::exists(root / "clones" / "INGEST_RECORDER_INVALID_AAC" / "PROJECTS" / "DAY01" / "TAKE3010.AAC"),
            "missing cloned invalid AAC file");

    const std::string expected_asset_path = hola::path::normalize(
        (root / "clones" / "INGEST_RECORDER_INVALID_AAC" / "PROJECTS" / "DAY01" / "TAKE3010.AAC").generic_string());
    bool found_probe_issue = false;
    for (const auto& issue : result.issues) {
        if (issue.stage != CardIngestStage::Registering ||
            issue.relative_path != "PROJECTS/DAY01/TAKE3010.AAC") {
            continue;
        }
        found_probe_issue = true;
        require(issue.code == StatusCode::ParseError, "invalid AAC probe issue code mismatch");
        require(issue.target_index == -1, "invalid AAC probe issue target index mismatch");
        require(issue.destination_path == expected_asset_path, "invalid AAC probe issue path mismatch");
        require(!issue.fatal, "invalid AAC probe issue should be non-fatal");
        require(issue.detail.find("Media probe failed during asset registration") != std::string::npos,
                "invalid AAC probe issue should include registration context");
        require(issue.detail.find("invalid aac header") != std::string::npos,
                "invalid AAC probe issue should preserve parser detail");
    }
    require(found_probe_issue, "expected invalid AAC probe issue to be reported");

    fs::remove_all(root, ec);
}

void assert_duplicate_clip_names_in_different_directories_stay_distinct() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_duplicate_names";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "recorder_card";
    write_binary(source_root / "PROJECTS" / "DAY01" / "TAKE3001.WAV", build_wav(1, 48000, 16, 12000));
    write_binary(source_root / "PROJECTS" / "DAY02" / "TAKE3001.WAV", build_wav(1, 48000, 16, 16000));

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_DUPLICATE_NAMES";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_DUPLICATE_NAMES", "PRIMARY"));

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("duplicate-name ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.clip_count == 2, "expected two clip candidates for duplicate file names");
    require(result.assets.size() == 2, "duplicate file names in different directories must register separately");

    bool found_day01 = false;
    bool found_day02 = false;
    std::string day01_clip_id;
    std::string day02_clip_id;

    for (const auto& asset : result.assets) {
        require(asset.primary_paths.size() == 1, "duplicate-name asset should contain one primary path");
        require(!asset.is_spanned, "duplicate-name asset should not be marked spanned");

        if (asset.source_relative_path == "PROJECTS/DAY01/TAKE3001.WAV") {
            found_day01 = true;
            day01_clip_id = asset.logical_clip_id;
            require(asset.primary_paths[0] == "PROJECTS/DAY01/TAKE3001.WAV",
                    "unexpected day01 primary path");
        } else if (asset.source_relative_path == "PROJECTS/DAY02/TAKE3001.WAV") {
            found_day02 = true;
            day02_clip_id = asset.logical_clip_id;
            require(asset.primary_paths[0] == "PROJECTS/DAY02/TAKE3001.WAV",
                    "unexpected day02 primary path");
        }
    }

    require(found_day01, "missing day01 duplicate-name asset");
    require(found_day02, "missing day02 duplicate-name asset");
    require(day01_clip_id != day02_clip_id, "duplicate-name assets must keep distinct logical clip ids");

    fs::remove_all(root, ec);
}

void assert_spanned_clip_registration_aggregates_primary_probe_metadata() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_spanned_clip";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "audio_card";
    const std::vector<u8> aiff = build_aiff(2, 48000, 16, 24000);
    const std::vector<u8> wav = build_wav(2, 48000, 16, 48000);
    write_binary(source_root / "AUDIO" / "TAKE4001.AIFF", aiff);
    write_binary(source_root / "AUDIO" / "TAKE4001.WAV", wav);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SPANNED_AUDIO";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_SPANNED_AUDIO", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("spanned clip ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::AudioCard,
            "expected spanned clip package to classify as audio card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::AudioRecorder,
            "expected spanned clip package to use audio recorder layout");
    require(result.plan.volume.clip_count == 1, "expected one spanned clip candidate");
    require(result.plan.volume.clips.size() == 1, "expected one spanned volume clip");
    require(result.plan.volume.clips[0].is_spanned,
            "expected volume clip to be marked as spanned");
    require(result.plan.volume.clips[0].primary_paths.size() == 2,
            "expected spanned volume clip to keep both primary members");
    require(result.assets.size() == 1, "expected one spanned clip asset");
    require(registry.size() == 1, "expected one spanned clip registry asset");
    require(result.issues.empty(), "spanned clip registration should not emit issues");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "audio", "expected spanned asset media class to be audio");
    require(asset.is_spanned, "expected spanned asset to be marked as spanned");
    require(!asset.is_image_sequence, "spanned audio asset should not be an image sequence");
    require(asset.primary_paths.size() == 2, "expected two spanned asset primary paths");
    require(asset.asset_primary_paths.size() == 2, "expected two cloned spanned asset primary paths");
    require(asset.companion_paths.empty(), "spanned audio asset should not attach companions");
    require(asset.asset_companion_paths.empty(),
            "spanned audio asset should not expose cloned companion paths");
    require_path_present(asset.primary_paths,
                         "AUDIO/TAKE4001.AIFF",
                         "missing first spanned primary path");
    require_path_present(asset.primary_paths,
                         "AUDIO/TAKE4001.WAV",
                         "missing second spanned primary path");

    const i64 expected_package_bytes =
        static_cast<i64>(aiff.size()) + static_cast<i64>(wav.size());
    require(asset.primary_media_bytes == expected_package_bytes,
            "spanned asset primary bytes should aggregate both primary members");
    require(asset.package_bytes == expected_package_bytes,
            "spanned asset package bytes should match the primary aggregate without companions");
    require(!asset.primary_media_checksum.empty(), "spanned asset primary checksum should be populated");
    require(asset.package_checksum == asset.primary_media_checksum,
            "spanned asset package checksum should match the primary aggregate without companions");
    require(asset.asset.file_size == expected_package_bytes,
            "spanned asset registry file size should aggregate both primary members");
    require(asset.asset.checksum == asset.package_checksum,
            "spanned asset registry checksum should use the aggregated package checksum");
    require(asset.asset.media_type == "audio", "expected spanned asset type to be audio");
    require(asset.asset.sample_rate == 48000, "expected spanned asset sample rate");
    require(asset.asset.channels == 2, "expected spanned asset channel count");
    require(std::fabs(asset.asset.duration_seconds - 1.5) < 1e-9,
            "spanned asset duration should aggregate both primary media members");

    const AssetInfo* registry_asset = registry.find_by_path(asset.asset_path);
    require(registry_asset != nullptr, "expected spanned asset to be registered by asset path");
    require(std::fabs(registry_asset->duration_seconds - 1.5) < 1e-9,
            "registered spanned asset duration should aggregate both primary members");
    require(registry_asset->file_size == expected_package_bytes,
            "registered spanned asset size should aggregate both primary members");

    fs::remove_all(root, ec);
}

void assert_p2_package_collates_multi_bucket_members() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_p2_package";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "p2_card";
    const std::vector<u8> video = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01};
    const std::vector<u8> audio = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x06, 0x01, 0x01};
    const std::vector<u8> proxy = {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70};
    const std::vector<u8> icon = {0x42, 0x4D, 0x01, 0x00};
    const std::string clip_xml = "<clip id=\"0001AB\"/>\n";

    write_binary(source_root / "CONTENTS" / "VIDEO" / "0001AB.MXF", video);
    write_binary(source_root / "CONTENTS" / "AUDIO" / "0001AB00.MXF", audio);
    write_binary(source_root / "CONTENTS" / "PROXY" / "0001AB.MP4", proxy);
    write_binary(source_root / "CONTENTS" / "ICON" / "0001AB.BMP", icon);
    write_text(source_root / "CONTENTS" / "CLIP" / "0001AB.XML", clip_xml);
    write_text(source_root / "LASTCLIP.TXT", "0001AB\n");

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_P2_PACKAGE";
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_P2_PACKAGE", "PRIMARY"));

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("p2 package ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::PanasonicP2,
            "expected P2 package layout");
    require(result.plan.volume.clip_count == 1, "expected one P2 clip package");
    require(result.assets.size() == 1, "expected one P2 asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.volume_layout == "panasonic_p2", "expected registered P2 asset layout");
    require(asset.media_class == "video", "expected P2 asset to use video primary media");
    require(asset.clip_name == "0001AB", "unexpected P2 clip name");
    require(asset.source_relative_path == "CONTENTS/VIDEO/0001AB.MXF", "unexpected P2 primary source path");
    require(asset.primary_paths.size() == 1, "expected one primary P2 path");
    require(asset.companion_paths.size() == 4, "expected four P2 companion members");
    require(asset.primary_paths[0] == "CONTENTS/VIDEO/0001AB.MXF", "unexpected P2 primary member");
    require_path_present(asset.companion_paths,
                         "CONTENTS/AUDIO/0001AB00.MXF",
                         "missing P2 audio companion");
    require_path_present(asset.companion_paths,
                         "CONTENTS/CLIP/0001AB.XML",
                         "missing P2 clip metadata companion");
    require_path_present(asset.companion_paths,
                         "CONTENTS/ICON/0001AB.BMP",
                         "missing P2 icon companion");
    require_path_present(asset.companion_paths,
                         "CONTENTS/PROXY/0001AB.MP4",
                         "missing P2 proxy companion");
    require(asset.primary_media_bytes == static_cast<i64>(video.size()), "unexpected P2 primary bytes");
    require(asset.package_bytes == static_cast<i64>(video.size() + audio.size() + proxy.size() +
                                                    icon.size() + clip_xml.size()),
            "unexpected P2 package bytes");
    require(asset.package_checksum != asset.primary_media_checksum,
            "expected P2 package checksum to include companion members");
    require(asset.asset_path == hola::path::normalize(
                (root / "clones" / "INGEST_P2_PACKAGE" / "CONTENTS" / "VIDEO" / "0001AB.MXF").generic_string()),
            "unexpected cloned P2 asset path");

    fs::remove_all(root, ec);
}

void assert_p2_same_clip_names_stay_separate_across_packages() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_p2_boundaries";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "cards";

    write_binary(source_root / "SHOOT_A" / "CARD_A" / "CONTENTS" / "VIDEO" / "0001AB.MXF",
                 {0x06, 0x0E, 0x2B, 0x34});
    write_binary(source_root / "SHOOT_A" / "CARD_A" / "CONTENTS" / "AUDIO" / "0001AB00.MXF",
                 {0x01, 0x02, 0x03, 0x04});
    write_text(source_root / "SHOOT_A" / "CARD_A" / "CONTENTS" / "CLIP" / "0001AB.XML", "<clip/>\n");
    write_text(source_root / "SHOOT_A" / "CARD_A" / "LASTCLIP.TXT", "0001AB\n");

    write_binary(source_root / "SHOOT_B" / "CARD_B" / "CONTENTS" / "VIDEO" / "0001AB.MXF",
                 {0x06, 0x0E, 0x2B, 0x35});
    write_text(source_root / "SHOOT_B" / "CARD_B" / "CONTENTS" / "CLIP" / "0001AB.XML", "<clip/>\n");
    write_text(source_root / "SHOOT_B" / "CARD_B" / "LASTCLIP.TXT", "0001AB\n");

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_P2_BOUNDARIES";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_P2_BOUNDARIES", "PRIMARY"));

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("p2 boundary ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.clip_count == 2, "expected two P2 clip packages");
    require(result.assets.size() == 2, "expected two P2 assets");

    const CardIngestAssetRecord* shoot_a_asset = nullptr;
    const CardIngestAssetRecord* shoot_b_asset = nullptr;
    for (const auto& asset : result.assets) {
        if (asset.source_relative_path == "SHOOT_A/CARD_A/CONTENTS/VIDEO/0001AB.MXF") {
            shoot_a_asset = &asset;
        } else if (asset.source_relative_path == "SHOOT_B/CARD_B/CONTENTS/VIDEO/0001AB.MXF") {
            shoot_b_asset = &asset;
        }
    }

    require(shoot_a_asset != nullptr, "missing SHOOT_A P2 asset");
    require(shoot_b_asset != nullptr, "missing SHOOT_B P2 asset");
    require(shoot_a_asset->logical_clip_id != shoot_b_asset->logical_clip_id,
            "same-name P2 clips in different packages must stay distinct");
    require(shoot_a_asset->primary_paths.size() == 1, "unexpected SHOOT_A primary count");
    require(shoot_b_asset->primary_paths.size() == 1, "unexpected SHOOT_B primary count");
    require(shoot_a_asset->companion_paths.size() == 2, "unexpected SHOOT_A companion count");
    require(shoot_b_asset->companion_paths.size() == 1, "unexpected SHOOT_B companion count");
    require_path_present(shoot_a_asset->companion_paths,
                         "SHOOT_A/CARD_A/CONTENTS/AUDIO/0001AB00.MXF",
                         "missing SHOOT_A audio companion");
    require_path_present(shoot_a_asset->companion_paths,
                         "SHOOT_A/CARD_A/CONTENTS/CLIP/0001AB.XML",
                         "missing SHOOT_A clip companion");
    require_path_present(shoot_b_asset->companion_paths,
                         "SHOOT_B/CARD_B/CONTENTS/CLIP/0001AB.XML",
                         "missing SHOOT_B clip companion");

    fs::remove_all(root, ec);
}

void assert_xdcam_package_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_xdcam_package";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "xdcam_card";
    const std::vector<u8> clip = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01};
    const std::string sub_xml = "<subclip id=\"C0001\"/>\n";
    const std::string clip_metadata_xml = "<metadata clip=\"C0001\"/>\n";

    write_binary(source_root / "XDROOT" / "CLIP" / "C0001.MXF", clip);
    write_text(source_root / "XDROOT" / "CLIP" / "C0001M01.XML", clip_metadata_xml);
    write_text(source_root / "XDROOT" / "SUB" / "C0001.XML", sub_xml);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_XDCAM_PACKAGE";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_XDCAM_PACKAGE", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("xdcam package ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets_registered, "expected XDCAM assets to register");
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected XDCAM package to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected XDCAM package layout");
    require(std::find(result.plan.volume.detected_markers.begin(),
                      result.plan.volume.detected_markers.end(),
                      "XDROOT/CLIP") != result.plan.volume.detected_markers.end(),
            "expected XDCAM markers to include XDROOT/CLIP");
    require(result.plan.volume.clip_count == 1, "expected one XDCAM clip package");
    require(result.plan.volume.sidecar_file_count == 2, "expected two XDCAM companion members");
    require(result.plan.volume.clips.size() == 1, "unexpected XDCAM planned clip count");
    require(result.assets.size() == 1, "expected one XDCAM asset");
    require(registry.size() == 1, "expected one XDCAM registry asset");

    const media_fmt::VolumeClipCandidate& planned_clip = result.plan.volume.clips[0];
    require(planned_clip.clip_name == "C0001", "unexpected XDCAM planned clip name");
    require(planned_clip.primary_paths.size() == 1, "expected one XDCAM planned primary path");
    require(planned_clip.companion_paths.size() == 2, "expected two XDCAM planned companion paths");
    require(planned_clip.primary_paths[0] == "XDROOT/CLIP/C0001.MXF",
            "unexpected XDCAM planned primary member");
    require_path_present(planned_clip.companion_paths,
                         "XDROOT/SUB/C0001.XML",
                         "missing XDCAM planned sub companion");
    require_path_present(planned_clip.companion_paths,
                         "XDROOT/CLIP/C0001M01.XML",
                         "missing XDCAM planned clip metadata companion");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.volume_layout == "sony_xdcam", "expected registered XDCAM asset layout");
    require(asset.media_class == "video", "expected XDCAM asset to use video primary media");
    require(asset.clip_name == "C0001", "unexpected XDCAM clip name");
    require(asset.source_relative_path == "XDROOT/CLIP/C0001.MXF",
            "unexpected XDCAM primary source path");
    require(asset.primary_paths.size() == 1, "expected one XDCAM primary path");
    require(asset.companion_paths.size() == 2, "expected two XDCAM companion paths");
    require(asset.asset_primary_paths.size() == 1, "expected one resolved XDCAM primary path");
    require(asset.asset_companion_paths.size() == 2, "expected two resolved XDCAM companion paths");
    require(asset.primary_paths[0] == "XDROOT/CLIP/C0001.MXF",
            "unexpected XDCAM primary member");
    require_path_present(asset.companion_paths,
                         "XDROOT/SUB/C0001.XML",
                         "missing XDCAM sub companion");
    require_path_present(asset.companion_paths,
                         "XDROOT/CLIP/C0001M01.XML",
                         "missing XDCAM clip metadata companion");
    require(asset.primary_media_bytes == static_cast<i64>(clip.size()),
            "unexpected XDCAM primary bytes");
    require(asset.package_bytes == static_cast<i64>(clip.size() + sub_xml.size() + clip_metadata_xml.size()),
            "unexpected XDCAM package bytes");
    require(!asset.primary_media_checksum.empty(), "missing XDCAM primary checksum");
    require(!asset.package_checksum.empty(), "missing XDCAM package checksum");
    require(asset.package_checksum != asset.primary_media_checksum,
            "expected XDCAM package checksum to include companion members");
    require(asset.asset_path == hola::path::normalize(
                (root / "clones" / "INGEST_XDCAM_PACKAGE" / "XDROOT" / "CLIP" / "C0001.MXF").generic_string()),
            "unexpected cloned XDCAM asset path");
    require(asset.asset_primary_paths[0] == asset.asset_path,
            "unexpected resolved XDCAM primary member");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_XDCAM_PACKAGE" / "XDROOT" / "SUB" / "C0001.XML")
                                 .generic_string()),
                         "missing resolved XDCAM sub companion");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_XDCAM_PACKAGE" / "XDROOT" / "CLIP" / "C0001M01.XML")
                                 .generic_string()),
                         "missing resolved XDCAM clip metadata companion");
    require(asset.asset.checksum == asset.package_checksum,
            "expected XDCAM registered checksum to use package checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "expected XDCAM registered size to use package bytes");
    require(asset.asset.source_path == asset.asset_path,
            "expected XDCAM registered path to use cloned primary");
    require(asset.asset.media_type == "video", "expected XDCAM registered media type");

    const AssetInfo* registered = registry.find(asset.asset_id);
    require(registered != nullptr, "missing XDCAM registry asset");
    require(registered->source_path == asset.asset_path, "unexpected XDCAM registry source path");
    require(registered->checksum == asset.package_checksum, "unexpected XDCAM registry checksum");
    require(registered->file_size == asset.package_bytes, "unexpected XDCAM registry file size");
    require(registered->media_type == "video", "unexpected XDCAM registry media type");

    require(fs::exists(root / "clones" / "INGEST_XDCAM_PACKAGE" / "XDROOT" / "CLIP" / "C0001.MXF"),
            "missing cloned XDCAM primary file");
    require(fs::exists(root / "clones" / "INGEST_XDCAM_PACKAGE" / "XDROOT" / "SUB" / "C0001.XML"),
            "missing cloned XDCAM sub file");
    require(fs::exists(root / "clones" / "INGEST_XDCAM_PACKAGE" / "XDROOT" / "CLIP" / "C0001M01.XML"),
            "missing cloned XDCAM clip metadata file");

    fs::remove_all(root, ec);
}

void assert_canon_xf_package_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_canon_xf_package";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "canon_xf_card";
    const std::vector<u8> clip = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01};
    const std::string clip_metadata_xml = "<metadata clip=\"AA0001\"/>\n";
    const std::vector<u8> clip_index = {'C', 'I', 'F', 0x01};

    write_binary(source_root / "CONTENTS" / "CLIPS001" / "AA0001.MXF", clip);
    write_text(source_root / "CONTENTS" / "CLIPS001" / "AA0001.XML", clip_metadata_xml);
    write_binary(source_root / "CONTENTS" / "CLIPS001" / "AA0001.CIF", clip_index);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_CANON_XF_PACKAGE";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_CANON_XF_PACKAGE", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("canon xf package ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets_registered, "expected Canon XF assets to register");
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected Canon XF package to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::CanonXf,
            "expected Canon XF package layout");
    require(std::find(result.plan.volume.detected_markers.begin(),
                      result.plan.volume.detected_markers.end(),
                      "CONTENTS/CLIPS001") != result.plan.volume.detected_markers.end(),
            "expected Canon XF markers to include CONTENTS/CLIPS001");
    require(result.plan.volume.clip_count == 1, "expected one Canon XF clip package");
    require(result.plan.volume.sidecar_file_count == 2, "expected two Canon XF companion members");
    require(result.plan.volume.clips.size() == 1, "unexpected Canon XF planned clip count");
    require(result.assets.size() == 1, "expected one Canon XF asset");
    require(registry.size() == 1, "expected one Canon XF registry asset");

    const media_fmt::VolumeClipCandidate& planned_clip = result.plan.volume.clips[0];
    require(planned_clip.clip_name == "AA0001", "unexpected Canon XF planned clip name");
    require(planned_clip.primary_paths.size() == 1, "expected one Canon XF planned primary path");
    require(planned_clip.companion_paths.size() == 2, "expected two Canon XF planned companion paths");
    require(planned_clip.primary_paths[0] == "CONTENTS/CLIPS001/AA0001.MXF",
            "unexpected Canon XF planned primary member");
    require_path_present(planned_clip.companion_paths,
                         "CONTENTS/CLIPS001/AA0001.XML",
                         "missing Canon XF planned clip metadata companion");
    require_path_present(planned_clip.companion_paths,
                         "CONTENTS/CLIPS001/AA0001.CIF",
                         "missing Canon XF planned clip index companion");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.volume_layout == "canon_xf", "expected registered Canon XF asset layout");
    require(asset.media_class == "video", "expected Canon XF asset to use video primary media");
    require(asset.clip_name == "AA0001", "unexpected Canon XF clip name");
    require(asset.source_relative_path == "CONTENTS/CLIPS001/AA0001.MXF",
            "unexpected Canon XF primary source path");
    require(asset.primary_paths.size() == 1, "expected one Canon XF primary path");
    require(asset.companion_paths.size() == 2, "expected two Canon XF companion paths");
    require(asset.asset_primary_paths.size() == 1, "expected one resolved Canon XF primary path");
    require(asset.asset_companion_paths.size() == 2, "expected two resolved Canon XF companion paths");
    require(asset.primary_paths[0] == "CONTENTS/CLIPS001/AA0001.MXF",
            "unexpected Canon XF primary member");
    require_path_present(asset.companion_paths,
                         "CONTENTS/CLIPS001/AA0001.XML",
                         "missing Canon XF clip metadata companion");
    require_path_present(asset.companion_paths,
                         "CONTENTS/CLIPS001/AA0001.CIF",
                         "missing Canon XF clip index companion");
    require(asset.primary_media_bytes == static_cast<i64>(clip.size()),
            "unexpected Canon XF primary bytes");
    require(asset.package_bytes == static_cast<i64>(clip.size() + clip_metadata_xml.size() + clip_index.size()),
            "unexpected Canon XF package bytes");
    require(!asset.primary_media_checksum.empty(), "missing Canon XF primary checksum");
    require(!asset.package_checksum.empty(), "missing Canon XF package checksum");
    require(asset.package_checksum != asset.primary_media_checksum,
            "expected Canon XF package checksum to include companion members");
    require(asset.asset_path == hola::path::normalize(
                (root / "clones" / "INGEST_CANON_XF_PACKAGE" / "CONTENTS" / "CLIPS001" / "AA0001.MXF")
                    .generic_string()),
            "unexpected cloned Canon XF asset path");
    require(asset.asset_primary_paths[0] == asset.asset_path,
            "unexpected resolved Canon XF primary member");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_CANON_XF_PACKAGE" / "CONTENTS" / "CLIPS001" /
                              "AA0001.XML")
                                 .generic_string()),
                         "missing resolved Canon XF clip metadata companion");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_CANON_XF_PACKAGE" / "CONTENTS" / "CLIPS001" /
                              "AA0001.CIF")
                                 .generic_string()),
                         "missing resolved Canon XF clip index companion");
    require(asset.asset.checksum == asset.package_checksum,
            "expected Canon XF registered checksum to use package checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "expected Canon XF registered size to use package bytes");
    require(asset.asset.source_path == asset.asset_path,
            "expected Canon XF registered path to use cloned primary");
    require(asset.asset.media_type == "video", "expected Canon XF registered media type");

    const AssetInfo* registered = registry.find(asset.asset_id);
    require(registered != nullptr, "missing Canon XF registry asset");
    require(registered->source_path == asset.asset_path, "unexpected Canon XF registry source path");
    require(registered->checksum == asset.package_checksum, "unexpected Canon XF registry checksum");
    require(registered->file_size == asset.package_bytes, "unexpected Canon XF registry file size");
    require(registered->media_type == "video", "unexpected Canon XF registry media type");

    require(fs::exists(root / "clones" / "INGEST_CANON_XF_PACKAGE" / "CONTENTS" / "CLIPS001" / "AA0001.MXF"),
            "missing cloned Canon XF primary file");
    require(fs::exists(root / "clones" / "INGEST_CANON_XF_PACKAGE" / "CONTENTS" / "CLIPS001" / "AA0001.XML"),
            "missing cloned Canon XF clip metadata file");
    require(fs::exists(root / "clones" / "INGEST_CANON_XF_PACKAGE" / "CONTENTS" / "CLIPS001" / "AA0001.CIF"),
            "missing cloned Canon XF clip index file");

    fs::remove_all(root, ec);
}

void assert_sony_bpav_clpr_package_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_sony_bpav_clpr";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "bpav_card";
    const std::vector<u8> clip = {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70};
    const std::vector<u8> clip_index = {'S', 'M', 'I', 0x01};
    const std::string clip_metadata_xml = "<metadata clip=\"C0001_01\"/>\n";
    const std::string clip_xmp = "<xmp clip=\"C0001_01\"/>\n";
    const std::vector<u8> clip_bim = {'B', 'I', 'M', 0x01};
    const std::vector<u8> clip_ppn = {'P', 'P', 'N', 0x01};

    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.MP4", clip);
    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.SMI", clip_index);
    write_text(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XML", clip_metadata_xml);
    write_text(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XMP", clip_xmp);
    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01R01.BIM", clip_bim);
    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01I01.PPN", clip_ppn);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SONY_BPAV_CLPR";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_SONY_BPAV_CLPR", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("sony bpav clpr ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets_registered, "expected Sony BPAV/CLPR assets to register");
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected Sony BPAV/CLPR package to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected Sony BPAV/CLPR package layout to reuse sony_xdcam");
    require(std::find(result.plan.volume.detected_markers.begin(),
                      result.plan.volume.detected_markers.end(),
                      "BPAV/CLPR") != result.plan.volume.detected_markers.end(),
            "expected Sony BPAV/CLPR markers to include BPAV/CLPR");
    require(result.plan.volume.clip_count == 1, "expected one Sony BPAV/CLPR clip package");
    require(result.plan.volume.sidecar_file_count == 5,
            "expected five Sony BPAV/CLPR companion members");
    require(result.assets.size() == 1, "expected one Sony BPAV/CLPR asset");
    require(registry.size() == 1, "expected one Sony BPAV/CLPR registry asset");

    const media_fmt::VolumeClipCandidate& planned_clip = result.plan.volume.clips[0];
    require(planned_clip.clip_name == "C0001_01", "unexpected Sony BPAV/CLPR planned clip name");
    require(planned_clip.primary_paths.size() == 1, "expected one Sony BPAV/CLPR planned primary path");
    require(planned_clip.companion_paths.size() == 5,
            "expected five Sony BPAV/CLPR planned companion paths");
    require(planned_clip.primary_paths[0] == "BPAV/CLPR/C0001_01/C0001_01.MP4",
            "unexpected Sony BPAV/CLPR planned primary member");
    require_path_present(planned_clip.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01.SMI",
                         "missing Sony BPAV/CLPR planned clip index companion");
    require_path_present(planned_clip.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01M01.XML",
                         "missing Sony BPAV/CLPR planned clip metadata companion");
    require_path_present(planned_clip.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01M01.XMP",
                         "missing Sony BPAV/CLPR planned xmp companion");
    require_path_present(planned_clip.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01R01.BIM",
                         "missing Sony BPAV/CLPR planned bim companion");
    require_path_present(planned_clip.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01I01.PPN",
                         "missing Sony BPAV/CLPR planned ppn companion");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.volume_layout == "sony_xdcam",
            "expected registered Sony BPAV/CLPR asset layout to reuse sony_xdcam");
    require(asset.media_class == "video", "expected Sony BPAV/CLPR asset to use video primary media");
    require(asset.clip_name == "C0001_01", "unexpected Sony BPAV/CLPR clip name");
    require(asset.source_relative_path == "BPAV/CLPR/C0001_01/C0001_01.MP4",
            "unexpected Sony BPAV/CLPR primary source path");
    require(asset.primary_paths.size() == 1, "expected one Sony BPAV/CLPR primary path");
    require(asset.companion_paths.size() == 5, "expected five Sony BPAV/CLPR companion paths");
    require(asset.asset_primary_paths.size() == 1, "expected one resolved Sony BPAV/CLPR primary path");
    require(asset.asset_companion_paths.size() == 5,
            "expected five resolved Sony BPAV/CLPR companion paths");
    require(asset.primary_paths[0] == "BPAV/CLPR/C0001_01/C0001_01.MP4",
            "unexpected Sony BPAV/CLPR primary member");
    require_path_present(asset.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01.SMI",
                         "missing Sony BPAV/CLPR clip index companion");
    require_path_present(asset.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01M01.XML",
                         "missing Sony BPAV/CLPR clip metadata companion");
    require_path_present(asset.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01M01.XMP",
                         "missing Sony BPAV/CLPR xmp companion");
    require_path_present(asset.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01R01.BIM",
                         "missing Sony BPAV/CLPR bim companion");
    require_path_present(asset.companion_paths,
                         "BPAV/CLPR/C0001_01/C0001_01I01.PPN",
                         "missing Sony BPAV/CLPR ppn companion");
    require(asset.primary_media_bytes == static_cast<i64>(clip.size()),
            "unexpected Sony BPAV/CLPR primary bytes");
    require(asset.package_bytes == static_cast<i64>(clip.size() + clip_index.size() +
                                                    clip_metadata_xml.size() + clip_xmp.size() +
                                                    clip_bim.size() + clip_ppn.size()),
            "unexpected Sony BPAV/CLPR package bytes");
    require(asset.package_checksum != asset.primary_media_checksum,
            "expected Sony BPAV/CLPR package checksum to include companion members");
    require(asset.asset_path == hola::path::normalize(
                (root / "clones" / "INGEST_SONY_BPAV_CLPR" / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.MP4")
                    .generic_string()),
            "unexpected cloned Sony BPAV/CLPR asset path");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_SONY_BPAV_CLPR" / "BPAV" / "CLPR" / "C0001_01" /
                              "C0001_01.SMI")
                                 .generic_string()),
                         "missing resolved Sony BPAV/CLPR clip index companion");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_SONY_BPAV_CLPR" / "BPAV" / "CLPR" / "C0001_01" /
                              "C0001_01M01.XML")
                                 .generic_string()),
                         "missing resolved Sony BPAV/CLPR clip metadata companion");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_SONY_BPAV_CLPR" / "BPAV" / "CLPR" / "C0001_01" /
                              "C0001_01M01.XMP")
                                 .generic_string()),
                         "missing resolved Sony BPAV/CLPR xmp companion");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_SONY_BPAV_CLPR" / "BPAV" / "CLPR" / "C0001_01" /
                              "C0001_01R01.BIM")
                                 .generic_string()),
                         "missing resolved Sony BPAV/CLPR bim companion");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_SONY_BPAV_CLPR" / "BPAV" / "CLPR" / "C0001_01" /
                              "C0001_01I01.PPN")
                                 .generic_string()),
                         "missing resolved Sony BPAV/CLPR ppn companion");

    fs::remove_all(root, ec);
}

void assert_sony_bpav_top_level_metadata_preserved_outside_clip_assets() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_sony_bpav_top_level_metadata";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "bpav_card";
    const std::vector<u8> clip = {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70};
    const std::vector<u8> clip_index = {'S', 'M', 'I', 0x01};
    const std::string clip_metadata_xml = "<metadata clip=\"C0001_01\"/>\n";
    const std::string clip_xmp = "<xmp clip=\"C0001_01\"/>\n";
    const std::vector<u8> clip_bim = {'B', 'I', 'M', 0x01};
    const std::vector<u8> clip_ppn = {'P', 'P', 'N', 0x01};
    const std::string media_profile = "<mediapro profile=\"BPAV\"/>\n";

    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.MP4", clip);
    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01.SMI", clip_index);
    write_text(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XML", clip_metadata_xml);
    write_text(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01M01.XMP", clip_xmp);
    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01R01.BIM", clip_bim);
    write_binary(source_root / "BPAV" / "CLPR" / "C0001_01" / "C0001_01I01.PPN", clip_ppn);
    write_text(source_root / "BPAV" / "MEDIAPRO.XML", media_profile);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SONY_BPAV_TOP_LEVEL_METADATA";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_SONY_BPAV_TOP_LEVEL_METADATA", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("sony bpav top-level metadata ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::SonyXdcam,
            "expected Sony BPAV top-level metadata package layout to reuse sony_xdcam");
    require(result.plan.volume.sidecar_file_count == 5,
            "expected only clip-local Sony BPAV companions to count as sidecars");
    require(!has_issue_code(result.plan.volume, media_fmt::VolumeIssueCode::OrphanCompanionGroup),
            "BPAV top-level metadata should not report an orphan companion issue");
    require(result.plan.volume.clips.size() == 1, "expected one Sony BPAV clip package");

    const media_fmt::VolumeClipCandidate& planned_clip = result.plan.volume.clips[0];
    require(planned_clip.companion_paths.size() == 5,
            "expected five clip-local Sony BPAV planned companion paths");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "BPAV/MEDIAPRO.XML") == planned_clip.companion_paths.end(),
            "BPAV top-level metadata must not attach to the planned clip package");

    require(result.assets.size() == 1, "expected one Sony BPAV asset");
    require(registry.size() == 1, "expected one Sony BPAV registry asset");
    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.companion_paths.size() == 5,
            "expected five clip-local Sony BPAV registered companion paths");
    require(asset.asset_companion_paths.size() == 5,
            "expected five resolved clip-local Sony BPAV companion paths");
    require(std::find(asset.companion_paths.begin(),
                      asset.companion_paths.end(),
                      "BPAV/MEDIAPRO.XML") == asset.companion_paths.end(),
            "BPAV top-level metadata must not attach to the registered asset");
    require(asset.package_bytes == static_cast<i64>(clip.size() + clip_index.size() +
                                                    clip_metadata_xml.size() + clip_xmp.size() +
                                                    clip_bim.size() + clip_ppn.size()),
            "BPAV top-level metadata must not change clip package bytes");

    const CardIngestFileResult* preserved_file = find_file_result(result.files, "BPAV/MEDIAPRO.XML");
    require(preserved_file != nullptr, "expected preserved BPAV top-level metadata file result");
    require(!preserved_file->is_media, "BPAV top-level metadata should stay non-media");
    require(preserved_file->file_size == static_cast<i64>(media_profile.size()),
            "unexpected BPAV top-level metadata file size");
    require(preserved_file->clones.size() == 1, "expected one clone record for preserved BPAV metadata");

    const media_fmt::VolumeFileEntry* preserved_entry = find_volume_entry(result.plan.volume, "BPAV/MEDIAPRO.XML");
    require(preserved_entry != nullptr, "expected BPAV top-level metadata to remain in volume entries");
    require(!preserved_entry->is_directory, "BPAV top-level metadata entry should be a file");
    require(!preserved_entry->is_media, "BPAV top-level metadata entry should remain non-media");
    require(preserved_entry->size == static_cast<i64>(media_profile.size()),
            "unexpected BPAV top-level metadata entry size");

    const fs::path cloned_metadata =
        root / "clones" / "INGEST_SONY_BPAV_TOP_LEVEL_METADATA" / "BPAV" / "MEDIAPRO.XML";
    require(fs::exists(cloned_metadata), "expected cloned BPAV top-level metadata file");

    IngestSessionRecord session = IngestSession::build(result);
    const std::string session_json = IngestSession::json(session);
    const std::string expected_entry_shape =
        std::string("\"relative_path\":\"BPAV/MEDIAPRO.XML\","
                    "\"normalized_relative_path\":\"BPAV/MEDIAPRO.XML\","
                    "\"size\":") + std::to_string(media_profile.size()) +
        ",\"is_directory\":false,\"is_hidden\":false,\"is_symlink\":false,\"is_media\":false";
    require(count_occurrences(session_json, expected_entry_shape) == 1,
            "expected session report to preserve the BPAV top-level metadata entry exactly once");

    fs::remove_all(root, ec);
}

void assert_canon_xf_top_level_metadata_preserved_outside_clip_assets() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_canon_xf_top_level_metadata";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "canon_xf_card";
    const std::vector<u8> clip = {0x06, 0x0E, 0x2B, 0x34, 0x02, 0x05, 0x01, 0x01};
    const std::string clip_metadata_xml = "<clip metadata=\"AA0001\"/>\n";
    const std::vector<u8> clip_index = {'C', 'I', 'F', 0x01};
    const std::string card_metadata = "<card metadata=\"canon_xf\"/>\n";

    write_binary(source_root / "CONTENTS" / "CLIPS001" / "AA0001.MXF", clip);
    write_text(source_root / "CONTENTS" / "CLIPS001" / "AA0001.XML", clip_metadata_xml);
    write_binary(source_root / "CONTENTS" / "CLIPS001" / "AA0001.CIF", clip_index);
    write_text(source_root / "CONTENTS" / "CARDMETA.XML", card_metadata);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_CANON_XF_TOP_LEVEL_METADATA";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_CANON_XF_TOP_LEVEL_METADATA", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("canon xf top-level metadata ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::CanonXf,
            "expected Canon XF top-level metadata package layout");
    require(result.plan.volume.sidecar_file_count == 2,
            "expected only clip-local Canon XF companions to count as sidecars");
    require(!has_issue_code(result.plan.volume, media_fmt::VolumeIssueCode::OrphanCompanionGroup),
            "Canon XF top-level metadata should not report an orphan companion issue");
    require(result.plan.volume.clips.size() == 1, "expected one Canon XF clip package");

    const media_fmt::VolumeClipCandidate& planned_clip = result.plan.volume.clips[0];
    require(planned_clip.companion_paths.size() == 2,
            "expected two clip-local Canon XF planned companion paths");
    require(std::find(planned_clip.companion_paths.begin(),
                      planned_clip.companion_paths.end(),
                      "CONTENTS/CARDMETA.XML") == planned_clip.companion_paths.end(),
            "Canon XF top-level metadata must not attach to the planned clip package");

    require(result.assets.size() == 1, "expected one Canon XF asset");
    require(registry.size() == 1, "expected one Canon XF registry asset");
    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.companion_paths.size() == 2,
            "expected two clip-local Canon XF registered companion paths");
    require(asset.asset_companion_paths.size() == 2,
            "expected two resolved clip-local Canon XF companion paths");
    require(std::find(asset.companion_paths.begin(),
                      asset.companion_paths.end(),
                      "CONTENTS/CARDMETA.XML") == asset.companion_paths.end(),
            "Canon XF top-level metadata must not attach to the registered asset");
    require(asset.package_bytes == static_cast<i64>(clip.size() + clip_metadata_xml.size() + clip_index.size()),
            "Canon XF top-level metadata must not change clip package bytes");

    const CardIngestFileResult* preserved_file = find_file_result(result.files, "CONTENTS/CARDMETA.XML");
    require(preserved_file != nullptr, "expected preserved Canon XF top-level metadata file result");
    require(!preserved_file->is_media, "Canon XF top-level metadata should stay non-media");
    require(preserved_file->file_size == static_cast<i64>(card_metadata.size()),
            "unexpected Canon XF top-level metadata file size");
    require(preserved_file->clones.size() == 1,
            "expected one clone record for preserved Canon XF metadata");

    const media_fmt::VolumeFileEntry* preserved_entry =
        find_volume_entry(result.plan.volume, "CONTENTS/CARDMETA.XML");
    require(preserved_entry != nullptr, "expected Canon XF top-level metadata to remain in volume entries");
    require(!preserved_entry->is_directory, "Canon XF top-level metadata entry should be a file");
    require(!preserved_entry->is_media, "Canon XF top-level metadata entry should remain non-media");
    require(preserved_entry->size == static_cast<i64>(card_metadata.size()),
            "unexpected Canon XF top-level metadata entry size");

    const fs::path cloned_metadata =
        root / "clones" / "INGEST_CANON_XF_TOP_LEVEL_METADATA" / "CONTENTS" / "CARDMETA.XML";
    require(fs::exists(cloned_metadata), "expected cloned Canon XF top-level metadata file");

    IngestSessionRecord session = IngestSession::build(result);
    const std::string session_json = IngestSession::json(session);
    const std::string expected_entry_shape =
        std::string("\"relative_path\":\"CONTENTS/CARDMETA.XML\","
                    "\"normalized_relative_path\":\"CONTENTS/CARDMETA.XML\","
                    "\"size\":") + std::to_string(card_metadata.size()) +
        ",\"is_directory\":false,\"is_hidden\":false,\"is_symlink\":false,\"is_media\":false";
    require(count_occurrences(session_json, expected_entry_shape) == 1,
            "expected session report to preserve the Canon XF top-level metadata entry exactly once");

    fs::remove_all(root, ec);
}

void assert_avchd_package_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_avchd_package";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "avchd_card";
    const std::vector<u8> stream = {0x47, 0x40, 0x11, 0x10, 0x00, 0x00, 0xB0, 0x0D};
    const std::string clipinfo = "<clipinfo id=\"00000\"/>\n";
    const std::string playlist = "<playlist id=\"00000\"/>\n";

    write_binary(source_root / "PRIVATE" / "AVCHD" / "BDMV" / "STREAM" / "00000.MTS", stream);
    write_text(source_root / "PRIVATE" / "AVCHD" / "BDMV" / "CLIPINF" / "00000.CPI", clipinfo);
    write_text(source_root / "PRIVATE" / "AVCHD" / "BDMV" / "PLAYLIST" / "00000.MPL", playlist);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_AVCHD_PACKAGE";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_AVCHD_PACKAGE", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("avchd package ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets_registered, "expected AVCHD assets to register");
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected AVCHD package to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::Avchd,
            "expected AVCHD package layout");
    require(std::find(result.plan.volume.detected_markers.begin(),
                      result.plan.volume.detected_markers.end(),
                      "PRIVATE/AVCHD/BDMV/STREAM") != result.plan.volume.detected_markers.end(),
            "expected AVCHD markers to include PRIVATE/AVCHD/BDMV/STREAM");
    require(result.plan.volume.clip_count == 1, "expected one AVCHD clip package");
    require(result.plan.volume.sidecar_file_count == 2, "expected two AVCHD companion members");
    require(result.assets.size() == 1, "expected one AVCHD asset");
    require(registry.size() == 1, "expected one AVCHD registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.volume_layout == "avchd", "expected registered AVCHD asset layout");
    require(asset.media_class == "video", "expected AVCHD asset to use video primary media");
    require(asset.clip_name == "00000", "unexpected AVCHD clip name");
    require(asset.source_relative_path == "PRIVATE/AVCHD/BDMV/STREAM/00000.MTS",
            "unexpected AVCHD primary source path");
    require(asset.primary_paths.size() == 1, "expected one AVCHD primary path");
    require(asset.companion_paths.size() == 2, "expected two AVCHD companion paths");
    require(asset.asset_primary_paths.size() == 1, "expected one resolved AVCHD primary path");
    require(asset.asset_companion_paths.size() == 2, "expected two resolved AVCHD companion paths");
    require(asset.primary_paths[0] == "PRIVATE/AVCHD/BDMV/STREAM/00000.MTS",
            "unexpected AVCHD primary member");
    require_path_present(asset.companion_paths,
                         "PRIVATE/AVCHD/BDMV/CLIPINF/00000.CPI",
                         "missing AVCHD clipinfo companion");
    require_path_present(asset.companion_paths,
                         "PRIVATE/AVCHD/BDMV/PLAYLIST/00000.MPL",
                         "missing AVCHD playlist companion");
    require(asset.primary_media_bytes == static_cast<i64>(stream.size()), "unexpected AVCHD primary bytes");
    require(asset.package_bytes == static_cast<i64>(stream.size() + clipinfo.size() + playlist.size()),
            "unexpected AVCHD package bytes");
    require(!asset.primary_media_checksum.empty(), "missing AVCHD primary checksum");
    require(!asset.package_checksum.empty(), "missing AVCHD package checksum");
    require(asset.package_checksum != asset.primary_media_checksum,
            "expected AVCHD package checksum to include companion members");
    require(asset.asset_path == hola::path::normalize(
                (root / "clones" / "INGEST_AVCHD_PACKAGE" / "PRIVATE" / "AVCHD" / "BDMV" / "STREAM" / "00000.MTS")
                    .generic_string()),
            "unexpected cloned AVCHD asset path");
    require(asset.asset_primary_paths[0] == asset.asset_path,
            "unexpected resolved AVCHD primary member");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_AVCHD_PACKAGE" / "PRIVATE" / "AVCHD" / "BDMV" / "CLIPINF" /
                              "00000.CPI")
                                 .generic_string()),
                         "missing resolved AVCHD clipinfo companion");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_AVCHD_PACKAGE" / "PRIVATE" / "AVCHD" / "BDMV" / "PLAYLIST" /
                              "00000.MPL")
                                 .generic_string()),
                         "missing resolved AVCHD playlist companion");
    require(asset.asset.checksum == asset.package_checksum,
            "expected AVCHD registered checksum to use package checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "expected AVCHD registered size to use package bytes");
    require(asset.asset.source_path == asset.asset_path,
            "expected AVCHD registered path to use cloned primary");
    require(asset.asset.media_type == "video", "expected AVCHD registered media type");

    const AssetInfo* registered = registry.find(asset.asset_id);
    require(registered != nullptr, "missing AVCHD registry asset");
    require(registered->source_path == asset.asset_path, "unexpected AVCHD registry source path");
    require(registered->checksum == asset.package_checksum, "unexpected AVCHD registry checksum");
    require(registered->file_size == asset.package_bytes, "unexpected AVCHD registry file size");
    require(registered->media_type == "video", "unexpected AVCHD registry media type");

    require(fs::exists(root / "clones" / "INGEST_AVCHD_PACKAGE" / "PRIVATE" / "AVCHD" / "BDMV" / "STREAM" / "00000.MTS"),
            "missing cloned AVCHD primary file");
    require(fs::exists(root / "clones" / "INGEST_AVCHD_PACKAGE" / "PRIVATE" / "AVCHD" / "BDMV" / "CLIPINF" / "00000.CPI"),
            "missing cloned AVCHD clipinfo file");
    require(fs::exists(root / "clones" / "INGEST_AVCHD_PACKAGE" / "PRIVATE" / "AVCHD" / "BDMV" / "PLAYLIST" / "00000.MPL"),
            "missing cloned AVCHD playlist file");

    fs::remove_all(root, ec);
}

void assert_sony_xavcs_package_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_sony_xavcs_package";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "sony_xavcs_card";
    const std::vector<u8> clip = {0x00, 0x00, 0x00, 0x18, 0x66, 0x74, 0x79, 0x70};
    const std::vector<u8> proxy = {0x00, 0x00, 0x00, 0x14, 0x66, 0x74, 0x79, 0x70};

    write_binary(source_root / "PRIVATE" / "M4ROOT" / "CLIP" / "C0001.MP4", clip);
    write_binary(source_root / "PRIVATE" / "M4ROOT" / "SUB" / "C0001.MP4", proxy);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SONY_XAVCS_PACKAGE";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_SONY_XAVCS_PACKAGE", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("sony xavc s package ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets_registered, "expected Sony XAVC S assets to register");
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected Sony XAVC S package to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::SonyXavcS,
            "expected Sony XAVC S package layout");
    require(std::find(result.plan.volume.detected_markers.begin(),
                      result.plan.volume.detected_markers.end(),
                      "PRIVATE/M4ROOT/CLIP") != result.plan.volume.detected_markers.end(),
            "expected Sony XAVC S markers to include PRIVATE/M4ROOT/CLIP");
    require(result.plan.volume.clip_count == 1, "expected one Sony XAVC S clip package");
    require(result.plan.volume.sidecar_file_count == 1, "expected one Sony XAVC S companion member");
    require(result.assets.size() == 1, "expected one Sony XAVC S asset");
    require(registry.size() == 1, "expected one Sony XAVC S registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.volume_layout == "sony_xavc_s", "expected registered Sony XAVC S asset layout");
    require(asset.media_class == "video", "expected Sony XAVC S asset to use video primary media");
    require(asset.clip_name == "C0001", "unexpected Sony XAVC S clip name");
    require(asset.source_relative_path == "PRIVATE/M4ROOT/CLIP/C0001.MP4",
            "unexpected Sony XAVC S primary source path");
    require(asset.primary_paths.size() == 1, "expected one Sony XAVC S primary path");
    require(asset.companion_paths.size() == 1, "expected one Sony XAVC S companion path");
    require(asset.asset_primary_paths.size() == 1, "expected one resolved Sony XAVC S primary path");
    require(asset.asset_companion_paths.size() == 1, "expected one resolved Sony XAVC S companion path");
    require(asset.primary_paths[0] == "PRIVATE/M4ROOT/CLIP/C0001.MP4",
            "unexpected Sony XAVC S primary member");
    require_path_present(asset.companion_paths,
                         "PRIVATE/M4ROOT/SUB/C0001.MP4",
                         "missing Sony XAVC S proxy companion");
    require(asset.primary_media_bytes == static_cast<i64>(clip.size()),
            "unexpected Sony XAVC S primary bytes");
    require(asset.package_bytes == static_cast<i64>(clip.size() + proxy.size()),
            "unexpected Sony XAVC S package bytes");
    require(!asset.primary_media_checksum.empty(), "missing Sony XAVC S primary checksum");
    require(!asset.package_checksum.empty(), "missing Sony XAVC S package checksum");
    require(asset.package_checksum != asset.primary_media_checksum,
            "expected Sony XAVC S package checksum to include proxy members");
    require(asset.asset_path == hola::path::normalize(
                (root / "clones" / "INGEST_SONY_XAVCS_PACKAGE" / "PRIVATE" / "M4ROOT" / "CLIP" /
                 "C0001.MP4")
                    .generic_string()),
            "unexpected cloned Sony XAVC S asset path");
    require(asset.asset_primary_paths[0] == asset.asset_path,
            "unexpected resolved Sony XAVC S primary member");
    require_path_present(asset.asset_companion_paths,
                         hola::path::normalize(
                             (root / "clones" / "INGEST_SONY_XAVCS_PACKAGE" / "PRIVATE" / "M4ROOT" / "SUB" /
                              "C0001.MP4")
                                 .generic_string()),
                         "missing resolved Sony XAVC S proxy companion");
    require(asset.asset.checksum == asset.package_checksum,
            "expected Sony XAVC S registered checksum to use package checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "expected Sony XAVC S registered size to use package bytes");
    require(asset.asset.source_path == asset.asset_path,
            "expected Sony XAVC S registered path to use cloned primary");
    require(asset.asset.media_type == "video", "expected Sony XAVC S registered media type");

    const AssetInfo* registered = registry.find(asset.asset_id);
    require(registered != nullptr, "missing Sony XAVC S registry asset");
    require(registered->source_path == asset.asset_path, "unexpected Sony XAVC S registry source path");
    require(registered->checksum == asset.package_checksum, "unexpected Sony XAVC S registry checksum");
    require(registered->file_size == asset.package_bytes, "unexpected Sony XAVC S registry file size");
    require(registered->media_type == "video", "unexpected Sony XAVC S registry media type");

    require(fs::exists(root / "clones" / "INGEST_SONY_XAVCS_PACKAGE" / "PRIVATE" / "M4ROOT" / "CLIP" / "C0001.MP4"),
            "missing cloned Sony XAVC S primary file");
    require(fs::exists(root / "clones" / "INGEST_SONY_XAVCS_PACKAGE" / "PRIVATE" / "M4ROOT" / "SUB" / "C0001.MP4"),
            "missing cloned Sony XAVC S proxy file");

    fs::remove_all(root, ec);
}

void assert_sidecar_package_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_sidecar";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "audio_card";
    const std::vector<u8> wav = build_wav(1, 48000, 16, 24000);
    const std::string sidecar = "<clip><scene>SC01</scene></clip>\n";
    write_binary(source_root / "AUDIO" / "TAKE0007.WAV", wav);
    write_text(source_root / "AUDIO" / "TAKE0007.XML", sidecar);

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SIDECAR";
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_SIDECAR", "PRIMARY"));

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("sidecar ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets.size() == 1, "expected one audio asset");
    const CardIngestAssetRecord& asset = result.assets[0];

    require(asset.primary_paths.size() == 1, "expected one primary path");
    require(asset.companion_paths.size() == 1, "expected one companion path");
    require(asset.asset_primary_paths.size() == 1, "expected one resolved primary path");
    require(asset.asset_companion_paths.size() == 1, "expected one resolved companion path");
    require(asset.primary_paths[0] == "AUDIO/TAKE0007.WAV", "unexpected primary source path");
    require(asset.companion_paths[0] == "AUDIO/TAKE0007.XML", "unexpected companion source path");
    require(asset.asset_primary_paths[0] ==
                hola::path::normalize((root / "clones" / "INGEST_SIDECAR" / "AUDIO" / "TAKE0007.WAV").generic_string()),
            "unexpected resolved primary path");
    require(asset.asset_companion_paths[0] ==
                hola::path::normalize((root / "clones" / "INGEST_SIDECAR" / "AUDIO" / "TAKE0007.XML").generic_string()),
            "unexpected resolved companion path");
    require(asset.primary_media_bytes == static_cast<i64>(wav.size()), "unexpected primary bytes");
    require(asset.package_bytes == static_cast<i64>(wav.size() + sidecar.size()), "unexpected package bytes");
    require(!asset.primary_media_checksum.empty(), "primary media checksum missing");
    require(!asset.package_checksum.empty(), "package checksum missing");
    require(asset.package_checksum != asset.primary_media_checksum, "package checksum should include sidecar");
    require(asset.asset.file_size == asset.package_bytes, "logical asset size must include sidecar");
    require(asset.asset.checksum == asset.package_checksum, "asset checksum should use package checksum");

    fs::remove_all(root, ec);
}

void assert_image_sequence_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_sequence";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "field_ssd";
    const std::vector<u8> frame_a = build_png(2, 2);
    const std::vector<u8> frame_b = build_png(4, 4);
    write_binary(source_root / "STILLS" / "SHOT_A_0001.PNG", frame_a);
    write_binary(source_root / "STILLS" / "SHOT_A_0002.PNG", frame_b);

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SEQUENCE";
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_SEQUENCE", "PRIMARY"));

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("sequence ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets.size() == 1, "expected one sequence asset");
    const CardIngestAssetRecord& asset = result.assets[0];

    require(asset.is_image_sequence, "asset should be marked as image sequence");
    require(asset.asset.media_type == "image_sequence", "asset media type mismatch");
    require(asset.primary_paths.size() == 2, "expected two sequence members");
    require(asset.asset_primary_paths.size() == 2, "expected two resolved sequence members");
    require(asset.companion_paths.empty(), "sequence should not have companions");
    require(asset.primary_media_bytes == static_cast<i64>(frame_a.size() + frame_b.size()),
            "unexpected sequence primary bytes");
    require(asset.package_bytes == asset.primary_media_bytes, "sequence package bytes mismatch");
    require(!asset.primary_media_checksum.empty(), "sequence primary checksum missing");
    require(asset.package_checksum == asset.primary_media_checksum, "sequence package checksum mismatch");
    require(asset.asset.file_size == asset.package_bytes, "sequence logical size mismatch");
    require(asset.asset.checksum == asset.package_checksum, "sequence asset checksum mismatch");

    fs::remove_all(root, ec);
}

void assert_dcim_raw_still_package_registration() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_dcim_raw";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_card";
    const std::vector<u8> raw = build_bmff_still_image("mif1", {{6000u, 4000u}}, 0u, 0u);
    const std::vector<u8> jpeg = build_jpeg();
    const std::string xmp = "<x:xmpmeta/>\n";
    write_binary(source_root / "DCIM" / "100CANON" / "IMG_0001.CR3", raw);
    write_binary(source_root / "DCIM" / "100CANON" / "IMG_0001.JPG", jpeg);
    write_text(source_root / "DCIM" / "100CANON" / "IMG_0001.XMP", xmp);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_DCIM_RAW";
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_DCIM_RAW", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("dcim raw ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected DCIM raw package to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected DCIM raw package to use dcim camera layout");
    require(result.plan.volume.sidecar_file_count == 2,
            "expected DCIM raw package to count jpeg+xmp companions, actual=" +
                std::to_string(result.plan.volume.sidecar_file_count));
    require(result.assets.size() == 1, "expected one DCIM raw asset");
    require(registry.size() == 1, "expected one DCIM raw registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "image", "expected DCIM raw asset media class to be image");
    require(!asset.is_image_sequence, "DCIM raw+jpeg package should not be marked as image sequence");
    require(!asset.is_spanned, "DCIM raw+jpeg package should not be marked as spanned");
    require(asset.clip_name == "IMG_0001", "unexpected DCIM raw clip name");
    require(asset.primary_paths.size() == 1, "expected one DCIM raw primary path");
    require(asset.companion_paths.size() == 2,
            "expected jpeg+xmp companions, actual=" + std::to_string(asset.companion_paths.size()) +
                " primary=" + std::to_string(asset.primary_paths.size()));
    require(asset.primary_paths[0] == "DCIM/100CANON/IMG_0001.CR3",
            "unexpected DCIM raw primary path");
    require_path_present(asset.companion_paths,
                         "DCIM/100CANON/IMG_0001.JPG",
                         "missing DCIM jpeg companion");
    require_path_present(asset.companion_paths,
                         "DCIM/100CANON/IMG_0001.XMP",
                         "missing DCIM xmp companion");
    require(asset.asset_primary_paths.size() == 1, "expected one resolved DCIM raw primary path");
    require(asset.asset_companion_paths.size() == 2, "expected two resolved DCIM companion paths");
    require(asset.asset_primary_paths[0] ==
                hola::path::normalize((root / "clones" / "INGEST_DCIM_RAW" / "DCIM" / "100CANON" / "IMG_0001.CR3")
                                          .generic_string()),
            "unexpected resolved DCIM raw primary path");
    require(asset.primary_media_bytes == static_cast<i64>(raw.size()),
            "unexpected DCIM raw primary bytes");
    require(asset.package_bytes == static_cast<i64>(raw.size() + jpeg.size() + xmp.size()),
            "unexpected DCIM raw package bytes");
    require(!asset.primary_media_checksum.empty(), "missing DCIM raw primary checksum");
    require(!asset.package_checksum.empty(), "missing DCIM raw package checksum");
    require(asset.package_checksum != asset.primary_media_checksum,
            "DCIM raw package checksum should include companions");
    require(asset.asset.file_size == asset.package_bytes,
            "DCIM raw registry size should include companions");
    require(asset.asset.checksum == asset.package_checksum,
            "DCIM raw registry checksum should use package checksum");
    require(asset.asset.width == 6000, "DCIM raw registry width should reflect CR3 metadata");
    require(asset.asset.height == 4000, "DCIM raw registry height should reflect CR3 metadata");
    require(asset.asset.codec == "Canon CR3", "DCIM raw registry codec should preserve Canon CR3");
    require(asset.asset.source_path == asset.asset_path,
            "DCIM raw registry path should match asset path");

    fs::remove_all(root, ec);
}

void assert_webm_directory_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_webm";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_dump";
    const fs::path source_path = source_root / "CLIPS" / "A001_0002.WEBM";
    write_binary(source_path, build_webm_video_only("V_VP9", 1920u, 1080u, 50000000u, 1.0));

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::WebM,
            "expected WEBM extension detection to classify as WebM");
    require(detected_format.is_video, "expected WEBM extension detection to classify as video");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support WebM media");

    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe WebM media");
    require(probe.value().format_name == "WebM",
            "expected WebM probe format name to preserve WebM");
    require(probe.value().first_video_stream() != nullptr &&
                probe.value().first_video_stream()->codec_name == "vp9" &&
                probe.value().first_video_stream()->width == 1920 &&
                probe.value().first_video_stream()->height == 1080,
            "expected WebM probe video metadata");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_WEBM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_WEBM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("webm ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected generic WEBM directory to classify as field ssd");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected generic WEBM directory to use generic filesystem layout");
    require(result.plan.volume.clip_count == 1, "expected one WebM clip");
    require(result.assets.size() == 1, "expected one registered WebM asset");
    require(registry.size() == 1, "expected one registered WebM registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "video", "expected WebM asset media class to be video");
    require(asset.volume_kind == "field_ssd", "expected WebM volume kind");
    require(asset.volume_layout == "generic_filesystem", "expected WebM volume layout");
    require(asset.source_relative_path == "CLIPS/A001_0002.WEBM",
            "unexpected WebM source path");
    require(asset.asset.media_type == "video", "expected WebM asset type to be video");
    require(asset.asset.codec == "vp9", "expected WebM asset codec to preserve VP9");
    require(asset.asset.width == 1920, "expected WebM asset width");
    require(asset.asset.height == 1080, "expected WebM asset height");
    require(fs::exists(root / "clones" / "INGEST_WEBM" / "CLIPS" / "A001_0002.WEBM"),
            "missing cloned WebM file");

    fs::remove_all(root, ec);
}

void assert_transport_stream_directory_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_transport_stream";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_dump";
    const fs::path source_path = source_root / "CLIPS" / "A001_0001.MTS";
    const std::vector<u8> stream = {0x47, 0x40, 0x11, 0x10, 0x00, 0x00, 0xB0, 0x0D};
    write_binary(source_path, stream);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::MPEGTS,
            "expected MTS extension detection to classify as MPEG-TS");
    require(detected_format.is_video, "expected MTS extension detection to classify as video");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support transport-stream media");

    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe transport-stream media");
    require(probe.value().format_name == "MPEG-TS",
            "expected transport-stream probe to expose MPEG-TS format name");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_TRANSPORT_STREAM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_TRANSPORT_STREAM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("transport-stream ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected generic MTS directory to classify as field ssd");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected generic MTS directory to use generic filesystem layout");
    require(result.plan.volume.clip_count == 1, "expected one transport-stream clip");
    require(result.assets.size() == 1, "expected one registered transport-stream asset");
    require(registry.size() == 1, "expected one transport-stream registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "video", "expected transport-stream asset media class to be video");
    require(asset.volume_kind == "field_ssd", "expected transport-stream volume kind");
    require(asset.volume_layout == "generic_filesystem", "expected transport-stream volume layout");
    require(asset.source_relative_path == "CLIPS/A001_0001.MTS",
            "unexpected transport-stream source path");
    require(asset.primary_paths.size() == 1, "expected one transport-stream primary path");
    require(asset.companion_paths.empty(), "transport-stream directory should not attach companions");
    require(asset.primary_paths[0] == "CLIPS/A001_0001.MTS",
            "unexpected transport-stream primary member");
    require(!asset.primary_media_checksum.empty(), "transport-stream checksum should be populated");
    require(asset.package_checksum == asset.primary_media_checksum,
            "transport-stream package checksum should match primary checksum");
    require(asset.asset.media_type == "video", "expected transport-stream asset type to be video");
    require(asset.asset.source_path == asset.asset_path,
            "expected transport-stream asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_TRANSPORT_STREAM" / "CLIPS" / "A001_0001.MTS"),
            "missing cloned transport-stream file");

    fs::remove_all(root, ec);
}

void assert_blackmagic_raw_directory_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_braw";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_dump";
    const std::vector<u8> braw = build_bmff_video_only("braw",
                                                        "braw",
                                                        4096u,
                                                        2160u,
                                                        12u,
                                                        1000u,
                                                        2500u);
    const fs::path source_path = source_root / "REEL_A" / "A001_C001_0001GW.BRAW";
    write_binary(source_path, braw);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::BRAW,
            "expected BRAW extension detection to classify as Blackmagic RAW");
    require(detected_format.is_video, "expected BRAW extension detection to classify as video");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support BRAW media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe BRAW media");
    require(probe.value().format_name == "Blackmagic RAW",
            "expected BRAW probe format name to preserve Blackmagic RAW");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected BRAW probe to expose a video stream");
    require(probe_stream->codec_name == "Blackmagic RAW",
            "expected BRAW probe codec to preserve Blackmagic RAW");
    require(probe_stream->width == 4096, "expected BRAW probe width");
    require(probe_stream->height == 2160, "expected BRAW probe height");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_BRAW";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_BRAW", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("blackmagic raw ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected generic BRAW directory to classify as field ssd");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected generic BRAW directory to use generic filesystem layout");
    require(result.plan.volume.clip_count == 1, "expected one BRAW clip");
    require(result.assets.size() == 1, "expected one registered BRAW asset");
    require(registry.size() == 1, "expected one BRAW registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "video", "expected BRAW asset media class to be video");
    require(asset.volume_kind == "field_ssd", "expected BRAW volume kind");
    require(asset.volume_layout == "generic_filesystem", "expected BRAW volume layout");
    require(asset.source_relative_path == "REEL_A/A001_C001_0001GW.BRAW",
            "unexpected BRAW source path");
    require(asset.primary_paths.size() == 1, "expected one BRAW primary path");
    require(asset.companion_paths.empty(), "BRAW directory should not attach companions");
    require(asset.primary_paths[0] == "REEL_A/A001_C001_0001GW.BRAW",
            "unexpected BRAW primary member");
    require(!asset.primary_media_checksum.empty(), "BRAW checksum should be populated");
    require(asset.package_checksum == asset.primary_media_checksum,
            "BRAW package checksum should match primary checksum");
    require(asset.asset.media_type == "video", "expected BRAW asset type to be video");
    require(std::abs(asset.asset.duration_seconds - 2.5) < 1e-6,
            "expected BRAW asset duration to reflect BMFF metadata");
    require(asset.asset.width == 4096, "expected BRAW asset width");
    require(asset.asset.height == 2160, "expected BRAW asset height");
    require(asset.asset.codec == "Blackmagic RAW",
            "expected BRAW asset codec to preserve Blackmagic RAW");
    require(asset.asset.source_path == asset.asset_path,
            "expected BRAW asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_BRAW" / "REEL_A" / "A001_C001_0001GW.BRAW"),
            "missing cloned BRAW file");

    fs::remove_all(root, ec);
}

void assert_blackmagic_raw_sidecar_registered_as_package() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_braw_sidecar";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_dump";
    const std::vector<u8> braw = build_bmff_video_only("braw",
                                                        "braw",
                                                        4096u,
                                                        2160u,
                                                        12u,
                                                        1000u,
                                                        2500u);
    const std::string sidecar = "iso=800\nwhite_balance=5600\n";
    write_binary(source_root / "REEL_A" / "A001_C001_0001GW.BRAW", braw);
    write_text(source_root / "REEL_A" / "A001_C001_0001GW.sidecar", sidecar);

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_BRAW_SIDECAR";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_BRAW_SIDECAR", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("blackmagic raw sidecar ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected generic BRAW+sidecar directory to classify as field ssd");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected generic BRAW+sidecar directory to use generic filesystem layout");
    require(result.plan.volume.clip_count == 1, "expected one BRAW+sidecar clip");
    require(result.plan.volume.sidecar_file_count == 1, "expected one BRAW sidecar file");
    require(result.assets.size() == 1, "expected one registered BRAW+sidecar asset");
    require(registry.size() == 1, "expected one BRAW+sidecar registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "video", "expected BRAW+sidecar asset media class to be video");
    require(asset.source_relative_path == "REEL_A/A001_C001_0001GW.BRAW",
            "unexpected BRAW+sidecar source path");
    require(asset.primary_paths.size() == 1, "expected one BRAW+sidecar primary path");
    require(asset.companion_paths.size() == 1, "expected one BRAW+sidecar companion path");
    require(asset.primary_paths[0] == "REEL_A/A001_C001_0001GW.BRAW",
            "unexpected BRAW+sidecar primary member");
    require_path_present(asset.companion_paths,
                         "REEL_A/A001_C001_0001GW.sidecar",
                         "missing BRAW sidecar companion");
    require(asset.package_bytes == static_cast<i64>(braw.size() + sidecar.size()),
            "unexpected BRAW+sidecar package bytes");
    require(!asset.primary_media_checksum.empty(), "missing BRAW+sidecar primary checksum");
    require(!asset.package_checksum.empty(), "missing BRAW+sidecar package checksum");
    require(asset.package_checksum != asset.primary_media_checksum,
            "BRAW+sidecar package checksum should include the sidecar");
    require(asset.asset.file_size == asset.package_bytes,
            "BRAW+sidecar registry size should include the sidecar");
    require(asset.asset.checksum == asset.package_checksum,
            "BRAW+sidecar registry checksum should use the package checksum");
    require(std::abs(asset.asset.duration_seconds - 2.5) < 1e-6,
            "expected BRAW+sidecar asset duration to reflect BMFF metadata");
    require(asset.asset.width == 4096, "expected BRAW+sidecar asset width");
    require(asset.asset.height == 2160, "expected BRAW+sidecar asset height");
    require(asset.asset.codec == "Blackmagic RAW",
            "expected BRAW+sidecar asset codec to preserve Blackmagic RAW");
    require(asset.asset.source_path == asset.asset_path,
            "expected BRAW+sidecar asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_BRAW_SIDECAR" / "REEL_A" / "A001_C001_0001GW.BRAW"),
            "missing cloned BRAW file");
    require(fs::exists(root / "clones" / "INGEST_BRAW_SIDECAR" / "REEL_A" / "A001_C001_0001GW.sidecar"),
            "missing cloned BRAW sidecar file");

    fs::remove_all(root, ec);
}

void assert_redcode_raw_directory_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_r3d";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_dump";
    const std::vector<u8> r3d = {
        'R', 'E', 'D', '1', 0x00, 0x00, 0x00, 0x01,
    };
    const fs::path source_path = source_root / "REEL_A" / "A001_C001_0001.R3D";
    write_binary(source_path, r3d);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::R3D,
            "expected R3D extension detection to classify as REDCODE RAW");
    require(detected_format.is_video, "expected R3D extension detection to classify as video");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support R3D media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe R3D media");
    require(probe.value().format_name == "REDCODE RAW",
            "expected R3D probe format name to preserve REDCODE RAW");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_R3D";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_R3D", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("redcode raw ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected generic R3D directory to classify as field ssd");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected generic R3D directory to use generic filesystem layout");
    require(result.plan.volume.clip_count == 1, "expected one R3D clip");
    require(result.assets.size() == 1, "expected one registered R3D asset");
    require(registry.size() == 1, "expected one R3D registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "video", "expected R3D asset media class to be video");
    require(asset.volume_kind == "field_ssd", "expected R3D volume kind");
    require(asset.volume_layout == "generic_filesystem", "expected R3D volume layout");
    require(asset.source_relative_path == "REEL_A/A001_C001_0001.R3D",
            "unexpected R3D source path");
    require(asset.primary_paths.size() == 1, "expected one R3D primary path");
    require(asset.companion_paths.empty(), "R3D directory should not attach companions");
    require(asset.primary_paths[0] == "REEL_A/A001_C001_0001.R3D",
            "unexpected R3D primary member");
    require(!asset.primary_media_checksum.empty(), "R3D checksum should be populated");
    require(asset.package_checksum == asset.primary_media_checksum,
            "R3D package checksum should match primary checksum");
    require(asset.asset.media_type == "video", "expected R3D asset type to be video");
    require(asset.asset.codec == "REDCODE RAW",
            "expected R3D asset codec to preserve REDCODE RAW");
    require(asset.asset.source_path == asset.asset_path,
            "expected R3D asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_R3D" / "REEL_A" / "A001_C001_0001.R3D"),
            "missing cloned R3D file");

    fs::remove_all(root, ec);
}

void assert_arri_raw_directory_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_ari";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_dump";
    const std::vector<u8> ari = {
        'A', 'R', 'I', 0x00, 0x01, 0x02, 0x03, 0x04,
    };
    const fs::path source_path = source_root / "MAG_A" / "A001_C001_0001.ARI";
    write_binary(source_path, ari);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::ARI,
            "expected ARI extension detection to classify as ARRIRAW");
    require(detected_format.is_video, "expected ARI extension detection to classify as video");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support ARRIRAW media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe ARRIRAW media");
    require(probe.value().format_name == "ARRIRAW",
            "expected ARRIRAW probe format name to preserve ARRIRAW");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_ARI";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_ARI", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("arri raw ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected generic ARRIRAW directory to classify as field ssd");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected generic ARRIRAW directory to use generic filesystem layout");
    require(result.plan.volume.clip_count == 1, "expected one ARRIRAW clip");
    require(result.assets.size() == 1, "expected one registered ARRIRAW asset");
    require(registry.size() == 1, "expected one ARRIRAW registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "video", "expected ARRIRAW asset media class to be video");
    require(asset.volume_kind == "field_ssd", "expected ARRIRAW volume kind");
    require(asset.volume_layout == "generic_filesystem", "expected ARRIRAW volume layout");
    require(asset.source_relative_path == "MAG_A/A001_C001_0001.ARI",
            "unexpected ARRIRAW source path");
    require(asset.primary_paths.size() == 1, "expected one ARRIRAW primary path");
    require(asset.companion_paths.empty(), "ARRIRAW directory should not attach companions");
    require(asset.primary_paths[0] == "MAG_A/A001_C001_0001.ARI",
            "unexpected ARRIRAW primary member");
    require(!asset.primary_media_checksum.empty(), "ARRIRAW checksum should be populated");
    require(asset.package_checksum == asset.primary_media_checksum,
            "ARRIRAW package checksum should match primary checksum");
    require(asset.asset.media_type == "video", "expected ARRIRAW asset type to be video");
    require(asset.asset.codec == "ARRIRAW",
            "expected ARRIRAW asset codec to preserve ARRIRAW");
    require(asset.asset.source_path == asset.asset_path,
            "expected ARRIRAW asset path to resolve to the clone");
    require(asset.asset.file_size == static_cast<i64>(ari.size()),
            "expected ARRIRAW asset file size to match the source payload");
    require(fs::exists(root / "clones" / "INGEST_ARI" / "MAG_A" / "A001_C001_0001.ARI"),
            "missing cloned ARRIRAW file");

    fs::remove_all(root, ec);
}

void assert_heic_dcim_still_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_heic_dcim";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_card";
    const std::vector<u8> heic = build_bmff_still_image("heic",
                                                         {{640u, 480u}, {4032u, 3024u}},
                                                         7u,
                                                         2u,
                                                         build_xmp_packet("HEIC Card Slate",
                                                                          "DIT",
                                                                          "camera card",
                                                                          "2026-04-03T21:18:00Z"),
                                                         19u);
    const fs::path source_path = source_root / "DCIM" / "100APPLE" / "IMG_0001.HEIC";
    write_binary(source_path, heic);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::HEIF,
            "expected HEIC extension detection to classify as HEIF");
    require(detected_format.is_image, "expected HEIC extension detection to classify as image");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support HEIC media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe HEIC media");
    require(probe.value().format_name == "HEIF",
            "expected HEIC probe format name to preserve HEIF");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected HEIC probe to expose a still-image stream");
    require(probe_stream->width == 4032, "expected HEIC probe width to use primary-item dimensions");
    require(probe_stream->height == 3024,
            "expected HEIC probe height to use primary-item dimensions");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_HEIC_DCIM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_HEIC_DCIM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("heic dcim ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected HEIC DCIM directory to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected HEIC DCIM directory to use dcim camera layout");
    require(result.plan.volume.clip_count == 1, "expected one HEIC still clip");
    require(result.assets.size() == 1, "expected one registered HEIC asset");
    require(registry.size() == 1, "expected one HEIC registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "image", "expected HEIC asset media class to be image");
    require(asset.source_relative_path == "DCIM/100APPLE/IMG_0001.HEIC",
            "unexpected HEIC source path");
    require(asset.primary_paths.size() == 1, "expected one HEIC primary path");
    require(asset.companion_paths.empty(), "HEIC still should not attach companions");
    require(asset.primary_paths[0] == "DCIM/100APPLE/IMG_0001.HEIC",
            "unexpected HEIC primary member");
    require(asset.package_bytes == static_cast<i64>(heic.size()),
            "unexpected HEIC package bytes");
    require(!asset.primary_media_checksum.empty(), "missing HEIC primary checksum");
    require(asset.package_checksum == asset.primary_media_checksum,
            "HEIC package checksum should match the primary checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "HEIC registry size should match the primary bytes");
    require(asset.asset.checksum == asset.package_checksum,
            "HEIC registry checksum should use the package checksum");
    require(asset.asset.media_type == "image", "expected HEIC asset type to be image");
    require(asset.asset.width == 4032, "expected HEIC asset width to reflect still metadata");
    require(asset.asset.height == 3024, "expected HEIC asset height to reflect still metadata");
    require(asset.asset.codec == "HEIF",
            "expected HEIC asset codec to preserve HEIF");
    require(asset.metadata_tags.at("Title") == "HEIC Card Slate",
            "expected HEIC ingest metadata tags to preserve XMP title");
    require(asset.metadata_tags.at("Creator") == "DIT",
            "expected HEIC ingest metadata tags to preserve XMP creator");
    require(asset.metadata_tags.at("Subject") == "camera card",
            "expected HEIC ingest metadata tags to preserve XMP subject");
    require(asset.metadata_tags.at("CreateDate") == "2026-04-03T21:18:00Z",
            "expected HEIC ingest metadata tags to preserve XMP create date");
    require(asset.asset.source_path == asset.asset_path,
            "expected HEIC asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_HEIC_DCIM" / "DCIM" / "100APPLE" / "IMG_0001.HEIC"),
            "missing cloned HEIC file");

    const std::string manifest = CardIngest::manifest_json(result);
    require(manifest.find("\"Title\":\"HEIC Card Slate\"") != std::string::npos,
            "expected ingest manifest to preserve HEIC XMP title");
    require(manifest.find("\"CreateDate\":\"2026-04-03T21:18:00Z\"") != std::string::npos,
            "expected ingest manifest to preserve HEIC XMP create date");

    fs::remove_all(root, ec);
}

void assert_cr3_dcim_still_with_preview_track_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_cr3_preview_dcim";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_card";
    const std::vector<u8> cr3 = build_bmff_still_image_with_preview_video("mif1",
                                                                           {{1280u, 720u},
                                                                            {6000u, 4000u}},
                                                                           11u,
                                                                           2u,
                                                                           1280u,
                                                                           720u,
                                                                           1000u,
                                                                           3000u);
    const fs::path source_path = source_root / "DCIM" / "100CANON" / "IMG_0100.CR3";
    write_binary(source_path, cr3);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::CR3,
            "expected CR3 preview extension detection to classify as Canon CR3");
    require(detected_format.is_image,
            "expected CR3 preview extension detection to classify as image");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support CR3 preview media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe CR3 preview media");
    require(probe.value().format_name == "Canon CR3",
            "expected CR3 preview probe format name to preserve Canon CR3");
    require(probe.value().duration.to_double() == 0.0,
            "expected CR3 preview probe to suppress preview duration");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected CR3 preview probe to expose a still-image stream");
    require(probe_stream->width == 6000,
            "expected CR3 preview probe width to prefer primary-item dimensions");
    require(probe_stream->height == 4000,
            "expected CR3 preview probe height to prefer primary-item dimensions");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_CR3_PREVIEW_DCIM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_CR3_PREVIEW_DCIM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("cr3 preview dcim ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected CR3 preview DCIM directory to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected CR3 preview DCIM directory to use dcim camera layout");
    require(result.plan.volume.clip_count == 1, "expected one CR3 preview still clip");
    require(result.assets.size() == 1, "expected one registered CR3 preview asset");
    require(registry.size() == 1, "expected one CR3 preview registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "image", "expected CR3 preview asset media class to be image");
    require(asset.source_relative_path == "DCIM/100CANON/IMG_0100.CR3",
            "unexpected CR3 preview source path");
    require(asset.primary_paths.size() == 1, "expected one CR3 preview primary path");
    require(asset.companion_paths.empty(), "CR3 preview still should not attach companions");
    require(asset.primary_paths[0] == "DCIM/100CANON/IMG_0100.CR3",
            "unexpected CR3 preview primary member");
    require(asset.package_bytes == static_cast<i64>(cr3.size()),
            "unexpected CR3 preview package bytes");
    require(!asset.primary_media_checksum.empty(), "missing CR3 preview primary checksum");
    require(asset.package_checksum == asset.primary_media_checksum,
            "CR3 preview package checksum should match the primary checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "CR3 preview registry size should match the primary bytes");
    require(asset.asset.checksum == asset.package_checksum,
            "CR3 preview registry checksum should use the package checksum");
    require(asset.asset.media_type == "image", "expected CR3 preview asset type to be image");
    require(asset.asset.width == 6000,
            "expected CR3 preview asset width to reflect still metadata");
    require(asset.asset.height == 4000,
            "expected CR3 preview asset height to reflect still metadata");
    require(asset.asset.duration_seconds == 0.0,
            "expected CR3 preview asset duration to suppress preview track duration");
    require(asset.asset.codec == "Canon CR3",
            "expected CR3 preview asset codec to preserve Canon CR3");
    require(asset.asset.source_path == asset.asset_path,
            "expected CR3 preview asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_CR3_PREVIEW_DCIM" / "DCIM" / "100CANON" / "IMG_0100.CR3"),
            "missing cloned CR3 preview file");

    fs::remove_all(root, ec);
}

void assert_cr2_dcim_still_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_cr2_dcim";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_card";
    const std::vector<u8> cr2 = build_exif_tiff(6240,
                                                4160,
                                                1,
                                                "Canon",
                                                "Smoke5D",
                                                "2026:04:04 09:06:00");
    const fs::path source_path = source_root / "DCIM" / "100CANON" / "IMG_0001.CR2";
    write_binary(source_path, cr2);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::CR2,
            "expected CR2 extension detection to classify as Canon CR2");
    require(detected_format.is_image, "expected CR2 extension detection to classify as image");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support CR2 media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe CR2 media");
    require(probe.value().format_name == "Canon CR2",
            "expected CR2 probe format name to preserve Canon CR2");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected CR2 probe to expose a still-image stream");
    require(probe_stream->width == 6240, "expected CR2 probe width to use TIFF dimensions");
    require(probe_stream->height == 4160, "expected CR2 probe height to use TIFF dimensions");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_CR2_DCIM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_CR2_DCIM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("cr2 dcim ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected CR2 DCIM directory to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected CR2 DCIM directory to use dcim camera layout");
    require(result.plan.volume.clip_count == 1, "expected one CR2 still clip");
    require(result.assets.size() == 1, "expected one registered CR2 asset");
    require(registry.size() == 1, "expected one CR2 registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "image", "expected CR2 asset media class to be image");
    require(asset.source_relative_path == "DCIM/100CANON/IMG_0001.CR2",
            "unexpected CR2 source path");
    require(asset.primary_paths.size() == 1, "expected one CR2 primary path");
    require(asset.companion_paths.empty(), "CR2 still should not attach companions");
    require(asset.primary_paths[0] == "DCIM/100CANON/IMG_0001.CR2",
            "unexpected CR2 primary member");
    require(asset.package_bytes == static_cast<i64>(cr2.size()),
            "unexpected CR2 package bytes");
    require(!asset.primary_media_checksum.empty(), "missing CR2 primary checksum");
    require(asset.package_checksum == asset.primary_media_checksum,
            "CR2 package checksum should match the primary checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "CR2 registry size should match the primary bytes");
    require(asset.asset.checksum == asset.package_checksum,
            "CR2 registry checksum should use the package checksum");
    require(asset.asset.media_type == "image", "expected CR2 asset type to be image");
    require(asset.asset.width == 6240, "expected CR2 asset width to reflect still metadata");
    require(asset.asset.height == 4160, "expected CR2 asset height to reflect still metadata");
    require(asset.asset.codec == "Canon CR2",
            "expected CR2 asset codec to preserve Canon CR2");
    require(asset.metadata_tags.at("Make") == "Canon",
            "expected CR2 ingest metadata tags to preserve EXIF make");
    require(asset.metadata_tags.at("Model") == "Smoke5D",
            "expected CR2 ingest metadata tags to preserve EXIF model");
    require(asset.metadata_tags.at("Orientation") == "1",
            "expected CR2 ingest metadata tags to preserve EXIF orientation");
    require(asset.metadata_tags.at("DateTimeOriginal") == "2026:04:04 09:06:00",
            "expected CR2 ingest metadata tags to preserve EXIF capture time");
    require(asset.asset.source_path == asset.asset_path,
            "expected CR2 asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_CR2_DCIM" / "DCIM" / "100CANON" / "IMG_0001.CR2"),
            "missing cloned CR2 file");

    const std::string manifest = CardIngest::manifest_json(result);
    require(manifest.find("\"metadata_tags\"") != std::string::npos,
            "expected ingest manifest to include asset metadata tags");
    require(manifest.find("\"Make\":\"Canon\"") != std::string::npos,
            "expected ingest manifest to preserve EXIF make");
    require(manifest.find("\"DateTimeOriginal\":\"2026:04:04 09:06:00\"") != std::string::npos,
            "expected ingest manifest to preserve EXIF capture time");

    fs::remove_all(root, ec);
}

void assert_dng_dcim_still_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_dng_dcim";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_card";
    const std::vector<u8> dng = build_exif_tiff(6048,
                                                4024,
                                                1,
                                                "HoLaCam",
                                                "SmokeRaw",
                                                "2026:04:03 21:14:00");
    const fs::path source_path = source_root / "DCIM" / "100LEICA" / "IMG_0001.DNG";
    write_binary(source_path, dng);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::DNG,
            "expected DNG extension detection to classify as DNG");
    require(detected_format.is_image, "expected DNG extension detection to classify as image");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support DNG media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe DNG media");
    require(probe.value().format_name == "Adobe DNG",
            "expected DNG probe format name to preserve Adobe DNG");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected DNG probe to expose a still-image stream");
    require(probe_stream->width == 6048, "expected DNG probe width to use TIFF dimensions");
    require(probe_stream->height == 4024, "expected DNG probe height to use TIFF dimensions");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_DNG_DCIM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_DNG_DCIM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("dng dcim ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected DNG DCIM directory to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected DNG DCIM directory to use dcim camera layout");
    require(result.plan.volume.clip_count == 1, "expected one DNG still clip");
    require(result.assets.size() == 1, "expected one registered DNG asset");
    require(registry.size() == 1, "expected one DNG registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "image", "expected DNG asset media class to be image");
    require(asset.source_relative_path == "DCIM/100LEICA/IMG_0001.DNG",
            "unexpected DNG source path");
    require(asset.primary_paths.size() == 1, "expected one DNG primary path");
    require(asset.companion_paths.empty(), "DNG still should not attach companions");
    require(asset.primary_paths[0] == "DCIM/100LEICA/IMG_0001.DNG",
            "unexpected DNG primary member");
    require(asset.package_bytes == static_cast<i64>(dng.size()),
            "unexpected DNG package bytes");
    require(!asset.primary_media_checksum.empty(), "missing DNG primary checksum");
    require(asset.package_checksum == asset.primary_media_checksum,
            "DNG package checksum should match the primary checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "DNG registry size should match the primary bytes");
    require(asset.asset.checksum == asset.package_checksum,
            "DNG registry checksum should use the package checksum");
    require(asset.asset.media_type == "image", "expected DNG asset type to be image");
    require(asset.asset.width == 6048, "expected DNG asset width to reflect still metadata");
    require(asset.asset.height == 4024, "expected DNG asset height to reflect still metadata");
    require(asset.asset.codec == "DNG",
            "expected DNG asset codec to preserve DNG still metadata");
    require(asset.asset.source_path == asset.asset_path,
            "expected DNG asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_DNG_DCIM" / "DCIM" / "100LEICA" / "IMG_0001.DNG"),
            "missing cloned DNG file");

    fs::remove_all(root, ec);
}

void assert_nef_dcim_still_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_nef_dcim";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_card";
    const std::vector<u8> nef = build_exif_tiff(8256,
                                                5504,
                                                1,
                                                "Nikon",
                                                "SmokeZ9",
                                                "2026:04:04 09:12:00");
    const fs::path source_path = source_root / "DCIM" / "100NIKON" / "DSC_0001.NEF";
    write_binary(source_path, nef);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::NEF,
            "expected NEF extension detection to classify as Nikon NEF");
    require(detected_format.is_image, "expected NEF extension detection to classify as image");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support NEF media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe NEF media");
    require(probe.value().format_name == "Nikon NEF",
            "expected NEF probe format name to preserve Nikon NEF");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected NEF probe to expose a still-image stream");
    require(probe_stream->width == 8256, "expected NEF probe width to use TIFF dimensions");
    require(probe_stream->height == 5504, "expected NEF probe height to use TIFF dimensions");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_NEF_DCIM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_NEF_DCIM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("nef dcim ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected NEF DCIM directory to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected NEF DCIM directory to use dcim camera layout");
    require(result.plan.volume.clip_count == 1, "expected one NEF still clip");
    require(result.assets.size() == 1, "expected one registered NEF asset");
    require(registry.size() == 1, "expected one NEF registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "image", "expected NEF asset media class to be image");
    require(asset.source_relative_path == "DCIM/100NIKON/DSC_0001.NEF",
            "unexpected NEF source path");
    require(asset.primary_paths.size() == 1, "expected one NEF primary path");
    require(asset.companion_paths.empty(), "NEF still should not attach companions");
    require(asset.primary_paths[0] == "DCIM/100NIKON/DSC_0001.NEF",
            "unexpected NEF primary member");
    require(asset.package_bytes == static_cast<i64>(nef.size()),
            "unexpected NEF package bytes");
    require(!asset.primary_media_checksum.empty(), "missing NEF primary checksum");
    require(asset.package_checksum == asset.primary_media_checksum,
            "NEF package checksum should match the primary checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "NEF registry size should match the primary bytes");
    require(asset.asset.checksum == asset.package_checksum,
            "NEF registry checksum should use the package checksum");
    require(asset.asset.media_type == "image", "expected NEF asset type to be image");
    require(asset.asset.width == 8256, "expected NEF asset width to reflect still metadata");
    require(asset.asset.height == 5504, "expected NEF asset height to reflect still metadata");
    require(asset.asset.codec == "Nikon NEF",
            "expected NEF asset codec to preserve Nikon NEF");
    require(asset.asset.source_path == asset.asset_path,
            "expected NEF asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_NEF_DCIM" / "DCIM" / "100NIKON" / "DSC_0001.NEF"),
            "missing cloned NEF file");

    fs::remove_all(root, ec);
}

void assert_arw_dcim_still_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_arw_dcim";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "camera_card";
    const std::vector<u8> arw = build_exif_tiff(7008,
                                                4672,
                                                1,
                                                "Sony",
                                                "SmokeA1",
                                                "2026:04:04 09:18:00");
    const fs::path source_path = source_root / "DCIM" / "100MSDCF" / "DSC00001.ARW";
    write_binary(source_path, arw);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::ARW,
            "expected ARW extension detection to classify as Sony ARW");
    require(detected_format.is_image, "expected ARW extension detection to classify as image");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support ARW media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe ARW media");
    require(probe.value().format_name == "Sony ARW",
            "expected ARW probe format name to preserve Sony ARW");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected ARW probe to expose a still-image stream");
    require(probe_stream->width == 7008, "expected ARW probe width to use TIFF dimensions");
    require(probe_stream->height == 4672, "expected ARW probe height to use TIFF dimensions");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_ARW_DCIM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_ARW_DCIM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("arw dcim ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::CameraCard,
            "expected ARW DCIM directory to classify as camera card");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::DcimCamera,
            "expected ARW DCIM directory to use dcim camera layout");
    require(result.plan.volume.clip_count == 1, "expected one ARW still clip");
    require(result.assets.size() == 1, "expected one registered ARW asset");
    require(registry.size() == 1, "expected one ARW registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "image", "expected ARW asset media class to be image");
    require(asset.source_relative_path == "DCIM/100MSDCF/DSC00001.ARW",
            "unexpected ARW source path");
    require(asset.primary_paths.size() == 1, "expected one ARW primary path");
    require(asset.companion_paths.empty(), "ARW still should not attach companions");
    require(asset.primary_paths[0] == "DCIM/100MSDCF/DSC00001.ARW",
            "unexpected ARW primary member");
    require(asset.package_bytes == static_cast<i64>(arw.size()),
            "unexpected ARW package bytes");
    require(!asset.primary_media_checksum.empty(), "missing ARW primary checksum");
    require(asset.package_checksum == asset.primary_media_checksum,
            "ARW package checksum should match the primary checksum");
    require(asset.asset.file_size == asset.package_bytes,
            "ARW registry size should match the primary bytes");
    require(asset.asset.checksum == asset.package_checksum,
            "ARW registry checksum should use the package checksum");
    require(asset.asset.media_type == "image", "expected ARW asset type to be image");
    require(asset.asset.width == 7008, "expected ARW asset width to reflect still metadata");
    require(asset.asset.height == 4672, "expected ARW asset height to reflect still metadata");
    require(asset.asset.codec == "Sony ARW",
            "expected ARW asset codec to preserve Sony ARW");
    require(asset.asset.source_path == asset.asset_path,
            "expected ARW asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_ARW_DCIM" / "DCIM" / "100MSDCF" / "DSC00001.ARW"),
            "missing cloned ARW file");

    fs::remove_all(root, ec);
}

void assert_volume_issues_reported() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_issues";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "audio_card";
    write_binary(source_root / "AUDIO" / "TAKE0100.WAV", build_wav(1, 48000, 16, 12000));
    write_text(source_root / "AUDIO" / "ORPHAN_NOTE.XML", "<note>orphan</note>\n");

    CardIngestRequest request;
    request.source_root = source_root.string();

    auto plan_result = CardIngest::plan(request, nullptr, nullptr);
    if (!plan_result.ok()) {
        fail("issue reporting plan failed: " + plan_result.error().to_string());
    }

    const auto& volume = plan_result.value().volume;
    require(volume.error_issue_count >= 1, "expected at least one inspection error");

    bool found_orphan_issue = false;
    for (const auto& issue : volume.issues) {
        if (issue.code == media_fmt::VolumeIssueCode::OrphanCompanionGroup) {
            found_orphan_issue = true;
            break;
        }
    }
    require(found_orphan_issue, "expected orphan companion group issue");

    request.reject_inspection_errors = true;
    auto strict_plan = CardIngest::plan(request, nullptr, nullptr);
    require(!strict_plan.ok(), "expected strict inspection mode to reject orphan companion groups");
    require(strict_plan.error().code() == StatusCode::FailedPrecondition,
            "unexpected strict inspection status");

    fs::remove_all(root, ec);
}

void assert_empty_volume_rejected() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_empty";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "empty_card");

    CardIngestRequest request;
    request.source_root = (root / "empty_card").string();

    auto plan_result = CardIngest::plan(request, nullptr, nullptr);
    require(!plan_result.ok(), "expected empty card ingest to be rejected");
    require(plan_result.error().code() == StatusCode::FailedPrecondition,
            "unexpected empty card status");

    fs::remove_all(root, ec);
}

void assert_existing_asset_refreshed() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_refresh";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    const std::vector<u8> wav = build_wav(2, 48000, 16, 16000);
    write_binary(source_root / "AUDIO" / "TAKE0020.WAV", wav);

    const std::string cloned_path = hola::path::normalize(
        (root / "clones" / "INGEST_REFRESH" / "AUDIO" / "TAKE0020.WAV").generic_string());

    AssetRegistry registry;
    AssetInfo stale_asset;
    stale_asset.name = "stale_take";
    stale_asset.source_path = cloned_path;
    stale_asset.checksum = "stale_checksum";
    stale_asset.file_size = 1;
    stale_asset.import_timestamp = 1;
    stale_asset.media_type = "audio";
    stale_asset.sample_rate = 1;
    stale_asset.channels = 1;
    const StableId existing_id = registry.register_asset(stale_asset);

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_REFRESH";
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_REFRESH", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("refresh ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.assets.size() == 1, "expected one refreshed asset");
    require(result.assets[0].asset_id == existing_id, "existing asset id should be reused");

    const AssetInfo* refreshed = registry.find(existing_id);
    require(refreshed != nullptr, "refreshed asset not found");
    require(refreshed->source_path == cloned_path, "refreshed asset path mismatch");
    require(refreshed->checksum != "stale_checksum", "refreshed asset checksum not updated");
    require(refreshed->file_size == static_cast<i64>(wav.size()), "refreshed asset size mismatch");
    require(refreshed->sample_rate == 48000, "refreshed asset sample rate mismatch");
    require(refreshed->channels == 2, "refreshed asset channel count mismatch");

    fs::remove_all(root, ec);
}

void assert_existing_asset_reused_by_checksum_across_clone_paths() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_checksum_reuse";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    write_binary(source_root / "AUDIO" / "TAKE0021.WAV", build_wav(2, 48000, 16, 16000));

    AssetRegistry registry;

    CardIngestRequest first_request;
    first_request.source_root = source_root.string();
    first_request.ingest_name = "INGEST_CHECKSUM_A";
    first_request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_CHECKSUM_A", "PRIMARY"));

    auto first_run = CardIngest::run(first_request, &registry, nullptr, nullptr);
    if (!first_run.ok()) {
        fail("checksum reuse first ingest run failed: " + first_run.error().to_string());
    }

    const CardIngestResult& first = first_run.value();
    require(first.assets.size() == 1, "checksum reuse first ingest should register one asset");
    require(registry.size() == 1, "checksum reuse registry should contain one first-pass asset");
    const StableId first_asset_id = first.assets[0].asset_id;
    const std::string first_asset_checksum = first.assets[0].asset.checksum;
    require(!first_asset_checksum.empty(), "checksum reuse first asset should have a checksum");

    CardIngestRequest second_request;
    second_request.source_root = source_root.string();
    second_request.ingest_name = "INGEST_CHECKSUM_B";
    second_request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_CHECKSUM_B", "PRIMARY"));

    auto second_run = CardIngest::run(second_request, &registry, nullptr, nullptr);
    if (!second_run.ok()) {
        fail("checksum reuse second ingest run failed: " + second_run.error().to_string());
    }

    const CardIngestResult& second = second_run.value();
    require(second.assets.size() == 1, "checksum reuse second ingest should register one asset");
    require(second.assets[0].asset_id == first_asset_id,
            "checksum reuse should preserve the existing asset id across clone paths");
    require(registry.size() == 1,
            "checksum reuse should not create a duplicate registry asset");

    const AssetInfo* reused = registry.find(first_asset_id);
    require(reused != nullptr, "checksum reuse asset missing from registry");
    require(reused->source_path == second.assets[0].asset_path,
            "checksum reuse should refresh the registered asset path");
    require(reused->checksum == first_asset_checksum,
            "checksum reuse should preserve the logical media checksum");

    const fs::path registry_path = root / "state" / "asset_registry.json";
    fs::create_directories(registry_path.parent_path(), ec);
    auto save_registry = registry.save_to_json(registry_path.string());
    require(save_registry.ok(), "checksum reuse registry save failed: " +
                                    save_registry.error().to_string());

    AssetRegistry restored_registry;
    auto load_registry = restored_registry.load_from_json(registry_path.string());
    require(load_registry.ok(), "checksum reuse registry reload failed: " +
                                    load_registry.error().to_string());
    require(restored_registry.size() == 1,
            "checksum reuse restored registry should contain one asset");
    const AssetInfo* restored = restored_registry.find(first_asset_id);
    require(restored != nullptr, "checksum reuse restored asset missing");
    require(restored->source_path == second.assets[0].asset_path,
            "checksum reuse restored asset path mismatch");

    fs::remove_all(root, ec);
}

void assert_canon_crm_package_registered() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_crm_package";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "raw_ssd";
    const std::vector<u8> crm = build_bmff_video_only("isom",
                                                      "craw",
                                                      8192u,
                                                      4320u,
                                                      12u,
                                                      1000u,
                                                      5000u);
    const std::string rmd = "iso=800\nlut=neutral\n";
    const fs::path source_path = source_root / "RAW" / "A001_C001_0001.CRM";
    write_binary(source_path, crm);
    write_text(source_root / "RAW" / "A001_C001_0001.RMD", rmd);

    const auto detected_format = media_fmt::detect_by_extension(source_path.string());
    require(detected_format.format == media_fmt::ContainerFormat::CRM,
            "expected CRM extension detection to classify as Canon CRM");
    require(detected_format.is_video, "expected CRM extension detection to classify as video");
    require(MediaProbe::is_supported(source_path.string()),
            "expected MediaProbe to support CRM media");
    auto probe = MediaProbe::probe_result(source_path.string());
    require(probe.ok(), "expected MediaProbe to probe CRM media");
    require(probe.value().format_name == "Canon CRM",
            "expected CRM probe format name to preserve Canon CRM");
    const StreamInfo* probe_stream = probe.value().first_video_stream();
    require(probe_stream != nullptr, "expected CRM probe to expose a video stream");
    require(probe_stream->codec_name == "Canon CRM",
            "expected CRM probe codec to preserve Canon CRM");
    require(probe_stream->width == 8192, "expected CRM probe width");
    require(probe_stream->height == 4320, "expected CRM probe height");

    AssetRegistry registry;
    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_CRM";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "INGEST_CRM", "PRIMARY"));

    auto run_result = CardIngest::run(request, &registry, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("canon crm ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    require(result.plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected CRM package to classify as field ssd");
    require(result.plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected CRM package to use generic filesystem layout");
    require(result.plan.volume.clip_count == 1, "expected one CRM clip package");
    require(result.plan.volume.sidecar_file_count == 1, "expected one CRM sidecar");
    require(result.assets.size() == 1, "expected one registered CRM asset");
    require(registry.size() == 1, "expected one registered CRM registry asset");

    const CardIngestAssetRecord& asset = result.assets[0];
    require(asset.media_class == "video", "expected CRM asset media class to be video");
    require(asset.volume_kind == "field_ssd", "expected CRM volume kind");
    require(asset.volume_layout == "generic_filesystem", "expected CRM volume layout");
    require(asset.source_relative_path == "RAW/A001_C001_0001.CRM",
            "unexpected CRM source path");
    require(asset.primary_paths.size() == 1, "expected one CRM primary path");
    require(asset.companion_paths.size() == 1, "expected one CRM companion path");
    require(asset.primary_paths[0] == "RAW/A001_C001_0001.CRM",
            "unexpected CRM primary member");
    require_path_present(asset.companion_paths,
                         "RAW/A001_C001_0001.RMD",
                         "missing CRM sidecar companion");
    require(asset.primary_media_bytes == static_cast<i64>(crm.size()),
            "unexpected CRM primary bytes");
    require(asset.package_bytes == static_cast<i64>(crm.size() + rmd.size()),
            "unexpected CRM package bytes");
    require(!asset.primary_media_checksum.empty(), "missing CRM primary checksum");
    require(!asset.package_checksum.empty(), "missing CRM package checksum");
    require(asset.package_checksum != asset.primary_media_checksum,
            "CRM package checksum should include sidecar members");
    require(asset.asset.file_size == asset.package_bytes,
            "CRM registry size should include sidecar bytes");
    require(asset.asset.checksum == asset.package_checksum,
            "CRM registry checksum should use package checksum");
    require(asset.asset.media_type == "video", "expected CRM asset type to be video");
    require(std::abs(asset.asset.duration_seconds - 5.0) < 1e-6,
            "expected CRM asset duration to reflect BMFF metadata");
    require(asset.asset.width == 8192, "expected CRM asset width");
    require(asset.asset.height == 4320, "expected CRM asset height");
    require(asset.asset.codec == "Canon CRM",
            "expected CRM asset codec to preserve Canon CRM");
    require(asset.asset.source_path == asset.asset_path,
            "expected CRM asset path to resolve to the clone");
    require(fs::exists(root / "clones" / "INGEST_CRM" / "RAW" / "A001_C001_0001.CRM"),
            "missing cloned CRM file");
    require(fs::exists(root / "clones" / "INGEST_CRM" / "RAW" / "A001_C001_0001.RMD"),
            "missing cloned CRM sidecar");

    fs::remove_all(root, ec);
}

void assert_raw_package_plan_classified() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_raw_package";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "raw_ssd";
    write_binary(source_root / "RAW" / "A001_C001_0001.CRM", {0x43, 0x52, 0x4D, 0x01});
    write_text(source_root / "RAW" / "A001_C001_0001.RMD", "<rmd/>\n");

    CardIngestRequest request;
    request.source_root = source_root.string();

    auto plan_result = CardIngest::plan(request, nullptr, nullptr);
    if (!plan_result.ok()) {
        fail("raw package plan failed: " + plan_result.error().to_string());
    }

    const CardIngestPlan& plan = plan_result.value();
    require(plan.volume.kind == media_fmt::VolumeKind::FieldSsd,
            "expected CRM package to classify as field ssd");
    require(plan.volume.layout == media_fmt::VolumeLayoutKind::GenericFilesystem,
            "expected CRM package to use generic filesystem layout");
    require(plan.volume.clip_count == 1, "expected one CRM clip package");
    require(plan.volume.sidecar_file_count == 1, "expected one RMD sidecar");
    require(plan.volume.clips.size() == 1, "unexpected clip package count");
    require(plan.volume.clips[0].primary_paths.size() == 1, "expected one primary raw path");
    require(plan.volume.clips[0].companion_paths.size() == 1, "expected one raw sidecar path");
    require(plan.volume.clips[0].media_class == media_fmt::VolumeMediaClass::Video,
            "expected CRM package media class to be video");

    fs::remove_all(root, ec);
}

void assert_matching_existing_file_reused() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_reuse_existing";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    const std::vector<u8> wav = build_wav(2, 48000, 16, 48000);
    write_binary(source_root / "AUDIO" / "TAKE3001.WAV", wav);

    CardIngestRequest initial_request;
    initial_request.source_root = source_root.string();
    initial_request.ingest_name = "INGEST_REUSE";
    initial_request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_REUSE", "PRIMARY"));

    auto initial_run = CardIngest::run(initial_request, nullptr, nullptr, nullptr);
    if (!initial_run.ok()) {
        fail("initial reuse ingest run failed: " + initial_run.error().to_string());
    }

    CardIngestRequest reuse_request;
    reuse_request.source_root = source_root.string();
    reuse_request.ingest_name = "INGEST_REUSE";
    CardCloneTarget reuse_target = make_primary_target(root / "clones", "INGEST_REUSE", "PRIMARY");
    reuse_target.reuse_verified_existing_files = true;
    reuse_request.clone_targets.push_back(reuse_target);

    auto reuse_run = CardIngest::run(reuse_request, nullptr, nullptr, nullptr);
    if (!reuse_run.ok()) {
        fail("reuse ingest run failed: " + reuse_run.error().to_string());
    }

    const CardIngestResult& result = reuse_run.value();
    const CardIngestFileResult* file = find_file_result(result.files, "AUDIO/TAKE3001.WAV");
    require(file != nullptr, "expected reused file result");
    require(file->clones.size() == 1, "expected one reuse clone result");
    require(file->clones[0].copied, "expected reused file to remain logically copied");
    require(file->clones[0].verified, "expected reused file to be checksum verified");
    require(file->clones[0].reused_existing, "expected matching existing file to be reused");
    require(!file->clones[0].sha256.empty(), "expected reused file checksum");
    require(result.clones.size() == 1, "expected one reuse clone summary");
    require(result.clones[0].copied_files == 1, "expected reuse clone copied file count");
    require(result.clones[0].verified_files == 1, "expected reuse clone verified file count");
    require(result.issues.empty(), "expected reuse clone to complete without issues");

    const std::string manifest = CardIngest::manifest_json(result);
    require(manifest.find("\"reused_existing\":true") != std::string::npos,
            "expected manifest to record reused existing file");

    fs::remove_all(root, ec);
}

void assert_mismatched_existing_file_reuse_rejected() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_reuse_mismatch";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    const std::vector<u8> wav = build_wav(2, 48000, 16, 48000);
    write_binary(source_root / "AUDIO" / "TAKE3002.WAV", wav);

    const fs::path destination_path = root / "clones" / "INGEST_REUSE_MISMATCH" / "AUDIO" / "TAKE3002.WAV";
    std::vector<u8> corrupted = wav;
    require(!corrupted.empty(), "expected reusable wav payload");
    corrupted[corrupted.size() / 2] ^= 0x5A;
    write_binary(destination_path, corrupted);

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_REUSE_MISMATCH";
    CardCloneTarget target = make_primary_target(root / "clones", "INGEST_REUSE_MISMATCH", "PRIMARY");
    target.reuse_verified_existing_files = true;
    request.clone_targets.push_back(target);

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    require(!run_result.ok(), "expected mismatched existing file reuse to fail");
    require(run_result.error().code() == StatusCode::FailedPrecondition,
            "unexpected mismatched reuse status code");
    require(read_binary(destination_path) == corrupted,
            "mismatched existing file should remain untouched after reuse failure");

    fs::remove_all(root, ec);
}

void assert_collision_rejected() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_collision";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    write_binary(source_root / "AUDIO" / "TAKE0001.WAV", build_wav(2, 48000, 16, 48000));

    CardIngestRequest collision_request;
    collision_request.source_root = source_root.string();
    collision_request.ingest_name = "INGEST_COLLISION";
    CardCloneTarget collision_target = make_primary_target(root / "clones", "INGEST_COLLISION", "COLLISION");
    collision_target.allow_existing_directory = true;
    collision_request.clone_targets.push_back(collision_target);

    const fs::path conflicting_file = root / "clones" / "INGEST_COLLISION" / "AUDIO" / "TAKE0001.WAV";
    write_binary(conflicting_file, {1, 2, 3, 4});

    auto collision_plan = CardIngest::plan(collision_request, nullptr, nullptr);
    require(!collision_plan.ok(), "expected direct file collision to be rejected");
    require(collision_plan.error().code() == StatusCode::FailedPrecondition,
            "unexpected collision status code");

    fs::remove_all(root, ec);
}

void assert_cancel_rolls_back_partial_clone() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_cancel";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    write_binary(source_root / "AUDIO" / "TAKE1001.WAV", build_wav(2, 48000, 16, 48000));
    write_binary(source_root / "AUDIO" / "TAKE1002.WAV", build_wav(2, 48000, 16, 48000));

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_CANCEL";
    request.copy_block_bytes = 4096;
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_CANCEL", "PRIMARY"));

    CancelToken cancel;
    Signal<CardIngestProgress> progress;
    progress.connect([&](const CardIngestProgress& state) {
        if (!cancel.is_cancelled() &&
            state.stage == CardIngestStage::Copying &&
            state.file_index >= 2 &&
            state.bytes_done > 0) {
            cancel.cancel_with_reason("smoke_cancel");
        }
    });

    auto run_result = CardIngest::run(request, nullptr, &progress, &cancel);
    require(!run_result.ok(), "expected ingest cancellation");
    require(run_result.error().code() == StatusCode::Cancelled,
            "unexpected cancellation status");

    const fs::path clone_root = root / "clones" / "INGEST_CANCEL";
    require(!fs::exists(clone_root), "cancelled ingest should roll back partial clone root");

    fs::remove_all(root, ec);
}

void assert_source_change_after_copy_rejected_and_rolled_back() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_source_change";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    write_binary(source_root / "AUDIO" / "TAKE2001.WAV", build_wav(2, 48000, 16, 48000));
    write_binary(source_root / "AUDIO" / "TAKE2002.WAV", build_wav(2, 48000, 16, 48000));

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SOURCE_CHANGE";
    request.copy_block_bytes = 4096;
    request.clone_targets.push_back(make_primary_target(root / "clones", "INGEST_SOURCE_CHANGE", "PRIMARY"));

    bool mutated_source = false;
    Signal<CardIngestProgress> progress;
    progress.connect([&](const CardIngestProgress& state) {
        if (!mutated_source &&
            state.stage == CardIngestStage::Copying &&
            state.file_index >= 1 &&
            state.bytes_done > 0) {
            mutated_source = true;
            write_binary(source_root / "AUDIO" / "TAKE_LATE.WAV", build_wav(1, 48000, 16, 12000));
        }
    });

    auto run_result = CardIngest::run(request, nullptr, &progress, nullptr);
    require(mutated_source, "expected source mutation during copy");
    require(!run_result.ok(), "expected source change to fail ingest");
    require(run_result.error().code() == StatusCode::FailedPrecondition,
            "unexpected source-change status");

    const fs::path clone_root = root / "clones" / "INGEST_SOURCE_CHANGE";
    require(!fs::exists(clone_root), "source-changed ingest should roll back clone root");

    fs::remove_all(root, ec);
}

void assert_reserved_windows_target_name_sanitized() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_smoke_reserved_name";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    write_binary(source_root / "AUDIO" / "TAKE9001.WAV", build_wav(1, 48000, 16, 12000));

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "RESERVED_NAME_TEST";

    CardCloneTarget target = make_primary_target(root / "clones", "NUL", "PRIMARY");
    request.clone_targets.push_back(target);

    auto run_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!run_result.ok()) {
        fail("reserved-name ingest run failed: " + run_result.error().to_string());
    }

    const CardIngestResult& result = run_result.value();
    const fs::path safe_root = root / "clones" / "_NUL";
    require(fs::exists(safe_root / "AUDIO" / "TAKE9001.WAV"),
            "reserved device name should be sanitized for clone folder");
    require(result.asset_root == hola::path::normalize(safe_root.generic_string()),
            "asset root should use sanitized folder name");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_basic_audio_ingest();
        assert_audio_recorder_projects_layout_registered();
        assert_audio_recorder_aiff_registered();
        assert_audio_recorder_aifc_registered();
        assert_audio_recorder_compressed_formats_registered();
        assert_probe_failures_reported_without_aborting_registration();
        assert_duplicate_clip_names_in_different_directories_stay_distinct();
        assert_spanned_clip_registration_aggregates_primary_probe_metadata();
        assert_p2_package_collates_multi_bucket_members();
        assert_p2_same_clip_names_stay_separate_across_packages();
        assert_xdcam_package_registration();
        assert_canon_xf_package_registration();
        assert_canon_xf_top_level_metadata_preserved_outside_clip_assets();
        assert_sony_bpav_clpr_package_registration();
        assert_sony_bpav_top_level_metadata_preserved_outside_clip_assets();
        assert_avchd_package_registration();
        assert_sony_xavcs_package_registration();
        assert_sidecar_package_registration();
        assert_image_sequence_registration();
        assert_dcim_raw_still_package_registration();
        assert_webm_directory_registered();
        assert_transport_stream_directory_registered();
        assert_blackmagic_raw_directory_registered();
        assert_blackmagic_raw_sidecar_registered_as_package();
        assert_redcode_raw_directory_registered();
        assert_arri_raw_directory_registered();
        assert_heic_dcim_still_registered();
        assert_cr3_dcim_still_with_preview_track_registered();
        assert_cr2_dcim_still_registered();
        assert_dng_dcim_still_registered();
        assert_nef_dcim_still_registered();
        assert_arw_dcim_still_registered();
        assert_volume_issues_reported();
        assert_empty_volume_rejected();
        assert_existing_asset_refreshed();
        assert_existing_asset_reused_by_checksum_across_clone_paths();
        assert_canon_crm_package_registered();
        assert_raw_package_plan_classified();
        assert_matching_existing_file_reused();
        assert_mismatched_existing_file_reuse_rejected();
        assert_collision_rejected();
        assert_cancel_rolls_back_partial_clone();
        assert_source_change_after_copy_rejected_and_rolled_back();
        assert_reserved_windows_target_name_sanitized();
        std::cout << "card_ingest_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        fail(std::string("unexpected exception: ") + e.what());
    }
}
