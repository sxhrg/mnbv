#include "sqlite_database.hpp"
#include <stdexcept>
#include <sstream>

namespace hala {
namespace db {

SQLiteDatabase::SQLiteDatabase()
    : db_(nullptr), in_transaction_(false) {}

SQLiteDatabase::~SQLiteDatabase() {
    close();
}

bool SQLiteDatabase::open(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (db_) {
        close();
    }

    int rc = sqlite3_open(path.c_str(), &db_);
    if (rc != SQLITE_OK) {
        last_error_ = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        db_ = nullptr;
        return false;
    }

    // 启用外键约束
    execute("PRAGMA foreign_keys = ON");

    return true;
}

void SQLiteDatabase::close() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
        in_transaction_ = false;
    }
}

bool SQLiteDatabase::is_open() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return db_ != nullptr;
}

bool SQLiteDatabase::execute(const std::string& sql) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        throw DatabaseError("Database not open");
    }

    char* err_msg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err_msg);

    if (rc != SQLITE_OK) {
        last_error_ = err_msg ? err_msg : "Unknown error";
        sqlite3_free(err_msg);
        return false;
    }

    return true;
}

ResultSet SQLiteDatabase::query(const std::string& sql) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        throw DatabaseError("Database not open");
    }

    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr);
    check_error(rc, "prepare");

    ResultSet results;

    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        Row row;
        int col_count = sqlite3_column_count(stmt);

        for (int i = 0; i < col_count; ++i) {
            std::string col_name = sqlite3_column_name(stmt, i);
            row[col_name] = extract_value(stmt, i);
        }

        results.push_back(std::move(row));
    }

    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        check_error(rc, "step");
    }

    return results;
}

int64_t SQLiteDatabase::execute_prepared(const std::string& sql,
                                         const std::vector<DbValue>& params) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        throw DatabaseError("Database not open");
    }

    SQLiteStatement stmt(db_, sql);
    stmt.bind(params);

    if (!stmt.step()) {
        throw DatabaseError("Failed to execute statement");
    }

    return changes();
}

ResultSet SQLiteDatabase::query_prepared(const std::string& sql,
                                        const std::vector<DbValue>& params) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        throw DatabaseError("Database not open");
    }

    SQLiteStatement stmt(db_, sql);
    stmt.bind(params);

    ResultSet results;

    while (stmt.step()) {
        Row row;
        int col_count = stmt.column_count();

        for (int i = 0; i < col_count; ++i) {
            std::string col_name = stmt.column_name(i);
            row[col_name] = stmt.get_column(i);
        }

        results.push_back(std::move(row));
    }

    return results;
}

void SQLiteDatabase::begin_transaction(IsolationLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (in_transaction_) {
        throw DatabaseError("Transaction already in progress");
    }

    std::string sql;
    switch (level) {
        case IsolationLevel::READ_UNCOMMITTED:
            sql = "BEGIN DEFERRED TRANSACTION";
            break;
        case IsolationLevel::READ_COMMITTED:
            sql = "BEGIN DEFERRED TRANSACTION";
            break;
        case IsolationLevel::REPEATABLE_READ:
            sql = "BEGIN IMMEDIATE TRANSACTION";
            break;
        case IsolationLevel::SERIALIZABLE:
            sql = "BEGIN EXCLUSIVE TRANSACTION";
            break;
    }

    char* err_msg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err_msg);

    if (rc != SQLITE_OK) {
        last_error_ = err_msg ? err_msg : "Unknown error";
        sqlite3_free(err_msg);
        throw DatabaseError("Failed to begin transaction: " + last_error_);
    }

    in_transaction_ = true;
}

void SQLiteDatabase::commit() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!in_transaction_) {
        throw DatabaseError("No transaction in progress");
    }

    char* err_msg = nullptr;
    int rc = sqlite3_exec(db_, "COMMIT", nullptr, nullptr, &err_msg);

    if (rc != SQLITE_OK) {
        last_error_ = err_msg ? err_msg : "Unknown error";
        sqlite3_free(err_msg);
        throw DatabaseError("Failed to commit transaction: " + last_error_);
    }

    in_transaction_ = false;
}

void SQLiteDatabase::rollback() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!in_transaction_) {
        return;
    }

    sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
    in_transaction_ = false;
}

bool SQLiteDatabase::in_transaction() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return in_transaction_;
}

int64_t SQLiteDatabase::last_insert_rowid() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sqlite3_last_insert_rowid(db_);
}

int SQLiteDatabase::changes() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sqlite3_changes(db_);
}

std::string SQLiteDatabase::error_message() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_error_;
}

void SQLiteDatabase::set_busy_timeout(int ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (db_) {
        sqlite3_busy_timeout(db_, ms);
    }
}

void SQLiteDatabase::enable_wal_mode() {
    execute("PRAGMA journal_mode=WAL");
}

void SQLiteDatabase::optimize() {
    execute("PRAGMA optimize");
}

void SQLiteDatabase::vacuum() {
    execute("VACUUM");
}

void SQLiteDatabase::analyze() {
    execute("ANALYZE");
}

bool SQLiteDatabase::backup(const std::string& dest_path) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return false;
    }

    sqlite3* dest_db;
    int rc = sqlite3_open(dest_path.c_str(), &dest_db);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_backup* backup = sqlite3_backup_init(dest_db, "main", db_, "main");
    if (backup) {
        sqlite3_backup_step(backup, -1);
        sqlite3_backup_finish(backup);
    }

    rc = sqlite3_errcode(dest_db);
    sqlite3_close(dest_db);

    return rc == SQLITE_OK;
}

bool SQLiteDatabase::restore(const std::string& src_path) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!db_) {
        return false;
    }

    sqlite3* src_db;
    int rc = sqlite3_open(src_path.c_str(), &src_db);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_backup* backup = sqlite3_backup_init(db_, "main", src_db, "main");
    if (backup) {
        sqlite3_backup_step(backup, -1);
        sqlite3_backup_finish(backup);
    }

    rc = sqlite3_errcode(db_);
    sqlite3_close(src_db);

    return rc == SQLITE_OK;
}

void SQLiteDatabase::check_error(int rc, const std::string& operation) {
    if (rc != SQLITE_OK && rc != SQLITE_ROW && rc != SQLITE_DONE) {
        last_error_ = sqlite3_errmsg(db_);
        throw DatabaseError(operation + " failed: " + last_error_);
    }
}

DbValue SQLiteDatabase::extract_value(sqlite3_stmt* stmt, int col) {
    int type = sqlite3_column_type(stmt, col);

    switch (type) {
        case SQLITE_NULL:
            return nullptr;
        case SQLITE_INTEGER:
            return sqlite3_column_int64(stmt, col);
        case SQLITE_FLOAT:
            return sqlite3_column_double(stmt, col);
        case SQLITE_TEXT: {
            const char* text = reinterpret_cast<const char*>(
                sqlite3_column_text(stmt, col));
            return std::string(text ? text : "");
        }
        case SQLITE_BLOB: {
            const uint8_t* blob = reinterpret_cast<const uint8_t*>(
                sqlite3_column_blob(stmt, col));
            int size = sqlite3_column_bytes(stmt, col);
            return std::vector<uint8_t>(blob, blob + size);
        }
        default:
            return nullptr;
    }
}

void SQLiteDatabase::bind_value(sqlite3_stmt* stmt, int idx, const DbValue& value) {
    std::visit([stmt, idx](auto&& arg) {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, std::nullptr_t>) {
            sqlite3_bind_null(stmt, idx);
        } else if constexpr (std::is_same_v<T, int64_t>) {
            sqlite3_bind_int64(stmt, idx, arg);
        } else if constexpr (std::is_same_v<T, double>) {
            sqlite3_bind_double(stmt, idx, arg);
        } else if constexpr (std::is_same_v<T, std::string>) {
            sqlite3_bind_text(stmt, idx, arg.c_str(), -1, SQLITE_TRANSIENT);
        } else if constexpr (std::is_same_v<T, std::vector<uint8_t>>) {
            sqlite3_bind_blob(stmt, idx, arg.data(), arg.size(), SQLITE_TRANSIENT);
        }
    }, value);
}

// SQLiteStatement实现
SQLiteStatement::SQLiteStatement(sqlite3* db, const std::string& sql)
    : stmt_(nullptr), db_(db) {
    int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt_, nullptr);
    if (rc != SQLITE_OK) {
        throw DatabaseError("Failed to prepare statement: " +
                          std::string(sqlite3_errmsg(db_)));
    }
}

SQLiteStatement::~SQLiteStatement() {
    if (stmt_) {
        sqlite3_finalize(stmt_);
    }
}

void SQLiteStatement::bind(int idx, const DbValue& value) {
    std::visit([this, idx](auto&& arg) {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, std::nullptr_t>) {
            sqlite3_bind_null(stmt_, idx);
        } else if constexpr (std::is_same_v<T, int64_t>) {
            sqlite3_bind_int64(stmt_, idx, arg);
        } else if constexpr (std::is_same_v<T, double>) {
            sqlite3_bind_double(stmt_, idx, arg);
        } else if constexpr (std::is_same_v<T, std::string>) {
            sqlite3_bind_text(stmt_, idx, arg.c_str(), -1, SQLITE_TRANSIENT);
        } else if constexpr (std::is_same_v<T, std::vector<uint8_t>>) {
            sqlite3_bind_blob(stmt_, idx, arg.data(), arg.size(), SQLITE_TRANSIENT);
        }
    }, value);
}

void SQLiteStatement::bind(const std::vector<DbValue>& params) {
    for (size_t i = 0; i < params.size(); ++i) {
        bind(i + 1, params[i]);
    }
}

bool SQLiteStatement::step() {
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) {
        return true;
    } else if (rc == SQLITE_DONE) {
        return false;
    } else {
        throw DatabaseError("Step failed: " + std::string(sqlite3_errmsg(db_)));
    }
}

void SQLiteStatement::reset() {
    sqlite3_reset(stmt_);
}

void SQLiteStatement::clear_bindings() {
    sqlite3_clear_bindings(stmt_);
}

DbValue SQLiteStatement::get_column(int idx) {
    int type = sqlite3_column_type(stmt_, idx);

    switch (type) {
        case SQLITE_NULL:
            return nullptr;
        case SQLITE_INTEGER:
            return sqlite3_column_int64(stmt_, idx);
        case SQLITE_FLOAT:
            return sqlite3_column_double(stmt_, idx);
        case SQLITE_TEXT: {
            const char* text = reinterpret_cast<const char*>(
                sqlite3_column_text(stmt_, idx));
            return std::string(text ? text : "");
        }
        case SQLITE_BLOB: {
            const uint8_t* blob = reinterpret_cast<const uint8_t*>(
                sqlite3_column_blob(stmt_, idx));
            int size = sqlite3_column_bytes(stmt_, idx);
            return std::vector<uint8_t>(blob, blob + size);
        }
        default:
            return nullptr;
    }
}

int SQLiteStatement::column_count() const {
    return sqlite3_column_count(stmt_);
}

std::string SQLiteStatement::column_name(int idx) const {
    const char* name = sqlite3_column_name(stmt_, idx);
    return name ? name : "";
}

} // namespace db
} // namespace hala
