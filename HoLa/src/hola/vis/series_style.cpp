// hola/vis/series_style.cpp - 序列样式档案实现
#include "hola/vis/series_style.h"

namespace hola::vis {

// ---- 默认颜色循环（参考 matplotlib/D3 经典配色） ----
static const std::vector<VisColor> default_color_cycle = {
    VisColor::from_hex(0x1F77B4),  // 蓝
    VisColor::from_hex(0xFF7F0E),  // 橙
    VisColor::from_hex(0x2CA02C),  // 绿
    VisColor::from_hex(0xD62728),  // 红
    VisColor::from_hex(0x9467BD),  // 紫
    VisColor::from_hex(0x8C564B),  // 棕
    VisColor::from_hex(0xE377C2),  // 粉
    VisColor::from_hex(0x7F7F7F),  // 灰
    VisColor::from_hex(0xBCBD22),  // 黄绿
    VisColor::from_hex(0x17BECF),  // 青
};

static const std::vector<MarkerShape> default_marker_cycle = {
    MarkerShape::Circle,
    MarkerShape::Square,
    MarkerShape::Diamond,
    MarkerShape::Triangle,
    MarkerShape::TriangleDown,
    MarkerShape::Cross,
    MarkerShape::Plus,
    MarkerShape::Star,
    MarkerShape::Pentagon,
    MarkerShape::Hexagon,
};

static const std::vector<LineStyle> default_line_cycle = {
    LineStyle::Solid,
    LineStyle::Dash,
    LineStyle::Dot,
    LineStyle::DashDot,
    LineStyle::DashDotDot,
};

StyleCycler::StyleCycler()
    : color_cycle_(default_color_cycle)
    , marker_cycle_(default_marker_cycle)
    , line_cycle_(default_line_cycle)
{}

SeriesStyle StyleCycler::next_line_style(std::string_view name) {
    VisColor c = current_color();
    color_index_++;
    return SeriesStyle::line_default(name, c);
}

SeriesStyle StyleCycler::next_scatter_style(std::string_view name) {
    VisColor c = current_color();
    MarkerShape m = marker_cycle_[marker_index_ % marker_cycle_.size()];
    color_index_++;
    marker_index_++;

    SeriesStyle s = SeriesStyle::scatter_default(name, c);
    s.marker.shape = m;
    return s;
}

SeriesStyle StyleCycler::next_bar_style(std::string_view name) {
    VisColor c = current_color();
    color_index_++;
    return SeriesStyle::bar_default(name, c);
}

void StyleCycler::reset() {
    color_index_  = 0;
    marker_index_ = 0;
    line_index_   = 0;
}

void StyleCycler::set_color_cycle(std::vector<VisColor> cycle) {
    if (!cycle.empty()) {
        color_cycle_ = std::move(cycle);
        color_index_ = 0;
    }
}

VisColor StyleCycler::current_color() const {
    if (color_cycle_.empty()) return colors::blue;
    return color_cycle_[color_index_ % color_cycle_.size()];
}

} // namespace hola::vis
