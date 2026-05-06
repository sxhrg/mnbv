// hola/security/signature.cpp - Digital signatures and tamper detection
#include "hola/security/signature.h"
#include "hola/core/file_io.h"
#include <fstream>
#include <cstring>
#include <filesystem>

namespace hola::security {

// ============================================================================
// ProjectSignature
// ============================================================================

ProjectSignature::ProjectSignature(std::string_view secret_key) : key_(secret_key) {}

std::array<u8, 32> ProjectSignature::sign(const u8* data, size_t size) const {
    return hmac_sha256(reinterpret_cast<const u8*>(key_.data()), key_.size(), data, size);
}

std::array<u8, 32> ProjectSignature::sign(std::string_view data) const {
    return sign(reinterpret_cast<const u8*>(data.data()), data.size());
}

bool ProjectSignature::verify(const u8* data, size_t size, const std::array<u8, 32>& sig) const {
    auto computed = sign(data, size);
    return constant_time_equal(computed.data(), sig.data(), 32);
}

bool ProjectSignature::verify(std::string_view data, const std::array<u8, 32>& sig) const {
    return verify(reinterpret_cast<const u8*>(data.data()), data.size(), sig);
}

Result<std::array<u8, 32>> ProjectSignature::sign_file(std::string_view path) const {
    auto content = hola::io::read_binary_file(path);
    if (!content.ok()) return Status::io_error("Failed to read file for signing", "security");
    return sign(content.value().data(), content.value().size());
}

Result<bool> ProjectSignature::verify_file(std::string_view path, const std::array<u8, 32>& sig) const {
    auto content = hola::io::read_binary_file(path);
    if (!content.ok()) return Status::io_error("Failed to read file for verification", "security");
    return verify(content.value().data(), content.value().size(), sig);
}

// ============================================================================
// ManifestSigner
// ============================================================================

ManifestSigner::ManifestSigner(std::string_view secret_key) : key_(secret_key) {}

std::array<u8, 32> ManifestSigner::compute_entry_signature(
    std::string_view path, const SHA256Hash& hash) const {
    // Sign: path || content_hash
    std::string msg(path);
    msg.append(reinterpret_cast<const char*>(hash.bytes.data()), 32);
    return hmac_sha256(reinterpret_cast<const u8*>(key_.data()), key_.size(),
                       reinterpret_cast<const u8*>(msg.data()), msg.size());
}

Result<void> ManifestSigner::add_file(std::string_view path) {
    auto hash_result = sha256_file(path);
    if (!hash_result.ok()) return hash_result.error();
    ManifestEntry entry;
    entry.path = std::string(path);
    entry.content_hash = hash_result.value();
    std::error_code ec;
    entry.file_size = static_cast<i64>(
        std::filesystem::file_size(std::filesystem::path(std::string(path)), ec));
    if (ec) entry.file_size = 0;
    entry.signature = compute_entry_signature(path, entry.content_hash);
    entries_.push_back(std::move(entry));
    return {};
}

void ManifestSigner::add_data(std::string_view path, const u8* data, size_t size) {
    ManifestEntry entry;
    entry.path = std::string(path);
    entry.content_hash = sha256(data, size);
    entry.file_size = static_cast<i64>(size);
    entry.signature = compute_entry_signature(path, entry.content_hash);
    entries_.push_back(std::move(entry));
}

bool ManifestSigner::verify_entry(const ManifestEntry& entry) const {
    auto expected = compute_entry_signature(entry.path, entry.content_hash);
    return constant_time_equal(expected.data(), entry.signature.data(), 32);
}

ManifestSigner::VerifyReport ManifestSigner::verify_all() const {
    VerifyReport report;
    for (const auto& entry : entries_) {
        if (!verify_entry(entry)) {
            report.tampered.push_back(entry.path);
            continue;
        }
        auto hr = sha256_file(entry.path);
        if (!hr.ok()) {
            report.missing.push_back(entry.path);
            continue;
        }
        if (hr.value() == entry.content_hash)
            report.ok.push_back(entry.path);
        else
            report.modified.push_back(entry.path);
    }
    return report;
}

Result<void> ManifestSigner::save(std::string_view path) const {
    std::ofstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to create manifest: " + std::string(path), "security");
    }

    u32 count = static_cast<u32>(entries_.size());
    file.write(reinterpret_cast<const char*>(&count), 4);

    for (const auto& entry : entries_) {
        u32 path_len = static_cast<u32>(entry.path.size());
        file.write(reinterpret_cast<const char*>(&path_len), 4);
        file.write(entry.path.data(), path_len);
        file.write(reinterpret_cast<const char*>(entry.content_hash.bytes.data()), 32);
        file.write(reinterpret_cast<const char*>(&entry.file_size), 8);
        file.write(reinterpret_cast<const char*>(entry.signature.data()), 32);
    }
    return {};
}

Result<ManifestSigner> ManifestSigner::load(std::string_view path,
                                             std::string_view secret_key) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to open manifest: " + std::string(path), "security");
    }

    ManifestSigner signer(secret_key);

    u32 count = 0;
    file.read(reinterpret_cast<char*>(&count), 4);
    if (!file.good()) {
        return Status::parse_error("Failed to read manifest header", "security");
    }

    for (u32 i = 0; i < count; ++i) {
        ManifestEntry entry;
        u32 path_len = 0;
        file.read(reinterpret_cast<char*>(&path_len), 4);
        if (path_len > 4096) {
            return Status::parse_error("Manifest path too long", "security");
        }
        entry.path.resize(path_len);
        file.read(entry.path.data(), path_len);
        file.read(reinterpret_cast<char*>(entry.content_hash.bytes.data()), 32);
        file.read(reinterpret_cast<char*>(&entry.file_size), 8);
        file.read(reinterpret_cast<char*>(entry.signature.data()), 32);

        if (!file.good()) {
            return Status::parse_error("Truncated manifest entry", "security");
        }
        signer.entries_.push_back(std::move(entry));
    }
    return signer;
}

// ============================================================================
// SignedBundle
// ============================================================================

Result<SignedBundle> SignedBundle::create(const std::vector<std::string>& paths,
                                          std::string_view secret_key) {
    ProjectSignature signer(secret_key);
    SignedBundle bundle;
    SHA256Hasher bh;
    for (const auto& p : paths) {
        auto content = hola::io::read_binary_file(p);
        if (!content.ok()) return content.error();
        Item item;
        item.path = p;
        item.data = std::move(content.value());
        item.signature = signer.sign(item.data.data(), item.data.size());
        bh.update(item.signature.data(), 32);
        bundle.items.push_back(std::move(item));
    }
    auto combined = bh.finalize();
    bundle.bundle_signature = hmac_sha256(
        reinterpret_cast<const u8*>(secret_key.data()), secret_key.size(),
        combined.bytes.data(), 32);
    return bundle;
}

SignedBundle SignedBundle::create_from_data(
    const std::vector<std::pair<std::string, std::vector<u8>>>& items,
    std::string_view secret_key) {
    ProjectSignature signer(secret_key);
    SignedBundle bundle;
    SHA256Hasher bh;
    for (const auto& [path, data] : items) {
        Item item;
        item.path = path;
        item.data = data;
        item.signature = signer.sign(data.data(), data.size());
        bh.update(item.signature.data(), 32);
        bundle.items.push_back(std::move(item));
    }
    auto combined = bh.finalize();
    bundle.bundle_signature = hmac_sha256(
        reinterpret_cast<const u8*>(secret_key.data()), secret_key.size(),
        combined.bytes.data(), 32);
    return bundle;
}

bool SignedBundle::verify(std::string_view secret_key) const {
    ProjectSignature signer(secret_key);
    SHA256Hasher bh;
    for (const auto& item : items) {
        if (!signer.verify(item.data.data(), item.data.size(), item.signature))
            return false;
        bh.update(item.signature.data(), 32);
    }
    auto combined = bh.finalize();
    auto expected = hmac_sha256(
        reinterpret_cast<const u8*>(secret_key.data()), secret_key.size(),
        combined.bytes.data(), 32);
    return constant_time_equal(expected.data(), bundle_signature.data(), 32);
}

bool SignedBundle::verify_item(i32 index, std::string_view secret_key) const {
    if (index < 0 || index >= static_cast<i32>(items.size())) return false;
    ProjectSignature signer(secret_key);
    return signer.verify(items[index].data.data(), items[index].data.size(),
                         items[index].signature);
}

Result<void> SignedBundle::save(std::string_view path) const {
    std::ofstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to create bundle: " + std::string(path), "security");
    }

    file.write("HBDL", 4);
    u32 count = static_cast<u32>(items.size());
    file.write(reinterpret_cast<const char*>(&count), 4);
    file.write(reinterpret_cast<const char*>(bundle_signature.data()), 32);

    for (const auto& item : items) {
        u32 path_len = static_cast<u32>(item.path.size());
        u64 data_len = item.data.size();
        file.write(reinterpret_cast<const char*>(&path_len), 4);
        file.write(item.path.data(), path_len);
        file.write(reinterpret_cast<const char*>(&data_len), 8);
        file.write(reinterpret_cast<const char*>(item.data.data()),
                   static_cast<std::streamsize>(data_len));
        file.write(reinterpret_cast<const char*>(item.signature.data()), 32);
    }
    return {};
}

Result<SignedBundle> SignedBundle::load(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to open bundle: " + std::string(path), "security");
    }

    char magic[4];
    file.read(magic, 4);
    if (std::memcmp(magic, "HBDL", 4) != 0) {
        return Status::parse_error("Invalid bundle magic", "security");
    }

    SignedBundle bundle;
    u32 count = 0;
    file.read(reinterpret_cast<char*>(&count), 4);
    file.read(reinterpret_cast<char*>(bundle.bundle_signature.data()), 32);

    for (u32 i = 0; i < count; ++i) {
        Item item;
        u32 path_len = 0;
        file.read(reinterpret_cast<char*>(&path_len), 4);
        if (path_len > 4096) {
            return Status::parse_error("Bundle path too long", "security");
        }
        item.path.resize(path_len);
        file.read(item.path.data(), path_len);

        u64 data_len = 0;
        file.read(reinterpret_cast<char*>(&data_len), 8);
        if (data_len > 256 * 1024 * 1024) {
            return Status::parse_error("Bundle item too large", "security");
        }
        item.data.resize(static_cast<size_t>(data_len));
        file.read(reinterpret_cast<char*>(item.data.data()),
                  static_cast<std::streamsize>(data_len));
        file.read(reinterpret_cast<char*>(item.signature.data()), 32);

        if (!file.good()) {
            return Status::parse_error("Truncated bundle", "security");
        }
        bundle.items.push_back(std::move(item));
    }
    return bundle;
}

} // namespace hola::security
