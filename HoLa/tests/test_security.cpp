// tests/test_security.cpp - Tests for hola::security (hash, permissions, audit)
#include "test_framework.h"
#include "hola/security/hash.h"
#include "hola/security/permissions.h"
#include "hola/security/audit.h"
#include <cstring>
#include <fstream>
#include <string>
#include <atomic>
#include <filesystem>

using namespace hola;
using namespace hola::security;

// ============================================================================
// SHA-256 tests
// ============================================================================

TEST(sha256_known_vector_abc) {
    auto hash = sha256("abc");
    ASSERT_EQ(hash.to_hex(), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    return true;
}

TEST(sha256_empty_string) {
    auto hash = sha256("");
    ASSERT_EQ(hash.to_hex(), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    return true;
}

TEST(sha256_incremental_matches_oneshot) {
    std::string data = "The quick brown fox jumps over the lazy dog";
    auto oneshot = sha256(data);

    SHA256Hasher hasher;
    hasher.update(std::string_view(data).substr(0, 10));
    hasher.update(std::string_view(data).substr(10, 15));
    hasher.update(std::string_view(data).substr(25));
    auto incremental = hasher.finalize();

    ASSERT_EQ(oneshot, incremental);
    return true;
}

TEST(sha256_two_block_message) {
    std::string msg = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    auto hash = sha256(msg);
    ASSERT_EQ(hash.to_hex(), "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    return true;
}

TEST(sha256_file_hash) {
    std::string tmp_path = "test_sha256_tmp.bin";
    std::string content = "Hello, SHA-256 file hashing!";
    {
        std::ofstream f(tmp_path, std::ios::binary);
        f.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    auto file_result = sha256_file(tmp_path);
    ASSERT_TRUE(file_result.ok());

    auto mem_hash = sha256(content);
    ASSERT_EQ(file_result.value(), mem_hash);

    std::filesystem::remove(tmp_path);
    return true;
}

TEST(sha256_file_not_found) {
    auto result = sha256_file("nonexistent_file_12345.bin");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::IoError);
    return true;
}

// ============================================================================
// CRC32 tests
// ============================================================================

TEST(crc32_known_vector) {
    u32 result = crc32("123456789");
    ASSERT_EQ(result, static_cast<u32>(0xCBF43926));
    return true;
}

TEST(crc32_empty) {
    u32 result = crc32(std::string_view(""));
    ASSERT_EQ(result, static_cast<u32>(0x00000000));
    return true;
}

// ============================================================================
// fast_hash tests
// ============================================================================

TEST(fast_hash_deterministic) {
    std::string data = "test data for hashing";
    u64 h1 = fast_hash(data);
    u64 h2 = fast_hash(data);
    ASSERT_EQ(h1, h2);
    return true;
}

TEST(fast_hash_different_inputs) {
    u64 h1 = fast_hash("hello");
    u64 h2 = fast_hash("world");
    u64 h3 = fast_hash("hello!");
    ASSERT_TRUE(h1 != h2);
    ASSERT_TRUE(h1 != h3);
    ASSERT_TRUE(h2 != h3);
    return true;
}

// ============================================================================
// Permission tests
// ============================================================================

TEST(permission_bitwise_operators) {
    Permission p = Permission::FileRead | Permission::FileWrite;
    ASSERT_TRUE(has_permission(p, Permission::FileRead));
    ASSERT_TRUE(has_permission(p, Permission::FileWrite));
    ASSERT_TRUE(!has_permission(p, Permission::NetworkAccess));

    Permission masked = p & Permission::FileRead;
    ASSERT_TRUE(has_permission(masked, Permission::FileRead));
    ASSERT_TRUE(!has_permission(masked, Permission::FileWrite));
    return true;
}

TEST(permission_name_strings) {
    ASSERT_EQ(std::strcmp(permission_name(Permission::FileRead), "FileRead"), 0);
    ASSERT_EQ(std::strcmp(permission_name(Permission::NetworkAccess), "NetworkAccess"), 0);
    ASSERT_EQ(std::strcmp(permission_name(Permission::None), "None"), 0);
    ASSERT_EQ(std::strcmp(permission_name(Permission::All), "All"), 0);
    return true;
}

TEST(permission_grant_revoke) {
    SecurityContext ctx("test_plugin", Permission::FileRead);
    ASSERT_TRUE(ctx.check(Permission::FileRead));
    ASSERT_TRUE(!ctx.check(Permission::FileWrite));

    ctx.grant(Permission::FileWrite);
    ASSERT_TRUE(ctx.check(Permission::FileWrite));

    ctx.revoke(Permission::FileRead);
    ASSERT_TRUE(!ctx.check(Permission::FileRead));
    ASSERT_TRUE(ctx.check(Permission::FileWrite));
    return true;
}

TEST(permission_require_success_and_failure) {
    SecurityContext ctx("sandboxed", Permission::FileRead);

    auto ok_result = ctx.require(Permission::FileRead);
    ASSERT_TRUE(ok_result.ok());

    auto denied_result = ctx.require(Permission::NetworkAccess);
    ASSERT_TRUE(!denied_result.ok());
    ASSERT_EQ(denied_result.error().code(), StatusCode::PermissionDenied);
    return true;
}

// ============================================================================
// SecurityContext tests
// ============================================================================

TEST(security_context_path_restrictions) {
    SecurityContext ctx("plugin_a", Permission::FileRead);
    ctx.add_allowed_path("/home/user/project/");
    ctx.add_allowed_path("/tmp/");

    ASSERT_TRUE(ctx.is_path_allowed("/home/user/project/file.txt"));
    ASSERT_TRUE(ctx.is_path_allowed("/tmp/cache.dat"));
    ASSERT_TRUE(!ctx.is_path_allowed("/etc/passwd"));
    ASSERT_TRUE(!ctx.is_path_allowed("/home/user/other/file.txt"));
    return true;
}

TEST(security_context_no_paths_means_denied) {
    SecurityContext ctx("locked", Permission::FileRead);
    ASSERT_TRUE(!ctx.is_path_allowed("/any/path"));
    return true;
}

// ============================================================================
// SecurityManager tests
// ============================================================================

TEST(security_manager_create_find) {
    auto& mgr = SecurityManager::instance();
    mgr.clear();

    auto& ctx = mgr.create_context("my_plugin", Permission::FileRead | Permission::GPUAccess);
    ASSERT_EQ(ctx.name(), "my_plugin");
    ASSERT_TRUE(ctx.check(Permission::FileRead));
    ASSERT_TRUE(ctx.check(Permission::GPUAccess));
    ASSERT_TRUE(!ctx.check(Permission::NetworkAccess));

    auto* found = mgr.find_context("my_plugin");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name(), "my_plugin");

    auto* not_found = mgr.find_context("nonexistent");
    ASSERT_TRUE(not_found == nullptr);

    mgr.clear();
    return true;
}

TEST(security_manager_remove) {
    auto& mgr = SecurityManager::instance();
    mgr.clear();

    mgr.create_context("temp_ctx", Permission::FileRead);
    ASSERT_TRUE(mgr.find_context("temp_ctx") != nullptr);

    mgr.remove_context("temp_ctx");
    ASSERT_TRUE(mgr.find_context("temp_ctx") == nullptr);

    mgr.clear();
    return true;
}

TEST(security_manager_default_permissions) {
    auto& mgr = SecurityManager::instance();
    mgr.clear();

    mgr.set_default_permissions(Permission::SystemInfo | Permission::GPUAccess);
    ASSERT_EQ(mgr.default_permissions(), (Permission::SystemInfo | Permission::GPUAccess));

    auto& ctx = mgr.create_context("auto_plugin");
    ASSERT_TRUE(ctx.check(Permission::SystemInfo));
    ASSERT_TRUE(ctx.check(Permission::GPUAccess));
    ASSERT_TRUE(!ctx.check(Permission::FileWrite));

    mgr.clear();
    return true;
}

// ============================================================================
// AuditLog tests
// ============================================================================

TEST(audit_log_basic) {
    auto& log = AuditLog::instance();
    log.clear();

    log.log_info("file", "read", "plugin_a", "/data/image.exr");
    log.log_warning("network", "connect", "plugin_b", "https://example.com");

    ASSERT_EQ(log.event_count(), 2);

    auto all = log.events();
    ASSERT_EQ(static_cast<i32>(all.size()), 2);
    ASSERT_EQ(all[0].category, "file");
    ASSERT_EQ(all[0].action, "read");
    ASSERT_TRUE(all[0].allowed);
    ASSERT_EQ(all[1].severity, AuditEvent::Severity::Warning);

    log.clear();
    return true;
}

TEST(audit_log_query_by_category) {
    auto& log = AuditLog::instance();
    log.clear();

    log.log_info("file", "read", "p1", "/a");
    log.log_info("network", "connect", "p2", "host");
    log.log_info("file", "write", "p1", "/b");
    log.log_info("plugin", "load", "p3", "fx.ofx");

    auto file_events = log.events_by_category("file");
    ASSERT_EQ(static_cast<i32>(file_events.size()), 2);
    ASSERT_EQ(file_events[0].action, "read");
    ASSERT_EQ(file_events[1].action, "write");

    auto net_events = log.events_by_category("network");
    ASSERT_EQ(static_cast<i32>(net_events.size()), 1);

    log.clear();
    return true;
}

TEST(audit_log_denied_events) {
    auto& log = AuditLog::instance();
    log.clear();

    log.log_info("file", "read", "p1", "/ok");
    log.log_denied("file", "write", "p1", "/forbidden");
    log.log_denied("network", "connect", "p2", "blocked.com");

    auto denied = log.denied_events();
    ASSERT_EQ(static_cast<i32>(denied.size()), 2);
    ASSERT_TRUE(!denied[0].allowed);
    ASSERT_TRUE(!denied[1].allowed);
    ASSERT_EQ(denied[0].object, "/forbidden");

    log.clear();
    return true;
}

TEST(audit_log_max_events_eviction) {
    auto& log = AuditLog::instance();
    log.clear();
    log.set_max_events(5);

    for (int i = 0; i < 10; ++i) {
        log.log_info("test", "action" + std::to_string(i), "s", "o");
    }

    ASSERT_EQ(log.event_count(), 5);

    auto all = log.events();
    ASSERT_EQ(all[0].action, "action5");
    ASSERT_EQ(all[4].action, "action9");

    log.set_max_events(10000);
    log.clear();
    return true;
}

TEST(audit_log_callback_fires) {
    auto& log = AuditLog::instance();
    log.clear();

    std::atomic<int> count{0};
    std::string last_action;

    log.set_callback([&](const AuditEvent& ev) {
        count.fetch_add(1);
        last_action = ev.action;
    });

    log.log_info("test", "first", "s", "o");
    log.log_info("test", "second", "s", "o");

    ASSERT_EQ(count.load(), 2);
    ASSERT_EQ(last_action, "second");

    log.clear();
    return true;
}

TEST(audit_log_export_json) {
    auto& log = AuditLog::instance();
    log.clear();

    log.log_info("file", "read", "plugin_x", "/data/clip.mov");
    log.log_denied("network", "connect", "plugin_y", "evil.com");

    std::string tmp_path = "test_audit_export.json";
    auto result = log.export_json(tmp_path);
    ASSERT_TRUE(result.ok());

    std::ifstream f(tmp_path);
    ASSERT_TRUE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)),
                         std::istreambuf_iterator<char>());
    f.close();

    ASSERT_TRUE(content.find("plugin_x") != std::string::npos);
    ASSERT_TRUE(content.find("evil.com") != std::string::npos);
    ASSERT_TRUE(content.find("\"allowed\"") != std::string::npos);

    std::filesystem::remove(tmp_path);
    log.clear();
    return true;
}

TEST(audit_severity_name_strings) {
    ASSERT_EQ(std::strcmp(severity_name(AuditEvent::Severity::Info), "Info"), 0);
    ASSERT_EQ(std::strcmp(severity_name(AuditEvent::Severity::Warning), "Warning"), 0);
    ASSERT_EQ(std::strcmp(severity_name(AuditEvent::Severity::Error), "Error"), 0);
    ASSERT_EQ(std::strcmp(severity_name(AuditEvent::Severity::Critical), "Critical"), 0);
    return true;
}
