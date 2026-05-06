#pragma once

#include "database.hpp"
#include "kv_store.hpp"
#include "serialization.hpp"
#include <string>
#include <vector>
#include <memory>
#include <chrono>

namespace hala {
namespace db {

// 检查点类型
enum class CheckpointType {
    FULL,        // 完整检查点
    INCREMENTAL, // 增量检查点
    DIFFERENTIAL // 差异检查点
};

// 检查点元数据
struct CheckpointMetadata {
    std::string id;
    CheckpointType type;
    std::chrono::system_clock::time_point timestamp;
    std::string parent_id;
    size_t data_size;
    std::string checksum;

    void serialize(SerializationBuffer& buffer) const {
        buffer.write(id);
        buffer.write<uint32_t>(static_cast<uint32_t>(type));
        auto time = std::chrono::system_clock::to_time_t(timestamp);
        buffer.write<int64_t>(time);
        buffer.write(parent_id);
        buffer.write<uint64_t>(data_size);
        buffer.write(checksum);
    }

    void deserialize(SerializationBuffer& buffer) {
        id = buffer.read_string();
        type = static_cast<CheckpointType>(buffer.read<uint32_t>());
        auto time = buffer.read<int64_t>();
        timestamp = std::chrono::system_clock::from_time_t(time);
        parent_id = buffer.read_string();
        data_size = buffer.read<uint64_t>();
        checksum = buffer.read_string();
    }
};

// 检查点管理器
class CheckpointManager {
public:
    explicit CheckpointManager(const std::string& checkpoint_dir);
    ~CheckpointManager();

    // 创建检查点
    std::string create_checkpoint(const std::vector<uint8_t>& data,
                                  CheckpointType type = CheckpointType::FULL);

    // 恢复检查点
    std::vector<uint8_t> restore_checkpoint(const std::string& checkpoint_id);

    // 列出所有检查点
    std::vector<CheckpointMetadata> list_checkpoints() const;

    // 删除检查点
    bool delete_checkpoint(const std::string& checkpoint_id);

    // 清理旧检查点
    void cleanup_old_checkpoints(size_t keep_count);

    // 验证检查点
    bool verify_checkpoint(const std::string& checkpoint_id);

    // 合并增量检查点
    std::string merge_checkpoints(const std::vector<std::string>& checkpoint_ids);

private:
    std::string checkpoint_dir_;
    std::unique_ptr<IKVStore> metadata_store_;

    std::string generate_checkpoint_id() const;
    std::string compute_checksum(const std::vector<uint8_t>& data) const;
    std::string get_checkpoint_path(const std::string& checkpoint_id) const;
    std::string get_metadata_key(const std::string& checkpoint_id) const;
};

// 快照管理器
class SnapshotManager {
public:
    explicit SnapshotManager(IDatabase& db);

    // 创建快照
    std::string create_snapshot(const std::string& name = "");

    // 恢复快照
    bool restore_snapshot(const std::string& snapshot_id);

    // 列出快照
    std::vector<std::string> list_snapshots() const;

    // 删除快照
    bool delete_snapshot(const std::string& snapshot_id);

    // 比较快照
    struct SnapshotDiff {
        std::vector<std::string> added_tables;
        std::vector<std::string> removed_tables;
        std::vector<std::string> modified_tables;
    };

    SnapshotDiff compare_snapshots(const std::string& snapshot1,
                                   const std::string& snapshot2);

private:
    IDatabase& db_;
    std::string snapshot_dir_;
};

// 持久化对象管理器
template<typename T>
class PersistentObjectManager {
public:
    PersistentObjectManager(IKVStore& store, const std::string& prefix)
        : store_(store), prefix_(prefix) {
        static_assert(std::is_base_of<ISerializable, T>::value,
                     "T must inherit from ISerializable");
    }

    // 保存对象
    bool save(const std::string& key, const T& obj) {
        auto data = ObjectSerializer::serialize(obj);
        return store_.put(make_key(key), data);
    }

    // 加载对象
    std::optional<T> load(const std::string& key) {
        auto data = store_.get_bytes(make_key(key));
        if (!data) {
            return std::nullopt;
        }

        try {
            return ObjectSerializer::deserialize<T>(*data);
        } catch (...) {
            return std::nullopt;
        }
    }

    // 删除对象
    bool remove(const std::string& key) {
        return store_.del(make_key(key));
    }

    // 检查对象是否存在
    bool exists(const std::string& key) {
        return store_.exists(make_key(key));
    }

    // 列出所有键
    std::vector<std::string> list_keys() {
        std::vector<std::string> keys;
        store_.iterate_prefix(prefix_, [&](const std::string& key, const std::string&) {
            keys.push_back(key.substr(prefix_.size()));
            return true;
        });
        return keys;
    }

    // 批量保存
    bool save_batch(const std::vector<std::pair<std::string, T>>& objects) {
        std::vector<std::pair<std::string, std::string>> items;
        for (const auto& [key, obj] : objects) {
            auto data = ObjectSerializer::serialize(obj);
            std::string str_data(data.begin(), data.end());
            items.emplace_back(make_key(key), str_data);
        }
        return store_.put_batch(items);
    }

private:
    IKVStore& store_;
    std::string prefix_;

    std::string make_key(const std::string& key) const {
        return prefix_ + key;
    }
};

// 版本化对象存储
template<typename T>
class VersionedObjectStore {
public:
    VersionedObjectStore(IKVStore& store, const std::string& prefix)
        : store_(store), prefix_(prefix) {}

    // 保存新版本
    uint32_t save_version(const std::string& key, const T& obj) {
        uint32_t version = get_latest_version(key) + 1;
        auto data = ObjectSerializer::serialize(obj);
        store_.put(make_version_key(key, version), data);
        update_latest_version(key, version);
        return version;
    }

    // 加载指定版本
    std::optional<T> load_version(const std::string& key, uint32_t version) {
        auto data = store_.get_bytes(make_version_key(key, version));
        if (!data) {
            return std::nullopt;
        }

        try {
            return ObjectSerializer::deserialize<T>(*data);
        } catch (...) {
            return std::nullopt;
        }
    }

    // 加载最新版本
    std::optional<T> load_latest(const std::string& key) {
        uint32_t version = get_latest_version(key);
        if (version == 0) {
            return std::nullopt;
        }
        return load_version(key, version);
    }

    // 获取版本历史
    std::vector<uint32_t> get_versions(const std::string& key) {
        std::vector<uint32_t> versions;
        std::string version_prefix = prefix_ + key + ":v";

        store_.iterate_prefix(version_prefix, [&](const std::string& k, const std::string&) {
            size_t pos = k.rfind(':');
            if (pos != std::string::npos) {
                uint32_t version = std::stoul(k.substr(pos + 2));
                versions.push_back(version);
            }
            return true;
        });

        std::sort(versions.begin(), versions.end());
        return versions;
    }

    // 删除旧版本
    void prune_versions(const std::string& key, size_t keep_count) {
        auto versions = get_versions(key);
        if (versions.size() <= keep_count) {
            return;
        }

        size_t delete_count = versions.size() - keep_count;
        for (size_t i = 0; i < delete_count; ++i) {
            store_.del(make_version_key(key, versions[i]));
        }
    }

private:
    IKVStore& store_;
    std::string prefix_;

    std::string make_version_key(const std::string& key, uint32_t version) const {
        return prefix_ + key + ":v" + std::to_string(version);
    }

    std::string make_latest_key(const std::string& key) const {
        return prefix_ + key + ":latest";
    }

    uint32_t get_latest_version(const std::string& key) {
        auto data = store_.get(make_latest_key(key));
        if (!data) {
            return 0;
        }
        return std::stoul(*data);
    }

    void update_latest_version(const std::string& key, uint32_t version) {
        store_.put(make_latest_key(key), std::to_string(version));
    }
};

} // namespace db
} // namespace hala
