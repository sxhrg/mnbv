#include "hola/media_fmt/metadata.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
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

void push_u32_le(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>(value & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFFu));
}

void push_u16_le(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>(value & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
}

void push_u16_be(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
    bytes.push_back(static_cast<u8>(value & 0xFFu));
}

void push_u32_be(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
    bytes.push_back(static_cast<u8>(value & 0xFFu));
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

void push_i32_le(std::vector<u8>& bytes, i32 value) {
    push_u32_le(bytes, static_cast<u32>(value));
}

void push_u24_le(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>(value & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFFu));
}

void push_cstr(std::vector<u8>& bytes, std::string_view text) {
    bytes.insert(bytes.end(), text.begin(), text.end());
    bytes.push_back(0);
}

void push_fourcc(std::vector<u8>& bytes, const char (&tag)[5]) {
    bytes.insert(bytes.end(), tag, tag + 4);
}

void append_aiff_chunk(std::vector<u8>& bytes,
                       const char (&tag)[5],
                       const std::vector<u8>& payload) {
    push_fourcc(bytes, tag);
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

void push_attr(std::vector<u8>& header,
               std::string_view name,
               std::string_view type,
               const std::vector<u8>& value) {
    push_cstr(header, name);
    push_cstr(header, type);
    push_u32_le(header, static_cast<u32>(value.size()));
    header.insert(header.end(), value.begin(), value.end());
}

std::vector<u8> make_exr_box2i(i32 min_x, i32 min_y, i32 max_x, i32 max_y) {
    std::vector<u8> bytes;
    push_i32_le(bytes, min_x);
    push_i32_le(bytes, min_y);
    push_i32_le(bytes, max_x);
    push_i32_le(bytes, max_y);
    return bytes;
}

std::vector<u8> make_exr_channels() {
    std::vector<u8> bytes;
    const char* names[] = {"R", "G", "B", "A"};
    for (const char* name : names) {
        push_cstr(bytes, name);
        push_i32_le(bytes, 1); // HALF
        bytes.push_back(0);    // pLinear
        bytes.push_back(0);
        bytes.push_back(0);
        bytes.push_back(0);
        push_i32_le(bytes, 1); // xSampling
        push_i32_le(bytes, 1); // ySampling
    }
    bytes.push_back(0); // chlist terminator
    return bytes;
}

std::vector<u8> make_webp_vp8x(i32 width, i32 height) {
    require(width > 0 && height > 0, "webp fixture dimensions must be positive");

    std::vector<u8> bytes;
    push_fourcc(bytes, "RIFF");
    push_u32_le(bytes, 4u + 8u + 10u);
    push_fourcc(bytes, "WEBP");
    push_fourcc(bytes, "VP8X");
    push_u32_le(bytes, 10u);
    bytes.push_back(0); // flags
    bytes.push_back(0);
    bytes.push_back(0);
    bytes.push_back(0);
    push_u24_le(bytes, static_cast<u32>(width - 1));
    push_u24_le(bytes, static_cast<u32>(height - 1));
    return bytes;
}

std::vector<u8> make_minimal_bmff(std::string_view brand) {
    require(brand.size() == 4, "bmff brand must be four bytes");

    std::vector<u8> bytes;
    push_u32_be(bytes, 20u);
    push_fourcc(bytes, "ftyp");
    bytes.insert(bytes.end(), brand.begin(), brand.end());
    push_u32_be(bytes, 0u);
    bytes.insert(bytes.end(), brand.begin(), brand.end());
    return bytes;
}

void append_bmff_box(std::vector<u8>& bytes, std::string_view type, const std::vector<u8>& payload) {
    require(type.size() == 4, "bmff box type must be four bytes");
    push_u32_be(bytes, static_cast<u32>(8u + payload.size()));
    bytes.insert(bytes.end(), type.begin(), type.end());
    bytes.insert(bytes.end(), payload.begin(), payload.end());
}

void append_bmff_full_box(std::vector<u8>& bytes,
                          std::string_view type,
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

std::vector<u8> make_bmff_video_only(std::string_view brand,
                                     std::string_view sample_entry_type,
                                     u16 width,
                                     u16 height,
                                     u16 bit_depth,
                                     u32 timescale,
                                     u32 duration);

std::string make_xmp_packet(std::string_view title,
                            std::string_view description,
                            std::string_view creator,
                            std::string_view subject,
                            std::string_view create_date,
                            std::string_view rating) {
    std::string xml;
    xml += "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">";
    xml += "<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">";
    xml += "<rdf:Description xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\" ";
    xml += "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" ";
    xml += "xmp:CreateDate=\"" + std::string(create_date) + "\" ";
    xml += "xmp:Rating=\"" + std::string(rating) + "\">";
    xml += "<dc:title><rdf:Alt><rdf:li xml:lang=\"x-default\">" + std::string(title) +
           "</rdf:li></rdf:Alt></dc:title>";
    xml += "<dc:description><rdf:Alt><rdf:li xml:lang=\"x-default\">" +
           std::string(description) + "</rdf:li></rdf:Alt></dc:description>";
    xml += "<dc:creator><rdf:Seq><rdf:li>" + std::string(creator) +
           "</rdf:li></rdf:Seq></dc:creator>";
    xml += "<dc:subject><rdf:Bag><rdf:li>" + std::string(subject) +
           "</rdf:li></rdf:Bag></dc:subject>";
    xml += "</rdf:Description></rdf:RDF></x:xmpmeta>";
    return xml;
}

std::vector<u8> make_bmff_still_image(std::string_view brand,
                                      const std::vector<BmffStillDimensions>& properties,
                                      u16 primary_item_id,
                                      u8 primary_property_index,
                                      const std::vector<u8>& exif_tiff = {},
                                      u16 exif_item_id = 0u,
                                      std::string_view xmp_xml = {},
                                      u16 xmp_item_id = 0u) {
    require(!properties.empty(), "bmff still fixture must include at least one image property");
    if (primary_item_id != 0) {
        require(primary_property_index > 0 &&
                    primary_property_index <= static_cast<u8>(properties.size()),
                "bmff still fixture primary property index out of range");
    }
    if (!exif_tiff.empty()) {
        require(exif_item_id != 0, "bmff still fixture exif item id must be non-zero");
    }
    if (!xmp_xml.empty()) {
        require(xmp_item_id != 0, "bmff still fixture xmp item id must be non-zero");
        require(xmp_item_id != exif_item_id, "bmff still fixture metadata item ids must be unique");
    }

    std::vector<u8> bytes = make_minimal_bmff(brand);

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

    struct MetadataItemPayload {
        u16 item_id = 0;
        std::string_view item_type;
        std::string_view item_name;
        std::string_view content_type;
        std::vector<u8> payload;
    };

    std::vector<MetadataItemPayload> metadata_payloads;
    if (!exif_tiff.empty()) {
        MetadataItemPayload item;
        item.item_id = exif_item_id;
        item.item_type = "Exif";
        item.item_name = "Exif";
        item.payload.insert(item.payload.end(), exif_tiff.begin(), exif_tiff.end());
        item.payload.insert(item.payload.begin(), 4u, 0u);
        metadata_payloads.push_back(std::move(item));
    }

    if (!xmp_xml.empty()) {
        MetadataItemPayload item;
        item.item_id = xmp_item_id;
        item.item_type = "mime";
        item.item_name = "XMP";
        item.content_type = "application/rdf+xml";
        item.payload.insert(item.payload.end(), xmp_xml.begin(), xmp_xml.end());
        metadata_payloads.push_back(std::move(item));
    }

    if (!metadata_payloads.empty()) {
        std::vector<u8> infe_body;
        std::vector<u8> iinf_body;
        push_u16_be(iinf_body, static_cast<u16>(metadata_payloads.size()));
        for (const auto& item : metadata_payloads) {
            infe_body.clear();
            push_u16_be(infe_body, item.item_id);
            push_u16_be(infe_body, 0u);
            infe_body.insert(infe_body.end(), item.item_type.begin(), item.item_type.end());
            push_cstr(infe_body, item.item_name);
            if (item.item_type == "mime") {
                push_cstr(infe_body, item.content_type);
            }
            append_bmff_full_box(iinf_body, "infe", 2, 0, infe_body);
        }
        append_bmff_full_box(meta_children, "iinf", 0, 0, iinf_body);

        std::vector<u8> iloc_body;
        iloc_body.push_back(0x44u); // offset_size=4, length_size=4
        iloc_body.push_back(0x00u); // base_offset_size=0, index_size=0
        push_u16_be(iloc_body, static_cast<u16>(metadata_payloads.size()));
        std::vector<size_t> extent_offset_positions;
        for (const auto& item : metadata_payloads) {
            push_u16_be(iloc_body, item.item_id);
            push_u16_be(iloc_body, 0u); // data_reference_index
            push_u16_be(iloc_body, 1u); // extent_count
            extent_offset_positions.push_back(iloc_body.size());
            push_u32_be(iloc_body, 0u);
            push_u32_be(iloc_body, static_cast<u32>(item.payload.size()));
        }

        const u32 iloc_box_size = static_cast<u32>(8u + 4u + iloc_body.size());
        const u32 meta_box_size = static_cast<u32>(8u + 4u + meta_children.size() + iloc_box_size);
        u32 mdat_payload_offset = static_cast<u32>(bytes.size()) + meta_box_size + 8u;
        for (size_t item_index = 0; item_index < metadata_payloads.size(); ++item_index) {
            const size_t extent_offset_pos = extent_offset_positions[item_index];
            iloc_body[extent_offset_pos + 0] = static_cast<u8>((mdat_payload_offset >> 24) & 0xFFu);
            iloc_body[extent_offset_pos + 1] = static_cast<u8>((mdat_payload_offset >> 16) & 0xFFu);
            iloc_body[extent_offset_pos + 2] = static_cast<u8>((mdat_payload_offset >> 8) & 0xFFu);
            iloc_body[extent_offset_pos + 3] = static_cast<u8>(mdat_payload_offset & 0xFFu);
            mdat_payload_offset += static_cast<u32>(metadata_payloads[item_index].payload.size());
        }
        append_bmff_full_box(meta_children, "iloc", 0, 0, iloc_body);
    }

    std::vector<u8> meta_payload(4u, 0u);
    meta_payload.insert(meta_payload.end(), meta_children.begin(), meta_children.end());
    append_bmff_box(bytes, "meta", meta_payload);
    if (!metadata_payloads.empty()) {
        std::vector<u8> metadata_payload;
        for (const auto& item : metadata_payloads) {
            metadata_payload.insert(metadata_payload.end(), item.payload.begin(), item.payload.end());
        }
        append_bmff_box(bytes, "mdat", metadata_payload);
    }
    return bytes;
}

std::vector<u8> make_bmff_still_image_with_preview_video(
    std::string_view brand,
    const std::vector<BmffStillDimensions>& properties,
    u16 primary_item_id,
    u8 primary_property_index,
    u16 preview_width,
    u16 preview_height,
    u32 preview_timescale,
    u32 preview_duration,
    const std::vector<u8>& exif_tiff = {},
    u16 exif_item_id = 0u) {
    std::vector<u8> bytes = make_bmff_still_image(brand,
                                                  properties,
                                                  primary_item_id,
                                                  primary_property_index,
                                                  exif_tiff,
                                                  exif_item_id);
    std::vector<u8> preview = make_bmff_video_only(brand,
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

std::vector<u8> make_minimal_mp4_with_mvhd(std::string_view brand, u32 timescale, u32 duration) {
    require(timescale > 0, "mp4 timescale must be positive");

    std::vector<u8> bytes = make_minimal_bmff(brand);

    std::vector<u8> mvhd_payload;
    push_u32_be(mvhd_payload, 0u); // version 0 + flags
    push_u32_be(mvhd_payload, 0u); // creation_time
    push_u32_be(mvhd_payload, 0u); // modification_time
    push_u32_be(mvhd_payload, timescale);
    push_u32_be(mvhd_payload, duration);

    std::vector<u8> moov_payload;
    append_bmff_box(moov_payload, "mvhd", mvhd_payload);
    append_bmff_box(bytes, "moov", moov_payload);
    return bytes;
}

std::vector<u8> make_bmff_audio_only(std::string_view brand,
                                     std::string_view sample_entry_type,
                                     u16 channels,
                                     u16 bits_per_sample,
                                     u32 sample_rate,
                                     u32 timescale,
                                     u32 duration) {
    require(brand.size() == 4, "bmff audio fixture brand must be four bytes");
    require(sample_entry_type.size() == 4, "bmff audio fixture sample entry must be four bytes");
    require(channels > 0, "bmff audio fixture channels must be positive");
    require(bits_per_sample > 0, "bmff audio fixture bit depth must be positive");
    require(sample_rate > 0, "bmff audio fixture sample rate must be positive");
    require(timescale > 0, "bmff audio fixture timescale must be positive");

    std::vector<u8> bytes = make_minimal_bmff(brand);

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
    push_fourcc(hdlr_body, "soun");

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

std::vector<u8> make_bmff_video_only(std::string_view brand,
                                     std::string_view sample_entry_type,
                                     u16 width,
                                     u16 height,
                                     u16 bit_depth,
                                     u32 timescale,
                                     u32 duration) {
    require(brand.size() == 4, "bmff video fixture brand must be four bytes");
    require(sample_entry_type.size() == 4, "bmff video fixture sample entry must be four bytes");
    require(width > 0, "bmff video fixture width must be positive");
    require(height > 0, "bmff video fixture height must be positive");
    require(bit_depth > 0, "bmff video fixture bit depth must be positive");
    require(timescale > 0, "bmff video fixture timescale must be positive");

    std::vector<u8> bytes = make_minimal_bmff(brand);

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
    push_fourcc(hdlr_body, "vide");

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

std::vector<u8> make_aiff(u16 channels,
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

    std::vector<u8> bytes;
    push_fourcc(bytes, "FORM");
    push_u32_be(bytes, static_cast<u32>(form_payload.size()));
    bytes.insert(bytes.end(), form_payload.begin(), form_payload.end());
    return bytes;
}

std::vector<u8> make_flac(u8 channels,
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
    push_fourcc(bytes, "fLaC");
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

std::vector<u8> make_aac_adts(u8 channels,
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

std::vector<u8> make_mp3(u8 channels,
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
        | (0x3u << 19) // MPEG 1
        | (0x1u << 17) // Layer III
        | (0x1u << 16) // no CRC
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

    push_fourcc(bytes, "OggS");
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

std::vector<u8> make_ogg_opus(u8 channels,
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

std::vector<u8> make_ebml_uint(u64 value) {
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

std::vector<u8> make_ebml_float64(f64 value) {
    u64 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));

    std::vector<u8> bytes;
    push_u64_be(bytes, bits);
    return bytes;
}

std::vector<u8> make_ebml_string(std::string_view value) {
    return std::vector<u8>(value.begin(), value.end());
}

std::vector<u8> make_matroska_audio_only(std::string_view doc_type,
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
    append_ebml_element(ebml_header, 0x4286u, make_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F7u, make_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F2u, make_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x42F3u, make_ebml_uint(8u));
    append_ebml_element(ebml_header, 0x4282u, make_ebml_string(doc_type));
    append_ebml_element(ebml_header, 0x4287u, make_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x4285u, make_ebml_uint(2u));

    std::vector<u8> info;
    append_ebml_element(info, 0x2AD7B1u, make_ebml_uint(1000000u));
    append_ebml_element(info, 0x4489u, make_ebml_float64(duration_seconds * 1000.0));

    std::vector<u8> audio;
    append_ebml_element(audio, 0xB5u, make_ebml_float64(static_cast<f64>(sample_rate)));
    append_ebml_element(audio, 0x9Fu, make_ebml_uint(channels));
    append_ebml_element(audio, 0x6264u, make_ebml_uint(bit_depth));

    std::vector<u8> track_entry;
    append_ebml_element(track_entry, 0xD7u, make_ebml_uint(1u));
    append_ebml_element(track_entry, 0x83u, make_ebml_uint(2u));
    append_ebml_element(track_entry, 0x86u, make_ebml_string(codec_id));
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

std::vector<u8> make_webm_video_only(std::string_view codec_id,
                                     u32 width,
                                     u32 height,
                                     u64 default_duration_ns,
                                     f64 duration_seconds) {
    require(!codec_id.empty(), "webm fixture codec id must be non-empty");
    require(width > 0u && height > 0u, "webm fixture dimensions must be positive");
    require(default_duration_ns > 0u, "webm fixture default duration must be positive");
    require(duration_seconds > 0.0, "webm fixture duration must be positive");

    std::vector<u8> ebml_header;
    append_ebml_element(ebml_header, 0x4286u, make_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F7u, make_ebml_uint(1u));
    append_ebml_element(ebml_header, 0x42F2u, make_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x42F3u, make_ebml_uint(8u));
    append_ebml_element(ebml_header, 0x4282u, make_ebml_string("webm"));
    append_ebml_element(ebml_header, 0x4287u, make_ebml_uint(4u));
    append_ebml_element(ebml_header, 0x4285u, make_ebml_uint(2u));

    std::vector<u8> info;
    append_ebml_element(info, 0x2AD7B1u, make_ebml_uint(1000000u));
    append_ebml_element(info, 0x4489u, make_ebml_float64(duration_seconds * 1000.0));

    std::vector<u8> video;
    append_ebml_element(video, 0xB0u, make_ebml_uint(width));
    append_ebml_element(video, 0xBAu, make_ebml_uint(height));

    std::vector<u8> track_entry;
    append_ebml_element(track_entry, 0xD7u, make_ebml_uint(1u));
    append_ebml_element(track_entry, 0x83u, make_ebml_uint(1u));
    append_ebml_element(track_entry, 0x86u, make_ebml_string(codec_id));
    append_ebml_element(track_entry, 0x23E383u, make_ebml_uint(default_duration_ns));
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

std::vector<u8> make_minimal_exr(i32 width, i32 height) {
    require(width > 0 && height > 0, "exr fixture dimensions must be positive");

    std::vector<u8> header;
    push_u32_le(header, 20000630u);
    push_u32_le(header, 2u);

    push_attr(header, "channels", "chlist", make_exr_channels());
    push_attr(header, "compression", "compression", std::vector<u8>{0});
    push_attr(header, "dataWindow", "box2i", make_exr_box2i(0, 0, width - 1, height - 1));
    push_attr(header, "displayWindow", "box2i", make_exr_box2i(0, 0, width - 1, height - 1));
    push_attr(header, "lineOrder", "lineOrder", std::vector<u8>{0});
    push_attr(header, "pixelAspectRatio", "float", std::vector<u8>{0x00, 0x00, 0x80, 0x3F});
    push_attr(header, "screenWindowCenter", "v2f",
              std::vector<u8>{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    push_attr(header, "screenWindowWidth", "float", std::vector<u8>{0x00, 0x00, 0x80, 0x3F});
    header.push_back(0); // header terminator

    return header;
}

std::vector<u8> make_exif_tiff(i32 width,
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

std::vector<u8> make_minimal_jpeg_with_exif(i32 width,
                                            i32 height,
                                            i32 orientation) {
    std::vector<u8> bytes;
    const auto tiff = make_exif_tiff(width,
                                     height,
                                     orientation,
                                     "HoLaCam",
                                     "SmokeCam",
                                     "2026:03:31 20:02:00");

    bytes.push_back(0xFF);
    bytes.push_back(0xD8);

    bytes.push_back(0xFF);
    bytes.push_back(0xE1);
    push_u16_be(bytes, static_cast<u16>(2u + 6u + tiff.size()));
    bytes.push_back('E');
    bytes.push_back('x');
    bytes.push_back('i');
    bytes.push_back('f');
    bytes.push_back(0);
    bytes.push_back(0);
    bytes.insert(bytes.end(), tiff.begin(), tiff.end());

    bytes.push_back(0xFF);
    bytes.push_back(0xC0);
    push_u16_be(bytes, 17u);
    bytes.push_back(8);
    push_u16_be(bytes, static_cast<u16>(height));
    push_u16_be(bytes, static_cast<u16>(width));
    bytes.push_back(3);
    bytes.insert(bytes.end(), {0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01});

    bytes.push_back(0xFF);
    bytes.push_back(0xDA);
    push_u16_be(bytes, 12u);
    bytes.insert(bytes.end(), {0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00});
    bytes.insert(bytes.end(), {0x00, 0xFF, 0x00, 0x01});
    bytes.push_back(0xFF);
    bytes.push_back(0xD9);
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

void assert_webp_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "webp probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::WebP, "webp container mismatch");
    require(metadata.video_stream_count() == 1, "webp should expose a single video stream");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "webp should expose a video stream");
    require(stream->width == 640, "webp width mismatch");
    require(stream->height == 360, "webp height mismatch");
    require(stream->bit_depth == 8, "webp bit depth mismatch");
    require(stream->frame_count == 1, "webp should be a single-frame image");
}

void assert_exr_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "OpenEXR probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::EXR, "OpenEXR container mismatch");
    require(metadata.video_stream_count() == 1, "OpenEXR should expose a single video stream");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "OpenEXR should expose a video stream");
    require(stream->width == 1920, "OpenEXR width mismatch");
    require(stream->height == 1080, "OpenEXR height mismatch");
    require(stream->bit_depth == 16, "OpenEXR bit depth mismatch");
    require(stream->pixel_format == "rgba", "OpenEXR pixel format mismatch");
}

void assert_mp4_probe(const fs::path& file_path, i64 expected_file_size, f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "mp4 probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::MP4, "mp4 container mismatch");
    require(metadata.file_path == file_path.string(), "mp4 file path mismatch");
    require(metadata.file_size == expected_file_size, "mp4 file size mismatch");
    require(metadata.duration_seconds == expected_duration_seconds,
            "mp4 duration mismatch: expected " + std::to_string(expected_duration_seconds)
                + ", got " + std::to_string(metadata.duration_seconds));
    require(metadata.video_stream_count() == 0, "mp4 should not expose synthetic video streams");
    require(metadata.audio_stream_count() == 0, "mp4 should not expose synthetic audio streams");
    require(metadata.first_video_stream() == nullptr, "mp4 should not expose a video stream");
    require(metadata.first_audio_stream() == nullptr, "mp4 should not expose an audio stream");
    require(metadata.streams.empty(), "mp4 should not expose synthetic streams");
}

void assert_m4a_probe(const fs::path& file_path, i64 expected_file_size, f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "m4a probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::MP4, "m4a container mismatch");
    require(metadata.file_path == file_path.string(), "m4a file path mismatch");
    require(metadata.file_size == expected_file_size, "m4a file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "m4a duration mismatch");
    require(metadata.video_stream_count() == 0, "m4a should not expose a video stream");
    require(metadata.audio_stream_count() == 1, "m4a should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "m4a should expose an audio stream");
    require(stream->codec_name == "mp4a", "m4a codec mismatch");
    require(stream->sample_rate == 48000, "m4a sample rate mismatch");
    require(stream->channels == 2, "m4a channel count mismatch");
    require(stream->bits_per_sample == 16, "m4a bit depth mismatch");
    require(std::abs(stream->duration_seconds - expected_duration_seconds) < 1e-6,
            "m4a stream duration mismatch");
}

void assert_aiff_probe(const fs::path& file_path,
                       i64 expected_file_size,
                       f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(),
            "aiff probe should succeed: " +
                (result.ok() ? std::string() : result.error().to_string()));

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::AIFF, "aiff container mismatch");
    require(metadata.file_path == file_path.string(), "aiff file path mismatch");
    require(metadata.file_size == expected_file_size, "aiff file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "aiff duration mismatch");
    require(metadata.audio_stream_count() == 1, "aiff should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "aiff should expose an audio stream");
    require(stream->sample_rate == 48000, "aiff sample rate mismatch");
    require(stream->channels == 2, "aiff channel count mismatch");
    require(stream->bits_per_sample == 24, "aiff bit depth mismatch");
    require(stream->frame_count == 48000, "aiff sample-frame count mismatch");
    require(stream->codec_name == "pcm_s24be", "aiff codec mismatch");
}

void assert_aifc_probe(const fs::path& file_path,
                       i64 expected_file_size,
                       f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "aifc probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::AIFF, "aifc container mismatch");
    require(metadata.file_path == file_path.string(), "aifc file path mismatch");
    require(metadata.file_size == expected_file_size, "aifc file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "aifc duration mismatch");
    require(metadata.audio_stream_count() == 1, "aifc should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "aifc should expose an audio stream");
    require(stream->sample_rate == 48000, "aifc sample rate mismatch");
    require(stream->channels == 2, "aifc channel count mismatch");
    require(stream->bits_per_sample == 16, "aifc bit depth mismatch");
    require(stream->frame_count == 48000, "aifc sample-frame count mismatch");
    require(stream->codec_name == "aifc", "aifc codec mismatch");
}

void assert_flac_probe(const fs::path& file_path,
                       i64 expected_file_size,
                       f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "flac probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::FLAC, "flac container mismatch");
    require(metadata.file_size == expected_file_size, "flac file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "flac duration mismatch");
    require(metadata.audio_stream_count() == 1, "flac should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "flac should expose an audio stream");
    require(stream->codec_name == "flac", "flac codec mismatch");
    require(stream->sample_rate == 48000, "flac sample rate mismatch");
    require(stream->channels == 2, "flac channel count mismatch");
    require(stream->bits_per_sample == 24, "flac bit depth mismatch");
    require(stream->frame_count == 48000, "flac sample count mismatch");
}

void assert_aac_probe(const fs::path& file_path,
                      i64 expected_file_size,
                      f64 expected_duration_seconds,
                      i64 expected_sample_count) {
    auto result = probe(file_path.string());
    require(result.ok(), "aac probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::AAC, "aac container mismatch");
    require(metadata.file_size == expected_file_size, "aac file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "aac duration mismatch");
    require(metadata.audio_stream_count() == 1, "aac should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "aac should expose an audio stream");
    require(stream->codec_name == "aac", "aac codec mismatch");
    require(stream->sample_rate == 48000, "aac sample rate mismatch");
    require(stream->channels == 2, "aac channel count mismatch");
    require(stream->frame_count == expected_sample_count, "aac sample count mismatch");
}

void assert_mp3_probe(const fs::path& file_path,
                      i64 expected_file_size,
                      f64 expected_duration_seconds,
                      i64 expected_sample_count) {
    auto result = probe(file_path.string());
    require(result.ok(), "mp3 probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::MP3, "mp3 container mismatch");
    require(metadata.file_size == expected_file_size, "mp3 file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "mp3 duration mismatch");
    require(metadata.audio_stream_count() == 1, "mp3 should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "mp3 should expose an audio stream");
    require(stream->codec_name == "mp3", "mp3 codec mismatch");
    require(stream->sample_rate == 48000, "mp3 sample rate mismatch");
    require(stream->channels == 2, "mp3 channel count mismatch");
    require(stream->frame_count == expected_sample_count, "mp3 sample count mismatch");
}

void assert_ogg_opus_probe(const fs::path& file_path,
                           i64 expected_file_size,
                           f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "ogg probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::OGG, "ogg container mismatch");
    require(metadata.file_size == expected_file_size, "ogg file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "ogg duration mismatch");
    require(metadata.audio_stream_count() == 1, "ogg should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "ogg should expose an audio stream");
    require(stream->codec_name == "opus", "ogg codec mismatch");
    require(stream->sample_rate == 48000, "ogg sample rate mismatch");
    require(stream->channels == 2, "ogg channel count mismatch");
    require(stream->frame_count == 48000, "ogg sample count mismatch");
}

void assert_mka_probe(const fs::path& file_path,
                      i64 expected_file_size,
                      f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "mka probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::MKV, "mka container mismatch");
    require(metadata.file_size == expected_file_size, "mka file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "mka duration mismatch");
    require(metadata.video_stream_count() == 0, "mka should not expose a video stream");
    require(metadata.audio_stream_count() == 1, "mka should expose a single audio stream");
    const StreamInfo* stream = metadata.first_audio_stream();
    require(stream != nullptr, "mka should expose an audio stream");
    require(stream->codec_name == "opus", "mka codec mismatch");
    require(stream->sample_rate == 48000, "mka sample rate mismatch");
    require(stream->channels == 2, "mka channel count mismatch");
    require(stream->bits_per_sample == 16, "mka bit depth mismatch");
    require(stream->frame_count == 48000, "mka sample count mismatch");
}

void assert_webm_probe(const fs::path& file_path,
                       i64 expected_file_size,
                       f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "webm probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::WebM, "webm container mismatch");
    require(metadata.file_size == expected_file_size, "webm file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "webm duration mismatch");
    require(metadata.video_stream_count() == 1, "webm should expose a single video stream");
    require(metadata.audio_stream_count() == 0, "webm should not expose audio streams");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "webm should expose a video stream");
    require(stream->codec_name == "vp9", "webm codec mismatch");
    require(stream->width == 1920, "webm width mismatch");
    require(stream->height == 1080, "webm height mismatch");
    require(std::abs(stream->frame_rate - 20.0) < 1e-6, "webm frame-rate mismatch");
    require(stream->frame_count == 20, "webm frame-count mismatch");
    require(std::abs(stream->duration_seconds - expected_duration_seconds) < 1e-6,
            "webm stream duration mismatch");
}

void assert_jpeg_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "jpeg probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::JPEG, "jpeg container mismatch");
    require(metadata.video_stream_count() == 1, "jpeg should expose a single video stream");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "jpeg should expose a video stream");
    require(stream->codec_name == "jpeg", "jpeg codec mismatch");
    require(stream->width == 4032, "jpeg width mismatch");
    require(stream->height == 3024, "jpeg height mismatch");
    require(stream->bit_depth == 8, "jpeg bit depth mismatch");
    require(stream->pixel_format == "rgb", "jpeg pixel format mismatch");
    require(metadata.tags.at("Make") == "HoLaCam", "jpeg EXIF make mismatch");
    require(metadata.tags.at("Model") == "SmokeCam", "jpeg EXIF model mismatch");
    require(metadata.tags.at("Orientation") == "6", "jpeg EXIF orientation mismatch");
    require(metadata.tags.at("DateTimeOriginal") == "2026:03:31 20:02:00",
            "jpeg EXIF datetime mismatch");
}

void assert_tiff_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "tiff probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::TIFF, "tiff container mismatch");
    require(metadata.video_stream_count() == 1, "tiff should expose a single video stream");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "tiff should expose a video stream");
    require(stream->codec_name == "tiff", "tiff codec mismatch");
    require(stream->width == 1200, "tiff width mismatch");
    require(stream->height == 800, "tiff height mismatch");
    require(stream->bit_depth == 8, "tiff bit depth mismatch");
    require(metadata.tags.at("Make") == "HoLaCam", "tiff EXIF make mismatch");
    require(metadata.tags.at("Model") == "SmokeCam", "tiff EXIF model mismatch");
    require(metadata.tags.at("Orientation") == "3", "tiff EXIF orientation mismatch");
    require(metadata.tags.at("DateTimeOriginal") == "2026:03:31 20:02:00",
            "tiff EXIF datetime mismatch");
}

void assert_dng_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "dng probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::DNG, "dng container mismatch");
    require(metadata.video_stream_count() == 1, "dng should expose a single still-image stream");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "dng should expose a video stream");
    require(stream->codec_name == "DNG", "dng codec mismatch");
    require(stream->width == 6048, "dng width mismatch");
    require(stream->height == 4024, "dng height mismatch");
    require(stream->bit_depth == 8, "dng bit depth mismatch");
    require(metadata.tags.at("Make") == "HoLaCam", "dng EXIF make mismatch");
    require(metadata.tags.at("Model") == "SmokeRaw", "dng EXIF model mismatch");
    require(metadata.tags.at("Orientation") == "1", "dng EXIF orientation mismatch");
    require(metadata.tags.at("DateTimeOriginal") == "2026:04:03 21:14:00",
            "dng EXIF datetime mismatch");
}

void assert_nef_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "nef probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::NEF, "nef container mismatch");
    require(metadata.video_stream_count() == 1, "nef should expose a single still-image stream");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "nef should expose a video stream");
    require(stream->codec_name == "Nikon NEF", "nef codec mismatch");
    require(stream->width == 8256, "nef width mismatch");
    require(stream->height == 5504, "nef height mismatch");
    require(stream->bit_depth == 8, "nef bit depth mismatch");
    require(metadata.tags.at("Make") == "Nikon", "nef EXIF make mismatch");
    require(metadata.tags.at("Model") == "SmokeZ9", "nef EXIF model mismatch");
    require(metadata.tags.at("Orientation") == "1", "nef EXIF orientation mismatch");
    require(metadata.tags.at("DateTimeOriginal") == "2026:04:04 09:12:00",
            "nef EXIF datetime mismatch");
}

void assert_arw_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "arw probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::ARW, "arw container mismatch");
    require(metadata.video_stream_count() == 1, "arw should expose a single still-image stream");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "arw should expose a video stream");
    require(stream->codec_name == "Sony ARW", "arw codec mismatch");
    require(stream->width == 7008, "arw width mismatch");
    require(stream->height == 4672, "arw height mismatch");
    require(stream->bit_depth == 8, "arw bit depth mismatch");
    require(metadata.tags.at("Make") == "Sony", "arw EXIF make mismatch");
    require(metadata.tags.at("Model") == "SmokeA1", "arw EXIF model mismatch");
    require(metadata.tags.at("Orientation") == "1", "arw EXIF orientation mismatch");
    require(metadata.tags.at("DateTimeOriginal") == "2026:04:04 09:18:00",
            "arw EXIF datetime mismatch");
}

void assert_heif_primary_item_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "heif probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::HEIF, "heif container mismatch");
    require(metadata.video_stream_count() == 1, "heif should expose a single still-image stream");
    require(metadata.audio_stream_count() == 0, "heif should not expose audio streams");
    require(metadata.duration_seconds == 0.0, "heif still should not expose duration");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "heif should expose a video stream");
    require(stream->codec_name == "HEIF", "heif codec mismatch");
    require(stream->width == 4032, "heif width mismatch");
    require(stream->height == 3024, "heif height mismatch");
    require(stream->frame_count == 1, "heif still should report a single frame");
    require(stream->pixel_format == "unknown", "heif pixel format mismatch");
    require(metadata.tags.at("Make") == "HoLaCam", "heif EXIF make mismatch");
    require(metadata.tags.at("Model") == "HeifSmoke", "heif EXIF model mismatch");
    require(metadata.tags.at("Orientation") == "6", "heif EXIF orientation mismatch");
    require(metadata.tags.at("DateTimeOriginal") == "2026:04:03 21:18:00",
            "heif EXIF datetime mismatch");
    require(metadata.tags.at("Title") == "HEIF Slate", "heif XMP title mismatch");
    require(metadata.tags.at("Description") == "Primary BMFF still image",
            "heif XMP description mismatch");
    require(metadata.tags.at("Creator") == "Media Team", "heif XMP creator mismatch");
    require(metadata.tags.at("Subject") == "camera ingest", "heif XMP subject mismatch");
    require(metadata.tags.at("CreateDate") == "2026-04-03T21:18:00Z",
            "heif XMP create date mismatch");
    require(metadata.tags.at("Rating") == "4", "heif XMP rating mismatch");
}

void assert_heif_primary_item_overrides_preview_track_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "heif preview-track probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::HEIF, "heif preview-track container mismatch");
    require(metadata.video_stream_count() == 1,
            "heif preview-track fixture should still expose a single still-image stream");
    require(metadata.audio_stream_count() == 0,
            "heif preview-track fixture should not expose audio streams");
    require(metadata.duration_seconds == 0.0,
            "heif preview-track fixture should not expose preview duration");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "heif preview-track fixture should expose a video stream");
    require(stream->codec_name == "HEIF",
            "heif preview-track fixture should preserve still-image codec name");
    require(stream->width == 4032,
            "heif preview-track fixture should prefer primary-item width over preview track");
    require(stream->height == 3024,
            "heif preview-track fixture should prefer primary-item height over preview track");
    require(stream->frame_count == 1,
            "heif preview-track fixture should still report a single frame");
}

void assert_cr3_still_probe(const fs::path& file_path) {
    auto result = probe(file_path.string());
    require(result.ok(), "cr3 probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::CR3, "cr3 container mismatch");
    require(metadata.video_stream_count() == 1, "cr3 should expose a single still-image stream");
    require(metadata.audio_stream_count() == 0, "cr3 should not expose audio streams");
    require(metadata.duration_seconds == 0.0, "cr3 still should not expose duration");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "cr3 should expose a video stream");
    require(stream->codec_name == "Canon CR3", "cr3 codec mismatch");
    require(stream->width == 6000, "cr3 width mismatch");
    require(stream->height == 4000, "cr3 height mismatch");
    require(stream->frame_count == 1, "cr3 still should report a single frame");
    require(stream->pixel_format == "unknown", "cr3 pixel format mismatch");
    require(metadata.tags.at("Make") == "Canon", "cr3 EXIF make mismatch");
    require(metadata.tags.at("Model") == "SmokeR5", "cr3 EXIF model mismatch");
    require(metadata.tags.at("Orientation") == "1", "cr3 EXIF orientation mismatch");
    require(metadata.tags.at("DateTimeOriginal") == "2026:04:03 21:19:00",
            "cr3 EXIF datetime mismatch");
}

void assert_canon_crm_probe(const fs::path& file_path,
                            i64 expected_file_size,
                            f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "crm probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::CRM, "crm container mismatch");
    require(metadata.file_size == expected_file_size, "crm file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "crm duration mismatch");
    require(metadata.video_stream_count() == 1, "crm should expose a single video stream");
    require(metadata.audio_stream_count() == 0, "crm should not expose audio streams");
    require(metadata.bitrate > 0, "crm should expose a bitrate");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "crm should expose a video stream");
    require(stream->codec_name == "Canon CRM", "crm codec mismatch");
    require(stream->width == 8192, "crm width mismatch");
    require(stream->height == 4320, "crm height mismatch");
    require(stream->bit_depth == 12, "crm bit depth mismatch");
    require(std::abs(stream->duration_seconds - expected_duration_seconds) < 1e-6,
            "crm stream duration mismatch");
}

void assert_blackmagic_raw_probe(const fs::path& file_path,
                                 i64 expected_file_size,
                                 f64 expected_duration_seconds) {
    auto result = probe(file_path.string());
    require(result.ok(), "braw probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::BRAW, "braw container mismatch");
    require(metadata.file_size == expected_file_size, "braw file size mismatch");
    require(std::abs(metadata.duration_seconds - expected_duration_seconds) < 1e-6,
            "braw duration mismatch");
    require(metadata.video_stream_count() == 1, "braw should expose a single video stream");
    require(metadata.audio_stream_count() == 0, "braw should not expose audio streams");
    require(metadata.bitrate > 0, "braw should expose a bitrate");
    const StreamInfo* stream = metadata.first_video_stream();
    require(stream != nullptr, "braw should expose a video stream");
    require(stream->codec_name == "Blackmagic RAW", "braw codec mismatch");
    require(stream->width == 4096, "braw width mismatch");
    require(stream->height == 2160, "braw height mismatch");
    require(stream->bit_depth == 12, "braw bit depth mismatch");
    require(std::abs(stream->duration_seconds - expected_duration_seconds) < 1e-6,
            "braw stream duration mismatch");
}

void assert_arri_raw_probe(const fs::path& file_path,
                           i64 expected_file_size) {
    const auto by_extension = detect_by_extension(file_path.string());
    require(by_extension.format == ContainerFormat::ARI, "ARRIRAW extension format mismatch");
    require(by_extension.is_video, "ARRIRAW extension should classify as video");

    auto detected = detect_format(file_path.string());
    require(detected.ok(), "ARRIRAW detection should succeed");
    require(detected.value().format == ContainerFormat::ARI, "ARRIRAW detect_format mismatch");
    require(detected.value().is_video, "ARRIRAW detect_format should classify as video");

    auto result = probe(file_path.string());
    require(result.ok(), "ARRIRAW probe should succeed");

    const MediaMetadata& metadata = result.value();
    require(metadata.container == ContainerFormat::ARI, "ARRIRAW probe container mismatch");
    require(metadata.file_size == expected_file_size, "ARRIRAW file size mismatch");
    require(metadata.duration_seconds == 0.0, "ARRIRAW fixture should not infer duration");
    require(metadata.video_stream_count() == 0, "ARRIRAW fixture should not expose synthetic streams");
    require(metadata.audio_stream_count() == 0, "ARRIRAW fixture should not expose audio streams");
    require(is_media_file(file_path.string()), "ARRIRAW should be treated as media");
}

void assert_canon_raw_detection(const fs::path& crm_path,
                                const fs::path& cr3_path) {
    auto crm_detected = detect_format(crm_path.string());
    require(crm_detected.ok(), "Canon CRM detection should succeed");
    require(crm_detected.value().format == ContainerFormat::CRM, "Canon CRM format mismatch");
    require(crm_detected.value().is_video, "Canon CRM should classify as video");
    require(is_media_file(crm_path.string()), "Canon CRM should be treated as media");

    auto cr3_detected = detect_format(cr3_path.string());
    require(cr3_detected.ok(), "Canon CR3 detection should succeed");
    require(cr3_detected.value().format == ContainerFormat::CR3, "Canon CR3 format mismatch");
    require(cr3_detected.value().is_image, "Canon CR3 should classify as image");
    require(is_media_file(cr3_path.string()), "Canon CR3 should be treated as media");
}

void assert_dng_detection(const fs::path& dng_path) {
    const auto by_extension = detect_by_extension(dng_path.string());
    require(by_extension.format == ContainerFormat::DNG, "DNG extension format mismatch");
    require(by_extension.is_image, "DNG extension should classify as image");

    auto detected = detect_format(dng_path.string());
    require(detected.ok(), "DNG detection should succeed");
    require(detected.value().format == ContainerFormat::DNG, "DNG detect_format mismatch");
    require(detected.value().is_image, "DNG detect_format should classify as image");
    require(is_media_file(dng_path.string()), "DNG should be treated as media");
}

void assert_tiff_raw_detection(const fs::path& raw_path,
                               ContainerFormat expected_format) {
    const auto by_extension = detect_by_extension(raw_path.string());
    require(by_extension.format == expected_format, "tiff raw extension format mismatch");
    require(by_extension.is_image, "tiff raw extension should classify as image");

    auto detected = detect_format(raw_path.string());
    require(detected.ok(), "tiff raw detection should succeed");
    require(detected.value().format == expected_format, "tiff raw detect_format mismatch");
    require(detected.value().is_image, "tiff raw detect_format should classify as image");
    require(is_media_file(raw_path.string()), "tiff raw should be treated as media");
}

void assert_transport_stream_detection(const fs::path& mts_path,
                                       const fs::path& m2ts_path,
                                       i64 expected_file_size) {
    const auto mts_by_extension = detect_by_extension(mts_path.string());
    require(mts_by_extension.format == ContainerFormat::MPEGTS, "MTS extension format mismatch");
    require(mts_by_extension.is_video, "MTS should classify as video");

    const auto m2ts_by_extension = detect_by_extension(m2ts_path.string());
    require(m2ts_by_extension.format == ContainerFormat::MPEGTS, "M2TS extension format mismatch");
    require(m2ts_by_extension.is_video, "M2TS should classify as video");

    auto mts_detected = detect_format(mts_path.string());
    require(mts_detected.ok(), "MTS detect_format should succeed");
    require(mts_detected.value().format == ContainerFormat::MPEGTS, "MTS detect_format mismatch");

    auto metadata = probe(mts_path.string());
    require(metadata.ok(), "MTS probe should succeed");
    require(metadata.value().container == ContainerFormat::MPEGTS, "MTS probe container mismatch");
    require(metadata.value().file_size == expected_file_size, "MTS file size mismatch");
    require(metadata.value().streams.empty(), "MTS fixture should not expose synthetic streams");

    require(is_media_file(mts_path.string()), "MTS should be treated as media");
    require(is_media_file(m2ts_path.string()), "M2TS should be treated as media");
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "hola_media_fmt_metadata_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    try {
        const fs::path webp_path = root / "fixture.webp";
        const fs::path exr_path = root / "fixture.exr";
        const fs::path mp4_path = root / "fixture.mp4";
        const fs::path m4a_path = root / "fixture.m4a";
        const fs::path aiff_path = root / "fixture.aiff";
        const fs::path aifc_path = root / "fixture.aifc";
        const fs::path flac_path = root / "fixture.flac";
        const fs::path aac_path = root / "fixture.aac";
        const fs::path mp3_path = root / "fixture.mp3";
        const fs::path ogg_path = root / "fixture.ogg";
        const fs::path opus_path = root / "fixture.opus";
        const fs::path mka_path = root / "fixture.mka";
        const fs::path webm_path = root / "fixture.webm";
        const fs::path jpeg_path = root / "fixture.jpg";
        const fs::path tiff_path = root / "fixture.tif";
        const fs::path dng_path = root / "fixture.dng";
        const fs::path nef_path = root / "fixture.nef";
        const fs::path arw_path = root / "fixture.arw";
        const fs::path heif_path = root / "fixture.heic";
        const fs::path heif_preview_path = root / "fixture_preview.heic";
        const fs::path crm_path = root / "fixture.crm";
        const fs::path braw_path = root / "fixture.braw";
        const fs::path ari_path = root / "fixture.ari";
        const fs::path cr3_path = root / "fixture.cr3";
        const fs::path mts_path = root / "fixture.MTS";
        const fs::path m2ts_path = root / "fixture.m2ts";
        constexpr u32 kMp4Timescale = 1000u;
        constexpr u32 kMp4Duration = 4000u;
        constexpr u32 kRawVideoTimescale = 1000u;
        constexpr u32 kCanonCrmDuration = 5000u;
        constexpr u32 kBrawDuration = 2500u;
        constexpr u32 kAacFrameCount = 47u;
        constexpr u32 kMp3FrameCount = 42u;
        constexpr u64 kAudioTotalSamples = 48000u;
        const std::vector<u8> transport_stream = {
            0x47, 0x40, 0x11, 0x10, 0x00, 0x00, 0xB0, 0x0D,
            0x00, 0x01, 0xC1, 0x00, 0x00, 0x00, 0x01, 0xF0
        };

        write_binary_file(webp_path, make_webp_vp8x(640, 360));
        write_binary_file(exr_path, make_minimal_exr(1920, 1080));
        const auto mp4_bytes = make_minimal_mp4_with_mvhd("isom", kMp4Timescale, kMp4Duration);
        write_binary_file(mp4_path, mp4_bytes);
        const auto m4a_bytes = make_bmff_audio_only("M4A ", "mp4a", 2u, 16u, 48000u, 48000u, 48000u);
        write_binary_file(m4a_path, m4a_bytes);
        const auto aiff_bytes = make_aiff(2u, 48000u, 24u, 48000u);
        write_binary_file(aiff_path, aiff_bytes);
        const auto aifc_bytes = make_aiff(2u, 48000u, 16u, 48000u, "AIFC", "sowt");
        write_binary_file(aifc_path, aifc_bytes);
        const auto flac_bytes = make_flac(2u, 48000u, 24u, kAudioTotalSamples);
        write_binary_file(flac_path, flac_bytes);
        const auto aac_bytes = make_aac_adts(2u, 48000u, kAacFrameCount);
        write_binary_file(aac_path, aac_bytes);
        const auto mp3_bytes = make_mp3(2u, 48000u, 192u, kMp3FrameCount);
        write_binary_file(mp3_path, mp3_bytes);
        const auto ogg_bytes = make_ogg_opus(2u, 48000u, 312u, kAudioTotalSamples);
        write_binary_file(ogg_path, ogg_bytes);
        write_binary_file(opus_path, ogg_bytes);
        const auto mka_bytes = make_matroska_audio_only("matroska", "A_OPUS", 48000u, 2u, 16u, 1.0);
        write_binary_file(mka_path, mka_bytes);
        const auto webm_bytes = make_webm_video_only("V_VP9", 1920u, 1080u, 50000000u, 1.0);
        write_binary_file(webm_path, webm_bytes);
        write_binary_file(jpeg_path, make_minimal_jpeg_with_exif(4032, 3024, 6));
        write_binary_file(tiff_path, make_exif_tiff(1200, 800, 3,
                                                    "HoLaCam",
                                                    "SmokeCam",
                                                    "2026:03:31 20:02:00"));
        write_binary_file(dng_path, make_exif_tiff(6048, 4024, 1,
                                                   "HoLaCam",
                                                   "SmokeRaw",
                                                   "2026:04:03 21:14:00"));
        write_binary_file(nef_path, make_exif_tiff(8256, 5504, 1,
                                                   "Nikon",
                                                   "SmokeZ9",
                                                   "2026:04:04 09:12:00"));
        write_binary_file(arw_path, make_exif_tiff(7008, 4672, 1,
                                                   "Sony",
                                                   "SmokeA1",
                                                   "2026:04:04 09:18:00"));
        write_binary_file(heif_path,
                          make_bmff_still_image("heic",
                                                {{640u, 480u}, {4032u, 3024u}},
                                                7u,
                                                2u,
                                                make_exif_tiff(4032, 3024, 6,
                                                               "HoLaCam",
                                                               "HeifSmoke",
                                                               "2026:04:03 21:18:00"),
                                                9u,
                                                make_xmp_packet("HEIF Slate",
                                                                "Primary BMFF still image",
                                                                "Media Team",
                                                                "camera ingest",
                                                                "2026-04-03T21:18:00Z",
                                                                "4"),
                                                10u));
        write_binary_file(heif_preview_path,
                          make_bmff_still_image_with_preview_video(
                              "heic",
                              {{640u, 480u}, {4032u, 3024u}},
                              7u,
                              2u,
                              1280u,
                              720u,
                              1000u,
                              3000u));
        const auto crm_bytes = make_bmff_video_only("isom",
                                                    "craw",
                                                    8192u,
                                                    4320u,
                                                    12u,
                                                    kRawVideoTimescale,
                                                    kCanonCrmDuration);
        write_binary_file(crm_path, crm_bytes);
        const auto braw_bytes = make_bmff_video_only("braw",
                                                     "braw",
                                                     4096u,
                                                     2160u,
                                                     12u,
                                                     kRawVideoTimescale,
                                                     kBrawDuration);
        write_binary_file(braw_path, braw_bytes);
        const std::vector<u8> ari_bytes = {
            'A', 'R', 'I', 0x00, 0x01, 0x02, 0x03, 0x04,
        };
        write_binary_file(ari_path, ari_bytes);
        write_binary_file(cr3_path,
                          make_bmff_still_image("mif1",
                                                {{6000u, 4000u}},
                                                0u,
                                                0u,
                                                make_exif_tiff(6000, 4000, 1,
                                                               "Canon",
                                                               "SmokeR5",
                                                               "2026:04:03 21:19:00"),
                                                5u));
        write_binary_file(mts_path, transport_stream);
        write_binary_file(m2ts_path, transport_stream);

        require(detect_by_extension(aifc_path.string()).format == ContainerFormat::AIFF,
                "aifc extension detection should classify as AIFF");
        require(detect_by_extension(aifc_path.string()).is_audio,
                "aifc extension detection should classify as audio");
        require(detect_by_extension(opus_path.string()).format == ContainerFormat::OGG,
                "opus extension detection should classify as OGG");
        require(detect_by_extension(opus_path.string()).is_audio,
                "opus extension detection should classify as audio");

        assert_webp_probe(webp_path);
        assert_exr_probe(exr_path);
        assert_mp4_probe(mp4_path,
                         static_cast<i64>(mp4_bytes.size()),
                         static_cast<f64>(kMp4Duration) / static_cast<f64>(kMp4Timescale));
        assert_m4a_probe(m4a_path,
                         static_cast<i64>(m4a_bytes.size()),
                         1.0);
        assert_aiff_probe(aiff_path,
                          static_cast<i64>(aiff_bytes.size()),
                          1.0);
        assert_aifc_probe(aifc_path,
                          static_cast<i64>(aifc_bytes.size()),
                          1.0);
        assert_flac_probe(flac_path,
                          static_cast<i64>(flac_bytes.size()),
                          1.0);
        assert_aac_probe(aac_path,
                         static_cast<i64>(aac_bytes.size()),
                         static_cast<f64>(kAacFrameCount * 1024u) / 48000.0,
                         static_cast<i64>(kAacFrameCount) * 1024);
        assert_mp3_probe(mp3_path,
                         static_cast<i64>(mp3_bytes.size()),
                         static_cast<f64>(kMp3FrameCount * 1152u) / 48000.0,
                         static_cast<i64>(kMp3FrameCount) * 1152);
        assert_ogg_opus_probe(ogg_path,
                              static_cast<i64>(ogg_bytes.size()),
                              1.0);
        assert_ogg_opus_probe(opus_path,
                              static_cast<i64>(ogg_bytes.size()),
                              1.0);
        assert_mka_probe(mka_path,
                         static_cast<i64>(mka_bytes.size()),
                         1.0);
        assert_webm_probe(webm_path,
                          static_cast<i64>(webm_bytes.size()),
                          1.0);
        assert_jpeg_probe(jpeg_path);
        assert_tiff_probe(tiff_path);
        assert_dng_detection(dng_path);
        assert_dng_probe(dng_path);
        assert_tiff_raw_detection(nef_path, ContainerFormat::NEF);
        assert_nef_probe(nef_path);
        assert_tiff_raw_detection(arw_path, ContainerFormat::ARW);
        assert_arw_probe(arw_path);
        assert_heif_primary_item_probe(heif_path);
        assert_heif_primary_item_overrides_preview_track_probe(heif_preview_path);
        assert_canon_crm_probe(crm_path,
                               static_cast<i64>(crm_bytes.size()),
                               static_cast<f64>(kCanonCrmDuration) /
                                   static_cast<f64>(kRawVideoTimescale));
        assert_blackmagic_raw_probe(braw_path,
                                    static_cast<i64>(braw_bytes.size()),
                                    static_cast<f64>(kBrawDuration) /
                                        static_cast<f64>(kRawVideoTimescale));
        assert_arri_raw_probe(ari_path, static_cast<i64>(ari_bytes.size()));
        assert_canon_raw_detection(crm_path, cr3_path);
        assert_cr3_still_probe(cr3_path);
        assert_transport_stream_detection(mts_path,
                                          m2ts_path,
                                          static_cast<i64>(transport_stream.size()));

        fs::remove_all(root, ec);
        std::cout << "metadata_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& error) {
        fs::remove_all(root, ec);
        std::cerr << "metadata_smoke_failed: " << error.what() << std::endl;
        return 1;
    }
}
