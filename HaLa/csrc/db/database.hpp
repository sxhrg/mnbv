#pragma once

#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <optional>
#include <variant>
#include <map>

namespace hala {
namespace db {

// 数据库值类型
using DbValue = std::variant<
    std::nullptr_t,
    int64_t,
    double,
    std::string,
    std::vector<uint8_t>
>;

// 查询结果行
using Row = std::map<std::string, DbValue>;

// 查询结果集
using ResultSet = std::vector<Row>;

// 数据库错误
class DatabaseError : public std::runtime_error {
public:
    explicit DatabaseError(const std::string& msg) : std::runtime_error(msg) {}
};

// 事务隔离级别
enum class IsolationLevel {
    READ_UNCOMMITTED,
    READ_COMMITTED,
    REPEATABLE_READ,
    SERIALIZABLE
};

// 数据库接口
class IDatabase {
public:
    virtual ~IDatabase() = default;

    // 连接管理
    virtual bool open(const std::string& path) = 0;
    virtual void close() = 0;
    virtual bool is_open() const = 0;

    // 执行SQL
    virtual bool execute(const std::string& sql) = 0;
    virtual ResultSet query(const std::string& sql) = 0;

    // 预编译语句
    virtual int64_t execute_prepared(const std::string& sql,
                                     const std::vector<DbValue>& params) = 0;
    virtual ResultSet query_prepared(const std::string& sql,
                                    const std::vector<DbValue>& params) = 0;

    // 事务管理
    virtual void begin_transaction(IsolationLevel level = IsolationLevel::READ_COMMITTED) = 0;
    virtual void commit() = 0;
    virtual void rollback() = 0;
    virtual bool in_transaction() const = 0;

    // 工具方法
    virtual int64_t last_insert_rowid() const = 0;
    virtual int changes() const = 0;
    virtual std::string error_message() const = 0;
};

// 事务RAII包装器
class Transaction {
public:
    explicit Transaction(IDatabase& db,
                        IsolationLevel level = IsolationLevel::READ_COMMITTED)
        : db_(db), committed_(false) {
        db_.begin_transaction(level);
    }

    ~Transaction() {
        if (!committed_) {
            try {
                db_.rollback();
            } catch (...) {}
        }
    }

    void commit() {
        db_.commit();
        committed_ = true;
    }

    void rollback() {
        db_.rollback();
        committed_ = true;
    }

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

private:
    IDatabase& db_;
    bool committed_;
};

} // namespace db
} // namespace hala
