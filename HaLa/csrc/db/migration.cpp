#include "migration.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <queue>

namespace hala {
namespace db {

// MigrationManager实现
MigrationManager::MigrationManager(IDatabase& db) : db_(db) {
    ensure_migration_table();
}

void MigrationManager::register_migration(const Migration& migration) {
    migrations_.push_back(migration);
    std::sort(migrations_.begin(), migrations_.end(),
             [](const Migration& a, const Migration& b) {
                 return a.from_version < b.from_version;
             });
}

SchemaVersion MigrationManager::get_current_version() {
    auto result = db_.query(
        "SELECT major, minor, patch FROM schema_version ORDER BY id DESC LIMIT 1");

    if (result.empty()) {
        return {0, 0, 0, "Initial"};
    }

    SchemaVersion version;
    version.major = std::get<int64_t>(result[0]["major"]);
    version.minor = std::get<int64_t>(result[0]["minor"]);
    version.patch = std::get<int64_t>(result[0]["patch"]);

    return version;
}

void MigrationManager::set_current_version(const SchemaVersion& version) {
    db_.execute_prepared(
        "INSERT INTO schema_version (major, minor, patch, description, applied_at) "
        "VALUES (?, ?, ?, ?, datetime('now'))",
        {version.major, version.minor, version.patch, version.description});
}

bool MigrationManager::migrate_to(const SchemaVersion& target_version) {
    SchemaVersion current = get_current_version();

    if (current == target_version) {
        return true;
    }

    auto path = find_migration_path(current, target_version);
    if (path.empty()) {
        return false;
    }

    Transaction txn(db_);

    try {
        for (const auto& migration : path) {
            for (const auto& script : migration.up_scripts) {
                if (!db_.execute(script)) {
                    return false;
                }
            }

            if (migration.validation && !migration.validation(db_)) {
                return false;
            }

            set_current_version(migration.to_version);
            record_migration(migration.to_version, true);
        }

        txn.commit();
        return true;
    } catch (...) {
        return false;
    }
}

bool MigrationManager::migrate_to_latest() {
    if (migrations_.empty()) {
        return true;
    }

    SchemaVersion latest = migrations_.back().to_version;
    return migrate_to(latest);
}

bool MigrationManager::rollback_to(const SchemaVersion& target_version) {
    SchemaVersion current = get_current_version();

    if (current == target_version) {
        return true;
    }

    auto path = find_migration_path(current, target_version);
    if (path.empty()) {
        return false;
    }

    Transaction txn(db_);

    try {
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            for (const auto& script : it->down_scripts) {
                if (!db_.execute(script)) {
                    return false;
                }
            }

            set_current_version(it->from_version);
            record_migration(it->from_version, true);
        }

        txn.commit();
        return true;
    } catch (...) {
        return false;
    }
}

bool MigrationManager::validate_schema() {
    SchemaVersion current = get_current_version();

    for (const auto& migration : migrations_) {
        if (migration.to_version == current && migration.validation) {
            return migration.validation(db_);
        }
    }

    return true;
}

std::vector<SchemaVersion> MigrationManager::get_migration_history() {
    auto result = db_.query(
        "SELECT major, minor, patch, description FROM schema_version ORDER BY id");

    std::vector<SchemaVersion> history;
    for (const auto& row : result) {
        SchemaVersion version;
        version.major = std::get<int64_t>(row.at("major"));
        version.minor = std::get<int64_t>(row.at("minor"));
        version.patch = std::get<int64_t>(row.at("patch"));
        version.description = std::get<std::string>(row.at("description"));
        history.push_back(version);
    }

    return history;
}

std::string MigrationManager::generate_migration_script(
    const SchemaVersion& from,
    const SchemaVersion& to) {

    std::ostringstream oss;
    oss << "-- Migration from " << from.to_string()
        << " to " << to.to_string() << "\n\n";

    auto path = find_migration_path(from, to);
    for (const auto& migration : path) {
        oss << "-- " << migration.from_version.to_string()
            << " -> " << migration.to_version.to_string() << "\n";

        for (const auto& script : migration.up_scripts) {
            oss << script << ";\n";
        }
        oss << "\n";
    }

    return oss.str();
}

void MigrationManager::ensure_migration_table() {
    db_.execute(
        "CREATE TABLE IF NOT EXISTS schema_version ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  major INTEGER NOT NULL,"
        "  minor INTEGER NOT NULL,"
        "  patch INTEGER NOT NULL,"
        "  description TEXT,"
        "  applied_at TEXT NOT NULL,"
        "  success INTEGER NOT NULL DEFAULT 1"
        ")");
}

void MigrationManager::record_migration(const SchemaVersion& version, bool success) {
    db_.execute_prepared(
        "INSERT INTO migration_history (version, applied_at, success) "
        "VALUES (?, datetime('now'), ?)",
        {version.to_string(), success ? 1 : 0});
}

std::vector<Migration> MigrationManager::find_migration_path(
    const SchemaVersion& from,
    const SchemaVersion& to) {

    std::vector<Migration> path;
    SchemaVersion current = from;

    while (current < to) {
        bool found = false;
        for (const auto& migration : migrations_) {
            if (migration.from_version == current) {
                path.push_back(migration);
                current = migration.to_version;
                found = true;
                break;
            }
        }

        if (!found) {
            return {};
        }
    }

    return path;
}

// DataExporter实现
DataExporter::DataExporter(IDatabase& db) : db_(db) {}

bool DataExporter::export_to_sql(const std::string& output_path,
                                const std::vector<std::string>& tables) {
    std::ofstream file(output_path);
    if (!file) {
        return false;
    }

    auto export_tables = tables.empty() ? get_all_tables() : tables;

    for (const auto& table : export_tables) {
        auto result = db_.query("SELECT * FROM " + table);

        for (const auto& row : result) {
            file << "INSERT INTO " << table << " VALUES (";

            bool first = true;
            for (const auto& [col, value] : row) {
                if (!first) file << ", ";
                first = false;

                std::visit([&file, this](auto&& arg) {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, std::nullptr_t>) {
                        file << "NULL";
                    } else if constexpr (std::is_same_v<T, std::string>) {
                        file << "'" << escape_sql_string(arg) << "'";
                    } else {
                        file << arg;
                    }
                }, value);
            }

            file << ");\n";
        }
    }

    return true;
}

bool DataExporter::export_to_json(const std::string& output_path,
                                 const std::vector<std::string>& tables) {
    std::ofstream file(output_path);
    if (!file) {
        return false;
    }

    auto export_tables = tables.empty() ? get_all_tables() : tables;

    file << "{\n";
    bool first_table = true;

    for (const auto& table : export_tables) {
        if (!first_table) file << ",\n";
        first_table = false;

        file << "  \"" << table << "\": [\n";

        auto result = db_.query("SELECT * FROM " + table);
        bool first_row = true;

        for (const auto& row : result) {
            if (!first_row) file << ",\n";
            first_row = false;

            file << "    {";
            bool first_col = true;

            for (const auto& [col, value] : row) {
                if (!first_col) file << ", ";
                first_col = false;

                file << "\"" << col << "\": ";

                std::visit([&file, this](auto&& arg) {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, std::nullptr_t>) {
                        file << "null";
                    } else if constexpr (std::is_same_v<T, std::string>) {
                        file << "\"" << escape_json_string(arg) << "\"";
                    } else {
                        file << arg;
                    }
                }, value);
            }

            file << "}";
        }

        file << "\n  ]";
    }

    file << "\n}\n";
    return true;
}

bool DataExporter::export_to_csv(const std::string& output_dir,
                                const std::vector<std::string>& tables) {
    auto export_tables = tables.empty() ? get_all_tables() : tables;

    for (const auto& table : export_tables) {
        std::string csv_path = output_dir + "/" + table + ".csv";
        std::ofstream file(csv_path);
        if (!file) {
            return false;
        }

        auto result = db_.query("SELECT * FROM " + table);
        if (result.empty()) {
            continue;
        }

        // 写入表头
        bool first = true;
        for (const auto& [col, _] : result[0]) {
            if (!first) file << ",";
            first = false;
            file << escape_csv_field(col);
        }
        file << "\n";

        // 写入数据
        for (const auto& row : result) {
            first = true;
            for (const auto& [_, value] : row) {
                if (!first) file << ",";
                first = false;

                std::visit([&file, this](auto&& arg) {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, std::nullptr_t>) {
                        // 空字段
                    } else if constexpr (std::is_same_v<T, std::string>) {
                        file << escape_csv_field(arg);
                    } else {
                        file << arg;
                    }
                }, value);
            }
            file << "\n";
        }
    }

    return true;
}

bool DataExporter::export_schema(const std::string& output_path) {
    std::ofstream file(output_path);
    if (!file) {
        return false;
    }

    auto result = db_.query(
        "SELECT sql FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'");

    for (const auto& row : result) {
        file << std::get<std::string>(row.at("sql")) << ";\n\n";
    }

    return true;
}

std::vector<std::string> DataExporter::get_all_tables() {
    auto result = db_.query(
        "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'");

    std::vector<std::string> tables;
    for (const auto& row : result) {
        tables.push_back(std::get<std::string>(row.at("name")));
    }

    return tables;
}

std::string DataExporter::escape_sql_string(const std::string& str) {
    std::string escaped;
    for (char c : str) {
        if (c == '\'') {
            escaped += "''";
        } else {
            escaped += c;
        }
    }
    return escaped;
}

std::string DataExporter::escape_json_string(const std::string& str) {
    std::string escaped;
    for (char c : str) {
        switch (c) {
            case '"': escaped += "\\\""; break;
            case '\\': escaped += "\\\\"; break;
            case '\n': escaped += "\\n"; break;
            case '\r': escaped += "\\r"; break;
            case '\t': escaped += "\\t"; break;
            default: escaped += c;
        }
    }
    return escaped;
}

std::string DataExporter::escape_csv_field(const std::string& str) {
    if (str.find(',') != std::string::npos ||
        str.find('"') != std::string::npos ||
        str.find('\n') != std::string::npos) {
        std::string escaped = "\"";
        for (char c : str) {
            if (c == '"') {
                escaped += "\"\"";
            } else {
                escaped += c;
            }
        }
        escaped += "\"";
        return escaped;
    }
    return str;
}

// DataImporter实现
DataImporter::DataImporter(IDatabase& db)
    : db_(db), batch_size_(1000), skip_errors_(false), truncate_table_(false) {}

bool DataImporter::import_from_sql(const std::string& input_path) {
    std::ifstream file(input_path);
    if (!file) {
        return false;
    }

    std::string line;
    std::string statement;

    Transaction txn(db_);

    while (std::getline(file, line)) {
        statement += line + " ";

        if (line.find(';') != std::string::npos) {
            if (!db_.execute(statement)) {
                if (!skip_errors_) {
                    return false;
                }
            }
            statement.clear();
        }
    }

    txn.commit();
    return true;
}

bool DataImporter::bulk_import(const std::string& table_name,
                              const std::vector<Row>& rows) {
    if (rows.empty()) {
        return true;
    }

    if (truncate_table_) {
        db_.execute("DELETE FROM " + table_name);
    }

    Transaction txn(db_);

    for (size_t i = 0; i < rows.size(); i += batch_size_) {
        size_t end = std::min(i + batch_size_, rows.size());
        std::vector<Row> batch(rows.begin() + i, rows.begin() + end);

        if (!execute_batch(table_name, batch)) {
            if (!skip_errors_) {
                return false;
            }
        }
    }

    txn.commit();
    return true;
}

bool DataImporter::execute_batch(const std::string& table_name,
                                const std::vector<Row>& batch) {
    if (batch.empty()) {
        return true;
    }

    // 构建INSERT语句
    std::ostringstream oss;
    oss << "INSERT INTO " << table_name << " (";

    bool first = true;
    for (const auto& [col, _] : batch[0]) {
        if (!first) oss << ", ";
        first = false;
        oss << col;
    }

    oss << ") VALUES ";

    for (size_t i = 0; i < batch.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "(";

        first = true;
        for (const auto& [_, value] : batch[i]) {
            if (!first) oss << ", ";
            first = false;
            oss << "?";
        }

        oss << ")";
    }

    // 准备参数
    std::vector<DbValue> params;
    for (const auto& row : batch) {
        for (const auto& [_, value] : row) {
            params.push_back(value);
        }
    }

    return db_.execute_prepared(oss.str(), params) > 0;
}

// DataValidator实现
DataValidator::DataValidator(IDatabase& db) : db_(db) {}

bool DataValidator::validate_foreign_keys() {
    auto result = db_.query("PRAGMA foreign_key_check");
    return result.empty();
}

bool DataValidator::validate_data_integrity() {
    auto result = db_.query("PRAGMA integrity_check");
    return !result.empty() &&
           std::get<std::string>(result[0].begin()->second) == "ok";
}

DataValidator::ValidationReport DataValidator::generate_report() {
    ValidationReport report;
    report.passed = errors_.empty();
    report.errors = errors_;
    report.warnings = warnings_;
    return report;
}

// SchemaBuilder实现
SchemaBuilder::SchemaBuilder(IDatabase& db) : db_(db) {}

SchemaBuilder& SchemaBuilder::create_table(const std::string& table_name) {
    finalize_current_table();
    current_table_ = table_name;
    return *this;
}

SchemaBuilder& SchemaBuilder::add_column(const std::string& name,
                                        const std::string& type) {
    current_columns_.push_back(name + " " + type);
    return *this;
}

SchemaBuilder& SchemaBuilder::add_primary_key(const std::string& column) {
    current_constraints_.push_back("PRIMARY KEY (" + column + ")");
    return *this;
}

bool SchemaBuilder::execute() {
    finalize_current_table();

    Transaction txn(db_);

    for (const auto& stmt : statements_) {
        if (!db_.execute(stmt)) {
            return false;
        }
    }

    txn.commit();
    statements_.clear();
    return true;
}

std::string SchemaBuilder::get_sql() const {
    std::ostringstream oss;
    for (const auto& stmt : statements_) {
        oss << stmt << ";\n";
    }
    return oss.str();
}

void SchemaBuilder::finalize_current_table() {
    if (current_table_.empty()) {
        return;
    }

    std::ostringstream oss;
    oss << "CREATE TABLE " << current_table_ << " (";

    for (size_t i = 0; i < current_columns_.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << current_columns_[i];
    }

    for (const auto& constraint : current_constraints_) {
        oss << ", " << constraint;
    }

    oss << ")";

    statements_.push_back(oss.str());

    current_table_.clear();
    current_columns_.clear();
    current_constraints_.clear();
}

} // namespace db
} // namespace hala
