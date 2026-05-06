#include "../database.hpp"
#include "../sqlite_database.hpp"
#include "../kv_store.hpp"
#include "../leveldb_store.hpp"
#include "../cache.hpp"
#include "../serialization.hpp"
#include "../persistence.hpp"
#include "../migration.hpp"
#include "../db_manager.hpp"
#include <cassert>
#include <iostream>
#include <filesystem>

using namespace hala::db;

// 测试SQLite数据库
void test_sqlite_database() {
    std::cout << "Testing SQLite Database..." << std::endl;

    SQLiteDatabase db;
    assert(db.open(":memory:"));

    // 创建表
    assert(db.execute(
        "CREATE TABLE users ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name TEXT NOT NULL,"
        "  age INTEGER,"
        "  email TEXT UNIQUE"
        ")"));

    // 插入数据
    assert(db.execute_prepared(
        "INSERT INTO users (name, age, email) VALUES (?, ?, ?)",
        {"Alice", 30, "alice@example.com"}) > 0);

    assert(db.execute_prepared(
        "INSERT INTO users (name, age, email) VALUES (?, ?, ?)",
        {"Bob", 25, "bob@example.com"}) > 0);

    // 查询数据
    auto result = db.query("SELECT * FROM users");
    assert(result.size() == 2);
    assert(std::get<std::string>(result[0]["name"]) == "Alice");
    assert(std::get<int64_t>(result[0]["age"]) == 30);

    // 事务测试
    {
        Transaction txn(db);
        db.execute_prepared(
            "INSERT INTO users (name, age, email) VALUES (?, ?, ?)",
            {"Charlie", 35, "charlie@example.com"});
        txn.commit();
    }

    result = db.query("SELECT COUNT(*) as count FROM users");
    assert(std::get<int64_t>(result[0]["count"]) == 3);

    db.close();
    std::cout << "SQLite Database tests passed!" << std::endl;
}

// 测试LevelDB存储
void test_leveldb_store() {
    std::cout << "Testing LevelDB Store..." << std::endl;

    std::filesystem::remove_all("test_leveldb");

    LevelDBStore store;
    assert(store.open("test_leveldb"));

    // 基本操作
    assert(store.put("key1", "value1"));
    assert(store.put("key2", "value2"));
    assert(store.put("key3", "value3"));

    auto value = store.get("key1");
    assert(value.has_value());
    assert(*value == "value1");

    assert(store.exists("key2"));
    assert(!store.exists("key_nonexistent"));

    // 批量操作
    std::vector<std::pair<std::string, std::string>> batch = {
        {"batch1", "value1"},
        {"batch2", "value2"},
        {"batch3", "value3"}
    };
    assert(store.put_batch(batch));

    // 迭代
    int count = 0;
    store.iterate([&count](const std::string&, const std::string&) {
        count++;
        return true;
    });
    assert(count == 6);

    // 前缀迭代
    count = 0;
    store.iterate_prefix("batch", [&count](const std::string&, const std::string&) {
        count++;
        return true;
    });
    assert(count == 3);

    store.close();
    std::filesystem::remove_all("test_leveldb");

    std::cout << "LevelDB Store tests passed!" << std::endl;
}

// 测试缓存
void test_cache() {
    std::cout << "Testing Cache..." << std::endl;

    LRUCache<std::string, int> cache(3);

    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);

    assert(cache.get("a").value() == 1);
    assert(cache.get("b").value() == 2);
    assert(cache.get("c").value() == 3);

    // 超出容量，应该驱逐最久未使用的
    cache.put("d", 4);
    assert(!cache.contains("a"));
    assert(cache.contains("d"));

    // 访问b，使其成为最近使用
    cache.get("b");
    cache.put("e", 5);
    assert(!cache.contains("c"));
    assert(cache.contains("b"));

    std::cout << "Cache tests passed!" << std::endl;
}

// 测试序列化
class TestObject : public ISerializable {
public:
    int id;
    std::string name;
    double value;

    void serialize(SerializationBuffer& buffer) const override {
        buffer.write<int>(id);
        buffer.write(name);
        buffer.write<double>(value);
    }

    void deserialize(SerializationBuffer& buffer) override {
        id = buffer.read<int>();
        name = buffer.read_string();
        value = buffer.read<double>();
    }

    uint32_t version() const override {
        return 1;
    }
};

void test_serialization() {
    std::cout << "Testing Serialization..." << std::endl;

    TestObject obj1;
    obj1.id = 42;
    obj1.name = "Test Object";
    obj1.value = 3.14159;

    // 序列化
    auto data = ObjectSerializer::serialize(obj1);
    assert(!data.empty());

    // 反序列化
    auto obj2 = ObjectSerializer::deserialize<TestObject>(data);
    assert(obj2.id == obj1.id);
    assert(obj2.name == obj1.name);
    assert(obj2.value == obj1.value);

    std::cout << "Serialization tests passed!" << std::endl;
}

// 测试迁移
void test_migration() {
    std::cout << "Testing Migration..." << std::endl;

    SQLiteDatabase db;
    assert(db.open(":memory:"));

    MigrationManager manager(db);

    // 注册迁移
    Migration migration1;
    migration1.from_version = {0, 0, 0, "Initial"};
    migration1.to_version = {1, 0, 0, "Add users table"};
    migration1.up_scripts = {
        "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT)"
    };
    migration1.down_scripts = {
        "DROP TABLE users"
    };

    manager.register_migration(migration1);

    // 执行迁移
    assert(manager.migrate_to_latest());

    // 验证表已创建
    auto result = db.query(
        "SELECT name FROM sqlite_master WHERE type='table' AND name='users'");
    assert(!result.empty());

    db.close();
    std::cout << "Migration tests passed!" << std::endl;
}

// 测试查询构建器
void test_query_builder() {
    std::cout << "Testing Query Builder..." << std::endl;

    QueryBuilder qb;
    qb.select({"id", "name", "email"})
      .from("users")
      .where("age > 18")
      .and_where("status = 'active'")
      .order_by("name", true)
      .limit(10);

    std::string sql = qb.build();
    assert(sql.find("SELECT id, name, email") != std::string::npos);
    assert(sql.find("FROM users") != std::string::npos);
    assert(sql.find("WHERE age > 18") != std::string::npos);
    assert(sql.find("ORDER BY name ASC") != std::string::npos);
    assert(sql.find("LIMIT 10") != std::string::npos);

    std::cout << "Query Builder tests passed!" << std::endl;
}

// 测试数据库管理器
void test_database_manager() {
    std::cout << "Testing Database Manager..." << std::endl;

    auto& manager = DatabaseManager::instance();

    DatabaseConfig config;
    config.path = ":memory:";
    config.cache_size_mb = 32;

    assert(manager.open_database("test_db", config));

    auto* db = manager.get_database("test_db");
    assert(db != nullptr);
    assert(db->is_open());

    manager.close_database("test_db");

    std::cout << "Database Manager tests passed!" << std::endl;
}

int main() {
    try {
        test_sqlite_database();
        test_leveldb_store();
        test_cache();
        test_serialization();
        test_migration();
        test_query_builder();
        test_database_manager();

        std::cout << "\nAll tests passed!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << std::endl;
        return 1;
    }
}
