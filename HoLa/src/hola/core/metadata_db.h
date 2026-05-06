// hola/core/metadata_db.h - metadata store interfaces
#pragma once

#include "hola/core/status.h"
#include "hola/core/stable_id.h"
#include "hola/core/types.h"

#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace hola {

using MetadataValue = std::variant<std::monostate, bool, i64, f64, std::string, std::vector<u8>>;

struct MetadataEntry {
    StableId object_id;
    std::string key;
    MetadataValue value;
    i64 timestamp = 0;
    std::string domain;
};

struct MetadataNumericRange {
    std::optional<f64> minimum;
    std::optional<f64> maximum;

    bool active() const {
        return minimum.has_value() || maximum.has_value();
    }
};

struct MetadataExactMatch {
    std::string key;
    MetadataValue value;
};

struct MetadataNumericRangeMatch {
    std::string key;
    MetadataNumericRange range;
};

struct MetadataObjectQuery {
    std::vector<MetadataExactMatch> exact_matches;
    std::vector<MetadataNumericRangeMatch> numeric_range_matches;

    bool empty() const {
        return exact_matches.empty() && numeric_range_matches.empty();
    }
};

class IMetadataStore {
public:
    virtual ~IMetadataStore() = default;

    virtual Status set(StableId id,
                       std::string_view key,
                       MetadataValue value,
                       std::string_view domain) = 0;
    virtual Result<MetadataValue> get(StableId id, std::string_view key) = 0;
    virtual Status remove(StableId id, std::string_view key) = 0;
    virtual bool has(StableId id, std::string_view key) = 0;
    virtual Result<std::vector<std::string>> list_keys(StableId id) = 0;
    virtual Result<std::vector<StableId>> list_objects() = 0;
    virtual Status remove_all(StableId id) = 0;
    virtual i64 count() = 0;
};

class InMemoryMetadataStore : public IMetadataStore {
public:
    Status set(StableId id,
               std::string_view key,
               MetadataValue value,
               std::string_view domain) override;
    Result<MetadataValue> get(StableId id, std::string_view key) override;
    Status remove(StableId id, std::string_view key) override;
    bool has(StableId id, std::string_view key) override;
    Result<std::vector<std::string>> list_keys(StableId id) override;
    Result<std::vector<StableId>> list_objects() override;
    Status remove_all(StableId id) override;
    i64 count() override;

    Status save(std::string_view path);
    Status load(std::string_view path);

private:
    using KeyMap = std::unordered_map<std::string, MetadataEntry>;
    using DataMap = std::unordered_map<StableId, KeyMap, StableIdHash>;

    DataMap data_;
    mutable std::shared_mutex mutex_;

    static i64 now_timestamp();
};

Result<std::vector<StableId>> query_metadata_objects(IMetadataStore& store,
                                                     const MetadataObjectQuery& query);

} // namespace hola
