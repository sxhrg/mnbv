/**
 * offline_distribution_registry.cpp - Offline delivery registry implementation
 */

#include "hala/shell/offline_distribution_registry.h"

#include <array>
#include <filesystem>
#include <sstream>
#include <utility>

namespace hala::shell {

namespace {

constexpr std::array<DeliveryArtifactKind, HALA_DELIVERY_ARTIFACT_KIND_COUNT>
    kRequiredArtifactKinds{{
        DeliveryArtifactKind::InstallationImage,
        DeliveryArtifactKind::ComponentManifest,
        DeliveryArtifactKind::DriverCheckResult,
        DeliveryArtifactKind::IncrementalPatch,
        DeliveryArtifactKind::RollbackImage,
        DeliveryArtifactKind::OfflinePackageIndex,
    }};

constexpr std::array<RouteSurface, 4u> kRequiredDeliverySurfaces{{
    RouteSurface::DeliveryOfflineDistribution,
    RouteSurface::VisualizationReportSystem,
    RouteSurface::DiagnosticCenter,
    RouteSurface::HelpTemplateSystem,
}};

struct ParsedBundleSpec {
    OfflineDistributionPackage package;
    std::vector<DeliveryArtifactRecord> artifacts;
};

bool filesystem_exists(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::exists(path, ec) && !ec;
}

bool path_exists_with_repo_fallback(StringView text) {
    if (text.empty()) {
        return false;
    }

    const std::filesystem::path raw_path{String(text)};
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

void append_json_string_array(std::ostringstream& stream, const std::vector<String>& values) {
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

uint64_t extract_json_uint64(StringView text, size_t& pos) {
    pos = skip_ws(text, pos);
    uint64_t value = 0u;
    bool saw_digit = false;
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
        saw_digit = true;
        value = (value * 10u) + static_cast<uint64_t>(text[pos] - '0');
        ++pos;
    }
    return saw_digit ? value : 0u;
}

bool extract_json_bool(StringView text, size_t& pos) {
    pos = skip_ws(text, pos);
    if (text.substr(pos, 4u) == "true") {
        pos += 4u;
        return true;
    }
    if (text.substr(pos, 5u) == "false") {
        pos += 5u;
        return false;
    }
    return false;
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
        if (c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' || c == '\n' || c == '\r') {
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
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != ']') {
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == '"') {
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

ShellResult<std::vector<DeliveryArtifactRecord>> extract_json_artifact_records(
    StringView text,
    size_t& pos)
{
    std::vector<DeliveryArtifactRecord> artifacts;
    pos = skip_ws(text, pos);
    if (pos >= text.size() || text[pos] != '[') {
        return ShellStatus::InvalidState;
    }

    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != ']') {
        if (text[pos] != '{') {
            return ShellStatus::InvalidState;
        }

        ++pos;
        pos = skip_ws(text, pos);
        DeliveryArtifactRecord record;
        String kind_name;

        while (pos < text.size() && text[pos] != '}') {
            if (text[pos] != '"') {
                return ShellStatus::InvalidState;
            }

            const String key = extract_json_string(text, pos);
            pos = skip_ws(text, pos);
            if (pos >= text.size() || text[pos] != ':') {
                return ShellStatus::InvalidState;
            }

            ++pos;
            pos = skip_ws(text, pos);
            if (key == "artifact_id") {
                record.artifact_id = extract_json_string(text, pos);
            } else if (key == "kind") {
                kind_name = extract_json_string(text, pos);
            } else if (key == "logical_asset") {
                record.logical_asset = extract_json_string(text, pos);
            } else if (key == "source_path") {
                record.source_path = extract_json_string(text, pos);
            } else if (key == "version_tag") {
                record.version_tag = extract_json_string(text, pos);
            } else if (key == "checksum") {
                record.checksum = extract_json_string(text, pos);
            } else if (key == "size_bytes") {
                record.size_bytes = extract_json_uint64(text, pos);
            } else if (key == "required") {
                record.required = extract_json_bool(text, pos);
            } else {
                skip_json_value(text, pos);
            }

            pos = skip_ws(text, pos);
            if (pos < text.size() && text[pos] == ',') {
                ++pos;
                pos = skip_ws(text, pos);
            }
        }

        if (pos >= text.size() || text[pos] != '}') {
            return ShellStatus::InvalidState;
        }
        ++pos;

        if (record.artifact_id.empty() ||
            kind_name.empty() ||
            record.logical_asset.empty() ||
            record.source_path.empty() ||
            record.version_tag.empty()) {
            return ShellStatus::InvalidState;
        }

        const std::optional<DeliveryArtifactKind> kind = delivery_artifact_kind_from_string(kind_name);
        if (!kind.has_value()) {
            return ShellStatus::NotFound;
        }
        record.kind = *kind;
        artifacts.push_back(std::move(record));

        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') {
            ++pos;
            pos = skip_ws(text, pos);
        }
    }

    if (pos >= text.size() || text[pos] != ']') {
        return ShellStatus::InvalidState;
    }
    ++pos;
    return artifacts;
}

ShellResult<ParsedBundleSpec> parse_bundle_json(StringView bundle_json) {
    ParsedBundleSpec parsed;
    size_t pos = skip_ws(bundle_json, 0u);
    if (pos >= bundle_json.size() || bundle_json[pos] != '{') {
        return ShellStatus::InvalidState;
    }

    ++pos;
    pos = skip_ws(bundle_json, pos);
    while (pos < bundle_json.size() && bundle_json[pos] != '}') {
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
        if (key == "package_id") {
            parsed.package.package_id = extract_json_string(bundle_json, pos);
        } else if (key == "entry_id") {
            parsed.package.entry_id = extract_json_string(bundle_json, pos);
        } else if (key == "channel") {
            parsed.package.channel = extract_json_string(bundle_json, pos);
        } else if (key == "version_line") {
            parsed.package.version_line = extract_json_string(bundle_json, pos);
        } else if (key == "help_bundle_id") {
            parsed.package.help_bundle_id = extract_json_string(bundle_json, pos);
        } else if (key == "public_sample_ids") {
            parsed.package.public_sample_ids = extract_json_string_array(bundle_json, pos);
        } else if (key == "artifact_ids") {
            parsed.package.artifact_ids = extract_json_string_array(bundle_json, pos);
        } else if (key == "artifacts") {
            ShellResult<std::vector<DeliveryArtifactRecord>> parsed_artifacts =
                extract_json_artifact_records(bundle_json, pos);
            if (!parsed_artifacts.ok()) {
                return parsed_artifacts.status();
            }
            parsed.artifacts = std::move(parsed_artifacts).value();
        } else {
            skip_json_value(bundle_json, pos);
        }

        pos = skip_ws(bundle_json, pos);
        if (pos < bundle_json.size() && bundle_json[pos] == ',') {
            ++pos;
            pos = skip_ws(bundle_json, pos);
        }
    }

    if (parsed.package.package_id.empty() ||
        parsed.package.entry_id.empty() ||
        parsed.package.channel.empty() ||
        parsed.artifacts.empty()) {
        return ShellStatus::InvalidState;
    }

    if (parsed.package.artifact_ids.empty()) {
        parsed.package.artifact_ids.reserve(parsed.artifacts.size());
        for (const DeliveryArtifactRecord& artifact : parsed.artifacts) {
            parsed.package.artifact_ids.push_back(artifact.artifact_id);
        }
    }

    return parsed;
}

bool contains_string(const std::vector<String>& values, StringView needle) {
    for (const String& value : values) {
        if (value == needle) {
            return true;
        }
    }
    return false;
}

bool contains_required_kind(
    const std::vector<DeliveryArtifactRecord>& artifacts,
    DeliveryArtifactKind kind) noexcept
{
    for (const DeliveryArtifactRecord& artifact : artifacts) {
        if (artifact.kind == kind && artifact.required) {
            return true;
        }
    }
    return false;
}

bool coverage_has_surface(const RouteCoverageReport& coverage, RouteSurface surface) {
    return contains_string(coverage.present_surfaces, route_surface_canonical_name(surface));
}

} // namespace

String DeliveryArtifactRecord::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"artifact_id\":\"" << json_escape(artifact_id) << "\","
           << "\"kind\":\"" << json_escape(delivery_artifact_kind_canonical_name(kind)) << "\","
           << "\"logical_asset\":\"" << json_escape(logical_asset) << "\","
           << "\"source_path\":\"" << json_escape(source_path) << "\","
           << "\"version_tag\":\"" << json_escape(version_tag) << "\","
           << "\"checksum\":\"" << json_escape(checksum) << "\","
           << "\"size_bytes\":" << size_bytes << ','
           << "\"required\":" << (required ? "true" : "false") << ','
           << "\"source_exists\":" << (source_exists ? "true" : "false")
           << '}';
    return stream.str();
}

String OfflineDistributionPackage::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"package_id\":\"" << json_escape(package_id) << "\","
           << "\"entry_id\":\"" << json_escape(entry_id) << "\","
           << "\"channel\":\"" << json_escape(channel) << "\","
           << "\"version_line\":\"" << json_escape(version_line) << "\","
           << "\"help_bundle_id\":\"" << json_escape(help_bundle_id) << "\","
           << "\"source_path\":\"" << json_escape(source_path) << "\","
           << "\"source_exists\":" << (source_exists ? "true" : "false") << ','
           << "\"artifact_ids\":";
    append_json_string_array(stream, artifact_ids);
    stream << ",\"public_sample_ids\":";
    append_json_string_array(stream, public_sample_ids);
    stream << '}';
    return stream.str();
}

String DeliveryReadinessReport::to_json() const {
    std::ostringstream stream;
    stream << '{'
           << "\"package_id\":\"" << json_escape(package_id) << "\","
           << "\"entry_id\":\"" << json_escape(entry_id) << "\","
           << "\"artifact_count\":" << artifact_count << ','
           << "\"required_artifact_kind_count\":" << required_artifact_kind_count << ','
           << "\"materialized_artifact_count\":" << materialized_artifact_count << ','
           << "\"has_required_artifacts\":" << (has_required_artifacts ? "true" : "false") << ','
           << "\"has_existing_artifact_sources\":"
           << (has_existing_artifact_sources ? "true" : "false") << ','
           << "\"has_release_bus\":" << (has_release_bus ? "true" : "false") << ','
           << "\"has_supporting_surface_set\":"
           << (has_supporting_surface_set ? "true" : "false") << ','
           << "\"has_help_bundle\":" << (has_help_bundle ? "true" : "false") << ','
           << "\"ready_for_enterprise_delivery\":"
           << (ready_for_enterprise_delivery ? "true" : "false") << ','
           << "\"present_artifact_kinds\":";
    append_json_string_array(stream, present_artifact_kinds);
    stream << ",\"missing_artifact_kinds\":";
    append_json_string_array(stream, missing_artifact_kinds);
    stream << ",\"missing_artifact_ids\":";
    append_json_string_array(stream, missing_artifact_ids);
    stream << ",\"missing_source_artifact_ids\":";
    append_json_string_array(stream, missing_source_artifact_ids);
    stream << ",\"present_surfaces\":";
    append_json_string_array(stream, present_surfaces);
    stream << ",\"missing_surfaces\":";
    append_json_string_array(stream, missing_surfaces);
    stream << '}';
    return stream.str();
}

ShellStatus OfflineDistributionRegistry::register_artifact(DeliveryArtifactRecord record) {
    if (record.artifact_id.empty() || record.logical_asset.empty() ||
        record.source_path.empty() || record.version_tag.empty()) {
        return ShellStatus::InvalidState;
    }

    for (const DeliveryArtifactRecord& existing : artifacts_) {
        if (existing.artifact_id == record.artifact_id) {
            return ShellStatus::Error;
        }
    }

    record.source_exists = path_exists_with_repo_fallback(record.source_path);
    artifacts_.push_back(std::move(record));
    return ShellStatus::Ok;
}

ShellStatus OfflineDistributionRegistry::register_package(OfflineDistributionPackage package) {
    if (package.package_id.empty() || package.entry_id.empty() || package.channel.empty()) {
        return ShellStatus::InvalidState;
    }

    for (const OfflineDistributionPackage& existing : packages_) {
        if (existing.package_id == package.package_id) {
            return ShellStatus::Error;
        }
    }

    for (size_t outer = 0u; outer < package.artifact_ids.size(); ++outer) {
        if (package.artifact_ids[outer].empty()) {
            return ShellStatus::InvalidState;
        }
        for (size_t inner = outer + 1u; inner < package.artifact_ids.size(); ++inner) {
            if (package.artifact_ids[outer] == package.artifact_ids[inner]) {
                return ShellStatus::InvalidState;
            }
        }
    }

    package.source_exists = path_exists_with_repo_fallback(package.source_path);
    packages_.push_back(std::move(package));
    return ShellStatus::Ok;
}

ShellStatus OfflineDistributionRegistry::register_bundle_from_json(
    StringView bundle_json,
    String source_path)
{
    ShellResult<ParsedBundleSpec> parsed_result = parse_bundle_json(bundle_json);
    if (!parsed_result.ok()) {
        return parsed_result.status();
    }

    ParsedBundleSpec parsed = std::move(parsed_result).value();
    if (!source_path.empty()) {
        parsed.package.source_path = std::move(source_path);
    }

    OfflineDistributionRegistry candidate = *this;
    for (DeliveryArtifactRecord& artifact : parsed.artifacts) {
        const ShellStatus status = candidate.register_artifact(std::move(artifact));
        if (status != ShellStatus::Ok) {
            return status;
        }
    }

    const ShellStatus package_status = candidate.register_package(std::move(parsed.package));
    if (package_status != ShellStatus::Ok) {
        return package_status;
    }

    *this = std::move(candidate);
    return ShellStatus::Ok;
}

void OfflineDistributionRegistry::clear() noexcept {
    artifacts_.clear();
    packages_.clear();
}

std::optional<DeliveryArtifactRecord> OfflineDistributionRegistry::find_artifact(
    StringView artifact_id) const
{
    for (const DeliveryArtifactRecord& artifact : artifacts_) {
        if (artifact.artifact_id == artifact_id) {
            return artifact;
        }
    }
    return std::nullopt;
}

std::optional<OfflineDistributionPackage> OfflineDistributionRegistry::find_package(
    StringView package_id) const
{
    for (const OfflineDistributionPackage& package : packages_) {
        if (package.package_id == package_id) {
            return package;
        }
    }
    return std::nullopt;
}

std::vector<DeliveryArtifactRecord> OfflineDistributionRegistry::artifacts_for_package(
    StringView package_id) const
{
    std::vector<DeliveryArtifactRecord> result;
    const std::optional<OfflineDistributionPackage> package = find_package(package_id);
    if (!package.has_value()) {
        return result;
    }

    for (const String& artifact_id : package->artifact_ids) {
        const std::optional<DeliveryArtifactRecord> artifact = find_artifact(artifact_id);
        if (artifact.has_value()) {
            result.push_back(*artifact);
        }
    }
    return result;
}

DeliveryReadinessReport OfflineDistributionRegistry::readiness_for_package(
    StringView package_id,
    const RouteRegistry* route_registry) const
{
    DeliveryReadinessReport report;
    report.package_id = String(package_id);
    report.required_artifact_kind_count = HALA_DELIVERY_ARTIFACT_KIND_COUNT;

    const std::optional<OfflineDistributionPackage> package = find_package(package_id);
    if (!package.has_value()) {
        for (const DeliveryArtifactKind kind : kRequiredArtifactKinds) {
            report.missing_artifact_kinds.push_back(
                String(delivery_artifact_kind_canonical_name(kind)));
        }
        for (const RouteSurface surface : kRequiredDeliverySurfaces) {
            report.missing_surfaces.push_back(String(route_surface_canonical_name(surface)));
        }
        return report;
    }

    report.entry_id = package->entry_id;
    report.has_help_bundle = !package->help_bundle_id.empty();

    const std::vector<DeliveryArtifactRecord> package_artifacts = artifacts_for_package(package_id);
    report.artifact_count = package_artifacts.size();

    for (const String& artifact_id : package->artifact_ids) {
        if (!find_artifact(artifact_id).has_value()) {
            report.missing_artifact_ids.push_back(artifact_id);
        }
    }

    for (const DeliveryArtifactRecord& artifact : package_artifacts) {
        if (artifact.source_exists) {
            report.materialized_artifact_count += 1u;
        } else {
            report.missing_source_artifact_ids.push_back(artifact.artifact_id);
        }
    }
    report.has_existing_artifact_sources =
        report.missing_artifact_ids.empty() && report.missing_source_artifact_ids.empty();

    for (const DeliveryArtifactKind kind : kRequiredArtifactKinds) {
        const String kind_name(delivery_artifact_kind_canonical_name(kind));
        if (contains_required_kind(package_artifacts, kind)) {
            report.present_artifact_kinds.push_back(kind_name);
        } else {
            report.missing_artifact_kinds.push_back(kind_name);
        }
    }
    report.has_required_artifacts =
        report.missing_artifact_kinds.empty() && report.missing_artifact_ids.empty();

    if (route_registry != nullptr) {
        const RouteCoverageReport coverage = route_registry->coverage_for_entry(package->entry_id);
        for (const RouteSurface surface : kRequiredDeliverySurfaces) {
            const String surface_name(route_surface_canonical_name(surface));
            if (coverage_has_surface(coverage, surface)) {
                report.present_surfaces.push_back(surface_name);
            } else {
                report.missing_surfaces.push_back(surface_name);
            }
        }
    } else {
        for (const RouteSurface surface : kRequiredDeliverySurfaces) {
            report.missing_surfaces.push_back(String(route_surface_canonical_name(surface)));
        }
    }

    report.has_release_bus = contains_string(
        report.present_surfaces,
        route_surface_canonical_name(RouteSurface::DeliveryOfflineDistribution));
    report.has_supporting_surface_set =
        contains_string(
            report.present_surfaces,
            route_surface_canonical_name(RouteSurface::VisualizationReportSystem)) &&
        contains_string(
            report.present_surfaces,
            route_surface_canonical_name(RouteSurface::DiagnosticCenter)) &&
        contains_string(
            report.present_surfaces,
            route_surface_canonical_name(RouteSurface::HelpTemplateSystem));

    report.ready_for_enterprise_delivery =
        report.has_required_artifacts &&
        report.has_existing_artifact_sources &&
        report.has_release_bus &&
        report.has_supporting_surface_set &&
        report.has_help_bundle;
    return report;
}

} // namespace hala::shell
