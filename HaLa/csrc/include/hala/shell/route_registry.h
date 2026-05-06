/**
 * hala/shell/route_registry.h - Whole-machine route registry
 *
 * Normalizes the formal route surfaces required by the HaLa desktop shell
 * and records workspace-entry handoff routes in one native registry.
 */
#pragma once

#include "types.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace hala::shell {

enum class RouteSurface : uint8_t {
    DesktopWorkspace = 0,
    TaskScheduler = 1,
    ProjectSpace = 2,
    DataDirectoryDatabase = 3,
    VisualizationReportSystem = 4,
    DiagnosticCenter = 5,
    HelpTemplateSystem = 6,
    DeliveryOfflineDistribution = 7,
};

constexpr size_t HALA_WHOLE_MACHINE_ROUTE_SURFACE_COUNT = 8u;
constexpr size_t HALA_MINIMUM_ROUTE_SURFACE_COUNT = 3u;

StringView route_surface_canonical_name(RouteSurface surface) noexcept;
StringView route_surface_plan_name(RouteSurface surface) noexcept;
std::optional<RouteSurface> route_surface_from_string(StringView name) noexcept;
bool route_surface_is_minimum_integration_surface(RouteSurface surface) noexcept;

struct RouteBinding {
    String route_id;
    String entry_id;
    RouteSurface surface = RouteSurface::DesktopWorkspace;
    String canonical_surface;
    String source_surface;
    String logical_asset;
    String object_type;
    String version_tag;
    bool   public_surface = true;

    [[nodiscard]] String to_json() const;
};

struct RouteCoverageReport {
    String entry_id;
    size_t route_count = 0u;
    size_t canonical_surface_count = 0u;
    bool has_minimum_integration_set = false;
    bool has_whole_machine_set = false;
    std::vector<String> route_ids;
    std::vector<String> present_surfaces;
    std::vector<String> missing_surfaces;
    std::vector<String> alias_surfaces;

    [[nodiscard]] String to_json() const;
};

class RouteRegistry {
public:
    RouteRegistry() = default;
    ~RouteRegistry() = default;

    RouteRegistry(const RouteRegistry&) = default;
    RouteRegistry& operator=(const RouteRegistry&) = default;
    RouteRegistry(RouteRegistry&&) noexcept = default;
    RouteRegistry& operator=(RouteRegistry&&) noexcept = default;

    [[nodiscard]] ShellStatus register_route(RouteBinding binding);
    [[nodiscard]] ShellStatus register_route(
        String route_id,
        String entry_id,
        String surface_name,
        String logical_asset,
        String object_type,
        String version_tag,
        bool public_surface = true);

    [[nodiscard]] size_t size() const noexcept { return routes_.size(); }
    void clear() noexcept { routes_.clear(); }

    [[nodiscard]] std::optional<RouteBinding> find_route(StringView route_id) const;
    [[nodiscard]] std::vector<RouteBinding> routes_for_entry(StringView entry_id) const;
    [[nodiscard]] std::vector<RouteBinding> routes_for_surface(RouteSurface surface) const;
    [[nodiscard]] RouteCoverageReport coverage_for_entry(StringView entry_id) const;

private:
    std::vector<RouteBinding> routes_;
};

} // namespace hala::shell
