# HaLa数据库和持久化层

## 概述

HaLa数据库模块提供了完整的数据库和持久化解决方案，支持关系型数据库（SQLite）和键值存储（LevelDB），以及高性能缓存、对象序列化、数据迁移等功能。

## 特性

### 嵌入式数据库
- **SQLite集成**: 完整的关系型数据库支持
- **LevelDB集成**: 高性能键值存储
- **事务支持**: ACID保证，多种隔离级别
- **连接池**: 高效的数据库连接管理
- **WAL模式**: 提高并发性能

### 缓存系统
- **LRU缓存**: 最近最少使用策略
- **写回缓存**: 延迟写入优化
- **分层缓存**: L1/L2多级缓存
- **缓存统计**: 命中率、驱逐次数等

### 对象持久化
- **序列化/反序列化**: 自动对象转换
- **版本管理**: 多版本对象存储
- **增量保存**: 差异化存储
- **检查点**: 快照和恢复

### 数据迁移
- **模式版本管理**: 自动版本跟踪
- **迁移脚本**: 上下迁移支持
- **数据导入导出**: SQL/JSON/CSV格式
- **数据验证**: 完整性检查

## 使用示例

### SQLite数据库

```cpp
#include <hala/db/sqlite_database.hpp>

using namespace hala::db;

// 打开数据库
SQLiteDatabase db;
db.open("mydata.db");

// 创建表
db.execute(
    "CREATE TABLE users ("
    "  id INTEGER PRIMARY KEY,"
    "  name TEXT NOT NULL,"
    "  email TEXT UNIQUE"
    ")");

// 插入数据
db.execute_prepared(
    "INSERT INTO users (name, email) VALUES (?, ?)",
    {"Alice", "alice@example.com"});

// 查询数据
auto result = db.query("SELECT * FROM users");
for (const auto& row : result) {
    std::cout << std::get<std::string>(row.at("name")) << std::endl;
}

// 事务
{
    Transaction txn(db);
    db.execute("UPDATE users SET name = 'Bob' WHERE id = 1");
    txn.commit();
}
```

### LevelDB键值存储

```cpp
#include <hala/db/leveldb_store.hpp>

using namespace hala::db;

// 打开存储
LevelDBStore store;
store.open("mystore");

// 基本操作
store.put("key1", "value1");
auto value = store.get("key1");

// 批量操作
std::vector<std::pair<std::string, std::string>> batch = {
    {"key2", "value2"},
    {"key3", "value3"}
};
store.put_batch(batch);

// 迭代
store.iterate_prefix("key", [](const std::string& key, const std::string& value) {
    std::cout << key << " = " << value << std::endl;
    return true;
});
```

### LRU缓存

```cpp
#include <hala/db/cache.hpp>

using namespace hala::db;

// 创建缓存
LRUCache<std::string, int> cache(100);

// 设置驱逐回调
cache.set_eviction_callback([](const std::string& key, const int& value, bool dirty) {
    if (dirty) {
        // 保存到持久化存储
    }
});

// 使用缓存
cache.put("key1", 42, true);  // dirty=true
auto value = cache.get("key1");

// 刷新脏数据
cache.flush_dirty();
```

### 对象序列化

```cpp
#include <hala/db/serialization.hpp>

using namespace hala::db;

class MyObject : public ISerializable {
public:
    int id;
    std::string name;

    void serialize(SerializationBuffer& buffer) const override {
        buffer.write<int>(id);
        buffer.write(name);
    }

    void deserialize(SerializationBuffer& buffer) override {
        id = buffer.read<int>();
        name = buffer.read_string();
    }

    uint32_t version() const override { return 1; }
};

// 序列化
MyObject obj;
obj.id = 42;
obj.name = "Test";
auto data = ObjectSerializer::serialize(obj);

// 反序列化
auto obj2 = ObjectSerializer::deserialize<MyObject>(data);
```

### 持久化对象管理

```cpp
#include <hala/db/persistence.hpp>

using namespace hala::db;

LevelDBStore store;
store.open("objects");

// 创建管理器
PersistentObjectManager<MyObject> manager(store, "myobjects:");

// 保存对象
MyObject obj;
manager.save("obj1", obj);

// 加载对象
auto loaded = manager.load("obj1");

// 版本化存储
VersionedObjectStore<MyObject> versioned(store, "versioned:");
uint32_t v1 = versioned.save_version("obj1", obj);
uint32_t v2 = versioned.save_version("obj1", obj);

auto latest = versioned.load_latest("obj1");
auto specific = versioned.load_version("obj1", v1);
```

### 数据库迁移

```cpp
#include <hala/db/migration.hpp>

using namespace hala::db;

SQLiteDatabase db;
db.open("mydata.db");

MigrationManager manager(db);

// 注册迁移
Migration migration;
migration.from_version = {1, 0, 0, "Initial"};
migration.to_version = {1, 1, 0, "Add email column"};
migration.up_scripts = {
    "ALTER TABLE users ADD COLUMN email TEXT"
};
migration.down_scripts = {
    "ALTER TABLE users DROP COLUMN email"
};

manager.register_migration(migration);

// 执行迁移
manager.migrate_to_latest();

// 获取当前版本
auto version = manager.get_current_version();
```

### 查询构建器

```cpp
#include <hala/db/db_manager.hpp>

using namespace hala::db;

QueryBuilder qb;
auto result = qb.select({"id", "name", "email"})
                .from("users")
                .where("age > 18")
                .and_where("status = 'active'")
                .order_by("name")
                .limit(10)
                .execute(db);
```

### 数据库管理器

```cpp
#include <hala/db/db_manager.hpp>

using namespace hala::db;

auto& manager = DatabaseManager::instance();

// 打开数据库
DatabaseConfig config;
config.path = "mydata.db";
config.cache_size_mb = 64;
config.enable_wal = true;

manager.open_database("main", config);

// 获取数据库
auto* db = manager.get_database("main");

// 打开键值存储
manager.open_kv_store("cache", "cache_store");
auto* store = manager.get_kv_store("cache");

// 获取缓存
auto cache = manager.get_cache<std::string, int>("my_cache", 1000);
```

## 架构设计

### 核心组件

1. **数据库接口层** (`database.hpp`)
   - 统一的数据库接口
   - 事务管理
   - 查询执行

2. **SQLite实现** (`sqlite_database.hpp/cpp`)
   - 完整的SQLite封装
   - 预编译语句
   - 备份恢复

3. **LevelDB实现** (`leveldb_store.hpp/cpp`)
   - 键值存储接口
   - 批量操作
   - 快照支持

4. **缓存系统** (`cache.hpp`)
   - LRU缓存
   - 写回缓存
   - 分层缓存

5. **序列化** (`serialization.hpp/cpp`)
   - 对象序列化
   - 增量序列化
   - 压缩支持

6. **持久化** (`persistence.hpp/cpp`)
   - 检查点管理
   - 快照管理
   - 对象管理

7. **迁移** (`migration.hpp/cpp`)
   - 版本管理
   - 数据导入导出
   - 数据验证

8. **管理器** (`db_manager.hpp/cpp`)
   - 统一管理
   - 连接池
   - 查询构建器

## 性能优化

- **连接池**: 复用数据库连接
- **预编译语句**: 减少SQL解析开销
- **批量操作**: 减少I/O次数
- **WAL模式**: 提高并发性能
- **Bloom过滤器**: 加速查询
- **LRU缓存**: 减少数据库访问
- **写回缓存**: 延迟写入优化

## 线程安全

所有组件都是线程安全的，使用互斥锁保护共享状态。

## 编译

```bash
mkdir build && cd build
cmake ..
make
```

## 依赖

- SQLite3
- LevelDB
- zlib (压缩)
- OpenSSL (校验和)

## 测试

```bash
cd build
ctest
```
