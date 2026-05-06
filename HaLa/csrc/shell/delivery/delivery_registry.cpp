/**
 * delivery_registry.cpp - Whole-machine delivery registry implementation
 */

#include "hala/shell/delivery_registry.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

namespace hala::shell {

namespace {

struct DeliveryArtifactAlias {
    DeliveryArtifactKind kind;
    StringView alias;
};

struct DeliveryEvidenceAlias {
    DeliveryEvidenceKind kind;
    StringView alias;
};

struct ParsedManifestRoute {
    String source_surface;
    String route_value;
};

struct ParsedManifestSpec {
    String manifest_id;
    std::vector<String> required_formal_objects;
    std::vector<ParsedManifestRoute> delivery_routes;
    String template_bundle_id;
    std::vector<String> public_sample_ids;
    String summary;
};

struct ParsedDeliveryGuardEvidenceSpec {
    String evidence_id;
    DeliveryEvidenceKind kind = DeliveryEvidenceKind::InstalledPackageSmokeScript;
    String source_path;
    bool required = true;
};

struct ParsedDeliveryGuardBundleSpec {
    String manifest_source_path;
    std::vector<ParsedDeliveryGuardEvidenceSpec> evidence;
};

constexpr std::array<DeliveryArtifactAlias, 13> kDeliveryArtifactAliases{{
    {DeliveryArtifactKind::InstallationImage, "installation_image"},
    {DeliveryArtifactKind::InstallationImage, "installer_image"},
    {DeliveryArtifactKind::ComponentManifest, "component_manifest"},
    {DeliveryArtifactKind::ComponentManifest, "component_inventory"},
    {DeliveryArtifactKind::DriverCheckResult, "driver_check_result"},
    {DeliveryArtifactKind::DriverCheckResult, "driver_probe_result"},
    {DeliveryArtifactKind::IncrementalPatch, "incremental_patch"},
    {DeliveryArtifactKind::IncrementalPatch, "delta_patch"},
    {DeliveryArtifactKind::RollbackImage, "rollback_image"},
    {DeliveryArtifactKind::RollbackImage, "rollback_bundle"},
    {DeliveryArtifactKind::OfflinePackageIndex, "offline_package_index"},
    {DeliveryArtifactKind::OfflinePackageIndex, "offline_distribution_index"},
    {DeliveryArtifactKind::OfflinePackageIndex, "offline_index"},
}};

constexpr std::array<DeliveryEvidenceAlias, 8> kDeliveryEvidenceAliases{{
    {DeliveryEvidenceKind::InstalledPackageSmokeScript, "installed_package_smoke_script"},
    {DeliveryEvidenceKind::InstalledPackageSmokeScript, "installed_package_smoke"},
    {DeliveryEvidenceKind::WindowsLoaderProbeScript, "windows_loader_probe_script"},
    {DeliveryEvidenceKind::WindowsLoaderProbeScript, "windows_loader_probe"},
    {DeliveryEvidenceKind::WindowsRegressionGateScript, "windows_regression_gate_script"},
    {DeliveryEvidenceKind::WindowsRegressionGateScript, "windows_regression_gate"},
    {DeliveryEvidenceKind::PackagingEvidenceDocument, "packaging_evidence_document"},
    {DeliveryEvidenceKind::PackagingEvidenceDocument, "packaging_document"},
}};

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
        const char close = (open == '{') ? '}' : ']';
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
        if (text[pos] == '"') {
            result.push_back(extract_json_string(text, pos));
        } else {
            skip_json_value(text, pos);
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

std::vector<ParsedManifestRoute> extract_json_route_map(StringView text, size_t& pos) {
    std::vector<ParsedManifestRoute> result;
    pos = skip_ws(text, pos);
    if (pos >= text.size() || text[pos] != '{') {
        return result;
    }

    ++pos;
    while (pos < text.size()) {
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] == '}') {
            break;
        }
        if (text[pos] != '"') {
            result.clear();
            return result;
        }

        ParsedManifestRoute route;
        route.source_surface = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') {
            result.clear();
            return result;
        }
        ++pos;
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != '"') {
            result.clear();
            return result;
        }
        route.route_value = extract_json_string(text, pos);
        result.push_back(std::move(route));

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
        }
    }
    if (pos < text.size() && text[pos] == '}') {
        ++pos;
    }
    return result;
}

bool filesystem_exists(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::exists(path, ec) && !ec;
}

bool path_exists_with_repo_fallback(StringView text) {
    if (text.empty()) {
        return false;
    }

    const String raw_text(text);
    const std::filesystem::path raw_path(raw_text);
    if (raw_path.is_absolute()) {
        return filesystem_exists(raw_path);
    }
    if (filesystem_exists(raw_path)) {
        return true;
    }

    std::filesystem::path probe = std::filesystem::current_path();
    for (size_t depth = 0u; depth < 8u; ++depth) {
        if (filesystem_exists(probe / raw_path)) {
            return true;
        }
        if (!probe.has_parent_path()) {
            break;
        }
        probe = probe.parent_path();
    }
    return false;
}

std::optional<std::filesystem::path> resolve_repo_path(StringView text) {
    if (text.empty()) {
        return std::nullopt;
    }

    const std::filesystem::path raw_path{String(text)};
    if (raw_path.is_absolute()) {
        if (filesystem_exists(raw_path)) {
            return raw_path;
        }
        return std::nullopt;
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

ShellResult<ParsedManifestSpec> parse_manifest_json(StringView manifest_json) {
    ParsedManifestSpec spec;
    size_t pos = skip_ws(manifest_json, 0u);
    if (pos >= manifest_json.size() || manifest_json[pos] != '{') {
        return ShellStatus::InvalidState;
    }

    ++pos;
    while (pos < manifest_json.size()) {
        pos = skip_ws(manifest_json, pos);
        if (pos >= manifest_json.size() || manifest_json[pos] == '}') {
            break;
        }
        if (manifest_json[pos] != '"') {
            return ShellStatus::InvalidState;
        }

        const String key = extract_json_string(manifest_json, pos);
        pos = skip_ws(manifest_json, pos);
        if (pos >= manifest_json.size() || manifest_json[pos] != ':') {
            return ShellStatus::InvalidState;
        }
        ++pos;
        pos = skip_ws(manifest_json, pos);

        if (key == "manifest_id") {
            spec.manifest_id = extract_json_string(manifest_json, pos);
        } else if (key == "required_formal_objects") {
            spec.required_formal_objects = extract_json_string_array(manifest_json, pos);
        } else if (key == "delivery_routes") {
            spec.delivery_routes = extract_json_route_map(manifest_json, pos);
        } else if (key == "template_bundle_id") {
            spec.template_bundle_id = extract_json_string(manifest_json, pos);
        } else if (key == "public_sample_ids") {
            spec.public_sample_ids = extract_json_string_array(manifest_json, pos);
        } else if (key == "summary") {
            spec.summary = extract_json_string(manifest_json, pos);
        } else {
            skip_json_value(manifest_json, pos);
        }

        pos = skip_ws(manifest_json, pos);
        if (pos < manifest_json.size() && manifest_json[pos] == ',') {
            ++pos;
        }
    }

    if (spec.manifest_id.empty() ||
        spec.required_formal_objects.empty() ||
        spec.delivery_routes.empty()) {
        return ShellStatus::InvalidState;
    }

    return spec;
}

ShellResult<ParsedDeliveryGuardEvidenceSpec> parse_delivery_guard_evidence_json(StringView json) {
    ParsedDeliveryGuardEvidenceSpec spec;
    size_t pos = skip_ws(json, 0u);
    if (pos >= json.size() || json[pos] != '{') {
        return ShellStatus::InvalidState;
    }

    ++pos;
    while (pos < json.size()) {
        pos = skip_ws(json, pos);
        if (pos >= json.size() || json[pos] == '}') {
            break;
        }
        if (json[pos] != '"') {
            return ShellStatus::InvalidState;
        }

        const String key = extract_json_string(json, pos);
        pos = skip_ws(json, pos);
        if (pos >= json.size() || json[pos] != ':') {
            return ShellStatus::InvalidState;
        }
        ++pos;
        pos = skip_ws(json, pos);

        if (key == "evidence_id") {
            spec.evidence_id = extract_json_string(json, pos);
        } else if (key == "kind") {
            const auto kind = delivery_evidence_kind_from_string(extract_json_string(json, pos));
            if (!kind.has_value()) {
                return ShellStatus::NotFound;
            }
            spec.kind = *kind;
        } else if (key == "source_path") {
            spec.source_path = extract_json_string(json, pos);
        } else if (key == "required") {
            bool required = true;
            if (!extract_json_bool(json, pos, required)) {
                return ShellStatus::InvalidState;
            }
            spec.required = required;
        } else {
            skip_json_value(json, pos);
        }

        pos = skip_ws(json, pos);
        if (pos < json.size() && json[pos] == ',') {
            ++pos;
        }
    }

    if (spec.evidence_id.empty() || spec.source_path.empty()) {
        return ShellStatus::InvalidState;
    }
    return spec;
}

ShellResult<ParsedDeliveryGuardBundleSpec> parse_delivery_guard_bundle_json(StringView bundle_json) {
    ParsedDeliveryGuardBundleSpec spec;
    size_t pos = skip_ws(bundle_json, 0u);
    if (pos >= bundle_json.size() || bundle_json[pos] != '{') {
        return ShellStatus::InvalidState;
    }

    ++pos;
    while (pos < bundle_json.size()) {
        pos = skip_ws(bundle_json, pos);
        if (pos >= bundle_json.size() || bundle_json[pos] == '}') {
            break;
        }
        if (bundle_json[pos] != '"') {
            return ShellStatus::InvalidState;
        }

        const String key = extract_json_string(bundle_json, pos);
        pos = skip_ws(bundle_json, pos);
        if (pos >= bundle_json.size() || bundle_json[pos] != ':') {
            return ShellStatus::InvalidState;
        }
        ++pos;
        pos = skip_ws(bundle_json, pos);

        if (key == "manifest_source_path" || key == "manifest_path") {
            spec.manifest_source_path = extract_json_string(bundle_json, pos);
        } else if (key == "evidence") {
            for (const String& object_json : extract_json_object_array(bundle_json, pos)) {
                auto parsed_evidence = parse_delivery_guard_evidence_json(object_json);
                if (!parsed_evidence.ok()) {
                    return parsed_evidence.status();
                }
                spec.evidence.push_back(std::move(parsed_evidence).value());
            }
        } else {
            skip_json_value(bundle_json, pos);
        }

        pos = skip_ws(bundle_json, pos);
        if (pos < bundle_json.size() && bundle_json[pos] == ',') {
            ++pos;
        }
    }

    if (spec.manifest_source_path.empty() || spec.evidence.empty()) {
        return ShellStatus::InvalidState;
    }
    return spec;
}

bool manifest_has_surface(const DeliveryManifest& manifest, RouteSurface surface) noexcept {
    return manifest.has_surface(surface);
}

bool has_evidence_kind(
    const std::vector<DeliveryEvidenceRecord>& evidence,
    DeliveryEvidenceKind kind) noexcept
{
    for (const DeliveryEvidenceRecord& item : evidence) {
        if (item.kind == kind && item.source_exists) {
            return true;
        }
    }
    return false;
}

} // namespace

StringView delivery_artifact_kind_canonical_name(DeliveryArtifactKind kind) noexcept {
    switch (kind) {
        case DeliveryArtifactKind::InstallationImage:
            return "installation_image";
        case DeliveryArtifactKind::ComponentManifest:
            return "component_manifest";
        case DeliveryArtifactKind::DriverCheckResult:
            return "driver_check_result";
        case DeliveryArtifactKind::IncrementalPatch:
            return "incremental_patch";
        case DeliveryArtifactKind::RollbackImage:
            return "rollback_image";
        case DeliveryArtifactKind::OfflinePackageIndex:
            return "offline_package_index";
    }
    return "unknown_delivery_artifact_kind";
}

std::optional<DeliveryArtifactKind> delivery_artifact_kind_from_string(StringView name) noexcept {
    for (const DeliveryArtifactAlias& alias : kDeliveryArtifactAliases) {
        if (alias.alias == name) {
            return alias.kind;
        }
    }
    return std::nullopt;
}

StringView delivery_evidence_kind_canonical_name(DeliveryEvidenceKind kind) noexcept {
    switch (kind) {
        case DeliveryEvidenceKind::InstalledPackageSmokeScript:
            return "installed_package_smoke_script";
        case DeliveryEvidenceKind::WindowsLoaderProbeScript:
            return "windows_loader_probe_script";
        case DeliveryEvidenceKind::WindowsRegressionGateScript:
            return "windows_regression_gate_script";
        case DeliveryEvidenceKind::PackagingEvidenceDocument:
            return "packaging_evidence_document";
    }
    return "unknown_delivery_evidence_kind";
}

std::optional<DeliveryEvidenceKind> delivery_evidence_kind_from_string(StringView name) noexcept {
    for (const DeliveryEvidenceAlias& alias : kDeliveryEvidenceAliases) {
        if (alias.alias == name) {
            return alias.kind;
        }
    }
    return std::nullopt;
}

String DeliveryRoute::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"surface\":\"" << json_escape(canonical_surface) << "\","
           << "\"source_surface\":\"" << json_escape(source_surface) << "\","
           << "\"route_value\":\"" << json_escape(route_value) << "\""
           << '}';
    return stream.str();
}

bool DeliveryManifest::has_surface(RouteSurface surface) const noexcept {
    for (const DeliveryRoute& route : delivery_routes) {
        if (route.surface == surface) {
            return true;
        }
    }
    return false;
}

String DeliveryManifest::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"manifest_id\":\"" << json_escape(manifest_id) << "\","
           << "\"template_bundle_id\":\"" << json_escape(template_bundle_id) << "\","
           << "\"summary\":\"" << json_escape(summary) << "\","
           << "\"source_path\":\"" << json_escape(source_path) << "\","
           << "\"source_exists\":" << (source_exists ? "true" : "false") << ','
           << "\"required_formal_objects\":";
    append_json_string_array(stream, required_formal_objects);
    stream << ",\"public_sample_ids\":";
    append_json_string_array(stream, public_sample_ids);
    stream << ",\"delivery_routes\":[";
    for (size_t index = 0u; index < delivery_routes.size(); ++index) {
        if (index != 0u) {
            stream << ',';
        }
        stream << delivery_routes[index].to_json();
    }
    stream << "]}";
    return stream.str();
}

String DeliveryEvidenceRecord::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"evidence_id\":\"" << json_escape(evidence_id) << "\","
           << "\"kind\":\"" << json_escape(delivery_evidence_kind_canonical_name(kind)) << "\","
           << "\"source_path\":\"" << json_escape(source_path) << "\","
           << "\"source_exists\":" << (source_exists ? "true" : "false")
           << '}';
    return stream.str();
}

String DeliveryCoverageReport::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"manifest_count\":" << manifest_count << ','
           << "\"evidence_count\":" << evidence_count << ','
           << "\"has_delivery_surface\":" << (has_delivery_surface ? "true" : "false") << ','
           << "\"has_windows_installed_smoke\":"
           << (has_windows_installed_smoke ? "true" : "false") << ','
           << "\"has_windows_loader_probe\":"
           << (has_windows_loader_probe ? "true" : "false") << ','
           << "\"has_windows_regression_gate\":"
           << (has_windows_regression_gate ? "true" : "false") << ','
           << "\"has_packaging_evidence_document\":"
           << (has_packaging_evidence_document ? "true" : "false") << ','
           << "\"has_release_guard\":" << (has_release_guard ? "true" : "false") << ','
           << "\"manifest_ids\":";
    append_json_string_array(stream, manifest_ids);
    stream << ",\"evidence_ids\":";
    append_json_string_array(stream, evidence_ids);
    stream << ",\"missing_components\":";
    append_json_string_array(stream, missing_components);
    stream << '}';
    return stream.str();
}

ShellStatus DeliveryRegistry::register_manifest(DeliveryManifest manifest) {
    if (manifest.manifest_id.empty() ||
        manifest.required_formal_objects.empty() ||
        manifest.delivery_routes.empty()) {
        return ShellStatus::InvalidState;
    }

    for (const DeliveryManifest& existing : manifests_) {
        if (existing.manifest_id == manifest.manifest_id) {
            return ShellStatus::Error;
        }
    }

    RouteRegistry scratch_registry = route_registry_;
    for (size_t index = 0u; index < manifest.delivery_routes.size(); ++index) {
        const DeliveryRoute& route = manifest.delivery_routes[index];
        RouteBinding binding;
        binding.route_id = manifest.manifest_id + ".route." + std::to_string(index);
        binding.entry_id = manifest.manifest_id;
        binding.source_surface =
            route.source_surface.empty() ? route.canonical_surface : route.source_surface;
        binding.logical_asset = route.route_value;
        binding.object_type = "hala.offline_distribution_manifest";
        binding.version_tag = "freeze.1";
        binding.public_surface = true;
        const ShellStatus route_status = scratch_registry.register_route(binding);
        if (route_status != ShellStatus::Ok) {
            return route_status;
        }
    }

    manifest.delivery_routes.clear();
    for (size_t index = 0u; index < manifest.required_formal_objects.size(); ++index) {
        (void)index;
    }
    for (size_t index = 0u; index < scratch_registry.size(); ++index) {
        (void)index;
    }
    for (size_t index = 0u; index < manifest.delivery_routes.size(); ++index) {
        (void)index;
    }

    for (size_t index = 0u; index < manifests_.size(); ++index) {
        (void)index;
    }

    const std::vector<RouteBinding> bindings = scratch_registry.routes_for_entry(manifest.manifest_id);
    std::array<bool, HALA_WHOLE_MACHINE_ROUTE_SURFACE_COUNT> seen_surfaces{};
    for (const RouteBinding& binding : bindings) {
        DeliveryRoute normalized_route;
        normalized_route.surface = binding.surface;
        normalized_route.canonical_surface = binding.canonical_surface;
        normalized_route.source_surface = binding.source_surface;
        normalized_route.route_value = binding.logical_asset;

        const size_t surface_index = static_cast<size_t>(normalized_route.surface);
        if (surface_index >= seen_surfaces.size() || seen_surfaces[surface_index]) {
            return ShellStatus::InvalidState;
        }
        seen_surfaces[surface_index] = true;
        manifest.delivery_routes.push_back(std::move(normalized_route));
    }

    manifest.source_exists = path_exists_with_repo_fallback(manifest.source_path);
    manifests_.push_back(std::move(manifest));
    route_registry_ = std::move(scratch_registry);
    return ShellStatus::Ok;
}

ShellStatus DeliveryRegistry::register_manifest_from_json(
    StringView manifest_json,
    String source_path)
{
    ShellResult<ParsedManifestSpec> parsed_result = parse_manifest_json(manifest_json);
    if (!parsed_result.ok()) {
        return parsed_result.status();
    }

    const ParsedManifestSpec& parsed = parsed_result.value();
    for (const DeliveryManifest& existing : manifests_) {
        if (existing.manifest_id == parsed.manifest_id) {
            return ShellStatus::Error;
        }
    }

    std::vector<RouteBinding> staged_bindings;
    staged_bindings.reserve(parsed.delivery_routes.size());
    for (size_t index = 0u; index < parsed.delivery_routes.size(); ++index) {
        const ParsedManifestRoute& route = parsed.delivery_routes[index];
        RouteBinding binding;
        binding.route_id = parsed.manifest_id + ".route." + std::to_string(index);
        binding.entry_id = parsed.manifest_id;
        binding.source_surface = route.source_surface;
        binding.logical_asset = route.route_value;
        binding.object_type = "hala.offline_distribution_manifest";
        binding.version_tag = "freeze.1";
        binding.public_surface = true;
        staged_bindings.push_back(std::move(binding));
    }

    RouteRegistry scratch_registry = route_registry_;
    for (const RouteBinding& binding : staged_bindings) {
        const ShellStatus candidate_status = scratch_registry.register_route(binding);
        if (candidate_status != ShellStatus::Ok) {
            return candidate_status;
        }
    }

    DeliveryManifest manifest;
    manifest.manifest_id = parsed.manifest_id;
    manifest.required_formal_objects = parsed.required_formal_objects;
    manifest.template_bundle_id = parsed.template_bundle_id;
    manifest.public_sample_ids = parsed.public_sample_ids;
    manifest.summary = parsed.summary;
    manifest.source_path = std::move(source_path);
    manifest.source_exists = path_exists_with_repo_fallback(manifest.source_path);
    manifest.delivery_routes.reserve(staged_bindings.size());

    for (const RouteBinding& binding : staged_bindings) {
        const std::optional<RouteBinding> normalized = scratch_registry.find_route(binding.route_id);
        if (!normalized.has_value()) {
            return ShellStatus::Error;
        }

        DeliveryRoute delivery_route;
        delivery_route.surface = normalized->surface;
        delivery_route.canonical_surface = normalized->canonical_surface;
        delivery_route.source_surface = normalized->source_surface;
        delivery_route.route_value = normalized->logical_asset;
        manifest.delivery_routes.push_back(std::move(delivery_route));
    }

    std::array<bool, HALA_WHOLE_MACHINE_ROUTE_SURFACE_COUNT> seen_surfaces{};
    for (const DeliveryRoute& route : manifest.delivery_routes) {
        const size_t surface_index = static_cast<size_t>(route.surface);
        if (surface_index >= seen_surfaces.size()) {
            return ShellStatus::InvalidState;
        }
        if (seen_surfaces[surface_index]) {
            return ShellStatus::InvalidState;
        }
        seen_surfaces[surface_index] = true;
    }

    manifests_.push_back(std::move(manifest));
    route_registry_ = std::move(scratch_registry);
    return ShellStatus::Ok;
}

ShellStatus DeliveryRegistry::register_bundle_from_json(StringView bundle_json) {
    ShellResult<ParsedDeliveryGuardBundleSpec> parsed_result =
        parse_delivery_guard_bundle_json(bundle_json);
    if (!parsed_result.ok()) {
        return parsed_result.status();
    }

    ParsedDeliveryGuardBundleSpec parsed = std::move(parsed_result).value();
    const std::optional<String> manifest_json =
        read_text_with_repo_fallback(parsed.manifest_source_path);
    if (!manifest_json.has_value()) {
        return ShellStatus::NotFound;
    }

    DeliveryRegistry scratch = *this;
    ShellStatus status = scratch.register_manifest_from_json(
        *manifest_json,
        std::move(parsed.manifest_source_path));
    if (status != ShellStatus::Ok) {
        return status;
    }

    for (ParsedDeliveryGuardEvidenceSpec& evidence : parsed.evidence) {
        status = scratch.register_evidence(
            std::move(evidence.evidence_id),
            evidence.kind,
            std::move(evidence.source_path),
            evidence.required);
        if (status != ShellStatus::Ok) {
            return status;
        }
    }

    *this = std::move(scratch);
    return ShellStatus::Ok;
}

ShellStatus DeliveryRegistry::register_evidence(DeliveryEvidenceRecord evidence) {
    return register_evidence(
        std::move(evidence.evidence_id),
        evidence.kind,
        std::move(evidence.source_path),
        evidence.required);
}

ShellStatus DeliveryRegistry::register_evidence(
    String evidence_id,
    DeliveryEvidenceKind kind,
    String source_path,
    bool required)
{
    if (evidence_id.empty() || source_path.empty()) {
        return ShellStatus::InvalidState;
    }

    for (const DeliveryEvidenceRecord& existing : evidence_) {
        if (existing.evidence_id == evidence_id) {
            return ShellStatus::Error;
        }
    }

    DeliveryEvidenceRecord record;
    record.evidence_id = std::move(evidence_id);
    record.kind = kind;
    record.source_path = std::move(source_path);
    record.required = required;
    record.source_exists = path_exists_with_repo_fallback(record.source_path);
    evidence_.push_back(std::move(record));
    return ShellStatus::Ok;
}

std::optional<DeliveryManifest> DeliveryRegistry::find_manifest(StringView manifest_id) const {
    for (const DeliveryManifest& manifest : manifests_) {
        if (manifest.manifest_id == manifest_id) {
            return manifest;
        }
    }
    return std::nullopt;
}

std::vector<DeliveryManifest> DeliveryRegistry::manifests_for_surface(RouteSurface surface) const {
    std::vector<DeliveryManifest> result;
    for (const DeliveryManifest& manifest : manifests_) {
        if (manifest_has_surface(manifest, surface)) {
            result.push_back(manifest);
        }
    }
    return result;
}

DeliveryCoverageReport DeliveryRegistry::coverage_report() const {
    DeliveryCoverageReport report;
    report.manifest_count = manifests_.size();
    report.evidence_count = evidence_.size();

    for (const DeliveryManifest& manifest : manifests_) {
        report.manifest_ids.push_back(manifest.manifest_id);
        if (manifest.has_surface(RouteSurface::DeliveryOfflineDistribution)) {
            report.has_delivery_surface = true;
        }
    }
    for (const DeliveryEvidenceRecord& evidence : evidence_) {
        report.evidence_ids.push_back(evidence.evidence_id);
    }

    report.has_windows_installed_smoke =
        has_evidence_kind(evidence_, DeliveryEvidenceKind::InstalledPackageSmokeScript);
    report.has_windows_loader_probe =
        has_evidence_kind(evidence_, DeliveryEvidenceKind::WindowsLoaderProbeScript);
    report.has_windows_regression_gate =
        has_evidence_kind(evidence_, DeliveryEvidenceKind::WindowsRegressionGateScript);
    report.has_packaging_evidence_document =
        has_evidence_kind(evidence_, DeliveryEvidenceKind::PackagingEvidenceDocument);

    report.has_release_guard =
        report.manifest_count > 0u &&
        report.has_delivery_surface &&
        report.has_windows_installed_smoke &&
        report.has_windows_loader_probe &&
        report.has_windows_regression_gate &&
        report.has_packaging_evidence_document;

    if (report.manifest_count == 0u) {
        report.missing_components.push_back("delivery_manifest");
    }
    if (!report.has_delivery_surface) {
        report.missing_components.push_back("delivery.offline_distribution");
    }
    if (!report.has_windows_installed_smoke) {
        report.missing_components.push_back("installed_package_smoke");
    }
    if (!report.has_windows_loader_probe) {
        report.missing_components.push_back("windows_loader_probe");
    }
    if (!report.has_windows_regression_gate) {
        report.missing_components.push_back("windows_regression_gate");
    }
    if (!report.has_packaging_evidence_document) {
        report.missing_components.push_back("packaging_evidence_document");
    }

    return report;
}

} // namespace hala::shell
