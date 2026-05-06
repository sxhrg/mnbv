/**
 * hala/shell/panel_layout.h - Panel layout management
 *
 * Binary-tree based docking layout system with floating panel support.
 * Supports split, dock, tab-group, resize, and JSON serialization.
 * C++20, no external dependencies.
 */
#pragma once

#include "types.h"

#include <memory>
#include <optional>
#include <variant>
#include <vector>
#include <functional>

namespace hala::shell {

// ── PanelId ──────────────────────────────────────────────────────────

using PanelId = UniqueId;

// ── DockPosition ─────────────────────────────────────────────────────

enum class DockPosition : uint8_t {
    Left   = 0,
    Right  = 1,
    Top    = 2,
    Bottom = 3,
    Center = 4,
    Float  = 5,
};

constexpr StringView dock_position_to_string(DockPosition p) noexcept {
    switch (p) {
        case DockPosition::Left:   return "Left";
        case DockPosition::Right:  return "Right";
        case DockPosition::Top:    return "Top";
        case DockPosition::Bottom: return "Bottom";
        case DockPosition::Center: return "Center";
        case DockPosition::Float:  return "Float";
    }
    return "Unknown";
}

DockPosition dock_position_from_string(StringView sv) noexcept;

// ── SplitDirection ───────────────────────────────────────────────────

enum class SplitDirection : uint8_t {
    Horizontal = 0,   // left | right
    Vertical   = 1,   // top / bottom
};

constexpr StringView split_direction_to_string(SplitDirection d) noexcept {
    switch (d) {
        case SplitDirection::Horizontal: return "Horizontal";
        case SplitDirection::Vertical:   return "Vertical";
    }
    return "Unknown";
}

SplitDirection split_direction_from_string(StringView sv) noexcept;

// ── PanelInfo ────────────────────────────────────────────────────────

struct PanelInfo {
    PanelId       panel_id;
    String        title;
    DockPosition  dock_position  = DockPosition::Center;
    bool          visible        = true;
    bool          minimized      = false;
    bool          locked         = false;
    float         width_ratio    = 0.5f;   // 0.0 – 1.0
    float         height_ratio   = 0.5f;   // 0.0 – 1.0
    int           min_width      = 100;
    int           min_height     = 80;
    std::optional<UniqueId> tab_group_id;

    [[nodiscard]] bool operator==(const PanelInfo& o) const noexcept {
        return panel_id == o.panel_id;
    }
};

// ── SplitNode (binary tree layout) ───────────────────────────────────

struct SplitNode;

/// A layout node is either a leaf (PanelInfo) or an interior split.
using LayoutNode = std::variant<PanelInfo, std::unique_ptr<SplitNode>>;

struct SplitNode {
    SplitDirection direction = SplitDirection::Horizontal;
    float          ratio     = 0.5f;   // proportion allocated to the first child
    LayoutNode     first;              // left or top
    LayoutNode     second;             // right or bottom

    /// Deep-clone this subtree.
    [[nodiscard]] std::unique_ptr<SplitNode> clone() const;
};

/// Deep-clone a LayoutNode.
[[nodiscard]] LayoutNode clone_layout_node(const LayoutNode& node);

// ── PanelLayout ──────────────────────────────────────────────────────

/// Manages the complete panel arrangement for a workspace window.
/// The docked area is represented as a binary split tree; floating
/// panels are stored in a separate list.
class PanelLayout {
public:
    PanelLayout();

    // Movable, not copyable (owns unique_ptrs).
    PanelLayout(PanelLayout&&) noexcept = default;
    PanelLayout& operator=(PanelLayout&&) noexcept = default;
    PanelLayout(const PanelLayout&) = delete;
    PanelLayout& operator=(const PanelLayout&) = delete;
    ~PanelLayout() = default;

    // ── Accessors ────────────────────────────────────────────────

    [[nodiscard]] UniqueId      layout_id()   const noexcept { return layout_id_; }
    [[nodiscard]] const String& layout_name() const noexcept { return layout_name_; }
    void set_layout_name(String name) { layout_name_ = std::move(name); }

    [[nodiscard]] const LayoutNode& root_node() const noexcept { return root_; }
    [[nodiscard]] const std::vector<PanelInfo>& floating_panels() const noexcept {
        return floating_panels_;
    }

    // ── Panel operations ─────────────────────────────────────────

    /// Add a panel at the given dock position.
    /// Float panels go to the floating list; docked panels are inserted
    /// into the split tree relative to the current root.
    [[nodiscard]] ShellStatus add_panel(PanelInfo info, DockPosition pos);

    /// Remove a panel by id from the tree or floating list.
    [[nodiscard]] ShellStatus remove_panel(PanelId id);

    /// Move an existing panel to a new dock position.
    [[nodiscard]] ShellStatus move_panel(PanelId id, DockPosition new_pos);

    /// Split an existing panel, placing new_panel beside it.
    [[nodiscard]] ShellStatus split_panel(PanelId target_id,
                                          SplitDirection direction,
                                          PanelInfo new_panel);

    /// Find a panel by id (searches tree + floating list).
    [[nodiscard]] const PanelInfo* find_panel(PanelId id) const;

    /// Collect all panels (docked + floating).
    [[nodiscard]] std::vector<PanelInfo> get_all_panels() const;

    /// Set visibility of a panel.
    [[nodiscard]] ShellStatus set_panel_visible(PanelId id, bool visible);

    /// Resize a split node identified by a path of indices from the root.
    /// Each index: 0 = first child, 1 = second child.
    [[nodiscard]] ShellStatus resize_split(const std::vector<int>& path, float ratio);

    // ── Serialization ────────────────────────────────────────────

    [[nodiscard]] String to_json() const;
    [[nodiscard]] static ShellResult<PanelLayout> from_json(StringView json);

    // ── Factory ──────────────────────────────────────────────────

    /// Create a sensible default layout with center, left sidebar, and bottom panels.
    [[nodiscard]] static PanelLayout create_default_layout();

private:
    /// Internal: find a mutable PanelInfo* in a LayoutNode subtree.
    static PanelInfo* find_in_node(LayoutNode& node, PanelId id);
    static const PanelInfo* find_in_node(const LayoutNode& node, PanelId id);

    /// Internal: remove a panel from a LayoutNode subtree.
    /// Returns true if found and removed; the node may be restructured.
    static bool remove_from_node(LayoutNode& node, PanelId id);

    /// Internal: collect all panels from a subtree.
    static void collect_panels(const LayoutNode& node, std::vector<PanelInfo>& out);

    /// Internal: find a SplitNode by path.
    static SplitNode* find_split_by_path(LayoutNode& node, const std::vector<int>& path, size_t depth);

    /// Internal: JSON helpers.
    static String node_to_json(const LayoutNode& node);
    static ShellResult<LayoutNode> node_from_json(StringView json);

    UniqueId                 layout_id_;
    String                   layout_name_;
    LayoutNode               root_;
    std::vector<PanelInfo>   floating_panels_;
};

} // namespace hala::shell
