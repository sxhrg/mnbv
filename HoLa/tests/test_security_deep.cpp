// tests/test_security_deep.cpp - Tests for sandbox and crypto modules
#include "test_framework.h"
#include "hola/security/sandbox.h"
#include "hola/security/crypto.h"
#include <cstring>
#include <string>
#include <atomic>
#include <thread>

using namespace hola;
using namespace hola::security;

// ============================================================================
// Sandbox tests
// ============================================================================

TEST(sandbox_create_basic) {
    SecurityContext ctx("test_plugin", Permission::FileRead);
    ctx.add_allowed_path("/data/");
    Sandbox sb("test_plugin", std::move(ctx));

    ASSERT_EQ(sb.name(), "test_plugin");
    ASSERT_TRUE(sb.context().check(Permission::FileRead));
    ASSERT_TRUE(!sb.context().check(Permission::FileWrite));
    ASSERT_EQ(sb.memory_used(), static_cast<i64>(0));
    ASSERT_EQ(sb.files_open(), 0);
    ASSERT_EQ(sb.disk_written(), static_cast<i64>(0));
    ASSERT_EQ(sb.violation_count(), 0);
    return true;
}

TEST(sandbox_check_file_read_allowed) {
    SecurityContext ctx("reader", Permission::FileRead);
    ctx.add_allowed_path("/data/");
    Sandbox sb("reader", std::move(ctx));

    auto result = sb.check_file_read("/data/image.exr");
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(sb.violation_count(), 0);
    return true;
}

TEST(sandbox_check_file_read_denied_no_permission) {
    SecurityContext ctx("noperm", Permission::None);
    ctx.add_allowed_path("/data/");
    Sandbox sb("noperm", std::move(ctx));

    auto result = sb.check_file_read("/data/image.exr");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::PermissionDenied);
    ASSERT_EQ(sb.violation_count(), 1);
    ASSERT_EQ(sb.violations()[0].action, "file_read");
    return true;
}

TEST(sandbox_check_file_read_denied_bad_path) {
    SecurityContext ctx("restricted", Permission::FileRead);
    ctx.add_allowed_path("/data/");
    Sandbox sb("restricted", std::move(ctx));

    auto result = sb.check_file_read("/etc/passwd");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(sb.violation_count(), 1);
    return true;
}

TEST(sandbox_check_file_write_denied) {
    SecurityContext ctx("readonly", Permission::FileRead);
    ctx.add_allowed_path("/data/");
    Sandbox sb("readonly", std::move(ctx));

    auto result = sb.check_file_write("/data/output.exr");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::PermissionDenied);
    ASSERT_EQ(sb.violation_count(), 1);
    return true;
}

TEST(sandbox_check_memory_within_limit) {
    SecurityContext ctx("mem_test", Permission::None);
    SandboxLimits limits;
    limits.max_memory_bytes = 1024;
    Sandbox sb("mem_test", std::move(ctx), limits);

    auto result = sb.check_memory_alloc(512);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(sb.violation_count(), 0);
    return true;
}

TEST(sandbox_check_memory_exceeding_limit) {
    SecurityContext ctx("mem_test2", Permission::None);
    SandboxLimits limits;
    limits.max_memory_bytes = 1024;
    Sandbox sb("mem_test2", std::move(ctx), limits);

    sb.track_memory(800);
    auto result = sb.check_memory_alloc(300);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::FailedPrecondition);
    ASSERT_EQ(sb.violation_count(), 1);
    return true;
}

TEST(sandbox_track_resources) {
    SecurityContext ctx("tracker", Permission::None);
    Sandbox sb("tracker", std::move(ctx));

    sb.track_memory(100);
    sb.track_memory(200);
    ASSERT_EQ(sb.memory_used(), static_cast<i64>(300));

    sb.track_file_open();
    sb.track_file_open();
    ASSERT_EQ(sb.files_open(), 2);

    sb.track_file_close();
    ASSERT_EQ(sb.files_open(), 1);

    sb.track_disk_write(500);
    sb.track_disk_write(300);
    ASSERT_EQ(sb.disk_written(), static_cast<i64>(800));
    return true;
}

TEST(sandbox_violations_recorded) {
    SecurityContext ctx("violator", Permission::None);
    ctx.add_allowed_path("/safe/");
    Sandbox sb("violator", std::move(ctx));

    sb.check_file_read("/safe/file.txt");   // denied: no FileRead permission
    sb.check_file_write("/safe/file.txt");  // denied: no FileWrite permission
    sb.check_network("evil.com", 80);       // denied: network not allowed

    ASSERT_EQ(sb.violation_count(), 3);
    ASSERT_EQ(sb.violations()[0].action, "file_read");
    ASSERT_EQ(sb.violations()[1].action, "file_write");
    ASSERT_EQ(sb.violations()[2].action, "network");
    ASSERT_EQ(sb.violations()[2].plugin_name, "violator");
    return true;
}

TEST(sandbox_time_expiry) {
    SecurityContext ctx("timed", Permission::None);
    SandboxLimits limits;
    limits.max_execution_time = std::chrono::seconds{0};  // expire immediately
    Sandbox sb("timed", std::move(ctx), limits);

    // Give a tiny moment to ensure clock advances
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    ASSERT_TRUE(sb.is_time_expired());

    auto result = sb.execute([]() -> Result<void> { return {}; });
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::FailedPrecondition);
    return true;
}

TEST(sandbox_on_violation_signal) {
    SecurityContext ctx("signaled", Permission::None);
    ctx.add_allowed_path("/data/");
    Sandbox sb("signaled", std::move(ctx));

    std::atomic<int> count{0};
    std::string last_action;
    sb.on_violation.connect([&](Violation v) {
        count.fetch_add(1);
        last_action = v.action;
    });

    sb.check_file_read("/data/file.txt");
    sb.check_network("host.com", 443);

    ASSERT_EQ(count.load(), 2);
    ASSERT_EQ(last_action, "network");
    return true;
}

TEST(sandbox_check_network_denied) {
    SecurityContext ctx("net_test", Permission::NetworkAccess);
    SandboxLimits limits;
    limits.allow_network = false;  // limits override
    Sandbox sb("net_test", std::move(ctx), limits);

    auto result = sb.check_network("example.com", 80);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(sandbox_check_process_spawn_denied) {
    SecurityContext ctx("spawn_test", Permission::ProcessSpawn);
    SandboxLimits limits;
    limits.allow_process_spawn = false;
    Sandbox sb("spawn_test", std::move(ctx), limits);

    auto result = sb.check_process_spawn("rm -rf /");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(sb.violation_count(), 1);
    return true;
}

// ============================================================================
// SandboxManager tests
// ============================================================================

TEST(sandbox_manager_create_find) {
    auto& mgr = SandboxManager::instance();
    mgr.clear();

    auto& sb = mgr.create_sandbox("plugin_a", Permission::FileRead | Permission::GPUAccess);
    ASSERT_EQ(sb.name(), "plugin_a");
    ASSERT_TRUE(sb.context().check(Permission::FileRead));

    auto* found = mgr.find("plugin_a");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name(), "plugin_a");

    auto* not_found = mgr.find("nonexistent");
    ASSERT_TRUE(not_found == nullptr);

    mgr.clear();
    return true;
}

TEST(sandbox_manager_destroy) {
    auto& mgr = SandboxManager::instance();
    mgr.clear();

    mgr.create_sandbox("temp_sb", Permission::FileRead);
    ASSERT_TRUE(mgr.find("temp_sb") != nullptr);

    mgr.destroy("temp_sb");
    ASSERT_TRUE(mgr.find("temp_sb") == nullptr);

    mgr.clear();
    return true;
}

TEST(sandbox_manager_active_sandboxes) {
    auto& mgr = SandboxManager::instance();
    mgr.clear();

    mgr.create_sandbox("sb_1", Permission::FileRead);
    mgr.create_sandbox("sb_2", Permission::FileWrite);
    mgr.create_sandbox("sb_3", Permission::NetworkAccess);

    auto active = mgr.active_sandboxes();
    ASSERT_EQ(static_cast<i32>(active.size()), 3);

    // Check all names present (order not guaranteed)
    bool found1 = false, found2 = false, found3 = false;
    for (const auto& name : active) {
        if (name == "sb_1") found1 = true;
        if (name == "sb_2") found2 = true;
        if (name == "sb_3") found3 = true;
    }
    ASSERT_TRUE(found1);
    ASSERT_TRUE(found2);
    ASSERT_TRUE(found3);

    mgr.clear();
    return true;
}

// ============================================================================
// AES-256 tests
// ============================================================================

TEST(aes256_block_round_trip) {
    AES256::Key key = {};
    for (int i = 0; i < 32; ++i) key[i] = static_cast<u8>(i);

    AES256 aes(key);

    AES256::Block plain = {};
    for (int i = 0; i < 16; ++i) plain[i] = static_cast<u8>(i * 17);

    auto encrypted = aes.encrypt_block(plain);
    auto decrypted = aes.decrypt_block(encrypted);

    ASSERT_EQ(plain, decrypted);
    // Encrypted should differ from plaintext
    ASSERT_TRUE(encrypted != plain);
    return true;
}

TEST(aes256_data_round_trip) {
    AES256::Key key = {};
    for (int i = 0; i < 32; ++i) key[i] = static_cast<u8>(i + 100);

    AES256 aes(key);

    // Test various sizes (non-aligned to 16)
    std::vector<u8> data = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
    auto encrypted = aes.encrypt(data.data(), data.size());
    ASSERT_TRUE(encrypted.size() == 16); // 13 bytes + 3 padding = 16

    auto decrypted = aes.decrypt(encrypted.data(), encrypted.size());
    ASSERT_TRUE(decrypted.ok());
    ASSERT_EQ(decrypted.value().size(), data.size());
    ASSERT_TRUE(decrypted.value() == data);
    return true;
}

TEST(aes256_encrypt_decrypt_string) {
    AES256::Key key = {};
    for (int i = 0; i < 32; ++i) key[i] = static_cast<u8>(i * 3 + 7);

    AES256 aes(key);

    std::string original = "Hello, AES-256 encryption!";
    auto encrypted = aes.encrypt_string(original);
    ASSERT_TRUE(!encrypted.empty());

    auto decrypted = aes.decrypt_string(encrypted.data(), encrypted.size());
    ASSERT_TRUE(decrypted.ok());
    ASSERT_EQ(decrypted.value(), original);
    return true;
}

TEST(aes256_wrong_key_fails) {
    AES256::Key key1 = {};
    AES256::Key key2 = {};
    for (int i = 0; i < 32; ++i) {
        key1[i] = static_cast<u8>(i);
        key2[i] = static_cast<u8>(i + 1);
    }

    AES256 aes1(key1);
    AES256 aes2(key2);

    std::string original = "Secret message";
    auto encrypted = aes1.encrypt_string(original);

    // Decrypt with wrong key - should fail or produce garbage
    auto decrypted = aes2.decrypt_string(encrypted.data(), encrypted.size());
    // Either fails padding validation or produces wrong string
    if (decrypted.ok()) {
        ASSERT_TRUE(decrypted.value() != original);
    }
    return true;
}

TEST(aes256_exact_block_size) {
    AES256::Key key = {};
    for (int i = 0; i < 32; ++i) key[i] = static_cast<u8>(i);

    AES256 aes(key);

    // Exactly 16 bytes - should get 32 bytes out (full padding block added)
    std::vector<u8> data(16, 0xAB);
    auto encrypted = aes.encrypt(data.data(), data.size());
    ASSERT_EQ(encrypted.size(), static_cast<size_t>(32));

    auto decrypted = aes.decrypt(encrypted.data(), encrypted.size());
    ASSERT_TRUE(decrypted.ok());
    ASSERT_TRUE(decrypted.value() == data);
    return true;
}

TEST(aes256_decrypt_invalid_size) {
    AES256::Key key = {};
    AES256 aes(key);

    std::vector<u8> bad_data = {1, 2, 3}; // not multiple of 16
    auto result = aes.decrypt(bad_data.data(), bad_data.size());
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::InvalidArgument);
    return true;
}

// ============================================================================
// PBKDF2 tests
// ============================================================================

TEST(pbkdf2_produces_32_bytes) {
    u8 salt[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    auto key = derive_key("password", salt, sizeof(salt), 100);
    // Key is always 32 bytes (it's a std::array<u8, 32>)
    ASSERT_EQ(key.size(), static_cast<size_t>(32));

    // Should not be all zeros
    bool all_zero = true;
    for (auto b : key) {
        if (b != 0) { all_zero = false; break; }
    }
    ASSERT_TRUE(!all_zero);
    return true;
}

TEST(pbkdf2_same_password_same_key) {
    u8 salt[] = {0xAA, 0xBB, 0xCC, 0xDD};
    auto key1 = derive_key("my_secret", salt, sizeof(salt), 100);
    auto key2 = derive_key("my_secret", salt, sizeof(salt), 100);
    ASSERT_EQ(key1, key2);
    return true;
}

TEST(pbkdf2_different_password_different_key) {
    u8 salt[] = {0xAA, 0xBB, 0xCC, 0xDD};
    auto key1 = derive_key("password1", salt, sizeof(salt), 100);
    auto key2 = derive_key("password2", salt, sizeof(salt), 100);
    ASSERT_TRUE(key1 != key2);
    return true;
}

TEST(pbkdf2_different_salt_different_key) {
    u8 salt1[] = {0x01, 0x02, 0x03, 0x04};
    u8 salt2[] = {0x05, 0x06, 0x07, 0x08};
    auto key1 = derive_key("password", salt1, sizeof(salt1), 100);
    auto key2 = derive_key("password", salt2, sizeof(salt2), 100);
    ASSERT_TRUE(key1 != key2);
    return true;
}

// ============================================================================
// Base64 tests
// ============================================================================

TEST(base64_encode_decode_round_trip) {
    std::vector<u8> data = {0, 1, 2, 3, 255, 254, 253, 128, 64, 32};
    auto encoded = base64_encode(data.data(), data.size());
    ASSERT_TRUE(!encoded.empty());

    auto decoded = base64_decode(encoded);
    ASSERT_TRUE(decoded.ok());
    ASSERT_TRUE(decoded.value() == data);
    return true;
}

TEST(base64_known_vector_hello) {
    std::string input = "Hello";
    auto encoded = base64_encode(reinterpret_cast<const u8*>(input.data()), input.size());
    ASSERT_EQ(encoded, "SGVsbG8=");

    auto decoded = base64_decode(encoded);
    ASSERT_TRUE(decoded.ok());
    std::string result(decoded.value().begin(), decoded.value().end());
    ASSERT_EQ(result, "Hello");
    return true;
}

TEST(base64_empty) {
    auto encoded = base64_encode(nullptr, 0);
    ASSERT_EQ(encoded, "");

    auto decoded = base64_decode("");
    ASSERT_TRUE(decoded.ok());
    ASSERT_EQ(decoded.value().size(), static_cast<size_t>(0));
    return true;
}

TEST(base64_known_vector_longer) {
    // "Man" -> "TWFu" (no padding)
    std::string input = "Man";
    auto encoded = base64_encode(reinterpret_cast<const u8*>(input.data()), input.size());
    ASSERT_EQ(encoded, "TWFu");

    // "Ma" -> "TWE=" (1 padding)
    input = "Ma";
    encoded = base64_encode(reinterpret_cast<const u8*>(input.data()), input.size());
    ASSERT_EQ(encoded, "TWE=");

    // "M" -> "TQ==" (2 padding)
    input = "M";
    encoded = base64_encode(reinterpret_cast<const u8*>(input.data()), input.size());
    ASSERT_EQ(encoded, "TQ==");
    return true;
}

TEST(base64_invalid_input) {
    auto result = base64_decode("abc");  // not multiple of 4
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::InvalidArgument);
    return true;
}

// ============================================================================
// HMAC-SHA256 tests
// ============================================================================

TEST(hmac_sha256_known_vector) {
    // RFC 4231 Test Case 2
    // Key = "Jefe"
    // Data = "what do ya want for nothing?"
    const char* key_str = "Jefe";
    const char* data_str = "what do ya want for nothing?";
    auto result = hmac_sha256(
        reinterpret_cast<const u8*>(key_str), 4,
        reinterpret_cast<const u8*>(data_str), 28);

    // Expected: 5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843
    u8 expected[32] = {
        0x5b,0xdc,0xc1,0x46,0xbf,0x60,0x75,0x4e,
        0x6a,0x04,0x24,0x26,0x08,0x95,0x75,0xc7,
        0x5a,0x00,0x3f,0x08,0x9d,0x27,0x39,0x83,
        0x9d,0xec,0x58,0xb9,0x64,0xec,0x38,0x43,
    };
    ASSERT_TRUE(std::memcmp(result.data(), expected, 32) == 0);
    return true;
}

TEST(hmac_sha256_empty_data) {
    u8 key[32] = {};
    for (int i = 0; i < 32; ++i) key[i] = static_cast<u8>(i);

    auto result = hmac_sha256(key, 32, nullptr, 0);
    // Just verify it produces a non-zero result
    bool all_zero = true;
    for (auto b : result) {
        if (b != 0) { all_zero = false; break; }
    }
    ASSERT_TRUE(!all_zero);
    return true;
}

TEST(hmac_sha256_different_keys) {
    const char* data = "test data";
    u8 key1[4] = {1, 2, 3, 4};
    u8 key2[4] = {5, 6, 7, 8};

    auto r1 = hmac_sha256(key1, 4, reinterpret_cast<const u8*>(data), 9);
    auto r2 = hmac_sha256(key2, 4, reinterpret_cast<const u8*>(data), 9);
    ASSERT_TRUE(r1 != r2);
    return true;
}
