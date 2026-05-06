#pragma once
// Legacy retained-mode panel prototype.
// The active runtime UI lives in hola/ui/ui_framework.*.
// Keep these types isolated to avoid colliding with the runtime panel API.
// hola/ui/ui_panels.h - UI 面板与控件系统
// 对标 Premiere/Resolve/AE 面板布局：
// - 可停靠面板系统（拖拽/浮动/标签页）
// - 时间线面板（轨道头/标尺/播放头）
// - 节点编辑器面板（节点/连线/缩略图）
// - 属性检查器面板
// - 媒体浏览器面板
// - 颜色轮/曲线控件

#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/node/node.h"

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>

namespace hola::ui_legacy {

// ---------------------------------------------------------------------------
// Rect - 简单矩形
// ---------------------------------------------------------------------------
struct Rect {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 w = 0.0f;
    f32 h = 0.0f;

    Rect() = default;
    Rect(f32 x, f32 y, f32 w, f32 h);

    f32 right() const;
    f32 bottom() const;
    bool contains(f32 px, f32 py) const;
    bool intersects(const Rect& other) const;
};

// ---------------------------------------------------------------------------
// Color4 - RGBA 颜色
// ---------------------------------------------------------------------------
struct Color4 {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 1.0f;

    Color4() = default;
    Color4(f32 r, f32 g, f32 b, f32 a = 1.0f);

    static Color4 White();
    static Color4 Black();
    static Color4 Red();
    static Color4 Green();
    static Color4 Blue();
    static Color4 Yellow();
    static Color4 Transparent();
};

// ---------------------------------------------------------------------------
// PanelId - 面板标识
// ---------------------------------------------------------------------------
struct PanelId {
    std::string id;
    std::string display_name;

    bool operator==(const PanelId& other) const;
    bool operator!=(const PanelId& other) const;
    bool operator<(const PanelId& other) const;
};

// ---------------------------------------------------------------------------
// Panel - 面板基类
// ---------------------------------------------------------------------------
class Panel {
public:
    PanelId   id;
    std::string title;
    bool      is_visible   = true;
    bool      is_floating  = false;
    bool      is_focused   = false;
    Rect      rect;
    f32       min_size_w   = 100.0f;
    f32       min_size_h   = 100.0f;
    f32       preferred_w  = 300.0f;
    f32       preferred_h  = 400.0f;

    Panel() = default;
    explicit Panel(const PanelId& id);
    virtual ~Panel() = default;

    virtual void draw();
    virtual void on_resize(f32 w, f32 h);
    virtual void on_mouse(f32 x, f32 y, i32 button);
    virtual void on_key(i32 key);
};

// ---------------------------------------------------------------------------
// DockPosition / DockSplit
// ---------------------------------------------------------------------------
enum class DockPosition : i32 {
    Left,
    Right,
    Top,
    Bottom,
    Center,
    Float,
    Tab
};

enum class DockSplit : i32 {
    Horizontal,
    Vertical,
    None
};

// ---------------------------------------------------------------------------
// DockNode - 停靠布局树节点
// ---------------------------------------------------------------------------
class DockNode {
public:
    DockSplit                       split_type = DockSplit::None;
    f32                             split_ratio = 0.5f;
    std::unique_ptr<DockNode>       children[2];
    std::vector<Panel*>             tabs;
    i32                             active_tab_index = 0;
    Rect                            rect;

    DockNode() = default;

    bool is_leaf() const;
    bool is_split() const;
};

// ---------------------------------------------------------------------------
// LayoutPreset - 布局预设
// ---------------------------------------------------------------------------
struct LayoutPreset {
    std::string name;
    std::string serialized_data;
};
// ---------------------------------------------------------------------------
// DockLayout - 停靠布局管理器
// ---------------------------------------------------------------------------
class DockLayout {
public:
    DockLayout();

    void dock_panel(Panel* panel, DockPosition position, Panel* relative_to = nullptr);
    void undock_panel(Panel* panel);
    void float_panel(Panel* panel, f32 x, f32 y, f32 w, f32 h);

    void update_layout(f32 viewport_w, f32 viewport_h);
    Panel* find_panel(const std::string& id) const;

    std::string save_layout() const;
    void load_layout(const std::string& data);

    const std::vector<LayoutPreset>& built_in_presets() const;
    void apply_preset(const std::string& preset_name);

private:
    std::unique_ptr<DockNode>   root_;
    std::vector<Panel*>         floating_panels_;
    std::vector<LayoutPreset>   presets_;

    void update_node_layout(DockNode* node, const Rect& area);
    DockNode* find_node_with_panel(DockNode* node, Panel* panel) const;
    void serialize_node(const DockNode* node, std::string& out) const;
    DockNode* deserialize_node(const std::string& data, i32& pos,
                               const std::map<std::string, Panel*>& panel_map);
    void collect_all_panels(const DockNode* node, std::map<std::string, Panel*>& out) const;
    void init_presets();
};

// ---------------------------------------------------------------------------
// TimelinePanel - 时间线面板
// ---------------------------------------------------------------------------
class TimelinePanel : public Panel {
public:
    f32      zoom_level     = 1.0f;
    f32      scroll_x       = 0.0f;
    f32      scroll_y       = 0.0f;
    Rational playhead_time;
    Rational fps;
    i32      track_count    = 0;
    std::vector<f32> track_heights;
    Rational selection_start;
    Rational selection_end;
    bool     snap_enabled     = true;
    bool     show_waveforms   = true;
    bool     show_thumbnails  = true;

    Signal<Rational> playhead_changed;
    Signal<Rational, Rational> selection_changed;

    TimelinePanel();

    void draw() override;
    void on_resize(f32 w, f32 h) override;
    void on_mouse(f32 x, f32 y, i32 button) override;
    void on_key(i32 key) override;

    void draw_ruler(const Rect& area);
    void draw_tracks(const Rect& area);
    void draw_playhead(const Rect& area);

    f32      time_to_x(const Rational& time) const;
    Rational x_to_time(f32 x) const;

    void zoom_to_fit();
    void zoom_in();
    void zoom_out();

private:
    static constexpr f32 kRulerHeight      = 28.0f;
    static constexpr f32 kTrackHeaderWidth  = 180.0f;
    static constexpr f32 kMinZoom           = 0.01f;
    static constexpr f32 kMaxZoom           = 500.0f;
};

// ---------------------------------------------------------------------------
// NodeEditorPanel - 节点编辑器面板
// ---------------------------------------------------------------------------
struct NodeVisual {
    std::string node_id;
    f32  pos_x     = 0.0f;
    f32  pos_y     = 0.0f;
    f32  size_w    = 160.0f;
    f32  size_h    = 80.0f;
    bool selected  = false;
    bool collapsed = false;
};

struct ConnectionDragState {
    std::string from_node;
    i32         from_port = -1;
    f32         to_x      = 0.0f;
    f32         to_y      = 0.0f;
    bool        active    = false;
};

class NodeEditorPanel : public Panel {
public:
    std::map<std::string, NodeVisual> node_visuals;
    f32  zoom    = 1.0f;
    f32  pan_x   = 0.0f;
    f32  pan_y   = 0.0f;
    ConnectionDragState connection_drag;
    bool grid_snap    = true;
    bool show_minimap = true;

    Signal<std::string> node_selected;

    NodeEditorPanel();

    void draw() override;
    void on_resize(f32 w, f32 h) override;
    void on_mouse(f32 x, f32 y, i32 button) override;
    void on_key(i32 key) override;

    void draw_grid(const Rect& area);
    void draw_nodes(const Rect& area);
    void draw_connections(const Rect& area);
    void draw_minimap(const Rect& area);

    void auto_layout();
    void frame_all();
    void frame_selected();

private:
    static constexpr f32 kGridSize        = 20.0f;
    static constexpr f32 kMinimapSize     = 150.0f;
    static constexpr f32 kConnectionCurve = 50.0f;
    static constexpr i32 kLayoutIterations = 100;
    static constexpr f32 kRepulsion       = 5000.0f;
    static constexpr f32 kAttraction      = 0.01f;
    static constexpr f32 kDamping         = 0.9f;
};

// ---------------------------------------------------------------------------
// InspectorPanel - 属性检查器面板
// ---------------------------------------------------------------------------
enum class WidgetType : i32 {
    Slider,
    Color,
    Vec2,
    Vec3,
    Dropdown,
    Checkbox,
    Text,
    Curve,
    Gradient,
    Separator,
    Label
};

struct PropertyWidget {
    std::string  name;
    WidgetType   type       = WidgetType::Label;
    void*        value_ptr  = nullptr;
    f64          min_val    = 0.0;
    f64          max_val    = 1.0;
    f64          step       = 0.01;
    std::vector<std::string> options;
};

class InspectorPanel : public Panel {
public:
    std::vector<PropertyWidget> widgets;

    Signal<std::string, f64> value_changed;

    InspectorPanel();

    void draw() override;
    void on_resize(f32 w, f32 h) override;
    void on_mouse(f32 x, f32 y, i32 button) override;
    void on_key(i32 key) override;

    void inspect_node(NodePtr node);
    void clear();

private:
    NodePtr inspected_node_;
    static constexpr f32 kRowHeight   = 24.0f;
    static constexpr f32 kLabelWidth  = 120.0f;
    static constexpr f32 kPadding     = 4.0f;
};

// ---------------------------------------------------------------------------
// MediaBrowserPanel - 媒体浏览器面板
// ---------------------------------------------------------------------------
enum class ViewMode : i32 {
    List,
    Grid,
    Filmstrip
};

struct MediaItem {
    std::string id;
    std::string name;
    std::string path;
    std::string type;
    Rational    duration;
    std::string thumbnail_id;
    bool        is_selected = false;
};

class MediaBrowserPanel : public Panel {
public:
    std::vector<MediaItem> items;
    ViewMode    view_mode      = ViewMode::Grid;
    std::string sort_column    = "name";
    bool        sort_ascending = true;
    std::string search_filter;

    Signal<std::string> item_double_clicked;
    Signal<std::string> item_selected;

    MediaBrowserPanel();

    void draw() override;
    void on_resize(f32 w, f32 h) override;
    void on_mouse(f32 x, f32 y, i32 button) override;
    void on_key(i32 key) override;

    void draw_list_view(const Rect& area);
    void draw_grid_view(const Rect& area);

    void sort_items();
    std::vector<MediaItem*> filtered_items();

private:
    static constexpr f32 kListRowHeight  = 22.0f;
    static constexpr f32 kGridCellWidth  = 120.0f;
    static constexpr f32 kGridCellHeight = 100.0f;
    static constexpr f32 kToolbarHeight  = 32.0f;
};

// ---------------------------------------------------------------------------
// ColorWheelWidget - 颜色轮控件
// ---------------------------------------------------------------------------
enum class ColorWheelMode : i32 {
    Lift,
    Gamma,
    Gain
};

class ColorWheelWidget {
public:
    f32 center_x = 0.0f;
    f32 center_y = 0.0f;
    f32 radius   = 80.0f;
    f32 hue        = 0.0f;
    f32 saturation = 0.0f;
    f32 value      = 1.0f;
    ColorWheelMode mode = ColorWheelMode::Lift;

    Signal<f32, f32, f32> color_changed;

    void draw(const Rect& area);
    bool hit_test(f32 x, f32 y) const;
    void on_drag(f32 x, f32 y);

    static void hsv_to_rgb(f32 h, f32 s, f32 v, f32& r, f32& g, f32& b);
    static void rgb_to_hsv(f32 r, f32 g, f32 b, f32& h, f32& s, f32& v);
};

// ---------------------------------------------------------------------------
// CurveEditorWidget - 贝塞尔曲线编辑器
// ---------------------------------------------------------------------------
enum class CurveChannel : i32 {
    RGB,
    R,
    G,
    B,
    A
};

struct CurvePoint {
    f32  x            = 0.0f;
    f32  y            = 0.0f;
    f32  handle_in_x  = 0.0f;
    f32  handle_in_y  = 0.0f;
    f32  handle_out_x = 0.0f;
    f32  handle_out_y = 0.0f;
    bool selected     = false;
};

class CurveEditorWidget {
public:
    std::vector<CurvePoint> points;
    CurveChannel active_channel = CurveChannel::RGB;

    Signal<CurveChannel> curve_changed;

    CurveEditorWidget();

    void draw_grid(const Rect& area);
    void draw_curve(const Rect& area);
    void draw_handles(const Rect& area);

    f32  evaluate(f32 t) const;

    i32  add_point(f32 x, f32 y);
    void remove_point(i32 index);
    void move_point(i32 index, f32 x, f32 y);
    i32  hit_test_point(f32 x, f32 y, f32 tolerance = 6.0f) const;

private:
    static f32 cubic_bezier(f32 p0, f32 p1, f32 p2, f32 p3, f32 t);
    static constexpr f32 kHandleLength = 0.15f;
    static constexpr i32 kCurveSegments = 64;
};

} // namespace hola::ui_legacy
