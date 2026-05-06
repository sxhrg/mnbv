// hola/automation/command.cpp - Command system implementation
#include "hola/automation/command.h"

namespace hola::automation {

// --- LambdaCommand ---

LambdaCommand::LambdaCommand(std::string name,
                             std::function<Result<void>()> execute_fn,
                             std::function<Result<void>()> undo_fn)
    : name_(std::move(name))
    , execute_fn_(std::move(execute_fn))
    , undo_fn_(std::move(undo_fn)) {}

// --- CommandHistory ---

CommandHistory::CommandHistory(i32 max_size)
    : max_size_(max_size) {}

Result<void> CommandHistory::execute(CommandPtr cmd) {
    HOLA_TRY(cmd->execute());
    redo_stack_.clear();
    undo_stack_.push_back(std::move(cmd));
    // Evict oldest if over capacity
    if (static_cast<i32>(undo_stack_.size()) > max_size_) {
        undo_stack_.erase(undo_stack_.begin());
    }
    return {};
}

Result<void> CommandHistory::undo() {
    if (undo_stack_.empty()) {
        return Status::failed_precondition("Nothing to undo", "command_history");
    }
    auto& cmd = undo_stack_.back();
    HOLA_TRY(cmd->undo());
    redo_stack_.push_back(std::move(cmd));
    undo_stack_.pop_back();
    return {};
}

Result<void> CommandHistory::redo() {
    if (redo_stack_.empty()) {
        return Status::failed_precondition("Nothing to redo", "command_history");
    }
    auto& cmd = redo_stack_.back();
    HOLA_TRY(cmd->execute());
    undo_stack_.push_back(std::move(cmd));
    redo_stack_.pop_back();
    return {};
}

bool CommandHistory::can_undo() const { return !undo_stack_.empty(); }
bool CommandHistory::can_redo() const { return !redo_stack_.empty(); }

const Command* CommandHistory::last_command() const {
    if (undo_stack_.empty()) return nullptr;
    return undo_stack_.back().get();
}

std::string CommandHistory::undo_description() const {
    if (undo_stack_.empty()) return {};
    return undo_stack_.back()->description();
}

std::string CommandHistory::redo_description() const {
    if (redo_stack_.empty()) return {};
    return redo_stack_.back()->description();
}

i32 CommandHistory::undo_count() const { return static_cast<i32>(undo_stack_.size()); }
i32 CommandHistory::redo_count() const { return static_cast<i32>(redo_stack_.size()); }

void CommandHistory::clear() {
    undo_stack_.clear();
    redo_stack_.clear();
}

std::vector<CommandHistory::HistoryEntry> CommandHistory::history() const {
    std::vector<HistoryEntry> entries;
    entries.reserve(undo_stack_.size());
    for (auto& cmd : undo_stack_) {
        entries.push_back({cmd->name(), cmd->description(), cmd->timestamp()});
    }
    return entries;
}

// --- CommandRegistry ---

CommandRegistry& CommandRegistry::instance() {
    static CommandRegistry reg;
    return reg;
}

void CommandRegistry::register_command(std::string name, Factory factory) {
    factories_[std::move(name)] = std::move(factory);
}

CommandPtr CommandRegistry::create(std::string_view name) const {
    auto it = factories_.find(std::string(name));
    if (it == factories_.end()) return nullptr;
    return it->second();
}

std::vector<std::string> CommandRegistry::registered_commands() const {
    std::vector<std::string> names;
    names.reserve(factories_.size());
    for (auto& [k, v] : factories_) {
        names.push_back(k);
    }
    return names;
}

bool CommandRegistry::has(std::string_view name) const {
    return factories_.find(std::string(name)) != factories_.end();
}

} // namespace hola::automation
