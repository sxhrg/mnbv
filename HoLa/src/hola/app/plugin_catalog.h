#pragma once

#include "hola/core/semantic_version.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/security/integrity.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::app {

enum class PluginType : i32 {
    Native = 0,
    Ofx,
    MediaFormat,
    ImportExport,
    Script,
    UiExtension,
};

enum class PluginCatalogState : i32 {
    Ready = 0,
    Disabled,
    InvalidManifest,
    DuplicateId,
    MissingLibrary,
    SignatureRejected,
    PermissionDenied,
    DependencyRejected,
    DependencyCycle,
};

struct PluginDependency {
    std::string plugin_id;
    SemanticVersion minimum_version{0, 0, 0};
    bool optional = false;
};

struct PluginManifest {
    std::string schema = "hola.plugin";
    i64 schema_version = 1;
    std::string plugin_id;
    std::string name;
    std::string vendor;
    std::string description;
    PluginType type = PluginType::Native;
    SemanticVersion version{1, 0, 0};
    SemanticVersion api_version{1, 0, 0};
    std::string library_path;
    std::string entry_point;
    bool enabled = true;
    std::vector<std::string> capabilities;
    std::vector<PluginDependency> dependencies;
};

struct PluginCatalogIssue {
    enum class Severity : i32 {
        Warning = 0,
        Error,
    };

    Severity severity = Severity::Warning;
    std::string code;
    std::string message;
};

struct PluginCatalogEntry {
    PluginManifest manifest;
    std::string manifest_path;
    std::string resolved_library_path;
    PluginCatalogState state = PluginCatalogState::Ready;
    security::PluginValidation validation;
    std::vector<PluginCatalogIssue> issues;

    bool loadable() const {
        return manifest.enabled && state == PluginCatalogState::Ready;
    }
};

struct PluginCatalogSummary {
    i32 total_entries = 0;
    i32 ready_entries = 0;
    i32 disabled_entries = 0;
    i32 invalid_entries = 0;
    i32 signed_entries = 0;
    i32 permission_blocked_entries = 0;
    i32 dependency_blocked_entries = 0;
    i32 warning_count = 0;
    i32 scan_issue_count = 0;

    bool has_errors() const { return invalid_entries > 0; }
    bool degraded() const {
        return invalid_entries > 0 || warning_count > 0 || scan_issue_count > 0;
    }
};

struct PluginCatalogScanOptions {
    std::vector<std::string> roots;
    bool recursive = true;
    bool require_signature = false;
    bool include_disabled = true;
    std::string signature_key;
    std::string security_context_name = "hola.runtime.plugins";
};

std::string_view plugin_type_name(PluginType type);
std::string_view plugin_catalog_state_name(PluginCatalogState state);

class PluginCatalog {
public:
    static Result<PluginManifest> load_manifest(std::string_view manifest_path);
    static Result<void> save_manifest(std::string_view manifest_path,
                                      const PluginManifest& manifest);

    Result<void> scan(const PluginCatalogScanOptions& options);
    void clear();

    const std::vector<PluginCatalogEntry>& entries() const { return entries_; }
    const std::vector<PluginCatalogIssue>& scan_issues() const { return scan_issues_; }
    const std::vector<std::string>& load_order() const { return load_order_; }

    const PluginCatalogEntry* find(std::string_view plugin_id) const;
    PluginCatalogSummary summary() const;
    std::string summary_text() const;
    std::string load_order_csv() const;

private:
    void resolve_duplicate_ids();
    void resolve_dependencies_and_order();

    std::vector<PluginCatalogEntry> entries_;
    std::vector<PluginCatalogIssue> scan_issues_;
    std::vector<std::string> load_order_;
};

} // namespace hola::app
