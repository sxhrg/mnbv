// hola/core/undo_system.cpp - 撤销/重做系统实现

#include "hola/core/undo_system.h"
#include <chrono>
#include <algorithm>
#include <cassert>

namespace hola {

// ============================================================================
// PropertyChangeCommand
// ============================================================================
PropertyChangeCommand::PropertyChangeCommand(const std::string& target_id,
                                             const std::string& property_name,
                                             const std::string& old_value,
                                             const std::string& new_value)
    : target_id_(target_id)
    , property_name_(property_name)
    , old_value_(old_value)
    , new_value_(new_value)
{}

void PropertyChangeCommand::execute() {
    // 实际应用中通过属性系统设置值
    // property_system->set(target_id_, property_name_, new_value_);
}

void PropertyChangeCommand::undo() {
    // property_system->set(target_id_, property_name_, old_value_);
}

void PropertyChangeCommand::redo() {
    execute();
}

std::string PropertyChangeCommand::description() const {
    return "Change " + property_name_ + " on " + target_id_;
}

bool PropertyChangeCommand::merge_with(UndoCommand* other) {
    auto* cmd = dynamic_cast<PropertyChangeCommand*>(other);
    if (!cmd) return false;
    if (cmd->target_id_ != target_id_ || cmd->property_name_ != property_name_) return false;
    // 合并: 保留旧值，更新新值
    new_value_ = cmd->new_value_;
    return true;
}

// ============================================================================
// ClipAddCommand
// ============================================================================
ClipAddCommand::ClipAddCommand(const std::string& track_id,
                               const std::string& clip_id,
                               i64 position,
                               const std::string& clip_data)
    : track_id_(track_id)
    , clip_id_(clip_id)
    , position_(position)
    , clip_data_(clip_data)
{}

void ClipAddCommand::execute() {
    // timeline->add_clip(track_id_, clip_id_, position_, clip_data_);
}

void ClipAddCommand::undo() {
    // timeline->remove_clip(track_id_, clip_id_);
}

std::string ClipAddCommand::description() const {
    return "Add clip " + clip_id_;
}

// ============================================================================
// ClipRemoveCommand
// ============================================================================
ClipRemoveCommand::ClipRemoveCommand(const std::string& track_id,
                                     const std::string& clip_id,
                                     i64 position,
                                     const std::string& clip_data)
    : track_id_(track_id)
    , clip_id_(clip_id)
    , position_(position)
    , clip_data_(clip_data)
{}

void ClipRemoveCommand::execute() {
    // timeline->remove_clip(track_id_, clip_id_);
}

void ClipRemoveCommand::undo() {
    // timeline->add_clip(track_id_, clip_id_, position_, clip_data_);
}

std::string ClipRemoveCommand::description() const {
    return "Remove clip " + clip_id_;
}

// ============================================================================
// ClipMoveCommand
// ============================================================================
ClipMoveCommand::ClipMoveCommand(const std::string& clip_id,
                                 const std::string& old_track,
                                 i64 old_pos,
                                 const std::string& new_track,
                                 i64 new_pos)
    : clip_id_(clip_id)
    , old_track_(old_track)
    , old_pos_(old_pos)
    , new_track_(new_track)
    , new_pos_(new_pos)
{}

void ClipMoveCommand::execute() {
    // timeline->move_clip(clip_id_, new_track_, new_pos_);
}

void ClipMoveCommand::undo() {
    // timeline->move_clip(clip_id_, old_track_, old_pos_);
}

std::string ClipMoveCommand::description() const {
    return "Move clip " + clip_id_;
}

bool ClipMoveCommand::merge_with(UndoCommand* other) {
    auto* cmd = dynamic_cast<ClipMoveCommand*>(other);
    if (!cmd) return false;
    if (cmd->clip_id_ != clip_id_) return false;
    new_track_ = cmd->new_track_;
    new_pos_ = cmd->new_pos_;
    return true;
}

// ============================================================================
// ClipTrimCommand
// ============================================================================
ClipTrimCommand::ClipTrimCommand(const std::string& clip_id,
                                 i64 old_in, i64 old_out,
                                 i64 new_in, i64 new_out)
    : clip_id_(clip_id)
    , old_in_(old_in)
    , old_out_(old_out)
    , new_in_(new_in)
    , new_out_(new_out)
{}

void ClipTrimCommand::execute() {
    // timeline->trim_clip(clip_id_, new_in_, new_out_);
}

void ClipTrimCommand::undo() {
    // timeline->trim_clip(clip_id_, old_in_, old_out_);
}

std::string ClipTrimCommand::description() const {
    return "Trim clip " + clip_id_;
}

bool ClipTrimCommand::merge_with(UndoCommand* other) {
    auto* cmd = dynamic_cast<ClipTrimCommand*>(other);
    if (!cmd) return false;
    if (cmd->clip_id_ != clip_id_) return false;
    new_in_ = cmd->new_in_;
    new_out_ = cmd->new_out_;
    return true;
}

// ============================================================================
// NodeConnectCommand
// ============================================================================
NodeConnectCommand::NodeConnectCommand(const StableId& src_node_id,
                                       const std::string& src_port,
                                       const StableId& dst_node_id,
                                       const std::string& dst_port,
                                       bool was_connect)
    : src_node_id_(src_node_id)
    , src_port_(src_port)
    , dst_node_id_(dst_node_id)
    , dst_port_(dst_port)
    , was_connect_(was_connect)
{}

void NodeConnectCommand::execute() {
    if (was_connect_) {
        // node_graph->connect(src_node_, src_port_, dst_node_, dst_port_);
    } else {
        // node_graph->disconnect(src_node_, src_port_, dst_node_, dst_port_);
    }
}

void NodeConnectCommand::undo() {
    if (was_connect_) {
        // node_graph->disconnect(src_node_, src_port_, dst_node_, dst_port_);
    } else {
        // node_graph->connect(src_node_, src_port_, dst_node_, dst_port_);
    }
}

std::string NodeConnectCommand::description() const {
    return was_connect_ ? "Connect nodes" : "Disconnect nodes";
}

// ============================================================================
// NodeParamCommand
// ============================================================================
NodeParamCommand::NodeParamCommand(const StableId& node_id,
                                   const std::string& param_name,
                                   const std::string& old_val,
                                   const std::string& new_val)
    : node_id_(node_id)
    , param_name_(param_name)
    , old_val_(old_val)
    , new_val_(new_val)
{}

void NodeParamCommand::execute() {
    // node_graph->set_param(node_id_, param_name_, new_val_);
}

void NodeParamCommand::undo() {
    // node_graph->set_param(node_id_, param_name_, old_val_);
}

std::string NodeParamCommand::description() const {
    return "Change " + param_name_ + " on node " + node_id_.to_string();
}

bool NodeParamCommand::merge_with(UndoCommand* other) {
    auto* cmd = dynamic_cast<NodeParamCommand*>(other);
    if (!cmd) return false;
    if (cmd->node_id_ != node_id_ || cmd->param_name_ != param_name_) return false;
    new_val_ = cmd->new_val_;
    return true;
}

// ============================================================================
// CompoundCommand
// ============================================================================
CompoundCommand::CompoundCommand(const std::string& desc)
    : desc_(desc)
{}

void CompoundCommand::execute() {
    for (auto& cmd : commands_) {
        cmd->execute();
    }
}

void CompoundCommand::undo() {
    // 反序撤销
    for (auto it = commands_.rbegin(); it != commands_.rend(); ++it) {
        (*it)->undo();
    }
}

void CompoundCommand::redo() {
    for (auto& cmd : commands_) {
        cmd->redo();
    }
}

std::string CompoundCommand::description() const {
    return desc_;
}

void CompoundCommand::add_command(std::unique_ptr<UndoCommand> cmd) {
    commands_.push_back(std::move(cmd));
}

// ============================================================================
// UndoStack
// ============================================================================
UndoStack::UndoStack() = default;
UndoStack::~UndoStack() = default;

void UndoStack::push(std::unique_ptr<UndoCommand> cmd) {
    if (!cmd) return;

    cmd->set_timestamp(current_time_ms());

    // 如果在复合命令中，添加到复合命令
    if (compound_depth_ > 0 && active_compound_) {
        active_compound_->add_command(std::move(cmd));
        return;
    }

    // 尝试合并
    if (try_merge_command(cmd.get())) {
        on_state_changed.emit();
        return;
    }

    // 清除当前位置之后的命令（新分支）
    if (current_index_ < static_cast<i32>(commands_.size())) {
        commands_.erase(commands_.begin() + current_index_, commands_.end());
    }

    cmd->execute();
    commands_.push_back(std::move(cmd));
    current_index_ = static_cast<i32>(commands_.size());

    trim_to_max_depth();
    on_state_changed.emit();
}

void UndoStack::undo() {
    if (!can_undo()) return;
    --current_index_;
    commands_[current_index_]->undo();
    on_state_changed.emit();
}

void UndoStack::redo() {
    if (!can_redo()) return;
    commands_[current_index_]->redo();
    ++current_index_;
    on_state_changed.emit();
}

bool UndoStack::can_undo() const {
    return current_index_ > 0;
}

bool UndoStack::can_redo() const {
    return current_index_ < static_cast<i32>(commands_.size());
}

std::string UndoStack::undo_text() const {
    if (!can_undo()) return {};
    return commands_[current_index_ - 1]->description();
}

std::string UndoStack::redo_text() const {
    if (!can_redo()) return {};
    return commands_[current_index_]->description();
}

void UndoStack::clear() {
    commands_.clear();
    current_index_ = 0;
    clean_index_ = 0;
    on_state_changed.emit();
}

void UndoStack::begin_compound(const std::string& description) {
    if (compound_depth_ == 0) {
        active_compound_ = std::make_unique<CompoundCommand>(description);
    }
    ++compound_depth_;
}

void UndoStack::end_compound() {
    assert(compound_depth_ > 0);
    --compound_depth_;
    if (compound_depth_ == 0 && active_compound_ && !active_compound_->is_empty()) {
        auto compound = std::move(active_compound_);
        // 清除当前位置之后的命令
        if (current_index_ < static_cast<i32>(commands_.size())) {
            commands_.erase(commands_.begin() + current_index_, commands_.end());
        }
        commands_.push_back(std::move(compound));
        current_index_ = static_cast<i32>(commands_.size());
        trim_to_max_depth();
        on_state_changed.emit();
    } else {
        active_compound_.reset();
    }
}

void UndoStack::set_clean() {
    clean_index_ = current_index_;
}

const UndoCommand* UndoStack::command(i32 index) const {
    if (index < 0 || index >= static_cast<i32>(commands_.size())) return nullptr;
    return commands_[index].get();
}

void UndoStack::trim_to_max_depth() {
    while (static_cast<i32>(commands_.size()) > max_depth_ && max_depth_ > 0) {
        commands_.erase(commands_.begin());
        --current_index_;
        if (clean_index_ > 0) --clean_index_;
    }
}

bool UndoStack::try_merge_command(UndoCommand* cmd) {
    if (current_index_ == 0) return false;
    auto* last = commands_[current_index_ - 1].get();
    if (last->id() < 0 || last->id() != cmd->id()) return false;
    // 时间窗口: 500ms内可合并
    if (cmd->timestamp() - last->timestamp() > 500) return false;
    return last->merge_with(cmd);
}

i64 UndoStack::current_time_ms() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

// ============================================================================
// UndoHistory
// ============================================================================
UndoHistory::UndoHistory(UndoStack* stack)
    : stack_(stack)
{}

std::vector<UndoHistory::Entry> UndoHistory::entries() const {
    std::vector<Entry> result;
    for (i32 i = 0; i < stack_->count(); ++i) {
        auto* cmd = stack_->command(i);
        if (cmd) {
            result.push_back({i, cmd->description(), cmd->timestamp()});
        }
    }
    return result;
}

i32 UndoHistory::current_index() const {
    return stack_->current_index();
}

void UndoHistory::go_to(i32 index) {
    while (stack_->current_index() > index && stack_->can_undo()) {
        stack_->undo();
    }
    while (stack_->current_index() < index && stack_->can_redo()) {
        stack_->redo();
    }
}

// ============================================================================
// UndoManager
// ============================================================================
UndoManager::UndoManager() = default;
UndoManager::~UndoManager() = default;

void UndoManager::register_stack(const std::string& id, std::unique_ptr<UndoStack> stack) {
    stacks_[id] = std::move(stack);
    if (active_id_.empty()) {
        active_id_ = id;
    }
}

void UndoManager::remove_stack(const std::string& id) {
    stacks_.erase(id);
    if (active_id_ == id) {
        active_id_ = stacks_.empty() ? std::string{} : stacks_.begin()->first;
    }
}

UndoStack* UndoManager::active_stack() const {
    return get_stack(active_id_);
}

void UndoManager::set_active_stack(const std::string& id) {
    if (stacks_.count(id)) {
        active_id_ = id;
    }
}

UndoStack* UndoManager::get_stack(const std::string& id) const {
    auto it = stacks_.find(id);
    return it != stacks_.end() ? it->second.get() : nullptr;
}

std::vector<std::string> UndoManager::stack_ids() const {
    std::vector<std::string> ids;
    ids.reserve(stacks_.size());
    for (auto& [id, _] : stacks_) {
        ids.push_back(id);
    }
    return ids;
}

void UndoManager::global_undo() {
    if (auto* stack = active_stack()) {
        stack->undo();
    }
}

void UndoManager::global_redo() {
    if (auto* stack = active_stack()) {
        stack->redo();
    }
}

} // namespace hola
