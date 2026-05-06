// hola/security/integrity.cpp - File integrity verification and plugin sandbox
#include "hola/security/integrity.h"
#include "hola/core/file_io.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/core/logger.h"
#include "hola/core/path_utils.h"
#include "hola/security/signature.h"

#include <fstream>
#include <sstream>
#include <filesystem>

namespace hola::security {

namespace {

constexpr std::string_view kDomain = "security.integrity";
constexpr i64 kPluginSignatureSchemaVersion = 1;

u8 decode_hex_nibble(char c) {
    if (c >= '0' && c <= '9') return static_cast<u8>(c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<u8>(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return static_cast<u8>(c - 'A' + 10);
    return 0xFF;
}

template <size_t N>
Result<std::array<u8, N>> hex_to_bytes(std::string_view hex, std::string_view field_name) {
    if (hex.size() != N * 2) {
        return Status::parse_error(std::string(field_name) + " must contain " +
                                       std::to_string(N * 2) + " hex characters",
                                   std::string(kDomain));
    }

    std::array<u8, N> bytes{};
    for (size_t i = 0; i < N; ++i) {
        const u8 hi = decode_hex_nibble(hex[i * 2]);
        const u8 lo = decode_hex_nibble(hex[i * 2 + 1]);
        if (hi == 0xFF || lo == 0xFF) {
            return Status::parse_error(std::string(field_name) + " contains invalid hex data",
                                       std::string(kDomain));
        }
        bytes[i] = static_cast<u8>((hi << 4) | lo);
    }
    return bytes;
}

template <size_t N>
std::string bytes_to_hex(const std::array<u8, N>& bytes) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string text;
    text.resize(N * 2);
    for (size_t i = 0; i < N; ++i) {
        text[i * 2] = kHex[(bytes[i] >> 4) & 0x0F];
        text[i * 2 + 1] = kHex[bytes[i] & 0x0F];
    }
    return text;
}

bool skip_if_nested(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return true;
}

std::string plugin_signature_payload(const PluginSignatureSidecar& sidecar) {
    return std::to_string(sidecar.schema_version) + "\n" +
           sidecar.plugin_name + "\n" +
           sidecar.plugin_version + "\n" +
           sidecar.plugin_file_name + "\n" +
           std::to_string(sidecar.file_size) + "\n" +
           sidecar.content_hash.to_hex();
}

std::string plugin_name_from_path(const std::filesystem::path& plugin_path) {
    const std::string stem = plugin_path.stem().string();
    return stem.empty() ? plugin_path.filename().string() : stem;
}

} // namespace

// ============================================================================
// IntegrityManifest
// ============================================================================

Result<void> IntegrityManifest::add_file(std::string_view path) {
    auto hash_result = sha256_file(path);
    if (!hash_result.ok()) {
        return hash_result.error();
    }

    Entry entry;
    entry.path = std::string(path);
    entry.hash = hash_result.value();

    std::error_code ec;
    auto fsize = std::filesystem::file_size(std::filesystem::path(std::string(path)), ec);
    if (!ec) {
        entry.file_size = static_cast<i64>(fsize);
    }

    auto ftime = std::filesystem::last_write_time(std::filesystem::path(std::string(path)), ec);
    if (!ec) {
        const auto file_clock_now = decltype(ftime)::clock::now();
        const auto system_clock_now = std::chrono::system_clock::now();
        auto sctp = std::chrono::time_point_cast<std::chrono::seconds>(
            system_clock_now + (ftime - file_clock_now));
        entry.modified_time = sctp.time_since_epoch().count();
    }

    entries_[std::string(path)] = std::move(entry);
    HOLA_INFO("integrity: added file '%s' to manifest", std::string(path).c_str());
    return {};
}

IntegrityManifest::VerifyResult IntegrityManifest::verify_file(std::string_view path) const {
    auto it = entries_.find(std::string(path));
    if (it == entries_.end()) {
        return VerifyResult::New;
    }

    auto hash_result = sha256_file(path);
    if (!hash_result.ok()) {
        return VerifyResult::Missing;
    }

    if (hash_result.value() == it->second.hash) {
        return VerifyResult::Ok;
    }
    return VerifyResult::Modified;
}

IntegrityManifest::VerifyReport IntegrityManifest::verify_all() const {
    VerifyReport report;
    for (const auto& [path, entry] : entries_) {
        auto hash_result = sha256_file(path);
        if (!hash_result.ok()) {
            report.missing_files.push_back(path);
            continue;
        }
        if (hash_result.value() == entry.hash) {
            report.ok_files.push_back(path);
        } else {
            report.modified_files.push_back(path);
        }
    }
    return report;
}

Result<void> IntegrityManifest::save(std::string_view path) const {
    JsonWriter w;
    w.begin_object();
    w.key("entries");
    w.begin_array();
    for (const auto& [key, entry] : entries_) {
        w.begin_object();
        w.write("path", entry.path);
        w.write("hash", entry.hash.to_hex());
        w.write("file_size", entry.file_size);
        w.write("modified_time", entry.modified_time);
        w.end_object();
    }
    w.end_array();
    w.end_object();

    std::ofstream file(std::string(path), std::ios::out | std::ios::trunc);
    if (!file.is_open()) {
        return Status::io_error("Failed to open manifest file for writing: " + std::string(path), "security");
    }
    file << w.to_string();
    if (!file.good()) {
        return Status::io_error("Failed to write manifest file: " + std::string(path), "security");
    }
    return {};
}

static SHA256Hash hex_to_hash(std::string_view hex) {
    const auto bytes_result = hex_to_bytes<32>(hex, "hash");
    if (!bytes_result.ok()) {
        return {};
    }

    SHA256Hash h{};
    h.bytes = bytes_result.value();
    return h;
}

Result<IntegrityManifest> IntegrityManifest::load(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::in);
    if (!file.is_open()) {
        return Status::io_error("Failed to open manifest file: " + std::string(path), "security");
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    std::string json_str = ss.str();

    JsonReader r(json_str);
    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root of manifest", "security");
    }

    IntegrityManifest manifest;

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("Expected key in manifest", "security");
        }
        auto key = std::string(r.string_value());
        if (key == "entries") {
            tok = r.next();
            if (tok != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("Expected array for entries", "security");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("Expected object in entries array", "security");
                }

                IntegrityManifest::Entry entry;
                while (true) {
                    tok = r.next();
                    if (tok == JsonReader::Token::ObjectEnd) break;
                    if (tok != JsonReader::Token::Key) {
                        return Status::parse_error("Expected key in entry", "security");
                    }
                    auto ekey = std::string(r.string_value());
                    if (ekey == "path") {
                        r.next();
                        entry.path = std::string(r.string_value());
                    } else if (ekey == "hash") {
                        r.next();
                        entry.hash = hex_to_hash(r.string_value());
                    } else if (ekey == "file_size") {
                        r.next();
                        entry.file_size = r.integer_value();
                    } else if (ekey == "modified_time") {
                        r.next();
                        entry.modified_time = r.integer_value();
                    } else {
                        auto skip_res = r.skip_value();
                        if (!skip_res.ok()) return skip_res.error();
                    }
                }
                manifest.entries_[entry.path] = std::move(entry);
            }
        } else {
            auto skip_res = r.skip_value();
            if (!skip_res.ok()) return skip_res.error();
        }
    }

    return manifest;
}

i32 IntegrityManifest::entry_count() const {
    return static_cast<i32>(entries_.size());
}

void IntegrityManifest::clear() {
    entries_.clear();
}

// ============================================================================
// Plugin signature sidecars
// ============================================================================

std::string default_plugin_signature_path(std::string_view plugin_path) {
    if (plugin_path.empty()) {
        return {};
    }
    return std::string(plugin_path) + ".sig.json";
}

Result<PluginSignatureSidecar> sign_plugin(std::string_view plugin_path,
                                           std::string_view signature_key,
                                           std::string_view plugin_version) {
    if (plugin_path.empty()) {
        return Status::invalid_argument("plugin path is empty", std::string(kDomain));
    }
    if (signature_key.empty()) {
        return Status::invalid_argument("signature key is empty", std::string(kDomain));
    }

    const auto fs_path = std::filesystem::path(std::string(plugin_path));
    std::error_code ec;
    const bool exists = std::filesystem::exists(fs_path, ec);
    if (ec) {
        return Status::io_error("Failed to inspect plugin file: " + std::string(plugin_path),
                                std::string(kDomain));
    }
    if (!exists) {
        return Status::not_found("Plugin file not found: " + std::string(plugin_path),
                                 std::string(kDomain));
    }

    const auto hash_result = sha256_file(plugin_path);
    if (!hash_result.ok()) {
        return hash_result.error();
    }

    PluginSignatureSidecar sidecar;
    sidecar.schema_version = kPluginSignatureSchemaVersion;
    sidecar.plugin_name = plugin_name_from_path(fs_path);
    sidecar.plugin_version = plugin_version.empty()
        ? std::string("unknown")
        : std::string(plugin_version);
    sidecar.plugin_file_name = fs_path.filename().string();
    sidecar.content_hash = hash_result.value();
    sidecar.file_size = static_cast<i64>(std::filesystem::file_size(fs_path, ec));
    if (ec) {
        sidecar.file_size = 0;
    }

    ProjectSignature signer(signature_key);
    sidecar.signature = signer.sign(plugin_signature_payload(sidecar));
    return sidecar;
}

Result<void> save_plugin_signature(std::string_view signature_path,
                                   const PluginSignatureSidecar& sidecar) {
    if (signature_path.empty()) {
        return Status::invalid_argument("signature path is empty", std::string(kDomain));
    }

    const auto parent = path::parent(signature_path);
    if (!parent.empty()) {
        HOLA_TRY(path::create_directories(parent));
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", sidecar.schema_version);
    writer.write("plugin_name", sidecar.plugin_name);
    writer.write("plugin_version", sidecar.plugin_version);
    writer.write("plugin_file_name", sidecar.plugin_file_name);
    writer.write("content_hash", sidecar.content_hash.to_hex());
    writer.write("file_size", sidecar.file_size);
    writer.write("signature", bytes_to_hex(sidecar.signature));
    writer.end_object();
    return io::write_text_file(std::string(signature_path), writer.to_string());
}

Result<PluginSignatureSidecar> load_plugin_signature(std::string_view path) {
    if (path.empty()) {
        return Status::invalid_argument("signature path is empty", std::string(kDomain));
    }

    const auto read_result = io::read_text_file(path);
    if (!read_result.ok()) {
        return read_result.error();
    }

    JsonReader reader(read_result.value());
    auto token = reader.next();
    if (token != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root of plugin signature",
                                   std::string(kDomain));
    }

    PluginSignatureSidecar sidecar;
    while (true) {
        token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("Expected key in plugin signature sidecar",
                                       std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "schema_version" && value_token == JsonReader::Token::Number) {
            sidecar.schema_version = reader.integer_value();
        } else if (key == "plugin_name" && value_token == JsonReader::Token::String) {
            sidecar.plugin_name = std::string(reader.string_value());
        } else if (key == "plugin_version" && value_token == JsonReader::Token::String) {
            sidecar.plugin_version = std::string(reader.string_value());
        } else if (key == "plugin_file_name" && value_token == JsonReader::Token::String) {
            sidecar.plugin_file_name = std::string(reader.string_value());
        } else if (key == "content_hash" && value_token == JsonReader::Token::String) {
            const auto bytes_result = hex_to_bytes<32>(reader.string_value(), "content_hash");
            if (!bytes_result.ok()) {
                return bytes_result.error();
            }
            sidecar.content_hash.bytes = bytes_result.value();
        } else if (key == "file_size" && value_token == JsonReader::Token::Number) {
            sidecar.file_size = reader.integer_value();
        } else if (key == "signature" && value_token == JsonReader::Token::String) {
            const auto bytes_result = hex_to_bytes<32>(reader.string_value(), "signature");
            if (!bytes_result.ok()) {
                return bytes_result.error();
            }
            sidecar.signature = bytes_result.value();
        } else if (!skip_if_nested(reader, value_token)) {
            return Status::parse_error("Failed to skip unknown plugin signature field",
                                       std::string(kDomain));
        }
    }

    if (sidecar.schema_version <= 0) {
        return Status::parse_error("Plugin signature schema_version must be positive",
                                   std::string(kDomain));
    }
    if (sidecar.plugin_name.empty()) {
        return Status::parse_error("Plugin signature is missing plugin_name",
                                   std::string(kDomain));
    }
    if (sidecar.plugin_file_name.empty()) {
        return Status::parse_error("Plugin signature is missing plugin_file_name",
                                   std::string(kDomain));
    }

    return sidecar;
}

Result<bool> verify_plugin_signature(std::string_view plugin_path,
                                     const PluginSignatureSidecar& sidecar,
                                     std::string_view signature_key) {
    if (plugin_path.empty()) {
        return Status::invalid_argument("plugin path is empty", std::string(kDomain));
    }
    if (signature_key.empty()) {
        return Status::invalid_argument("signature key is empty", std::string(kDomain));
    }

    const auto fs_path = std::filesystem::path(std::string(plugin_path));
    std::error_code ec;
    const bool exists = std::filesystem::exists(fs_path, ec);
    if (ec) {
        return Status::io_error("Failed to inspect plugin file: " + std::string(plugin_path),
                                std::string(kDomain));
    }
    if (!exists) {
        return Status::not_found("Plugin file not found: " + std::string(plugin_path),
                                 std::string(kDomain));
    }

    if (!sidecar.plugin_file_name.empty() &&
        sidecar.plugin_file_name != fs_path.filename().string()) {
        return false;
    }

    const auto hash_result = sha256_file(plugin_path);
    if (!hash_result.ok()) {
        return hash_result.error();
    }

    const auto file_size = static_cast<i64>(std::filesystem::file_size(fs_path, ec));
    if (ec) {
        return Status::io_error("Failed to read plugin file size: " + std::string(plugin_path),
                                std::string(kDomain));
    }

    if (hash_result.value() != sidecar.content_hash || file_size != sidecar.file_size) {
        return false;
    }

    ProjectSignature signer(signature_key);
    return signer.verify(plugin_signature_payload(sidecar), sidecar.signature);
}

// ============================================================================
// validate_plugin
// ============================================================================

Result<PluginValidation> validate_plugin(std::string_view plugin_path,
                                         const SecurityContext& context,
                                         const PluginValidationOptions& options) {
    PluginValidation result;

    // Extract plugin name from path
    auto fs_path = std::filesystem::path(std::string(plugin_path));
    result.plugin_name = plugin_name_from_path(fs_path);
    result.plugin_version = "unknown";
    result.signature_path = default_plugin_signature_path(plugin_path);

    // Check file exists
    std::error_code ec;
    const bool exists = std::filesystem::exists(fs_path, ec);
    if (ec) {
        return Status::io_error("Failed to inspect plugin file: " + std::string(plugin_path),
                                "security");
    }
    if (!exists) {
        return Status::not_found("Plugin file not found: " + std::string(plugin_path), "security");
    }

    // Compute hash (always succeeds if file exists)
    auto hash_result = sha256_file(plugin_path);
    if (hash_result.ok()) {
        result.hash_matches = true; // No stored hash to compare against yet
    } else {
        result.warnings.push_back("Could not compute hash: " + hash_result.error().message());
    }

    ec.clear();
    if (std::filesystem::exists(result.signature_path, ec) && !ec) {
        result.signature_present = true;

        const auto sidecar_result = load_plugin_signature(result.signature_path);
        if (!sidecar_result.ok()) {
            result.warnings.push_back("Could not load plugin signature sidecar: " +
                                      sidecar_result.error().to_string());
        } else {
            const auto& sidecar = sidecar_result.value();
            if (!sidecar.plugin_name.empty()) {
                result.plugin_name = sidecar.plugin_name;
            }
            if (!sidecar.plugin_version.empty()) {
                result.plugin_version = sidecar.plugin_version;
            }

            if (hash_result.ok() && hash_result.value() != sidecar.content_hash) {
                result.hash_matches = false;
                result.warnings.push_back("Plugin content hash does not match signature sidecar");
            }

            const auto file_size = static_cast<i64>(std::filesystem::file_size(fs_path, ec));
            if (!ec && sidecar.file_size != 0 && file_size != sidecar.file_size) {
                result.hash_matches = false;
                result.warnings.push_back("Plugin file size does not match signature sidecar");
            }

            if (options.signature_key.empty()) {
                result.warnings.push_back(
                    "Plugin signature sidecar is present but no signature key was provided");
            } else {
                const auto verify_result =
                    verify_plugin_signature(plugin_path, sidecar, options.signature_key);
                if (!verify_result.ok()) {
                    result.warnings.push_back("Plugin signature verification failed: " +
                                              verify_result.error().to_string());
                } else {
                    result.signature_valid = verify_result.value();
                    if (!result.signature_valid) {
                        result.warnings.push_back(
                            "Plugin signature sidecar did not validate against the current file");
                    }
                }
            }
        }
    } else if (ec) {
        result.warnings.push_back("Could not access plugin signature sidecar path: " +
                                  result.signature_path);
    } else {
        result.warnings.push_back("Plugin signature sidecar not found: " + result.signature_path);
    }

    // Check permissions
    result.permissions_ok = context.check(Permission::PluginLoad);
    if (!result.permissions_ok) {
        result.warnings.push_back("Context '" + context.name() + "' lacks PluginLoad permission");
    }

    // Check path restrictions
    if (!context.is_path_allowed(plugin_path)) {
        result.permissions_ok = false;
        result.warnings.push_back("Plugin path not in allowed paths for context '" + context.name() + "'");
    }

    HOLA_INFO("integrity: validated plugin '%s' - sig=%d hash=%d perms=%d",
              result.plugin_name.c_str(),
              result.signature_valid,
              result.hash_matches,
              result.permissions_ok);

    return result;
}

} // namespace hola::security
