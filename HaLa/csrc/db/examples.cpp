/*
 * HaLa数据库和持久化层示例
 *
 * 演示如何使用数据库、缓存、序列化和持久化功能
 */

#include <hala/db/sqlite_database.hpp>
#include <hala/db/leveldb_store.hpp>
#include <hala/db/cache.hpp>
#include <hala/db/serialization.hpp>
#include <hala/db/persistence.hpp>
#include <hala/db/migration.hpp>
#include <hala/db/db_manager.hpp>
#include <iostream>
#include <memory>

using namespace hala::db;

// 示例：用户对象
class User : public ISerializable {
public:
    int64_t id;
    std::string name;
    std::string email;
    int age;

    void serialize(SerializationBuffer& buffer) const override {
        buffer.write<int64_t>(id);
        buffer.write(name);
        buffer.write(email);
        buffer.write<int>(age);
    }

    void deserialize(SerializationBuffer& buffer) override {
        id = buffer.read<int64_t>();
        name = buffer.read_string();
        email = buffer.read_string();
        age = buffer.read<int>();
    }

    uint32_t version() const override {
        return 1;
    }
};

// 示例1：基本数据库操作
void example_basic_database() {
    std::cout << "=== Example 1: Basic Database Operations ===" << std::endl;

    SQLiteDatabase db;
    db.open("example.db");

    // 创建表
    db.execute(
        "CREATE TABLE IF NOT EXISTS users ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name TEXT NOT NULL,"
        "  email TEXT UNIQUE,"
        "  age INTEGER"
        ")");

    // 插入数据
    db.execute_prepared(
        "INSERT INTO users (name, email, age) VALUES (?, ?, ?)",
        {"Alice", "alice@example.com", 30});

    db.execute_prepared(
        "INSERT INTO users (name, email, age) VALUES (?, ?, ?)",
        {"Bob", "bob@example.com", 25});

    // 查询数据
    auto result = db.query("SELECT * FROM users");
    for (const auto& row : result) {
        std::cout << "User: " << std::get<std::string>(row.at("name"))
                  << ", Age: " << std::get<int64_t>(row.at("age")) << std::endl;
    }

    db.close();
}

// 示例2：事务处理
void example_transactions() {
    std::cout << "\n=== Example 2: Transactions ===" << std::endl;

    SQLiteDatabase db;
    db.open("example.db");

    try {
        Transaction txn(db);

        db.execute_prepared(
            "UPDATE users SET age = age + 1 WHERE name = ?",
            {"Alice"});

        db.execute_prepared(
            "UPDATE users SET age = age + 1 WHERE name = ?",
            {"Bob"});

        txn.commit();
        std::cout << "Transaction committed successfully" << std::endl;
    } catch (const std::exception& e) {
        std::cout << "Transaction failed: " << e.what() << std::endl;
    }

    db.close();
}

// 示例3：键值存储
void example_kv_store() {
    std::cout << "\n=== Example 3: Key-Value Store ===" << std::endl;

    LevelDBStore store;
    store.open("example_store");

    // 存储配置
    store.put("config:app_name", "HaLa");
    store.put("config:version", "1.0.0");
    store.put("config:debug", "true");

    // 读取配置
    auto app_name = store.get("config:app_name");
    if (app_name) {
        std::cout << "App Name: " << *app_name << std::endl;
    }

    // 迭代所有配置
    std::cout << "All configurations:" << std::endl;
    store.iterate_prefix("config:", [](const std::string& key, const std::string& value) {
        std::cout << "  " << key << " = " << value << std::endl;
        return true;
    });

    store.close();
}

// 示例4：缓存使用
void example_cache() {
    std::cout << "\n=== Example 4: Cache Usage ===" << std::endl;

    // 创建LRU缓存
    LRUCache<std::string, std::string> cache(3);

    // 设置驱逐回调
    cache.set_eviction_callback([](const std::string& key, const std::string& value, bool dirty) {
        std::cout << "Evicting: " << key << " (dirty=" << dirty << ")" << std::endl;
    });

    // 添加数据
    cache.put("user:1", "Alice");
    cache.put("user:2", "Bob");
    cache.put("user:3", "Charlie");

    // 访问数据
    auto user = cache.get("user:1");
    if (user) {
        std::cout << "Found in cache: " << *user << std::endl;
    }

    // 添加新数据会驱逐最久未使用的
    cache.put("user:4", "David");

    // 获取统计信息
    auto stats = cache.get_stats();
    std::cout << "Cache stats - Hits: " << stats.hits
              << ", Misses: " << stats.misses
              << ", Evictions: " << stats.evictions << std::endl;
}

// 示例5：对象序列化
void example_serialization() {
    std::cout << "\n=== Example 5: Object Serialization ===" << std::endl;

    // 创建用户对象
    User user;
    user.id = 1;
    user.name = "Alice";
    user.email = "alice@example.com";
    user.age = 30;

    // 序列化
    auto data = ObjectSerializer::serialize(user);
    std::cout << "Serialized size: " << data.size() << " bytes" << std::endl;

    // 反序列化
    auto user2 = ObjectSerializer::deserialize<User>(data);
    std::cout << "Deserialized: " << user2.name << ", " << user2.email << std::endl;
}

// 示例6：持久化对象管理
void example_persistent_objects() {
    std::cout << "\n=== Example 6: Persistent Object Manager ===" << std::endl;

    LevelDBStore store;
    store.open("example_store");

    PersistentObjectManager<User> manager(store, "users:");

    // 保存用户
    User user;
    user.id = 1;
    user.name = "Alice";
    user.email = "alice@example.com";
    user.age = 30;

    manager.save("alice", user);
    std::cout << "User saved" << std::endl;

    // 加载用户
    auto loaded = manager.load("alice");
    if (loaded) {
        std::cout << "User loaded: " << loaded->name << std::endl;
    }

    // 列出所有键
    auto keys = manager.list_keys();
    std::cout << "Stored users: " << keys.size() << std::endl;

    store.close();
}

// 示例7：版本化对象存储
void example_versioned_storage() {
    std::cout << "\n=== Example 7: Versioned Object Store ===" << std::endl;

    LevelDBStore store;
    store.open("example_store");

    VersionedObjectStore<User> versioned(store, "versioned:");

    User user;
    user.id = 1;
    user.name = "Alice";
    user.email = "alice@example.com";
    user.age = 30;

    // 保存多个版本
    uint32_t v1 = versioned.save_version("user1", user);
    std::cout << "Saved version: " << v1 << std::endl;

    user.age = 31;
    uint32_t v2 = versioned.save_version("user1", user);
    std::cout << "Saved version: " << v2 << std::endl;

    user.age = 32;
    uint32_t v3 = versioned.save_version("user1", user);
    std::cout << "Saved version: " << v3 << std::endl;

    // 加载特定版本
    auto old_version = versioned.load_version("user1", v1);
    if (old_version) {
        std::cout << "Version " << v1 << " age: " << old_version->age << std::endl;
    }

    // 加载最新版本
    auto latest = versioned.load_latest("user1");
    if (latest) {
        std::cout << "Latest version age: " << latest->age << std::endl;
    }

    // 获取版本历史
    auto versions = versioned.get_versions("user1");
    std::cout << "Total versions: " << versions.size() << std::endl;

    store.close();
}

// 示例8：查询构建器
void example_query_builder() {
    std::cout << "\n=== Example 8: Query Builder ===" << std::endl;

    SQLiteDatabase db;
    db.open("example.db");

    QueryBuilder qb;
    auto result = qb.select({"name", "email", "age"})
                    .from("users")
                    .where("age >= 25")
                    .order_by("age", false)
                    .limit(10)
                    .execute(db);

    std::cout << "Query results:" << std::endl;
    for (const auto& row : result) {
        std::cout << "  " << std::get<std::string>(row.at("name"))
                  << " (" << std::get<int64_t>(row.at("age")) << ")" << std::endl;
    }

    db.close();
}

// 示例9：数据库管理器
void example_database_manager() {
    std::cout << "\n=== Example 9: Database Manager ===" << std::endl;

    auto& manager = DatabaseManager::instance();

    // 配置数据库
    DatabaseConfig config;
    config.path = "managed.db";
    config.cache_size_mb = 64;
    config.enable_wal = true;

    // 打开数据库
    manager.open_database("main", config);

    // 获取数据库
    auto* db = manager.get_database("main");
    if (db) {
        std::cout << "Database opened successfully" << std::endl;
    }

    // 打开键值存储
    manager.open_kv_store("cache", "cache_store");
    auto* store = manager.get_kv_store("cache");
    if (store) {
        std::cout << "KV store opened successfully" << std::endl;
    }

    // 获取统计信息
    auto stats = manager.get_stats();
    std::cout << "Active databases: " << stats.active_databases << std::endl;
    std::cout << "Active KV stores: " << stats.active_kv_stores << std::endl;

    // 清理
    manager.close_all();
}

int main() {
    try {
        example_basic_database();
        example_transactions();
        example_kv_store();
        example_cache();
        example_serialization();
        example_persistent_objects();
        example_versioned_storage();
        example_query_builder();
        example_database_manager();

        std::cout << "\n=== All examples completed successfully ===" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
