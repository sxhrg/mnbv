// hola/editing/selection.cpp - Selection and clipboard implementation
#include "hola/editing/selection.h"
#include <algorithm>

namespace hola {

// ============================================================================
// Selection
// ============================================================================

void Selection::select(SelectionItem item) {
    items_.clear();
    selected_ids_.clear();
    selected_ids_.insert(item.id);
    items_.push_back(std::move(item));
    on_changed.emit();
}

void Selection::add(SelectionItem item) {
    if (selected_ids_.count(item.id)) return;
    selected_ids_.insert(item.id);
    items_.push_back(std::move(item));
    on_changed.emit();
}

void Selection::deselect(const StableId& id) {
    if (!selected_ids_.count(id)) return;
    selected_ids_.erase(id);
    items_.erase(
        std::remove_if(items_.begin(), items_.end(),
            [&](const SelectionItem& si) { return si.id == id; }),
        items_.end());
    on_changed.emit();
}

void Selection::toggle(SelectionItem item) {
    if (selected_ids_.count(item.id)) {
        deselect(item.id);
    } else {
        add(std::move(item));
    }
}

void Selection::clear() {
    if (items_.empty()) return;
    items_.clear();
    selected_ids_.clear();
    on_changed.emit();
}

bool Selection::is_selected(const StableId& id) const {
    return selected_ids_.count(id) > 0;
}

const SelectionItem* Selection::primary() const {
    if (items_.empty()) return nullptr;
    return &items_.front();
}

std::vector<SelectionItem> Selection::items_of_type(SelectionType type) const {
    std::vector<SelectionItem> result;
    for (const auto& item : items_) {
        if (item.type == type) {
            result.push_back(item);
        }
    }
    return result;
}

// ============================================================================
// Clipboard
// ============================================================================

Clipboard& Clipboard::instance() {
    static Clipboard cb;
    return cb;
}

void Clipboard::copy(const std::vector<ClipboardEntry>& entries) {
    entries_ = entries;
    was_cut_ = false;
    on_changed.emit();
}

void Clipboard::cut(std::vector<ClipboardEntry> entries) {
    entries_ = std::move(entries);
    was_cut_ = true;
    on_changed.emit();
}

void Clipboard::clear() {
    entries_.clear();
    was_cut_ = false;
    on_changed.emit();
}

} // namespace hola
