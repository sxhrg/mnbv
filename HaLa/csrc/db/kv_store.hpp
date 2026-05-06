#pragma once

#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <functional>

namespace hala {
namespace db {

// 键值存储接口
class IKVStore {
public:
    virtual ~IKVStore() = default;

    // 基本操作
    virtual bool open(const std::string& path) = 0;
    virtual void close() = 0;
    virtual bool is_open() const = 0;

    // 读写操作
    virtual bool put(const std::string& key, const std::string& value) = 0;
    virtual bool put(const std::string& key, const std::vector<uint8_t>& value) = 0;
    virtual std::optional<std::string> get(const std::string& key) = 0;
    virtual std::optional<std::vector<uint8_t>> get_bytes(const std::string& key) = 0;
    virtual bool del(const std::string& key) = 0;
    virtual bool exists(const std::string& key) = 0;

    // 批量操作
    virtual bool put_batch(const std::vector<std::pair<std::string, std::string>>& items) = 0;
    virtual bool del_batch(const std::vector<std::string>& keys) = 0;

    // 迭代器
    using IteratorCallback = std::function<bool(const std::string& key, const std::string& value)>;
    virtual void iterate(IteratorCallback callback) = 0;
    virtual void iterate_prefix(const std::string& prefix, IteratorCallback callback) = 0;
    virtual void iterate_range(const std::string& start, const std::string& end,
                              IteratorCallback callback) = 0;

    // 统计信息
    virtual size_t size() const = 0;
    virtual std::string get_property(const std::string& property) const = 0;

    // 维护操作
    virtual void compact() = 0;
    virtual void flush() = 0;
};

// 批量写入构建器
class WriteBatch {
public:
    void put(const std::string& key, const std::string& value);
    void put(const std::string& key, const std::vector<uint8_t>& value);
    void del(const std::string& key);
    void clear();

    const std::vector<std::pair<std::string, std::string>>& get_puts() const {
        return puts_;
    }

    const std::vector<std::string>& get_deletes() const {
        return deletes_;
    }

private:
    std::vector<std::pair<std::string, std::string>> puts_;
    std::vector<std::string> deletes_;
};

// 快照接口
class ISnapshot {
public:
    virtual ~ISnapshot() = default;
    virtual std::optional<std::string> get(const std::string& key) = 0;
};

} // namespace db
} // namespace hala
