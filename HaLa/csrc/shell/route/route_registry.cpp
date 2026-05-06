/**
 * route_registry.cpp - Whole-machine route normalization and coverage
 */

#include "hala/shell/route_registry.h"
#include "hala/shell/active_context.h"
#include "hala/shell/crash_recovery.h"
#include "hala/shell/panel_layout.h"
#include "hala/shell/result_dock.h"
#include "hala/shell/workspace_session.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

namespace hala::shell {

namespace {

struct RouteSurfaceAlias {
    RouteSurface surface;
    StringView alias;
};

constexpr auto kRouteSurfaceAliases = std::to_array<RouteSurfaceAlias>({
    {RouteSurface::DesktopWorkspace, "desktop_shell.workspace"},
    {RouteSurface::DesktopWorkspace, "desktop_shell_workspace"},
    {RouteSurface::DesktopWorkspace, "desktop_workspace"},
    {RouteSurface::DesktopWorkspace, "unified_desktop_shell_workspace"},

    {RouteSurface::TaskScheduler, "unified_task_scheduler"},
    {RouteSurface::TaskScheduler, "task_scheduler"},
    {RouteSurface::TaskScheduler, "scheduler"},

    {RouteSurface::ProjectSpace, "project_space"},
    {RouteSurface::ProjectSpace, "project_engineering_space"},
    {RouteSurface::ProjectSpace, "project_engineering_assets"},
    {RouteSurface::ProjectSpace, "unified_project_space"},
    {RouteSurface::ProjectSpace, "unified_project_engineering_space"},

    {RouteSurface::DataDirectoryDatabase, "data_directory.database"},
    {RouteSurface::DataDirectoryDatabase, "data_catalog.database"},
    {RouteSurface::DataDirectoryDatabase, "unified_database"},
    {RouteSurface::DataDirectoryDatabase, "unified_database_consumers"},
    {RouteSurface::DataDirectoryDatabase, "unified_data_catalog"},
    {RouteSurface::DataDirectoryDatabase, "reporting.database"},
    {RouteSurface::DataDirectoryDatabase, "routing.database"},

    {RouteSurface::VisualizationReportSystem, "visualization.report_system"},
    {RouteSurface::VisualizationReportSystem, "report_system"},
    {RouteSurface::VisualizationReportSystem, "unified_reporting"},
    {RouteSurface::VisualizationReportSystem, "unified_visualization"},

    {RouteSurface::DiagnosticCenter, "diagnostic_center"},
    {RouteSurface::DiagnosticCenter, "diagnostics"},
    {RouteSurface::DiagnosticCenter, "unified_diagnostic_center"},

    {RouteSurface::HelpTemplateSystem, "help.template_system"},
    {RouteSurface::HelpTemplateSystem, "help_template_system"},
    {RouteSurface::HelpTemplateSystem, "template_system"},
    {RouteSurface::HelpTemplateSystem, "unified_help_template_system"},

    {RouteSurface::DeliveryOfflineDistribution, "delivery.offline_distribution"},
    {RouteSurface::DeliveryOfflineDistribution, "offline_distribution"},
    {RouteSurface::DeliveryOfflineDistribution, "publish_distribution"},
    {RouteSurface::DeliveryOfflineDistribution, "publish_offline_delivery"},
    {RouteSurface::DeliveryOfflineDistribution, "distribution"},
    {RouteSurface::DeliveryOfflineDistribution, "unified_release_offline_distribution"},
    {RouteSurface::DeliveryOfflineDistribution, "installer"},
    {RouteSurface::DeliveryOfflineDistribution, "packaging"},
});

constexpr StringView kNotebookWorkspaceEntryId =
    "workspace_entry.interactive_notebook_kernel";
constexpr StringView kNotebookAssetManifestPath =
    "rsrc/hala-notebook/asset_manifest.json";
constexpr StringView kNotebookResourceRootPath = "rsrc/hala-notebook";
constexpr StringView kNotebookWorkspaceEntryAssetId = "workspace_entry";
constexpr StringView kNotebookRouteCatalogAssetId = "workspace_route_catalog";
constexpr StringView kNotebookShellBridgeAssetPrefix = "shell_workspace_bridge:";
constexpr StringView kNotebookShellBridgePacket =
    "P1-NOTEBOOK-SHELL-BRIDGE-013";
constexpr StringView kNotebookWorkspaceEntry =
    "hala.workspace.interactive_notebook_kernel";
constexpr StringView kNotebookSchedulerEntry =
    "hala.scheduler.interactive_notebook_kernel";
constexpr StringView kNotebookProjectEntry =
    "hala.project.interactive_notebook_kernel";

String json_escape(StringView sv) {
    String out;
    out.reserve(sv.size() + 8u);
    for (char c : sv) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20u) {
                    out += '?';
                } else {
                    out += c;
                }
                break;
        }
    }
    return out;
}

void append_json_string_array(
    std::ostringstream& stream,
    const std::vector<String>& values)
{
    stream << '[';
    for (size_t index = 0u; index < values.size(); ++index) {
        if (index != 0u) {
            stream << ',';
        }
        stream << '"' << json_escape(values[index]) << '"';
    }
    stream << ']';
}

bool route_binding_matches_surface(
    const RouteBinding& binding,
    RouteSurface surface) noexcept
{
    return binding.surface == surface;
}

bool route_bindings_match_for_replay(
    const RouteBinding& lhs,
    const RouteBinding& rhs) noexcept
{
    return lhs.route_id == rhs.route_id &&
           lhs.entry_id == rhs.entry_id &&
           lhs.surface == rhs.surface &&
           lhs.canonical_surface == rhs.canonical_surface &&
           lhs.source_surface == rhs.source_surface &&
           lhs.logical_asset == rhs.logical_asset &&
           lhs.object_type == rhs.object_type &&
           lhs.version_tag == rhs.version_tag &&
           lhs.public_surface == rhs.public_surface;
}

size_t skip_ws(StringView text, size_t pos) noexcept {
    while (pos < text.size()) {
        const char c = text[pos];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
            break;
        }
        ++pos;
    }
    return pos;
}

String extract_json_string(StringView text, size_t& pos) {
    if (pos >= text.size() || text[pos] != '"') {
        return {};
    }

    ++pos;
    String result;
    while (pos < text.size()) {
        const char c = text[pos];
        if (c == '"') {
            ++pos;
            break;
        }
        if (c == '\\' && pos + 1u < text.size()) {
            ++pos;
            switch (text[pos]) {
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                case 'b': result += '\b'; break;
                case 'f': result += '\f'; break;
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                default: result += text[pos]; break;
            }
        } else {
            result += c;
        }
        ++pos;
    }
    return result;
}

void skip_json_value(StringView text, size_t& pos) {
    pos = skip_ws(text, pos);
    if (pos >= text.size()) {
        return;
    }

    if (text[pos] == '"') {
        extract_json_string(text, pos);
        return;
    }

    if (text[pos] == '{' || text[pos] == '[') {
        const char open = text[pos];
        const char close = open == '{' ? '}' : ']';
        int depth = 0;
        while (pos < text.size()) {
            if (text[pos] == '"') {
                extract_json_string(text, pos);
                continue;
            }
            if (text[pos] == open) {
                ++depth;
            } else if (text[pos] == close) {
                --depth;
                ++pos;
                if (depth == 0) {
                    break;
                }
                continue;
            }
            ++pos;
        }
        return;
    }

    while (pos < text.size()) {
        const char c = text[pos];
        if (c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' ||
            c == '\n' || c == '\r') {
            break;
        }
        ++pos;
    }
}

bool extract_json_bool(StringView text, size_t& pos, bool& value) {
    pos = skip_ws(text, pos);
    if (text.substr(pos, 4u) == "true") {
        value = true;
        pos += 4u;
        return true;
    }
    if (text.substr(pos, 5u) == "false") {
        value = false;
        pos += 5u;
        return true;
    }
    return false;
}

bool extract_json_size_t(StringView text, size_t& pos, size_t& value) {
    pos = skip_ws(text, pos);
    if (pos >= text.size()) {
        return false;
    }

    const size_t start = pos;
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
        ++pos;
    }
    if (start == pos) {
        return false;
    }

    const auto [ptr, ec] =
        std::from_chars(text.data() + start, text.data() + pos, value);
    return ec == std::errc{} && ptr == text.data() + pos;
}

std::vector<String> extract_json_object_array(StringView text, size_t& pos) {
    std::vector<String> result;
    pos = skip_ws(text, pos);
    if (pos >= text.size() || text[pos] != '[') {
        return result;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == ']') {
            break;
        }
        if (text[pos] != '{') {
            skip_json_value(text, pos);
        } else {
            const size_t start = pos;
            int brace_depth = 0;
            while (pos < text.size()) {
                if (text[pos] == '"') {
                    extract_json_string(text, pos);
                    continue;
                }
                if (text[pos] == '{') {
                    ++brace_depth;
                } else if (text[pos] == '}') {
                    --brace_depth;
                    ++pos;
                    if (brace_depth == 0) {
                        break;
                    }
                    continue;
                }
                ++pos;
            }
            result.emplace_back(text.substr(start, pos - start));
        }

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }
    if (pos < text.size() && text[pos] == ']') {
        ++pos;
    }
    return result;
}

std::vector<String> extract_json_string_array(StringView text, size_t& pos) {
    std::vector<String> result;
    pos = skip_ws(text, pos);
    if (pos >= text.size() || text[pos] != '[') {
        return result;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == ']') {
            break;
        }
        if (text[pos] != '"') {
            skip_json_value(text, pos);
        } else {
            result.push_back(extract_json_string(text, pos));
        }

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }
    if (pos < text.size() && text[pos] == ']') {
        ++pos;
    }
    return result;
}

std::optional<String> extract_json_object_field(
    StringView text,
    StringView field_name)
{
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == field_name) {
            if (pos >= text.size() || text[pos] != '{') {
                return std::nullopt;
            }

            const size_t start = pos;
            int brace_depth = 0;
            while (pos < text.size()) {
                if (text[pos] == '"') {
                    extract_json_string(text, pos);
                    continue;
                }
                if (text[pos] == '{') {
                    ++brace_depth;
                } else if (text[pos] == '}') {
                    --brace_depth;
                    ++pos;
                    if (brace_depth == 0) {
                        return String(text.substr(start, pos - start));
                    }
                    continue;
                }
                ++pos;
            }
            return std::nullopt;
        }

        skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    return std::nullopt;
}

std::optional<String> extract_json_string_field(
    StringView text,
    StringView field_name)
{
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == field_name) {
            if (pos >= text.size() || text[pos] != '"') {
                return std::nullopt;
            }
            return extract_json_string(text, pos);
        }

        skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    return std::nullopt;
}

std::optional<bool> extract_json_bool_field(
    StringView text,
    StringView field_name)
{
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == field_name) {
            bool value = false;
            if (!extract_json_bool(text, pos, value)) {
                return std::nullopt;
            }
            return value;
        }

        skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    return std::nullopt;
}

std::vector<String> extract_json_object_array_field(
    StringView text,
    StringView field_name)
{
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return {};
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return {};
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return {};
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == field_name) {
            return extract_json_object_array(text, pos);
        }

        skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    return {};
}

bool contains_string(
    const std::vector<String>& values,
    StringView target) noexcept
{
    for (const String& value : values) {
        if (value == target) {
            return true;
        }
    }
    return false;
}

bool matches_string_set(
    const std::vector<String>& values,
    const std::vector<String>& expected) noexcept
{
    if (values.size() != expected.size()) {
        return false;
    }
    for (const String& expected_value : expected) {
        if (!contains_string(values, expected_value)) {
            return false;
        }
    }
    return true;
}

std::vector<String> notebook_minimum_canonical_surfaces() {
    return {
        String(route_surface_canonical_name(RouteSurface::DesktopWorkspace)),
        String(route_surface_canonical_name(RouteSurface::TaskScheduler)),
        String(route_surface_canonical_name(RouteSurface::ProjectSpace)),
    };
}

std::vector<String> notebook_minimum_route_targets() {
    return {
        String(route_surface_canonical_name(RouteSurface::DesktopWorkspace)),
        "task_scheduler",
        "project_space",
    };
}

StringView notebook_frozen_entry_id_for_surface(RouteSurface surface) noexcept {
    switch (surface) {
        case RouteSurface::DesktopWorkspace:
            return kNotebookWorkspaceEntry;
        case RouteSurface::TaskScheduler:
            return kNotebookSchedulerEntry;
        case RouteSurface::ProjectSpace:
            return kNotebookProjectEntry;
        default:
            return {};
    }
}

std::vector<String> notebook_missing_canonical_surfaces(
    const std::vector<String>& present_surfaces)
{
    std::vector<String> missing_surfaces;
    for (const String& canonical_surface : notebook_minimum_canonical_surfaces()) {
        if (!contains_string(present_surfaces, canonical_surface)) {
            missing_surfaces.push_back(canonical_surface);
        }
    }
    return missing_surfaces;
}

bool filesystem_exists(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::exists(path, ec) && !ec;
}

std::optional<std::filesystem::path> resolve_repo_path(StringView text) {
    if (text.empty()) {
        return std::nullopt;
    }

    const std::filesystem::path raw_path{String(text)};
    if (raw_path.is_absolute()) {
        return filesystem_exists(raw_path) ? std::optional<std::filesystem::path>(raw_path)
                                           : std::nullopt;
    }
    if (filesystem_exists(raw_path)) {
        return raw_path;
    }

    std::filesystem::path probe = std::filesystem::current_path();
    for (size_t depth = 0u; depth < 8u; ++depth) {
        const std::filesystem::path candidate = probe / raw_path;
        if (filesystem_exists(candidate)) {
            return candidate;
        }
        if (!probe.has_parent_path()) {
            break;
        }
        probe = probe.parent_path();
    }
    return std::nullopt;
}

std::optional<String> read_text_with_repo_fallback(StringView text) {
    const std::optional<std::filesystem::path> resolved = resolve_repo_path(text);
    if (!resolved.has_value()) {
        return std::nullopt;
    }

    std::ifstream stream(*resolved, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }

    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

std::optional<String> normalize_workspace_session_json(StringView text) {
    const ShellResult<WorkspaceSession> parsed = WorkspaceSession::from_json(text);
    if (!parsed.ok()) {
        return std::nullopt;
    }
    return parsed.value().to_json();
}

std::optional<String> normalize_active_context_json(StringView text) {
    const ShellResult<ActiveContext> parsed = ActiveContext::from_json(text);
    if (!parsed.ok()) {
        return std::nullopt;
    }
    return parsed.value().to_json();
}

std::optional<String> normalize_layout_json(StringView text) {
    const ShellResult<PanelLayout> parsed = PanelLayout::from_json(text);
    if (!parsed.ok()) {
        return std::nullopt;
    }
    return parsed.value().to_json();
}

std::optional<std::filesystem::path> resolve_notebook_resource_path(
    StringView relative_path)
{
    if (relative_path.empty()) {
        return std::nullopt;
    }

    const std::filesystem::path joined =
        std::filesystem::path(String(kNotebookResourceRootPath)) /
        std::filesystem::path(String(relative_path));
    return resolve_repo_path(joined.generic_string());
}

struct ParsedNotebookShellBridgeManifestEntry {
    String sample_pack_id;
    String relative_path;
};

struct ParsedNotebookAssetManifestSpec {
    String workspace_entry_path;
    String route_catalog_path;
    std::vector<ParsedNotebookShellBridgeManifestEntry> shell_bridge_assets;
};

std::optional<ParsedNotebookAssetManifestSpec> parse_notebook_asset_manifest_json(
    StringView text)
{
    ParsedNotebookAssetManifestSpec spec;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == kNotebookWorkspaceEntryAssetId) {
            spec.workspace_entry_path = extract_json_string(text, pos);
        } else if (key == kNotebookRouteCatalogAssetId) {
            spec.route_catalog_path = extract_json_string(text, pos);
        } else if (key.rfind(String(kNotebookShellBridgeAssetPrefix), 0u) == 0u) {
            ParsedNotebookShellBridgeManifestEntry entry;
            entry.sample_pack_id =
                key.substr(kNotebookShellBridgeAssetPrefix.size());
            entry.relative_path = extract_json_string(text, pos);
            if (entry.sample_pack_id.empty() || entry.relative_path.empty()) {
                return std::nullopt;
            }
            spec.shell_bridge_assets.push_back(std::move(entry));
        } else {
            skip_json_value(text, pos);
        }

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    std::sort(
        spec.shell_bridge_assets.begin(),
        spec.shell_bridge_assets.end(),
        [](const ParsedNotebookShellBridgeManifestEntry& lhs,
           const ParsedNotebookShellBridgeManifestEntry& rhs) {
            if (lhs.sample_pack_id != rhs.sample_pack_id) {
                return lhs.sample_pack_id < rhs.sample_pack_id;
            }
            return lhs.relative_path < rhs.relative_path;
        });
    for (size_t index = 0u; index < spec.shell_bridge_assets.size(); ++index) {
        const ParsedNotebookShellBridgeManifestEntry& entry =
            spec.shell_bridge_assets[index];
        const String expected_relative_path =
            "shell_workspace_bridges/" + entry.sample_pack_id + ".json";
        if (entry.relative_path != expected_relative_path) {
            return std::nullopt;
        }
        if (index > 0u &&
            spec.shell_bridge_assets[index - 1u].sample_pack_id ==
                entry.sample_pack_id) {
            return std::nullopt;
        }
    }
    if (spec.workspace_entry_path.empty() || spec.route_catalog_path.empty() ||
        spec.shell_bridge_assets.empty()) {
        return std::nullopt;
    }
    return spec;
}

std::optional<ParsedNotebookAssetManifestSpec> notebook_asset_manifest_spec() {
    const std::optional<String> manifest_json =
        read_text_with_repo_fallback(kNotebookAssetManifestPath);
    if (!manifest_json.has_value()) {
        return std::nullopt;
    }
    return parse_notebook_asset_manifest_json(*manifest_json);
}

std::optional<String> parse_notebook_workspace_entry_id(StringView text) {
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == "entry_id") {
            return extract_json_string(text, pos);
        }
        skip_json_value(text, pos);

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    return std::nullopt;
}

bool notebook_workspace_entry_asset_is_ready(StringView text) {
    const std::optional<String> entry_id = parse_notebook_workspace_entry_id(text);
    return entry_id.has_value() && *entry_id == kNotebookWorkspaceEntryId;
}

struct ParsedRouteBindingSpec {
    String route_id;
    String entry_id;
    String surface_name;
    String canonical_surface;
    String logical_asset;
    String object_type;
    String frozen_entry_id;
    String version_tag;
    bool public_surface = true;
};

std::optional<ParsedRouteBindingSpec> parse_route_binding_json(StringView text) {
    ParsedRouteBindingSpec spec;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == "route_id") {
            spec.route_id = extract_json_string(text, pos);
        } else if (key == "entry_id") {
            spec.entry_id = extract_json_string(text, pos);
        } else if (key == "surface_name") {
            spec.surface_name = extract_json_string(text, pos);
        } else if (key == "canonical_surface") {
            spec.canonical_surface = extract_json_string(text, pos);
        } else if (key == "logical_asset") {
            spec.logical_asset = extract_json_string(text, pos);
        } else if (key == "object_type") {
            spec.object_type = extract_json_string(text, pos);
        } else if (key == "frozen_entry_id") {
            spec.frozen_entry_id = extract_json_string(text, pos);
        } else if (key == "version_tag") {
            spec.version_tag = extract_json_string(text, pos);
        } else if (key == "public_surface") {
            if (!extract_json_bool(text, pos, spec.public_surface)) {
                return std::nullopt;
            }
        } else {
            skip_json_value(text, pos);
        }

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    if (spec.route_id.empty() || spec.entry_id.empty() || spec.surface_name.empty() ||
        spec.canonical_surface.empty() || spec.logical_asset.empty() ||
        spec.object_type.empty() || spec.frozen_entry_id.empty() ||
        spec.version_tag.empty()) {
        return std::nullopt;
    }
    return spec;
}

struct ParsedNotebookRouteSpec {
    String route_id;
    String target_surface;
    String canonical_surface;
    String logical_asset;
    String frozen_entry_id;
    String object_type;
    String version_tag;
    bool public_surface = true;
};

std::optional<ParsedNotebookRouteSpec> parse_notebook_route_json(StringView text) {
    ParsedNotebookRouteSpec spec;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == "route_id") {
            spec.route_id = extract_json_string(text, pos);
        } else if (key == "target_surface") {
            spec.target_surface = extract_json_string(text, pos);
        } else if (key == "canonical_surface") {
            spec.canonical_surface = extract_json_string(text, pos);
        } else if (key == "logical_asset") {
            spec.logical_asset = extract_json_string(text, pos);
        } else if (key == "frozen_entry_id") {
            spec.frozen_entry_id = extract_json_string(text, pos);
        } else if (key == "object_type") {
            spec.object_type = extract_json_string(text, pos);
        } else if (key == "version_tag") {
            spec.version_tag = extract_json_string(text, pos);
        } else if (key == "public_surface") {
            if (!extract_json_bool(text, pos, spec.public_surface)) {
                return std::nullopt;
            }
        } else {
            skip_json_value(text, pos);
        }

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    if (spec.route_id.empty() || spec.target_surface.empty() ||
        spec.canonical_surface.empty() || spec.logical_asset.empty() ||
        spec.frozen_entry_id.empty() || spec.object_type.empty() ||
        spec.version_tag.empty()) {
        return std::nullopt;
    }
    return spec;
}

struct ParsedNotebookShellBridgeSpec {
    String packet;
    String sample_pack_id;
    String session_id;
    String asset_path;
    String workspace_session_json;
    String active_context_json;
    String layout_state_json;
    String result_dock_json;
    String crash_recovery_snapshot_json;
};

std::optional<ParsedNotebookShellBridgeSpec> parse_notebook_shell_bridge_json(
    StringView text)
{
    ParsedNotebookShellBridgeSpec spec;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') {
        return std::nullopt;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            return std::nullopt;
        }

        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            return std::nullopt;
        }
        ++pos;
        pos = skip_ws(text, pos);

        if (key == "packet") {
            spec.packet = extract_json_string(text, pos);
        } else if (key == "sample_pack_id") {
            spec.sample_pack_id = extract_json_string(text, pos);
        } else if (key == "session_id") {
            spec.session_id = extract_json_string(text, pos);
        } else if (key == "asset_path") {
            spec.asset_path = extract_json_string(text, pos);
        } else if (key == "workspace_session_json") {
            spec.workspace_session_json = extract_json_string(text, pos);
        } else if (key == "active_context_json") {
            spec.active_context_json = extract_json_string(text, pos);
        } else if (key == "layout_state_json") {
            spec.layout_state_json = extract_json_string(text, pos);
        } else if (key == "result_dock_json") {
            spec.result_dock_json = extract_json_string(text, pos);
        } else if (key == "crash_recovery_snapshot_json") {
            spec.crash_recovery_snapshot_json = extract_json_string(text, pos);
        } else {
            skip_json_value(text, pos);
        }

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }

    if (spec.packet.empty() || spec.sample_pack_id.empty() || spec.session_id.empty() ||
        spec.asset_path.empty() || spec.workspace_session_json.empty() ||
        spec.active_context_json.empty() || spec.layout_state_json.empty() ||
        spec.result_dock_json.empty() || spec.crash_recovery_snapshot_json.empty()) {
        return std::nullopt;
    }
    return spec;
}

bool json_string_field_equals(
    StringView object_json,
    StringView field_name,
    StringView expected_value)
{
    const std::optional<String> actual =
        extract_json_string_field(object_json, field_name);
    return actual.has_value() && *actual == expected_value;
}

bool json_string_field_present(
    StringView object_json,
    StringView field_name)
{
    return extract_json_string_field(object_json, field_name).has_value();
}

bool json_bool_field_equals(
    StringView object_json,
    StringView field_name,
    bool expected_value)
{
    const std::optional<bool> actual =
        extract_json_bool_field(object_json, field_name);
    return actual.has_value() && *actual == expected_value;
}

bool notebook_layout_roles_are_ready(
    StringView layout_state_json,
    StringView active_document_id,
    StringView active_panel_id,
    StringView result_panel_id,
    StringView active_cell_id,
    StringView recovery_record_id,
    StringView sample_pack_id,
    StringView session_id)
{
    const std::optional<String> root_panel_json =
        extract_json_object_field(layout_state_json, "root");
    if (!root_panel_json.has_value() ||
        !json_string_field_equals(*root_panel_json, "panel_id", active_panel_id) ||
        !json_string_field_equals(*root_panel_json, "panel_role", "notebook_editor") ||
        !json_string_field_equals(*root_panel_json, "document_id", active_document_id) ||
        !json_string_field_equals(*root_panel_json, "document_role", "notebook_session") ||
        !json_string_field_equals(*root_panel_json, "active_cell_id", active_cell_id) ||
        !json_string_field_equals(*root_panel_json, "session_id", session_id)) {
        return false;
    }

    bool found_result_panel = false;
    const std::vector<String> floating_panels =
        extract_json_object_array_field(layout_state_json, "floating_panels");
    for (const String& panel_json : floating_panels) {
        if (!json_string_field_equals(panel_json, "panel_id", result_panel_id)) {
            continue;
        }
        found_result_panel =
            json_string_field_equals(panel_json, "panel_role", "result_dock") &&
            json_string_field_equals(panel_json, "recovery_record_id", recovery_record_id) &&
            json_string_field_equals(panel_json, "sample_pack_id", sample_pack_id) &&
            json_string_field_equals(panel_json, "session_id", session_id);
        break;
    }

    return found_result_panel;
}

bool notebook_open_document_roles_are_ready(
    const std::vector<String>& document_objects,
    StringView active_document_id,
    StringView notebook_path,
    StringView active_cell_id,
    StringView sample_pack_id,
    StringView session_id)
{
    bool found_active_notebook_document = false;
    for (const String& document_json : document_objects) {
        const std::optional<String> document_role =
            extract_json_string_field(document_json, "document_role");
        if (!document_role.has_value() || document_role->empty()) {
            return false;
        }

        if (*document_role == "notebook_session") {
            const bool is_active_document =
                json_string_field_equals(
                    document_json,
                    "document_id",
                    active_document_id);
            if (!is_active_document) {
                continue;
            }
            found_active_notebook_document =
                json_string_field_equals(document_json, "file_path", notebook_path) &&
                json_string_field_equals(document_json, "active_cell_id", active_cell_id) &&
                json_string_field_equals(document_json, "sample_pack_id", sample_pack_id) &&
                json_string_field_equals(document_json, "session_id", session_id);
            if (!found_active_notebook_document) {
                return false;
            }
            continue;
        }

        if (*document_role != "attached_document" ||
            !json_string_field_equals(
                document_json,
                "linked_notebook_document_id",
                active_document_id) ||
            !json_string_field_equals(document_json, "sample_pack_id", sample_pack_id) ||
            !json_string_field_equals(document_json, "session_id", session_id)) {
            return false;
        }
    }

    return found_active_notebook_document;
}

bool notebook_unsaved_change_bindings_are_ready(
    const std::vector<String>& change_objects,
    StringView active_document_id,
    StringView active_cell_id,
    StringView recovery_record_id,
    StringView resume_token,
    StringView sample_pack_id,
    StringView session_id,
    bool recovery_clean_shutdown)
{
    if (recovery_clean_shutdown) {
        return change_objects.empty();
    }
    if (change_objects.empty()) {
        return false;
    }

    bool found_active_document_change = false;
    for (const String& change_json : change_objects) {
        if (!json_string_field_equals(change_json, "document_id", active_document_id)) {
            continue;
        }

        const std::optional<String> backup_path =
            extract_json_string_field(change_json, "backup_path");
        found_active_document_change =
            json_string_field_equals(change_json, "active_cell_id", active_cell_id) &&
            json_string_field_equals(change_json, "record_id", recovery_record_id) &&
            json_string_field_equals(change_json, "resume_token", resume_token) &&
            json_string_field_equals(change_json, "sample_pack_id", sample_pack_id) &&
            json_string_field_equals(change_json, "session_id", session_id) &&
            backup_path.has_value() &&
            !backup_path->empty();
        if (!found_active_document_change) {
            return false;
        }
    }

    return found_active_document_change;
}

bool notebook_crash_recovery_role_bindings_are_ready(
    StringView crash_recovery_snapshot_json,
    StringView active_document_id,
    StringView notebook_path,
    StringView active_cell_id,
    StringView recovery_record_id,
    StringView resume_token,
    StringView sample_pack_id,
    StringView session_id,
    bool recovery_clean_shutdown)
{
    const std::vector<String> document_objects =
        extract_json_object_array_field(crash_recovery_snapshot_json, "open_documents");
    if (document_objects.empty() ||
        !notebook_open_document_roles_are_ready(
            document_objects,
            active_document_id,
            notebook_path,
            active_cell_id,
            sample_pack_id,
            session_id)) {
        return false;
    }

    const std::vector<String> change_objects =
        extract_json_object_array_field(crash_recovery_snapshot_json, "unsaved_changes");
    return notebook_unsaved_change_bindings_are_ready(
        change_objects,
        active_document_id,
        active_cell_id,
        recovery_record_id,
        resume_token,
        sample_pack_id,
        session_id,
        recovery_clean_shutdown);
}

bool notebook_typed_shell_contracts_are_ready(
    const ParsedNotebookShellBridgeSpec& spec,
    const WorkspaceSession& workspace_session,
    const ActiveContext& active_context,
    const PanelLayout& layout,
    StringView notebook_path,
    bool recovery_clean_shutdown,
    StringView result_dock_json,
    StringView crash_recovery_snapshot_json)
{
    const std::optional<String> binding_json =
        extract_json_object_field(spec.workspace_session_json, "notebook_binding");
    if (!binding_json.has_value()) {
        return false;
    }

    const String workspace_session_id = workspace_session.session_id().to_string();
    const std::optional<String> binding_active_cell =
        extract_json_string_field(*binding_json, "active_cell_id");
    const std::optional<String> binding_recovery_record_id =
        extract_json_string_field(*binding_json, "recovery_record_id");
    if (!binding_active_cell.has_value() ||
        !binding_recovery_record_id.has_value() ||
        binding_recovery_record_id->empty()) {
        return false;
    }

    const std::optional<String> kernel_name =
        workspace_session.get_env("HALA_NOTEBOOK_KERNEL");
    const std::optional<String> execution_profile =
        workspace_session.get_env("HALA_NOTEBOOK_EXECUTION_PROFILE");
    const std::optional<String> debug_profile =
        workspace_session.get_env("HALA_NOTEBOOK_DEBUG_PROFILE");
    if (!kernel_name.has_value() || kernel_name->empty() ||
        !execution_profile.has_value() || execution_profile->empty() ||
        !debug_profile.has_value() || debug_profile->empty()) {
        return false;
    }

    if (!json_string_field_equals(*binding_json, "sample_pack_id", spec.sample_pack_id) ||
        !json_string_field_equals(*binding_json, "workspace_session_id", workspace_session_id) ||
        !json_string_field_equals(*binding_json, "session_id", spec.session_id) ||
        !json_string_field_equals(*binding_json, "notebook_path", notebook_path) ||
        !json_string_field_equals(*binding_json, "kernel_name", *kernel_name) ||
        !json_string_field_equals(*binding_json, "kernel_language", "python") ||
        !json_string_field_equals(*binding_json, "execution_profile_id", *execution_profile) ||
        !json_string_field_equals(*binding_json, "debug_profile_id", *debug_profile) ||
        !json_string_field_equals(*binding_json, "workspace_result_asset_path", "workspace_session_result_object_pack") ||
        !json_string_field_equals(*binding_json, "recovery_cache_asset_path", "execution_recovery_cache_pack") ||
        !json_string_field_equals(*binding_json, "workspace_entry", kNotebookWorkspaceEntry) ||
        !json_string_field_equals(*binding_json, "scheduler_entry", kNotebookSchedulerEntry) ||
        !json_string_field_equals(*binding_json, "project_entry", kNotebookProjectEntry) ||
        !json_string_field_present(*binding_json, "binding_id")) {
        return false;
    }

    const std::optional<String> focus_json =
        extract_json_object_field(spec.active_context_json, "notebook_focus");
    if (!focus_json.has_value() ||
        !active_context.active_document_id().has_value() ||
        !active_context.active_panel_id().has_value()) {
        return false;
    }

    const String active_document_id =
        active_context.active_document_id()->to_string();
    const String active_panel_id =
        active_context.active_panel_id()->to_string();
    const std::optional<String> result_panel_id =
        extract_json_string_field(*focus_json, "result_panel_id");
    if (!result_panel_id.has_value() || result_panel_id->empty()) {
        return false;
    }
    const UniqueId result_panel_unique_id =
        UniqueId::from_string(*result_panel_id);
    if (result_panel_unique_id.is_null() ||
        layout.find_panel(result_panel_unique_id) == nullptr) {
        return false;
    }
    if (!notebook_layout_roles_are_ready(
            spec.layout_state_json,
            active_document_id,
            active_panel_id,
            *result_panel_id,
            *binding_active_cell,
            *binding_recovery_record_id,
            spec.sample_pack_id,
            spec.session_id)) {
        return false;
    }

    if (!json_string_field_equals(*focus_json, "sample_pack_id", spec.sample_pack_id) ||
        !json_string_field_equals(*focus_json, "workspace_session_id", workspace_session_id) ||
        !json_string_field_equals(*focus_json, "session_id", spec.session_id) ||
        !json_string_field_equals(*focus_json, "active_cell_id", *binding_active_cell) ||
        !json_string_field_equals(*focus_json, "notebook_document_id", active_document_id) ||
        !json_string_field_equals(*focus_json, "notebook_panel_id", active_panel_id) ||
        !json_string_field_equals(*focus_json, "workspace_result_asset_path", "workspace_session_result_object_pack") ||
        !json_string_field_equals(*focus_json, "recovery_record_id", *binding_recovery_record_id)) {
        return false;
    }

    const std::optional<String> recovery_state_json = extract_json_object_field(
        crash_recovery_snapshot_json,
        "notebook_recovery_state");
    if (!recovery_state_json.has_value()) {
        return false;
    }

    const std::optional<String> layout_id =
        extract_json_string_field(spec.layout_state_json, "layout_id");
    const std::optional<String> result_dock_id =
        extract_json_string_field(result_dock_json, "dock_id");
    if (!layout_id.has_value() || layout_id->empty() ||
        !result_dock_id.has_value() || result_dock_id->empty()) {
        return false;
    }
    const std::optional<String> recovery_resume_token =
        extract_json_string_field(*recovery_state_json, "resume_token");
    if (!recovery_resume_token.has_value() || recovery_resume_token->empty() ||
        !notebook_crash_recovery_role_bindings_are_ready(
            crash_recovery_snapshot_json,
            active_document_id,
            notebook_path,
            *binding_active_cell,
            *binding_recovery_record_id,
            *recovery_resume_token,
            spec.sample_pack_id,
            spec.session_id,
            recovery_clean_shutdown)) {
        return false;
    }

    return
        json_string_field_equals(*recovery_state_json, "sample_pack_id", spec.sample_pack_id) &&
        json_string_field_equals(*recovery_state_json, "workspace_session_id", workspace_session_id) &&
        json_string_field_equals(*recovery_state_json, "active_context_id", active_context.context_id().to_string()) &&
        json_string_field_equals(*recovery_state_json, "layout_id", *layout_id) &&
        json_string_field_equals(*recovery_state_json, "result_dock_id", *result_dock_id) &&
        json_string_field_equals(*recovery_state_json, "session_id", spec.session_id) &&
        json_string_field_equals(*recovery_state_json, "record_id", *binding_recovery_record_id) &&
        json_string_field_equals(*recovery_state_json, "notebook_path", notebook_path) &&
        json_string_field_equals(*recovery_state_json, "active_cell_id", *binding_active_cell) &&
        json_string_field_equals(*recovery_state_json, "cache_asset_path", "execution_recovery_cache_pack") &&
        json_string_field_equals(*recovery_state_json, "recovery_record_asset_path", "execution_recovery_cache_pack/recovery_record") &&
        json_string_field_equals(*recovery_state_json, "workspace_result_asset_path", "workspace_session_result_object_pack") &&
        json_string_field_equals(*recovery_state_json, "resume_token", *recovery_resume_token) &&
        json_string_field_present(*recovery_state_json, "trigger") &&
        json_bool_field_equals(*recovery_state_json, "clean_shutdown", recovery_clean_shutdown);
}

bool notebook_shell_bridge_json_is_ready(
    StringView text,
    StringView expected_sample_pack_id = {})
{
    const std::optional<ParsedNotebookShellBridgeSpec> spec =
        parse_notebook_shell_bridge_json(text);
    if (!spec.has_value() || spec->packet != kNotebookShellBridgePacket ||
        spec->asset_path != "shell_workspace_bridges/" + spec->sample_pack_id) {
        return false;
    }
    if (!expected_sample_pack_id.empty() &&
        spec->sample_pack_id != expected_sample_pack_id) {
        return false;
    }

    const std::optional<String> normalized_spec_workspace_session_json =
        normalize_workspace_session_json(spec->workspace_session_json);
    if (!normalized_spec_workspace_session_json.has_value()) {
        return false;
    }
    const ShellResult<WorkspaceSession> workspace_session =
        WorkspaceSession::from_json(spec->workspace_session_json);
    if (!workspace_session.ok() ||
        workspace_session.value().get_state() != SessionState::Active) {
        return false;
    }
    const ShellResult<WorkspaceSession> hydrated_workspace_session =
        WorkspaceSession::from_json(text);
    if (!hydrated_workspace_session.ok() ||
        hydrated_workspace_session.value().to_json() !=
            *normalized_spec_workspace_session_json) {
        return false;
    }
    const std::optional<String> sample_pack_env =
        workspace_session.value().get_env("HALA_NOTEBOOK_SAMPLE_PACK");
    const std::optional<String> notebook_session_env =
        workspace_session.value().get_env("HALA_NOTEBOOK_SESSION_ID");
    const std::optional<String> notebook_path_env =
        workspace_session.value().get_env("HALA_NOTEBOOK_PATH");
    const std::optional<String> workspace_entry_env =
        workspace_session.value().get_env("HALA_WORKSPACE_ENTRY");
    const std::optional<String> scheduler_entry_env =
        workspace_session.value().get_env("HALA_SCHEDULER_ENTRY");
    const std::optional<String> project_entry_env =
        workspace_session.value().get_env("HALA_PROJECT_ENTRY");
    if (!sample_pack_env.has_value() || *sample_pack_env != spec->sample_pack_id ||
        !notebook_session_env.has_value() ||
        *notebook_session_env != spec->session_id ||
        !notebook_path_env.has_value() || notebook_path_env->empty() ||
        !workspace_entry_env.has_value() ||
        *workspace_entry_env != kNotebookWorkspaceEntry ||
        !scheduler_entry_env.has_value() ||
        *scheduler_entry_env != kNotebookSchedulerEntry ||
        !project_entry_env.has_value() ||
        *project_entry_env != kNotebookProjectEntry) {
        return false;
    }

    const ShellResult<ActiveContext> active_context =
        ActiveContext::from_json(spec->active_context_json);
    if (!active_context.ok() ||
        active_context.value().context_type() != ContextType::Notebook ||
        !active_context.value().active_document_id().has_value() ||
        !active_context.value().active_panel_id().has_value() ||
        !active_context.value().active_project_id().has_value()) {
        return false;
    }
    if (workspace_session.value().active_project_id() !=
        active_context.value().active_project_id()) {
        return false;
    }
    const UniqueId active_document_id =
        *active_context.value().active_document_id();
    const UniqueId active_panel_id =
        *active_context.value().active_panel_id();
    const std::optional<String> normalized_spec_active_context_json =
        normalize_active_context_json(spec->active_context_json);
    if (!normalized_spec_active_context_json.has_value()) {
        return false;
    }
    const ShellResult<ActiveContext> hydrated_active_context =
        ActiveContext::from_json(text);
    if (!hydrated_active_context.ok() ||
        hydrated_active_context.value().to_json() !=
            *normalized_spec_active_context_json) {
        return false;
    }

    const ShellResult<PanelLayout> layout =
        PanelLayout::from_json(spec->layout_state_json);
    if (!layout.ok() || layout.value().get_all_panels().empty() ||
        layout.value().find_panel(active_panel_id) == nullptr) {
        return false;
    }
    const std::optional<String> normalized_spec_layout_json =
        normalize_layout_json(spec->layout_state_json);
    if (!normalized_spec_layout_json.has_value()) {
        return false;
    }
    const ShellResult<PanelLayout> hydrated_layout = PanelLayout::from_json(text);
    if (!hydrated_layout.ok() ||
        hydrated_layout.value().to_json() != *normalized_spec_layout_json) {
        return false;
    }

    const ShellResult<ResultDock> result_dock =
        ResultDock::from_json(spec->result_dock_json);
    if (!result_dock.ok() || result_dock.value().count() == 0u ||
        result_dock.value().max_entries() < result_dock.value().count() ||
        result_dock.value().max_total_bytes() <
            result_dock.value().total_size_bytes()) {
        return false;
    }
    const ShellResult<ResultDock> hydrated_result_dock = ResultDock::from_json(text);
    if (!hydrated_result_dock.ok() ||
        hydrated_result_dock.value().to_json() != result_dock.value().to_json()) {
        return false;
    }
    bool found_workspace_session_report = false;
    bool found_recovery_report = false;
    std::optional<bool> recovery_clean_shutdown;
    for (const ResultEntry* entry :
         result_dock.value().get_recent(result_dock.value().count())) {
        if (entry == nullptr || entry->result_type != ResultType::Report) {
            continue;
        }

        const auto asset_path_it = entry->metadata.find("asset_path");
        if (asset_path_it == entry->metadata.end()) {
            continue;
        }

        if (asset_path_it->second == "workspace_session_result_object_pack") {
            const auto session_id_it = entry->metadata.find("session_id");
            found_workspace_session_report =
                found_workspace_session_report ||
                (session_id_it != entry->metadata.end() &&
                 session_id_it->second == spec->session_id);
        } else if (asset_path_it->second ==
                   "execution_recovery_cache_pack/recovery_record") {
            found_recovery_report = true;
            const auto clean_shutdown_it =
                entry->metadata.find("clean_shutdown");
            if (clean_shutdown_it != entry->metadata.end()) {
                const std::optional<bool> parsed_clean_shutdown =
                    clean_shutdown_it->second == "true"  ? std::optional<bool>(true)
                    : clean_shutdown_it->second == "false" ? std::optional<bool>(false)
                                                            : std::nullopt;
                if (!parsed_clean_shutdown.has_value()) {
                    return false;
                }
                if (recovery_clean_shutdown.has_value() &&
                    *recovery_clean_shutdown != *parsed_clean_shutdown) {
                    return false;
                }
                recovery_clean_shutdown = parsed_clean_shutdown;
            }
        }
    }
    if (!found_workspace_session_report || !found_recovery_report ||
        !recovery_clean_shutdown.has_value()) {
        return false;
    }

    const ShellResult<CrashRecoverySnapshot> crash_snapshot =
        CrashRecoverySnapshot::from_json(spec->crash_recovery_snapshot_json);
    if (!crash_snapshot.ok() || crash_snapshot.value().open_documents.empty()) {
        return false;
    }
    const ShellResult<CrashRecoverySnapshot> hydrated_crash_snapshot =
        CrashRecoverySnapshot::from_json(text);
    if (!hydrated_crash_snapshot.ok() ||
        hydrated_crash_snapshot.value().to_json() !=
            crash_snapshot.value().to_json()) {
        return false;
    }
    const std::optional<String> normalized_snapshot_workspace_session_json =
        normalize_workspace_session_json(crash_snapshot.value().session_state_json);
    const std::optional<String> normalized_snapshot_active_context_json =
        normalize_active_context_json(crash_snapshot.value().active_context_json);
    const std::optional<String> normalized_snapshot_layout_json =
        normalize_layout_json(crash_snapshot.value().layout_state_json);
    if (!normalized_snapshot_workspace_session_json.has_value() ||
        !normalized_snapshot_active_context_json.has_value() ||
        !normalized_snapshot_layout_json.has_value() ||
        *normalized_snapshot_workspace_session_json != *normalized_spec_workspace_session_json ||
        *normalized_snapshot_active_context_json != *normalized_spec_active_context_json ||
        *normalized_snapshot_layout_json != *normalized_spec_layout_json) {
        return false;
    }
    const DocumentState& first_open_document =
        crash_snapshot.value().open_documents.front();
    if (first_open_document.document_id != active_document_id ||
        first_open_document.file_path != *notebook_path_env) {
        return false;
    }
    bool found_active_document = false;
    for (const DocumentState& document : crash_snapshot.value().open_documents) {
        if (document.document_id == active_document_id) {
            found_active_document = !document.file_path.empty();
            break;
        }
    }
    if (!found_active_document) {
        return false;
    }
    for (const UnsavedChange& change : crash_snapshot.value().unsaved_changes) {
        bool found_change_document = false;
        for (const DocumentState& document : crash_snapshot.value().open_documents) {
            if (document.document_id == change.document_id) {
                found_change_document = true;
                break;
            }
        }
        if (!found_change_document) {
            return false;
        }
    }
    if (*recovery_clean_shutdown &&
        !crash_snapshot.value().unsaved_changes.empty()) {
        return false;
    }
    if (!*recovery_clean_shutdown &&
        crash_snapshot.value().unsaved_changes.empty()) {
        return false;
    }

    if (!notebook_typed_shell_contracts_are_ready(
            *spec,
            workspace_session.value(),
            active_context.value(),
            layout.value(),
            *notebook_path_env,
            *recovery_clean_shutdown,
            spec->result_dock_json,
            spec->crash_recovery_snapshot_json)) {
        return false;
    }

    return true;
}

struct NotebookShellBridgeAssetSpec {
    String sample_pack_id;
    std::filesystem::path path;
};

std::vector<NotebookShellBridgeAssetSpec> notebook_shell_bridge_asset_specs() {
    std::vector<NotebookShellBridgeAssetSpec> assets;
    const std::optional<ParsedNotebookAssetManifestSpec> manifest =
        notebook_asset_manifest_spec();
    if (!manifest.has_value()) {
        return assets;
    }

    std::error_code ec;
    for (const ParsedNotebookShellBridgeManifestEntry& entry :
         manifest->shell_bridge_assets) {
        const std::optional<std::filesystem::path> resolved =
            resolve_notebook_resource_path(entry.relative_path);
        if (!resolved.has_value() ||
            !std::filesystem::is_regular_file(*resolved, ec) || ec) {
            return {};
        }
        if (resolved->extension() != ".json") {
            return {};
        }
        assets.push_back({entry.sample_pack_id, *resolved});
    }
    return assets;
}

bool notebook_shell_bridge_assets_ready() {
    const std::vector<NotebookShellBridgeAssetSpec> assets =
        notebook_shell_bridge_asset_specs();
    if (assets.empty()) {
        return false;
    }

    for (const NotebookShellBridgeAssetSpec& asset : assets) {
        std::ifstream stream(asset.path, std::ios::binary);
        if (!stream) {
            return false;
        }

        std::ostringstream buffer;
        buffer << stream.rdbuf();
        if (!notebook_shell_bridge_json_is_ready(
                buffer.str(),
                asset.sample_pack_id)) {
            return false;
        }
    }
    return true;
}

std::vector<RouteBinding> notebook_route_catalog_bindings() {
    std::vector<RouteBinding> parsed_bindings;
    const std::optional<ParsedNotebookAssetManifestSpec> manifest =
        notebook_asset_manifest_spec();
    if (!manifest.has_value()) {
        return parsed_bindings;
    }

    const std::optional<std::filesystem::path> workspace_entry_path =
        resolve_notebook_resource_path(manifest->workspace_entry_path);
    if (!workspace_entry_path.has_value()) {
        return parsed_bindings;
    }
    const std::optional<String> workspace_entry_json =
        read_text_with_repo_fallback(workspace_entry_path->generic_string());
    if (!workspace_entry_json.has_value() ||
        !notebook_workspace_entry_asset_is_ready(*workspace_entry_json)) {
        return parsed_bindings;
    }

    const std::optional<std::filesystem::path> route_catalog_path =
        resolve_notebook_resource_path(manifest->route_catalog_path);
    if (!route_catalog_path.has_value()) {
        return parsed_bindings;
    }

    const std::optional<String> catalog_json =
        read_text_with_repo_fallback(route_catalog_path->generic_string());
    if (!catalog_json.has_value()) {
        return parsed_bindings;
    }

    size_t pos = skip_ws(*catalog_json, 0u);
    if (pos >= catalog_json->size() || (*catalog_json)[pos] != '{') {
        return parsed_bindings;
    }

    String workspace_entry_id;
    std::vector<String> binding_objects;
    bool has_minimum_integration_set = false;
    bool saw_minimum_integration_set = false;
    size_t declared_route_count = 0u;
    bool saw_declared_route_count = false;
    size_t declared_canonical_surface_count = 0u;
    bool saw_declared_canonical_surface_count = false;
    std::vector<String> declared_minimum_targets;
    std::vector<String> declared_present_surfaces;
    std::vector<String> declared_missing_surfaces;
    std::vector<String> declared_minimum_canonical_surfaces;
    std::vector<String> route_objects;
    ++pos;
    while (pos < catalog_json->size()) {
        pos = skip_ws(*catalog_json, pos);
        if (pos >= catalog_json->size() || (*catalog_json)[pos] == '}') {
            break;
        }
        if ((*catalog_json)[pos] != '"') {
            return {};
        }

        const String key = extract_json_string(*catalog_json, pos);
        pos = skip_ws(*catalog_json, pos);
        if (pos >= catalog_json->size() || (*catalog_json)[pos] != ':') {
            return {};
        }
        ++pos;
        pos = skip_ws(*catalog_json, pos);

        if (key == "workspace_entry_id") {
            workspace_entry_id = extract_json_string(*catalog_json, pos);
        } else if (key == "has_minimum_integration_set") {
            if (!extract_json_bool(*catalog_json, pos, has_minimum_integration_set)) {
                return {};
            }
            saw_minimum_integration_set = true;
        } else if (key == "route_count") {
            if (!extract_json_size_t(*catalog_json, pos, declared_route_count)) {
                return {};
            }
            saw_declared_route_count = true;
        } else if (key == "canonical_surface_count") {
            if (!extract_json_size_t(*catalog_json, pos, declared_canonical_surface_count)) {
                return {};
            }
            saw_declared_canonical_surface_count = true;
        } else if (key == "minimum_integration_targets") {
            declared_minimum_targets = extract_json_string_array(*catalog_json, pos);
        } else if (key == "present_surfaces") {
            declared_present_surfaces = extract_json_string_array(*catalog_json, pos);
        } else if (key == "missing_surfaces") {
            declared_missing_surfaces = extract_json_string_array(*catalog_json, pos);
        } else if (key == "minimum_canonical_surfaces") {
            declared_minimum_canonical_surfaces =
                extract_json_string_array(*catalog_json, pos);
        } else if (key == "routes") {
            route_objects = extract_json_object_array(*catalog_json, pos);
        } else if (key == "registry_bindings") {
            binding_objects = extract_json_object_array(*catalog_json, pos);
        } else {
            skip_json_value(*catalog_json, pos);
        }

        pos = skip_ws(*catalog_json, pos);
        if (pos < catalog_json->size() && (*catalog_json)[pos] == ',') {
            ++pos;
        }
    }

    // Notebook routes are supplied by frozen external assets, so they must
    // remain reloadable after process start instead of being pinned by the
    // first lookup outcome.
    const std::vector<String> expected_minimum_targets =
        notebook_minimum_route_targets();
    const std::vector<String> expected_minimum_canonical_surfaces =
        notebook_minimum_canonical_surfaces();
    if (workspace_entry_id != kNotebookWorkspaceEntryId || binding_objects.empty() ||
        route_objects.empty() ||
        !saw_minimum_integration_set || !has_minimum_integration_set ||
        !saw_declared_route_count || !saw_declared_canonical_surface_count ||
        !matches_string_set(
            declared_minimum_targets,
            expected_minimum_targets) ||
        !matches_string_set(
            declared_minimum_canonical_surfaces,
            expected_minimum_canonical_surfaces) ||
        !notebook_shell_bridge_assets_ready() ||
        declared_route_count != route_objects.size() ||
        route_objects.size() != expected_minimum_targets.size() ||
        route_objects.size() != binding_objects.size()) {
        return {};
    }

    std::vector<ParsedNotebookRouteSpec> parsed_routes;
    parsed_routes.reserve(route_objects.size());
    std::vector<String> normalized_route_surfaces;
    normalized_route_surfaces.reserve(route_objects.size());
    for (const String& object_json : route_objects) {
        const std::optional<ParsedNotebookRouteSpec> route =
            parse_notebook_route_json(object_json);
        if (!route.has_value()) {
            return {};
        }

        const std::optional<RouteSurface> surface =
            route_surface_from_string(route->target_surface);
        if (!surface.has_value() ||
            !route_surface_is_minimum_integration_surface(*surface)) {
            return {};
        }

        const String expected_canonical =
            String(route_surface_canonical_name(*surface));
        const String expected_frozen_entry =
            String(notebook_frozen_entry_id_for_surface(*surface));
        if (expected_frozen_entry.empty() ||
            route->canonical_surface != expected_canonical ||
            route->frozen_entry_id != expected_frozen_entry) {
            return {};
        }
        if (contains_string(normalized_route_surfaces, expected_canonical)) {
            return {};
        }

        normalized_route_surfaces.push_back(expected_canonical);
        parsed_routes.push_back(*route);
    }
    const std::vector<String> normalized_missing_surfaces =
        notebook_missing_canonical_surfaces(normalized_route_surfaces);
    if (declared_canonical_surface_count != normalized_route_surfaces.size() ||
        !matches_string_set(declared_present_surfaces, normalized_route_surfaces) ||
        !matches_string_set(declared_missing_surfaces, normalized_missing_surfaces)) {
        return {};
    }

    RouteRegistry scratch_registry;
    parsed_bindings.reserve(binding_objects.size());
    for (const String& object_json : binding_objects) {
        const std::optional<ParsedRouteBindingSpec> spec =
            parse_route_binding_json(object_json);
        if (!spec.has_value() || spec->entry_id != workspace_entry_id) {
            return {};
        }

        const auto route_it = std::find_if(
            parsed_routes.begin(),
            parsed_routes.end(),
            [&spec](const ParsedNotebookRouteSpec& route) {
                return route.route_id == spec->route_id;
            });
        if (route_it == parsed_routes.end() ||
            spec->surface_name != route_it->target_surface ||
            spec->canonical_surface != route_it->canonical_surface ||
            spec->logical_asset != route_it->logical_asset ||
            spec->object_type != route_it->object_type ||
            spec->frozen_entry_id != route_it->frozen_entry_id ||
            spec->version_tag != route_it->version_tag ||
            spec->public_surface != route_it->public_surface) {
            return {};
        }

        if (scratch_registry.register_route(
                spec->route_id,
                spec->entry_id,
                spec->surface_name,
                spec->logical_asset,
                spec->object_type,
                spec->version_tag,
                spec->public_surface) != ShellStatus::Ok) {
            return {};
        }

        const std::optional<RouteBinding> normalized =
            scratch_registry.find_route(spec->route_id);
        if (!normalized.has_value() ||
            normalized->entry_id != spec->entry_id ||
            normalized->source_surface != spec->surface_name ||
            normalized->canonical_surface != spec->canonical_surface ||
            normalized->logical_asset != spec->logical_asset ||
            normalized->object_type != spec->object_type ||
            normalized->version_tag != spec->version_tag ||
            normalized->public_surface != spec->public_surface) {
            return {};
        }
        parsed_bindings.push_back(*normalized);
    }

    return parsed_bindings;
}

void append_notebook_fallback_routes_for_entry(
    StringView entry_id,
    std::vector<RouteBinding>& routes)
{
    if (entry_id != kNotebookWorkspaceEntryId) {
        return;
    }

    for (const RouteBinding& fallback : notebook_route_catalog_bindings()) {
        bool already_present = false;
        for (const RouteBinding& existing : routes) {
            if (existing.route_id == fallback.route_id ||
                (existing.entry_id == fallback.entry_id &&
                 existing.surface == fallback.surface)) {
                already_present = true;
                break;
            }
        }
        if (!already_present) {
            routes.push_back(fallback);
        }
    }
}

} // namespace

StringView route_surface_canonical_name(RouteSurface surface) noexcept {
    switch (surface) {
        case RouteSurface::DesktopWorkspace:
            return "desktop_shell.workspace";
        case RouteSurface::TaskScheduler:
            return "unified_task_scheduler";
        case RouteSurface::ProjectSpace:
            return "project_space";
        case RouteSurface::DataDirectoryDatabase:
            return "data_directory.database";
        case RouteSurface::VisualizationReportSystem:
            return "visualization.report_system";
        case RouteSurface::DiagnosticCenter:
            return "diagnostic_center";
        case RouteSurface::HelpTemplateSystem:
            return "help.template_system";
        case RouteSurface::DeliveryOfflineDistribution:
            return "delivery.offline_distribution";
    }
    return "unknown_surface";
}

StringView route_surface_plan_name(RouteSurface surface) noexcept {
    switch (surface) {
        case RouteSurface::DesktopWorkspace:
            return "unified_desktop_shell_workspace";
        case RouteSurface::TaskScheduler:
            return "unified_task_scheduler";
        case RouteSurface::ProjectSpace:
            return "unified_project_space";
        case RouteSurface::DataDirectoryDatabase:
            return "unified_data_directory_database";
        case RouteSurface::VisualizationReportSystem:
            return "unified_visualization_report_system";
        case RouteSurface::DiagnosticCenter:
            return "unified_diagnostic_center";
        case RouteSurface::HelpTemplateSystem:
            return "unified_help_template_system";
        case RouteSurface::DeliveryOfflineDistribution:
            return "unified_publish_offline_delivery";
    }
    return "unknown_whole_machine_surface";
}

std::optional<RouteSurface> route_surface_from_string(StringView name) noexcept {
    for (const RouteSurfaceAlias& alias : kRouteSurfaceAliases) {
        if (alias.alias == name) {
            return alias.surface;
        }
    }
    return std::nullopt;
}

bool route_surface_is_minimum_integration_surface(RouteSurface surface) noexcept {
    return static_cast<size_t>(surface) < HALA_MINIMUM_ROUTE_SURFACE_COUNT;
}

String RouteBinding::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"route_id\":\"" << json_escape(route_id) << "\","
           << "\"entry_id\":\"" << json_escape(entry_id) << "\","
           << "\"surface\":\"" << json_escape(canonical_surface) << "\","
           << "\"surface_plan_name\":\"" << json_escape(route_surface_plan_name(surface)) << "\","
           << "\"source_surface\":\"" << json_escape(source_surface) << "\","
           << "\"logical_asset\":\"" << json_escape(logical_asset) << "\","
           << "\"object_type\":\"" << json_escape(object_type) << "\","
           << "\"version_tag\":\"" << json_escape(version_tag) << "\","
           << "\"public_surface\":" << (public_surface ? "true" : "false")
           << '}';
    return stream.str();
}

String RouteCoverageReport::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"entry_id\":\"" << json_escape(entry_id) << "\","
           << "\"route_count\":" << route_count << ','
           << "\"canonical_surface_count\":" << canonical_surface_count << ','
           << "\"has_minimum_integration_set\":"
           << (has_minimum_integration_set ? "true" : "false") << ','
           << "\"has_whole_machine_set\":"
           << (has_whole_machine_set ? "true" : "false") << ','
           << "\"route_ids\":";
    append_json_string_array(stream, route_ids);
    stream << ",\"present_surfaces\":";
    append_json_string_array(stream, present_surfaces);
    stream << ",\"missing_surfaces\":";
    append_json_string_array(stream, missing_surfaces);
    stream << ",\"alias_surfaces\":";
    append_json_string_array(stream, alias_surfaces);
    stream << '}';
    return stream.str();
}

ShellStatus RouteRegistry::register_route(RouteBinding binding) {
    if (binding.route_id.empty() || binding.entry_id.empty() || binding.source_surface.empty()) {
        return ShellStatus::InvalidState;
    }

    const std::optional<RouteSurface> surface = route_surface_from_string(binding.source_surface);
    if (!surface.has_value()) {
        return ShellStatus::NotFound;
    }

    binding.surface = *surface;
    binding.canonical_surface = String(route_surface_canonical_name(*surface));

    for (const RouteBinding& existing : routes_) {
        if (existing.route_id == binding.route_id) {
            // Frozen notebook route catalogs may be replayed more than once after
            // shell startup; exact replays should be idempotent, but any drift
            // must still fail fast.
            if (route_bindings_match_for_replay(existing, binding)) {
                return ShellStatus::Ok;
            }
            return ShellStatus::Error;
        }
        if (existing.entry_id == binding.entry_id && existing.surface == binding.surface) {
            if (route_bindings_match_for_replay(existing, binding)) {
                return ShellStatus::Ok;
            }
            return ShellStatus::InvalidState;
        }
    }

    routes_.push_back(std::move(binding));
    return ShellStatus::Ok;
}

ShellStatus RouteRegistry::register_route(
    String route_id,
    String entry_id,
    String surface_name,
    String logical_asset,
    String object_type,
    String version_tag,
    bool public_surface)
{
    RouteBinding binding;
    binding.route_id = std::move(route_id);
    binding.entry_id = std::move(entry_id);
    binding.source_surface = std::move(surface_name);
    binding.logical_asset = std::move(logical_asset);
    binding.object_type = std::move(object_type);
    binding.version_tag = std::move(version_tag);
    binding.public_surface = public_surface;
    return register_route(std::move(binding));
}

std::optional<RouteBinding> RouteRegistry::find_route(StringView route_id) const {
    for (const RouteBinding& binding : routes_) {
        if (binding.route_id == route_id) {
            return binding;
        }
    }
    for (const RouteBinding& binding : notebook_route_catalog_bindings()) {
        if (binding.route_id == route_id) {
            return binding;
        }
    }
    return std::nullopt;
}

std::vector<RouteBinding> RouteRegistry::routes_for_entry(StringView entry_id) const {
    std::vector<RouteBinding> result;
    for (const RouteBinding& binding : routes_) {
        if (binding.entry_id == entry_id) {
            result.push_back(binding);
        }
    }
    append_notebook_fallback_routes_for_entry(entry_id, result);
    return result;
}

std::vector<RouteBinding> RouteRegistry::routes_for_surface(RouteSurface surface) const {
    std::vector<RouteBinding> result;
    for (const RouteBinding& binding : routes_) {
        if (route_binding_matches_surface(binding, surface)) {
            result.push_back(binding);
        }
    }
    for (const RouteBinding& fallback : notebook_route_catalog_bindings()) {
        if (!route_binding_matches_surface(fallback, surface)) {
            continue;
        }
        bool already_present = false;
        for (const RouteBinding& existing : result) {
            if (existing.route_id == fallback.route_id) {
                already_present = true;
                break;
            }
        }
        if (!already_present) {
            result.push_back(fallback);
        }
    }
    return result;
}

RouteCoverageReport RouteRegistry::coverage_for_entry(StringView entry_id) const {
    RouteCoverageReport report;
    report.entry_id = String(entry_id);

    std::array<bool, HALA_WHOLE_MACHINE_ROUTE_SURFACE_COUNT> present{};

    for (const RouteBinding& binding : routes_for_entry(entry_id)) {
        report.route_count += 1u;
        report.route_ids.push_back(binding.route_id);
        report.alias_surfaces.push_back(binding.source_surface);

        const size_t surface_index = static_cast<size_t>(binding.surface);
        if (surface_index < present.size() && !present[surface_index]) {
            present[surface_index] = true;
            report.canonical_surface_count += 1u;
            report.present_surfaces.push_back(String(route_surface_canonical_name(binding.surface)));
        }
    }

    report.has_minimum_integration_set = true;
    report.has_whole_machine_set = true;

    for (size_t index = 0u; index < present.size(); ++index) {
        const RouteSurface surface = static_cast<RouteSurface>(index);
        if (!present[index]) {
            report.missing_surfaces.push_back(String(route_surface_canonical_name(surface)));
            if (route_surface_is_minimum_integration_surface(surface)) {
                report.has_minimum_integration_set = false;
            }
            report.has_whole_machine_set = false;
        }
    }

    return report;
}

} // namespace hala::shell
