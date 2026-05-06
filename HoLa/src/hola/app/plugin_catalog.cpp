#include "hola/app/plugin_catalog.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"
#include "hola/security/permissions.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <sstream>
#include <unordered_map>
#include <utility>

namespace hola::app {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kDomain = "app.plugin_catalog";
constexpr std::string_view kSchema = "hola.plugin";

std::string lowercase_ascii(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        if (ch >= 'A' && ch <= 'Z') {
            return static_cast<char>(ch - 'A' + 'a');
        }
        return static_cast<char>(ch);
    });
    return value;
}

bool is_manifest_filename(std::string_view path_text) {
    const std::string filename = lowercase_ascii(path::filename(path_text));
    return filename == "plugin.json" ||
           filename.ends_with(".plugin.json") ||
           filename.ends_with(".hola.plugin.json");
}

void add_issue(std::vector<PluginCatalogIssue>& issues,
               PluginCatalogIssue::Severity severity,
               std::string code,
               std::string message) {
    issues.push_back(PluginCatalogIssue{
        .severity = severity,
        .code = std::move(code),
        .message = std::move(message),
    });
}

void add_entry_issue(PluginCatalogEntry& entry,
                     PluginCatalogIssue::Severity severity,
                     std::string code,
                     std::string message) {
    add_issue(entry.issues, severity, std::move(code), std::move(message));
}

Result<void> skip_token_value(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        HOLA_TRY(reader.skip_value());
    }
    return {};
}

Result<PluginType> parse_plugin_type(std::string_view text) {
    const std::string normalized = lowercase_ascii(text);
    if (normalized == "native") {
        return PluginType::Native;
    }
    if (normalized == "ofx") {
        return PluginType::Ofx;
    }
    if (normalized == "media" || normalized == "media_format" || normalized == "media-format") {
        return PluginType::MediaFormat;
    }
    if (normalized == "import_export" || normalized == "import-export") {
        return PluginType::ImportExport;
    }
    if (normalized == "script") {
        return PluginType::Script;
    }
    if (normalized == "ui_extension" || normalized == "ui-extension" || normalized == "ui") {
        return PluginType::UiExtension;
    }
    return Status::parse_error("unknown plugin type: " + std::string(text), std::string(kDomain));
}

Result<SemanticVersion> parse_version_string(std::string_view text,
                                             std::string_view field_name) {
    auto version = SemanticVersion::parse(text, kDomain);
    if (!version.ok()) {
        return Status::parse_error("invalid " + std::string(field_name) + ": " + std::string(text),
                                   std::string(kDomain));
    }
    return version.value();
}

Result<void> parse_string_array(JsonReader& reader, std::vector<std::string>& output) {
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            return {};
        }
        if (token != JsonReader::Token::String) {
            return Status::parse_error("expected string array item", std::string(kDomain));
        }
        output.emplace_back(reader.string_value());
    }
}

Result<void> parse_dependency_object(JsonReader& reader, PluginDependency& dependency) {
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("plugin dependency must be an object", std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "id" && value_token == JsonReader::Token::String) {
            dependency.plugin_id = std::string(reader.string_value());
        } else if (key == "min_version" && value_token == JsonReader::Token::String) {
            auto version = parse_version_string(reader.string_value(), "dependency.min_version");
            if (!version.ok()) {
                return version.error();
            }
            dependency.minimum_version = version.value();
        } else if (key == "optional" && value_token == JsonReader::Token::Bool) {
            dependency.optional = reader.bool_value();
        } else {
            HOLA_TRY(skip_token_value(reader, value_token));
        }
    }

    if (dependency.plugin_id.empty()) {
        return Status::parse_error("plugin dependency is missing id", std::string(kDomain));
    }
    return {};
}

Result<void> parse_dependency_array(JsonReader& reader,
                                    std::vector<PluginDependency>& dependencies) {
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            return {};
        }
        if (token != JsonReader::Token::ObjectBegin) {
            return Status::parse_error("plugin dependencies must be objects", std::string(kDomain));
        }

        PluginDependency dependency;
        HOLA_TRY(parse_dependency_object(reader, dependency));
        dependencies.push_back(std::move(dependency));
    }
}

Result<void> validate_manifest(const PluginManifest& manifest) {
    if (manifest.schema != kSchema) {
        return Status::parse_error("unsupported plugin schema: " + manifest.schema,
                                   std::string(kDomain));
    }
    if (manifest.schema_version <= 0) {
        return Status::parse_error("plugin schema_version must be positive",
                                   std::string(kDomain));
    }
    if (manifest.plugin_id.empty()) {
        return Status::parse_error("plugin manifest is missing id", std::string(kDomain));
    }
    return {};
}

std::string resolve_library_path(std::string_view manifest_path, std::string_view library_path) {
    if (library_path.empty()) {
        return {};
    }
    if (path::is_absolute(library_path)) {
        return path::normalize(library_path);
    }
    return path::normalize(path::join(path::parent(manifest_path), library_path));
}

std::string join_csv(const std::vector<std::string>& values) {
    std::ostringstream stream;
    for (size_t index = 0; index < values.size(); ++index) {
        if (index > 0) {
            stream << ",";
        }
        stream << values[index];
    }
    return stream.str();
}

const security::SecurityContext* resolve_security_context(
    const PluginCatalogScanOptions& options,
    security::SecurityContext& fallback_context) {
    if (!options.security_context_name.empty()) {
        if (auto* existing =
                security::SecurityManager::instance().find_context(options.security_context_name)) {
            return existing;
        }
    }

    fallback_context = security::SecurityContext(
        "plugin.catalog.fallback",
        security::Permission::FileRead |
            security::Permission::PluginLoad |
            security::Permission::SystemInfo);
    for (const auto& root : options.roots) {
        if (!root.empty()) {
            const std::string normalized_root = path::normalize(root);
            std::string allowed_path = path::is_directory(normalized_root)
                ? normalized_root
                : std::string(path::parent(normalized_root));
            if (allowed_path.empty()) {
                allowed_path = normalized_root;
            }
            fallback_context.add_allowed_path(std::move(allowed_path));
        }
    }
    return &fallback_context;
}

template <typename Iterator>
void append_manifest_paths_from_iterator(Iterator begin,
                                         Iterator end,
                                         std::vector<std::string>& output,
                                         std::vector<PluginCatalogIssue>& issues,
                                         std::string_view root_text) {
    std::error_code ec;
    for (auto it = begin; it != end; it.increment(ec)) {
        if (ec) {
            add_issue(issues,
                      PluginCatalogIssue::Severity::Warning,
                      "walk_failed",
                      "failed to inspect plugin root: " + std::string(root_text));
            ec.clear();
            continue;
        }

        if (!it->is_regular_file(ec)) {
            ec.clear();
            continue;
        }

        const std::string manifest_path = path::normalize(it->path().string());
        if (is_manifest_filename(manifest_path)) {
            output.push_back(manifest_path);
        }
    }
}

void collect_manifest_paths(std::string_view root_text,
                            bool recursive,
                            std::vector<std::string>& output,
                            std::vector<PluginCatalogIssue>& issues) {
    if (root_text.empty()) {
        return;
    }

    const std::string normalized_root = path::normalize(root_text);
    if (!path::exists(normalized_root)) {
        add_issue(issues,
                  PluginCatalogIssue::Severity::Warning,
                  "missing_root",
                  "plugin root does not exist: " + normalized_root);
        return;
    }

    if (path::is_file(normalized_root)) {
        if (is_manifest_filename(normalized_root)) {
            output.push_back(normalized_root);
        }
        return;
    }

    if (!path::is_directory(normalized_root)) {
        add_issue(issues,
                  PluginCatalogIssue::Severity::Warning,
                  "invalid_root",
                  "plugin root is not a directory: " + normalized_root);
        return;
    }

    const fs::path fs_root(path::to_native(normalized_root));
    std::error_code ec;
    if (recursive) {
        fs::recursive_directory_iterator begin(
            fs_root,
            fs::directory_options::skip_permission_denied,
            ec);
        if (ec) {
            add_issue(issues,
                      PluginCatalogIssue::Severity::Warning,
                      "walk_failed",
                      "failed to inspect plugin root: " + normalized_root);
            return;
        }
        append_manifest_paths_from_iterator(begin,
                                            fs::recursive_directory_iterator(),
                                            output,
                                            issues,
                                            normalized_root);
        return;
    }

    fs::directory_iterator begin(fs_root, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        add_issue(issues,
                  PluginCatalogIssue::Severity::Warning,
                  "walk_failed",
                  "failed to inspect plugin root: " + normalized_root);
        return;
    }
    append_manifest_paths_from_iterator(begin,
                                        fs::directory_iterator(),
                                        output,
                                        issues,
                                        normalized_root);
}

} // namespace

std::string_view plugin_type_name(PluginType type) {
    switch (type) {
        case PluginType::Native: return "native";
        case PluginType::Ofx: return "ofx";
        case PluginType::MediaFormat: return "media_format";
        case PluginType::ImportExport: return "import_export";
        case PluginType::Script: return "script";
        case PluginType::UiExtension: return "ui_extension";
    }
    return "unknown";
}

std::string_view plugin_catalog_state_name(PluginCatalogState state) {
    switch (state) {
        case PluginCatalogState::Ready: return "ready";
        case PluginCatalogState::Disabled: return "disabled";
        case PluginCatalogState::InvalidManifest: return "invalid_manifest";
        case PluginCatalogState::DuplicateId: return "duplicate_id";
        case PluginCatalogState::MissingLibrary: return "missing_library";
        case PluginCatalogState::SignatureRejected: return "signature_rejected";
        case PluginCatalogState::PermissionDenied: return "permission_denied";
        case PluginCatalogState::DependencyRejected: return "dependency_rejected";
        case PluginCatalogState::DependencyCycle: return "dependency_cycle";
    }
    return "unknown";
}

Result<PluginManifest> PluginCatalog::load_manifest(std::string_view manifest_path) {
    auto text = io::read_text_file(manifest_path);
    if (!text.ok()) {
        return text.error();
    }

    JsonReader reader(text.value());
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("plugin manifest root must be an object",
                                   std::string(kDomain));
    }

    PluginManifest manifest;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("plugin manifest must contain object keys",
                                       std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "schema" && value_token == JsonReader::Token::String) {
            manifest.schema = std::string(reader.string_value());
        } else if (key == "schema_version" && value_token == JsonReader::Token::Number) {
            manifest.schema_version = reader.integer_value();
        } else if (key == "id" && value_token == JsonReader::Token::String) {
            manifest.plugin_id = std::string(reader.string_value());
        } else if (key == "name" && value_token == JsonReader::Token::String) {
            manifest.name = std::string(reader.string_value());
        } else if (key == "vendor" && value_token == JsonReader::Token::String) {
            manifest.vendor = std::string(reader.string_value());
        } else if (key == "description" && value_token == JsonReader::Token::String) {
            manifest.description = std::string(reader.string_value());
        } else if (key == "type" && value_token == JsonReader::Token::String) {
            auto type = parse_plugin_type(reader.string_value());
            if (!type.ok()) {
                return type.error();
            }
            manifest.type = type.value();
        } else if (key == "version" && value_token == JsonReader::Token::String) {
            auto version = parse_version_string(reader.string_value(), "version");
            if (!version.ok()) {
                return version.error();
            }
            manifest.version = version.value();
        } else if (key == "api_version" && value_token == JsonReader::Token::String) {
            auto version = parse_version_string(reader.string_value(), "api_version");
            if (!version.ok()) {
                return version.error();
            }
            manifest.api_version = version.value();
        } else if (key == "library" && value_token == JsonReader::Token::String) {
            manifest.library_path = std::string(reader.string_value());
        } else if (key == "entry_point" && value_token == JsonReader::Token::String) {
            manifest.entry_point = std::string(reader.string_value());
        } else if (key == "enabled" && value_token == JsonReader::Token::Bool) {
            manifest.enabled = reader.bool_value();
        } else if (key == "capabilities" && value_token == JsonReader::Token::ArrayBegin) {
            HOLA_TRY(parse_string_array(reader, manifest.capabilities));
        } else if (key == "dependencies" && value_token == JsonReader::Token::ArrayBegin) {
            HOLA_TRY(parse_dependency_array(reader, manifest.dependencies));
        } else {
            HOLA_TRY(skip_token_value(reader, value_token));
        }
    }

    HOLA_TRY(validate_manifest(manifest));
    if (manifest.name.empty()) {
        manifest.name = manifest.plugin_id;
    }
    return manifest;
}

Result<void> PluginCatalog::save_manifest(std::string_view manifest_path,
                                          const PluginManifest& manifest) {
    HOLA_TRY(validate_manifest(manifest));
    if (manifest_path.empty()) {
        return Status::invalid_argument("manifest path is empty", std::string(kDomain));
    }

    const auto parent = path::parent(manifest_path);
    if (!parent.empty()) {
        HOLA_TRY(path::create_directories(parent));
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema", manifest.schema);
    writer.write("schema_version", manifest.schema_version);
    writer.write("id", manifest.plugin_id);
    writer.write("name", manifest.name.empty() ? manifest.plugin_id : manifest.name);
    writer.write("vendor", manifest.vendor);
    writer.write("description", manifest.description);
    writer.write("type", plugin_type_name(manifest.type));
    writer.write("version", manifest.version.to_string());
    writer.write("api_version", manifest.api_version.to_string());
    writer.write("library", manifest.library_path);
    writer.write("entry_point", manifest.entry_point);
    writer.write("enabled", manifest.enabled);
    writer.key("capabilities");
    writer.begin_array();
    for (const auto& capability : manifest.capabilities) {
        writer.value_string(capability);
    }
    writer.end_array();
    writer.key("dependencies");
    writer.begin_array();
    for (const auto& dependency : manifest.dependencies) {
        writer.begin_object();
        writer.write("id", dependency.plugin_id);
        writer.write("min_version", dependency.minimum_version.to_string());
        writer.write("optional", dependency.optional);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
    return io::write_text_file(manifest_path, writer.to_string());
}

Result<void> PluginCatalog::scan(const PluginCatalogScanOptions& options) {
    clear();

    security::SecurityContext fallback_context("plugin.catalog.fallback");
    const security::SecurityContext* security_context =
        resolve_security_context(options, fallback_context);

    std::vector<std::string> manifest_paths;
    manifest_paths.reserve(options.roots.size());
    for (const auto& root : options.roots) {
        collect_manifest_paths(root, options.recursive, manifest_paths, scan_issues_);
    }

    std::sort(manifest_paths.begin(), manifest_paths.end());
    manifest_paths.erase(std::unique(manifest_paths.begin(), manifest_paths.end()),
                         manifest_paths.end());

    for (const auto& manifest_path : manifest_paths) {
        PluginCatalogEntry entry;
        entry.manifest_path = manifest_path;

        auto manifest = load_manifest(manifest_path);
        if (!manifest.ok()) {
            entry.state = PluginCatalogState::InvalidManifest;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "manifest_parse_error",
                            manifest.error().to_string());
            entries_.push_back(std::move(entry));
            continue;
        }

        entry.manifest = manifest.value();
        entry.resolved_library_path =
            resolve_library_path(entry.manifest_path, entry.manifest.library_path);

        if (!entry.manifest.enabled) {
            if (options.include_disabled) {
                entry.state = PluginCatalogState::Disabled;
                add_entry_issue(entry,
                                PluginCatalogIssue::Severity::Warning,
                                "plugin_disabled",
                                "plugin is disabled in manifest");
                entries_.push_back(std::move(entry));
            }
            continue;
        }

        if (entry.resolved_library_path.empty()) {
            entry.state = PluginCatalogState::MissingLibrary;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "missing_library",
                            "plugin manifest is missing library");
            entries_.push_back(std::move(entry));
            continue;
        }

        if (!path::is_file(entry.resolved_library_path)) {
            entry.state = PluginCatalogState::MissingLibrary;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "missing_library",
                            "plugin library not found: " + entry.resolved_library_path);
            entries_.push_back(std::move(entry));
            continue;
        }

        security::PluginValidationOptions validation_options;
        validation_options.signature_key = options.signature_key;
        auto validation = security::validate_plugin(entry.resolved_library_path,
                                                    *security_context,
                                                    validation_options);
        if (!validation.ok()) {
            entry.state = validation.error().code() == StatusCode::PermissionDenied
                ? PluginCatalogState::PermissionDenied
                : PluginCatalogState::MissingLibrary;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "plugin_validation_failed",
                            validation.error().to_string());
            entries_.push_back(std::move(entry));
            continue;
        }

        entry.validation = std::move(validation.value());
        for (const auto& warning : entry.validation.warnings) {
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Warning,
                            "plugin_validation_warning",
                            warning);
        }

        if (!entry.validation.permissions_ok) {
            entry.state = PluginCatalogState::PermissionDenied;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "permission_denied",
                            "plugin path is not allowed by the active security context");
        } else if (options.require_signature && !entry.validation.signature_valid) {
            entry.state = PluginCatalogState::SignatureRejected;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "signature_required",
                            "plugin signature is required but did not validate");
        } else {
            entry.state = PluginCatalogState::Ready;
        }

        entries_.push_back(std::move(entry));
    }

    resolve_duplicate_ids();
    resolve_dependencies_and_order();
    return {};
}

void PluginCatalog::clear() {
    entries_.clear();
    scan_issues_.clear();
    load_order_.clear();
}

const PluginCatalogEntry* PluginCatalog::find(std::string_view plugin_id) const {
    auto it = std::find_if(entries_.begin(), entries_.end(), [&](const PluginCatalogEntry& entry) {
        return entry.manifest.plugin_id == plugin_id;
    });
    return it == entries_.end() ? nullptr : &(*it);
}

PluginCatalogSummary PluginCatalog::summary() const {
    PluginCatalogSummary summary;
    summary.total_entries = static_cast<i32>(entries_.size());
    summary.scan_issue_count = static_cast<i32>(scan_issues_.size());

    for (const auto& issue : scan_issues_) {
        if (issue.severity == PluginCatalogIssue::Severity::Warning) {
            ++summary.warning_count;
        }
    }

    for (const auto& entry : entries_) {
        switch (entry.state) {
            case PluginCatalogState::Ready:
                ++summary.ready_entries;
                break;
            case PluginCatalogState::Disabled:
                ++summary.disabled_entries;
                break;
            case PluginCatalogState::PermissionDenied:
                ++summary.permission_blocked_entries;
                ++summary.invalid_entries;
                break;
            case PluginCatalogState::DependencyRejected:
            case PluginCatalogState::DependencyCycle:
                ++summary.dependency_blocked_entries;
                ++summary.invalid_entries;
                break;
            default:
                ++summary.invalid_entries;
                break;
        }

        if (entry.validation.signature_valid) {
            ++summary.signed_entries;
        }
        for (const auto& issue : entry.issues) {
            if (issue.severity == PluginCatalogIssue::Severity::Warning) {
                ++summary.warning_count;
            }
        }
    }

    return summary;
}

std::string PluginCatalog::summary_text() const {
    const auto stats = summary();
    std::ostringstream stream;
    stream << "plugins=" << stats.total_entries
           << ", ready=" << stats.ready_entries
           << ", disabled=" << stats.disabled_entries
           << ", invalid=" << stats.invalid_entries
           << ", warnings=" << stats.warning_count
           << ", load_order=" << load_order_.size();
    return stream.str();
}

std::string PluginCatalog::load_order_csv() const {
    return join_csv(load_order_);
}

void PluginCatalog::resolve_duplicate_ids() {
    std::unordered_map<std::string, std::vector<size_t>> plugin_ids;
    plugin_ids.reserve(entries_.size());
    for (size_t index = 0; index < entries_.size(); ++index) {
        const auto& entry = entries_[index];
        if (!entry.manifest.plugin_id.empty()) {
            plugin_ids[entry.manifest.plugin_id].push_back(index);
        }
    }

    for (const auto& [plugin_id, indexes] : plugin_ids) {
        if (indexes.size() <= 1) {
            continue;
        }
        for (const size_t index : indexes) {
            auto& entry = entries_[index];
            if (entry.state == PluginCatalogState::Disabled) {
                continue;
            }
            entry.state = PluginCatalogState::DuplicateId;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "duplicate_id",
                            "duplicate plugin id discovered: " + plugin_id);
        }
    }
}

void PluginCatalog::resolve_dependencies_and_order() {
    load_order_.clear();

    std::unordered_map<std::string, size_t> id_to_index;
    id_to_index.reserve(entries_.size());
    for (size_t index = 0; index < entries_.size(); ++index) {
        const auto& entry = entries_[index];
        if (entry.state == PluginCatalogState::Ready) {
            id_to_index.emplace(entry.manifest.plugin_id, index);
        }
    }

    for (auto& entry : entries_) {
        if (entry.state != PluginCatalogState::Ready) {
            continue;
        }

        bool blocked = false;
        for (const auto& dependency : entry.manifest.dependencies) {
            const auto it = id_to_index.find(dependency.plugin_id);
            if (it == id_to_index.end()) {
                if (!dependency.optional) {
                    blocked = true;
                    add_entry_issue(entry,
                                    PluginCatalogIssue::Severity::Error,
                                    "missing_dependency",
                                    "missing dependency: " + dependency.plugin_id);
                }
                continue;
            }

            const auto& dependency_entry = entries_[it->second];
            if (dependency_entry.manifest.version < dependency.minimum_version) {
                if (!dependency.optional) {
                    blocked = true;
                    add_entry_issue(entry,
                                    PluginCatalogIssue::Severity::Error,
                                    "dependency_version",
                                    "dependency version is too old: " + dependency.plugin_id);
                }
                continue;
            }
        }

        if (blocked) {
            entry.state = PluginCatalogState::DependencyRejected;
        }
    }

    id_to_index.clear();
    for (size_t index = 0; index < entries_.size(); ++index) {
        const auto& entry = entries_[index];
        if (entry.state == PluginCatalogState::Ready) {
            id_to_index.emplace(entry.manifest.plugin_id, index);
        }
    }

    std::vector<i32> indegree(entries_.size(), 0);
    std::vector<std::vector<size_t>> dependents(entries_.size());
    for (size_t index = 0; index < entries_.size(); ++index) {
        const auto& entry = entries_[index];
        if (entry.state != PluginCatalogState::Ready) {
            continue;
        }

        for (const auto& dependency : entry.manifest.dependencies) {
            const auto it = id_to_index.find(dependency.plugin_id);
            if (it == id_to_index.end()) {
                continue;
            }
            ++indegree[index];
            dependents[it->second].push_back(index);
        }
    }

    std::set<std::pair<std::string, size_t>> ready_queue;
    for (size_t index = 0; index < entries_.size(); ++index) {
        if (entries_[index].state == PluginCatalogState::Ready && indegree[index] == 0) {
            ready_queue.emplace(entries_[index].manifest.plugin_id, index);
        }
    }

    while (!ready_queue.empty()) {
        const auto [plugin_id, index] = *ready_queue.begin();
        ready_queue.erase(ready_queue.begin());
        load_order_.push_back(plugin_id);

        for (const size_t dependent : dependents[index]) {
            --indegree[dependent];
            if (indegree[dependent] == 0) {
                ready_queue.emplace(entries_[dependent].manifest.plugin_id, dependent);
            }
        }
    }

    for (size_t index = 0; index < entries_.size(); ++index) {
        auto& entry = entries_[index];
        if (entry.state == PluginCatalogState::Ready && indegree[index] > 0) {
            entry.state = PluginCatalogState::DependencyCycle;
            add_entry_issue(entry,
                            PluginCatalogIssue::Severity::Error,
                            "dependency_cycle",
                            "plugin dependency cycle detected");
        }
    }

    load_order_.erase(
        std::remove_if(load_order_.begin(), load_order_.end(), [&](const std::string& plugin_id) {
            const auto* entry = find(plugin_id);
            return entry == nullptr || entry->state != PluginCatalogState::Ready;
        }),
        load_order_.end());
}

} // namespace hola::app
