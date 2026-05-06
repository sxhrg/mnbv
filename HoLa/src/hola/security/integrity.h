// hola/security/integrity.h - File integrity verification and plugin sandbox
#pragma once

#include "hola/security/hash.h"
#include "hola/security/permissions.h"
#include "hola/core/status.h"
#include <array>
#include <string>
#include <vector>
#include <unordered_map>

namespace hola::security {

// File integrity manifest - tracks hashes of project files
class IntegrityManifest {
public:
    struct Entry {
        std::string path;
        SHA256Hash hash;
        i64 file_size = 0;
        i64 modified_time = 0;
    };

    // Add a file to the manifest (computes hash)
    Result<void> add_file(std::string_view path);

    // Verify a file against stored hash
    enum class VerifyResult { Ok, Modified, Missing, New };
    VerifyResult verify_file(std::string_view path) const;

    // Verify all files in manifest
    struct VerifyReport {
        std::vector<std::string> ok_files;
        std::vector<std::string> modified_files;
        std::vector<std::string> missing_files;
        bool all_ok() const { return modified_files.empty() && missing_files.empty(); }
    };
    VerifyReport verify_all() const;

    // Save/load manifest
    Result<void> save(std::string_view path) const;
    static Result<IntegrityManifest> load(std::string_view path);

    i32 entry_count() const;
    void clear();

    // Access entries for testing
    const std::unordered_map<std::string, Entry>& entries() const { return entries_; }

private:
    std::unordered_map<std::string, Entry> entries_;
};

struct PluginSignatureSidecar {
    i64 schema_version = 1;
    std::string plugin_name;
    std::string plugin_version = "unknown";
    std::string plugin_file_name;
    SHA256Hash content_hash;
    i64 file_size = 0;
    std::array<u8, 32> signature{};
};

struct PluginValidationOptions {
    std::string signature_key;
};

std::string default_plugin_signature_path(std::string_view plugin_path);
Result<PluginSignatureSidecar> sign_plugin(std::string_view plugin_path,
                                           std::string_view signature_key,
                                           std::string_view plugin_version = {});
Result<void> save_plugin_signature(std::string_view path,
                                   const PluginSignatureSidecar& sidecar);
Result<PluginSignatureSidecar> load_plugin_signature(std::string_view path);
Result<bool> verify_plugin_signature(std::string_view plugin_path,
                                     const PluginSignatureSidecar& sidecar,
                                     std::string_view signature_key);

// Validate a plugin/script before loading
struct PluginValidation {
    bool signature_valid = false;
    bool signature_present = false;
    bool hash_matches = false;
    bool permissions_ok = false;
    std::string plugin_name;
    std::string plugin_version;
    std::string signature_path;
    std::vector<std::string> warnings;
};

Result<PluginValidation> validate_plugin(std::string_view plugin_path,
                                         const SecurityContext& context,
                                         const PluginValidationOptions& options = {});

} // namespace hola::security
