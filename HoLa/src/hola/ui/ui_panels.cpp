#include "hola/ui/ui_panels.h"

#include <cstdio>
#include <cmath>
#include <algorithm>
#include <sstream>
#include <cassert>

namespace hola::ui_legacy {

// ===========================================================================
// Rect
// ===========================================================================

Rect::Rect(f32 x_, f32 y_, f32 w_, f32 h_)
    : x(x_), y(y_), w(w_), h(h_) {}

f32 Rect::right() const { return x + w; }
f32 Rect::bottom() const { return y + h; }

bool Rect::contains(f32 px, f32 py) const {
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

bool Rect::intersects(const Rect& o) const {
    return !(o.x > right() || o.right() < x || o.y > bottom() || o.bottom() < y);
}

// ===========================================================================
// Color4
// ===========================================================================

Color4::Color4(f32 r_, f32 g_, f32 b_, f32 a_)
    : r(r_), g(g_), b(b_), a(a_) {}

Color4 Color4::White()       { return {1.0f, 1.0f, 1.0f, 1.0f}; }
Color4 Color4::Black()       { return {0.0f, 0.0f, 0.0f, 1.0f}; }
Color4 Color4::Red()         { return {1.0f, 0.0f, 0.0f, 1.0f}; }
Color4 Color4::Green()       { return {0.0f, 1.0f, 0.0f, 1.0f}; }
Color4 Color4::Blue()        { return {0.0f, 0.0f, 1.0f, 1.0f}; }
Color4 Color4::Yellow()      { return {1.0f, 1.0f, 0.0f, 1.0f}; }
Color4 Color4::Transparent() { return {0.0f, 0.0f, 0.0f, 0.0f}; }

// ===========================================================================
// PanelId
// ===========================================================================

bool PanelId::operator==(const PanelId& o) const { return id == o.id; }
bool PanelId::operator!=(const PanelId& o) const { return id != o.id; }
bool PanelId::operator<(const PanelId& o) const  { return id < o.id; }

// ===========================================================================
// Panel
// ===========================================================================

Panel::Panel(const PanelId& panel_id)
    : id(panel_id), title(panel_id.display_name) {}

void Panel::draw() {}
void Panel::on_resize(f32 /*w*/, f32 /*h*/) {}
void Panel::on_mouse(f32 /*x*/, f32 /*y*/, i32 /*button*/) {}
void Panel::on_key(i32 /*key*/) {}

// ===========================================================================
// DockNode
// ===========================================================================

bool DockNode::is_leaf() const {
    return split_type == DockSplit::None;
}

bool DockNode::is_split() const {
    return split_type != DockSplit::None;
}

// ===========================================================================
// DockLayout
// ===========================================================================

DockLayout::DockLayout() {
    root_ = std::make_unique<DockNode>();
    init_presets();
}

void DockLayout::dock_panel(Panel* panel, DockPosition position, Panel* relative_to) {
    if (!panel) return;

    // Remove from floating list if present
    auto it = std::find(floating_panels_.begin(), floating_panels_.end(), panel);
    if (it != floating_panels_.end()) {
        floating_panels_.erase(it);
    }
    panel->is_floating = false;

    if (position == DockPosition::Tab && relative_to) {
        DockNode* target = find_node_with_panel(root_.get(), relative_to);
        if (target && target->is_leaf()) {
            target->tabs.push_back(panel);
            return;
        }
    }

    if (position == DockPosition::Float) {
        float_panel(panel, panel->rect.x, panel->rect.y, panel->rect.w, panel->rect.h);
        return;
    }

    DockNode* target_node = nullptr;
    if (relative_to) {
        target_node = find_node_with_panel(root_.get(), relative_to);
    }
    if (!target_node) {
        target_node = root_.get();
    }

    // If the target is an empty leaf, just add the panel
    if (target_node->is_leaf() && target_node->tabs.empty()) {
        target_node->tabs.push_back(panel);
        return;
    }

    // Split the target node
    auto old_content = std::make_unique<DockNode>();
    old_content->tabs = std::move(target_node->tabs);
    old_content->active_tab_index = target_node->active_tab_index;
    target_node->tabs.clear();
    target_node->active_tab_index = 0;

    auto new_leaf = std::make_unique<DockNode>();
    new_leaf->tabs.push_back(panel);

    switch (position) {
        case DockPosition::Left:
            target_node->split_type = DockSplit::Horizontal;
            target_node->split_ratio = 0.3f;
            target_node->children[0] = std::move(new_leaf);
            target_node->children[1] = std::move(old_content);
            break;
        case DockPosition::Right:
            target_node->split_type = DockSplit::Horizontal;
            target_node->split_ratio = 0.7f;
            target_node->children[0] = std::move(old_content);
            target_node->children[1] = std::move(new_leaf);
            break;
        case DockPosition::Top:
            target_node->split_type = DockSplit::Vertical;
            target_node->split_ratio = 0.3f;
            target_node->children[0] = std::move(new_leaf);
            target_node->children[1] = std::move(old_content);
            break;
        case DockPosition::Bottom:
            target_node->split_type = DockSplit::Vertical;
            target_node->split_ratio = 0.7f;
            target_node->children[0] = std::move(old_content);
            target_node->children[1] = std::move(new_leaf);
            break;
        default:
            target_node->split_type = DockSplit::Horizontal;
            target_node->split_ratio = 0.5f;
            target_node->children[0] = std::move(old_content);
            target_node->children[1] = std::move(new_leaf);
            break;
    }
}

void DockLayout::undock_panel(Panel* panel) {
    if (!panel) return;

    DockNode* node = find_node_with_panel(root_.get(), panel);
    if (!node) return;

    auto it = std::find(node->tabs.begin(), node->tabs.end(), panel);
    if (it != node->tabs.end()) {
        node->tabs.erase(it);
        if (node->active_tab_index >= static_cast<i32>(node->tabs.size())) {
            node->active_tab_index = std::max(0, static_cast<i32>(node->tabs.size()) - 1);
        }
    }
}

void DockLayout::float_panel(Panel* panel, f32 x, f32 y, f32 w, f32 h) {
    if (!panel) return;

    undock_panel(panel);
    panel->is_floating = true;
    panel->rect = Rect(x, y, w, h);

    auto it = std::find(floating_panels_.begin(), floating_panels_.end(), panel);
    if (it == floating_panels_.end()) {
        floating_panels_.push_back(panel);
    }
}

void DockLayout::update_layout(f32 viewport_w, f32 viewport_h) {
    Rect viewport(0.0f, 0.0f, viewport_w, viewport_h);
    root_->rect = viewport;
    update_node_layout(root_.get(), viewport);
}

void DockLayout::update_node_layout(DockNode* node, const Rect& area) {
    if (!node) return;
    node->rect = area;

    if (node->is_leaf()) {
        for (auto* panel : node->tabs) {
            if (panel) panel->rect = area;
        }
        return;
    }

    Rect r0, r1;
    if (node->split_type == DockSplit::Horizontal) {
        f32 split_x = area.x + area.w * node->split_ratio;
        r0 = Rect(area.x, area.y, split_x - area.x, area.h);
        r1 = Rect(split_x, area.y, area.right() - split_x, area.h);
    } else {
        f32 split_y = area.y + area.h * node->split_ratio;
        r0 = Rect(area.x, area.y, area.w, split_y - area.y);
        r1 = Rect(area.x, split_y, area.w, area.bottom() - split_y);
    }

    update_node_layout(node->children[0].get(), r0);
    update_node_layout(node->children[1].get(), r1);
}

Panel* DockLayout::find_panel(const std::string& id) const {
    std::map<std::string, Panel*> all;
    collect_all_panels(root_.get(), all);
    auto it = all.find(id);
    if (it != all.end()) return it->second;
    for (auto* p : floating_panels_) {
        if (p && p->id.id == id) return p;
    }
    return nullptr;
}

DockNode* DockLayout::find_node_with_panel(DockNode* node, Panel* panel) const {
    if (!node || !panel) return nullptr;
    if (node->is_leaf()) {
        for (auto* p : node->tabs) {
            if (p == panel) return node;
        }
        return nullptr;
    }
    DockNode* found = find_node_with_panel(node->children[0].get(), panel);
    if (found) return found;
    return find_node_with_panel(node->children[1].get(), panel);
}

void DockLayout::collect_all_panels(const DockNode* node, std::map<std::string, Panel*>& out) const {
    if (!node) return;
    if (node->is_leaf()) {
        for (auto* p : node->tabs) {
            if (p) out[p->id.id] = p;
        }
        return;
    }
    collect_all_panels(node->children[0].get(), out);
    collect_all_panels(node->children[1].get(), out);
}

// ---------------------------------------------------------------------------
// Layout serialization
// Format:
//   SPLIT H|V ratio
//   child0
//   child1
//   TAB panel_id1 panel_id2 ...
//   EMPTY
// ---------------------------------------------------------------------------

void DockLayout::serialize_node(const DockNode* node, std::string& out) const {
    if (!node) {
        out += "EMPTY\n";
        return;
    }
    if (node->is_leaf()) {
        out += "TAB";
        for (auto* p : node->tabs) {
            if (p) out += " " + p->id.id;
        }
        out += "\n";
        return;
    }
    const char* split_ch = (node->split_type == DockSplit::Horizontal) ? "H" : "V";
    out += "SPLIT ";
    out += split_ch;
    out += " ";
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.4f", static_cast<double>(node->split_ratio));
        out += buf;
    }
    out += "\n";
    serialize_node(node->children[0].get(), out);
    serialize_node(node->children[1].get(), out);
}

std::string DockLayout::save_layout() const {
    std::string result;
    serialize_node(root_.get(), result);
    for (auto* p : floating_panels_) {
        if (!p) continue;
        char buf[128];
        std::snprintf(
            buf,
            sizeof(buf),
            "FLOAT %s %.1f %.1f %.1f %.1f\n",
            p->id.id.c_str(),
            static_cast<double>(p->rect.x),
            static_cast<double>(p->rect.y),
            static_cast<double>(p->rect.w),
            static_cast<double>(p->rect.h));
        result += buf;
    }
    return result;
}

static std::string read_line(const std::string& data, i32& pos) {
    std::string line;
    while (pos < static_cast<i32>(data.size()) && data[pos] != '\n') {
        line += data[pos];
        ++pos;
    }
    if (pos < static_cast<i32>(data.size())) ++pos;
    return line;
}

static std::vector<std::string> split_tokens(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string tok;
    while (iss >> tok) tokens.push_back(tok);
    return tokens;
}

DockNode* DockLayout::deserialize_node(const std::string& data, i32& pos,
                                       const std::map<std::string, Panel*>& panel_map) {
    if (pos >= static_cast<i32>(data.size())) return nullptr;

    std::string line = read_line(data, pos);
    auto tokens = split_tokens(line);
    if (tokens.empty() || tokens[0] == "EMPTY") return nullptr;

    auto node = new DockNode();

    if (tokens[0] == "TAB") {
        node->split_type = DockSplit::None;
        for (size_t i = 1; i < tokens.size(); ++i) {
            auto it = panel_map.find(tokens[i]);
            if (it != panel_map.end()) {
                node->tabs.push_back(it->second);
            }
        }
        return node;
    }

    if (tokens[0] == "SPLIT" && tokens.size() >= 3) {
        node->split_type = (tokens[1] == "H") ? DockSplit::Horizontal : DockSplit::Vertical;
        node->split_ratio = static_cast<f32>(std::stod(tokens[2]));
        node->children[0].reset(deserialize_node(data, pos, panel_map));
        node->children[1].reset(deserialize_node(data, pos, panel_map));
        return node;
    }

    delete node;
    return nullptr;
}

void DockLayout::load_layout(const std::string& data) {
    std::map<std::string, Panel*> panel_map;
    collect_all_panels(root_.get(), panel_map);
    for (auto* p : floating_panels_) {
        if (p) panel_map[p->id.id] = p;
    }
    floating_panels_.clear();

    i32 pos = 0;
    auto* new_root = deserialize_node(data, pos, panel_map);
    if (new_root) {
        root_.reset(new_root);
    }

    while (pos < static_cast<i32>(data.size())) {
        std::string line = read_line(data, pos);
        auto tokens = split_tokens(line);
        if (tokens.size() >= 6 && tokens[0] == "FLOAT") {
            auto it = panel_map.find(tokens[1]);
            if (it != panel_map.end()) {
                f32 fx = static_cast<f32>(std::stod(tokens[2]));
                f32 fy = static_cast<f32>(std::stod(tokens[3]));
                f32 fw = static_cast<f32>(std::stod(tokens[4]));
                f32 fh = static_cast<f32>(std::stod(tokens[5]));
                float_panel(it->second, fx, fy, fw, fh);
            }
        }
    }
}

const std::vector<LayoutPreset>& DockLayout::built_in_presets() const {
    return presets_;
}

void DockLayout::apply_preset(const std::string& preset_name) {
    for (const auto& preset : presets_) {
        if (preset.name == preset_name) {
            load_layout(preset.serialized_data);
            return;
        }
    }
}

void DockLayout::init_presets() {
    presets_.push_back({"Editing",
        "SPLIT V 0.6000\n"
        "SPLIT H 0.2000\n"
        "TAB media_browser\n"
        "SPLIT H 0.7500\n"
        "TAB viewer\n"
        "TAB inspector\n"
        "TAB timeline\n"
    });

    presets_.push_back({"ColorGrading",
        "SPLIT V 0.5000\n"
        "SPLIT H 0.6000\n"
        "TAB viewer\n"
        "TAB scopes\n"
        "SPLIT H 0.5000\n"
        "TAB color_wheels\n"
        "TAB curves\n"
    });

    presets_.push_back({"Effects",
        "SPLIT V 0.4000\n"
        "SPLIT H 0.7500\n"
        "TAB viewer\n"
        "TAB inspector\n"
        "TAB node_editor\n"
    });

    presets_.push_back({"Audio",
        "SPLIT V 0.5000\n"
        "SPLIT H 0.7000\n"
        "TAB audio_mixer\n"
        "TAB audio_meters\n"
        "TAB timeline\n"
    });

    presets_.push_back({"Compositing",
        "SPLIT H 0.6500\n"
        "TAB node_editor\n"
        "SPLIT V 0.5000\n"
        "TAB viewer\n"
        "TAB inspector\n"
    });
}

// ===========================================================================
// TimelinePanel
// ===========================================================================

TimelinePanel::TimelinePanel() {
    id = {"timeline", "Timeline"};
    title = "Timeline";
    min_size_w = 400.0f;
    min_size_h = 150.0f;
    preferred_w = 800.0f;
    preferred_h = 300.0f;
    fps = Rational(24, 1);
}

void TimelinePanel::draw() {
    Rect ruler_rect(rect.x + kTrackHeaderWidth, rect.y, rect.w - kTrackHeaderWidth, kRulerHeight);
    Rect tracks_rect(rect.x, rect.y + kRulerHeight, rect.w, rect.h - kRulerHeight);

    draw_ruler(ruler_rect);
    draw_tracks(tracks_rect);
    draw_playhead(rect);
}

void TimelinePanel::on_resize(f32 w, f32 h) {
    rect.w = w;
    rect.h = h;
}

void TimelinePanel::on_mouse(f32 x, f32 y, i32 button) {
    // Click in ruler area sets playhead
    if (y >= rect.y && y <= rect.y + kRulerHeight && x >= rect.x + kTrackHeaderWidth) {
        playhead_time = x_to_time(x);
        playhead_changed.emit(playhead_time);
    }
}

void TimelinePanel::on_key(i32 /*key*/) {}

void TimelinePanel::draw_ruler(const Rect& area) {
    // Calculate tick interval based on zoom level
    // At zoom 1.0, show 1-second marks; adjust with zoom
    f64 fps_val = (fps.den() != 0) ? (static_cast<f64>(fps.num()) / fps.den()) : 24.0;
    f64 pixels_per_second = static_cast<f64>(zoom_level) * 100.0;

    // Choose appropriate interval: frames, seconds, minutes
    f64 interval_sec = 1.0;
    if (pixels_per_second > 500.0) {
        interval_sec = 1.0 / fps_val;  // per frame
    } else if (pixels_per_second > 100.0) {
        interval_sec = 1.0;  // per second
    } else if (pixels_per_second > 20.0) {
        interval_sec = 5.0;  // every 5 seconds
    } else if (pixels_per_second > 5.0) {
        interval_sec = 30.0;  // every 30 seconds
    } else {
        interval_sec = 60.0;  // every minute
    }

    f64 start_time_sec = static_cast<f64>(scroll_x) / pixels_per_second;
    f64 end_time_sec = start_time_sec + static_cast<f64>(area.w) / pixels_per_second;

    // Align to interval
    f64 t = std::floor(start_time_sec / interval_sec) * interval_sec;
    while (t <= end_time_sec) {
        i64 num = static_cast<i64>(t * fps_val);
        i64 den = static_cast<i64>(fps_val);
        Rational tick_time(num, den);
        f32 tick_x = time_to_x(tick_time);

        if (tick_x >= area.x && tick_x <= area.right()) {
            // Major tick: compute timecode HH:MM:SS:FF
            i32 total_frames = static_cast<i32>(t * fps_val);
            i32 ff = total_frames % static_cast<i32>(fps_val);
            i32 total_sec = total_frames / static_cast<i32>(fps_val);
            i32 ss = total_sec % 60;
            i32 mm = (total_sec / 60) % 60;
            i32 hh = total_sec / 3600;
            (void)ff; (void)ss; (void)mm; (void)hh;
            // Rendering would happen here via graphics backend
        }
        t += interval_sec;
    }
}

void TimelinePanel::draw_tracks(const Rect& area) {
    f32 y_offset = area.y - scroll_y;

    for (i32 i = 0; i < track_count; ++i) {
        f32 th = (i < static_cast<i32>(track_heights.size())) ? track_heights[i] : 40.0f;

        // Track header region
        Rect header_rect(area.x, y_offset, kTrackHeaderWidth, th);
        // Track content region
        Rect content_rect(area.x + kTrackHeaderWidth, y_offset,
                          area.w - kTrackHeaderWidth, th);

        // Clip rendering would iterate clips on this track
        // and draw thumbnails/waveforms based on flags
        (void)header_rect;
        (void)content_rect;

        y_offset += th;
    }
}

void TimelinePanel::draw_playhead(const Rect& area) {
    f32 px = time_to_x(playhead_time);
    if (px >= area.x + kTrackHeaderWidth && px <= area.right()) {
        // Draw vertical line from ruler to bottom
        // Rect playhead_line(px, area.y, 2.0f, area.h);
        (void)px;
    }
}

f32 TimelinePanel::time_to_x(const Rational& time) const {
    f64 fps_val = (fps.den() != 0) ? (static_cast<f64>(fps.num()) / fps.den()) : 24.0;
    f64 time_sec = (time.den() != 0) ? (static_cast<f64>(time.num()) / time.den()) : 0.0;
    f64 pixels_per_second = static_cast<f64>(zoom_level) * 100.0;
    (void)fps_val;
    return rect.x + kTrackHeaderWidth + static_cast<f32>(time_sec * pixels_per_second) - scroll_x;
}

Rational TimelinePanel::x_to_time(f32 x) const {
    f64 fps_val = (fps.den() != 0) ? (static_cast<f64>(fps.num()) / fps.den()) : 24.0;
    f64 pixels_per_second = static_cast<f64>(zoom_level) * 100.0;
    f64 time_sec = (static_cast<f64>(x - rect.x - kTrackHeaderWidth) + scroll_x) / pixels_per_second;
    if (time_sec < 0.0) time_sec = 0.0;
    i64 num = static_cast<i64>(time_sec * fps_val);
    i64 den = static_cast<i64>(fps_val);
    return Rational(num, den);
}

void TimelinePanel::zoom_to_fit() {
    // Fit entire duration in view
    zoom_level = 1.0f;
    scroll_x = 0.0f;
}

void TimelinePanel::zoom_in() {
    zoom_level = std::min(zoom_level * 1.5f, kMaxZoom);
}

void TimelinePanel::zoom_out() {
    zoom_level = std::max(zoom_level / 1.5f, kMinZoom);
}

// ===========================================================================
// NodeEditorPanel
// ===========================================================================

NodeEditorPanel::NodeEditorPanel() {
    id = {"node_editor", "Node Editor"};
    title = "Node Editor";
    min_size_w = 300.0f;
    min_size_h = 200.0f;
    preferred_w = 600.0f;
    preferred_h = 400.0f;
}

void NodeEditorPanel::draw() {
    draw_grid(rect);
    draw_connections(rect);
    draw_nodes(rect);
    if (show_minimap) {
        Rect minimap_rect(rect.right() - kMinimapSize - 8.0f,
                          rect.bottom() - kMinimapSize - 8.0f,
                          kMinimapSize, kMinimapSize);
        draw_minimap(minimap_rect);
    }
}

void NodeEditorPanel::on_resize(f32 w, f32 h) {
    rect.w = w;
    rect.h = h;
}

void NodeEditorPanel::on_mouse(f32 x, f32 y, i32 button) {
    // Transform screen coords to canvas coords
    f32 canvas_x = (x - rect.x - pan_x) / zoom;
    f32 canvas_y = (y - rect.y - pan_y) / zoom;

    // Hit test nodes (reverse order for top-most first)
    for (auto it = node_visuals.rbegin(); it != node_visuals.rend(); ++it) {
        auto& nv = it->second;
        if (canvas_x >= nv.pos_x && canvas_x <= nv.pos_x + nv.size_w &&
            canvas_y >= nv.pos_y && canvas_y <= nv.pos_y + nv.size_h) {
            if (button == 0) { // left click
                nv.selected = !nv.selected;
                node_selected.emit(nv.node_id);
            }
            return;
        }
    }
}

void NodeEditorPanel::on_key(i32 /*key*/) {}

void NodeEditorPanel::draw_grid(const Rect& area) {
    f32 grid_step = kGridSize * zoom;
    if (grid_step < 4.0f) return; // too small to draw

    f32 offset_x = std::fmod(pan_x, grid_step);
    f32 offset_y = std::fmod(pan_y, grid_step);

    // Vertical lines
    for (f32 gx = area.x + offset_x; gx <= area.right(); gx += grid_step) {
        (void)gx; // rendering via backend
    }
    // Horizontal lines
    for (f32 gy = area.y + offset_y; gy <= area.bottom(); gy += grid_step) {
        (void)gy;
    }
}

void NodeEditorPanel::draw_nodes(const Rect& /*area*/) {
    for (auto& [nid, nv] : node_visuals) {
        f32 sx = rect.x + pan_x + nv.pos_x * zoom;
        f32 sy = rect.y + pan_y + nv.pos_y * zoom;
        f32 sw = nv.size_w * zoom;
        f32 sh = nv.collapsed ? (20.0f * zoom) : (nv.size_h * zoom);

        Rect node_rect(sx, sy, sw, sh);
        (void)node_rect; // rendering via backend
    }
}

void NodeEditorPanel::draw_connections(const Rect& /*area*/) {
    // Draw cubic bezier curves between connected node ports
    for (const auto& [nid, nv] : node_visuals) {
        f32 out_x = rect.x + pan_x + (nv.pos_x + nv.size_w) * zoom;
        f32 out_y = rect.y + pan_y + (nv.pos_y + nv.size_h * 0.5f) * zoom;
        f32 cp_offset = kConnectionCurve * zoom;
        (void)out_x; (void)out_y; (void)cp_offset;
    }

    // Draw active drag connection
    if (connection_drag.active) {
        auto it = node_visuals.find(connection_drag.from_node);
        if (it != node_visuals.end()) {
            const auto& src = it->second;
            f32 sx = rect.x + pan_x + (src.pos_x + src.size_w) * zoom;
            f32 sy = rect.y + pan_y + (src.pos_y + src.size_h * 0.5f) * zoom;
            f32 cp = kConnectionCurve * zoom;
            (void)sx; (void)sy; (void)cp;
        }
    }
}

void NodeEditorPanel::draw_minimap(const Rect& area) {
    f32 min_x = 1e9f, min_y = 1e9f, max_x = -1e9f, max_y = -1e9f;
    for (const auto& [nid, nv] : node_visuals) {
        min_x = std::min(min_x, nv.pos_x);
        min_y = std::min(min_y, nv.pos_y);
        max_x = std::max(max_x, nv.pos_x + nv.size_w);
        max_y = std::max(max_y, nv.pos_y + nv.size_h);
    }
    if (node_visuals.empty()) return;

    f32 content_w = max_x - min_x;
    f32 content_h = max_y - min_y;
    if (content_w < 1.0f) content_w = 1.0f;
    if (content_h < 1.0f) content_h = 1.0f;
    f32 scale = std::min(area.w / content_w, area.h / content_h);

    for (const auto& [nid, nv] : node_visuals) {
        f32 mx = area.x + (nv.pos_x - min_x) * scale;
        f32 my = area.y + (nv.pos_y - min_y) * scale;
        f32 mw = nv.size_w * scale;
        f32 mh = nv.size_h * scale;
        Rect mini_rect(mx, my, mw, mh);
        (void)mini_rect;
    }

    f32 vx = area.x + (-pan_x / zoom - min_x) * scale;
    f32 vy = area.y + (-pan_y / zoom - min_y) * scale;
    f32 vw = (rect.w / zoom) * scale;
    f32 vh = (rect.h / zoom) * scale;
    Rect view_rect(vx, vy, vw, vh);
    (void)view_rect;
}
void NodeEditorPanel::auto_layout() {
    if (node_visuals.size() < 2) return;

    std::vector<std::string> ids;
    ids.reserve(node_visuals.size());
    for (auto& [nid, nv] : node_visuals) {
        ids.push_back(nid);
    }
    i32 n = static_cast<i32>(ids.size());

    std::vector<f32> vx(n, 0.0f), vy(n, 0.0f);

    for (i32 iter = 0; iter < kLayoutIterations; ++iter) {
        std::vector<f32> fx(n, 0.0f), fy(n, 0.0f);

        // Repulsion between all pairs
        for (i32 i = 0; i < n; ++i) {
            auto& a_nd = node_visuals[ids[i]];
            for (i32 j = i + 1; j < n; ++j) {
                auto& b_nd = node_visuals[ids[j]];
                f32 dx = a_nd.pos_x - b_nd.pos_x;
                f32 dy = a_nd.pos_y - b_nd.pos_y;
                f32 dist_sq = dx * dx + dy * dy;
                if (dist_sq < 1.0f) dist_sq = 1.0f;
                f32 force = kRepulsion / dist_sq;
                f32 dist = std::sqrt(dist_sq);
                f32 fnx = force * dx / dist;
                f32 fny = force * dy / dist;
                fx[i] += fnx; fy[i] += fny;
                fx[j] -= fnx; fy[j] -= fny;
            }
        }

        // Attraction along edges (sequential nodes)
        for (i32 i = 0; i < n - 1; ++i) {
            auto& a_nd = node_visuals[ids[i]];
            auto& b_nd = node_visuals[ids[i + 1]];
            f32 dx = b_nd.pos_x - a_nd.pos_x;
            f32 dy = b_nd.pos_y - a_nd.pos_y;
            fx[i] += kAttraction * dx; fy[i] += kAttraction * dy;
            fx[i+1] -= kAttraction * dx; fy[i+1] -= kAttraction * dy;
        }

        for (i32 i = 0; i < n; ++i) {
            vx[i] = (vx[i] + fx[i]) * kDamping;
            vy[i] = (vy[i] + fy[i]) * kDamping;
            node_visuals[ids[i]].pos_x += vx[i];
            node_visuals[ids[i]].pos_y += vy[i];
        }
    }

    if (grid_snap) {
        for (auto& [nid, nv] : node_visuals) {
            nv.pos_x = std::round(nv.pos_x / kGridSize) * kGridSize;
            nv.pos_y = std::round(nv.pos_y / kGridSize) * kGridSize;
        }
    }
}

void NodeEditorPanel::frame_all() {
    if (node_visuals.empty()) return;
    f32 min_x = 1e9f, min_y = 1e9f, max_x = -1e9f, max_y = -1e9f;
    for (const auto& [nid, nv] : node_visuals) {
        min_x = std::min(min_x, nv.pos_x);
        min_y = std::min(min_y, nv.pos_y);
        max_x = std::max(max_x, nv.pos_x + nv.size_w);
        max_y = std::max(max_y, nv.pos_y + nv.size_h);
    }
    f32 cw = max_x - min_x; if (cw < 1.0f) cw = 1.0f;
    f32 ch = max_y - min_y; if (ch < 1.0f) ch = 1.0f;
    zoom = std::min(rect.w / cw, rect.h / ch) * 0.9f;
    pan_x = rect.w * 0.5f - (min_x + cw * 0.5f) * zoom;
    pan_y = rect.h * 0.5f - (min_y + ch * 0.5f) * zoom;
}

void NodeEditorPanel::frame_selected() {
    f32 min_x = 1e9f, min_y = 1e9f, max_x = -1e9f, max_y = -1e9f;
    i32 count = 0;
    for (const auto& [nid, nv] : node_visuals) {
        if (!nv.selected) continue;
        min_x = std::min(min_x, nv.pos_x);
        min_y = std::min(min_y, nv.pos_y);
        max_x = std::max(max_x, nv.pos_x + nv.size_w);
        max_y = std::max(max_y, nv.pos_y + nv.size_h);
        ++count;
    }
    if (count == 0) return;
    f32 cw = max_x - min_x; if (cw < 1.0f) cw = 1.0f;
    f32 ch = max_y - min_y; if (ch < 1.0f) ch = 1.0f;
    zoom = std::min(rect.w / cw, rect.h / ch) * 0.9f;
    pan_x = rect.w * 0.5f - (min_x + cw * 0.5f) * zoom;
    pan_y = rect.h * 0.5f - (min_y + ch * 0.5f) * zoom;
}

// ===========================================================================
// InspectorPanel
// ===========================================================================

InspectorPanel::InspectorPanel() {
    id = {"inspector", "Inspector"};
    title = "Inspector";
    min_size_w = 200.0f;
    min_size_h = 150.0f;
    preferred_w = 300.0f;
    preferred_h = 500.0f;
}

void InspectorPanel::draw() {
    if (!inspected_node_) return;

    f32 y_pos = rect.y + kPadding;
    for (const auto& widget : widgets) {
        Rect label_rect(rect.x + kPadding, y_pos, kLabelWidth, kRowHeight);
        Rect value_rect(rect.x + kPadding + kLabelWidth, y_pos,
                        rect.w - kLabelWidth - kPadding * 2.0f, kRowHeight);

        switch (widget.type) {
            case WidgetType::Slider:
            case WidgetType::Color:
            case WidgetType::Vec2:
            case WidgetType::Vec3:
            case WidgetType::Dropdown:
            case WidgetType::Checkbox:
            case WidgetType::Text:
            case WidgetType::Curve:
            case WidgetType::Gradient:
                // Rendering handled by graphics backend
                break;
            case WidgetType::Separator:
                // Draw horizontal line
                break;
            case WidgetType::Label:
                // Draw text label
                break;
        }

        (void)label_rect;
        (void)value_rect;
        y_pos += kRowHeight + kPadding;
    }
}

void InspectorPanel::on_resize(f32 w, f32 h) {
    rect.w = w;
    rect.h = h;
}

void InspectorPanel::on_mouse(f32 x, f32 y, i32 button) {
    if (button != 0) return;
    // Determine which widget row was clicked
    f32 y_pos = rect.y + kPadding;
    for (i32 i = 0; i < static_cast<i32>(widgets.size()); ++i) {
        if (y >= y_pos && y <= y_pos + kRowHeight) {
            // Handle widget interaction based on type
            (void)x;
            return;
        }
        y_pos += kRowHeight + kPadding;
    }
}

void InspectorPanel::on_key(i32 /*key*/) {}

void InspectorPanel::inspect_node(NodePtr node) {
    inspected_node_ = node;
    widgets.clear();
    if (!node) return;

    // Build widgets from node parameters
    // This would query the node for its parameter list
    // and create appropriate widgets for each
}

void InspectorPanel::clear() {
    inspected_node_ = nullptr;
    widgets.clear();
}

// ===========================================================================
// MediaBrowserPanel
// ===========================================================================

MediaBrowserPanel::MediaBrowserPanel() {
    id = {"media_browser", "Media Browser"};
    title = "Media Browser";
    min_size_w = 200.0f;
    min_size_h = 150.0f;
    preferred_w = 300.0f;
    preferred_h = 400.0f;
}

void MediaBrowserPanel::draw() {
    // Toolbar area
    Rect toolbar(rect.x, rect.y, rect.w, kToolbarHeight);
    Rect content(rect.x, rect.y + kToolbarHeight, rect.w, rect.h - kToolbarHeight);
    (void)toolbar;

    switch (view_mode) {
        case ViewMode::List:
        case ViewMode::Filmstrip:
            draw_list_view(content);
            break;
        case ViewMode::Grid:
            draw_grid_view(content);
            break;
    }
}

void MediaBrowserPanel::on_resize(f32 w, f32 h) {
    rect.w = w;
    rect.h = h;
}

void MediaBrowserPanel::on_mouse(f32 x, f32 y, i32 button) {
    if (button != 0) return;
    auto filtered = filtered_items();

    if (view_mode == ViewMode::Grid) {
        f32 content_y = rect.y + kToolbarHeight;
        i32 cols = std::max(1, static_cast<i32>(rect.w / kGridCellWidth));
        for (i32 i = 0; i < static_cast<i32>(filtered.size()); ++i) {
            i32 col = i % cols;
            i32 row = i / cols;
            f32 cx = rect.x + col * kGridCellWidth;
            f32 cy = content_y + row * kGridCellHeight;
            if (x >= cx && x <= cx + kGridCellWidth && y >= cy && y <= cy + kGridCellHeight) {
                filtered[i]->is_selected = true;
                item_selected.emit(filtered[i]->id);
                return;
            }
        }
    } else {
        f32 content_y = rect.y + kToolbarHeight;
        for (i32 i = 0; i < static_cast<i32>(filtered.size()); ++i) {
            f32 row_y = content_y + i * kListRowHeight;
            if (y >= row_y && y <= row_y + kListRowHeight) {
                filtered[i]->is_selected = true;
                item_selected.emit(filtered[i]->id);
                return;
            }
        }
    }
}

void MediaBrowserPanel::on_key(i32 /*key*/) {}

void MediaBrowserPanel::draw_list_view(const Rect& area) {
    auto filtered = filtered_items();
    f32 y_pos = area.y;
    for (auto* item : filtered) {
        if (y_pos + kListRowHeight > area.bottom()) break;
        Rect row_rect(area.x, y_pos, area.w, kListRowHeight);
        (void)row_rect;
        (void)item;
        y_pos += kListRowHeight;
    }
}

void MediaBrowserPanel::draw_grid_view(const Rect& area) {
    auto filtered = filtered_items();
    i32 cols = std::max(1, static_cast<i32>(area.w / kGridCellWidth));
    for (i32 i = 0; i < static_cast<i32>(filtered.size()); ++i) {
        i32 col = i % cols;
        i32 row = i / cols;
        f32 cx = area.x + col * kGridCellWidth;
        f32 cy = area.y + row * kGridCellHeight;
        if (cy > area.bottom()) break;
        Rect cell_rect(cx, cy, kGridCellWidth, kGridCellHeight);
        (void)cell_rect;
    }
}

void MediaBrowserPanel::sort_items() {
    std::sort(items.begin(), items.end(),
        [this](const MediaItem& a_item, const MediaItem& b_item) {
            i32 cmp = 0;
            if (sort_column == "name") {
                cmp = a_item.name.compare(b_item.name);
            } else if (sort_column == "type") {
                cmp = a_item.type.compare(b_item.type);
            } else if (sort_column == "path") {
                cmp = a_item.path.compare(b_item.path);
            }
            return sort_ascending ? (cmp < 0) : (cmp > 0);
        });
}

std::vector<MediaItem*> MediaBrowserPanel::filtered_items() {
    std::vector<MediaItem*> result;
    for (auto& item : items) {
        if (search_filter.empty() ||
            item.name.find(search_filter) != std::string::npos ||
            item.type.find(search_filter) != std::string::npos) {
            result.push_back(&item);
        }
    }
    return result;
}

// ===========================================================================
// ColorWheelWidget
// ===========================================================================

void ColorWheelWidget::draw(const Rect& area) {
    center_x = area.x + area.w * 0.5f;
    center_y = area.y + area.h * 0.5f;
    radius = std::min(area.w, area.h) * 0.45f;
    (void)center_x; (void)center_y; (void)radius;
}

bool ColorWheelWidget::hit_test(f32 x, f32 y) const {
    f32 dx = x - center_x;
    f32 dy = y - center_y;
    return (dx * dx + dy * dy) <= (radius * radius);
}

void ColorWheelWidget::on_drag(f32 x, f32 y) {
    f32 dx = x - center_x;
    f32 dy = y - center_y;
    f32 dist = std::sqrt(dx * dx + dy * dy);
    hue = std::atan2(dy, dx);
    if (hue < 0.0f) hue += 2.0f * 3.14159265f;
    hue = hue / (2.0f * 3.14159265f);
    saturation = std::min(dist / radius, 1.0f);
    color_changed.emit(hue, saturation, value);
}

void ColorWheelWidget::hsv_to_rgb(f32 h, f32 s, f32 v, f32& r, f32& g, f32& b) {
    if (s <= 0.0f) { r = g = b = v; return; }
    f32 hh = h * 6.0f;
    if (hh >= 6.0f) hh = 0.0f;
    i32 i = static_cast<i32>(hh);
    f32 ff = hh - static_cast<f32>(i);
    f32 p = v * (1.0f - s);
    f32 q = v * (1.0f - s * ff);
    f32 t = v * (1.0f - s * (1.0f - ff));
    switch (i) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
}

void ColorWheelWidget::rgb_to_hsv(f32 r, f32 g, f32 b, f32& h, f32& s, f32& v) {
    f32 mx = std::max({r, g, b});
    f32 mn = std::min({r, g, b});
    f32 delta = mx - mn;
    v = mx;
    if (mx <= 0.0f) { s = 0.0f; h = 0.0f; return; }
    s = delta / mx;
    if (delta < 1e-6f) { h = 0.0f; return; }
    if (r >= mx) h = (g - b) / delta;
    else if (g >= mx) h = 2.0f + (b - r) / delta;
    else h = 4.0f + (r - g) / delta;
    h /= 6.0f;
    if (h < 0.0f) h += 1.0f;
}

// ===========================================================================
// CurveEditorWidget
// ===========================================================================

CurveEditorWidget::CurveEditorWidget() {
    CurvePoint p0;
    p0.x = 0.0f; p0.y = 0.0f;
    p0.handle_out_x = kHandleLength; p0.handle_out_y = 0.0f;
    points.push_back(p0);
    CurvePoint p1;
    p1.x = 1.0f; p1.y = 1.0f;
    p1.handle_in_x = -kHandleLength; p1.handle_in_y = 0.0f;
    points.push_back(p1);
}

void CurveEditorWidget::draw_grid(const Rect& area) {
    for (i32 i = 0; i <= 4; ++i) {
        f32 t = static_cast<f32>(i) / 4.0f;
        f32 gx = area.x + t * area.w;
        f32 gy = area.y + t * area.h;
        (void)gx; (void)gy;
    }
}

void CurveEditorWidget::draw_curve(const Rect& area) {
    if (points.size() < 2) return;
    for (i32 seg = 0; seg < static_cast<i32>(points.size()) - 1; ++seg) {
        const auto& p0 = points[seg];
        const auto& p1 = points[seg + 1];
        f32 cp0x = p0.x + p0.handle_out_x;
        f32 cp0y = p0.y + p0.handle_out_y;
        f32 cp1x = p1.x + p1.handle_in_x;
        f32 cp1y = p1.y + p1.handle_in_y;
        for (i32 i = 0; i <= kCurveSegments; ++i) {
            f32 t = static_cast<f32>(i) / static_cast<f32>(kCurveSegments);
            f32 cx = cubic_bezier(p0.x, cp0x, cp1x, p1.x, t);
            f32 cy = cubic_bezier(p0.y, cp0y, cp1y, p1.y, t);
            f32 sx = area.x + cx * area.w;
            f32 sy = area.bottom() - cy * area.h;
            (void)sx; (void)sy;
        }
    }
}

void CurveEditorWidget::draw_handles(const Rect& area) {
    for (const auto& pt : points) {
        f32 sx = area.x + pt.x * area.w;
        f32 sy = area.bottom() - pt.y * area.h;
        (void)sx; (void)sy;
    }
}

f32 CurveEditorWidget::evaluate(f32 t) const {
    if (points.empty()) return t;
    if (t <= points.front().x) return points.front().y;
    if (t >= points.back().x) return points.back().y;
    for (i32 i = 0; i < static_cast<i32>(points.size()) - 1; ++i) {
        if (t >= points[i].x && t <= points[i + 1].x) {
            const auto& p0 = points[i];
            const auto& p1 = points[i + 1];
            f32 seg_t = (t - p0.x) / (p1.x - p0.x);
            f32 cp0y = p0.y + p0.handle_out_y;
            f32 cp1y = p1.y + p1.handle_in_y;
            return cubic_bezier(p0.y, cp0y, cp1y, p1.y, seg_t);
        }
    }
    return t;
}

i32 CurveEditorWidget::add_point(f32 x, f32 y) {
    CurvePoint pt;
    pt.x = x; pt.y = y;
    pt.handle_in_x = -kHandleLength; pt.handle_in_y = 0.0f;
    pt.handle_out_x = kHandleLength; pt.handle_out_y = 0.0f;
    for (i32 i = 0; i < static_cast<i32>(points.size()); ++i) {
        if (points[i].x > x) {
            points.insert(points.begin() + i, pt);
            curve_changed.emit(active_channel);
            return i;
        }
    }
    points.push_back(pt);
    curve_changed.emit(active_channel);
    return static_cast<i32>(points.size()) - 1;
}

void CurveEditorWidget::remove_point(i32 index) {
    if (index <= 0 || index >= static_cast<i32>(points.size()) - 1) return;
    points.erase(points.begin() + index);
    curve_changed.emit(active_channel);
}

void CurveEditorWidget::move_point(i32 index, f32 x, f32 y) {
    if (index < 0 || index >= static_cast<i32>(points.size())) return;
    f32 min_x = (index > 0) ? points[index - 1].x + 0.001f : 0.0f;
    f32 max_x = (index < static_cast<i32>(points.size()) - 1) ? points[index + 1].x - 0.001f : 1.0f;
    points[index].x = std::clamp(x, min_x, max_x);
    points[index].y = std::clamp(y, 0.0f, 1.0f);
    curve_changed.emit(active_channel);
}

i32 CurveEditorWidget::hit_test_point(f32 x, f32 y, f32 tolerance) const {
    f32 tol_sq = tolerance * tolerance;
    for (i32 i = 0; i < static_cast<i32>(points.size()); ++i) {
        f32 dx = x - points[i].x;
        f32 dy = y - points[i].y;
        if (dx * dx + dy * dy <= tol_sq) return i;
    }
    return -1;
}

f32 CurveEditorWidget::cubic_bezier(f32 p0, f32 p1, f32 p2, f32 p3, f32 t) {
    f32 u = 1.0f - t;
    return u * u * u * p0 + 3.0f * u * u * t * p1 + 3.0f * u * t * t * p2 + t * t * t * p3;
}

} // namespace hola::ui_legacy
