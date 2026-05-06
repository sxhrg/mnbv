// hola/app/undo_manager.cpp - Application-level undo manager implementation
#include "hola/app/undo_manager.h"

namespace hola {

AppUndoManager::AppUndoManager() : history_(1000) {}

AppUndoManager& AppUndoManager::instance() {
    static AppUndoManager mgr;
    return mgr;
}

Result<void> AppUndoManager::execute(automation::CommandPtr cmd) {
    if (in_compound_) {
        // During compound operation, execute but collect for grouped undo
        HOLA_TRY(cmd->execute());
        compound_commands_.push_back(std::move(cmd));
        on_history_changed.emit();
        return {};
    }

    HOLA_TRY(history_.execute(std::move(cmd)));
    on_history_changed.emit();
    return {};
}

Result<void> AppUndoManager::undo() {
    HOLA_TRY(history_.undo());
    on_undo.emit();
    on_history_changed.emit();
    return {};
}

Result<void> AppUndoManager::redo() {
    HOLA_TRY(history_.redo());
    on_redo.emit();
    on_history_changed.emit();
    return {};
}

bool AppUndoManager::can_undo() const {
    return history_.can_undo();
}

bool AppUndoManager::can_redo() const {
    return history_.can_redo();
}

std::string AppUndoManager::undo_description() const {
    return history_.undo_description();
}

std::string AppUndoManager::redo_description() const {
    return history_.redo_description();
}

void AppUndoManager::begin_compound(std::string name) {
    in_compound_ = true;
    compound_name_ = std::move(name);
    compound_commands_.clear();
}

void AppUndoManager::end_compound() {
    if (!in_compound_) return;
    in_compound_ = false;

    if (compound_commands_.empty()) {
        compound_name_.clear();
        return;
    }

    // Create a single compound command that wraps all collected commands
    auto cmds = std::make_shared<std::vector<automation::CommandPtr>>(
        std::move(compound_commands_));
    std::string name = std::move(compound_name_);

    auto compound = std::make_unique<automation::LambdaCommand>(
        name,
        [cmds]() -> Result<void> {
            // Re-execute all commands in order
            for (auto& cmd : *cmds) {
                HOLA_TRY(cmd->execute());
            }
            return {};
        },
        [cmds]() -> Result<void> {
            // Undo all commands in reverse order
            for (auto it = cmds->rbegin(); it != cmds->rend(); ++it) {
                HOLA_TRY((*it)->undo());
            }
            return {};
        }
    );

    // Add compound to history without re-executing (already executed individually)
    // We use a wrapper that skips the first execute
    auto already_executed = std::make_shared<bool>(true);
    auto final_cmd = std::make_unique<automation::LambdaCommand>(
        compound->name(),
        [compound_ptr = std::shared_ptr<automation::LambdaCommand>(std::move(compound)),
         already_executed]() -> Result<void> {
            if (*already_executed) {
                *already_executed = false;
                return {};
            }
            return compound_ptr->execute();
        },
        [cmds]() -> Result<void> {
            for (auto it = cmds->rbegin(); it != cmds->rend(); ++it) {
                HOLA_TRY((*it)->undo());
            }
            return {};
        }
    );

    history_.execute(std::move(final_cmd));
    on_history_changed.emit();
}

std::vector<automation::CommandHistory::HistoryEntry> AppUndoManager::history() const {
    return history_.history();
}

void AppUndoManager::clear() {
    history_.clear();
    in_compound_ = false;
    compound_name_.clear();
    compound_commands_.clear();
    on_history_changed.emit();
}

} // namespace hola
