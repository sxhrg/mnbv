#pragma once

#include "database.hpp"
#include "kv_store.hpp"
#include "cache.hpp"
#include "serialization.hpp"
#include "persistence.hpp"
#include "migration.hpp"

namespace hala {
namespace db {

// 数据库配置
struct DatabaseConfig {
    std::string path;
    size_t cache_size_mb = 64;
    size_t write_buffer_size_mb = 16;
    int max_open_files = 1000;
    bool enable_wal = true;
    bool enable_compression = true;
    int bloom_filter_bits = 10;
    IsolationLevel default_isolation = IsolationLevel::READ_COMMITTED;
};

// 统一数据库管理器
class DatabaseManager {
public:
    static DatabaseManager& instance();

    // 打开数据库
    bool open_database(const std::string& name, const DatabaseConfig& config);
    void close_database(const std::string& name);
    IDatabase* get_database(const std::string& name);

    // 打开键值存储
    bool open_kv_store(const std::string& name, const std::string& path);
    void close_kv_store(const std::string& name);
    IKVStore* get_kv_store(const std::string& name);

    // 获取缓存
    template<typename K, typename V>
    std::shared_ptr<LRUCache<K, V>> get_cache(const std::string& name, size_t capacity) {
        auto it = caches_.find(name);
        if (it != caches_.end()) {
            return std::static_pointer_cast<LRUCache<K, V>>(it->second);
        }

        auto cache = std::make_shared<LRUCache<K, V>>(capacity);
        caches_[name] = cache;
        return cache;
    }

    // 关闭所有连接
    void close_all();

    // 统计信息
    struct Stats {
        size_t active_databases;
        size_t active_kv_stores;
        size_t active_caches;
        size_t total_cache_size;
    };

    Stats get_stats() const;

private:
    DatabaseManager() = default;
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    std::map<std::string, std::unique_ptr<IDatabase>> databases_;
    std::map<std::string, std::unique_ptr<IKVStore>> kv_stores_;
    std::map<std::string, std::shared_ptr<void>> caches_;
    mutable std::mutex mutex_;
};

// 数据库连接池
class ConnectionPool {
public:
    ConnectionPool(const std::string& db_path, size_t pool_size);
    ~ConnectionPool();

    // 获取连接
    class Connection {
    public:
        Connection(ConnectionPool* pool, IDatabase* db)
            : pool_(pool), db_(db) {}

        ~Connection() {
            if (pool_ && db_) {
                pool_->return_connection(db_);
            }
        }

        IDatabase* operator->() { return db_; }
        IDatabase& operator*() { return *db_; }

        Connection(Connection&& other) noexcept
            : pool_(other.pool_), db_(other.db_) {
            other.pool_ = nullptr;
            other.db_ = nullptr;
        }

        Connection& operator=(Connection&& other) noexcept {
            if (this != &other) {
                if (pool_ && db_) {
                    pool_->return_connection(db_);
                }
                pool_ = other.pool_;
                db_ = other.db_;
                other.pool_ = nullptr;
                other.db_ = nullptr;
            }
            return *this;
        }

        Connection(const Connection&) = delete;
        Connection& operator=(const Connection&) = delete;

    private:
        ConnectionPool* pool_;
        IDatabase* db_;
    };

    Connection acquire();
    void return_connection(IDatabase* db);

    size_t available_connections() const;
    size_t total_connections() const { return pool_size_; }

private:
    std::string db_path_;
    size_t pool_size_;
    std::vector<std::unique_ptr<IDatabase>> connections_;
    std::queue<IDatabase*> available_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

// 查询构建器
class QueryBuilder {
public:
    QueryBuilder& select(const std::vector<std::string>& columns);
    QueryBuilder& from(const std::string& table);
    QueryBuilder& where(const std::string& condition);
    QueryBuilder& and_where(const std::string& condition);
    QueryBuilder& or_where(const std::string& condition);
    QueryBuilder& join(const std::string& table, const std::string& condition);
    QueryBuilder& left_join(const std::string& table, const std::string& condition);
    QueryBuilder& order_by(const std::string& column, bool ascending = true);
    QueryBuilder& group_by(const std::string& column);
    QueryBuilder& having(const std::string& condition);
    QueryBuilder& limit(int limit);
    QueryBuilder& offset(int offset);

    // 构建查询
    std::string build() const;

    // 执行查询
    ResultSet execute(IDatabase& db) const;

    // 重置构建器
    void reset();

private:
    std::vector<std::string> select_columns_;
    std::string from_table_;
    std::vector<std::string> where_conditions_;
    std::vector<std::string> joins_;
    std::vector<std::string> order_by_clauses_;
    std::vector<std::string> group_by_columns_;
    std::string having_clause_;
    int limit_ = -1;
    int offset_ = -1;
};

// ORM基类
template<typename T>
class Model {
public:
    virtual ~Model() = default;

    // 保存到数据库
    virtual bool save(IDatabase& db) = 0;

    // 从数据库加载
    virtual bool load(IDatabase& db, int64_t id) = 0;

    // 删除
    virtual bool remove(IDatabase& db) = 0;

    // 获取表名
    virtual std::string table_name() const = 0;

    // 转换为Row
    virtual Row to_row() const = 0;

    // 从Row加载
    virtual void from_row(const Row& row) = 0;

    // 静态查询方法
    static std::vector<T> find_all(IDatabase& db, const std::string& table) {
        auto result = db.query("SELECT * FROM " + table);
        std::vector<T> models;

        for (const auto& row : result) {
            T model;
            model.from_row(row);
            models.push_back(model);
        }

        return models;
    }

    static std::optional<T> find_by_id(IDatabase& db, const std::string& table, int64_t id) {
        auto result = db.query_prepared(
            "SELECT * FROM " + table + " WHERE id = ?",
            {id});

        if (result.empty()) {
            return std::nullopt;
        }

        T model;
        model.from_row(result[0]);
        return model;
    }
};

} // namespace db
} // namespace hala
