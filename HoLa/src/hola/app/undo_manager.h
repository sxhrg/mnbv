// hola/app/undo_manager.h - Application-level undo integration
#pragma once

#include "hola/automation/command.h"
#include "hola/core/signal.h"
#include <string>

namespace hola {

// Application-level undo manager that wraps CommandHistory
// and integrates with the project modified state
class AppUndoManager {
public:
    static AppUndoManager& instance();

    // Execute a command (adds to history)
    Result<void> execute(automation::CommandPtr cmd);

    // Undo/redo
    Result<void> undo();
    Result<void> redo();

    bool can_undo() const;
    bool can_redo() const;

    std::string undo_description() const;
    std::string redo_description() const;

    // Begin/end compound operation (groups multiple commands)
    void begin_compound(std::string name);
    void end_compound();

    // History
    std::vector<automation::CommandHistory::HistoryEntry> history() const;

    // Clear history
    void clear();

    // Signals
    Signal<> on_undo;
    Signal<> on_redo;
    Signal<> on_history_changed;

private:
    AppUndoManager();
    automation::CommandHistory history_;
    bool in_compound_ = false;
    std::string compound_name_;
    std::vector<automation::CommandPtr> compound_commands_;
};

} // namespace hola
