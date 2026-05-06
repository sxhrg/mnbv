// hola/automation/command.h - Command system for undo/redo and scripting
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/stable_id.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>

namespace hola::automation {

using namespace hola;

// A command that can be executed, undone, and serialized
class Command {
public:
    virtual ~Command() = default;

    virtual std::string name() const = 0;
    virtual std::string description() const { return name(); }

    virtual Result<void> execute() = 0;
    virtual Result<void> undo() = 0;

    // Can this command be merged with the previous one? (e.g., typing characters)
    virtual bool can_merge(const Command& /*other*/) const { return false; }
    virtual void merge(const Command& /*other*/) {}

    // Timestamp
    i64 timestamp() const { return timestamp_; }
    void set_timestamp(i64 ts) { timestamp_ = ts; }

private:
    i64 timestamp_ = 0;
};

using CommandPtr = std::unique_ptr<Command>;

// Lambda-based command for simple cases
class LambdaCommand : public Command {
public:
    LambdaCommand(std::string name,
                  std::function<Result<void>()> execute_fn,
                  std::function<Result<void>()> undo_fn);

    std::string name() const override { return name_; }
    Result<void> execute() override { return execute_fn_(); }
    Result<void> undo() override { return undo_fn_(); }

private:
    std::string name_;
    std::function<Result<void>()> execute_fn_;
    std::function<Result<void>()> undo_fn_;
};

// Command history with undo/redo
class CommandHistory {
public:
    explicit CommandHistory(i32 max_size = 1000);

    Result<void> execute(CommandPtr cmd);
    Result<void> undo();
    Result<void> redo();

    bool can_undo() const;
    bool can_redo() const;

    const Command* last_command() const;
    std::string undo_description() const;
    std::string redo_description() const;

    i32 undo_count() const;
    i32 redo_count() const;

    void clear();

    // Get history for display
    struct HistoryEntry {
        std::string name;
        std::string description;
        i64 timestamp;
    };
    std::vector<HistoryEntry> history() const;

private:
    std::vector<CommandPtr> undo_stack_;
    std::vector<CommandPtr> redo_stack_;
    i32 max_size_;
};

// Command registry - maps command names to factory functions
class CommandRegistry {
public:
    static CommandRegistry& instance();

    using Factory = std::function<CommandPtr()>;

    void register_command(std::string name, Factory factory);
    CommandPtr create(std::string_view name) const;
    std::vector<std::string> registered_commands() const;
    bool has(std::string_view name) const;

private:
    CommandRegistry() = default;
    std::unordered_map<std::string, Factory> factories_;
};

} // namespace hola::automation
