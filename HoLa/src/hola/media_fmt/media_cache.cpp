#include "hola/media_fmt/media_cache.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <string_view>
#include <utility>

namespace hola::media_fmt {

namespace {

using Token = JsonReader::Token;
namespace fs = std::filesystem;

constexpr std::string_view kDomain = "media_fmt.media_cache";
constexpr std::string_view kSchema = "hola.media_fmt.media_info_cache";
constexpr i64 kCacheVersion = 1;
constexpr i64 kSecondsPerDay = 24 * 60 * 60;

i64 now_utc_seconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

std::string token_to_string(const JsonReader& reader, Token token) {
    switch (token) {
        case Token::String:
        case Token::Key:
            return std::string(reader.string_value());
        case Token::Number:
            return std::to_string(reader.number_value());
        case Token::Bool:
            return reader.bool_value() ? "true" : "false";
        case Token::Null:
            return {};
        default:
            return {};
    }
}

Result<void> skip_value(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value();
    }
    if (token == Token::Error) {
        return Status::parse_error(reader.error_message(), std::string(kDomain));
    }
    return {};
}

Result<std::string> require_string(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::String && token != Token::Key) {
        return Status::parse_error("expected string for " + std::string(field),
                                   std::string(kDomain));
    }
    return std::string(reader.string_value());
}

Result<i64> require_i64(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::Number) {
        return Status::parse_error("expected number for " + std::string(field),
                                   std::string(kDomain));
    }
    return reader.integer_value();
}

void write_stream(JsonWriter& writer, const StreamInfo& stream) {
    writer.begin_object();
    writer.write("index", static_cast<i64>(stream.index));
    writer.write("type", static_cast<i64>(stream.type));
    writer.write("codec_name", std::string_view(stream.codec_name));
    writer.write("width", static_cast<i64>(stream.width));
    writer.write("height", static_cast<i64>(stream.height));
    writer.write("frame_rate", stream.frame_rate);
    writer.write("frame_count", stream.frame_count);
    writer.write("pixel_format", std::string_view(stream.pixel_format));
    writer.write("bit_depth", static_cast<i64>(stream.bit_depth));
    writer.write("sample_rate", static_cast<i64>(stream.sample_rate));
    writer.write("channels", static_cast<i64>(stream.channels));
    writer.write("bits_per_sample", static_cast<i64>(stream.bits_per_sample));
    writer.write("duration_seconds", stream.duration_seconds);
    writer.write("bitrate", stream.bitrate);
    writer.end_object();
}

void write_metadata(JsonWriter& writer, const MediaMetadata& metadata) {
    writer.begin_object();
    writer.write("container", static_cast<i64>(metadata.container));
    writer.write("file_path", std::string_view(metadata.file_path));
    writer.write("file_size", metadata.file_size);
    writer.write("duration_seconds", metadata.duration_seconds);
    writer.write("bitrate", metadata.bitrate);

    writer.key("streams");
    writer.begin_array();
    for (const auto& stream : metadata.streams) {
        write_stream(writer, stream);
    }
    writer.end_array();

    writer.key("tags");
    writer.begin_object();
    for (const auto& [key, value] : metadata.tags) {
        writer.write(key, std::string_view(value));
    }
    writer.end_object();
    writer.end_object();
}

Result<void> parse_stream_object(JsonReader& reader, StreamInfo& stream) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ObjectEnd) {
            return {};
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("expected stream field name", std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const Token value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }

        if (key == "index" && value_token == Token::Number) {
            stream.index = static_cast<i32>(reader.integer_value());
        } else if (key == "type" && value_token == Token::Number) {
            stream.type = static_cast<StreamInfo::Type>(static_cast<i32>(reader.integer_value()));
        } else if (key == "codec_name" && (value_token == Token::String || value_token == Token::Key)) {
            stream.codec_name = std::string(reader.string_value());
        } else if (key == "width" && value_token == Token::Number) {
            stream.width = static_cast<i32>(reader.integer_value());
        } else if (key == "height" && value_token == Token::Number) {
            stream.height = static_cast<i32>(reader.integer_value());
        } else if (key == "frame_rate" && value_token == Token::Number) {
            stream.frame_rate = reader.number_value();
        } else if (key == "frame_count" && value_token == Token::Number) {
            stream.frame_count = reader.integer_value();
        } else if (key == "pixel_format" && (value_token == Token::String || value_token == Token::Key)) {
            stream.pixel_format = std::string(reader.string_value());
        } else if (key == "bit_depth" && value_token == Token::Number) {
            stream.bit_depth = static_cast<i32>(reader.integer_value());
        } else if (key == "sample_rate" && value_token == Token::Number) {
            stream.sample_rate = static_cast<i32>(reader.integer_value());
        } else if (key == "channels" && value_token == Token::Number) {
            stream.channels = static_cast<i32>(reader.integer_value());
        } else if (key == "bits_per_sample" && value_token == Token::Number) {
            stream.bits_per_sample = static_cast<i32>(reader.integer_value());
        } else if (key == "duration_seconds" && value_token == Token::Number) {
            stream.duration_seconds = reader.number_value();
        } else if (key == "bitrate" && value_token == Token::Number) {
            stream.bitrate = reader.integer_value();
        } else {
            HOLA_TRY(skip_value(reader, value_token));
        }
    }
}

Result<void> parse_tags_object(JsonReader& reader, std::map<std::string, std::string>& tags) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ObjectEnd) {
            return {};
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("expected tag key", std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const Token value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        tags[key] = token_to_string(reader, value_token);
    }
}

Result<void> parse_streams_array(JsonReader& reader, std::vector<StreamInfo>& streams) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ArrayEnd) {
            return {};
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        if (token != Token::ObjectBegin) {
            return Status::parse_error("expected stream object", std::string(kDomain));
        }

        StreamInfo stream;
        HOLA_TRY(parse_stream_object(reader, stream));
        streams.push_back(std::move(stream));
    }
}

Result<void> parse_metadata_object(JsonReader& reader, MediaMetadata& metadata) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ObjectEnd) {
            return {};
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("expected metadata field name", std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const Token value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }

        if (key == "container" && value_token == Token::Number) {
            metadata.container = static_cast<ContainerFormat>(static_cast<i32>(reader.integer_value()));
        } else if (key == "file_path" && (value_token == Token::String || value_token == Token::Key)) {
            metadata.file_path = std::string(reader.string_value());
        } else if (key == "file_size" && value_token == Token::Number) {
            metadata.file_size = reader.integer_value();
        } else if (key == "duration_seconds" && value_token == Token::Number) {
            metadata.duration_seconds = reader.number_value();
        } else if (key == "bitrate" && value_token == Token::Number) {
            metadata.bitrate = reader.integer_value();
        } else if (key == "streams" && value_token == Token::ArrayBegin) {
            metadata.streams.clear();
            HOLA_TRY(parse_streams_array(reader, metadata.streams));
        } else if (key == "tags" && value_token == Token::ObjectBegin) {
            metadata.tags.clear();
            HOLA_TRY(parse_tags_object(reader, metadata.tags));
        } else {
            HOLA_TRY(skip_value(reader, value_token));
        }
    }
}

} // namespace

std::string MediaInfoCache::make_key(std::string_view path_value) {
    if (path_value.empty()) {
        return {};
    }

    fs::path fs_path{std::string(path_value)};
    std::error_code ec;
    if (fs::exists(fs_path, ec) && !ec) {
        fs_path = fs::weakly_canonical(fs_path, ec);
    }
    if (ec) {
        fs_path = fs::path(std::string(path_value)).lexically_normal();
    }
    return path::normalize(fs_path.generic_string());
}

bool MediaInfoCache::is_expired_unlocked(const Entry& entry, i64 now) const {
    if (expire_days_ < 0) {
        return false;
    }
    if (expire_days_ == 0) {
        return true;
    }
    if (entry.cached_at_utc_seconds <= 0) {
        return false;
    }
    const i64 max_age = static_cast<i64>(expire_days_) * kSecondsPerDay;
    return now - entry.cached_at_utc_seconds >= max_age;
}

Result<MediaMetadata> MediaInfoCache::cache_probe(const std::string& path_value) {
    if (path_value.empty()) {
        return Status::invalid_argument("media path is empty", std::string(kDomain));
    }

    const std::string key = make_key(path_value);
    const i64 now = now_utc_seconds();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto found = entries_.find(key);
        if (found != entries_.end()) {
            if (!is_expired_unlocked(found->second, now) && found->second.metadata) {
                ++hit_count_;
                return *found->second.metadata;
            }
            entries_.erase(found);
        }
        ++miss_count_;
    }

    auto metadata_result = probe(path_value);
    if (!metadata_result.ok()) {
        return metadata_result.error();
    }

    auto stored = std::make_shared<MediaMetadata>(metadata_result.value());
    {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_[key] = Entry{std::move(stored), now};
        return *entries_[key].metadata;
    }
}

const MediaMetadata* MediaInfoCache::get_cached(const std::string& path_value) {
    if (path_value.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        ++miss_count_;
        return nullptr;
    }

    const std::string key = make_key(path_value);
    const i64 now = now_utc_seconds();

    std::lock_guard<std::mutex> lock(mutex_);
    auto found = entries_.find(key);
    if (found == entries_.end()) {
        ++miss_count_;
        return nullptr;
    }
    if (is_expired_unlocked(found->second, now) || !found->second.metadata) {
        entries_.erase(found);
        ++miss_count_;
        return nullptr;
    }

    ++hit_count_;
    return found->second.metadata.get();
}

void MediaInfoCache::invalidate(const std::string& path_value) {
    const std::string key = make_key(path_value);
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.erase(key);
}

void MediaInfoCache::invalidate_all() {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
}

Result<void> MediaInfoCache::save_cache(const std::string& path_value) const {
    if (path_value.empty()) {
        return Status::invalid_argument("cache path is empty", std::string(kDomain));
    }

    std::vector<std::pair<std::string, Entry>> snapshot;
    i32 expire_days = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot.reserve(entries_.size());
        for (const auto& [key, entry] : entries_) {
            snapshot.emplace_back(key, entry);
        }
        expire_days = expire_days_;
    }

    std::sort(snapshot.begin(), snapshot.end(), [](const auto& lhs, const auto& rhs) {
        const std::string& lhs_path = lhs.second.metadata ? lhs.second.metadata->file_path : lhs.first;
        const std::string& rhs_path = rhs.second.metadata ? rhs.second.metadata->file_path : rhs.first;
        return lhs_path < rhs_path;
    });

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema", kSchema);
    writer.write("version", kCacheVersion);
    writer.write("expire_days", static_cast<i64>(expire_days));
    writer.key("entries");
    writer.begin_array();
    for (const auto& [key, entry] : snapshot) {
        if (!entry.metadata) {
            continue;
        }
        writer.begin_object();
        writer.write("key", std::string_view(key));
        writer.write("cached_at_utc_seconds", entry.cached_at_utc_seconds);
        writer.key("metadata");
        write_metadata(writer, *entry.metadata);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();

    const fs::path output_path{path_value};
    if (!output_path.parent_path().empty()) {
        std::error_code ec;
        fs::create_directories(output_path.parent_path(), ec);
        if (ec) {
            return Status::io_error("failed to create cache parent directory: "
                                        + output_path.parent_path().generic_string(),
                                    std::string(kDomain));
        }
    }

    return io::write_text_file(path_value, writer.to_string());
}

Result<i32> MediaInfoCache::load_cache(const std::string& path_value) {
    if (path_value.empty()) {
        return Status::invalid_argument("cache path is empty", std::string(kDomain));
    }

    auto text_result = io::read_text_file(path_value);
    if (!text_result.ok()) {
        return text_result.error();
    }

    JsonReader reader(text_result.value());
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("cache file root must be an object", std::string(kDomain));
    }

    std::unordered_map<std::string, Entry> loaded_entries;
    i32 loaded_count = 0;
    i32 parsed_expire_days = expire_days_;

    while (true) {
        const Token token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("expected cache file key", std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const Token value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }

        if (key == "expire_days" && value_token == Token::Number) {
            parsed_expire_days = static_cast<i32>(reader.integer_value());
        } else if (key == "entries" && value_token == Token::ArrayBegin) {
            while (true) {
                const Token entry_token = reader.next();
                if (entry_token == Token::ArrayEnd) {
                    break;
                }
                if (entry_token == Token::Error) {
                    return Status::parse_error(reader.error_message(), std::string(kDomain));
                }
                if (entry_token != Token::ObjectBegin) {
                    return Status::parse_error("expected cache entry object", std::string(kDomain));
                }

                std::string stored_key;
                i64 cached_at = 0;
                MediaMetadata metadata;

                while (true) {
                    const Token field_token = reader.next();
                    if (field_token == Token::ObjectEnd) {
                        break;
                    }
                    if (field_token == Token::Error) {
                        return Status::parse_error(reader.error_message(), std::string(kDomain));
                    }
                    if (field_token != Token::Key) {
                        return Status::parse_error("expected cache entry field", std::string(kDomain));
                    }

                    const std::string field(reader.string_value());
                    const Token field_value_token = reader.next();
                    if (field_value_token == Token::Error) {
                        return Status::parse_error(reader.error_message(), std::string(kDomain));
                    }

                    if (field == "key") {
                        auto text = require_string(reader, field_value_token, field);
                        if (!text.ok()) {
                            return text.error();
                        }
                        stored_key = std::move(text.value());
                    } else if (field == "cached_at_utc_seconds") {
                        auto value = require_i64(reader, field_value_token, field);
                        if (!value.ok()) {
                            return value.error();
                        }
                        cached_at = value.value();
                    } else if (field == "metadata" && field_value_token == Token::ObjectBegin) {
                        HOLA_TRY(parse_metadata_object(reader, metadata));
                    } else {
                        HOLA_TRY(skip_value(reader, field_value_token));
                    }
                }

                const std::string metadata_key = make_key(metadata.file_path);
                std::string final_key = !stored_key.empty() ? stored_key : metadata_key;
                if (final_key.empty()) {
                    continue;
                }

                loaded_entries[final_key] =
                    Entry{std::make_shared<MediaMetadata>(std::move(metadata)), cached_at};
                ++loaded_count;
            }
        } else {
            HOLA_TRY(skip_value(reader, value_token));
        }
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_ = std::move(loaded_entries);
        expire_days_ = parsed_expire_days;
    }

    return loaded_count;
}

void MediaInfoCache::set_expire_days(i32 days) {
    std::lock_guard<std::mutex> lock(mutex_);
    expire_days_ = days;
}

i32 MediaInfoCache::expire_old_entries() {
    const i64 now = now_utc_seconds();

    std::lock_guard<std::mutex> lock(mutex_);
    i32 removed = 0;
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (is_expired_unlocked(it->second, now)) {
            it = entries_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

void MediaInfoCache::clear_stats() {
    std::lock_guard<std::mutex> lock(mutex_);
    hit_count_ = 0;
    miss_count_ = 0;
}

i32 MediaInfoCache::hit_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return hit_count_;
}

i32 MediaInfoCache::miss_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return miss_count_;
}

i32 MediaInfoCache::entry_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(entries_.size());
}

} // namespace hola::media_fmt
