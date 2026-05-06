// hola/core/byte_stream.cpp - binary stream reader/writer implementation
#include "hola/core/byte_stream.h"

#include <cstring>

namespace hola::media {

// ============================================================
// ByteReader
// ============================================================

ByteReader::ByteReader(std::span<const u8> data) : data_(data) {}

Result<void> ByteReader::ensure(size_t n) const {
    if (pos_ + n > data_.size()) {
        return Status::data_loss("unexpected end of stream");
    }
    return {};
}

Result<u8> ByteReader::read_u8() {
    HOLA_TRY(ensure(1));
    return data_[pos_++];
}

Result<FourCC> ByteReader::read_fourcc() {
    auto code = read_u32_le();
    if (!code.ok()) {
        return code.error();
    }
    return FourCC(code.value());
}

Result<u16> ByteReader::read_u16_le() {
    HOLA_TRY(ensure(2));
    u16 v = static_cast<u16>(data_[pos_])
          | (static_cast<u16>(data_[pos_ + 1]) << 8);
    pos_ += 2;
    return v;
}

Result<u16> ByteReader::read_u16_be() {
    HOLA_TRY(ensure(2));
    u16 v = (static_cast<u16>(data_[pos_]) << 8)
          | static_cast<u16>(data_[pos_ + 1]);
    pos_ += 2;
    return v;
}

Result<u32> ByteReader::read_u32_le() {
    HOLA_TRY(ensure(4));
    u32 v = static_cast<u32>(data_[pos_])
          | (static_cast<u32>(data_[pos_ + 1]) << 8)
          | (static_cast<u32>(data_[pos_ + 2]) << 16)
          | (static_cast<u32>(data_[pos_ + 3]) << 24);
    pos_ += 4;
    return v;
}

Result<u32> ByteReader::read_u32_be() {
    HOLA_TRY(ensure(4));
    u32 v = (static_cast<u32>(data_[pos_]) << 24)
          | (static_cast<u32>(data_[pos_ + 1]) << 16)
          | (static_cast<u32>(data_[pos_ + 2]) << 8)
          | static_cast<u32>(data_[pos_ + 3]);
    pos_ += 4;
    return v;
}

Result<u64> ByteReader::read_u64_le() {
    HOLA_TRY(ensure(8));
    u64 v = static_cast<u64>(data_[pos_])
          | (static_cast<u64>(data_[pos_ + 1]) << 8)
          | (static_cast<u64>(data_[pos_ + 2]) << 16)
          | (static_cast<u64>(data_[pos_ + 3]) << 24)
          | (static_cast<u64>(data_[pos_ + 4]) << 32)
          | (static_cast<u64>(data_[pos_ + 5]) << 40)
          | (static_cast<u64>(data_[pos_ + 6]) << 48)
          | (static_cast<u64>(data_[pos_ + 7]) << 56);
    pos_ += 8;
    return v;
}

Result<u64> ByteReader::read_u64_be() {
    HOLA_TRY(ensure(8));
    u64 v = (static_cast<u64>(data_[pos_]) << 56)
          | (static_cast<u64>(data_[pos_ + 1]) << 48)
          | (static_cast<u64>(data_[pos_ + 2]) << 40)
          | (static_cast<u64>(data_[pos_ + 3]) << 32)
          | (static_cast<u64>(data_[pos_ + 4]) << 24)
          | (static_cast<u64>(data_[pos_ + 5]) << 16)
          | (static_cast<u64>(data_[pos_ + 6]) << 8)
          | static_cast<u64>(data_[pos_ + 7]);
    pos_ += 8;
    return v;
}

Result<i8> ByteReader::read_i8() {
    auto r = read_u8();
    if (!r.ok()) return r.error();
    return static_cast<i8>(r.value());
}

Result<i16> ByteReader::read_i16_le() {
    auto r = read_u16_le();
    if (!r.ok()) return r.error();
    return static_cast<i16>(r.value());
}

Result<i16> ByteReader::read_i16_be() {
    auto r = read_u16_be();
    if (!r.ok()) return r.error();
    return static_cast<i16>(r.value());
}

Result<i32> ByteReader::read_i32_le() {
    auto r = read_u32_le();
    if (!r.ok()) return r.error();
    return static_cast<i32>(r.value());
}

Result<i32> ByteReader::read_i32_be() {
    auto r = read_u32_be();
    if (!r.ok()) return r.error();
    return static_cast<i32>(r.value());
}

Result<i64> ByteReader::read_i64_le() {
    auto r = read_u64_le();
    if (!r.ok()) return r.error();
    return static_cast<i64>(r.value());
}

Result<i64> ByteReader::read_i64_be() {
    auto r = read_u64_be();
    if (!r.ok()) return r.error();
    return static_cast<i64>(r.value());
}

Result<f32> ByteReader::read_f32_le() {
    auto r = read_u32_le();
    if (!r.ok()) return r.error();
    f32 v;
    u32 bits = r.value();
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

Result<f32> ByteReader::read_f32_be() {
    auto r = read_u32_be();
    if (!r.ok()) return r.error();
    f32 v;
    u32 bits = r.value();
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

Result<f64> ByteReader::read_f64_le() {
    auto r = read_u64_le();
    if (!r.ok()) return r.error();
    f64 v;
    u64 bits = r.value();
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

Result<f64> ByteReader::read_f64_be() {
    auto r = read_u64_be();
    if (!r.ok()) return r.error();
    f64 v;
    u64 bits = r.value();
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

Result<std::span<const u8>> ByteReader::read_bytes(size_t n) {
    HOLA_TRY(ensure(n));
    auto sp = data_.subspan(pos_, n);
    pos_ += n;
    return sp;
}

Result<std::string> ByteReader::read_string(size_t n) {
    HOLA_TRY(ensure(n));
    std::string s(reinterpret_cast<const char*>(data_.data() + pos_), n);
    pos_ += n;
    return s;
}

Result<std::string> ByteReader::read_cstring() {
    size_t start = pos_;
    while (pos_ < data_.size()) {
        if (data_[pos_] == 0) {
            std::string s(reinterpret_cast<const char*>(data_.data() + start), pos_ - start);
            ++pos_; // skip null terminator
            return s;
        }
        ++pos_;
    }
    pos_ = start; // restore on failure
    return Status::data_loss("no null terminator found in stream");
}

Status ByteReader::skip(size_t n) {
    HOLA_TRY(ensure(n));
    pos_ += n;
    return {};
}

Status ByteReader::seek(size_t pos) {
    if (pos > data_.size()) {
        return Status::invalid_argument("seek position out of range");
    }
    pos_ = pos;
    return {};
}

// ============================================================
// ByteWriter
// ============================================================

ByteWriter::ByteWriter() = default;

ByteWriter::ByteWriter(size_t reserve) {
    buf_.reserve(reserve);
}

void ByteWriter::write_u8(u8 v) {
    buf_.push_back(v);
}

void ByteWriter::write_fourcc(FourCC v) {
    write_u32_le(v.to_u32());
}

void ByteWriter::write_u16_le(u16 v) {
    buf_.push_back(static_cast<u8>(v));
    buf_.push_back(static_cast<u8>(v >> 8));
}

void ByteWriter::write_u16_be(u16 v) {
    buf_.push_back(static_cast<u8>(v >> 8));
    buf_.push_back(static_cast<u8>(v));
}

void ByteWriter::write_u32_le(u32 v) {
    buf_.push_back(static_cast<u8>(v));
    buf_.push_back(static_cast<u8>(v >> 8));
    buf_.push_back(static_cast<u8>(v >> 16));
    buf_.push_back(static_cast<u8>(v >> 24));
}

void ByteWriter::write_u32_be(u32 v) {
    buf_.push_back(static_cast<u8>(v >> 24));
    buf_.push_back(static_cast<u8>(v >> 16));
    buf_.push_back(static_cast<u8>(v >> 8));
    buf_.push_back(static_cast<u8>(v));
}

void ByteWriter::write_u64_le(u64 v) {
    for (int i = 0; i < 8; ++i) {
        buf_.push_back(static_cast<u8>(v >> (i * 8)));
    }
}

void ByteWriter::write_u64_be(u64 v) {
    for (int i = 7; i >= 0; --i) {
        buf_.push_back(static_cast<u8>(v >> (i * 8)));
    }
}

void ByteWriter::write_i8(i8 v) {
    write_u8(static_cast<u8>(v));
}

void ByteWriter::write_i16_le(i16 v) {
    write_u16_le(static_cast<u16>(v));
}

void ByteWriter::write_i16_be(i16 v) {
    write_u16_be(static_cast<u16>(v));
}

void ByteWriter::write_i32_le(i32 v) {
    write_u32_le(static_cast<u32>(v));
}

void ByteWriter::write_i32_be(i32 v) {
    write_u32_be(static_cast<u32>(v));
}

void ByteWriter::write_i64_le(i64 v) {
    write_u64_le(static_cast<u64>(v));
}

void ByteWriter::write_i64_be(i64 v) {
    write_u64_be(static_cast<u64>(v));
}

void ByteWriter::write_f32_le(f32 v) {
    u32 bits;
    std::memcpy(&bits, &v, sizeof(bits));
    write_u32_le(bits);
}

void ByteWriter::write_f32_be(f32 v) {
    u32 bits;
    std::memcpy(&bits, &v, sizeof(bits));
    write_u32_be(bits);
}

void ByteWriter::write_f64_le(f64 v) {
    u64 bits;
    std::memcpy(&bits, &v, sizeof(bits));
    write_u64_le(bits);
}

void ByteWriter::write_f64_be(f64 v) {
    u64 bits;
    std::memcpy(&bits, &v, sizeof(bits));
    write_u64_be(bits);
}

void ByteWriter::write_bytes(std::span<const u8> data) {
    buf_.insert(buf_.end(), data.begin(), data.end());
}

void ByteWriter::write_string(std::string_view s) {
    buf_.insert(buf_.end(), reinterpret_cast<const u8*>(s.data()),
                reinterpret_cast<const u8*>(s.data() + s.size()));
}

void ByteWriter::write_cstring(std::string_view s) {
    write_string(s);
    write_u8(0);
}

void ByteWriter::write_zeros(size_t n) {
    buf_.resize(buf_.size() + n, 0);
}

} // namespace hola::media
