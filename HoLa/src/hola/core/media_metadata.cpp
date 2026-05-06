// hola/core/media_metadata.cpp - media metadata container implementation
#include "hola/core/media_metadata.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <algorithm>

namespace hola::media {

void MediaMetadata::set(std::string_view key, MetadataValue value) {
    entries_.insert_or_assign(std::string(key), std::move(value));
}

std::optional<MetadataValue> MediaMetadata::get(std::string_view key) const {
    auto it = entries_.find(std::string(key));
    if (it == entries_.end()) return std::nullopt;
    return it->second;
}

bool MediaMetadata::has(std::string_view key) const {
    return entries_.count(std::string(key)) > 0;
}

void MediaMetadata::remove(std::string_view key) {
    entries_.erase(std::string(key));
}

std::vector<std::string> MediaMetadata::keys() const {
    std::vector<std::string> result;
    result.reserve(entries_.size());
    for (const auto& [k, v] : entries_) {
        result.push_back(k);
    }
    std::sort(result.begin(), result.end());
    return result;
}

std::optional<std::string> MediaMetadata::get_string(std::string_view key) const {
    auto it = entries_.find(std::string(key));
    if (it == entries_.end()) return std::nullopt;
    if (auto* p = std::get_if<std::string>(&it->second)) return *p;
    return std::nullopt;
}

std::optional<i64> MediaMetadata::get_i64(std::string_view key) const {
    auto it = entries_.find(std::string(key));
    if (it == entries_.end()) return std::nullopt;
    if (auto* p = std::get_if<i64>(&it->second)) return *p;
    return std::nullopt;
}

std::optional<f64> MediaMetadata::get_f64(std::string_view key) const {
    auto it = entries_.find(std::string(key));
    if (it == entries_.end()) return std::nullopt;
    if (auto* p = std::get_if<f64>(&it->second)) return *p;
    return std::nullopt;
}

std::optional<bool> MediaMetadata::get_bool(std::string_view key) const {
    auto it = entries_.find(std::string(key));
    if (it == entries_.end()) return std::nullopt;
    if (auto* p = std::get_if<bool>(&it->second)) return *p;
    return std::nullopt;
}

void MediaMetadata::to_json(JsonWriter& w) const {
    w.begin_object();
    // Write sorted for deterministic output
    auto sorted_keys = keys();
    for (const auto& k : sorted_keys) {
        const auto& val = entries_.at(k);
        w.key(k);
        std::visit([&w](const auto& v) {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, std::string>) {
                w.value_string(v);
            } else if constexpr (std::is_same_v<T, i64>) {
                w.value_i64(v);
            } else if constexpr (std::is_same_v<T, f64>) {
                w.value_f64(v);
            } else if constexpr (std::is_same_v<T, bool>) {
                w.value_bool(v);
            }
        }, val);
    }
    w.end_object();
}

Status MediaMetadata::from_json(JsonReader& r) {
    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("expected object begin in metadata JSON");
    }

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("expected key in metadata JSON");
        }
        std::string key(r.string_value());

        tok = r.next();
        switch (tok) {
            case JsonReader::Token::String:
                set(key, std::string(r.string_value()));
                break;
            case JsonReader::Token::Number:
                // Heuristic: if the number has no fractional part, store as i64
                {
                    f64 num = r.number_value();
                    i64 inum = r.integer_value();
                    if (static_cast<f64>(inum) == num && num >= -9007199254740992.0 && num <= 9007199254740992.0) {
                        set(key, inum);
                    } else {
                        set(key, num);
                    }
                }
                break;
            case JsonReader::Token::Bool:
                set(key, r.bool_value());
                break;
            default:
                return Status::parse_error("unexpected token type in metadata JSON");
        }
    }

    return {};
}

} // namespace hola::media
