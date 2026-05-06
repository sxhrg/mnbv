// tests/test_byte_stream.cpp
#include "test_framework.h"

#include "hola/core/byte_stream.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::media;

// ============================================================
// FourCC tests
// ============================================================

TEST(fourcc_from_string) {
    FourCC cc("RIFF");
    ASSERT_EQ(cc.to_string(), std::string("RIFF"));
    return true;
}

TEST(fourcc_from_u32_roundtrip) {
    FourCC cc1("moov");
    FourCC cc2(cc1.to_u32());
    ASSERT_EQ(cc1, cc2);
    ASSERT_EQ(cc2.to_string(), std::string("moov"));
    return true;
}

TEST(fourcc_equality) {
    FourCC a("ftyp");
    FourCC b("ftyp");
    FourCC c("mdat");
    ASSERT_TRUE(a == b);
    ASSERT_TRUE(a != c);
    return true;
}

TEST(fourcc_byte_stream_roundtrip) {
    ByteWriter w;
    w.write_fourcc(FourCC("RIFF"));
    w.write_fourcc(FourCC("WAVE"));

    ByteReader r(w.data());
    auto a = r.read_fourcc();
    auto b = r.read_fourcc();
    ASSERT_TRUE(a.ok() && b.ok());
    ASSERT_EQ(a.value(), FourCC("RIFF"));
    ASSERT_EQ(b.value(), FourCC("WAVE"));
    ASSERT_TRUE(r.is_eof());
    return true;
}

// ============================================================
// ByteWriter + ByteReader roundtrip: unsigned integers
// ============================================================

TEST(byte_stream_u8_roundtrip) {
    ByteWriter w;
    w.write_u8(0);
    w.write_u8(127);
    w.write_u8(255);

    ByteReader r(w.data());
    auto v0 = r.read_u8();
    auto v1 = r.read_u8();
    auto v2 = r.read_u8();
    ASSERT_TRUE(v0.ok());
    ASSERT_TRUE(v1.ok());
    ASSERT_TRUE(v2.ok());
    ASSERT_EQ(v0.value(), u8(0));
    ASSERT_EQ(v1.value(), u8(127));
    ASSERT_EQ(v2.value(), u8(255));
    ASSERT_TRUE(r.is_eof());
    return true;
}

TEST(byte_stream_u16_le_roundtrip) {
    ByteWriter w;
    w.write_u16_le(0);
    w.write_u16_le(0x1234);
    w.write_u16_le(0xFFFF);

    ByteReader r(w.data());
    auto v0 = r.read_u16_le();
    auto v1 = r.read_u16_le();
    auto v2 = r.read_u16_le();
    ASSERT_TRUE(v0.ok() && v1.ok() && v2.ok());
    ASSERT_EQ(v0.value(), u16(0));
    ASSERT_EQ(v1.value(), u16(0x1234));
    ASSERT_EQ(v2.value(), u16(0xFFFF));
    return true;
}

TEST(byte_stream_u16_be_roundtrip) {
    ByteWriter w;
    w.write_u16_be(0xABCD);

    ByteReader r(w.data());
    auto v = r.read_u16_be();
    ASSERT_TRUE(v.ok());
    ASSERT_EQ(v.value(), u16(0xABCD));
    return true;
}

TEST(byte_stream_u32_le_roundtrip) {
    ByteWriter w;
    w.write_u32_le(0xDEADBEEF);

    ByteReader r(w.data());
    auto v = r.read_u32_le();
    ASSERT_TRUE(v.ok());
    ASSERT_EQ(v.value(), u32(0xDEADBEEF));
    return true;
}

TEST(byte_stream_u32_be_roundtrip) {
    ByteWriter w;
    w.write_u32_be(0x12345678);

    ByteReader r(w.data());
    auto v = r.read_u32_be();
    ASSERT_TRUE(v.ok());
    ASSERT_EQ(v.value(), u32(0x12345678));
    return true;
}

TEST(byte_stream_u64_le_roundtrip) {
    ByteWriter w;
    w.write_u64_le(0x0102030405060708ULL);

    ByteReader r(w.data());
    auto v = r.read_u64_le();
    ASSERT_TRUE(v.ok());
    ASSERT_EQ(v.value(), u64(0x0102030405060708ULL));
    return true;
}

TEST(byte_stream_u64_be_roundtrip) {
    ByteWriter w;
    w.write_u64_be(0xFEDCBA9876543210ULL);

    ByteReader r(w.data());
    auto v = r.read_u64_be();
    ASSERT_TRUE(v.ok());
    ASSERT_EQ(v.value(), u64(0xFEDCBA9876543210ULL));
    return true;
}

// ============================================================
// Signed integers
// ============================================================

TEST(byte_stream_i8_roundtrip) {
    ByteWriter w;
    w.write_i8(-128);
    w.write_i8(0);
    w.write_i8(127);

    ByteReader r(w.data());
    auto v0 = r.read_i8();
    auto v1 = r.read_i8();
    auto v2 = r.read_i8();
    ASSERT_TRUE(v0.ok() && v1.ok() && v2.ok());
    ASSERT_EQ(v0.value(), i8(-128));
    ASSERT_EQ(v1.value(), i8(0));
    ASSERT_EQ(v2.value(), i8(127));
    return true;
}

TEST(byte_stream_i16_le_be_roundtrip) {
    ByteWriter w;
    w.write_i16_le(-1000);
    w.write_i16_be(2000);

    ByteReader r(w.data());
    auto v0 = r.read_i16_le();
    auto v1 = r.read_i16_be();
    ASSERT_TRUE(v0.ok() && v1.ok());
    ASSERT_EQ(v0.value(), i16(-1000));
    ASSERT_EQ(v1.value(), i16(2000));
    return true;
}

TEST(byte_stream_i32_le_be_roundtrip) {
    ByteWriter w;
    w.write_i32_le(-100000);
    w.write_i32_be(200000);

    ByteReader r(w.data());
    auto v0 = r.read_i32_le();
    auto v1 = r.read_i32_be();
    ASSERT_TRUE(v0.ok() && v1.ok());
    ASSERT_EQ(v0.value(), i32(-100000));
    ASSERT_EQ(v1.value(), i32(200000));
    return true;
}

TEST(byte_stream_i64_le_be_roundtrip) {
    ByteWriter w;
    w.write_i64_le(-9999999999LL);
    w.write_i64_be(9999999999LL);

    ByteReader r(w.data());
    auto v0 = r.read_i64_le();
    auto v1 = r.read_i64_be();
    ASSERT_TRUE(v0.ok() && v1.ok());
    ASSERT_EQ(v0.value(), i64(-9999999999LL));
    ASSERT_EQ(v1.value(), i64(9999999999LL));
    return true;
}

// ============================================================
// Floating point
// ============================================================

TEST(byte_stream_f32_le_roundtrip) {
    ByteWriter w;
    w.write_f32_le(3.14f);
    w.write_f32_le(-0.0f);
    w.write_f32_le(1.0e10f);

    ByteReader r(w.data());
    auto v0 = r.read_f32_le();
    auto v1 = r.read_f32_le();
    auto v2 = r.read_f32_le();
    ASSERT_TRUE(v0.ok() && v1.ok() && v2.ok());
    ASSERT_NEAR(v0.value(), 3.14f, 1e-6f);
    ASSERT_NEAR(v2.value(), 1.0e10f, 1.0e4f);
    return true;
}

TEST(byte_stream_f32_be_roundtrip) {
    ByteWriter w;
    w.write_f32_be(-42.5f);

    ByteReader r(w.data());
    auto v = r.read_f32_be();
    ASSERT_TRUE(v.ok());
    ASSERT_NEAR(v.value(), -42.5f, 1e-6f);
    return true;
}

TEST(byte_stream_f64_le_roundtrip) {
    ByteWriter w;
    w.write_f64_le(2.718281828459045);

    ByteReader r(w.data());
    auto v = r.read_f64_le();
    ASSERT_TRUE(v.ok());
    ASSERT_NEAR(v.value(), 2.718281828459045, 1e-15);
    return true;
}

TEST(byte_stream_f64_be_roundtrip) {
    ByteWriter w;
    w.write_f64_be(-1.23456789e100);

    ByteReader r(w.data());
    auto v = r.read_f64_be();
    ASSERT_TRUE(v.ok());
    ASSERT_NEAR(v.value(), -1.23456789e100, 1e90);
    return true;
}

// ============================================================
// Bytes, strings, zeros
// ============================================================

TEST(byte_stream_bytes_roundtrip) {
    std::vector<u8> payload = {0x00, 0x11, 0x22, 0x33, 0xFF};
    ByteWriter w;
    w.write_bytes(std::span<const u8>(payload.data(), payload.size()));

    ByteReader r(w.data());
    auto v = r.read_bytes(5);
    ASSERT_TRUE(v.ok());
    auto sp = v.value();
    ASSERT_EQ(sp.size(), size_t(5));
    for (size_t i = 0; i < 5; ++i) {
        ASSERT_EQ(sp[i], payload[i]);
    }
    return true;
}

TEST(byte_stream_string_roundtrip) {
    ByteWriter w;
    w.write_string("Hello");

    ByteReader r(w.data());
    auto v = r.read_string(5);
    ASSERT_TRUE(v.ok());
    ASSERT_EQ(v.value(), std::string("Hello"));
    return true;
}

TEST(byte_stream_cstring) {
    std::vector<u8> data = {'H', 'i', 0, 'X'};
    ByteReader r(std::span<const u8>(data.data(), data.size()));
    auto v = r.read_cstring();
    ASSERT_TRUE(v.ok());
    ASSERT_EQ(v.value(), std::string("Hi"));
    ASSERT_EQ(r.position(), size_t(3));
    return true;
}

TEST(byte_stream_cstring_no_null) {
    std::vector<u8> data = {'A', 'B', 'C'};
    ByteReader r(std::span<const u8>(data.data(), data.size()));
    auto v = r.read_cstring();
    ASSERT_TRUE(!v.ok());
    // Position should be restored
    ASSERT_EQ(r.position(), size_t(0));
    return true;
}

TEST(byte_stream_write_cstring_roundtrip) {
    ByteWriter w;
    w.write_cstring("Hola");
    w.write_cstring("");

    ByteReader r(w.data());
    auto first = r.read_cstring();
    auto second = r.read_cstring();
    ASSERT_TRUE(first.ok() && second.ok());
    ASSERT_EQ(first.value(), std::string("Hola"));
    ASSERT_EQ(second.value(), std::string(""));
    ASSERT_TRUE(r.is_eof());
    return true;
}

TEST(byte_stream_write_zeros) {
    ByteWriter w;
    w.write_zeros(4);
    ASSERT_EQ(w.size(), size_t(4));
    auto d = w.data();
    for (size_t i = 0; i < 4; ++i) {
        ASSERT_EQ(d[i], u8(0));
    }
    return true;
}

// ============================================================
// Seek, skip, position, remaining, eof
// ============================================================

TEST(byte_stream_seek_and_position) {
    std::vector<u8> data(10, 0xAA);
    ByteReader r(std::span<const u8>(data.data(), data.size()));
    ASSERT_EQ(r.position(), size_t(0));
    ASSERT_EQ(r.remaining(), size_t(10));
    ASSERT_TRUE(!r.is_eof());

    auto s = r.seek(5);
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(r.position(), size_t(5));
    ASSERT_EQ(r.remaining(), size_t(5));

    s = r.seek(10);
    ASSERT_TRUE(s.ok());
    ASSERT_TRUE(r.is_eof());

    // Seek past end should fail
    s = r.seek(11);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(byte_stream_skip) {
    std::vector<u8> data(8, 0);
    ByteReader r(std::span<const u8>(data.data(), data.size()));
    auto s = r.skip(3);
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(r.position(), size_t(3));

    s = r.skip(5);
    ASSERT_TRUE(s.ok());
    ASSERT_TRUE(r.is_eof());

    // Skip past end should fail
    s = r.skip(1);
    ASSERT_TRUE(!s.ok());
    return true;
}

// ============================================================
// Boundary: read past EOF
// ============================================================

TEST(byte_stream_read_past_eof) {
    std::vector<u8> data = {0x01};
    ByteReader r(std::span<const u8>(data.data(), data.size()));

    auto v = r.read_u8();
    ASSERT_TRUE(v.ok());

    // Now at EOF, all reads should fail
    ASSERT_TRUE(!r.read_u8().ok());
    ASSERT_TRUE(!r.read_u16_le().ok());
    ASSERT_TRUE(!r.read_u32_be().ok());
    ASSERT_TRUE(!r.read_u64_le().ok());
    ASSERT_TRUE(!r.read_f32_le().ok());
    ASSERT_TRUE(!r.read_f64_be().ok());
    ASSERT_TRUE(!r.read_bytes(1).ok());
    ASSERT_TRUE(!r.read_string(1).ok());
    return true;
}

TEST(byte_stream_empty_reader) {
    ByteReader r(std::span<const u8>{});
    ASSERT_TRUE(r.is_eof());
    ASSERT_EQ(r.remaining(), size_t(0));
    ASSERT_TRUE(!r.read_u8().ok());
    return true;
}

// ============================================================
// ByteWriter: clear and reserve
// ============================================================

TEST(byte_writer_clear) {
    ByteWriter w;
    w.write_u32_le(42);
    ASSERT_EQ(w.size(), size_t(4));
    w.clear();
    ASSERT_EQ(w.size(), size_t(0));
    return true;
}

TEST(byte_writer_reserve) {
    ByteWriter w(1024);
    ASSERT_EQ(w.size(), size_t(0));
    w.write_u8(1);
    ASSERT_EQ(w.size(), size_t(1));
    return true;
}

// ============================================================
// Endianness verification: manual byte check
// ============================================================

TEST(byte_stream_endian_le_bytes) {
    ByteWriter w;
    w.write_u32_le(0x04030201);
    auto d = w.data();
    ASSERT_EQ(d[0], u8(0x01));
    ASSERT_EQ(d[1], u8(0x02));
    ASSERT_EQ(d[2], u8(0x03));
    ASSERT_EQ(d[3], u8(0x04));
    return true;
}

TEST(byte_stream_endian_be_bytes) {
    ByteWriter w;
    w.write_u32_be(0x04030201);
    auto d = w.data();
    ASSERT_EQ(d[0], u8(0x04));
    ASSERT_EQ(d[1], u8(0x03));
    ASSERT_EQ(d[2], u8(0x02));
    ASSERT_EQ(d[3], u8(0x01));
    return true;
}

// ============================================================
// Mixed read/write sequence
// ============================================================

TEST(byte_stream_mixed_types) {
    ByteWriter w;
    w.write_u8(0xAA);
    w.write_u32_le(12345);
    w.write_f64_be(99.99);
    w.write_string("end");

    ByteReader r(w.data());
    auto a = r.read_u8();
    auto b = r.read_u32_le();
    auto c = r.read_f64_be();
    auto d = r.read_string(3);
    ASSERT_TRUE(a.ok() && b.ok() && c.ok() && d.ok());
    ASSERT_EQ(a.value(), u8(0xAA));
    ASSERT_EQ(b.value(), u32(12345));
    ASSERT_NEAR(c.value(), 99.99, 1e-10);
    ASSERT_EQ(d.value(), std::string("end"));
    ASSERT_TRUE(r.is_eof());
    return true;
}
