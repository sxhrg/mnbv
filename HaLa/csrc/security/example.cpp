#include "security/crypto/symmetric.hpp"
#include "security/crypto/hash.hpp"
#include "security/crypto/asymmetric.hpp"
#include "security/crypto/kdf.hpp"
#include "security/auth/auth.hpp"
#include "security/protection/protection.hpp"
#include <iostream>
#include <iomanip>

using namespace hala::security;

void print_hex(const std::vector<uint8_t>& data) {
    for (auto b : data) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(b);
    }
    std::cout << std::dec << std::endl;
}

void test_symmetric_encryption() {
    std::cout << "=== Symmetric Encryption Test ===" << std::endl;

    // Generate key and IV
    auto key = SecureRandom::generate_bytes(32);
    auto iv = SecureRandom::generate_bytes(12);

    std::string plaintext = "Hello, World! This is a secret message.";
    std::cout << "Plaintext: " << plaintext << std::endl;

    // Encrypt
    auto ciphertext = crypto::SymmetricCipher::encrypt(
        crypto::SymmetricAlgorithm::AES_256_GCM,
        reinterpret_cast<const uint8_t*>(plaintext.data()), plaintext.size(),
        key.data(), key.size(),
        iv.data(), iv.size()
    );

    std::cout << "Ciphertext: ";
    print_hex(ciphertext);

    // Decrypt
    size_t tag_size = crypto::SymmetricCipher::get_tag_size(
        crypto::SymmetricAlgorithm::AES_256_GCM);
    auto decrypted = crypto::SymmetricCipher::decrypt(
        crypto::SymmetricAlgorithm::AES_256_GCM,
        ciphertext.data(), ciphertext.size() - tag_size,
        key.data(), key.size(),
        iv.data(), iv.size(),
        ciphertext.data() + ciphertext.size() - tag_size, tag_size
    );

    std::string decrypted_text(reinterpret_cast<const char*>(decrypted.data()),
                               decrypted.size());
    std::cout << "Decrypted: " << decrypted_text << std::endl;
    std::cout << "Match: " << (plaintext == decrypted_text ? "YES" : "NO") << std::endl;
    std::cout << std::endl;
}

void test_hash() {
    std::cout << "=== Hash Test ===" << std::endl;

    std::string data = "The quick brown fox jumps over the lazy dog";
    std::cout << "Data: " << data << std::endl;

    // SHA-256
    auto hash = crypto::Hash::compute(
        crypto::HashAlgorithm::SHA256,
        reinterpret_cast<const uint8_t*>(data.data()),
        data.size()
    );

    std::cout << "SHA-256: ";
    print_hex(hash);

    // HMAC
    auto key = SecureRandom::generate_bytes(32);
    auto mac = crypto::HMAC::compute(
        crypto::HashAlgorithm::SHA256,
        key.data(), key.size(),
        reinterpret_cast<const uint8_t*>(data.data()),
        data.size()
    );

    std::cout << "HMAC-SHA256: ";
    print_hex(mac);
    std::cout << std::endl;
}

void test_asymmetric() {
    std::cout << "=== Asymmetric Encryption Test ===" << std::endl;

    // Generate key pair
    crypto::PrivateKey private_key;
    private_key.generate(crypto::KeyType::RSA_2048);
    std::cout << "Generated RSA-2048 key pair" << std::endl;

    auto public_key = private_key.get_public_key();

    // Sign
    std::string message = "Important message to sign";
    auto signature = private_key.sign(
        reinterpret_cast<const uint8_t*>(message.data()),
        message.size()
    );

    std::cout << "Signature: ";
    print_hex(signature);

    // Verify
    bool valid = public_key.verify(
        reinterpret_cast<const uint8_t*>(message.data()),
        message.size(),
        signature.data(),
        signature.size()
    );

    std::cout << "Signature valid: " << (valid ? "YES" : "NO") << std::endl;
    std::cout << std::endl;
}

void test_kdf() {
    std::cout << "=== Key Derivation Test ===" << std::endl;

    std::string password = "my_secure_password";
    auto salt = SecureRandom::generate_bytes(16);

    // PBKDF2
    auto derived_key = crypto::KDF::pbkdf2(
        crypto::KDFAlgorithm::PBKDF2_SHA256,
        reinterpret_cast<const uint8_t*>(password.data()), password.size(),
        salt.data(), salt.size(),
        100000,
        32
    );

    std::cout << "Derived key (PBKDF2): ";
    print_hex(derived_key);

    // HKDF
    auto hkdf_key = crypto::KDF::hkdf(
        crypto::KDFAlgorithm::HKDF_SHA256,
        derived_key.data(), derived_key.size(),
        salt.data(), salt.size(),
        reinterpret_cast<const uint8_t*>("context"), 7,
        32
    );

    std::cout << "Derived key (HKDF): ";
    print_hex(hkdf_key);
    std::cout << std::endl;
}

void test_authentication() {
    std::cout << "=== Authentication Test ===" << std::endl;

    auth::Authenticator authenticator;

    // Create users
    authenticator.create_user("alice", "password123", auth::Role::USER,
                             auth::Permission::READ | auth::Permission::WRITE);
    std::cout << "Created user: alice" << std::endl;

    authenticator.create_user("bob", "secret456", auth::Role::ADMIN,
                             auth::Permission::ALL);
    std::cout << "Created user: bob" << std::endl;

    // Authenticate
    auto token = authenticator.authenticate("alice", "password123");
    std::cout << "Token: " << token.token << std::endl;
    std::cout << "Valid: " << (token.is_valid() ? "YES" : "NO") << std::endl;

    // Get user info
    auto user_info = authenticator.get_user_info(token.token);
    std::cout << "User ID: " << user_info.user_id << std::endl;
    std::cout << "Username: " << user_info.username << std::endl;
    std::cout << std::endl;
}

void test_acl() {
    std::cout << "=== Access Control Test ===" << std::endl;

    auth::ACL acl;

    // Grant permissions
    acl.grant("user1", "/data/file1.txt", auth::Permission::READ);
    acl.grant("user1", "/data/file2.txt",
             auth::Permission::READ | auth::Permission::WRITE);
    acl.grant("user2", "/data/file1.txt", auth::Permission::ALL);

    // Check permissions
    std::cout << "user1 can read /data/file1.txt: "
              << (acl.check("user1", "/data/file1.txt", auth::Permission::READ) ? "YES" : "NO")
              << std::endl;

    std::cout << "user1 can write /data/file1.txt: "
              << (acl.check("user1", "/data/file1.txt", auth::Permission::WRITE) ? "YES" : "NO")
              << std::endl;

    std::cout << "user1 can write /data/file2.txt: "
              << (acl.check("user1", "/data/file2.txt", auth::Permission::WRITE) ? "YES" : "NO")
              << std::endl;

    std::cout << "user2 can delete /data/file1.txt: "
              << (acl.check("user2", "/data/file1.txt", auth::Permission::DELETE) ? "YES" : "NO")
              << std::endl;
    std::cout << std::endl;
}

void test_data_protection() {
    std::cout << "=== Data Protection Test ===" << std::endl;

    protection::DataProtection dp;
    dp.generate_master_key();

    // Encrypt sensitive data
    std::string sensitive = "Credit card: 1234-5678-9012-3456";
    std::cout << "Original: " << sensitive << std::endl;

    auto encrypted = dp.encrypt_string(sensitive);
    std::cout << "Encrypted: ";
    print_hex(encrypted);

    // Decrypt
    auto decrypted = dp.decrypt_string(encrypted.data(), encrypted.size());
    std::cout << "Decrypted: " << decrypted << std::endl;
    std::cout << "Match: " << (sensitive == decrypted ? "YES" : "NO") << std::endl;
    std::cout << std::endl;
}

void test_secure_string() {
    std::cout << "=== Secure String Test ===" << std::endl;

    protection::SecureString password("my_secret_password");
    std::cout << "Password: " << password.c_str() << std::endl;
    std::cout << "Length: " << password.size() << std::endl;

    password.append("_extended");
    std::cout << "After append: " << password.c_str() << std::endl;

    // Will be automatically zeroed on destruction
    std::cout << std::endl;
}

int main() {
    try {
        test_symmetric_encryption();
        test_hash();
        test_asymmetric();
        test_kdf();
        test_authentication();
        test_acl();
        test_data_protection();
        test_secure_string();

        std::cout << "All tests completed successfully!" << std::endl;
        return 0;

    } catch (const SecurityException& e) {
        std::cerr << "Security error: " << e.what() << std::endl;
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
