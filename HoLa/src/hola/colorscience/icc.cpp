// hola/colorscience/icc.cpp - Basic ICC profile parsing implementation
#include "hola/colorscience/icc.h"

#include "hola/algo/math_utils.h"
#include "hola/core/file_io.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace hola::color {

// ============================================================
// ICC binary helpers
// ============================================================

static u32 read_u32_be(const u8* p) {
    return (static_cast<u32>(p[0]) << 24) |
           (static_cast<u32>(p[1]) << 16) |
           (static_cast<u32>(p[2]) << 8) |
           static_cast<u32>(p[3]);
}

static u16 read_u16_be(const u8* p) {
    return static_cast<u16>((static_cast<u16>(p[0]) << 8) | static_cast<u16>(p[1]));
}

static f32 read_s15fixed16(const u8* p) {
    const i32 raw = static_cast<i32>(read_u32_be(p));
    return static_cast<f32>(raw) / 65536.0f;
}

static f32 read_u8fixed8(const u8* p) {
    const u16 raw = read_u16_be(p);
    return static_cast<f32>(raw) / 256.0f;
}

static std::string read_sig(const u8* p) {
    return std::string(reinterpret_cast<const char*>(p), 4);
}

static u32 sig_to_u32(const char* s) {
    return (static_cast<u32>(s[0]) << 24) |
           (static_cast<u32>(s[1]) << 16) |
           (static_cast<u32>(s[2]) << 8) |
           static_cast<u32>(s[3]);
}

constexpr size_t kMaxInflatedIccBytes = 64u * 1024u * 1024u;

static u32 compute_adler32(const u8* data, size_t size) {
    constexpr u32 kMod = 65521u;
    u32 a = 1u;
    u32 b = 0u;
    for (size_t i = 0; i < size; ++i) {
        a += data[i];
        if (a >= kMod) {
            a -= kMod;
        }
        b += a;
        if (b >= kMod) {
            b %= kMod;
        }
    }
    return (b << 16) | a;
}

class DeflateBitReader {
public:
    DeflateBitReader(const u8* data, size_t size) : data_(data), size_(size) {}

    bool read_bits(u32 count, u32& value) {
        if (count > 24 || bit_offset_ + count > size_ * 8u) {
            return false;
        }

        value = 0;
        for (u32 i = 0; i < count; ++i) {
            const size_t byte_index = (bit_offset_ + i) >> 3u;
            const u32 bit_index = static_cast<u32>((bit_offset_ + i) & 7u);
            value |= ((static_cast<u32>(data_[byte_index]) >> bit_index) & 1u) << i;
        }

        bit_offset_ += count;
        return true;
    }

    void align_to_byte() {
        bit_offset_ = (bit_offset_ + 7u) & ~size_t(7u);
    }

    size_t byte_offset() const {
        return bit_offset_ >> 3u;
    }

    size_t size() const {
        return size_;
    }

    const u8* data() const {
        return data_;
    }

    bool advance_bytes(size_t count) {
        if (byte_offset() + count > size_) {
            return false;
        }
        bit_offset_ += count * 8u;
        return true;
    }

private:
    const u8* data_ = nullptr;
    size_t size_ = 0;
    size_t bit_offset_ = 0;
};

struct DeflateHuffmanTree {
    struct Node {
        std::array<i32, 2> child = {-1, -1};
        i32 symbol = -1;
    };

    bool build(const std::vector<u8>& code_lengths, std::string& error) {
        nodes.clear();
        nodes.push_back({});

        std::array<u16, 16> bl_count{};
        for (const u8 len : code_lengths) {
            if (len > 15) {
                error = "Invalid DEFLATE code length";
                return false;
            }
            if (len != 0) {
                ++bl_count[len];
            }
        }

        std::array<u16, 16> next_code{};
        u32 code = 0;
        for (i32 bits = 1; bits <= 15; ++bits) {
            code = (code + bl_count[bits - 1]) << 1u;
            if (code > (1u << bits)) {
                error = "Oversubscribed DEFLATE Huffman tree";
                return false;
            }
            next_code[bits] = static_cast<u16>(code);
        }

        for (size_t symbol = 0; symbol < code_lengths.size(); ++symbol) {
            const u8 len = code_lengths[symbol];
            if (len == 0) {
                continue;
            }

            const u16 symbol_code = next_code[len]++;
            if (symbol_code >= (1u << len)) {
                error = "Invalid canonical DEFLATE code";
                return false;
            }

            i32 node_index = 0;
            for (u8 bit_index = 0; bit_index < len; ++bit_index) {
                const i32 bit = static_cast<i32>((symbol_code >> bit_index) & 1u);
                i32& child = nodes[node_index].child[bit];
                if (child < 0) {
                    child = static_cast<i32>(nodes.size());
                    nodes.push_back({});
                }
                node_index = child;
            }

            if (nodes[node_index].symbol >= 0) {
                error = "Conflicting DEFLATE Huffman codes";
                return false;
            }
            nodes[node_index].symbol = static_cast<i32>(symbol);
        }

        return true;
    }

    bool empty() const {
        return nodes.size() == 1 && nodes[0].symbol < 0 &&
               nodes[0].child[0] < 0 && nodes[0].child[1] < 0;
    }

    bool decode(DeflateBitReader& reader, u16& symbol, std::string& error) const {
        if (empty()) {
            error = "Missing DEFLATE Huffman tree";
            return false;
        }

        i32 node_index = 0;
        while (true) {
            const Node& node = nodes[node_index];
            if (node.symbol >= 0) {
                symbol = static_cast<u16>(node.symbol);
                return true;
            }

            u32 bit = 0;
            if (!reader.read_bits(1, bit)) {
                error = "Unexpected end of DEFLATE stream";
                return false;
            }

            node_index = node.child[static_cast<size_t>(bit)];
            if (node_index < 0) {
                error = "Invalid DEFLATE Huffman symbol";
                return false;
            }
        }
    }

    std::vector<Node> nodes = {Node{}};
};

static bool append_output_byte(std::vector<u8>& output, u8 value, std::string& error) {
    if (output.size() >= kMaxInflatedIccBytes) {
        error = "Inflated ICC payload exceeds supported size";
        return false;
    }
    output.push_back(value);
    return true;
}

static bool append_output_span(std::vector<u8>& output, const u8* data, size_t size, std::string& error) {
    if (output.size() + size > kMaxInflatedIccBytes) {
        error = "Inflated ICC payload exceeds supported size";
        return false;
    }
    output.insert(output.end(), data, data + size);
    return true;
}

static bool build_fixed_huffman_trees(DeflateHuffmanTree& literal_tree,
                                      DeflateHuffmanTree& distance_tree,
                                      std::string& error) {
    std::vector<u8> literal_lengths(288, 0);
    for (i32 i = 0; i <= 143; ++i) literal_lengths[i] = 8;
    for (i32 i = 144; i <= 255; ++i) literal_lengths[i] = 9;
    for (i32 i = 256; i <= 279; ++i) literal_lengths[i] = 7;
    for (i32 i = 280; i <= 287; ++i) literal_lengths[i] = 8;

    std::vector<u8> distance_lengths(32, 5);
    return literal_tree.build(literal_lengths, error) &&
           distance_tree.build(distance_lengths, error);
}

static bool read_dynamic_huffman_trees(DeflateBitReader& reader,
                                       DeflateHuffmanTree& literal_tree,
                                       DeflateHuffmanTree& distance_tree,
                                       std::string& error) {
    u32 hlit_bits = 0;
    u32 hdist_bits = 0;
    u32 hclen_bits = 0;
    if (!reader.read_bits(5, hlit_bits) ||
        !reader.read_bits(5, hdist_bits) ||
        !reader.read_bits(4, hclen_bits)) {
        error = "Truncated DEFLATE dynamic Huffman header";
        return false;
    }

    const size_t literal_count = 257u + hlit_bits;
    const size_t distance_count = 1u + hdist_bits;
    const size_t code_length_count = 4u + hclen_bits;

    static constexpr std::array<i32, 19> kCodeLengthOrder = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };

    std::vector<u8> code_length_lengths(19, 0);
    for (size_t i = 0; i < code_length_count; ++i) {
        u32 value = 0;
        if (!reader.read_bits(3, value)) {
            error = "Truncated DEFLATE code-length alphabet";
            return false;
        }
        code_length_lengths[static_cast<size_t>(kCodeLengthOrder[i])] = static_cast<u8>(value);
    }

    DeflateHuffmanTree code_length_tree;
    if (!code_length_tree.build(code_length_lengths, error)) {
        return false;
    }

    std::vector<u8> combined_lengths(literal_count + distance_count, 0);
    size_t index = 0;
    while (index < combined_lengths.size()) {
        u16 symbol = 0;
        if (!code_length_tree.decode(reader, symbol, error)) {
            return false;
        }

        if (symbol <= 15) {
            combined_lengths[index++] = static_cast<u8>(symbol);
            continue;
        }

        if (symbol == 16) {
            if (index == 0) {
                error = "DEFLATE repeat code missing previous length";
                return false;
            }

            u32 repeat_bits = 0;
            if (!reader.read_bits(2, repeat_bits)) {
                error = "Truncated DEFLATE repeat code";
                return false;
            }

            const size_t repeat_count = 3u + repeat_bits;
            if (index + repeat_count > combined_lengths.size()) {
                error = "DEFLATE repeat code overruns code lengths";
                return false;
            }

            const u8 repeated = combined_lengths[index - 1];
            for (size_t i = 0; i < repeat_count; ++i) {
                combined_lengths[index++] = repeated;
            }
            continue;
        }

        if (symbol == 17 || symbol == 18) {
            const u32 extra_bits = (symbol == 17) ? 3u : 7u;
            const size_t repeat_base = (symbol == 17) ? 3u : 11u;
            u32 repeat_value = 0;
            if (!reader.read_bits(extra_bits, repeat_value)) {
                error = "Truncated DEFLATE zero-repeat code";
                return false;
            }

            const size_t repeat_count = repeat_base + repeat_value;
            if (index + repeat_count > combined_lengths.size()) {
                error = "DEFLATE zero-repeat overruns code lengths";
                return false;
            }

            for (size_t i = 0; i < repeat_count; ++i) {
                combined_lengths[index++] = 0;
            }
            continue;
        }

        error = "Invalid DEFLATE code-length symbol";
        return false;
    }

    std::vector<u8> literal_lengths(combined_lengths.begin(), combined_lengths.begin() + literal_count);
    std::vector<u8> distance_lengths(combined_lengths.begin() + literal_count, combined_lengths.end());
    if (!literal_tree.build(literal_lengths, error) || literal_tree.empty()) {
        if (error.empty()) {
            error = "Invalid DEFLATE literal/length tree";
        }
        return false;
    }
    if (!distance_tree.build(distance_lengths, error)) {
        return false;
    }

    return true;
}

static bool inflate_huffman_block(DeflateBitReader& reader,
                                  const DeflateHuffmanTree& literal_tree,
                                  const DeflateHuffmanTree& distance_tree,
                                  std::vector<u8>& output,
                                  std::string& error) {
    static constexpr std::array<u16, 29> kLengthBase = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27,
        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static constexpr std::array<u8, 29> kLengthExtraBits = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
        2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static constexpr std::array<u16, 30> kDistanceBase = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
        193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
        6145, 8193, 12289, 16385, 24577
    };
    static constexpr std::array<u8, 30> kDistanceExtraBits = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
        6, 7, 7, 8, 8, 9, 9, 10, 10, 11,
        11, 12, 12, 13, 13
    };

    while (true) {
        u16 symbol = 0;
        if (!literal_tree.decode(reader, symbol, error)) {
            return false;
        }

        if (symbol < 256) {
            if (!append_output_byte(output, static_cast<u8>(symbol), error)) {
                return false;
            }
            continue;
        }

        if (symbol == 256) {
            return true;
        }

        if (symbol < 257 || symbol > 285) {
            error = "Invalid DEFLATE length symbol";
            return false;
        }

        const size_t length_index = static_cast<size_t>(symbol - 257);
        u32 length = kLengthBase[length_index];
        if (const u8 extra_bits = kLengthExtraBits[length_index]; extra_bits != 0) {
            u32 extra = 0;
            if (!reader.read_bits(extra_bits, extra)) {
                error = "Truncated DEFLATE length extra bits";
                return false;
            }
            length += extra;
        }

        if (distance_tree.empty()) {
            error = "DEFLATE block is missing distance codes";
            return false;
        }

        u16 distance_symbol = 0;
        if (!distance_tree.decode(reader, distance_symbol, error)) {
            return false;
        }
        if (distance_symbol >= kDistanceBase.size()) {
            error = "Invalid DEFLATE distance symbol";
            return false;
        }

        u32 distance = kDistanceBase[distance_symbol];
        if (const u8 extra_bits = kDistanceExtraBits[distance_symbol]; extra_bits != 0) {
            u32 extra = 0;
            if (!reader.read_bits(extra_bits, extra)) {
                error = "Truncated DEFLATE distance extra bits";
                return false;
            }
            distance += extra;
        }

        if (distance == 0 || distance > output.size()) {
            error = "DEFLATE back-reference exceeds output window";
            return false;
        }
        if (output.size() + length > kMaxInflatedIccBytes) {
            error = "Inflated ICC payload exceeds supported size";
            return false;
        }

        for (u32 i = 0; i < length; ++i) {
            output.push_back(output[output.size() - distance]);
        }
    }
}

static bool inflate_stored_block(DeflateBitReader& reader,
                                 std::vector<u8>& output,
                                 std::string& error) {
    reader.align_to_byte();
    const size_t offset = reader.byte_offset();
    if (offset + 4 > reader.size()) {
        error = "Truncated DEFLATE stored block header";
        return false;
    }

    const u8* header = reader.data() + offset;
    const u16 len = static_cast<u16>(header[0]) | (static_cast<u16>(header[1]) << 8);
    const u16 nlen = static_cast<u16>(header[2]) | (static_cast<u16>(header[3]) << 8);
    if (static_cast<u16>(len ^ 0xFFFFu) != nlen) {
        error = "Corrupt DEFLATE stored block length";
        return false;
    }

    const size_t data_offset = offset + 4;
    if (data_offset + len > reader.size()) {
        error = "Truncated DEFLATE stored block payload";
        return false;
    }

    if (!reader.advance_bytes(4 + len)) {
        error = "Failed to advance past DEFLATE stored block";
        return false;
    }

    return append_output_span(output, reader.data() + data_offset, len, error);
}

static Result<std::vector<u8>> inflate_zlib_stream(const u8* data, size_t size) {
    if (!data || size < 6) {
        return Status::parse_error("zlib stream too small");
    }

    const u8 cmf = data[0];
    const u8 flg = data[1];
    if ((cmf & 0x0Fu) != 8u) {
        return Status::unsupported("Unsupported zlib compression method in PNG ICC");
    }
    if ((cmf >> 4u) > 7u) {
        return Status::parse_error("Invalid zlib window size in PNG ICC");
    }
    if (((static_cast<u32>(cmf) << 8u) | flg) % 31u != 0u) {
        return Status::parse_error("Corrupt zlib header in PNG ICC");
    }
    if ((flg & 0x20u) != 0u) {
        return Status::unsupported("PNG ICC stream uses an unsupported preset dictionary");
    }

    DeflateBitReader reader(data + 2, size - 6);
    std::vector<u8> output;
    output.reserve(std::min<size_t>(size * 4u, 65536u));
    std::string error;

    bool final_block = false;
    while (!final_block) {
        u32 final_flag = 0;
        u32 block_type = 0;
        if (!reader.read_bits(1, final_flag) || !reader.read_bits(2, block_type)) {
            return Status::parse_error("Truncated DEFLATE block header in PNG ICC");
        }

        final_block = (final_flag != 0);
        if (block_type == 0) {
            if (!inflate_stored_block(reader, output, error)) {
                return Status::parse_error(error);
            }
            continue;
        }

        DeflateHuffmanTree literal_tree;
        DeflateHuffmanTree distance_tree;
        if (block_type == 1) {
            if (!build_fixed_huffman_trees(literal_tree, distance_tree, error)) {
                return Status::parse_error(error);
            }
        } else if (block_type == 2) {
            if (!read_dynamic_huffman_trees(reader, literal_tree, distance_tree, error)) {
                return Status::parse_error(error);
            }
        } else {
            return Status::parse_error("Reserved DEFLATE block type in PNG ICC");
        }

        if (!inflate_huffman_block(reader, literal_tree, distance_tree, output, error)) {
            return Status::parse_error(error);
        }
    }

    const u32 expected_adler = read_u32_be(data + size - 4);
    const u32 actual_adler = compute_adler32(output.data(), output.size());
    if (actual_adler != expected_adler) {
        return Status::parse_error("PNG ICC Adler-32 checksum mismatch");
    }

    return output;
}

// ============================================================
// Tag table entry
// ============================================================

struct IccTag {
    u32 signature = 0;
    u32 offset = 0;
    u32 size = 0;
};

// ============================================================
// Parse common tags
// ============================================================

static std::string parse_desc_tag(const u8* data, u32 tag_offset, u32 tag_size, size_t total_size) {
    if (tag_offset + 12 > total_size) return {};
    const u8* p = data + tag_offset;
    const std::string type_sig = read_sig(p);

    if (type_sig == "desc") {
        if (tag_size < 12) return {};
        u32 len = read_u32_be(p + 8);
        if (len == 0 || tag_offset + 12 + len > total_size) return {};
        len = std::min(len, tag_size - 12);
        std::string result(reinterpret_cast<const char*>(p + 12), len);
        while (!result.empty() && result.back() == '\0') result.pop_back();
        return result;
    }

    if (type_sig == "mluc") {
        if (tag_size < 16) return {};
        const u32 record_count = read_u32_be(p + 8);
        if (record_count == 0 || tag_size < 28) return {};
        const u32 str_len = read_u32_be(p + 20);
        const u32 str_offset = read_u32_be(p + 24);
        if (str_offset + str_len > tag_size) return {};

        std::string result;
        const u32 chars = str_len / 2;
        for (u32 i = 0; i < chars; ++i) {
            const u16 ch = read_u16_be(p + str_offset + i * 2);
            if (ch > 0 && ch < 128) {
                result.push_back(static_cast<char>(ch));
            }
        }
        return result;
    }

    return {};
}

static std::string parse_text_tag(const u8* data, u32 tag_offset, u32 tag_size, size_t total_size) {
    if (tag_offset + 8 > total_size) return {};
    const u8* p = data + tag_offset;
    const std::string type_sig = read_sig(p);

    if (type_sig == "text") {
        if (tag_size <= 8) return {};
        std::string result(reinterpret_cast<const char*>(p + 8), tag_size - 8);
        while (!result.empty() && result.back() == '\0') result.pop_back();
        return result;
    }

    if (type_sig == "mluc") {
        return parse_desc_tag(data, tag_offset, tag_size, total_size);
    }

    return {};
}

static bool parse_xyz_tag(const u8* data, u32 tag_offset, u32 tag_size, size_t total_size,
                          f32& X, f32& Y, f32& Z) {
    if (tag_offset + 20 > total_size || tag_size < 20) return false;
    const u8* p = data + tag_offset;
    if (read_sig(p) != "XYZ ") return false;
    X = read_s15fixed16(p + 8);
    Y = read_s15fixed16(p + 12);
    Z = read_s15fixed16(p + 16);
    return true;
}

static bool parse_trc_tag(const u8* data, u32 tag_offset, u32 tag_size, size_t total_size,
                          f32& gamma) {
    if (tag_offset + 12 > total_size || tag_size < 12) return false;
    const u8* p = data + tag_offset;
    const std::string type_sig = read_sig(p);

    if (type_sig == "curv") {
        const u32 count = read_u32_be(p + 8);
        if (count == 0) {
            gamma = 1.0f;
            return true;
        }
        if (count == 1) {
            if (tag_size < 14) return false;
            gamma = read_u8fixed8(p + 12);
            return true;
        }
        if (tag_offset + 12 + count * 2 > total_size || count < 2) return false;

        const u32 mid_idx = count / 2;
        const u16 mid_val = read_u16_be(p + 12 + mid_idx * 2);
        const f32 normalized_out = static_cast<f32>(mid_val) / 65535.0f;
        const f32 normalized_in = static_cast<f32>(mid_idx) / static_cast<f32>(count - 1);
        if (normalized_in > 0.01f && normalized_out > 0.01f) {
            gamma = std::log(normalized_out) / std::log(normalized_in);
            gamma = algo::clamp(gamma, 0.1f, 10.0f);
        } else {
            gamma = 2.2f;
        }
        return true;
    }

    if (type_sig == "para") {
        if (tag_size < 16) return false;
        gamma = read_s15fixed16(p + 12);
        return true;
    }

    return false;
}

static void xyz_to_xy(f32 X, f32 Y, f32 Z, f32& x, f32& y) {
    const f32 sum = X + Y + Z;
    if (sum < 1e-10f) {
        x = 0.3127f;
        y = 0.3290f;
        return;
    }
    x = X / sum;
    y = Y / sum;
}

// ============================================================
// Core parser
// ============================================================

Result<IccProfile> parse_icc_bytes(const u8* data, size_t size) {
    if (!data || size < 128) {
        return Status::invalid_argument("ICC data too small (need at least 128 bytes)");
    }

    const u32 profile_size = read_u32_be(data);
    if (profile_size < 128 || profile_size > size) {
        return Status::parse_error("ICC profile size mismatch");
    }
    if (read_sig(data + 36) != "acsp") {
        return Status::parse_error("Invalid ICC signature (expected 'acsp')");
    }

    IccProfile icc;

    const std::string class_sig = read_sig(data + 12);
    if (class_sig == "scnr") icc.profile_class = IccProfile::Class::Input;
    else if (class_sig == "mntr") icc.profile_class = IccProfile::Class::Display;
    else if (class_sig == "prtr") icc.profile_class = IccProfile::Class::Output;
    else if (class_sig == "spac") icc.profile_class = IccProfile::Class::ColorSpace;
    else if (class_sig == "abst") icc.profile_class = IccProfile::Class::Abstract;
    else if (class_sig == "link") icc.profile_class = IccProfile::Class::Link;
    else if (class_sig == "nmcl") icc.profile_class = IccProfile::Class::Named;

    icc.color_space = read_sig(data + 16);
    icc.pcs = read_sig(data + 20);

    switch (read_u32_be(data + 64) & 0x3u) {
    case 0: icc.rendering_intent = IccProfile::Intent::Perceptual; break;
    case 1: icc.rendering_intent = IccProfile::Intent::RelativeColorimetric; break;
    case 2: icc.rendering_intent = IccProfile::Intent::Saturation; break;
    case 3: icc.rendering_intent = IccProfile::Intent::AbsoluteColorimetric; break;
    }

    if (size < 132) {
        return icc;
    }

    const u32 tag_count = read_u32_be(data + 128);
    if (132u + static_cast<size_t>(tag_count) * 12u > size) {
        return Status::parse_error("ICC tag table extends beyond data");
    }

    std::vector<IccTag> tags;
    tags.reserve(tag_count);
    for (u32 i = 0; i < tag_count; ++i) {
        const size_t base = 132u + static_cast<size_t>(i) * 12u;
        IccTag tag;
        tag.signature = read_u32_be(data + base);
        tag.offset = read_u32_be(data + base + 4);
        tag.size = read_u32_be(data + base + 8);
        if (tag.offset <= size && tag.size <= size - tag.offset) {
            tags.push_back(tag);
        }
    }

    const auto find_tag = [&](const char* sig_str) -> const IccTag* {
        const u32 sig = sig_to_u32(sig_str);
        for (const auto& tag : tags) {
            if (tag.signature == sig) {
                return &tag;
            }
        }
        return nullptr;
    };

    if (const auto* tag = find_tag("desc")) {
        icc.description = parse_desc_tag(data, tag->offset, tag->size, size);
    }
    if (const auto* tag = find_tag("cprt")) {
        icc.copyright = parse_text_tag(data, tag->offset, tag->size, size);
    }

    f32 rX = 0.0f, rY = 0.0f, rZ = 0.0f;
    f32 gX = 0.0f, gY = 0.0f, gZ = 0.0f;
    f32 bX = 0.0f, bY = 0.0f, bZ = 0.0f;

    bool has_primaries = false;
    if (const auto* tag = find_tag("rXYZ")) {
        has_primaries = parse_xyz_tag(data, tag->offset, tag->size, size, rX, rY, rZ);
    }
    if (const auto* tag = find_tag("gXYZ")) {
        parse_xyz_tag(data, tag->offset, tag->size, size, gX, gY, gZ);
    }
    if (const auto* tag = find_tag("bXYZ")) {
        parse_xyz_tag(data, tag->offset, tag->size, size, bX, bY, bZ);
    }

    if (has_primaries) {
        xyz_to_xy(rX, rY, rZ, icc.red_x, icc.red_y);
        xyz_to_xy(gX, gY, gZ, icc.green_x, icc.green_y);
        xyz_to_xy(bX, bY, bZ, icc.blue_x, icc.blue_y);
    }

    if (const auto* tag = find_tag("wtpt")) {
        f32 wX = 0.0f, wY = 0.0f, wZ = 0.0f;
        if (parse_xyz_tag(data, tag->offset, tag->size, size, wX, wY, wZ)) {
            xyz_to_xy(wX, wY, wZ, icc.white_x, icc.white_y);
        }
    }

    if (const auto* tag = find_tag("rTRC")) {
        if (parse_trc_tag(data, tag->offset, tag->size, size, icc.red_gamma)) {
            icc.has_trc = true;
        }
    }
    if (const auto* tag = find_tag("gTRC")) {
        parse_trc_tag(data, tag->offset, tag->size, size, icc.green_gamma);
    }
    if (const auto* tag = find_tag("bTRC")) {
        parse_trc_tag(data, tag->offset, tag->size, size, icc.blue_gamma);
    }

    return icc;
}

Result<IccProfile> parse_icc(std::string_view path) {
    auto file_result = io::read_binary_file(path);
    if (!file_result.ok()) {
        return file_result.error().with_context("Failed to read ICC file");
    }

    const auto& bytes = file_result.value();
    return parse_icc_bytes(bytes.data(), bytes.size());
}

// ============================================================
// Extract embedded ICC from image files
// ============================================================

Result<IccProfile> extract_embedded_icc(std::string_view image_path) {
    auto file_result = io::read_binary_file(image_path);
    if (!file_result.ok()) {
        return file_result.error().with_context("Failed to read image file");
    }

    const auto& bytes = file_result.value();
    const u8* data = bytes.data();
    const size_t size = bytes.size();

    if (size < 12) {
        return Status::parse_error("File too small to contain embedded ICC");
    }

    if (size >= 2 && data[0] == 0xFF && data[1] == 0xD8) {
        size_t pos = 2;
        u8 expected_chunk_count = 0;
        std::vector<std::vector<u8>> icc_chunks;

        while (pos < size) {
            while (pos < size && data[pos] == 0xFF) {
                ++pos;
            }
            if (pos >= size) {
                break;
            }

            const u8 marker = data[pos++];
            if (marker == 0xD9 || marker == 0xDA) {
                break;
            }
            if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
                continue;
            }
            if (pos + 2 > size) {
                return Status::parse_error("Truncated JPEG segment while scanning ICC profile");
            }

            const u16 seg_len = read_u16_be(data + pos);
            pos += 2;
            if (seg_len < 2 || pos + static_cast<size_t>(seg_len - 2) > size) {
                return Status::parse_error("Corrupt JPEG segment length while scanning ICC profile");
            }

            const u8* segment_data = data + pos;
            const size_t payload_size = static_cast<size_t>(seg_len - 2);
            if (marker == 0xE2 && payload_size >= 14 &&
                std::memcmp(segment_data, "ICC_PROFILE\0", 12) == 0) {
                const u8 chunk_index = segment_data[12];
                const u8 chunk_count = segment_data[13];
                if (chunk_count == 0 || chunk_index == 0 || chunk_index > chunk_count) {
                    return Status::parse_error("Invalid JPEG ICC chunk numbering");
                }

                if (expected_chunk_count == 0) {
                    expected_chunk_count = chunk_count;
                    icc_chunks.resize(chunk_count);
                } else if (expected_chunk_count != chunk_count) {
                    return Status::parse_error("Inconsistent JPEG ICC chunk count");
                }

                auto& chunk = icc_chunks[static_cast<size_t>(chunk_index - 1)];
                if (!chunk.empty()) {
                    return Status::parse_error("Duplicate JPEG ICC chunk detected");
                }
                chunk.assign(segment_data + 14, segment_data + payload_size);
            }

            pos += payload_size;
        }

        if (expected_chunk_count > 0) {
            size_t total_icc_size = 0;
            for (const auto& chunk : icc_chunks) {
                if (chunk.empty()) {
                    return Status::parse_error("JPEG ICC profile is missing one or more chunks");
                }
                total_icc_size += chunk.size();
            }

            std::vector<u8> icc_data;
            icc_data.reserve(total_icc_size);
            for (const auto& chunk : icc_chunks) {
                icc_data.insert(icc_data.end(), chunk.begin(), chunk.end());
            }
            return parse_icc_bytes(icc_data.data(), icc_data.size());
        }

        return Status::not_found("No ICC profile found in JPEG");
    }

    if (size >= 8 &&
        data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G') {
        size_t pos = 8;
        while (pos + 12 <= size) {
            const u32 chunk_len = read_u32_be(data + pos);
            if (static_cast<size_t>(chunk_len) > size - pos - 12) {
                return Status::parse_error("PNG chunk extends beyond file while scanning ICC profile");
            }

            const std::string chunk_type = read_sig(data + pos + 4);
            const u8* chunk_data = data + pos + 8;
            if (chunk_type == "iCCP") {
                const void* name_end_ptr = std::memchr(chunk_data, '\0', chunk_len);
                if (!name_end_ptr) {
                    return Status::parse_error("Malformed PNG iCCP chunk");
                }

                const auto* name_end = static_cast<const u8*>(name_end_ptr);
                size_t cursor = static_cast<size_t>(name_end - chunk_data) + 1u;
                if (cursor >= chunk_len) {
                    return Status::parse_error("Malformed PNG iCCP chunk");
                }

                const u8 compression_method = chunk_data[cursor++];
                if (compression_method != 0) {
                    return Status::unsupported("Unsupported PNG iCCP compression method");
                }
                if (cursor >= chunk_len) {
                    return Status::parse_error("Empty PNG iCCP payload");
                }

                auto icc_data = inflate_zlib_stream(chunk_data + cursor, chunk_len - cursor);
                if (!icc_data.ok()) {
                    return icc_data.error().with_context("Failed to decompress PNG ICC profile");
                }
                return parse_icc_bytes(icc_data.value().data(), icc_data.value().size());
            }

            pos += 12u + chunk_len;
            if (chunk_type == "IDAT" || chunk_type == "IEND") {
                break;
            }
        }

        return Status::not_found("No ICC profile found in PNG");
    }

    if (size >= 8 &&
        ((data[0] == 'I' && data[1] == 'I') || (data[0] == 'M' && data[1] == 'M'))) {
        const bool little_endian = (data[0] == 'I');
        const auto read_u16 = [&](size_t off) -> u16 {
            if (little_endian) {
                return static_cast<u16>(data[off]) |
                       static_cast<u16>(static_cast<u16>(data[off + 1]) << 8);
            }
            return read_u16_be(data + off);
        };
        const auto read_u32 = [&](size_t off) -> u32 {
            if (little_endian) {
                return static_cast<u32>(data[off]) |
                       (static_cast<u32>(data[off + 1]) << 8) |
                       (static_cast<u32>(data[off + 2]) << 16) |
                       (static_cast<u32>(data[off + 3]) << 24);
            }
            return read_u32_be(data + off);
        };

        const u32 ifd_offset = read_u32(4);
        if (ifd_offset + 2 > size) {
            return Status::not_found("No ICC profile found in TIFF");
        }

        const u16 entry_count = read_u16(ifd_offset);
        for (u16 i = 0; i < entry_count; ++i) {
            const size_t entry_off = ifd_offset + 2u + static_cast<size_t>(i) * 12u;
            if (entry_off + 12 > size) {
                break;
            }

            const u16 tag_id = read_u16(entry_off);
            if (tag_id != 34675) {
                continue;
            }

            const u32 count = read_u32(entry_off + 4);
            const u32 value_offset = read_u32(entry_off + 8);
            if (value_offset + count <= size) {
                return parse_icc_bytes(data + value_offset, count);
            }
        }

        return Status::not_found("No ICC profile found in TIFF");
    }

    return Status::unsupported("Unsupported image format for ICC extraction");
}

DisplayProfile icc_to_display_profile(const IccProfile& icc) {
    DisplayProfile dp;
    dp.name = icc.description.empty() ? "ICC Profile" : icc.description;
    dp.white_point_x = icc.white_x;
    dp.white_point_y = icc.white_y;

    const auto near = [](f32 a, f32 b) {
        return std::abs(a - b) < 0.01f;
    };

    if (near(icc.red_x, 0.64f) && near(icc.red_y, 0.33f) &&
        near(icc.green_x, 0.30f) && near(icc.green_y, 0.60f) &&
        near(icc.blue_x, 0.15f) && near(icc.blue_y, 0.06f)) {
        dp.color_space = ColorSpace::sRGB;
    } else if (near(icc.red_x, 0.708f) && near(icc.red_y, 0.292f) &&
               near(icc.green_x, 0.170f) && near(icc.green_y, 0.797f)) {
        dp.color_space = ColorSpace::Rec2020;
    } else if (near(icc.red_x, 0.680f) && near(icc.red_y, 0.320f) &&
               near(icc.green_x, 0.265f) && near(icc.green_y, 0.690f)) {
        dp.color_space = ColorSpace::DCI_P3;
    } else {
        dp.color_space = ColorSpace::sRGB;
    }

    if (icc.has_trc) {
        const f32 avg_gamma = (icc.red_gamma + icc.green_gamma + icc.blue_gamma) / 3.0f;
        if (std::abs(avg_gamma - 1.0f) < 0.05f) {
            dp.transfer = TransferFunction::Linear;
        } else if (std::abs(avg_gamma - 2.2f) < 0.15f) {
            dp.transfer = TransferFunction::sRGB;
        } else if (std::abs(avg_gamma - 2.6f) < 0.15f) {
            dp.transfer = TransferFunction::Gamma26;
        } else {
            dp.transfer = TransferFunction::Gamma22;
        }
    } else {
        dp.transfer = TransferFunction::sRGB;
    }

    dp.peak_luminance = 100.0f;
    dp.min_luminance = 0.05f;
    dp.is_hdr = false;
    return dp;
}

} // namespace hola::color
