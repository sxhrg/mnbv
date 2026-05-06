// hola/editing/edit_history.cpp - Edit history implementation
#include "hola/editing/edit_history.h"

#include <chrono>
#include <algorithm>

namespace hola {
namespace {

class HistoryAnnotationCommand final : public automation::Command {
public:
    HistoryAnnotationCommand(std::string action_name, std::string description)
        : action_name_(std::move(action_name))
        , description_(std::move(description)) {}

    std::string name() const override { return action_name_; }
    std::string description() const override {
        return description_.empty() ? action_name_ : description_;
    }

    Result<void> execute() override { return {}; }
    Result<void> undo() override { return {}; }

private:
    std::string action_name_;
    std::string description_;
};

} // namespace

EditHistory::EditHistory(i32 max_entries)
    : max_entries_(std::max<i32>(1, max_entries))
    , command_history_(max_entries_)
{
}

Result<void> EditHistory::execute(automation::CommandPtr command,
                                  std::shared_ptr<img::Image> thumbnail) {
    if (!command) {
        return Status::invalid_argument("Edit history command cannot be null",
                                        "edit_history");
    }

    if (command->timestamp() == 0) {
        command->set_timestamp(current_timestamp_ms());
    }
    automation::Command* executed_command = command.get();
    HOLA_TRY(command_history_.execute(std::move(command)));
    truncate_future_entries();

    Entry entry;
    entry.action_name = executed_command->name();
    entry.description = executed_command->description();
    entry.timestamp = executed_command->timestamp();
    entry.thumbnail = std::move(thumbnail);
    append_entry(std::move(entry));
    return {};
}

void EditHistory::record(std::string action_name, std::string description,
                         std::shared_ptr<img::Image> thumbnail) {
    auto annotation = std::make_unique<HistoryAnnotationCommand>(std::move(action_name),
                                                                 std::move(description));
    (void)execute(std::move(annotation), std::move(thumbnail));
}

Result<void> EditHistory::undo() {
    const i32 previous_index = current_;
    HOLA_TRY(command_history_.undo());
    current_ = command_history_.undo_count() - 1;
    emit_index_changed_if_needed(previous_index);
    return {};
}

Result<void> EditHistory::redo() {
    const i32 previous_index = current_;
    HOLA_TRY(command_history_.redo());
    current_ = command_history_.undo_count() - 1;
    emit_index_changed_if_needed(previous_index);
    return {};
}

bool EditHistory::can_undo() const {
    return command_history_.can_undo();
}

bool EditHistory::can_redo() const {
    return command_history_.can_redo();
}

std::vector<HistorySnapshot> EditHistory::snapshots() const {
    std::vector<HistorySnapshot> result;
    result.reserve(entries_.size());
    for (i32 i = 0; i < static_cast<i32>(entries_.size()); ++i) {
        const auto& e = entries_[static_cast<size_t>(i)];
        HistorySnapshot snap;
        snap.action_name = e.action_name;
        snap.description = e.description;
        snap.timestamp = e.timestamp;
        snap.thumbnail = e.thumbnail;
        snap.index = i;
        result.push_back(std::move(snap));
    }
    return result;
}

Result<void> EditHistory::goto_snapshot(i32 index) {
    if (index < -1 || index >= static_cast<i32>(entries_.size())) {
        return Status::invalid_argument("Snapshot index out of range", "edit_history");
    }

    while (current_ > index) {
        HOLA_TRY(undo());
    }
    while (current_ < index) {
        HOLA_TRY(redo());
    }
    return {};
}

void EditHistory::clear() {
    const i32 previous_index = current_;
    command_history_.clear();
    entries_.clear();
    current_ = -1;
    emit_index_changed_if_needed(previous_index);
}

void EditHistory::truncate_future_entries() {
    if (current_ + 1 < static_cast<i32>(entries_.size())) {
        entries_.erase(entries_.begin() + (current_ + 1), entries_.end());
    }
}

void EditHistory::append_entry(Entry entry) {
    if (static_cast<i32>(entries_.size()) >= max_entries_) {
        entries_.erase(entries_.begin());
        if (current_ >= 0) {
            --current_;
        }
    }

    const i32 previous_index = current_;
    entries_.push_back(std::move(entry));
    current_ = static_cast<i32>(entries_.size()) - 1;
    emit_index_changed_if_needed(previous_index);
}

void EditHistory::emit_index_changed_if_needed(i32 previous_index) {
    if (current_ != previous_index) {
        on_index_changed.emit(current_);
    }
}

i64 EditHistory::current_timestamp_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

} // namespace hola
