// hola/editing/edit_history.h - Edit history with thumbnails
#pragma once
#include "hola/automation/command.h"
#include "hola/img/image.h"
#include "hola/core/types.h"
#include "hola/core/signal.h"
#include <vector>
#include <memory>
#include <string>

namespace hola {

struct HistorySnapshot {
    std::string action_name;
    std::string description;
    i64 timestamp = 0;
    std::shared_ptr<img::Image> thumbnail;  // optional preview
    i32 index = 0;
};

class EditHistory {
public:
    explicit EditHistory(i32 max_entries = 100);

    // Execute a command through the shared automation history and record a UI snapshot.
    Result<void> execute(automation::CommandPtr command,
                         std::shared_ptr<img::Image> thumbnail = nullptr);

    // Record a history annotation when no reversible command is available yet.
    void record(std::string action_name, std::string description,
                std::shared_ptr<img::Image> thumbnail = nullptr);

    // Navigate
    Result<void> undo();
    Result<void> redo();
    bool can_undo() const;
    bool can_redo() const;

    // Get history for display
    std::vector<HistorySnapshot> snapshots() const;
    i32 current_index() const { return current_; }
    i32 count() const { return static_cast<i32>(entries_.size()); }

    // Jump to a specific point in history
    Result<void> goto_snapshot(i32 index);

    void clear();

    Signal<i32> on_index_changed;

private:
    struct Entry {
        std::string action_name;
        std::string description;
        i64 timestamp;
        std::shared_ptr<img::Image> thumbnail;
    };

    void truncate_future_entries();
    void append_entry(Entry entry);
    void emit_index_changed_if_needed(i32 previous_index);
    static i64 current_timestamp_ms();

    std::vector<Entry> entries_;
    i32 current_ = -1;
    i32 max_entries_ = 100;
    automation::CommandHistory command_history_;
};

} // namespace hola
