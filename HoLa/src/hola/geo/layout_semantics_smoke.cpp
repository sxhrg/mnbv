#include "hola/geo/layout_semantics.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using namespace hola;
using namespace hola::geo;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_close(f32 actual,
                   f32 expected,
                   f32 tolerance,
                   const std::string& message) {
    if (std::fabs(actual - expected) > tolerance) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void assert_unit_conversion_and_rule_grid_generation() {
    LayoutUnitContext context;
    context.surface_unit = LayoutUnit::Millimeter;
    context.dpi = 96.0f;
    context.zoom = 1.0f;

    require_close(convert_layout_units(96.0f,
                                       LayoutUnit::Pixel,
                                       LayoutUnit::Millimeter,
                                       context),
                  25.4f,
                  0.001f,
                  "96 px should equal 25.4 mm at 96 dpi");

    LayoutRuleGridSpec spec;
    spec.unit = LayoutUnit::Millimeter;
    spec.spacing_x = 25.0f;
    spec.spacing_y = 20.0f;
    spec.major_every_x = 2;
    spec.include_outer_edges = true;

    const auto lines = require_ok(
        build_layout_rule_grid_lines({0.0f, 0.0f, 100.0f, 60.0f}, spec, context),
        "building rule grid lines failed");

    require(lines.size() == 9, "rule grid should emit 5 vertical and 4 horizontal lines");
    require(lines[0].orientation == LayoutGuideOrientation::Vertical,
            "grid generation should start with vertical lines");
    require_close(lines[0].position, 0.0f, 0.001f,
                  "first vertical grid line should be at the left edge");
    require(lines[0].major, "outer edge lines should be marked major");
    require_close(lines[2].position, 50.0f, 0.001f,
                  "major grid interval should place a vertical line at 50 mm");
    require(lines[2].major, "every second vertical grid line should be major");
    require(lines.back().orientation == LayoutGuideOrientation::Horizontal,
            "horizontal lines should follow vertical lines");
    require_close(lines.back().position, 60.0f, 0.001f,
                  "last horizontal grid line should reach the bottom edge");
}

void assert_guides_build_to_lines_and_path() {
    LayoutUnitContext context;
    context.surface_unit = LayoutUnit::Millimeter;

    std::vector<LayoutGuide> guides;

    LayoutGuide vertical;
    vertical.orientation = LayoutGuideOrientation::Vertical;
    vertical.unit = LayoutUnit::Millimeter;
    vertical.position = 15.0f;
    guides.push_back(vertical);

    LayoutGuide horizontal;
    horizontal.orientation = LayoutGuideOrientation::Horizontal;
    horizontal.unit = LayoutUnit::Millimeter;
    horizontal.position = 8.0f;
    guides.push_back(horizontal);

    const auto lines = require_ok(
        build_layout_guide_lines({10.0f, 20.0f, 90.0f, 40.0f}, guides, context),
        "building guide lines failed");
    require(lines.size() == 2, "two guides should emit two guide lines");
    require_close(lines[0].position, 25.0f, 0.001f,
                  "vertical guide should resolve relative to the surface left edge");
    require_close(lines[1].position, 28.0f, 0.001f,
                  "horizontal guide should resolve relative to the surface top edge");

    const auto path = require_ok(
        build_layout_guide_path({10.0f, 20.0f, 90.0f, 40.0f}, guides, context),
        "building guide path failed");
    require(path.command_count() == 4, "two guide segments should emit move+line pairs");
    require(path.point_count() == 4, "guide path should contain one start and end point per line");
}

void assert_snap_prefers_semantic_matches() {
    LayoutUnitContext context;
    context.surface_unit = LayoutUnit::Millimeter;
    context.dpi = 96.0f;
    context.zoom = 2.0f;

    LayoutRuleGridSpec grid;
    grid.unit = LayoutUnit::Millimeter;
    grid.spacing_x = 10.0f;
    grid.spacing_y = 10.0f;
    grid.major_every_x = 5;
    grid.major_every_y = 5;

    LayoutGuide guide_x;
    guide_x.orientation = LayoutGuideOrientation::Vertical;
    guide_x.unit = LayoutUnit::Millimeter;
    guide_x.position = 12.0f;

    const std::vector<LayoutGuide> guides = {guide_x};

    LayoutSnapOptions options;
    options.screen_tolerance = 8.0f;

    const auto snapped = require_ok(
        snap_layout_point({12.8f, 30.8f},
                          {0.0f, 0.0f, 100.0f, 60.0f},
                          std::vector<LayoutRuleGridSpec>{grid},
                          guides,
                          options,
                          context),
        "snapping workspace point failed");

    require(snapped.snapped(), "point should snap to available layout semantics");
    require(snapped.snapped_x && snapped.snapped_y, "point should snap on both axes");
    require_close(snapped.snapped_point.x, 12.0f, 0.001f,
                  "guide should win over a farther rule grid on the x axis");
    require(snapped.x_match.source == LayoutSnapSource::Guide,
            "x-axis snap source should report the guide");
    require_close(snapped.snapped_point.y, 30.0f, 0.001f,
                  "surface center should beat an equally distant grid line on the y axis");
    require(snapped.y_match.source == LayoutSnapSource::SurfaceCenter,
            "y-axis snap source should report the surface center");
}

} // namespace

int main() {
    assert_unit_conversion_and_rule_grid_generation();
    assert_guides_build_to_lines_and_path();
    assert_snap_prefers_semantic_matches();
    std::cout << "layout_semantics_smoke_ok" << std::endl;
    return 0;
}
