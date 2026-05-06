// tests/test_security_deep2.cpp - Tests for signature and secure_storage modules
#include "test_framework.h"
#include "hola/security/signature.h"
#include "hola/security/secure_storage.h"
#include <cstring>
#include <string>

using namespace hola;
using namespace hola::security;

// ============================================================================
// ProjectSignature tests
// ============================================================================

TEST(project_signature_sign_verify) {
    ProjectSignature signer("my_secret_key");
    std::string data = "Hello, this is project data";
    auto sig = signer.sign(data);
    ASSERT_TRUE(signer.verify(data, sig));
    return true;
}

TEST(project_signature_wrong_data_fails) {
    ProjectSignature signer("my_secret_key");
    auto sig = signer.sign("original data");
    ASSERT_TRUE(!signer.verify("tampered data", sig));
    return true;
}

TEST(project_signature_wrong_key_fails) {
    ProjectSignature signer1("key_one");
    ProjectSignature signer2("key_two");
    auto sig = signer1.sign("some data");
    ASSERT_TRUE(!signer2.verify("some data", sig));
    return true;
}

TEST(project_signature_deterministic) {
    ProjectSignature signer("deterministic_key");
    auto sig1 = signer.sign("same input");
    auto sig2 = signer.sign("same input");
    ASSERT_TRUE(sig1 == sig2);
    return true;
}

TEST(project_signature_binary_data) {
    ProjectSignature signer("binary_key");
    u8 data[] = {0x00, 0xFF, 0x01, 0xFE, 0x80, 0x7F};
    auto sig = signer.sign(data, sizeof(data));
    ASSERT_TRUE(signer.verify(data, sizeof(data), sig));

    // Flip one bit
    data[2] = 0x02;
    ASSERT_TRUE(!signer.verify(data, sizeof(data), sig));
    return true;
}

TEST(project_signature_empty_data) {
    ProjectSignature signer("empty_test");
    auto sig = signer.sign("", 0);
    ASSERT_TRUE(signer.verify("", 0));
    // Actually verify with the signature
    auto sig2 = signer.sign(static_cast<const u8*>(nullptr), 0);
    // Both empty-data signatures should match
    ASSERT_TRUE(sig == sig2);
    return true;
}

// ============================================================================
// ManifestSigner tests
// ============================================================================

TEST(manifest_signer_add_data_and_verify_entry) {
    ManifestSigner signer("manifest_key");
    std::string content = "file content here";
    signer.add_data("virtual/path.txt",
                     reinterpret_cast<const u8*>(content.data()), content.size());

    ASSERT_EQ(signer.entry_count(), 1);
    const auto& entry = signer.entries()[0];
    ASSERT_EQ(entry.path, "virtual/path.txt");
    ASSERT_EQ(entry.file_size, static_cast<i64>(content.size()));
    ASSERT_TRUE(signer.verify_entry(entry));
    return true;
}

TEST(manifest_signer_tampered_entry_fails) {
    ManifestSigner signer("manifest_key");
    std::string content = "original content";
    signer.add_data("file.bin",
                     reinterpret_cast<const u8*>(content.data()), content.size());

    // Copy entry and tamper with the hash
    auto entry = signer.entries()[0];
    entry.content_hash.bytes[0] ^= 0xFF;
    ASSERT_TRUE(!signer.verify_entry(entry));
    return true;
}

TEST(manifest_signer_tampered_signature_fails) {
    ManifestSigner signer("manifest_key");
    std::string content = "test data";
    signer.add_data("test.dat",
                     reinterpret_cast<const u8*>(content.data()), content.size());

    auto entry = signer.entries()[0];
    entry.signature[15] ^= 0x01;
    ASSERT_TRUE(!signer.verify_entry(entry));
    return true;
}

TEST(manifest_signer_multiple_entries) {
    ManifestSigner signer("multi_key");
    for (int i = 0; i < 5; ++i) {
        std::string name = "file_" + std::to_string(i) + ".dat";
        std::string data = "content_" + std::to_string(i);
        signer.add_data(name, reinterpret_cast<const u8*>(data.data()), data.size());
    }
    ASSERT_EQ(signer.entry_count(), 5);
    for (const auto& entry : signer.entries()) {
        ASSERT_TRUE(signer.verify_entry(entry));
    }
    return true;
}

TEST(manifest_signer_clear) {
    ManifestSigner signer("clear_key");
    signer.add_data("a.txt", reinterpret_cast<const u8*>("aaa"), 3);
    signer.add_data("b.txt", reinterpret_cast<const u8*>("bbb"), 3);
    ASSERT_EQ(signer.entry_count(), 2);
    signer.clear();
    ASSERT_EQ(signer.entry_count(), 0);
    return true;
}

TEST(manifest_signer_different_keys_different_sigs) {
    ManifestSigner signer1("key_alpha");
    ManifestSigner signer2("key_beta");
    std::string data = "shared content";
    signer1.add_data("file.txt", reinterpret_cast<const u8*>(data.data()), data.size());
    signer2.add_data("file.txt", reinterpret_cast<const u8*>(data.data()), data.size());

    // Same content hash, but different signatures due to different keys
    ASSERT_TRUE(signer1.entries()[0].content_hash == signer2.entries()[0].content_hash);
    ASSERT_TRUE(signer1.entries()[0].signature != signer2.entries()[0].signature);

    // Cross-verify should fail
    ASSERT_TRUE(!signer1.verify_entry(signer2.entries()[0]));
    return true;
}

// ============================================================================
// SignedBundle tests
// ============================================================================

TEST(signed_bundle_create_and_verify) {
    std::vector<std::pair<std::string, std::vector<u8>>> items = {
        {"file1.txt", {'H','e','l','l','o'}},
        {"file2.bin", {0x00, 0xFF, 0x80, 0x7F}},
    };
    auto bundle = SignedBundle::create_from_data(items, "bundle_secret");
    ASSERT_EQ(bundle.item_count(), 2);
    ASSERT_TRUE(bundle.verify("bundle_secret"));
    return true;
}

TEST(signed_bundle_wrong_key_fails) {
    std::vector<std::pair<std::string, std::vector<u8>>> items = {
        {"data.bin", {1, 2, 3, 4, 5}},
    };
    auto bundle = SignedBundle::create_from_data(items, "correct_key");
    ASSERT_TRUE(!bundle.verify("wrong_key"));
    return true;
}

TEST(signed_bundle_tampered_data_fails) {
    std::vector<std::pair<std::string, std::vector<u8>>> items = {
        {"secret.dat", {10, 20, 30}},
    };
    auto bundle = SignedBundle::create_from_data(items, "tamper_key");
    ASSERT_TRUE(bundle.verify("tamper_key"));

    // Tamper with data
    bundle.items[0].data[0] = 99;
    ASSERT_TRUE(!bundle.verify("tamper_key"));
    return true;
}

TEST(signed_bundle_verify_individual_item) {
    std::vector<std::pair<std::string, std::vector<u8>>> items = {
        {"a.txt", {'A'}},
        {"b.txt", {'B'}},
        {"c.txt", {'C'}},
    };
    auto bundle = SignedBundle::create_from_data(items, "item_key");
    ASSERT_TRUE(bundle.verify_item(0, "item_key"));
    ASSERT_TRUE(bundle.verify_item(1, "item_key"));
    ASSERT_TRUE(bundle.verify_item(2, "item_key"));
    ASSERT_TRUE(!bundle.verify_item(3, "item_key")); // out of range
    ASSERT_TRUE(!bundle.verify_item(-1, "item_key"));
    return true;
}

TEST(signed_bundle_empty) {
    std::vector<std::pair<std::string, std::vector<u8>>> items;
    auto bundle = SignedBundle::create_from_data(items, "empty_key");
    ASSERT_EQ(bundle.item_count(), 0);
    ASSERT_TRUE(bundle.verify("empty_key"));
    return true;
}

// ============================================================================
// SecureString tests
// ============================================================================

TEST(secure_string_basic) {
    SecureString ss("hello secure world");
    ASSERT_EQ(ss.size(), static_cast<size_t>(18));
    ASSERT_TRUE(!ss.empty());
    ASSERT_EQ(ss.view(), "hello secure world");
    ASSERT_EQ(ss.to_string(), "hello secure world");
    return true;
}

TEST(secure_string_zeroize) {
    SecureString ss("sensitive data");
    ASSERT_EQ(ss.size(), static_cast<size_t>(14));
    ss.zeroize();
    ASSERT_EQ(ss.size(), static_cast<size_t>(0));
    ASSERT_TRUE(ss.empty());
    return true;
}

TEST(secure_string_copy) {
    SecureString original("copy me");
    SecureString copy = original;
    ASSERT_TRUE(copy == original);
    ASSERT_EQ(copy.view(), "copy me");
    return true;
}

TEST(secure_string_move) {
    SecureString original("move me");
    SecureString moved = std::move(original);
    ASSERT_EQ(moved.view(), "move me");
    ASSERT_TRUE(original.empty());
    return true;
}

TEST(secure_string_equality) {
    SecureString a("same");
    SecureString b("same");
    SecureString c("different");
    ASSERT_TRUE(a == b);
    ASSERT_TRUE(a != c);
    return true;
}

// ============================================================================
// SecureAllocator tests
// ============================================================================

TEST(secure_allocator_basic) {
    SecureBytes buf;
    buf.push_back(0xAA);
    buf.push_back(0xBB);
    buf.push_back(0xCC);
    ASSERT_EQ(buf.size(), static_cast<size_t>(3));
    ASSERT_EQ(buf[0], static_cast<u8>(0xAA));
    ASSERT_EQ(buf[1], static_cast<u8>(0xBB));
    ASSERT_EQ(buf[2], static_cast<u8>(0xCC));
    return true;
}

// ============================================================================
// KeyStore tests
// ============================================================================

TEST(keystore_set_get) {
    KeyStore store("master_password");
    store.set("api_key", "sk-1234567890abcdef");
    auto result = store.get("api_key");
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), "sk-1234567890abcdef");
    return true;
}

TEST(keystore_overwrite) {
    KeyStore store("password");
    store.set("token", "old_value");
    store.set("token", "new_value");
    auto result = store.get("token");
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), "new_value");
    ASSERT_EQ(store.size(), 1);
    return true;
}

TEST(keystore_not_found) {
    KeyStore store("password");
    auto result = store.get("nonexistent");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::NotFound);
    return true;
}

TEST(keystore_contains_remove) {
    KeyStore store("password");
    store.set("key1", "val1");
    store.set("key2", "val2");
    ASSERT_TRUE(store.contains("key1"));
    ASSERT_TRUE(store.contains("key2"));
    ASSERT_TRUE(!store.contains("key3"));

    ASSERT_TRUE(store.remove("key1"));
    ASSERT_TRUE(!store.contains("key1"));
    ASSERT_TRUE(!store.remove("key1")); // already removed
    ASSERT_EQ(store.size(), 1);
    return true;
}

TEST(keystore_keys_list) {
    KeyStore store("password");
    store.set("alpha", "a");
    store.set("beta", "b");
    store.set("gamma", "c");
    auto k = store.keys();
    ASSERT_EQ(static_cast<i32>(k.size()), 3);
    // Check all present
    bool found_a = false, found_b = false, found_g = false;
    for (const auto& key : k) {
        if (key == "alpha") found_a = true;
        if (key == "beta") found_b = true;
        if (key == "gamma") found_g = true;
    }
    ASSERT_TRUE(found_a && found_b && found_g);
    return true;
}

TEST(keystore_clear) {
    KeyStore store("password");
    store.set("a", "1");
    store.set("b", "2");
    ASSERT_EQ(store.size(), 2);
    store.clear();
    ASSERT_EQ(store.size(), 0);
    ASSERT_TRUE(!store.contains("a"));
    return true;
}

TEST(keystore_change_password) {
    KeyStore store("old_password");
    store.set("secret", "my_api_key_12345");
    store.change_password("new_password");

    // Should still be able to read with new internal key
    auto result = store.get("secret");
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), "my_api_key_12345");
    return true;
}

TEST(keystore_multiple_values) {
    KeyStore store("password");
    store.set("key1", "short");
    store.set("key2", "a somewhat longer value with spaces and stuff");
    store.set("key3", ""); // empty value

    auto r1 = store.get("key1");
    auto r2 = store.get("key2");
    auto r3 = store.get("key3");
    ASSERT_TRUE(r1.ok());
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(r3.ok());
    ASSERT_EQ(r1.value(), "short");
    ASSERT_EQ(r2.value(), "a somewhat longer value with spaces and stuff");
    ASSERT_EQ(r3.value(), "");
    return true;
}

// ============================================================================
// CredentialManager tests
// ============================================================================

TEST(credential_manager_not_initialized) {
    auto& mgr = CredentialManager::instance();
    mgr.clear();
    ASSERT_TRUE(!mgr.is_initialized());
    auto result = mgr.store("svc", "key", "val");
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::FailedPrecondition);
    return true;
}

TEST(credential_manager_store_retrieve) {
    auto& mgr = CredentialManager::instance();
    mgr.clear();
    auto init = mgr.initialize("master_pw");
    ASSERT_TRUE(init.ok());
    ASSERT_TRUE(mgr.is_initialized());

    auto store_result = mgr.store("github", "api_token", "ghp_abc123");
    ASSERT_TRUE(store_result.ok());

    auto retrieve_result = mgr.retrieve("github", "api_token");
    ASSERT_TRUE(retrieve_result.ok());
    ASSERT_EQ(retrieve_result.value(), "ghp_abc123");

    mgr.clear();
    return true;
}

TEST(credential_manager_multiple_services) {
    auto& mgr = CredentialManager::instance();
    mgr.clear();
    mgr.initialize("pw");

    mgr.store("aws", "access_key", "AKIA...");
    mgr.store("aws", "secret_key", "wJal...");
    mgr.store("docker", "token", "dckr_pat_...");

    auto svcs = mgr.services();
    ASSERT_EQ(static_cast<i32>(svcs.size()), 2);

    auto aws_keys = mgr.keys_for_service("aws");
    ASSERT_EQ(static_cast<i32>(aws_keys.size()), 2);

    auto docker_keys = mgr.keys_for_service("docker");
    ASSERT_EQ(static_cast<i32>(docker_keys.size()), 1);

    mgr.clear();
    return true;
}

TEST(credential_manager_remove) {
    auto& mgr = CredentialManager::instance();
    mgr.clear();
    mgr.initialize("pw");

    mgr.store("svc", "key1", "val1");
    mgr.store("svc", "key2", "val2");

    ASSERT_TRUE(mgr.remove("svc", "key1"));
    auto r = mgr.retrieve("svc", "key1");
    ASSERT_TRUE(!r.ok());

    auto r2 = mgr.retrieve("svc", "key2");
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(r2.value(), "val2");

    mgr.clear();
    return true;
}

// ============================================================================
// HMAC convenience wrapper test
// ============================================================================

TEST(hmac_sha256_string_convenience) {
    auto result = hmac_sha256("Jefe", "what do ya want for nothing?");
    u8 expected[32] = {
        0x5b,0xdc,0xc1,0x46,0xbf,0x60,0x75,0x4e,
        0x6a,0x04,0x24,0x26,0x08,0x95,0x75,0xc7,
        0x5a,0x00,0x3f,0x08,0x9d,0x27,0x39,0x83,
        0x9d,0xec,0x58,0xb9,0x64,0xec,0x38,0x43,
    };
    ASSERT_TRUE(std::memcmp(result.data(), expected, 32) == 0);
    return true;
}
