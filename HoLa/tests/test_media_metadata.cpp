// tests/test_media_metadata.cpp
#include "test_framework.h"

#include "hola/core/media_metadata.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <string>

using namespace hola;
using namespace hola::media;

// ============================================================
// Basic set/get/has/remove
// ============================================================

TEST(media_metadata_set_get_string) {
    MediaMetadata m;
    m.set(kTitle, std::string("My Video"));
    auto v = m.get(kTitle);
    ASSERT_TRUE(v.has_value());
    auto* s = std::get_if<std::string>(&v.value());
    ASSERT_TRUE(s != nullptr);
    ASSERT_EQ(*s, std::string("My Video"));
    return true;
}

TEST(media_metadata_set_get_i64) {
    MediaMetadata m;
    m.set(kWidth, i64(1920));
    auto v = m.get_i64(kWidth);
    ASSERT_TRUE(v.has_value());
    ASSERT_EQ(v.value(), i64(1920));
    return true;
}

TEST(media_metadata_set_get_f64) {
    MediaMetadata m;
    m.set(kFrameRate, f64(23.976));
    auto v = m.get_f64(kFrameRate);
    ASSERT_TRUE(v.has_value());
    ASSERT_NEAR(v.value(), 23.976, 1e-6);
    return true;
}

TEST(media_metadata_set_get_bool) {
    MediaMetadata m;
    m.set("interlaced", true);
    auto v = m.get_bool("interlaced");
    ASSERT_TRUE(v.has_value());
    ASSERT_EQ(v.value(), true);
    return true;
}

TEST(media_metadata_has) {
    MediaMetadata m;
    ASSERT_TRUE(!m.has(kTitle));
    m.set(kTitle, std::string("Test"));
    ASSERT_TRUE(m.has(kTitle));
    return true;
}

TEST(media_metadata_remove) {
    MediaMetadata m;
    m.set(kTitle, std::string("Test"));
    ASSERT_TRUE(m.has(kTitle));
    m.remove(kTitle);
    ASSERT_TRUE(!m.has(kTitle));
    ASSERT_EQ(m.size(), size_t(0));
    return true;
}

TEST(media_metadata_remove_nonexistent) {
    MediaMetadata m;
    m.remove("nonexistent"); // should not crash
    ASSERT_EQ(m.size(), size_t(0));
    return true;
}

TEST(media_metadata_overwrite) {
    MediaMetadata m;
    m.set(kWidth, i64(1920));
    m.set(kWidth, i64(3840));
    auto v = m.get_i64(kWidth);
    ASSERT_TRUE(v.has_value());
    ASSERT_EQ(v.value(), i64(3840));
    ASSERT_EQ(m.size(), size_t(1));
    return true;
}

// ============================================================
// keys()
// ============================================================

TEST(media_metadata_keys_sorted) {
    MediaMetadata m;
    m.set("zebra", std::string("z"));
    m.set("alpha", std::string("a"));
    m.set("middle", std::string("m"));
    auto k = m.keys();
    ASSERT_EQ(k.size(), size_t(3));
    ASSERT_EQ(k[0], std::string("alpha"));
    ASSERT_EQ(k[1], std::string("middle"));
    ASSERT_EQ(k[2], std::string("zebra"));
    return true;
}

TEST(media_metadata_empty) {
    MediaMetadata m;
    ASSERT_TRUE(m.empty());
    ASSERT_EQ(m.size(), size_t(0));
    ASSERT_TRUE(m.keys().empty());
    return true;
}

TEST(media_metadata_clear) {
    MediaMetadata m;
    m.set(kTitle, std::string("T"));
    m.set(kWidth, i64(100));
    m.clear();
    ASSERT_TRUE(m.empty());
    ASSERT_TRUE(!m.has(kTitle));
    return true;
}

// ============================================================
// Typed getter returns nullopt on type mismatch
// ============================================================

TEST(media_metadata_type_mismatch) {
    MediaMetadata m;
    m.set(kTitle, std::string("text"));
    // Asking for i64 on a string key should return nullopt
    ASSERT_TRUE(!m.get_i64(kTitle).has_value());
    ASSERT_TRUE(!m.get_f64(kTitle).has_value());
    ASSERT_TRUE(!m.get_bool(kTitle).has_value());
    // Asking for string on nonexistent key
    ASSERT_TRUE(!m.get_string("nope").has_value());
    return true;
}

// ============================================================
// Predefined key constants
// ============================================================

TEST(media_metadata_predefined_keys) {
    MediaMetadata m;
    m.set(kTitle, std::string("Sunset"));
    m.set(kArtist, std::string("Photographer"));
    m.set(kAlbum, std::string("Nature"));
    m.set(kDuration, f64(120.5));
    m.set(kWidth, i64(3840));
    m.set(kHeight, i64(2160));
    m.set(kFrameRate, f64(29.97));
    m.set(kSampleRate, i64(48000));
    m.set(kChannels, i64(2));
    m.set(kCodec, std::string("H.265"));
    m.set(kBitRate, i64(50000000));
    m.set(kCreationDate, std::string("2026-03-22"));
    m.set(kCamera, std::string("ARRI ALEXA 35"));
    m.set(kLens, std::string("Cooke S7/i 50mm"));
    m.set(kISO, i64(800));
    m.set(kShutterSpeed, std::string("1/48"));
    m.set(kAperture, f64(2.8));
    m.set(kWhiteBalance, i64(5600));

    ASSERT_EQ(m.size(), size_t(18));
    ASSERT_EQ(m.get_string(kCamera).value(), std::string("ARRI ALEXA 35"));
    ASSERT_EQ(m.get_i64(kISO).value(), i64(800));
    ASSERT_NEAR(m.get_f64(kAperture).value(), 2.8, 1e-10);
    return true;
}

// ============================================================
// JSON roundtrip
// ============================================================

TEST(media_metadata_json_roundtrip) {
    MediaMetadata m1;
    m1.set(kTitle, std::string("Test Project"));
    m1.set(kWidth, i64(1920));
    m1.set(kHeight, i64(1080));
    m1.set(kFrameRate, f64(24.0));
    m1.set("hdr", true);

    // Serialize
    JsonWriter w;
    m1.to_json(w);
    std::string json = w.to_string();

    // Deserialize
    JsonReader r(json);
    MediaMetadata m2;
    auto status = m2.from_json(r);
    ASSERT_TRUE(status.ok());

    // Verify
    ASSERT_EQ(m2.size(), m1.size());
    ASSERT_EQ(m2.get_string(kTitle).value(), std::string("Test Project"));
    ASSERT_EQ(m2.get_i64(kWidth).value(), i64(1920));
    ASSERT_EQ(m2.get_i64(kHeight).value(), i64(1080));
    // 24.0 stored as i64 since it has no fractional part
    ASSERT_TRUE(m2.get_i64(kFrameRate).has_value() || m2.get_f64(kFrameRate).has_value());
    ASSERT_EQ(m2.get_bool("hdr").value(), true);
    return true;
}

TEST(media_metadata_json_roundtrip_empty) {
    MediaMetadata m1;
    JsonWriter w;
    m1.to_json(w);
    std::string json = w.to_string();
    ASSERT_EQ(json, std::string("{}"));

    JsonReader r(json);
    MediaMetadata m2;
    auto status = m2.from_json(r);
    ASSERT_TRUE(status.ok());
    ASSERT_TRUE(m2.empty());
    return true;
}

TEST(media_metadata_json_roundtrip_strings_only) {
    MediaMetadata m1;
    m1.set("a", std::string("hello"));
    m1.set("b", std::string("world"));

    JsonWriter w;
    m1.to_json(w);

    JsonReader r(w.to_string());
    MediaMetadata m2;
    ASSERT_TRUE(m2.from_json(r).ok());
    ASSERT_EQ(m2.get_string("a").value(), std::string("hello"));
    ASSERT_EQ(m2.get_string("b").value(), std::string("world"));
    return true;
}
