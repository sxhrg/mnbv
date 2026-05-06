#pragma once

#include "kv_store.hpp"
#include <leveldb/db.h>
#include <leveldb/write_batch.h>
#include <leveldb/cache.h>
#include <leveldb/filter_policy.h>
#include <mutex>

namespace hala {
namespace db {

// LevelDB实现
class LevelDBStore : public IKVStore {
public:
    LevelDBStore();
    ~LevelDBStore() override;

    // IKVStore接口实现
    bool open(const std::string& path) override;
    void close() override;
    bool is_open() const override;

    bool put(const std::string& key, const std::string& value) override;
    bool put(const std::string& key, const std::vector<uint8_t>& value) override;
    std::optional<std::string> get(const std::string& key) override;
    std::optional<std::vector<uint8_t>> get_bytes(const std::string& key) override;
    bool del(const std::string& key) override;
    bool exists(const std::string& key) override;

    bool put_batch(const std::vector<std::pair<std::string, std::string>>& items) override;
    bool del_batch(const std::vector<std::string>& keys) override;

    void iterate(IteratorCallback callback) override;
    void iterate_prefix(const std::string& prefix, IteratorCallback callback) override;
    void iterate_range(const std::string& start, const std::string& end,
                      IteratorCallback callback) override;

    size_t size() const override;
    std::string get_property(const std::string& property) const override;

    void compact() override;
    void flush() override;

    // LevelDB特定配置
    void set_cache_size(size_t size_mb);
    void set_write_buffer_size(size_t size_mb);
    void set_max_open_files(int max_files);
    void enable_compression(bool enable);
    void enable_bloom_filter(int bits_per_key);

    // 快照支持
    std::unique_ptr<ISnapshot> create_snapshot();

private:
    leveldb::DB* db_;
    leveldb::Options options_;
    std::shared_ptr<leveldb::Cache> cache_;
    const leveldb::FilterPolicy* filter_policy_;
    mutable std::mutex mutex_;

    void check_status(const leveldb::Status& status, const std::string& operation);
};

// LevelDB快照实现
class LevelDBSnapshot : public ISnapshot {
public:
    LevelDBSnapshot(leveldb::DB* db, const leveldb::Snapshot* snapshot);
    ~LevelDBSnapshot() override;

    std::optional<std::string> get(const std::string& key) override;

private:
    leveldb::DB* db_;
    const leveldb::Snapshot* snapshot_;
};

} // namespace db
} // namespace hala
