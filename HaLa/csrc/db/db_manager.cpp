#include "db_manager.hpp"
#include "sqlite_database.hpp"
#include "leveldb_store.hpp"

namespace hala {
namespace db {

// DatabaseManager实现
DatabaseManager& DatabaseManager::instance() {
    static DatabaseManager instance;
    return instance;
}

DatabaseManager::~DatabaseManager() {
    close_all();
}

bool DatabaseManager::open_database(const std::string& name, const DatabaseConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = databases_.find(name);
    if (it != databases_.end()) {
        return true;
    }

    auto db = std::make_unique<SQLiteDatabase>();
    if (!db->open(config.path)) {
        return false;
    }

    // 应用配置
    if (config.enable_wal) {
        db->enable_wal_mode();
    }

    db->set_busy_timeout(5000);

    databases_[name] = std::move(db);
    return true;
}

void DatabaseManager::close_database(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = databases_.find(name);
    if (it != databases_.end()) {
        it->second->close();
        databases_.erase(it);
    }
}

IDatabase* DatabaseManager::get_database(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = databases_.find(name);
    if (it != databases_.end()) {
        return it->second.get();
    }

    return nullptr;
}

bool DatabaseManager::open_kv_store(const std::string& name, const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = kv_stores_.find(name);
    if (it != kv_stores_.end()) {
        return true;
    }

    auto store = std::make_unique<LevelDBStore>();
    if (!store->open(path)) {
        return false;
    }

    // 配置LevelDB
    store->set_cache_size(64);
    store->set_write_buffer_size(16);
    store->enable_compression(true);
    store->enable_bloom_filter(10);

    kv_stores_[name] = std::move(store);
    return true;
}

void DatabaseManager::close_kv_store(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = kv_stores_.find(name);
    if (it != kv_stores_.end()) {
        it->second->close();
        kv_stores_.erase(it);
    }
}

IKVStore* DatabaseManager::get_kv_store(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = kv_stores_.find(name);
    if (it != kv_stores_.end()) {
        return it->second.get();
    }

    return nullptr;
}

void DatabaseManager::close_all() {
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto& [name, db] : databases_) {
        db->close();
    }
    databases_.clear();

    for (auto& [name, store] : kv_stores_) {
        store->close();
    }
    kv_stores_.clear();

    caches_.clear();
}

DatabaseManager::Stats DatabaseManager::get_stats() const {
    std::lock_guard<std::mutex> lock(mutex_);

    Stats stats;
    stats.active_databases = databases_.size();
    stats.active_kv_stores = kv_stores_.size();
    stats.active_caches = caches_.size();
    stats.total_cache_size = 0;

    return stats;
}

// ConnectionPool实现
ConnectionPool::ConnectionPool(const std::string& db_path, size_t pool_size)
    : db_path_(db_path), pool_size_(pool_size) {

    for (size_t i = 0; i < pool_size_; ++i) {
        auto db = std::make_unique<SQLiteDatabase>();
        if (db->open(db_path_)) {
            available_.push(db.get());
            connections_.push_back(std::move(db));
        }
    }
}

ConnectionPool::~ConnectionPool() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& conn : connections_) {
        conn->close();
    }
}

ConnectionPool::Connection ConnectionPool::acquire() {
    std::unique_lock<std::mutex> lock(mutex_);

    cv_.wait(lock, [this] { return !available_.empty(); });

    IDatabase* db = available_.front();
    available_.pop();

    return Connection(this, db);
}

void ConnectionPool::return_connection(IDatabase* db) {
    std::lock_guard<std::mutex> lock(mutex_);
    available_.push(db);
    cv_.notify_one();
}

size_t ConnectionPool::available_connections() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return available_.size();
}

// QueryBuilder实现
QueryBuilder& QueryBuilder::select(const std::vector<std::string>& columns) {
    select_columns_ = columns;
    return *this;
}

QueryBuilder& QueryBuilder::from(const std::string& table) {
    from_table_ = table;
    return *this;
}

QueryBuilder& QueryBuilder::where(const std::string& condition) {
    where_conditions_.clear();
    where_conditions_.push_back(condition);
    return *this;
}

QueryBuilder& QueryBuilder::and_where(const std::string& condition) {
    if (!where_conditions_.empty()) {
        where_conditions_.push_back("AND " + condition);
    } else {
        where_conditions_.push_back(condition);
    }
    return *this;
}

QueryBuilder& QueryBuilder::or_where(const std::string& condition) {
    if (!where_conditions_.empty()) {
        where_conditions_.push_back("OR " + condition);
    } else {
        where_conditions_.push_back(condition);
    }
    return *this;
}

QueryBuilder& QueryBuilder::join(const std::string& table, const std::string& condition) {
    joins_.push_back("JOIN " + table + " ON " + condition);
    return *this;
}

QueryBuilder& QueryBuilder::left_join(const std::string& table, const std::string& condition) {
    joins_.push_back("LEFT JOIN " + table + " ON " + condition);
    return *this;
}

QueryBuilder& QueryBuilder::order_by(const std::string& column, bool ascending) {
    order_by_clauses_.push_back(column + (ascending ? " ASC" : " DESC"));
    return *this;
}

QueryBuilder& QueryBuilder::group_by(const std::string& column) {
    group_by_columns_.push_back(column);
    return *this;
}

QueryBuilder& QueryBuilder::having(const std::string& condition) {
    having_clause_ = condition;
    return *this;
}

QueryBuilder& QueryBuilder::limit(int limit) {
    limit_ = limit;
    return *this;
}

QueryBuilder& QueryBuilder::offset(int offset) {
    offset_ = offset;
    return *this;
}

std::string QueryBuilder::build() const {
    std::ostringstream oss;

    // SELECT
    oss << "SELECT ";
    if (select_columns_.empty()) {
        oss << "*";
    } else {
        for (size_t i = 0; i < select_columns_.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << select_columns_[i];
        }
    }

    // FROM
    if (!from_table_.empty()) {
        oss << " FROM " << from_table_;
    }

    // JOINs
    for (const auto& join : joins_) {
        oss << " " << join;
    }

    // WHERE
    if (!where_conditions_.empty()) {
        oss << " WHERE ";
        for (size_t i = 0; i < where_conditions_.size(); ++i) {
            if (i > 0) oss << " ";
            oss << where_conditions_[i];
        }
    }

    // GROUP BY
    if (!group_by_columns_.empty()) {
        oss << " GROUP BY ";
        for (size_t i = 0; i < group_by_columns_.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << group_by_columns_[i];
        }
    }

    // HAVING
    if (!having_clause_.empty()) {
        oss << " HAVING " << having_clause_;
    }

    // ORDER BY
    if (!order_by_clauses_.empty()) {
        oss << " ORDER BY ";
        for (size_t i = 0; i < order_by_clauses_.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << order_by_clauses_[i];
        }
    }

    // LIMIT
    if (limit_ > 0) {
        oss << " LIMIT " << limit_;
    }

    // OFFSET
    if (offset_ > 0) {
        oss << " OFFSET " << offset_;
    }

    return oss.str();
}

ResultSet QueryBuilder::execute(IDatabase& db) const {
    return db.query(build());
}

void QueryBuilder::reset() {
    select_columns_.clear();
    from_table_.clear();
    where_conditions_.clear();
    joins_.clear();
    order_by_clauses_.clear();
    group_by_columns_.clear();
    having_clause_.clear();
    limit_ = -1;
    offset_ = -1;
}

} // namespace db
} // namespace hala
