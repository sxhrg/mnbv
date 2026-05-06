// hola/core/asset_id.h - asset identity and metadata
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/stable_id.h"

#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola {

class JsonReader;
class JsonWriter;

struct AssetInfo {
    StableId id;
    std::string name;
    std::string source_path;
    std::string proxy_path;
    std::string checksum;
    i64 file_size = 0;
    i64 import_timestamp = 0;
    std::string media_type;

    i32 width = 0;
    i32 height = 0;
    f64 duration_seconds = 0.0;
    f64 frame_rate = 0.0;
    i32 sample_rate = 0;
    i32 channels = 0;
    std::string codec;
    std::string pixel_format;
};

class AssetRegistry {
public:
    StableId register_asset(AssetInfo info);

    const AssetInfo* find(const StableId& id) const;
    const AssetInfo* find_by_path(std::string_view path) const;
    const AssetInfo* find_by_checksum(std::string_view checksum) const;

    Result<void> update(const StableId& id, const AssetInfo& info);
    void remove(const StableId& id);

    std::vector<const AssetInfo*> all_assets() const;

    void write_json(JsonWriter& writer) const;
    Result<void> read_json(JsonReader& reader, bool object_begin_consumed = false);

    Result<void> save_to_json(const std::string& path) const;
    Result<void> load_from_json(const std::string& path);

    size_t size() const;
    void clear();

private:
    std::unordered_map<StableId, AssetInfo, StableIdHash> assets_;
    mutable std::mutex mutex_;
};

} // namespace hola
