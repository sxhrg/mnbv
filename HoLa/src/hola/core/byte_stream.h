// hola/core/byte_stream.h - lightweight binary stream reader/writer for media container parsing
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hola::media {

// Four-character code used in media container formats
class FourCC {
public:
    constexpr FourCC() = default;
    constexpr FourCC(u32 code) : code_(code) {}

    FourCC(const char* s) {
        code_ = static_cast<u32>(static_cast<u8>(s[0]))
              | (static_cast<u32>(static_cast<u8>(s[1])) << 8)
              | (static_cast<u32>(static_cast<u8>(s[2])) << 16)
              | (static_cast<u32>(static_cast<u8>(s[3])) << 24);
    }

    std::string to_string() const {
        char buf[5] = {
            static_cast<char>(code_ & 0xFF),
            static_cast<char>((code_ >> 8) & 0xFF),
            static_cast<char>((code_ >> 16) & 0xFF),
            static_cast<char>((code_ >> 24) & 0xFF),
            '\0'
        };
        return buf;
    }

    constexpr u32 to_u32() const { return code_; }

    constexpr bool operator==(const FourCC& other) const { return code_ == other.code_; }
    constexpr bool operator!=(const FourCC& other) const { return code_ != other.code_; }

private:
    u32 code_ = 0;
};

// Binary reader over a contiguous byte span
class ByteReader {
public:
    explicit ByteReader(std::span<const u8> data);

    Result<u8>  read_u8();
    Result<FourCC> read_fourcc();
    Result<u16> read_u16_le();
    Result<u16> read_u16_be();
    Result<u32> read_u32_le();
    Result<u32> read_u32_be();
    Result<u64> read_u64_le();
    Result<u64> read_u64_be();

    Result<i8>  read_i8();
    Result<i16> read_i16_le();
    Result<i16> read_i16_be();
    Result<i32> read_i32_le();
    Result<i32> read_i32_be();
    Result<i64> read_i64_le();
    Result<i64> read_i64_be();

    Result<f32> read_f32_le();
    Result<f32> read_f32_be();
    Result<f64> read_f64_le();
    Result<f64> read_f64_be();

    Result<std::span<const u8>> read_bytes(size_t n);
    Result<std::string> read_string(size_t n);
    Result<std::string> read_cstring();

    Status skip(size_t n);
    Status seek(size_t pos);

    size_t position() const { return pos_; }
    size_t remaining() const { return data_.size() - pos_; }
    bool is_eof() const { return pos_ >= data_.size(); }

private:
    Result<void> ensure(size_t n) const;

    std::span<const u8> data_;
    size_t pos_ = 0;
};

// Binary writer that accumulates into an internal buffer
class ByteWriter {
public:
    ByteWriter();
    explicit ByteWriter(size_t reserve);

    void write_u8(u8 v);
    void write_fourcc(FourCC v);
    void write_u16_le(u16 v);
    void write_u16_be(u16 v);
    void write_u32_le(u32 v);
    void write_u32_be(u32 v);
    void write_u64_le(u64 v);
    void write_u64_be(u64 v);

    void write_i8(i8 v);
    void write_i16_le(i16 v);
    void write_i16_be(i16 v);
    void write_i32_le(i32 v);
    void write_i32_be(i32 v);
    void write_i64_le(i64 v);
    void write_i64_be(i64 v);

    void write_f32_le(f32 v);
    void write_f32_be(f32 v);
    void write_f64_le(f64 v);
    void write_f64_be(f64 v);

    void write_bytes(std::span<const u8> data);
    void write_string(std::string_view s);
    void write_cstring(std::string_view s);
    void write_zeros(size_t n);

    std::span<const u8> data() const { return {buf_.data(), buf_.size()}; }
    size_t size() const { return buf_.size(); }
    void clear() { buf_.clear(); }

private:
    std::vector<u8> buf_;
};

} // namespace hola::media
