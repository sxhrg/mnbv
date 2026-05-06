cmake_minimum_required(VERSION 3.15)

# 数据库和持久化层模块
project(hala_db)

# 查找依赖
find_package(SQLite3 REQUIRED)
find_package(LevelDB REQUIRED)
find_package(ZLIB REQUIRED)
find_package(OpenSSL REQUIRED)

# 源文件
set(DB_SOURCES
    sqlite_database.cpp
    leveldb_store.cpp
    serialization.cpp
    persistence.cpp
    migration.cpp
    db_manager.cpp
)

# 头文件
set(DB_HEADERS
    database.hpp
    sqlite_database.hpp
    kv_store.hpp
    leveldb_store.hpp
    cache.hpp
    serialization.hpp
    persistence.hpp
    migration.hpp
    db_manager.hpp
)

# 创建库
add_library(hala_db STATIC ${DB_SOURCES})

# 包含目录
target_include_directories(hala_db PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SQLite3_INCLUDE_DIRS}
    ${LevelDB_INCLUDE_DIRS}
    ${ZLIB_INCLUDE_DIRS}
    ${OPENSSL_INCLUDE_DIR}
)

# 链接库
target_link_libraries(hala_db PUBLIC
    SQLite::SQLite3
    leveldb
    ZLIB::ZLIB
    OpenSSL::Crypto
)

# 编译选项
target_compile_features(hala_db PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_db PRIVATE /W4)
else()
    target_compile_options(hala_db PRIVATE -Wall -Wextra -pedantic)
endif()

# 安装
install(TARGETS hala_db
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${DB_HEADERS}
    DESTINATION include/hala/db
)

# 测试
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
