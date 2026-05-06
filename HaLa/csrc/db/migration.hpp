#pragma once

#include "database.hpp"
#include <string>
#include <vector>
#include <memory>
#include <functional>

namespace hala {
namespace db {

// 数据库模式版本
struct SchemaVersion {
    int major;
    int minor;
    int patch;
    std::string description;

    std::string to_string() const {
        return std::to_string(major) + "." +
               std::to_string(minor) + "." +
               std::to_string(patch);
    }

    bool operator<(const SchemaVersion& other) const {
        if (major != other.major) return major < other.major;
        if (minor != other.minor) return minor < other.minor;
        return patch < other.patch;
    }

    bool operator==(const SchemaVersion& other) const {
        return major == other.major &&
               minor == other.minor &&
               patch == other.patch;
    }
};

// 迁移脚本
struct Migration {
    SchemaVersion from_version;
    SchemaVersion to_version;
    std::vector<std::string> up_scripts;
    std::vector<std::string> down_scripts;
    std::function<bool(IDatabase&)> validation;
};

// 数据库迁移管理器
class MigrationManager {
public:
    explicit MigrationManager(IDatabase& db);

    // 注册迁移
    void register_migration(const Migration& migration);

    // 获取当前版本
    SchemaVersion get_current_version();

    // 设置当前版本
    void set_current_version(const SchemaVersion& version);

    // 迁移到指定版本
    bool migrate_to(const SchemaVersion& target_version);

    // 迁移到最新版本
    bool migrate_to_latest();

    // 回滚到指定版本
    bool rollback_to(const SchemaVersion& target_version);

    // 验证数据库模式
    bool validate_schema();

    // 获取迁移历史
    std::vector<SchemaVersion> get_migration_history();

    // 生成迁移脚本
    std::string generate_migration_script(const SchemaVersion& from,
                                          const SchemaVersion& to);

private:
    IDatabase& db_;
    std::vector<Migration> migrations_;

    void ensure_migration_table();
    void record_migration(const SchemaVersion& version, bool success);
    std::vector<Migration> find_migration_path(const SchemaVersion& from,
                                               const SchemaVersion& to);
};

// 数据导入导出
class DataExporter {
public:
    explicit DataExporter(IDatabase& db);

    // 导出到SQL
    bool export_to_sql(const std::string& output_path,
                      const std::vector<std::string>& tables = {});

    // 导出到JSON
    bool export_to_json(const std::string& output_path,
                       const std::vector<std::string>& tables = {});

    // 导出到CSV
    bool export_to_csv(const std::string& output_dir,
                      const std::vector<std::string>& tables = {});

    // 导出模式
    bool export_schema(const std::string& output_path);

private:
    IDatabase& db_;

    std::vector<std::string> get_all_tables();
    std::string escape_sql_string(const std::string& str);
    std::string escape_json_string(const std::string& str);
    std::string escape_csv_field(const std::string& str);
};

class DataImporter {
public:
    explicit DataImporter(IDatabase& db);

    // 从SQL导入
    bool import_from_sql(const std::string& input_path);

    // 从JSON导入
    bool import_from_json(const std::string& input_path);

    // 从CSV导入
    bool import_from_csv(const std::string& table_name,
                        const std::string& csv_path);

    // 批量导入
    bool bulk_import(const std::string& table_name,
                    const std::vector<Row>& rows);

    // 设置导入选项
    void set_batch_size(size_t size) { batch_size_ = size; }
    void set_skip_errors(bool skip) { skip_errors_ = skip; }
    void set_truncate_table(bool truncate) { truncate_table_ = truncate; }

private:
    IDatabase& db_;
    size_t batch_size_;
    bool skip_errors_;
    bool truncate_table_;

    bool execute_batch(const std::string& table_name,
                      const std::vector<Row>& batch);
};

// 数据验证器
class DataValidator {
public:
    explicit DataValidator(IDatabase& db);

    // 验证表结构
    bool validate_table_structure(const std::string& table_name,
                                 const std::vector<std::string>& expected_columns);

    // 验证外键约束
    bool validate_foreign_keys();

    // 验证数据完整性
    bool validate_data_integrity();

    // 检查重复数据
    std::vector<std::string> find_duplicates(const std::string& table_name,
                                            const std::vector<std::string>& columns);

    // 检查空值
    std::vector<std::string> find_null_values(const std::string& table_name,
                                             const std::vector<std::string>& columns);

    // 验证数据范围
    bool validate_data_range(const std::string& table_name,
                           const std::string& column,
                           const DbValue& min_value,
                           const DbValue& max_value);

    // 生成验证报告
    struct ValidationReport {
        bool passed;
        std::vector<std::string> errors;
        std::vector<std::string> warnings;
    };

    ValidationReport generate_report();

private:
    IDatabase& db_;
    std::vector<std::string> errors_;
    std::vector<std::string> warnings_;
};

// 数据库模式构建器
class SchemaBuilder {
public:
    explicit SchemaBuilder(IDatabase& db);

    // 创建表
    SchemaBuilder& create_table(const std::string& table_name);

    // 添加列
    SchemaBuilder& add_column(const std::string& name, const std::string& type);
    SchemaBuilder& add_primary_key(const std::string& column);
    SchemaBuilder& add_foreign_key(const std::string& column,
                                  const std::string& ref_table,
                                  const std::string& ref_column);
    SchemaBuilder& add_index(const std::string& name,
                           const std::vector<std::string>& columns);
    SchemaBuilder& add_unique_constraint(const std::vector<std::string>& columns);

    // 修改表
    SchemaBuilder& alter_table(const std::string& table_name);
    SchemaBuilder& rename_column(const std::string& old_name,
                                const std::string& new_name);
    SchemaBuilder& modify_column(const std::string& name,
                                const std::string& new_type);
    SchemaBuilder& drop_column(const std::string& name);

    // 删除表
    SchemaBuilder& drop_table(const std::string& table_name);

    // 执行构建
    bool execute();

    // 获取生成的SQL
    std::string get_sql() const;

private:
    IDatabase& db_;
    std::vector<std::string> statements_;
    std::string current_table_;
    std::vector<std::string> current_columns_;
    std::vector<std::string> current_constraints_;

    void finalize_current_table();
};

} // namespace db
} // namespace hala
