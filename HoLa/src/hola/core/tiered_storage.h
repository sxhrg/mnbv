// hola/core/tiered_storage.h - hot/warm/cold byte storage
#pragma once

#include "hola/core/file_io.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <shared_mutex>
#include <unordered_map>
#include <vector>

namespace hola {

enum class DataTier : i32 {
    Hot = 0,
    Warm = 1,
    Cold = 2,
};

struct TierPolicy {
    i64 hot_max_bytes = 256 * 1024 * 1024;
    i64 warm_max_bytes = 1024 * 1024 * 1024;
    i64 hot_to_warm_idle_ms = 30000;
    i64 warm_to_cold_idle_ms = 120000;
};

struct TieredEntry {
    StableId id;
    DataTier tier = DataTier::Hot;
    i64 size_bytes = 0;
    i64 last_access_ms = 0;
    i64 created_ms = 0;
};

struct TierStats {
    i64 hot_count = 0;
    i64 hot_bytes = 0;
    i64 warm_count = 0;
    i64 warm_bytes = 0;
    i64 cold_count = 0;
    i64 cold_bytes = 0;
    i64 total_count = 0;
    i64 total_bytes = 0;
};

class TieredStorage {
public:
    explicit TieredStorage(TierPolicy policy);

    Status put(StableId id, std::vector<u8> data);
    Result<std::vector<u8>> get(StableId id);
    bool contains(StableId id) const;
    Status remove(StableId id);
    DataTier get_tier(StableId id) const;
    Status promote(StableId id);
    Status demote(StableId id);
    i64 evict();
    TierStats stats() const;
    size_t size() const;
    Status write_json(class JsonWriter& writer) const;
    Result<void> read_json(class JsonReader& reader, bool object_begin_consumed = false);
    Result<void> save_to_json(std::string_view path) const;
    Result<void> load_from_json(std::string_view path);
    void clear();

private:
    static i64 now_ms();
    void enforce_capacity();
    void age_entries(i64 now_ms);

    struct StoredItem {
        TieredEntry entry;
        std::vector<u8> data;
        u64 access_order = 0;
    };

    u64 next_access_order_unlocked();
    TierPolicy policy_;
    std::unordered_map<StableId, StoredItem, StableIdHash> items_;
    mutable std::shared_mutex mutex_;
    u64 next_access_order_ = 1;
};

} // namespace hola
