// hola/security/signature.h - Digital signatures and tamper detection
#pragma once

#include "hola/security/hash.h"
#include "hola/security/crypto.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <unordered_map>

namespace hola::security {

// Compute HMAC-SHA256 convenience wrapper (key as string_view)
inline std::array<u8, 32> hmac_sha256(std::string_view key, std::string_view data) {
    return hmac_sha256(
        reinterpret_cast<const u8*>(key.data()), key.size(),
        reinterpret_cast<const u8*>(data.data()), data.size());
}

// Sign and verify project files using HMAC-SHA256
class ProjectSignature {
public:
    explicit ProjectSignature(std::string_view secret_key);

    // Sign arbitrary data, returns 32-byte HMAC
    std::array<u8, 32> sign(const u8* data, size_t size) const;
    std::array<u8, 32> sign(std::string_view data) const;

    // Verify data against a signature (constant-time comparison)
    bool verify(const u8* data, size_t size, const std::array<u8, 32>& signature) const;
    bool verify(std::string_view data, const std::array<u8, 32>& signature) const;

    // Sign a file by its path (reads and hashes content)
    Result<std::array<u8, 32>> sign_file(std::string_view path) const;

    // Verify a file against a known signature
    Result<bool> verify_file(std::string_view path, const std::array<u8, 32>& signature) const;

private:
    std::string key_;
};

// Entry in a signed manifest
struct ManifestEntry {
    std::string path;
    SHA256Hash content_hash;
    i64 file_size = 0;
    std::array<u8, 32> signature{}; // HMAC of (path + content_hash)
};

// Create signed manifests of file hashes for tamper detection
class ManifestSigner {
public:
    explicit ManifestSigner(std::string_view secret_key);

    // Add a file to the manifest (computes hash + signs)
    Result<void> add_file(std::string_view path);

    // Add data with a virtual path
    void add_data(std::string_view path, const u8* data, size_t size);

    // Verify a single entry
    bool verify_entry(const ManifestEntry& entry) const;

    // Verify all entries against current files on disk
    struct VerifyReport {
        std::vector<std::string> ok;
        std::vector<std::string> tampered;   // signature mismatch
        std::vector<std::string> modified;   // content changed
        std::vector<std::string> missing;    // file not found
        bool all_ok() const { return tampered.empty() && modified.empty() && missing.empty(); }
    };
    VerifyReport verify_all() const;

    // Serialize/deserialize manifest
    Result<void> save(std::string_view path) const;
    static Result<ManifestSigner> load(std::string_view path, std::string_view secret_key);

    // Access
    const std::vector<ManifestEntry>& entries() const { return entries_; }
    i32 entry_count() const { return static_cast<i32>(entries_.size()); }
    void clear() { entries_.clear(); }

private:
    std::string key_;
    std::vector<ManifestEntry> entries_;

    std::array<u8, 32> compute_entry_signature(std::string_view path, const SHA256Hash& hash) const;
};

// Package files with their signatures into a bundle
struct SignedBundle {
    struct Item {
        std::string path;
        std::vector<u8> data;
        std::array<u8, 32> signature{};
    };

    std::vector<Item> items;
    std::array<u8, 32> bundle_signature{}; // HMAC over all item signatures

    // Create a bundle from files
    static Result<SignedBundle> create(const std::vector<std::string>& paths,
                                       std::string_view secret_key);

    // Create a bundle from in-memory data
    static SignedBundle create_from_data(
        const std::vector<std::pair<std::string, std::vector<u8>>>& items,
        std::string_view secret_key);

    // Verify the entire bundle
    bool verify(std::string_view secret_key) const;

    // Verify a single item
    bool verify_item(i32 index, std::string_view secret_key) const;

    // Serialize/deserialize
    Result<void> save(std::string_view path) const;
    static Result<SignedBundle> load(std::string_view path);

    i32 item_count() const { return static_cast<i32>(items.size()); }
};

} // namespace hola::security
