#include "hola/ml/dataset_manifest.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>

namespace hola::ml {

Status DatasetManifest::add(DatasetEntry entry) {
    if (entry.path.empty()) {
        return Status::invalid_argument("add: path cannot be empty", "ml");
    }
    if (find(entry.path) != nullptr) {
        return Status(StatusCode::AlreadyExists,
                      "add: duplicate path: " + entry.path,
                      "ml");
    }
    entries_.push_back(std::move(entry));
    return {};
}

Status DatasetManifest::remove(std::string_view path) {
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->path == path) {
            entries_.erase(it);
            return {};
        }
    }
    return Status::not_found("remove: path not found", "ml");
}

const DatasetEntry* DatasetManifest::find(std::string_view path) const {
    for (const auto& entry : entries_) {
        if (entry.path == path) {
            return &entry;
        }
    }
    return nullptr;
}

std::span<const DatasetEntry> DatasetManifest::entries() const {
    return {entries_.data(), entries_.size()};
}

std::vector<const DatasetEntry*> DatasetManifest::filter_by_label(
    std::string_view label) const {
    std::vector<const DatasetEntry*> result;
    for (const auto& entry : entries_) {
        if (entry.label == label) {
            result.push_back(&entry);
        }
    }
    return result;
}

i64 DatasetManifest::total_size_bytes() const {
    i64 total = 0;
    for (const auto& entry : entries_) {
        total += entry.size_bytes;
    }
    return total;
}

i32 DatasetManifest::count() const {
    return static_cast<i32>(entries_.size());
}

Status DatasetManifest::save_json(std::string_view path) const {
    JsonWriter writer;
    writer.begin_object();
    writer.key("entries");
    writer.begin_array();
    for (const auto& entry : entries_) {
        writer.begin_object();
        writer.write("path", entry.path);
        writer.write("label", entry.label);
        writer.write("size_bytes", entry.size_bytes);
        writer.write("checksum", entry.checksum);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();

    auto write_result = io::write_text_file(path, writer.to_string());
    if (!write_result.ok()) {
        return write_result.error();
    }
    return {};
}

Status DatasetManifest::load_json(std::string_view path) {
    auto read_result = io::read_text_file(path);
    if (!read_result.ok()) {
        return read_result.error();
    }

    JsonReader reader(read_result.value());
    auto token = reader.next();
    if (token != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("expected object", "ml");
    }

    token = reader.next();
    if (token != JsonReader::Token::Key || reader.string_value() != "entries") {
        return Status::parse_error("expected 'entries' key", "ml");
    }

    token = reader.next();
    if (token != JsonReader::Token::ArrayBegin) {
        return Status::parse_error("expected entries array", "ml");
    }

    std::vector<DatasetEntry> loaded;
    while (true) {
        token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            break;
        }
        if (token != JsonReader::Token::ObjectBegin) {
            return Status::parse_error("expected entry object", "ml");
        }

        DatasetEntry entry;
        while (true) {
            token = reader.next();
            if (token == JsonReader::Token::ObjectEnd) {
                break;
            }
            if (token != JsonReader::Token::Key) {
                return Status::parse_error("expected entry key", "ml");
            }

            const std::string key(reader.string_value());
            token = reader.next();
            if (key == "path" && token == JsonReader::Token::String) {
                entry.path = std::string(reader.string_value());
            } else if (key == "label" && token == JsonReader::Token::String) {
                entry.label = std::string(reader.string_value());
            } else if (key == "size_bytes" && token == JsonReader::Token::Number) {
                entry.size_bytes = reader.integer_value();
            } else if (key == "checksum" && token == JsonReader::Token::String) {
                entry.checksum = std::string(reader.string_value());
            } else {
                auto skip = reader.skip_value();
                if (!skip.ok()) {
                    return skip.error();
                }
            }
        }

        loaded.push_back(std::move(entry));
    }

    token = reader.next();
    if (token != JsonReader::Token::ObjectEnd) {
        return Status::parse_error("expected end of root object", "ml");
    }

    entries_ = std::move(loaded);
    return {};
}

void DatasetManifest::clear() {
    entries_.clear();
}

} // namespace hola::ml
