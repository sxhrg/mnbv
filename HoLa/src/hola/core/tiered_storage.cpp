// hola/core/tiered_storage.cpp - hot/warm/cold storage implementation
#include "hola/core/tiered_storage.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cctype>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace hola {

namespace {

constexpr std::string_view kTieredStorageDomain = "tiered_storage";
constexpr i64 kTieredStorageSchemaVersion = 1;

std::string encode_hex(const std::vector<u8>& data) {
    constexpr char kDigits[] = "0123456789abcdef";
    std::string text;
    text.resize(data.size() * 2);
    for (size_t i = 0; i < data.size(); ++i) {
        text[i * 2] = kDigits[(data[i] >> 4) & 0x0F];
        text[i * 2 + 1] = kDigits[data[i] & 0x0F];
    }
    return text;
}

Result<std::vector<u8>> decode_hex(std::string_view text) {
    if ((text.size() % 2) != 0) {
        return Status::parse_error("hex payload length must be even",
                                   std::string(kTieredStorageDomain));
    }

    auto hex_value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    std::vector<u8> data;
    data.reserve(text.size() / 2);
    for (size_t i = 0; i < text.size(); i += 2) {
        const int hi = hex_value(text[i]);
        const int lo = hex_value(text[i + 1]);
        if (hi < 0 || lo < 0) {
            return Status::parse_error("hex payload contains invalid character",
                                       std::string(kTieredStorageDomain));
        }
        data.push_back(static_cast<u8>((hi << 4) | lo));
    }
    return data;
}

DataTier data_tier_from_i64(i64 value) {
    switch (value) {
        case 0: return DataTier::Hot;
        case 1: return DataTier::Warm;
        case 2: return DataTier::Cold;
        default: return DataTier::Cold;
    }
}

Result<TierPolicy> parse_policy(JsonReader& reader) {
    TierPolicy policy;
    bool saw_hot_max = false;
    bool saw_warm_max = false;
    bool saw_hot_idle = false;
    bool saw_warm_idle = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (!saw_hot_max || !saw_warm_max || !saw_hot_idle || !saw_warm_idle) {
                return Status::parse_error("tiered storage policy missing required fields",
                                           std::string(kTieredStorageDomain));
            }
            if (policy.hot_max_bytes < 0 || policy.warm_max_bytes < 0 ||
                policy.hot_to_warm_idle_ms < 0 || policy.warm_to_cold_idle_ms < 0) {
                return Status::invalid_argument("tiered storage policy values must be non-negative",
                                                std::string(kTieredStorageDomain));
            }
            return policy;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("tiered storage policy expected key",
                                       std::string(kTieredStorageDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kTieredStorageDomain));
        }

        if (key == "hot_max_bytes" && value_token == JsonReader::Token::Number) {
            policy.hot_max_bytes = reader.integer_value();
            saw_hot_max = true;
        } else if (key == "warm_max_bytes" && value_token == JsonReader::Token::Number) {
            policy.warm_max_bytes = reader.integer_value();
            saw_warm_max = true;
        } else if (key == "hot_to_warm_idle_ms" && value_token == JsonReader::Token::Number) {
            policy.hot_to_warm_idle_ms = reader.integer_value();
            saw_hot_idle = true;
        } else if (key == "warm_to_cold_idle_ms" && value_token == JsonReader::Token::Number) {
            policy.warm_to_cold_idle_ms = reader.integer_value();
            saw_warm_idle = true;
        } else if (value_token == JsonReader::Token::ObjectBegin ||
                   value_token == JsonReader::Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
}

struct ParsedEntry {
    TieredEntry entry;
    std::vector<u8> data;
    u64 access_order = 0;
};

Result<ParsedEntry> parse_entry(JsonReader& reader) {
    ParsedEntry item;
    std::string encoded_data;
    bool saw_id = false;
    bool saw_tier = false;
    bool saw_last_access = false;
    bool saw_created = false;
    bool saw_data = false;
    bool saw_access_order = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (!saw_id || item.entry.id.is_nil()) {
                return Status::parse_error("tiered storage entry missing valid id",
                                           std::string(kTieredStorageDomain));
            }
            if (!saw_tier || !saw_last_access || !saw_created || !saw_data) {
                return Status::parse_error("tiered storage entry missing required fields",
                                           std::string(kTieredStorageDomain));
            }
            if (!saw_access_order || item.access_order == 0) {
                return Status::parse_error("tiered storage entry missing valid access_order",
                                           std::string(kTieredStorageDomain));
            }
            auto decoded = decode_hex(encoded_data);
            if (!decoded.ok()) {
                return decoded.error();
            }
            item.data = std::move(decoded.value());
            item.entry.size_bytes = static_cast<i64>(item.data.size());
            return item;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("tiered storage entry expected key",
                                       std::string(kTieredStorageDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kTieredStorageDomain));
        }

        if (key == "id" && value_token == JsonReader::Token::String) {
            auto parsed = StableId::parse(reader.string_value(), std::string(kTieredStorageDomain));
            if (!parsed.ok()) {
                return parsed.error();
            }
            item.entry.id = parsed.value();
            saw_id = true;
        } else if (key == "tier" && value_token == JsonReader::Token::Number) {
            item.entry.tier = data_tier_from_i64(reader.integer_value());
            saw_tier = true;
        } else if (key == "last_access_ms" && value_token == JsonReader::Token::Number) {
            item.entry.last_access_ms = reader.integer_value();
            saw_last_access = true;
        } else if (key == "created_ms" && value_token == JsonReader::Token::Number) {
            item.entry.created_ms = reader.integer_value();
            saw_created = true;
        } else if (key == "access_order" && value_token == JsonReader::Token::Number) {
            const auto value = reader.integer_value();
            if (value <= 0) {
                return Status::parse_error("tiered storage access_order must be positive",
                                           std::string(kTieredStorageDomain));
            }
            item.access_order = static_cast<u64>(value);
            saw_access_order = true;
        } else if (key == "data_hex" && value_token == JsonReader::Token::String) {
            encoded_data = std::string(reader.string_value());
            saw_data = true;
        } else if (value_token == JsonReader::Token::ObjectBegin ||
                   value_token == JsonReader::Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
}

} // namespace

i64 TieredStorage::now_ms() {
    const auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

TieredStorage::TieredStorage(TierPolicy policy) : policy_(policy) {}

u64 TieredStorage::next_access_order_unlocked() {
    return next_access_order_++;
}

Status TieredStorage::put(StableId id, std::vector<u8> data) {
    std::unique_lock lock(mutex_);

    items_.erase(id);

    const i64 now = now_ms();
    StoredItem item;
    item.entry.id = id;
    item.entry.tier = DataTier::Hot;
    item.entry.size_bytes = static_cast<i64>(data.size());
    item.entry.last_access_ms = now;
    item.entry.created_ms = now;
    item.data = std::move(data);
    item.access_order = next_access_order_unlocked();

    items_.emplace(id, std::move(item));
    enforce_capacity();
    return {};
}

Result<std::vector<u8>> TieredStorage::get(StableId id) {
    std::unique_lock lock(mutex_);

    auto it = items_.find(id);
    if (it == items_.end()) {
        return Status::not_found("tiered_storage: id not found");
    }

    it->second.entry.last_access_ms = now_ms();
    it->second.entry.tier = DataTier::Hot;
    it->second.access_order = next_access_order_unlocked();
    enforce_capacity();

    it = items_.find(id);
    if (it == items_.end()) {
        return Status::not_found("tiered_storage: id evicted during capacity enforcement");
    }

    return it->second.data;
}

bool TieredStorage::contains(StableId id) const {
    std::shared_lock lock(mutex_);
    return items_.count(id) > 0;
}

Status TieredStorage::remove(StableId id) {
    std::unique_lock lock(mutex_);
    const auto it = items_.find(id);
    if (it == items_.end()) {
        return Status::not_found("tiered_storage: id not found");
    }
    items_.erase(it);
    return {};
}

DataTier TieredStorage::get_tier(StableId id) const {
    std::shared_lock lock(mutex_);
    const auto it = items_.find(id);
    return it == items_.end() ? DataTier::Cold : it->second.entry.tier;
}

Status TieredStorage::promote(StableId id) {
    std::unique_lock lock(mutex_);
    const auto it = items_.find(id);
    if (it == items_.end()) {
        return Status::not_found("tiered_storage: id not found");
    }

    auto& tier = it->second.entry.tier;
    if (tier == DataTier::Warm) {
        tier = DataTier::Hot;
    } else if (tier == DataTier::Cold) {
        tier = DataTier::Warm;
    }
    it->second.entry.last_access_ms = now_ms();
    it->second.access_order = next_access_order_unlocked();
    enforce_capacity();
    return {};
}

Status TieredStorage::demote(StableId id) {
    std::unique_lock lock(mutex_);
    const auto it = items_.find(id);
    if (it == items_.end()) {
        return Status::not_found("tiered_storage: id not found");
    }

    auto& tier = it->second.entry.tier;
    if (tier == DataTier::Hot) {
        tier = DataTier::Warm;
    } else if (tier == DataTier::Warm) {
        tier = DataTier::Cold;
    }
    return {};
}

i64 TieredStorage::evict() {
    std::unique_lock lock(mutex_);

    age_entries(now_ms());
    enforce_capacity();

    std::vector<StableId> cold_ids;
    for (const auto& [id, item] : items_) {
        if (item.entry.tier == DataTier::Cold) {
            cold_ids.push_back(id);
        }
    }

    std::sort(cold_ids.begin(), cold_ids.end(), [this](const StableId& lhs, const StableId& rhs) {
        const auto& left = items_.at(lhs);
        const auto& right = items_.at(rhs);
        if (left.entry.last_access_ms != right.entry.last_access_ms) {
            return left.entry.last_access_ms < right.entry.last_access_ms;
        }
        return left.access_order < right.access_order;
    });

    i64 freed_bytes = 0;
    for (const auto& id : cold_ids) {
        const auto it = items_.find(id);
        if (it == items_.end()) {
            continue;
        }
        freed_bytes += it->second.entry.size_bytes;
        items_.erase(it);
    }
    return freed_bytes;
}

TierStats TieredStorage::stats() const {
    std::shared_lock lock(mutex_);
    TierStats summary{};
    for (const auto& [id, item] : items_) {
        (void)id;
        switch (item.entry.tier) {
            case DataTier::Hot:
                ++summary.hot_count;
                summary.hot_bytes += item.entry.size_bytes;
                break;
            case DataTier::Warm:
                ++summary.warm_count;
                summary.warm_bytes += item.entry.size_bytes;
                break;
            case DataTier::Cold:
                ++summary.cold_count;
                summary.cold_bytes += item.entry.size_bytes;
                break;
        }
    }

    summary.total_count = summary.hot_count + summary.warm_count + summary.cold_count;
    summary.total_bytes = summary.hot_bytes + summary.warm_bytes + summary.cold_bytes;
    return summary;
}

size_t TieredStorage::size() const {
    std::shared_lock lock(mutex_);
    return items_.size();
}

Status TieredStorage::write_json(JsonWriter& writer) const {
    std::shared_lock lock(mutex_);

    std::vector<StoredItem> ordered;
    ordered.reserve(items_.size());
    for (const auto& [id, item] : items_) {
        (void)id;
        ordered.push_back(item);
    }

    std::sort(ordered.begin(), ordered.end(), [](const StoredItem& lhs, const StoredItem& rhs) {
        return lhs.entry.id.to_string() < rhs.entry.id.to_string();
    });

    writer.begin_object();
    writer.write("schema_version", kTieredStorageSchemaVersion);
    writer.key("policy");
    writer.begin_object();
    writer.write("hot_max_bytes", policy_.hot_max_bytes);
    writer.write("warm_max_bytes", policy_.warm_max_bytes);
    writer.write("hot_to_warm_idle_ms", policy_.hot_to_warm_idle_ms);
    writer.write("warm_to_cold_idle_ms", policy_.warm_to_cold_idle_ms);
    writer.end_object();
    writer.key("entries");
    writer.begin_array();
    for (const auto& item : ordered) {
        writer.begin_object();
        writer.write("id", std::string_view(item.entry.id.to_string()));
        writer.write("tier", static_cast<i64>(item.entry.tier));
        writer.write("last_access_ms", item.entry.last_access_ms);
        writer.write("created_ms", item.entry.created_ms);
        writer.write("access_order", static_cast<i64>(item.access_order));
        writer.write("data_hex", encode_hex(item.data));
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
    return {};
}

Result<void> TieredStorage::read_json(JsonReader& reader, bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("tiered storage snapshot must begin with an object",
                                   std::string(kTieredStorageDomain));
    }

    TierPolicy parsed_policy{};
    bool saw_policy = false;
    i64 schema_version = 0;
    bool saw_schema = false;
    std::unordered_map<StableId, StoredItem, StableIdHash> parsed_items;
    u64 max_access_order = 0;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (!saw_schema) {
                return Status::parse_error("tiered storage snapshot missing schema_version",
                                           std::string(kTieredStorageDomain));
            }
            if (!saw_policy) {
                return Status::parse_error("tiered storage snapshot missing policy",
                                           std::string(kTieredStorageDomain));
            }
            if (schema_version <= 0) {
                return Status::parse_error("tiered storage schema_version must be positive",
                                           std::string(kTieredStorageDomain));
            }
            if (schema_version > kTieredStorageSchemaVersion) {
                return Status::unsupported("unsupported tiered storage schema_version: " +
                                               std::to_string(schema_version),
                                           std::string(kTieredStorageDomain));
            }

            std::unique_lock lock(mutex_);
            policy_ = parsed_policy;
            items_ = std::move(parsed_items);
            next_access_order_ = std::max<u64>(1, max_access_order + 1);
            return {};
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("tiered storage snapshot expected key",
                                       std::string(kTieredStorageDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kTieredStorageDomain));
        }

        if (key == "schema_version" && value_token == JsonReader::Token::Number) {
            schema_version = reader.integer_value();
            saw_schema = true;
        } else if (key == "policy" && value_token == JsonReader::Token::ObjectBegin) {
            auto parsed = parse_policy(reader);
            if (!parsed.ok()) {
                return parsed.error();
            }
            parsed_policy = parsed.value();
            saw_policy = true;
        } else if (key == "entries" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto entry_token = reader.next();
                if (entry_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (entry_token != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("tiered storage entries must contain objects",
                                               std::string(kTieredStorageDomain));
                }
                auto parsed = parse_entry(reader);
                if (!parsed.ok()) {
                    return parsed.error();
                }
                const auto id = parsed.value().entry.id;
                if (parsed_items.find(id) != parsed_items.end()) {
                    return Status::data_loss("duplicate tiered storage id in snapshot: " +
                                                 id.to_string(),
                                             std::string(kTieredStorageDomain));
                }
                auto parsed_item = std::move(parsed.value());
                StoredItem item;
                item.entry = std::move(parsed_item.entry);
                item.data = std::move(parsed_item.data);
                item.access_order = parsed_item.access_order;
                max_access_order = std::max(max_access_order, item.access_order);
                parsed_items.emplace(id, std::move(item));
            }
        } else if (value_token == JsonReader::Token::ObjectBegin ||
                   value_token == JsonReader::Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
}

Result<void> TieredStorage::save_to_json(std::string_view path) const {
    JsonWriter writer;
    HOLA_TRY(write_json(writer));
    return io::write_text_file(path, writer.to_string());
}

Result<void> TieredStorage::load_from_json(std::string_view path) {
    auto text = io::read_text_file(path);
    if (!text.ok()) {
        return text.error();
    }
    JsonReader reader(text.value());
    return read_json(reader);
}

void TieredStorage::clear() {
    std::unique_lock lock(mutex_);
    items_.clear();
    next_access_order_ = 1;
}

void TieredStorage::age_entries(i64 now) {
    for (auto& [id, item] : items_) {
        (void)id;
        const i64 idle_ms = now - item.entry.last_access_ms;
        if (item.entry.tier == DataTier::Hot && idle_ms >= policy_.hot_to_warm_idle_ms) {
            item.entry.tier = DataTier::Warm;
        }
        if (item.entry.tier == DataTier::Warm && idle_ms >= policy_.warm_to_cold_idle_ms) {
            item.entry.tier = DataTier::Cold;
        }
    }
}

void TieredStorage::enforce_capacity() {
    const auto tier_bytes = [this](DataTier tier) {
        i64 total = 0;
        for (const auto& [id, item] : items_) {
            (void)id;
            if (item.entry.tier == tier) {
                total += item.entry.size_bytes;
            }
        }
        return total;
    };

    const auto collect_sorted = [this](DataTier tier) {
        std::vector<StableId> ids;
        for (const auto& [id, item] : items_) {
            if (item.entry.tier == tier) {
                ids.push_back(id);
            }
        }
        std::sort(ids.begin(), ids.end(), [this](const StableId& lhs, const StableId& rhs) {
            const auto& left = items_.at(lhs);
            const auto& right = items_.at(rhs);
            if (left.entry.last_access_ms != right.entry.last_access_ms) {
                return left.entry.last_access_ms < right.entry.last_access_ms;
            }
            return left.access_order < right.access_order;
        });
        return ids;
    };

    i64 hot_bytes = tier_bytes(DataTier::Hot);
    if (hot_bytes > policy_.hot_max_bytes) {
        const auto ids = collect_sorted(DataTier::Hot);
        for (const auto& id : ids) {
            if (hot_bytes <= policy_.hot_max_bytes) {
                break;
            }
            const auto it = items_.find(id);
            if (it == items_.end()) {
                continue;
            }
            hot_bytes -= it->second.entry.size_bytes;
            it->second.entry.tier = DataTier::Warm;
        }
    }

    i64 warm_bytes = tier_bytes(DataTier::Warm);
    if (warm_bytes > policy_.warm_max_bytes) {
        const auto ids = collect_sorted(DataTier::Warm);
        for (const auto& id : ids) {
            if (warm_bytes <= policy_.warm_max_bytes) {
                break;
            }
            const auto it = items_.find(id);
            if (it == items_.end()) {
                continue;
            }
            warm_bytes -= it->second.entry.size_bytes;
            it->second.entry.tier = DataTier::Cold;
        }
    }
}

} // namespace hola
