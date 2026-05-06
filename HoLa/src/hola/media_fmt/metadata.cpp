#include "hola/media_fmt/metadata.h"

#include "hola/media_fmt/exif.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string_view>
#include <vector>

namespace hola::media_fmt {
namespace {

constexpr std::string_view kDomain = "media_fmt.metadata";
namespace fs = std::filesystem;

Result<std::vector<u8>> read_file(const std::string& path) {
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        return Status::io_error("file does not exist: " + path, std::string(kDomain));
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return Status::io_error("failed to open file: " + path, std::string(kDomain));
    }

    input.seekg(0, std::ios::end);
    const auto size = input.tellg();
    input.seekg(0, std::ios::beg);
    if (size < 0) {
        return Status::io_error("failed to read file size: " + path, std::string(kDomain));
    }

    std::vector<u8> bytes(static_cast<size_t>(size));
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    if (!input.good() && !input.eof()) {
        return Status::io_error("failed to read file: " + path, std::string(kDomain));
    }
    return bytes;
}

u16 read_u16_le(const u8* p) {
    return static_cast<u16>(p[0]) | (static_cast<u16>(p[1]) << 8);
}

u16 read_u16_be(const u8* p) {
    return (static_cast<u16>(p[0]) << 8) | static_cast<u16>(p[1]);
}

u32 read_u24_be(const u8* p) {
    return (static_cast<u32>(p[0]) << 16) | (static_cast<u32>(p[1]) << 8) | static_cast<u32>(p[2]);
}

u32 read_u24_le(const u8* p) {
    return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) | (static_cast<u32>(p[2]) << 16);
}

u32 read_u32_le(const u8* p) {
    return static_cast<u32>(p[0])
        | (static_cast<u32>(p[1]) << 8)
        | (static_cast<u32>(p[2]) << 16)
        | (static_cast<u32>(p[3]) << 24);
}

u32 read_u32_be(const u8* p) {
    return (static_cast<u32>(p[0]) << 24)
        | (static_cast<u32>(p[1]) << 16)
        | (static_cast<u32>(p[2]) << 8)
        | static_cast<u32>(p[3]);
}

u32 read_synchsafe_u32(const u8* p) {
    return (static_cast<u32>(p[0] & 0x7Fu) << 21)
        | (static_cast<u32>(p[1] & 0x7Fu) << 14)
        | (static_cast<u32>(p[2] & 0x7Fu) << 7)
        | static_cast<u32>(p[3] & 0x7Fu);
}

u64 read_u64_le(const u8* p) {
    return static_cast<u64>(p[0])
        | (static_cast<u64>(p[1]) << 8)
        | (static_cast<u64>(p[2]) << 16)
        | (static_cast<u64>(p[3]) << 24)
        | (static_cast<u64>(p[4]) << 32)
        | (static_cast<u64>(p[5]) << 40)
        | (static_cast<u64>(p[6]) << 48)
        | (static_cast<u64>(p[7]) << 56);
}

u64 read_u64_be(const u8* p) {
    return (static_cast<u64>(p[0]) << 56)
        | (static_cast<u64>(p[1]) << 48)
        | (static_cast<u64>(p[2]) << 40)
        | (static_cast<u64>(p[3]) << 32)
        | (static_cast<u64>(p[4]) << 24)
        | (static_cast<u64>(p[5]) << 16)
        | (static_cast<u64>(p[6]) << 8)
        | static_cast<u64>(p[7]);
}

i32 read_i32_le(const u8* p) {
    return static_cast<i32>(read_u32_le(p));
}

f64 read_extended80_be(const u8* p) {
    const u16 sign_exponent = read_u16_be(p);
    const u64 mantissa = read_u64_be(p + 2);
    const i32 exponent = static_cast<i32>(sign_exponent & 0x7FFFu);
    if (exponent == 0 && mantissa == 0) {
        return 0.0;
    }
    if (exponent == 0 || exponent == 0x7FFF || mantissa == 0) {
        return 0.0;
    }

    long double value = std::ldexp(static_cast<long double>(mantissa),
                                   exponent - 16383 - 63);
    if ((sign_exponent & 0x8000u) != 0) {
        value = -value;
    }
    const f64 out = static_cast<f64>(value);
    return std::isfinite(out) ? out : 0.0;
}

std::string read_cstr(const std::vector<u8>& bytes, size_t& offset) {
    const size_t start = offset;
    while (offset < bytes.size() && bytes[offset] != 0) {
        ++offset;
    }
    if (offset >= bytes.size()) {
        return {};
    }
    std::string text(reinterpret_cast<const char*>(bytes.data() + start), offset - start);
    ++offset;
    return text;
}

MediaMetadata base_metadata(const std::string& path, ContainerFormat container, i64 file_size) {
    MediaMetadata metadata;
    metadata.container = container;
    metadata.file_path = path;
    metadata.file_size = file_size;
    return metadata;
}

i64 clamp_u64_to_i64(u64 value) {
    return value > static_cast<u64>(std::numeric_limits<i64>::max())
        ? std::numeric_limits<i64>::max()
        : static_cast<i64>(value);
}

constexpr u32 fourcc(const char (&tag)[5]) {
    return (static_cast<u32>(tag[0]) << 24)
        | (static_cast<u32>(tag[1]) << 16)
        | (static_cast<u32>(tag[2]) << 8)
        | static_cast<u32>(tag[3]);
}

struct BmffBox {
    u32 type = 0;
    size_t payload_offset = 0;
    size_t end_offset = 0;
};

bool read_bmff_box(const std::vector<u8>& bytes, size_t offset, size_t limit, BmffBox& box) {
    if (limit > bytes.size() || offset + 8 > limit) {
        return false;
    }

    u64 box_size = read_u32_be(bytes.data() + offset);
    size_t header_size = 8;
    if (box_size == 1) {
        if (offset + 16 > limit) {
            return false;
        }
        box_size = read_u64_be(bytes.data() + offset + 8);
        header_size = 16;
    } else if (box_size == 0) {
        box_size = static_cast<u64>(limit - offset);
    }

    if (box_size < header_size || box_size > static_cast<u64>(limit - offset)) {
        return false;
    }

    box.type = read_u32_be(bytes.data() + offset + 4);
    box.payload_offset = offset + header_size;
    box.end_offset = offset + static_cast<size_t>(box_size);
    return true;
}

bool find_bmff_child_box(const std::vector<u8>& bytes,
                         size_t offset,
                         size_t limit,
                         u32 expected_type,
                         BmffBox& match) {
    while (offset < limit) {
        BmffBox box;
        if (!read_bmff_box(bytes, offset, limit, box)) {
            return false;
        }
        if (box.type == expected_type) {
            match = box;
            return true;
        }
        offset = box.end_offset;
    }
    return false;
}

bool bmff_box_has_full_box_header(const BmffBox& box) {
    return box.end_offset >= box.payload_offset + 4;
}

void merge_exif_tags(MediaMetadata& metadata, const ExifData& exif);

bool try_read_bmff_primary_item_id(const std::vector<u8>& bytes,
                                   const BmffBox& pitm,
                                   u32& item_id) {
    const size_t payload_size = pitm.end_offset - pitm.payload_offset;
    if (payload_size < 6) {
        return false;
    }

    const u8* payload = bytes.data() + pitm.payload_offset;
    const u8 version = payload[0];
    if (version == 0) {
        item_id = static_cast<u32>(read_u16_be(payload + 4));
        return item_id != 0;
    }

    if (version == 1) {
        if (payload_size < 8) {
            return false;
        }
        item_id = read_u32_be(payload + 4);
        return item_id != 0;
    }

    return false;
}

struct BmffImageProperty {
    u32 property_index = 0;
    i32 width = 0;
    i32 height = 0;
};

struct BmffItemInfo {
    u32 item_id = 0;
    u32 item_type = 0;
    std::string item_name;
    std::string content_type;
};

struct BmffItemLocation {
    u32 item_id = 0;
    size_t offset = 0;
    size_t length = 0;
};

bool try_read_bmff_uint(const std::vector<u8>& bytes,
                        size_t& offset,
                        size_t limit,
                        u8 field_size,
                        u64& value) {
    value = 0;
    if (field_size == 0) {
        return true;
    }
    if (field_size > 8 || offset + field_size > limit) {
        return false;
    }

    for (u8 index = 0; index < field_size; ++index) {
        value = (value << 8) | static_cast<u64>(bytes[offset + index]);
    }
    offset += field_size;
    return true;
}

bool try_read_bmff_cstring(const std::vector<u8>& bytes,
                           size_t& offset,
                           size_t limit,
                           std::string& value) {
    if (offset >= limit) {
        return false;
    }

    const size_t begin = offset;
    while (offset < limit && bytes[offset] != 0u) {
        ++offset;
    }
    if (offset >= limit) {
        return false;
    }

    value.assign(reinterpret_cast<const char*>(bytes.data() + begin), offset - begin);
    ++offset;
    return true;
}

bool try_parse_bmff_infe(const std::vector<u8>& bytes,
                         const BmffBox& infe,
                         BmffItemInfo& item) {
    const size_t payload_size = infe.end_offset - infe.payload_offset;
    if (payload_size < 12) {
        return false;
    }

    const u8 version = bytes[infe.payload_offset];
    size_t offset = infe.payload_offset + 4;
    if (version == 2) {
        if (offset + 8 > infe.end_offset) {
            return false;
        }
        item.item_id = static_cast<u32>(read_u16_be(bytes.data() + offset));
        offset += 2;
        offset += 2; // item_protection_index
        item.item_type = read_u32_be(bytes.data() + offset);
        offset += 4;
        if (!try_read_bmff_cstring(bytes, offset, infe.end_offset, item.item_name)) {
            return false;
        }
        if (item.item_type == fourcc("mime") &&
            !try_read_bmff_cstring(bytes, offset, infe.end_offset, item.content_type)) {
            return false;
        }
        return item.item_id != 0 && item.item_type != 0;
    }

    if (version == 3) {
        if (offset + 10 > infe.end_offset) {
            return false;
        }
        item.item_id = read_u32_be(bytes.data() + offset);
        offset += 4;
        offset += 2; // item_protection_index
        item.item_type = read_u32_be(bytes.data() + offset);
        offset += 4;
        if (!try_read_bmff_cstring(bytes, offset, infe.end_offset, item.item_name)) {
            return false;
        }
        if (item.item_type == fourcc("mime") &&
            !try_read_bmff_cstring(bytes, offset, infe.end_offset, item.content_type)) {
            return false;
        }
        return item.item_id != 0 && item.item_type != 0;
    }

    return false;
}

bool collect_bmff_item_infos(const std::vector<u8>& bytes,
                             const BmffBox& iinf,
                             std::vector<BmffItemInfo>& items) {
    if (!bmff_box_has_full_box_header(iinf)) {
        return false;
    }

    const u8 version = bytes[iinf.payload_offset];
    size_t offset = iinf.payload_offset + 4;
    u32 entry_count = 0;
    if (version == 0) {
        if (offset + 2 > iinf.end_offset) {
            return false;
        }
        entry_count = static_cast<u32>(read_u16_be(bytes.data() + offset));
        offset += 2;
    } else {
        if (offset + 4 > iinf.end_offset) {
            return false;
        }
        entry_count = read_u32_be(bytes.data() + offset);
        offset += 4;
    }

    for (u32 entry_index = 0; entry_index < entry_count && offset < iinf.end_offset; ++entry_index) {
        BmffBox child;
        if (!read_bmff_box(bytes, offset, iinf.end_offset, child)) {
            return false;
        }
        if (child.type == fourcc("infe")) {
            BmffItemInfo item;
            if (try_parse_bmff_infe(bytes, child, item)) {
                items.push_back(item);
            }
        }
        offset = child.end_offset;
    }

    return !items.empty();
}

bool try_find_bmff_item_location(const std::vector<u8>& bytes,
                                 const BmffBox& iloc,
                                 u32 target_item_id,
                                 BmffItemLocation& location) {
    const size_t payload_size = iloc.end_offset - iloc.payload_offset;
    if (payload_size < 8) {
        return false;
    }

    const u8 version = bytes[iloc.payload_offset];
    size_t offset = iloc.payload_offset + 4;
    if (offset + 2 > iloc.end_offset) {
        return false;
    }

    const u8 sizes = bytes[offset++];
    const u8 base_and_index_sizes = bytes[offset++];
    const u8 offset_size = static_cast<u8>((sizes >> 4) & 0x0Fu);
    const u8 length_size = static_cast<u8>(sizes & 0x0Fu);
    const u8 base_offset_size = static_cast<u8>((base_and_index_sizes >> 4) & 0x0Fu);
    const u8 index_size = (version == 1 || version == 2)
        ? static_cast<u8>(base_and_index_sizes & 0x0Fu)
        : 0u;

    u32 item_count = 0;
    if (version < 2) {
        if (offset + 2 > iloc.end_offset) {
            return false;
        }
        item_count = static_cast<u32>(read_u16_be(bytes.data() + offset));
        offset += 2;
    } else {
        if (offset + 4 > iloc.end_offset) {
            return false;
        }
        item_count = read_u32_be(bytes.data() + offset);
        offset += 4;
    }

    for (u32 item_index = 0; item_index < item_count; ++item_index) {
        u32 item_id = 0;
        if (version < 2) {
            if (offset + 2 > iloc.end_offset) {
                return false;
            }
            item_id = static_cast<u32>(read_u16_be(bytes.data() + offset));
            offset += 2;
        } else {
            if (offset + 4 > iloc.end_offset) {
                return false;
            }
            item_id = read_u32_be(bytes.data() + offset);
            offset += 4;
        }

        u16 construction_method = 0;
        if (version == 1 || version == 2) {
            if (offset + 2 > iloc.end_offset) {
                return false;
            }
            construction_method = static_cast<u16>(read_u16_be(bytes.data() + offset) & 0x0FFFu);
            offset += 2;
        }

        if (offset + 2 > iloc.end_offset) {
            return false;
        }
        offset += 2; // data_reference_index

        u64 base_offset = 0;
        if (!try_read_bmff_uint(bytes, offset, iloc.end_offset, base_offset_size, base_offset)) {
            return false;
        }

        if (offset + 2 > iloc.end_offset) {
            return false;
        }
        const u16 extent_count = read_u16_be(bytes.data() + offset);
        offset += 2;

        for (u16 extent_index = 0; extent_index < extent_count; ++extent_index) {
            u64 ignored_extent_index = 0;
            if ((version == 1 || version == 2) &&
                !try_read_bmff_uint(bytes, offset, iloc.end_offset, index_size, ignored_extent_index)) {
                return false;
            }

            u64 extent_offset = 0;
            u64 extent_length = 0;
            if (!try_read_bmff_uint(bytes, offset, iloc.end_offset, offset_size, extent_offset) ||
                !try_read_bmff_uint(bytes, offset, iloc.end_offset, length_size, extent_length)) {
                return false;
            }

            if (item_id != target_item_id || construction_method != 0 || extent_length == 0) {
                continue;
            }

            const u64 absolute_offset = base_offset + extent_offset;
            if (absolute_offset > static_cast<u64>(bytes.size()) ||
                extent_length > static_cast<u64>(bytes.size()) - absolute_offset) {
                continue;
            }

            location.item_id = item_id;
            location.offset = static_cast<size_t>(absolute_offset);
            location.length = static_cast<size_t>(extent_length);
            return true;
        }
    }

    return false;
}

bool try_parse_bmff_exif_payload(const u8* data, size_t size, ExifData& exif) {
    if (data == nullptr || size < 8) {
        return false;
    }

    const auto parse_direct = [&](const u8* payload, size_t payload_size) {
        if (payload_size < 8) {
            return false;
        }
        const bool tiff_header =
            (payload[0] == 'I' && payload[1] == 'I') || (payload[0] == 'M' && payload[1] == 'M');
        if (!tiff_header) {
            return false;
        }
        auto exif_result = parse_exif_bytes(payload, payload_size);
        if (!exif_result.ok()) {
            return false;
        }
        exif = exif_result.value();
        return true;
    };

    if (parse_direct(data, size)) {
        return true;
    }
    if (size < 12) {
        return false;
    }

    const auto try_parse_at_offset = [&](u32 tiff_offset) {
        const size_t absolute_offset = 4u + static_cast<size_t>(tiff_offset);
        if (absolute_offset >= size) {
            return false;
        }
        return parse_direct(data + absolute_offset, size - absolute_offset);
    };

    return try_parse_at_offset(read_u32_be(data)) || try_parse_at_offset(read_u32_le(data));
}

std::string lower_ascii_copy(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return out;
}

std::string trim_ascii_copy(std::string_view text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return std::string(text.substr(begin, end - begin));
}

std::string xml_unescape_copy(std::string_view text) {
    std::string out;
    out.reserve(text.size());

    for (size_t index = 0; index < text.size(); ++index) {
        if (text[index] != '&') {
            out.push_back(text[index]);
            continue;
        }

        if (text.compare(index, 5, "&amp;") == 0) {
            out.push_back('&');
            index += 4;
        } else if (text.compare(index, 4, "&lt;") == 0) {
            out.push_back('<');
            index += 3;
        } else if (text.compare(index, 4, "&gt;") == 0) {
            out.push_back('>');
            index += 3;
        } else if (text.compare(index, 6, "&quot;") == 0) {
            out.push_back('"');
            index += 5;
        } else if (text.compare(index, 6, "&apos;") == 0) {
            out.push_back('\'');
            index += 5;
        } else {
            out.push_back('&');
        }
    }

    return out;
}

std::string find_xml_attribute_value(std::string_view xml, std::string_view attribute_name) {
    size_t search_offset = 0;
    while (search_offset < xml.size()) {
        const size_t name_offset = xml.find(attribute_name, search_offset);
        if (name_offset == std::string_view::npos) {
            return {};
        }

        size_t offset = name_offset + attribute_name.size();
        while (offset < xml.size() && std::isspace(static_cast<unsigned char>(xml[offset])) != 0) {
            ++offset;
        }
        if (offset >= xml.size() || xml[offset] != '=') {
            search_offset = name_offset + attribute_name.size();
            continue;
        }

        ++offset;
        while (offset < xml.size() && std::isspace(static_cast<unsigned char>(xml[offset])) != 0) {
            ++offset;
        }
        if (offset >= xml.size()) {
            return {};
        }

        const char quote = xml[offset];
        if (quote != '"' && quote != '\'') {
            search_offset = offset;
            continue;
        }

        ++offset;
        const size_t end = xml.find(quote, offset);
        if (end == std::string_view::npos) {
            return {};
        }

        return xml_unescape_copy(trim_ascii_copy(xml.substr(offset, end - offset)));
    }

    return {};
}

std::string find_xml_element_body(std::string_view xml, std::string_view tag_name) {
    const std::string open_token = "<" + std::string(tag_name);
    const size_t open = xml.find(open_token);
    if (open == std::string_view::npos) {
        return {};
    }

    const size_t open_end = xml.find('>', open + open_token.size());
    if (open_end == std::string_view::npos || open_end == 0 || xml[open_end - 1] == '/') {
        return {};
    }

    const std::string close_token = "</" + std::string(tag_name) + ">";
    const size_t close = xml.find(close_token, open_end + 1);
    if (close == std::string_view::npos || close <= open_end) {
        return {};
    }

    return std::string(xml.substr(open_end + 1, close - open_end - 1));
}

std::vector<std::string> collect_xml_list_item_values(std::string_view xml_section) {
    std::vector<std::string> values;
    size_t search_offset = 0;
    while (search_offset < xml_section.size()) {
        const size_t open = xml_section.find("<rdf:li", search_offset);
        if (open == std::string_view::npos) {
            break;
        }

        const size_t open_end = xml_section.find('>', open + 7);
        if (open_end == std::string_view::npos) {
            break;
        }

        const size_t close = xml_section.find("</rdf:li>", open_end + 1);
        if (close == std::string_view::npos) {
            break;
        }

        std::string value = xml_unescape_copy(
            trim_ascii_copy(xml_section.substr(open_end + 1, close - open_end - 1)));
        if (!value.empty()) {
            values.push_back(std::move(value));
        }
        search_offset = close + 9;
    }

    return values;
}

std::string join_text_values(const std::vector<std::string>& values) {
    std::string joined;
    for (const auto& value : values) {
        if (value.empty()) {
            continue;
        }
        if (!joined.empty()) {
            joined += ", ";
        }
        joined += value;
    }
    return joined;
}

std::string find_xmp_alt_text(std::string_view xml, std::string_view outer_tag) {
    const std::string section = find_xml_element_body(xml, outer_tag);
    if (section.empty()) {
        return {};
    }

    size_t search_offset = 0;
    std::string first_value;
    while (search_offset < section.size()) {
        const size_t open = section.find("<rdf:li", search_offset);
        if (open == std::string_view::npos) {
            break;
        }

        const size_t open_end = section.find('>', open + 7);
        if (open_end == std::string_view::npos) {
            break;
        }

        const size_t close = section.find("</rdf:li>", open_end + 1);
        if (close == std::string_view::npos) {
            break;
        }

        const std::string open_tag = section.substr(open, open_end - open + 1);
        std::string value = xml_unescape_copy(
            trim_ascii_copy(section.substr(open_end + 1, close - open_end - 1)));
        if (!value.empty()) {
            const bool is_x_default =
                open_tag.find("xml:lang=\"x-default\"") != std::string::npos ||
                open_tag.find("xml:lang='x-default'") != std::string::npos;
            if (is_x_default) {
                return value;
            }
            if (first_value.empty()) {
                first_value = std::move(value);
            }
        }

        search_offset = close + 9;
    }

    return first_value;
}

std::string find_xmp_list_text(std::string_view xml, std::string_view outer_tag) {
    const std::string section = find_xml_element_body(xml, outer_tag);
    if (section.empty()) {
        return {};
    }
    return join_text_values(collect_xml_list_item_values(section));
}

void merge_xmp_tag(MediaMetadata& metadata,
                   std::string_view tag_name,
                   std::string value) {
    if (value.empty()) {
        return;
    }
    metadata.tags[std::string(tag_name)] = std::move(value);
}

void merge_xmp_tags(MediaMetadata& metadata, std::string_view xml) {
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 7> kAttributeTags = {{
        {"xmp:CreateDate", "CreateDate"},
        {"xmp:ModifyDate", "ModifyDate"},
        {"xmp:MetadataDate", "MetadataDate"},
        {"xmp:CreatorTool", "CreatorTool"},
        {"xmp:Label", "Label"},
        {"xmp:Rating", "Rating"},
        {"photoshop:Headline", "Headline"},
    }};
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 2> kAltTags = {{
        {"dc:title", "Title"},
        {"dc:description", "Description"},
    }};
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 2> kListTags = {{
        {"dc:creator", "Creator"},
        {"dc:subject", "Subject"},
    }};

    for (const auto& [attribute_name, tag_name] : kAttributeTags) {
        merge_xmp_tag(metadata, tag_name, find_xml_attribute_value(xml, attribute_name));
    }
    for (const auto& [outer_tag, tag_name] : kAltTags) {
        merge_xmp_tag(metadata, tag_name, find_xmp_alt_text(xml, outer_tag));
    }
    for (const auto& [outer_tag, tag_name] : kListTags) {
        merge_xmp_tag(metadata, tag_name, find_xmp_list_text(xml, outer_tag));
    }
}

bool collect_bmff_metadata_items(const std::vector<u8>& bytes,
                                 BmffBox& iloc,
                                 std::vector<BmffItemInfo>& items) {
    BmffBox meta;
    if (!find_bmff_child_box(bytes, 0, bytes.size(), fourcc("meta"), meta) ||
        !bmff_box_has_full_box_header(meta)) {
        return false;
    }

    const size_t meta_children_offset = meta.payload_offset + 4;
    BmffBox iinf;
    if (!find_bmff_child_box(bytes, meta_children_offset, meta.end_offset, fourcc("iinf"), iinf) ||
        !find_bmff_child_box(bytes, meta_children_offset, meta.end_offset, fourcc("iloc"), iloc)) {
        return false;
    }

    return collect_bmff_item_infos(bytes, iinf, items);
}

bool is_bmff_xmp_item(const BmffItemInfo& item) {
    if (item.item_type == fourcc("xml ")) {
        return true;
    }

    if (item.item_type != fourcc("mime")) {
        return false;
    }

    const std::string content_type = lower_ascii_copy(item.content_type);
    if (content_type == "application/rdf+xml" ||
        content_type == "application/xmp+xml" ||
        content_type == "application/xml" ||
        content_type == "text/xml") {
        return true;
    }

    return lower_ascii_copy(item.item_name).find("xmp") != std::string::npos;
}

const BmffImageProperty* find_bmff_image_property(const std::vector<BmffImageProperty>& properties,
                                                  u32 property_index) {
    for (const auto& property : properties) {
        if (property.property_index == property_index) {
            return &property;
        }
    }
    return nullptr;
}

bool try_read_bmff_ispe(const std::vector<u8>& bytes,
                        const BmffBox& ispe,
                        i32& width,
                        i32& height) {
    const size_t payload_size = ispe.end_offset - ispe.payload_offset;
    if (payload_size < 12) {
        return false;
    }

    const u8* payload = bytes.data() + ispe.payload_offset;
    width = static_cast<i32>(read_u32_be(payload + 4));
    height = static_cast<i32>(read_u32_be(payload + 8));
    return width > 0 && height > 0;
}

bool collect_bmff_image_properties(const std::vector<u8>& bytes,
                                   const BmffBox& ipco,
                                   std::vector<BmffImageProperty>& properties) {
    size_t offset = ipco.payload_offset;
    u32 property_index = 1;
    while (offset < ipco.end_offset) {
        BmffBox child;
        if (!read_bmff_box(bytes, offset, ipco.end_offset, child)) {
            return false;
        }

        if (child.type == fourcc("ispe")) {
            BmffImageProperty property;
            property.property_index = property_index;
            if (try_read_bmff_ispe(bytes, child, property.width, property.height)) {
                properties.push_back(property);
            }
        }

        ++property_index;
        offset = child.end_offset;
    }

    return !properties.empty();
}

bool try_resolve_bmff_primary_item_dimensions(const std::vector<u8>& bytes,
                                              const BmffBox& ipma,
                                              u32 primary_item_id,
                                              const std::vector<BmffImageProperty>& properties,
                                              i32& width,
                                              i32& height) {
    const size_t payload_size = ipma.end_offset - ipma.payload_offset;
    if (payload_size < 8) {
        return false;
    }

    const u8* payload = bytes.data() + ipma.payload_offset;
    const u8 version = payload[0];
    const u32 flags = (static_cast<u32>(payload[1]) << 16)
        | (static_cast<u32>(payload[2]) << 8)
        | static_cast<u32>(payload[3]);
    const bool wide_indices = (flags & 1u) != 0;

    size_t offset = ipma.payload_offset + 4;
    if (offset + 4 > ipma.end_offset) {
        return false;
    }

    const u32 entry_count = read_u32_be(bytes.data() + offset);
    offset += 4;
    for (u32 entry_index = 0; entry_index < entry_count; ++entry_index) {
        u32 item_id = 0;
        if (version < 1) {
            if (offset + 2 > ipma.end_offset) {
                return false;
            }
            item_id = static_cast<u32>(read_u16_be(bytes.data() + offset));
            offset += 2;
        } else {
            if (offset + 4 > ipma.end_offset) {
                return false;
            }
            item_id = read_u32_be(bytes.data() + offset);
            offset += 4;
        }

        if (offset + 1 > ipma.end_offset) {
            return false;
        }
        const u8 association_count = bytes[offset++];
        for (u8 association_index = 0; association_index < association_count; ++association_index) {
            u32 property_index = 0;
            if (wide_indices) {
                if (offset + 2 > ipma.end_offset) {
                    return false;
                }
                property_index = static_cast<u32>(read_u16_be(bytes.data() + offset) & 0x7FFFu);
                offset += 2;
            } else {
                if (offset + 1 > ipma.end_offset) {
                    return false;
                }
                property_index = static_cast<u32>(bytes[offset] & 0x7Fu);
                ++offset;
            }

            if (item_id != primary_item_id || property_index == 0) {
                continue;
            }

            if (const BmffImageProperty* property =
                    find_bmff_image_property(properties, property_index);
                property != nullptr) {
                width = property->width;
                height = property->height;
                return width > 0 && height > 0;
            }
        }
    }

    return false;
}

bool fill_bmff_still_image_stream(const std::vector<u8>& bytes, MediaMetadata& metadata) {
    BmffBox meta;
    if (!find_bmff_child_box(bytes, 0, bytes.size(), fourcc("meta"), meta) ||
        !bmff_box_has_full_box_header(meta)) {
        return false;
    }

    const size_t meta_children_offset = meta.payload_offset + 4;
    BmffBox iprp;
    if (!find_bmff_child_box(bytes, meta_children_offset, meta.end_offset, fourcc("iprp"), iprp)) {
        return false;
    }

    BmffBox ipco;
    if (!find_bmff_child_box(bytes, iprp.payload_offset, iprp.end_offset, fourcc("ipco"), ipco)) {
        return false;
    }

    std::vector<BmffImageProperty> properties;
    if (!collect_bmff_image_properties(bytes, ipco, properties)) {
        return false;
    }

    i32 width = 0;
    i32 height = 0;

    BmffBox pitm;
    if (find_bmff_child_box(bytes, meta_children_offset, meta.end_offset, fourcc("pitm"), pitm)) {
        u32 primary_item_id = 0;
        BmffBox ipma;
        if (try_read_bmff_primary_item_id(bytes, pitm, primary_item_id) &&
            find_bmff_child_box(bytes, iprp.payload_offset, iprp.end_offset, fourcc("ipma"), ipma)) {
            try_resolve_bmff_primary_item_dimensions(bytes, ipma, primary_item_id, properties, width, height);
        }
    }

    if ((width <= 0 || height <= 0) && !properties.empty()) {
        width = properties.front().width;
        height = properties.front().height;
    }
    if (width <= 0 || height <= 0) {
        return false;
    }

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Video;
    stream.codec_name = get_format_info(metadata.container).name;
    stream.width = width;
    stream.height = height;
    stream.pixel_format = "unknown";
    stream.frame_count = 1;
    metadata.streams.push_back(std::move(stream));
    return true;
}

bool try_read_mvhd_duration_seconds(const std::vector<u8>& bytes,
                                    const BmffBox& mvhd,
                                    f64& duration_seconds) {
    const size_t payload_size = mvhd.end_offset - mvhd.payload_offset;
    if (payload_size < 4) {
        return false;
    }

    const u8* payload = bytes.data() + mvhd.payload_offset;
    const u8 version = payload[0];
    if (version == 0) {
        if (payload_size < 20) {
            return false;
        }
        const u32 timescale = read_u32_be(payload + 12);
        const u32 duration = read_u32_be(payload + 16);
        if (timescale == 0) {
            return false;
        }
        duration_seconds = static_cast<f64>(duration) / static_cast<f64>(timescale);
        return true;
    }

    if (version == 1) {
        if (payload_size < 32) {
            return false;
        }
        const u32 timescale = read_u32_be(payload + 20);
        const u64 duration = read_u64_be(payload + 24);
        if (timescale == 0) {
            return false;
        }
        duration_seconds = static_cast<f64>(duration) / static_cast<f64>(timescale);
        return true;
    }

    return false;
}

bool try_read_mdhd_duration_seconds(const std::vector<u8>& bytes,
                                    const BmffBox& mdhd,
                                    f64& duration_seconds) {
    return try_read_mvhd_duration_seconds(bytes, mdhd, duration_seconds);
}

bool try_read_hdlr_stream_type(const std::vector<u8>& bytes,
                               const BmffBox& hdlr,
                               StreamInfo::Type& stream_type) {
    const size_t payload_size = hdlr.end_offset - hdlr.payload_offset;
    if (payload_size < 12) {
        return false;
    }

    const u32 handler_type = read_u32_be(bytes.data() + hdlr.payload_offset + 8);
    switch (handler_type) {
        case fourcc("vide"):
            stream_type = StreamInfo::Type::Video;
            return true;
        case fourcc("soun"):
            stream_type = StreamInfo::Type::Audio;
            return true;
        case fourcc("subt"):
        case fourcc("sbtl"):
        case fourcc("text"):
        case fourcc("clcp"):
        case fourcc("wvtt"):
            stream_type = StreamInfo::Type::Subtitle;
            return true;
        case fourcc("meta"):
            stream_type = StreamInfo::Type::Data;
            return true;
        default:
            stream_type = StreamInfo::Type::Unknown;
            return false;
    }
}

std::string codec_name_from_fourcc(u32 type) {
    std::string codec(4, '\0');
    codec[0] = static_cast<char>((type >> 24) & 0xFFu);
    codec[1] = static_cast<char>((type >> 16) & 0xFFu);
    codec[2] = static_cast<char>((type >> 8) & 0xFFu);
    codec[3] = static_cast<char>(type & 0xFFu);
    return codec;
}

bool try_read_stsd_first_entry(const std::vector<u8>& bytes,
                               const BmffBox& stsd,
                               BmffBox& sample_entry) {
    const size_t payload_size = stsd.end_offset - stsd.payload_offset;
    if (payload_size < 8) {
        return false;
    }

    const u32 entry_count = read_u32_be(bytes.data() + stsd.payload_offset + 4);
    if (entry_count == 0) {
        return false;
    }

    return read_bmff_box(bytes,
                         stsd.payload_offset + 8,
                         stsd.end_offset,
                         sample_entry);
}

bool fill_bmff_video_sample_description(const std::vector<u8>& bytes,
                                        const BmffBox& sample_entry,
                                        StreamInfo& stream) {
    const size_t payload_size = sample_entry.end_offset - sample_entry.payload_offset;
    if (payload_size < 78) {
        return false;
    }

    const u8* payload = bytes.data() + sample_entry.payload_offset;
    stream.codec_name = codec_name_from_fourcc(sample_entry.type);
    stream.width = static_cast<i32>(read_u16_be(payload + 24));
    stream.height = static_cast<i32>(read_u16_be(payload + 26));
    stream.bit_depth = static_cast<i32>(read_u16_be(payload + 74));
    return stream.width > 0 && stream.height > 0;
}

bool fill_bmff_audio_sample_description(const std::vector<u8>& bytes,
                                        const BmffBox& sample_entry,
                                        StreamInfo& stream) {
    const size_t payload_size = sample_entry.end_offset - sample_entry.payload_offset;
    if (payload_size < 28) {
        return false;
    }

    const u8* payload = bytes.data() + sample_entry.payload_offset;
    stream.codec_name = codec_name_from_fourcc(sample_entry.type);
    stream.channels = static_cast<i32>(read_u16_be(payload + 16));
    stream.bits_per_sample = static_cast<i32>(read_u16_be(payload + 18));
    stream.sample_rate = static_cast<i32>(read_u32_be(payload + 24) >> 16);
    return stream.channels > 0 && stream.sample_rate > 0;
}

bool try_parse_bmff_track(const std::vector<u8>& bytes,
                          const BmffBox& trak,
                          StreamInfo& stream) {
    BmffBox mdia;
    if (!find_bmff_child_box(bytes, trak.payload_offset, trak.end_offset, fourcc("mdia"), mdia)) {
        return false;
    }

    BmffBox hdlr;
    BmffBox mdhd;
    BmffBox minf;
    if (!find_bmff_child_box(bytes, mdia.payload_offset, mdia.end_offset, fourcc("hdlr"), hdlr) ||
        !find_bmff_child_box(bytes, mdia.payload_offset, mdia.end_offset, fourcc("mdhd"), mdhd) ||
        !find_bmff_child_box(bytes, mdia.payload_offset, mdia.end_offset, fourcc("minf"), minf)) {
        return false;
    }

    try_read_hdlr_stream_type(bytes, hdlr, stream.type);
    try_read_mdhd_duration_seconds(bytes, mdhd, stream.duration_seconds);

    BmffBox stbl;
    BmffBox stsd;
    BmffBox sample_entry;
    if (!find_bmff_child_box(bytes, minf.payload_offset, minf.end_offset, fourcc("stbl"), stbl) ||
        !find_bmff_child_box(bytes, stbl.payload_offset, stbl.end_offset, fourcc("stsd"), stsd) ||
        !try_read_stsd_first_entry(bytes, stsd, sample_entry)) {
        return stream.type != StreamInfo::Type::Unknown;
    }

    switch (stream.type) {
        case StreamInfo::Type::Video:
            return fill_bmff_video_sample_description(bytes, sample_entry, stream);
        case StreamInfo::Type::Audio:
            return fill_bmff_audio_sample_description(bytes, sample_entry, stream);
        case StreamInfo::Type::Subtitle:
        case StreamInfo::Type::Data:
        case StreamInfo::Type::Unknown:
        default:
            stream.codec_name = codec_name_from_fourcc(sample_entry.type);
            return stream.type != StreamInfo::Type::Unknown;
    }
}

void fill_bmff_streams(const std::vector<u8>& bytes, MediaMetadata& metadata) {
    BmffBox moov;
    if (!find_bmff_child_box(bytes, 0, bytes.size(), fourcc("moov"), moov)) {
        return;
    }

    size_t offset = moov.payload_offset;
    i32 stream_index = 0;
    while (offset < moov.end_offset) {
        BmffBox child;
        if (!read_bmff_box(bytes, offset, moov.end_offset, child)) {
            break;
        }

        if (child.type == fourcc("trak")) {
            StreamInfo stream;
            if (try_parse_bmff_track(bytes, child, stream)) {
                stream.index = stream_index++;
                metadata.streams.push_back(std::move(stream));
            }
        }

        offset = child.end_offset;
    }
}

void fill_bmff_movie_duration(const std::vector<u8>& bytes, MediaMetadata& metadata) {
    BmffBox moov;
    if (!find_bmff_child_box(bytes, 0, bytes.size(), fourcc("moov"), moov)) {
        return;
    }

    BmffBox mvhd;
    if (!find_bmff_child_box(bytes, moov.payload_offset, moov.end_offset, fourcc("mvhd"), mvhd)) {
        return;
    }

    f64 duration_seconds = 0.0;
    if (try_read_mvhd_duration_seconds(bytes, mvhd, duration_seconds)) {
        metadata.duration_seconds = duration_seconds;
    }
}

void normalize_bmff_raw_video_stream_codecs(MediaMetadata& metadata) {
    if (metadata.container != ContainerFormat::CRM &&
        metadata.container != ContainerFormat::BRAW) {
        return;
    }

    const std::string codec_name = get_format_info(metadata.container).name;
    for (auto& stream : metadata.streams) {
        if (stream.type == StreamInfo::Type::Video) {
            stream.codec_name = codec_name;
        }
    }
}

struct EbmlElement {
    u32 id = 0;
    size_t payload_offset = 0;
    size_t end_offset = 0;
};

size_t ebml_vint_length(u8 byte) {
    for (size_t length = 1; length <= 8; ++length) {
        const u8 mask = static_cast<u8>(0x80u >> (length - 1u));
        if ((byte & mask) != 0u) {
            return length;
        }
    }
    return 0;
}

u64 ebml_unknown_size_value(size_t length) {
    u64 value = 0;
    for (size_t index = 0; index < length; ++index) {
        value = (value << 7) | 0x7Fu;
    }
    return value;
}

bool read_ebml_id(const std::vector<u8>& bytes,
                  size_t offset,
                  size_t limit,
                  u32& id,
                  size_t& length) {
    if (offset >= limit) {
        return false;
    }

    length = ebml_vint_length(bytes[offset]);
    if (length == 0 || length > 4 || offset + length > limit) {
        return false;
    }

    id = 0;
    for (size_t index = 0; index < length; ++index) {
        id = (id << 8) | static_cast<u32>(bytes[offset + index]);
    }
    return true;
}

bool read_ebml_size(const std::vector<u8>& bytes,
                    size_t offset,
                    size_t limit,
                    u64& size,
                    size_t& length,
                    bool& unknown_size) {
    if (offset >= limit) {
        return false;
    }

    length = ebml_vint_length(bytes[offset]);
    if (length == 0 || length > 8 || offset + length > limit) {
        return false;
    }

    const u8 marker = static_cast<u8>(0x80u >> (length - 1u));
    size = static_cast<u64>(bytes[offset] & static_cast<u8>(marker - 1u));
    for (size_t index = 1; index < length; ++index) {
        size = (size << 8) | static_cast<u64>(bytes[offset + index]);
    }

    unknown_size = size == ebml_unknown_size_value(length);
    return true;
}

bool read_ebml_element(const std::vector<u8>& bytes,
                       size_t offset,
                       size_t limit,
                       EbmlElement& element) {
    size_t id_length = 0;
    size_t size_length = 0;
    u32 id = 0;
    u64 payload_size = 0;
    bool unknown_size = false;
    if (!read_ebml_id(bytes, offset, limit, id, id_length) ||
        !read_ebml_size(bytes, offset + id_length, limit, payload_size, size_length, unknown_size)) {
        return false;
    }

    const size_t payload_offset = offset + id_length + size_length;
    if (payload_offset > limit) {
        return false;
    }

    size_t end_offset = limit;
    if (!unknown_size) {
        if (payload_size > static_cast<u64>(limit - payload_offset)) {
            return false;
        }
        end_offset = payload_offset + static_cast<size_t>(payload_size);
    }

    element.id = id;
    element.payload_offset = payload_offset;
    element.end_offset = end_offset;
    return true;
}

u64 read_ebml_uint(const std::vector<u8>& bytes, const EbmlElement& element) {
    u64 value = 0;
    for (size_t offset = element.payload_offset; offset < element.end_offset; ++offset) {
        value = (value << 8) | static_cast<u64>(bytes[offset]);
    }
    return value;
}

f64 read_ebml_float(const std::vector<u8>& bytes, const EbmlElement& element) {
    const size_t payload_size = element.end_offset - element.payload_offset;
    if (payload_size == 4) {
        const u32 bits = read_u32_be(bytes.data() + element.payload_offset);
        float value = 0.0f;
        std::memcpy(&value, &bits, sizeof(value));
        return std::isfinite(value) ? static_cast<f64>(value) : 0.0;
    }
    if (payload_size == 8) {
        const u64 bits = read_u64_be(bytes.data() + element.payload_offset);
        f64 value = 0.0;
        std::memcpy(&value, &bits, sizeof(value));
        return std::isfinite(value) ? value : 0.0;
    }
    return 0.0;
}

std::string read_ebml_string(const std::vector<u8>& bytes, const EbmlElement& element) {
    return std::string(reinterpret_cast<const char*>(bytes.data() + element.payload_offset),
                       element.end_offset - element.payload_offset);
}

std::string codec_name_from_matroska_codec_id(std::string_view codec_id) {
    if (codec_id == "A_OPUS") return "opus";
    if (codec_id == "A_VORBIS") return "vorbis";
    if (codec_id == "A_AAC") return "aac";
    if (codec_id == "A_FLAC") return "flac";
    if (codec_id == "A_MPEG/L3") return "mp3";
    if (codec_id == "V_VP8") return "vp8";
    if (codec_id == "V_VP9") return "vp9";
    if (codec_id == "V_AV1") return "av1";
    if (codec_id == "V_MPEG4/ISO/AVC") return "h264";
    if (codec_id == "V_MPEGH/ISO/HEVC") return "hevc";
    return std::string(codec_id);
}

bool parse_matroska_audio_settings(const std::vector<u8>& bytes,
                                   size_t offset,
                                   size_t limit,
                                   StreamInfo& stream) {
    while (offset < limit) {
        EbmlElement child;
        if (!read_ebml_element(bytes, offset, limit, child)) {
            return false;
        }

        switch (child.id) {
            case 0xB5u:
            case 0x78B5u: {
                const f64 value = read_ebml_float(bytes, child);
                if (value > 0.0) {
                    stream.sample_rate = static_cast<i32>(std::llround(value));
                }
                break;
            }
            case 0x9Fu: {
                const u64 value = read_ebml_uint(bytes, child);
                stream.channels = static_cast<i32>(
                    std::min<u64>(value, static_cast<u64>(std::numeric_limits<i32>::max())));
                break;
            }
            case 0x6264u: {
                const u64 value = read_ebml_uint(bytes, child);
                stream.bits_per_sample = static_cast<i32>(
                    std::min<u64>(value, static_cast<u64>(std::numeric_limits<i32>::max())));
                break;
            }
            default:
                break;
        }

        offset = child.end_offset;
    }

    return true;
}

bool parse_matroska_video_settings(const std::vector<u8>& bytes,
                                   size_t offset,
                                   size_t limit,
                                   StreamInfo& stream) {
    while (offset < limit) {
        EbmlElement child;
        if (!read_ebml_element(bytes, offset, limit, child)) {
            return false;
        }

        switch (child.id) {
            case 0xB0u: {
                const u64 value = read_ebml_uint(bytes, child);
                stream.width = static_cast<i32>(
                    std::min<u64>(value, static_cast<u64>(std::numeric_limits<i32>::max())));
                break;
            }
            case 0xBAu: {
                const u64 value = read_ebml_uint(bytes, child);
                stream.height = static_cast<i32>(
                    std::min<u64>(value, static_cast<u64>(std::numeric_limits<i32>::max())));
                break;
            }
            default:
                break;
        }

        offset = child.end_offset;
    }

    return true;
}

struct MatroskaTrackState {
    StreamInfo stream;
    u64 default_duration_ns = 0;
};

bool parse_matroska_track_entry(const std::vector<u8>& bytes,
                                size_t offset,
                                size_t limit,
                                MatroskaTrackState& track) {
    u64 track_type = 0;
    std::string codec_id;

    while (offset < limit) {
        EbmlElement child;
        if (!read_ebml_element(bytes, offset, limit, child)) {
            return false;
        }

        switch (child.id) {
            case 0x83u:
                track_type = read_ebml_uint(bytes, child);
                break;
            case 0x86u:
                codec_id = read_ebml_string(bytes, child);
                break;
            case 0x23E383u:
                track.default_duration_ns = read_ebml_uint(bytes, child);
                break;
            case 0xE1u:
                if (!parse_matroska_audio_settings(bytes, child.payload_offset, child.end_offset, track.stream)) {
                    return false;
                }
                break;
            case 0xE0u:
                if (!parse_matroska_video_settings(bytes, child.payload_offset, child.end_offset, track.stream)) {
                    return false;
                }
                break;
            default:
                break;
        }

        offset = child.end_offset;
    }

    switch (track_type) {
        case 1u:
            track.stream.type = StreamInfo::Type::Video;
            break;
        case 2u:
            track.stream.type = StreamInfo::Type::Audio;
            break;
        case 0x11u:
            track.stream.type = StreamInfo::Type::Subtitle;
            break;
        default:
            track.stream.type = StreamInfo::Type::Unknown;
            break;
    }

    if (!codec_id.empty()) {
        track.stream.codec_name = codec_name_from_matroska_codec_id(codec_id);
    }

    return true;
}

bool parse_matroska_tracks(const std::vector<u8>& bytes,
                           size_t offset,
                           size_t limit,
                           std::vector<MatroskaTrackState>& tracks) {
    while (offset < limit) {
        EbmlElement child;
        if (!read_ebml_element(bytes, offset, limit, child)) {
            return false;
        }

        if (child.id == 0xAEu) {
            MatroskaTrackState track;
            if (!parse_matroska_track_entry(bytes, child.payload_offset, child.end_offset, track)) {
                return false;
            }
            if (track.stream.type != StreamInfo::Type::Unknown) {
                tracks.push_back(std::move(track));
            }
        }

        offset = child.end_offset;
    }

    return true;
}

bool parse_matroska_info(const std::vector<u8>& bytes,
                         size_t offset,
                         size_t limit,
                         u64& timestamp_scale,
                         f64& duration_units,
                         bool& has_duration) {
    while (offset < limit) {
        EbmlElement child;
        if (!read_ebml_element(bytes, offset, limit, child)) {
            return false;
        }

        switch (child.id) {
            case 0x2AD7B1u: {
                const u64 value = read_ebml_uint(bytes, child);
                if (value > 0) {
                    timestamp_scale = value;
                }
                break;
            }
            case 0x4489u: {
                const f64 value = read_ebml_float(bytes, child);
                if (value > 0.0) {
                    duration_units = value;
                    has_duration = true;
                }
                break;
            }
            default:
                break;
        }

        offset = child.end_offset;
    }

    return true;
}

bool fill_matroska_segment_metadata(const std::vector<u8>& bytes,
                                    size_t offset,
                                    size_t limit,
                                    MediaMetadata& metadata) {
    u64 timestamp_scale = 1000000u;
    f64 duration_units = 0.0;
    bool has_duration = false;
    std::vector<MatroskaTrackState> tracks;

    while (offset < limit) {
        EbmlElement child;
        if (!read_ebml_element(bytes, offset, limit, child)) {
            return false;
        }

        switch (child.id) {
            case 0x1549A966u:
                if (!parse_matroska_info(bytes,
                                         child.payload_offset,
                                         child.end_offset,
                                         timestamp_scale,
                                         duration_units,
                                         has_duration)) {
                    return false;
                }
                break;
            case 0x1654AE6Bu:
                if (!parse_matroska_tracks(bytes, child.payload_offset, child.end_offset, tracks)) {
                    return false;
                }
                break;
            default:
                break;
        }

        offset = child.end_offset;
    }

    if (has_duration && timestamp_scale > 0) {
        metadata.duration_seconds =
            (duration_units * static_cast<f64>(timestamp_scale)) / 1000000000.0;
    }

    i32 stream_index = 0;
    for (auto& track : tracks) {
        if (track.stream.type == StreamInfo::Type::Unknown) {
            continue;
        }

        track.stream.index = stream_index++;
        if (track.stream.duration_seconds <= 0.0 && metadata.duration_seconds > 0.0) {
            track.stream.duration_seconds = metadata.duration_seconds;
        }

        if (track.stream.type == StreamInfo::Type::Video &&
            track.default_duration_ns > 0 &&
            track.stream.frame_rate <= 0.0) {
            track.stream.frame_rate = 1000000000.0 / static_cast<f64>(track.default_duration_ns);
        }

        if (track.stream.type == StreamInfo::Type::Video &&
            track.stream.frame_count <= 0 &&
            track.stream.frame_rate > 0.0 &&
            track.stream.duration_seconds > 0.0) {
            track.stream.frame_count = static_cast<i64>(
                std::llround(track.stream.duration_seconds * track.stream.frame_rate));
        } else if (track.stream.type == StreamInfo::Type::Audio &&
                   track.stream.frame_count <= 0 &&
                   track.stream.sample_rate > 0 &&
                   track.stream.duration_seconds > 0.0) {
            track.stream.frame_count = static_cast<i64>(
                std::llround(track.stream.duration_seconds *
                             static_cast<f64>(track.stream.sample_rate)));
        }

        metadata.streams.push_back(std::move(track.stream));
    }

    if (metadata.duration_seconds <= 0.0) {
        for (const auto& stream : metadata.streams) {
            metadata.duration_seconds = std::max(metadata.duration_seconds, stream.duration_seconds);
        }
    }

    if (metadata.duration_seconds > 0.0) {
        metadata.bitrate = static_cast<i64>(
            std::llround((static_cast<f64>(metadata.file_size) * 8.0) / metadata.duration_seconds));
        for (auto& stream : metadata.streams) {
            if (stream.duration_seconds <= 0.0) {
                stream.duration_seconds = metadata.duration_seconds;
            }
            if (stream.bitrate <= 0 && stream.duration_seconds > 0.0) {
                stream.bitrate = static_cast<i64>(
                    std::llround((static_cast<f64>(metadata.file_size) * 8.0) /
                                 stream.duration_seconds));
            }
        }
    }

    return true;
}

Result<MediaMetadata> parse_matroska(const std::string& path,
                                     const std::vector<u8>& bytes,
                                     ContainerFormat container) {
    if (bytes.size() < 4 || read_u32_be(bytes.data()) != 0x1A45DFA3u) {
        return Status::parse_error("invalid matroska header", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, container, static_cast<i64>(bytes.size()));

    size_t offset = 0;
    while (offset < bytes.size()) {
        EbmlElement element;
        if (!read_ebml_element(bytes, offset, bytes.size(), element)) {
            return Status::parse_error("matroska element exceeds file size", std::string(kDomain));
        }

        if (element.id == 0x18538067u) {
            if (!fill_matroska_segment_metadata(bytes,
                                                element.payload_offset,
                                                element.end_offset,
                                                metadata)) {
                return Status::parse_error("matroska segment is invalid", std::string(kDomain));
            }
            break;
        }

        offset = element.end_offset;
    }

    return metadata;
}

Result<MediaMetadata> parse_wav(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 44 || std::string_view(reinterpret_cast<const char*>(bytes.data()), 4) != "RIFF"
        || std::string_view(reinterpret_cast<const char*>(bytes.data() + 8), 4) != "WAVE") {
        return Status::parse_error("invalid wav header", std::string(kDomain));
    }

    i32 channels = 0;
    i32 sample_rate = 0;
    i32 bits_per_sample = 0;
    u32 byte_rate = 0;
    u32 data_size = 0;

    size_t offset = 12;
    while (offset + 8 <= bytes.size()) {
        const std::string_view chunk(reinterpret_cast<const char*>(bytes.data() + offset), 4);
        const u32 size = read_u32_le(bytes.data() + offset + 4);
        offset += 8;
        if (offset + size > bytes.size()) {
            return Status::parse_error("wav chunk exceeds file size", std::string(kDomain));
        }

        if (chunk == "fmt " && size >= 16) {
            channels = static_cast<i32>(read_u16_le(bytes.data() + offset + 2));
            sample_rate = static_cast<i32>(read_u32_le(bytes.data() + offset + 4));
            byte_rate = read_u32_le(bytes.data() + offset + 8);
            bits_per_sample = static_cast<i32>(read_u16_le(bytes.data() + offset + 14));
        } else if (chunk == "data") {
            data_size = size;
        }

        offset += size + (size % 2u);
    }

    if (channels <= 0 || sample_rate <= 0 || bits_per_sample <= 0 || byte_rate == 0) {
        return Status::parse_error("wav fmt chunk is incomplete", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::WAV, static_cast<i64>(bytes.size()));
    metadata.duration_seconds = static_cast<f64>(data_size) / static_cast<f64>(byte_rate);
    metadata.bitrate = static_cast<i64>(byte_rate) * 8;

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Audio;
    stream.codec_name = "pcm";
    stream.sample_rate = sample_rate;
    stream.channels = channels;
    stream.bits_per_sample = bits_per_sample;
    stream.duration_seconds = metadata.duration_seconds;
    stream.frame_count = static_cast<i64>(std::llround(metadata.duration_seconds * sample_rate));
    stream.bitrate = metadata.bitrate;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

Result<MediaMetadata> parse_aiff(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 12 ||
        std::string_view(reinterpret_cast<const char*>(bytes.data()), 4) != "FORM") {
        return Status::parse_error("invalid aiff header", std::string(kDomain));
    }

    const std::string_view form_type(reinterpret_cast<const char*>(bytes.data() + 8), 4);
    const bool is_aifc = form_type == "AIFC";
    if (!is_aifc && form_type != "AIFF") {
        return Status::parse_error("invalid aiff form type", std::string(kDomain));
    }

    i32 channels = 0;
    i32 sample_rate = 0;
    i32 bits_per_sample = 0;
    i64 sample_frames = 0;
    u32 compression_type = fourcc("NONE");
    u32 sound_data_bytes = 0;

    size_t offset = 12;
    while (offset + 8 <= bytes.size()) {
        const std::string_view chunk(reinterpret_cast<const char*>(bytes.data() + offset), 4);
        const u32 size = read_u32_be(bytes.data() + offset + 4);
        offset += 8;
        if (offset + size > bytes.size()) {
            return Status::parse_error("aiff chunk exceeds file size", std::string(kDomain));
        }

        if (chunk == "COMM") {
            if ((!is_aifc && size < 18) || (is_aifc && size < 22)) {
                return Status::parse_error("aiff COMM chunk is incomplete", std::string(kDomain));
            }

            channels = static_cast<i32>(read_u16_be(bytes.data() + offset));
            sample_frames = static_cast<i64>(read_u32_be(bytes.data() + offset + 2));
            bits_per_sample = static_cast<i32>(read_u16_be(bytes.data() + offset + 6));
            const f64 sample_rate_value = read_extended80_be(bytes.data() + offset + 8);
            if (sample_rate_value > 0.0) {
                sample_rate = static_cast<i32>(std::llround(sample_rate_value));
            }
            if (is_aifc) {
                compression_type = read_u32_be(bytes.data() + offset + 18);
            }
        } else if (chunk == "SSND") {
            if (size < 8) {
                return Status::parse_error("aiff SSND chunk is incomplete", std::string(kDomain));
            }
            sound_data_bytes = size - 8;
        }

        offset += size + (size % 2u);
    }

    if (channels <= 0 || sample_rate <= 0 || bits_per_sample <= 0 || sample_frames < 0) {
        return Status::parse_error("aiff COMM chunk is incomplete", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::AIFF, static_cast<i64>(bytes.size()));
    metadata.duration_seconds = sample_rate > 0
        ? static_cast<f64>(sample_frames) / static_cast<f64>(sample_rate)
        : 0.0;

    i64 stream_bitrate = 0;
    if (channels > 0 && sample_rate > 0 && bits_per_sample > 0) {
        stream_bitrate = static_cast<i64>(channels) *
            static_cast<i64>(sample_rate) *
            static_cast<i64>(bits_per_sample);
    } else if (metadata.duration_seconds > 0.0 && sound_data_bytes > 0) {
        stream_bitrate = static_cast<i64>(std::llround(
            (static_cast<f64>(sound_data_bytes) * 8.0) / metadata.duration_seconds));
    }
    metadata.bitrate = stream_bitrate;

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Audio;
    if (is_aifc && compression_type != fourcc("NONE")) {
        stream.codec_name = "aifc";
    } else if (bits_per_sample == 8) {
        stream.codec_name = "pcm_s8";
    } else if (bits_per_sample == 16) {
        stream.codec_name = "pcm_s16be";
    } else if (bits_per_sample == 24) {
        stream.codec_name = "pcm_s24be";
    } else if (bits_per_sample == 32) {
        stream.codec_name = "pcm_s32be";
    } else {
        stream.codec_name = "pcm";
    }
    stream.sample_rate = sample_rate;
    stream.channels = channels;
    stream.bits_per_sample = bits_per_sample;
    stream.duration_seconds = metadata.duration_seconds;
    stream.frame_count = sample_frames;
    stream.bitrate = stream_bitrate;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

Result<MediaMetadata> parse_flac(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 8 ||
        std::string_view(reinterpret_cast<const char*>(bytes.data()), 4) != "fLaC") {
        return Status::parse_error("invalid flac header", std::string(kDomain));
    }

    i32 sample_rate = 0;
    i32 channels = 0;
    i32 bits_per_sample = 0;
    u64 total_samples = 0;
    bool saw_streaminfo = false;

    size_t offset = 4;
    while (offset + 4 <= bytes.size()) {
        const u8 block_header = bytes[offset];
        const bool is_last = (block_header & 0x80u) != 0u;
        const u8 block_type = static_cast<u8>(block_header & 0x7Fu);
        const u32 block_size = read_u24_be(bytes.data() + offset + 1);
        offset += 4;
        if (offset + block_size > bytes.size()) {
            return Status::parse_error("flac metadata block exceeds file size", std::string(kDomain));
        }

        if (block_type == 0u) {
            if (block_size < 34u) {
                return Status::parse_error("flac STREAMINFO block is incomplete", std::string(kDomain));
            }

            const u8* streaminfo = bytes.data() + offset;
            sample_rate = static_cast<i32>(
                (static_cast<u32>(streaminfo[10]) << 12)
                | (static_cast<u32>(streaminfo[11]) << 4)
                | (static_cast<u32>(streaminfo[12]) >> 4));
            channels = static_cast<i32>(((streaminfo[12] >> 1) & 0x07u) + 1u);
            bits_per_sample = static_cast<i32>(
                ((static_cast<u32>(streaminfo[12] & 0x01u) << 4)
                 | (static_cast<u32>(streaminfo[13]) >> 4))
                + 1u);
            total_samples = (static_cast<u64>(streaminfo[13] & 0x0Fu) << 32)
                | (static_cast<u64>(streaminfo[14]) << 24)
                | (static_cast<u64>(streaminfo[15]) << 16)
                | (static_cast<u64>(streaminfo[16]) << 8)
                | static_cast<u64>(streaminfo[17]);
            saw_streaminfo = true;
        }

        offset += block_size;
        if (is_last) {
            break;
        }
    }

    if (!saw_streaminfo || sample_rate <= 0 || channels <= 0) {
        return Status::parse_error("flac STREAMINFO block is incomplete", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::FLAC, static_cast<i64>(bytes.size()));
    metadata.duration_seconds = total_samples > 0
        ? static_cast<f64>(total_samples) / static_cast<f64>(sample_rate)
        : 0.0;
    if (metadata.duration_seconds > 0.0) {
        metadata.bitrate = static_cast<i64>(std::llround(
            (static_cast<f64>(metadata.file_size) * 8.0) / metadata.duration_seconds));
    }

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Audio;
    stream.codec_name = "flac";
    stream.sample_rate = sample_rate;
    stream.channels = channels;
    stream.bits_per_sample = bits_per_sample;
    stream.duration_seconds = metadata.duration_seconds;
    stream.frame_count = clamp_u64_to_i64(total_samples);
    stream.bitrate = metadata.bitrate;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

struct AacAdtsHeader {
    i32 sample_rate = 0;
    i32 channels = 0;
    i32 samples_per_frame = 0;
    i32 frame_length = 0;
};

bool try_parse_aac_adts_header(const u8* data, size_t size, AacAdtsHeader& header) {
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
    const u32 raw_data_blocks = data[6] & 0x3u;
    const u32 header_size = protection_absent ? 7u : 9u;

    if (layer != 0u ||
        sampling_frequency_index >= 13u ||
        channel_configuration == 0u ||
        frame_length < header_size) {
        return false;
    }

    static constexpr std::array<i32, 13> kSampleRates = {
        96000, 88200, 64000, 48000, 44100, 32000, 24000,
        22050, 16000, 12000, 11025, 8000, 7350,
    };

    header.sample_rate = kSampleRates[sampling_frequency_index];
    header.channels = static_cast<i32>(channel_configuration);
    header.samples_per_frame = 1024 * static_cast<i32>(raw_data_blocks + 1u);
    header.frame_length = static_cast<i32>(frame_length);
    return true;
}

Result<MediaMetadata> parse_aac(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 7) {
        return Status::parse_error("invalid aac header", std::string(kDomain));
    }

    size_t offset = 0;
    if (bytes.size() >= 10 &&
        std::string_view(reinterpret_cast<const char*>(bytes.data()), 3) == "ID3") {
        size_t id3_size = 10u + static_cast<size_t>(read_synchsafe_u32(bytes.data() + 6));
        if ((bytes[5] & 0x10u) != 0u) {
            id3_size += 10u;
        }
        if (id3_size > bytes.size()) {
            return Status::parse_error("aac id3 tag exceeds file size", std::string(kDomain));
        }
        offset = id3_size;
    }

    AacAdtsHeader first_frame;
    bool found_frame = false;
    u64 total_samples = 0;

    while (offset + 7 <= bytes.size()) {
        AacAdtsHeader frame;
        if (!try_parse_aac_adts_header(bytes.data() + offset, bytes.size() - offset, frame)) {
            if (found_frame) {
                break;
            }
            ++offset;
            continue;
        }

        if (offset + static_cast<size_t>(frame.frame_length) > bytes.size()) {
            if (!found_frame) {
                return Status::parse_error("aac frame exceeds file size", std::string(kDomain));
            }
            break;
        }

        if (!found_frame) {
            first_frame = frame;
            found_frame = true;
        } else if (frame.sample_rate != first_frame.sample_rate ||
                   frame.channels != first_frame.channels) {
            break;
        }

        total_samples += static_cast<u64>(frame.samples_per_frame);
        offset += static_cast<size_t>(frame.frame_length);
    }

    if (!found_frame || total_samples == 0u) {
        return Status::parse_error("aac adts frame header was not found", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::AAC, static_cast<i64>(bytes.size()));
    metadata.duration_seconds = first_frame.sample_rate > 0
        ? static_cast<f64>(total_samples) / static_cast<f64>(first_frame.sample_rate)
        : 0.0;
    if (metadata.duration_seconds > 0.0) {
        metadata.bitrate = static_cast<i64>(std::llround(
            (static_cast<f64>(metadata.file_size) * 8.0) / metadata.duration_seconds));
    }

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Audio;
    stream.codec_name = "aac";
    stream.sample_rate = first_frame.sample_rate;
    stream.channels = first_frame.channels;
    stream.duration_seconds = metadata.duration_seconds;
    stream.frame_count = clamp_u64_to_i64(total_samples);
    stream.bitrate = metadata.bitrate;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

struct Mp3FrameHeader {
    i32 sample_rate = 0;
    i32 channels = 0;
    i32 bitrate = 0;
    i32 samples_per_frame = 0;
    i32 frame_length = 0;
    std::string_view codec_name = "mp3";
};

bool try_parse_mp3_frame_header(const u8* data, size_t size, Mp3FrameHeader& header) {
    if (size < 4) {
        return false;
    }

    const u32 raw = read_u32_be(data);
    if ((raw & 0xFFE00000u) != 0xFFE00000u) {
        return false;
    }

    const u32 version_bits = (raw >> 19) & 0x3u;
    const u32 layer_bits = (raw >> 17) & 0x3u;
    const u32 bitrate_index = (raw >> 12) & 0xFu;
    const u32 sample_rate_index = (raw >> 10) & 0x3u;
    const u32 padding = (raw >> 9) & 0x1u;
    const u32 channel_mode = (raw >> 6) & 0x3u;

    if (version_bits == 0x1u || layer_bits == 0u || bitrate_index == 0u || bitrate_index == 0xFu ||
        sample_rate_index == 0x3u) {
        return false;
    }

    const bool is_mpeg1 = version_bits == 0x3u;
    const i32 base_sample_rates[3] = {44100, 48000, 32000};
    i32 sample_rate = base_sample_rates[sample_rate_index];
    if (version_bits == 0x2u) {
        sample_rate /= 2;
    } else if (version_bits == 0u) {
        sample_rate /= 4;
    }

    const i32 bitrate_v1_l1[16] = {0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0};
    const i32 bitrate_v1_l2[16] = {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0};
    const i32 bitrate_v1_l3[16] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
    const i32 bitrate_v2_l1[16] = {0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0};
    const i32 bitrate_v2_l23[16] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};

    i32 bitrate_kbps = 0;
    i32 samples_per_frame = 0;
    i32 frame_length = 0;
    std::string_view codec_name = "mp3";

    switch (layer_bits) {
        case 0x3u: {
            bitrate_kbps = (is_mpeg1 ? bitrate_v1_l1 : bitrate_v2_l1)[bitrate_index];
            samples_per_frame = 384;
            frame_length = ((12 * bitrate_kbps * 1000) / sample_rate + static_cast<i32>(padding)) * 4;
            codec_name = "mp1";
            break;
        }
        case 0x2u: {
            bitrate_kbps = (is_mpeg1 ? bitrate_v1_l2 : bitrate_v2_l23)[bitrate_index];
            samples_per_frame = 1152;
            frame_length = (144 * bitrate_kbps * 1000) / sample_rate + static_cast<i32>(padding);
            codec_name = "mp2";
            break;
        }
        case 0x1u: {
            bitrate_kbps = (is_mpeg1 ? bitrate_v1_l3 : bitrate_v2_l23)[bitrate_index];
            samples_per_frame = is_mpeg1 ? 1152 : 576;
            frame_length = ((is_mpeg1 ? 144 : 72) * bitrate_kbps * 1000) / sample_rate
                + static_cast<i32>(padding);
            codec_name = "mp3";
            break;
        }
        default:
            return false;
    }

    if (sample_rate <= 0 || bitrate_kbps <= 0 || samples_per_frame <= 0 || frame_length < 4) {
        return false;
    }

    header.sample_rate = sample_rate;
    header.channels = channel_mode == 0x3u ? 1 : 2;
    header.bitrate = bitrate_kbps * 1000;
    header.samples_per_frame = samples_per_frame;
    header.frame_length = frame_length;
    header.codec_name = codec_name;
    return true;
}

Result<MediaMetadata> parse_mp3(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 4) {
        return Status::parse_error("invalid mp3 header", std::string(kDomain));
    }

    size_t offset = 0;
    if (bytes.size() >= 10 &&
        std::string_view(reinterpret_cast<const char*>(bytes.data()), 3) == "ID3") {
        size_t id3_size = 10u + static_cast<size_t>(read_synchsafe_u32(bytes.data() + 6));
        if ((bytes[5] & 0x10u) != 0u) {
            id3_size += 10u;
        }
        if (id3_size > bytes.size()) {
            return Status::parse_error("mp3 id3 tag exceeds file size", std::string(kDomain));
        }
        offset = id3_size;
    }

    Mp3FrameHeader first_frame;
    bool found_frame = false;
    i64 frame_count = 0;

    while (offset + 4 <= bytes.size()) {
        Mp3FrameHeader frame;
        if (!try_parse_mp3_frame_header(bytes.data() + offset, bytes.size() - offset, frame)) {
            if (found_frame) {
                break;
            }
            ++offset;
            continue;
        }

        if (offset + static_cast<size_t>(frame.frame_length) > bytes.size()) {
            if (!found_frame) {
                return Status::parse_error("mp3 frame exceeds file size", std::string(kDomain));
            }
            break;
        }

        if (!found_frame) {
            first_frame = frame;
            found_frame = true;
        }

        ++frame_count;
        offset += static_cast<size_t>(frame.frame_length);
    }

    if (!found_frame || frame_count <= 0) {
        return Status::parse_error("mp3 frame header was not found", std::string(kDomain));
    }

    const u64 total_samples = static_cast<u64>(frame_count)
        * static_cast<u64>(first_frame.samples_per_frame);

    MediaMetadata metadata = base_metadata(path, ContainerFormat::MP3, static_cast<i64>(bytes.size()));
    metadata.duration_seconds = first_frame.sample_rate > 0
        ? static_cast<f64>(total_samples) / static_cast<f64>(first_frame.sample_rate)
        : 0.0;
    metadata.bitrate = metadata.duration_seconds > 0.0
        ? static_cast<i64>(std::llround(
            (static_cast<f64>(metadata.file_size) * 8.0) / metadata.duration_seconds))
        : static_cast<i64>(first_frame.bitrate);

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Audio;
    stream.codec_name = std::string(first_frame.codec_name);
    stream.sample_rate = first_frame.sample_rate;
    stream.channels = first_frame.channels;
    stream.duration_seconds = metadata.duration_seconds;
    stream.frame_count = clamp_u64_to_i64(total_samples);
    stream.bitrate = metadata.bitrate > 0 ? metadata.bitrate : static_cast<i64>(first_frame.bitrate);
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

Result<MediaMetadata> parse_ogg(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 27 ||
        std::string_view(reinterpret_cast<const char*>(bytes.data()), 4) != "OggS") {
        return Status::parse_error("invalid ogg header", std::string(kDomain));
    }

    i32 sample_rate = 0;
    i32 channels = 0;
    i64 nominal_bitrate = 0;
    u64 total_samples = 0;
    u64 pre_skip = 0;
    std::string codec_name;
    bool found_identification = false;
    std::vector<u8> packet;

    size_t offset = 0;
    while (offset + 27 <= bytes.size()) {
        if (std::string_view(reinterpret_cast<const char*>(bytes.data() + offset), 4) != "OggS") {
            return Status::parse_error("ogg page header is invalid", std::string(kDomain));
        }
        if (bytes[offset + 4] != 0u) {
            return Status::parse_error("unsupported ogg bitstream version", std::string(kDomain));
        }

        const u64 granule_position = read_u64_le(bytes.data() + offset + 6);
        const u8 page_segments = bytes[offset + 26];
        const size_t segment_table_offset = offset + 27;
        if (segment_table_offset + page_segments > bytes.size()) {
            return Status::parse_error("ogg segment table exceeds file size", std::string(kDomain));
        }

        size_t payload_size = 0;
        for (u8 segment_index = 0; segment_index < page_segments; ++segment_index) {
            payload_size += bytes[segment_table_offset + segment_index];
        }

        const size_t payload_offset = segment_table_offset + page_segments;
        if (payload_offset + payload_size > bytes.size()) {
            return Status::parse_error("ogg page payload exceeds file size", std::string(kDomain));
        }

        size_t cursor = payload_offset;
        for (u8 segment_index = 0; segment_index < page_segments; ++segment_index) {
            const size_t segment_size = bytes[segment_table_offset + segment_index];
            packet.insert(packet.end(), bytes.begin() + static_cast<std::ptrdiff_t>(cursor),
                          bytes.begin() + static_cast<std::ptrdiff_t>(cursor + segment_size));
            cursor += segment_size;

            if (segment_size < 255u) {
                if (!found_identification && packet.size() >= 19 &&
                    std::string_view(reinterpret_cast<const char*>(packet.data()), 8) == "OpusHead") {
                    channels = static_cast<i32>(packet[9]);
                    pre_skip = read_u16_le(packet.data() + 10);
                    sample_rate = 48000;
                    codec_name = "opus";
                    found_identification = true;
                } else if (!found_identification && packet.size() >= 30 && packet[0] == 0x01u &&
                           std::string_view(reinterpret_cast<const char*>(packet.data() + 1), 6) == "vorbis") {
                    channels = static_cast<i32>(packet[11]);
                    sample_rate = static_cast<i32>(read_u32_le(packet.data() + 12));
                    nominal_bitrate = static_cast<i64>(read_i32_le(packet.data() + 20));
                    codec_name = "vorbis";
                    found_identification = true;
                }
                packet.clear();
            }
        }

        if (granule_position != std::numeric_limits<u64>::max()) {
            total_samples = granule_position;
        }
        offset = payload_offset + payload_size;
    }

    if (!found_identification || sample_rate <= 0 || channels <= 0) {
        return Status::parse_error("ogg identification header is incomplete", std::string(kDomain));
    }

    u64 pcm_samples = total_samples;
    if (codec_name == "opus" && pcm_samples > pre_skip) {
        pcm_samples -= pre_skip;
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::OGG, static_cast<i64>(bytes.size()));
    metadata.duration_seconds = sample_rate > 0 && pcm_samples > 0
        ? static_cast<f64>(pcm_samples) / static_cast<f64>(sample_rate)
        : 0.0;
    metadata.bitrate = metadata.duration_seconds > 0.0
        ? static_cast<i64>(std::llround(
            (static_cast<f64>(metadata.file_size) * 8.0) / metadata.duration_seconds))
        : nominal_bitrate;

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Audio;
    stream.codec_name = codec_name;
    stream.sample_rate = sample_rate;
    stream.channels = channels;
    stream.duration_seconds = metadata.duration_seconds;
    stream.frame_count = clamp_u64_to_i64(pcm_samples);
    stream.bitrate = metadata.bitrate > 0 ? metadata.bitrate : nominal_bitrate;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

void copy_exif_tag_if_present(MediaMetadata& metadata,
                              const ExifData& exif,
                              std::string_view tag_name) {
    if (!exif.has(tag_name)) {
        return;
    }

    const std::string value = exif.get_string(tag_name);
    if (!value.empty()) {
        metadata.tags[std::string(tag_name)] = value;
    }
}

void merge_exif_tags(MediaMetadata& metadata, const ExifData& exif) {
    static constexpr std::array<std::string_view, 13> kExifTags = {
        "Make",
        "Model",
        "DateTime",
        "DateTimeOriginal",
        "DateTimeDigitized",
        "Orientation",
        "ExposureTime",
        "FNumber",
        "ISOSpeedRatings",
        "FocalLength",
        "LensModel",
        "GPSLatitude",
        "GPSLongitude",
    };

    for (std::string_view tag_name : kExifTags) {
        copy_exif_tag_if_present(metadata, exif, tag_name);
    }
}

void apply_exif_dimensions(const ExifData& exif, i32& width, i32& height) {
    if (width <= 0) {
        width = exif.image_width();
    }
    if (height <= 0) {
        height = exif.image_height();
    }
    if (width <= 0) {
        width = exif.get_int("PixelXDimension");
    }
    if (height <= 0) {
        height = exif.get_int("PixelYDimension");
    }
}

bool merge_bmff_exif_tags(const std::vector<u8>& bytes, MediaMetadata& metadata) {
    BmffBox iloc;
    std::vector<BmffItemInfo> items;
    if (!collect_bmff_metadata_items(bytes, iloc, items)) {
        return false;
    }

    for (const auto& item : items) {
        if (item.item_type != fourcc("Exif")) {
            continue;
        }

        BmffItemLocation location;
        if (!try_find_bmff_item_location(bytes, iloc, item.item_id, location)) {
            continue;
        }

        ExifData exif;
        if (!try_parse_bmff_exif_payload(bytes.data() + location.offset, location.length, exif)) {
            continue;
        }

        merge_exif_tags(metadata, exif);
        return true;
    }

    return false;
}

bool merge_bmff_xmp_tags(const std::vector<u8>& bytes, MediaMetadata& metadata) {
    BmffBox iloc;
    std::vector<BmffItemInfo> items;
    if (!collect_bmff_metadata_items(bytes, iloc, items)) {
        return false;
    }

    bool merged = false;
    for (const auto& item : items) {
        if (!is_bmff_xmp_item(item)) {
            continue;
        }

        BmffItemLocation location;
        if (!try_find_bmff_item_location(bytes, iloc, item.item_id, location)) {
            continue;
        }

        const std::string_view xml(
            reinterpret_cast<const char*>(bytes.data() + location.offset),
            location.length);
        const size_t previous_tag_count = metadata.tags.size();
        merge_xmp_tags(metadata, xml);
        merged = merged || metadata.tags.size() != previous_tag_count;
    }

    return merged;
}

std::string jpeg_pixel_format(i32 component_count) {
    switch (component_count) {
        case 1: return "gray";
        case 3: return "rgb";
        case 4: return "cmyk";
        default: return "unknown";
    }
}

bool is_jpeg_sof_marker(u8 marker) {
    switch (marker) {
        case 0xC0:
        case 0xC1:
        case 0xC2:
        case 0xC3:
        case 0xC5:
        case 0xC6:
        case 0xC7:
        case 0xC9:
        case 0xCA:
        case 0xCB:
        case 0xCD:
        case 0xCE:
        case 0xCF:
            return true;
        default:
            return false;
    }
}

bool try_read_jpeg_frame_info(const std::vector<u8>& bytes,
                              i32& width,
                              i32& height,
                              i32& bit_depth,
                              i32& component_count) {
    if (bytes.size() < 4 || bytes[0] != 0xFF || bytes[1] != 0xD8) {
        return false;
    }

    size_t offset = 2;
    while (offset + 1 < bytes.size()) {
        while (offset < bytes.size() && bytes[offset] == 0xFF) {
            ++offset;
        }
        if (offset >= bytes.size()) {
            break;
        }

        const u8 marker = bytes[offset++];
        if (marker == 0x00) {
            continue;
        }
        if (marker == 0xD9 || marker == 0xDA) {
            break;
        }
        if (marker >= 0xD0 && marker <= 0xD7) {
            continue;
        }
        if (offset + 2 > bytes.size()) {
            return false;
        }

        const u16 segment_size = read_u16_be(bytes.data() + offset);
        offset += 2;
        if (segment_size < 2) {
            return false;
        }

        const size_t payload_size = static_cast<size_t>(segment_size) - 2u;
        if (offset + payload_size > bytes.size()) {
            return false;
        }

        if (is_jpeg_sof_marker(marker)) {
            if (payload_size < 6) {
                return false;
            }

            bit_depth = static_cast<i32>(bytes[offset]);
            height = static_cast<i32>(read_u16_be(bytes.data() + offset + 1));
            width = static_cast<i32>(read_u16_be(bytes.data() + offset + 3));
            component_count = static_cast<i32>(bytes[offset + 5]);
            return width > 0 && height > 0;
        }

        offset += payload_size;
    }

    return false;
}

Result<MediaMetadata> parse_jpeg(const std::string& path, const std::vector<u8>& bytes) {
    i32 width = 0;
    i32 height = 0;
    i32 bit_depth = 8;
    i32 component_count = 0;
    if (!try_read_jpeg_frame_info(bytes, width, height, bit_depth, component_count)) {
        return Status::parse_error("invalid jpeg frame header", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::JPEG, static_cast<i64>(bytes.size()));

    auto exif_result = parse_exif_jpeg(path);
    if (exif_result.ok()) {
        merge_exif_tags(metadata, exif_result.value());
        apply_exif_dimensions(exif_result.value(), width, height);
    }

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Video;
    stream.codec_name = "jpeg";
    stream.width = width;
    stream.height = height;
    stream.bit_depth = bit_depth;
    stream.pixel_format = jpeg_pixel_format(component_count);
    stream.frame_count = 1;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

Result<MediaMetadata> parse_tiff_like(const std::string& path,
                                      const std::vector<u8>& bytes,
                                      ContainerFormat container,
                                      std::string_view codec_name) {
    auto exif_result = parse_exif_tiff(path);
    if (!exif_result.ok()) {
        return exif_result.error();
    }

    i32 width = 0;
    i32 height = 0;
    apply_exif_dimensions(exif_result.value(), width, height);
    if (width <= 0 || height <= 0) {
        return Status::parse_error("tiff dimensions were not found", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, container, static_cast<i64>(bytes.size()));
    merge_exif_tags(metadata, exif_result.value());

    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Video;
    stream.codec_name = std::string(codec_name);
    stream.width = width;
    stream.height = height;
    stream.bit_depth = std::max(1, exif_result.value().get_int("BitsPerSample", 8));
    stream.pixel_format = "unknown";
    stream.frame_count = 1;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

Result<MediaMetadata> parse_tiff(const std::string& path, const std::vector<u8>& bytes) {
    return parse_tiff_like(path, bytes, ContainerFormat::TIFF, "tiff");
}

std::string png_pixel_format(u8 color_type) {
    switch (color_type) {
    case 0: return "gray";
    case 2: return "rgb";
    case 3: return "indexed";
    case 4: return "graya";
    case 6: return "rgba";
    default: return "unknown";
    }
}

Result<MediaMetadata> parse_png(const std::string& path, const std::vector<u8>& bytes) {
    static constexpr std::array<u8, 8> kSig = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    if (bytes.size() < 33 || !std::equal(kSig.begin(), kSig.end(), bytes.begin())
        || read_u32_be(bytes.data() + 8) != 13
        || std::string_view(reinterpret_cast<const char*>(bytes.data() + 12), 4) != "IHDR") {
        return Status::parse_error("invalid png header", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::PNG, static_cast<i64>(bytes.size()));
    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Video;
    stream.codec_name = "png";
    stream.width = static_cast<i32>(read_u32_be(bytes.data() + 16));
    stream.height = static_cast<i32>(read_u32_be(bytes.data() + 20));
    stream.bit_depth = static_cast<i32>(bytes[24]);
    stream.pixel_format = png_pixel_format(bytes[25]);
    stream.frame_count = 1;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

std::string bmp_pixel_format(u16 bits_per_pixel) {
    switch (bits_per_pixel) {
    case 8: return "gray";
    case 24: return "bgr24";
    case 32: return "bgra32";
    default: return "unknown";
    }
}

Result<MediaMetadata> parse_bmp(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 54 || bytes[0] != 'B' || bytes[1] != 'M') {
        return Status::parse_error("invalid bmp header", std::string(kDomain));
    }

    const i32 width = read_i32_le(bytes.data() + 18);
    const i32 height = read_i32_le(bytes.data() + 22);
    const u16 bits_per_pixel = read_u16_le(bytes.data() + 28);
    if (width <= 0 || height == 0 || bits_per_pixel == 0) {
        return Status::parse_error("invalid bmp dimensions", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::BMP, static_cast<i64>(bytes.size()));
    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Video;
    stream.codec_name = "bmp";
    stream.width = width;
    stream.height = std::abs(height);
    stream.bit_depth = static_cast<i32>(bits_per_pixel);
    stream.pixel_format = bmp_pixel_format(bits_per_pixel);
    stream.frame_count = 1;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

Result<MediaMetadata> parse_webp(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 30
        || std::string_view(reinterpret_cast<const char*>(bytes.data()), 4) != "RIFF"
        || std::string_view(reinterpret_cast<const char*>(bytes.data() + 8), 4) != "WEBP"
        || std::string_view(reinterpret_cast<const char*>(bytes.data() + 12), 4) != "VP8X") {
        return Status::parse_error("invalid webp header", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::WebP, static_cast<i64>(bytes.size()));
    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Video;
    stream.codec_name = "webp";
    stream.width = static_cast<i32>(read_u24_le(bytes.data() + 24) + 1);
    stream.height = static_cast<i32>(read_u24_le(bytes.data() + 27) + 1);
    stream.bit_depth = 8;
    stream.pixel_format = "rgba";
    stream.frame_count = 1;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

Result<MediaMetadata> parse_exr(const std::string& path, const std::vector<u8>& bytes) {
    if (bytes.size() < 16 || read_u32_le(bytes.data()) != 20000630u) {
        return Status::parse_error("invalid exr header", std::string(kDomain));
    }

    i32 width = 0;
    i32 height = 0;
    i32 bit_depth = 16;
    std::string pixel_format = "rgba";

    size_t offset = 8;
    while (offset < bytes.size()) {
        const std::string name = read_cstr(bytes, offset);
        if (name.empty()) {
            break;
        }
        const std::string type = read_cstr(bytes, offset);
        if (offset + 4 > bytes.size()) {
            return Status::parse_error("invalid exr attribute size", std::string(kDomain));
        }
        const u32 size = read_u32_le(bytes.data() + offset);
        offset += 4;
        if (offset + size > bytes.size()) {
            return Status::parse_error("exr attribute exceeds file size", std::string(kDomain));
        }

        if (name == "dataWindow" && type == "box2i" && size >= 16) {
            const i32 min_x = read_i32_le(bytes.data() + offset);
            const i32 min_y = read_i32_le(bytes.data() + offset + 4);
            const i32 max_x = read_i32_le(bytes.data() + offset + 8);
            const i32 max_y = read_i32_le(bytes.data() + offset + 12);
            width = max_x - min_x + 1;
            height = max_y - min_y + 1;
        } else if (name == "channels" && type == "chlist" && size >= 1) {
            bool has_r = false;
            bool has_g = false;
            bool has_b = false;
            bool has_a = false;
            size_t cursor = offset;
            while (cursor < offset + size && bytes[cursor] != 0) {
                const size_t name_start = cursor;
                while (cursor < offset + size && bytes[cursor] != 0) {
                    ++cursor;
                }
                if (cursor >= offset + size) {
                    break;
                }
                const std::string channel(reinterpret_cast<const char*>(bytes.data() + name_start),
                                          cursor - name_start);
                ++cursor;
                if (cursor + 16 > offset + size) {
                    break;
                }
                const i32 pixel_type = read_i32_le(bytes.data() + cursor);
                bit_depth = pixel_type == 2 ? 32 : (pixel_type == 0 ? 32 : 16);
                cursor += 16;
                has_r = has_r || channel == "R";
                has_g = has_g || channel == "G";
                has_b = has_b || channel == "B";
                has_a = has_a || channel == "A";
            }
            pixel_format = has_r && has_g && has_b ? (has_a ? "rgba" : "rgb") : "unknown";
        }

        offset += size;
    }

    if (width <= 0 || height <= 0) {
        return Status::parse_error("exr dimensions were not found", std::string(kDomain));
    }

    MediaMetadata metadata = base_metadata(path, ContainerFormat::EXR, static_cast<i64>(bytes.size()));
    StreamInfo stream;
    stream.index = 0;
    stream.type = StreamInfo::Type::Video;
    stream.codec_name = "exr";
    stream.width = width;
    stream.height = height;
    stream.bit_depth = bit_depth;
    stream.pixel_format = pixel_format;
    stream.frame_count = 1;
    metadata.streams.push_back(std::move(stream));
    return metadata;
}

} // namespace

i32 MediaMetadata::video_stream_count() const {
    return static_cast<i32>(std::count_if(streams.begin(), streams.end(), [](const auto& stream) {
        return stream.type == StreamInfo::Type::Video;
    }));
}

i32 MediaMetadata::audio_stream_count() const {
    return static_cast<i32>(std::count_if(streams.begin(), streams.end(), [](const auto& stream) {
        return stream.type == StreamInfo::Type::Audio;
    }));
}

const StreamInfo* MediaMetadata::first_video_stream() const {
    for (const auto& stream : streams) {
        if (stream.type == StreamInfo::Type::Video) {
            return &stream;
        }
    }
    return nullptr;
}

const StreamInfo* MediaMetadata::first_audio_stream() const {
    for (const auto& stream : streams) {
        if (stream.type == StreamInfo::Type::Audio) {
            return &stream;
        }
    }
    return nullptr;
}

Result<MediaMetadata> probe_wav(const std::string& path) {
    auto bytes = read_file(path);
    if (!bytes.ok()) {
        return bytes.error();
    }
    return parse_wav(path, bytes.value());
}

Result<MediaMetadata> probe_png(const std::string& path) {
    auto bytes = read_file(path);
    if (!bytes.ok()) {
        return bytes.error();
    }
    return parse_png(path, bytes.value());
}

Result<MediaMetadata> probe_bmp(const std::string& path) {
    auto bytes = read_file(path);
    if (!bytes.ok()) {
        return bytes.error();
    }
    return parse_bmp(path, bytes.value());
}

Result<MediaMetadata> probe(const std::string& path) {
    auto bytes = read_file(path);
    if (!bytes.ok()) {
        return bytes.error();
    }

    auto detected = detect_format(path);
    if (!detected.ok()) {
        return detected.error();
    }

    switch (detected.value().format) {
    case ContainerFormat::WAV:
        return parse_wav(path, bytes.value());
    case ContainerFormat::MKV:
    case ContainerFormat::WebM:
        return parse_matroska(path, bytes.value(), detected.value().format);
    case ContainerFormat::AAC:
        return parse_aac(path, bytes.value());
    case ContainerFormat::FLAC:
        return parse_flac(path, bytes.value());
    case ContainerFormat::MP3:
        return parse_mp3(path, bytes.value());
    case ContainerFormat::OGG:
        return parse_ogg(path, bytes.value());
    case ContainerFormat::AIFF:
        return parse_aiff(path, bytes.value());
    case ContainerFormat::JPEG:
        return parse_jpeg(path, bytes.value());
    case ContainerFormat::TIFF:
        return parse_tiff(path, bytes.value());
    case ContainerFormat::CR2:
        return parse_tiff_like(path, bytes.value(), ContainerFormat::CR2, "Canon CR2");
    case ContainerFormat::NEF:
        return parse_tiff_like(path, bytes.value(), ContainerFormat::NEF, "Nikon NEF");
    case ContainerFormat::ARW:
        return parse_tiff_like(path, bytes.value(), ContainerFormat::ARW, "Sony ARW");
    case ContainerFormat::DNG:
        return parse_tiff_like(path, bytes.value(), ContainerFormat::DNG, "DNG");
    case ContainerFormat::PNG:
        return parse_png(path, bytes.value());
    case ContainerFormat::BMP:
        return parse_bmp(path, bytes.value());
    case ContainerFormat::WebP:
        return parse_webp(path, bytes.value());
    case ContainerFormat::EXR:
        return parse_exr(path, bytes.value());
    case ContainerFormat::MP4:
    case ContainerFormat::MOV:
    case ContainerFormat::CRM:
    case ContainerFormat::BRAW:
    case ContainerFormat::HEIF:
    case ContainerFormat::CR3: {
        MediaMetadata metadata = base_metadata(path,
                                              detected.value().format,
                                              static_cast<i64>(bytes.value().size()));
        MediaMetadata still_metadata = metadata;
        const bool has_still_image_stream =
            detected.value().is_image &&
            fill_bmff_still_image_stream(bytes.value(), still_metadata);
        fill_bmff_movie_duration(bytes.value(), metadata);
        fill_bmff_streams(bytes.value(), metadata);
        normalize_bmff_raw_video_stream_codecs(metadata);
        if (has_still_image_stream) {
            metadata.streams = std::move(still_metadata.streams);
            metadata.duration_seconds = 0.0;
        }
        merge_bmff_exif_tags(bytes.value(), metadata);
        merge_bmff_xmp_tags(bytes.value(), metadata);
        if (metadata.duration_seconds <= 0.0) {
            for (const auto& stream : metadata.streams) {
                metadata.duration_seconds = std::max(metadata.duration_seconds, stream.duration_seconds);
            }
        }
        if (metadata.duration_seconds > 0.0) {
            metadata.bitrate = static_cast<i64>(
                std::llround((static_cast<f64>(metadata.file_size) * 8.0) / metadata.duration_seconds));
            for (auto& stream : metadata.streams) {
                if (stream.duration_seconds <= 0.0) {
                    stream.duration_seconds = metadata.duration_seconds;
                }
                if (stream.bitrate <= 0 && stream.duration_seconds > 0.0) {
                    stream.bitrate = static_cast<i64>(
                        std::llround((static_cast<f64>(metadata.file_size) * 8.0) /
                                     stream.duration_seconds));
                }
            }
        }
        return metadata;
    }
    case ContainerFormat::R3D:
    case ContainerFormat::ARI: {
        MediaMetadata metadata = base_metadata(path,
                                              detected.value().format,
                                              static_cast<i64>(bytes.value().size()));
        return metadata;
    }
    default: {
        MediaMetadata metadata = base_metadata(path,
                                              detected.value().format,
                                              static_cast<i64>(bytes.value().size()));
        return metadata;
    }
    }
}

} // namespace hola::media_fmt
