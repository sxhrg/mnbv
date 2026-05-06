// hola/core/asset_id.cpp
#include "hola/core/asset_id.h"
#include "hola/core/file_io.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <algorithm>
#include <mutex>

namespace hola {

namespace {

constexpr std::string_view kAssetRegistryDomain = "core.asset_registry";
constexpr i64 kCurrentAssetRegistrySchemaVersion = 1;

Result<void> skip_asset_value(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        HOLA_TRY(reader.skip_value());
    }
    return {};
}

void write_asset_info(JsonWriter& writer, const AssetInfo& info) {
    writer.begin_object();
    writer.write("id", std::string_view(info.id.to_string()));
    writer.write("name", std::string_view(info.name));
    writer.write("source_path", std::string_view(info.source_path));
    writer.write("proxy_path", std::string_view(info.proxy_path));
    writer.write("checksum", std::string_view(info.checksum));
    writer.write("file_size", info.file_size);
    writer.write("import_timestamp", info.import_timestamp);
    writer.write("media_type", std::string_view(info.media_type));
    writer.write("width", static_cast<i64>(info.width));
    writer.write("height", static_cast<i64>(info.height));
    writer.write("duration_seconds", info.duration_seconds);
    writer.write("frame_rate", info.frame_rate);
    writer.write("sample_rate", static_cast<i64>(info.sample_rate));
    writer.write("channels", static_cast<i64>(info.channels));
    writer.write("codec", std::string_view(info.codec));
    writer.write("pixel_format", std::string_view(info.pixel_format));
    writer.end_object();
}

Result<AssetInfo> parse_asset_info(JsonReader& reader) {
    AssetInfo info;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (info.id.is_nil()) {
                return Status::parse_error("asset entry missing valid id",
                                           std::string(kAssetRegistryDomain));
            }
            return info;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("expected key in asset object",
                                       std::string(kAssetRegistryDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();

        if (key == "id" && value_token == JsonReader::Token::String) {
            const auto id_result = StableId::parse(reader.string_value(),
                                                   std::string(kAssetRegistryDomain));
            if (!id_result.ok()) {
                return id_result.error();
            }
            info.id = id_result.value();
        } else if (key == "name" && value_token == JsonReader::Token::String) {
            info.name = std::string(reader.string_value());
        } else if (key == "source_path" && value_token == JsonReader::Token::String) {
            info.source_path = std::string(reader.string_value());
        } else if (key == "proxy_path" && value_token == JsonReader::Token::String) {
            info.proxy_path = std::string(reader.string_value());
        } else if (key == "checksum" && value_token == JsonReader::Token::String) {
            info.checksum = std::string(reader.string_value());
        } else if (key == "file_size" && value_token == JsonReader::Token::Number) {
            info.file_size = reader.integer_value();
        } else if (key == "import_timestamp" && value_token == JsonReader::Token::Number) {
            info.import_timestamp = reader.integer_value();
        } else if (key == "media_type" && value_token == JsonReader::Token::String) {
            info.media_type = std::string(reader.string_value());
        } else if (key == "width" && value_token == JsonReader::Token::Number) {
            info.width = static_cast<i32>(reader.integer_value());
        } else if (key == "height" && value_token == JsonReader::Token::Number) {
            info.height = static_cast<i32>(reader.integer_value());
        } else if (key == "duration_seconds" && value_token == JsonReader::Token::Number) {
            info.duration_seconds = reader.number_value();
        } else if (key == "frame_rate" && value_token == JsonReader::Token::Number) {
            info.frame_rate = reader.number_value();
        } else if (key == "sample_rate" && value_token == JsonReader::Token::Number) {
            info.sample_rate = static_cast<i32>(reader.integer_value());
        } else if (key == "channels" && value_token == JsonReader::Token::Number) {
            info.channels = static_cast<i32>(reader.integer_value());
        } else if (key == "codec" && value_token == JsonReader::Token::String) {
            info.codec = std::string(reader.string_value());
        } else if (key == "pixel_format" && value_token == JsonReader::Token::String) {
            info.pixel_format = std::string(reader.string_value());
        } else {
            HOLA_TRY(skip_asset_value(reader, value_token));
        }
    }
}

} // namespace

StableId AssetRegistry::register_asset(AssetInfo info) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (info.id.is_nil()) {
        info.id = StableId::generate();
    }
    StableId id = info.id;
    assets_[id] = std::move(info);
    return id;
}

const AssetInfo* AssetRegistry::find(const StableId& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = assets_.find(id);
    return it != assets_.end() ? &it->second : nullptr;
}

const AssetInfo* AssetRegistry::find_by_path(std::string_view path) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [_, info] : assets_) {
        if (info.source_path == path) return &info;
    }
    return nullptr;
}

const AssetInfo* AssetRegistry::find_by_checksum(std::string_view checksum) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [_, info] : assets_) {
        if (info.checksum == checksum) return &info;
    }
    return nullptr;
}

Result<void> AssetRegistry::update(const StableId& id, const AssetInfo& info) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = assets_.find(id);
    if (it == assets_.end()) {
        return Status::not_found("Asset not found: " + id.to_string());
    }
    it->second = info;
    it->second.id = id;
    return {};
}

void AssetRegistry::remove(const StableId& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    assets_.erase(id);
}

std::vector<const AssetInfo*> AssetRegistry::all_assets() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<const AssetInfo*> result;
    result.reserve(assets_.size());
    for (const auto& [_, info] : assets_) {
        result.push_back(&info);
    }
    return result;
}

void AssetRegistry::write_json(JsonWriter& writer) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<AssetInfo> ordered_assets;
    ordered_assets.reserve(assets_.size());
    for (const auto& [_, info] : assets_) {
        ordered_assets.push_back(info);
    }

    std::sort(ordered_assets.begin(), ordered_assets.end(),
              [](const AssetInfo& lhs, const AssetInfo& rhs) {
                  if (lhs.source_path != rhs.source_path) {
                      return lhs.source_path < rhs.source_path;
                  }
                  if (lhs.name != rhs.name) {
                      return lhs.name < rhs.name;
                  }
                  return lhs.id.to_string() < rhs.id.to_string();
              });

    writer.begin_object();
    writer.write("schema_version", kCurrentAssetRegistrySchemaVersion);
    writer.key("assets");
    writer.begin_array();
    for (const auto& info : ordered_assets) {
        write_asset_info(writer, info);
    }
    writer.end_array();
    writer.end_object();
}

Result<void> AssetRegistry::read_json(JsonReader& reader, bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("expected asset registry object",
                                   std::string(kAssetRegistryDomain));
    }

    std::unordered_map<StableId, AssetInfo, StableIdHash> parsed_assets;
    std::unordered_map<std::string, StableId> ids_by_path;
    std::unordered_map<std::string, StableId> ids_by_checksum;
    i64 schema_version = 1;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (schema_version <= 0) {
                return Status::parse_error(
                    "asset registry schema_version must be positive",
                    std::string(kAssetRegistryDomain));
            }
            if (schema_version > kCurrentAssetRegistrySchemaVersion) {
                return Status::unsupported(
                    "unsupported asset registry schema_version: " +
                        std::to_string(schema_version),
                    std::string(kAssetRegistryDomain));
            }
            std::lock_guard<std::mutex> lock(mutex_);
            assets_ = std::move(parsed_assets);
            return {};
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("expected key in asset registry object",
                                       std::string(kAssetRegistryDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "schema_version" && value_token == JsonReader::Token::Number) {
            schema_version = reader.integer_value();
        } else if (key == "assets" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto asset_token = reader.next();
                if (asset_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (asset_token != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("expected asset object in registry array",
                                               std::string(kAssetRegistryDomain));
                }

                auto asset_result = parse_asset_info(reader);
                if (!asset_result.ok()) {
                    return asset_result.error();
                }

                AssetInfo info = std::move(asset_result.value());
                const auto [id_it, inserted] = parsed_assets.emplace(info.id, info);
                if (!inserted) {
                    return Status::already_exists(
                        "duplicate asset id in registry: " + info.id.to_string(),
                        std::string(kAssetRegistryDomain));
                }

                if (!info.source_path.empty()) {
                    const auto [path_it, path_inserted] = ids_by_path.emplace(info.source_path, info.id);
                    if (!path_inserted && path_it->second != info.id) {
                        return Status::data_loss(
                            "duplicate asset source_path in registry: " + info.source_path,
                            std::string(kAssetRegistryDomain));
                    }
                }

                if (!info.checksum.empty()) {
                    const auto [checksum_it, checksum_inserted] =
                        ids_by_checksum.emplace(info.checksum, info.id);
                    if (!checksum_inserted && checksum_it->second != info.id) {
                        return Status::data_loss(
                            "duplicate asset checksum in registry: " + info.checksum,
                            std::string(kAssetRegistryDomain));
                    }
                }
            }
        } else {
            HOLA_TRY(skip_asset_value(reader, value_token));
        }
    }
}

Result<void> AssetRegistry::save_to_json(const std::string& path) const {
    JsonWriter w;
    write_json(w);
    return io::write_text_file(path, w.to_string());
}

Result<void> AssetRegistry::load_from_json(const std::string& path) {
    auto text = io::read_text_file(path);
    if (!text.ok()) {
        return text.error();
    }

    JsonReader reader(text.value());
    return read_json(reader);
}

size_t AssetRegistry::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return assets_.size();
}

void AssetRegistry::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    assets_.clear();
}

} // namespace hola
