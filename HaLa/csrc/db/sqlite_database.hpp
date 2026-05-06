#pragma once

#include "database.hpp"
#include <sqlite3.h>
#include <mutex>

namespace hala {
namespace db {

// SQLite数据库实现
class SQLiteDatabase : public IDatabase {
public:
    SQLiteDatabase();
    ~SQLiteDatabase() override;

    // IDatabase接口实现
    bool open(const std::string& path) override;
    void close() override;
    bool is_open() const override;

    bool execute(const std::string& sql) override;
    ResultSet query(const std::string& sql) override;

    int64_t execute_prepared(const std::string& sql,
                            const std::vector<DbValue>& params) override;
    ResultSet query_prepared(const std::string& sql,
                           const std::vector<DbValue>& params) override;

    void begin_transaction(IsolationLevel level) override;
    void commit() override;
    void rollback() override;
    bool in_transaction() const override;

    int64_t last_insert_rowid() const override;
    int changes() const override;
    std::string error_message() const override;

    // SQLite特定功能
    void set_busy_timeout(int ms);
    void enable_wal_mode();
    void optimize();
    void vacuum();
    void analyze();

    // 备份和恢复
    bool backup(const std::string& dest_path);
    bool restore(const std::string& src_path);

private:
    sqlite3* db_;
    mutable std::mutex mutex_;
    bool in_transaction_;
    std::string last_error_;

    void check_error(int rc, const std::string& operation);
    DbValue extract_value(sqlite3_stmt* stmt, int col);
    void bind_value(sqlite3_stmt* stmt, int idx, const DbValue& value);
};

// SQLite预编译语句包装器
class SQLiteStatement {
public:
    SQLiteStatement(sqlite3* db, const std::string& sql);
    ~SQLiteStatement();

    void bind(int idx, const DbValue& value);
    void bind(const std::vector<DbValue>& params);

    bool step();
    void reset();
    void clear_bindings();

    DbValue get_column(int idx);
    int column_count() const;
    std::string column_name(int idx) const;

    SQLiteStatement(const SQLiteStatement&) = delete;
    SQLiteStatement& operator=(const SQLiteStatement&) = delete;

private:
    sqlite3_stmt* stmt_;
    sqlite3* db_;
};

} // namespace db
} // namespace hala
