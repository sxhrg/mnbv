// hola/core/media_metadata.h - media metadata container with typed key-value storage
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace hola {
class JsonWriter;
class JsonReader;
}

namespace hola::media {

// Predefined metadata key constants
inline constexpr const char* kTitle         = "title";
inline constexpr const char* kArtist        = "artist";
inline constexpr const char* kAlbum         = "album";
inline constexpr const char* kDuration      = "duration";
inline constexpr const char* kWidth         = "width";
inline constexpr const char* kHeight        = "height";
inline constexpr const char* kFrameRate     = "frame_rate";
inline constexpr const char* kSampleRate    = "sample_rate";
inline constexpr const char* kChannels      = "channels";
inline constexpr const char* kCodec         = "codec";
inline constexpr const char* kBitRate       = "bit_rate";
inline constexpr const char* kCreationDate  = "creation_date";
inline constexpr const char* kCamera        = "camera";
inline constexpr const char* kLens          = "lens";
inline constexpr const char* kISO           = "iso";
inline constexpr const char* kShutterSpeed  = "shutter_speed";
inline constexpr const char* kAperture      = "aperture";
inline constexpr const char* kWhiteBalance  = "white_balance";

using MetadataValue = std::variant<std::string, i64, f64, bool>;

class MediaMetadata {
public:
    MediaMetadata() = default;

    void set(std::string_view key, MetadataValue value);
    std::optional<MetadataValue> get(std::string_view key) const;
    bool has(std::string_view key) const;
    void remove(std::string_view key);
    std::vector<std::string> keys() const;

    // Typed convenience getters
    std::optional<std::string> get_string(std::string_view key) const;
    std::optional<i64> get_i64(std::string_view key) const;
    std::optional<f64> get_f64(std::string_view key) const;
    std::optional<bool> get_bool(std::string_view key) const;

    size_t size() const { return entries_.size(); }
    bool empty() const { return entries_.empty(); }
    void clear() { entries_.clear(); }

    void to_json(JsonWriter& w) const;
    Status from_json(JsonReader& r);

private:
    std::unordered_map<std::string, MetadataValue> entries_;
};

} // namespace hola::media
