// hola/editing/selection.h - Selection and clipboard system
#pragma once
#include "hola/core/types.h"
#include "hola/core/stable_id.h"
#include "hola/core/signal.h"
#include <vector>
#include <unordered_set>
#include <string>

namespace hola {

// What type of object is selected
enum class SelectionType { None, Clip, Track, Effect, Marker, KeyFrame };

enum class SelectionTrackDomain { Video, Audio };

struct SelectionItem {
    SelectionType type = SelectionType::None;
    StableId id;
    SelectionTrackDomain track_domain = SelectionTrackDomain::Video;
    i32 track_index = -1;
    i32 clip_index = -1;
    std::string description;
};

class Selection {
public:
    // Set selection (replaces current)
    void select(SelectionItem item);

    // Add to selection (multi-select)
    void add(SelectionItem item);

    // Remove from selection
    void deselect(const StableId& id);

    // Toggle selection
    void toggle(SelectionItem item);

    // Clear all
    void clear();

    // Query
    bool is_selected(const StableId& id) const;
    bool empty() const { return items_.empty(); }
    i32 count() const { return static_cast<i32>(items_.size()); }
    const std::vector<SelectionItem>& items() const { return items_; }

    // Get primary selection (first item)
    const SelectionItem* primary() const;

    // Filter by type
    std::vector<SelectionItem> items_of_type(SelectionType type) const;

    // Signals
    Signal<> on_changed;

private:
    std::vector<SelectionItem> items_;
    std::unordered_set<StableId, StableIdHash> selected_ids_;
};

// Clipboard for cut/copy/paste
class Clipboard {
public:
    static Clipboard& instance();

    struct ClipboardEntry {
        SelectionType type;
        std::string serialized_data;    // JSON representation
        std::string source_description;
    };

    void copy(const std::vector<ClipboardEntry>& entries);
    void cut(std::vector<ClipboardEntry> entries);

    const std::vector<ClipboardEntry>& contents() const { return entries_; }
    bool empty() const { return entries_.empty(); }
    bool was_cut() const { return was_cut_; }
    void clear();

    Signal<> on_changed;

private:
    Clipboard() = default;
    std::vector<ClipboardEntry> entries_;
    bool was_cut_ = false;
};

} // namespace hola
