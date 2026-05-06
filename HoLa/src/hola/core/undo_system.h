#pragma once
// hola/core/undo_system.h - 撤销/重做系统
// 对标 Premiere/Resolve/AE 撤销系统：
// - 命令模式（Command Pattern）
// - 无限撤销/重做
// - 复合命令（事务）
// - 命令合并
// - 撤销历史

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>

#include "hola/core/types.h"
#include "hola/core/stable_id.h"
#include "hola/core/signal.h"

namespace hola {

// ============================================================================
// UndoCommand - 抽象基类
// ============================================================================
class UndoCommand {
public:
    UndoCommand() = default;
    virtual ~UndoCommand() = default;

    virtual void execute() = 0;
    virtual void undo() = 0;
    virtual void redo() { execute(); }

    virtual std::string description() const = 0;
    virtual i32 id() const { return -1; }
    virtual bool merge_with(UndoCommand* other) { (void)other; return false; }

    i64 timestamp() const { return timestamp_; }
    void set_timestamp(i64 ts) { timestamp_ = ts; }

protected:
    i64 timestamp_ = 0;
};

// ============================================================================
// PropertyChangeCommand - 属性变更命令
// ============================================================================
class PropertyChangeCommand : public UndoCommand {
public:
    PropertyChangeCommand(const std::string& target_id,
                          const std::string& property_name,
                          const std::string& old_value,
                          const std::string& new_value);

    void execute() override;
    void undo() override;
    void redo() override;
    std::string description() const override;
    i32 id() const override { return 1; }
    bool merge_with(UndoCommand* other) override;

    const std::string& target_id() const { return target_id_; }
    const std::string& property_name() const { return property_name_; }
    const std::string& old_value() const { return old_value_; }
    const std::string& new_value() const { return new_value_; }

private:
    std::string target_id_;
    std::string property_name_;
    std::string old_value_;
    std::string new_value_;
};

// ============================================================================
// ClipAddCommand - 添加片段命令
// ============================================================================
class ClipAddCommand : public UndoCommand {
public:
    ClipAddCommand(const std::string& track_id,
                   const std::string& clip_id,
                   i64 position,
                   const std::string& clip_data);

    void execute() override;
    void undo() override;
    std::string description() const override;
    i32 id() const override { return 2; }

    const std::string& track_id() const { return track_id_; }
    const std::string& clip_id() const { return clip_id_; }
    i64 position() const { return position_; }

private:
    std::string track_id_;
    std::string clip_id_;
    i64 position_;
    std::string clip_data_;
};

// ============================================================================
// ClipRemoveCommand - 移除片段命令
// ============================================================================
class ClipRemoveCommand : public UndoCommand {
public:
    ClipRemoveCommand(const std::string& track_id,
                      const std::string& clip_id,
                      i64 position,
                      const std::string& clip_data);

    void execute() override;
    void undo() override;
    std::string description() const override;
    i32 id() const override { return 3; }

    const std::string& track_id() const { return track_id_; }
    const std::string& clip_id() const { return clip_id_; }
    i64 position() const { return position_; }

private:
    std::string track_id_;
    std::string clip_id_;
    i64 position_;
    std::string clip_data_;
};

// ============================================================================
// ClipMoveCommand - 移动片段命令
// ============================================================================
class ClipMoveCommand : public UndoCommand {
public:
    ClipMoveCommand(const std::string& clip_id,
                    const std::string& old_track,
                    i64 old_pos,
                    const std::string& new_track,
                    i64 new_pos);

    void execute() override;
    void undo() override;
    std::string description() const override;
    i32 id() const override { return 4; }
    bool merge_with(UndoCommand* other) override;

    const std::string& clip_id() const { return clip_id_; }

private:
    std::string clip_id_;
    std::string old_track_;
    i64 old_pos_;
    std::string new_track_;
    i64 new_pos_;
};

// ============================================================================
// ClipTrimCommand - 裁剪片段命令
// ============================================================================
class ClipTrimCommand : public UndoCommand {
public:
    ClipTrimCommand(const std::string& clip_id,
                    i64 old_in, i64 old_out,
                    i64 new_in, i64 new_out);

    void execute() override;
    void undo() override;
    std::string description() const override;
    i32 id() const override { return 5; }
    bool merge_with(UndoCommand* other) override;

    const std::string& clip_id() const { return clip_id_; }

private:
    std::string clip_id_;
    i64 old_in_;
    i64 old_out_;
    i64 new_in_;
    i64 new_out_;
};

// ============================================================================
// NodeConnectCommand - 节点连接命令
// ============================================================================
class NodeConnectCommand : public UndoCommand {
public:
    NodeConnectCommand(const StableId& src_node_id,
                       const std::string& src_port,
                       const StableId& dst_node_id,
                       const std::string& dst_port,
                       bool was_connect);

    void execute() override;
    void undo() override;
    std::string description() const override;
    i32 id() const override { return 6; }

private:
    StableId src_node_id_;
    std::string src_port_;
    StableId dst_node_id_;
    std::string dst_port_;
    bool was_connect_;
};

// ============================================================================
// NodeParamCommand - 节点参数变更命令
// ============================================================================
class NodeParamCommand : public UndoCommand {
public:
    NodeParamCommand(const StableId& node_id,
                     const std::string& param_name,
                     const std::string& old_val,
                     const std::string& new_val);

    void execute() override;
    void undo() override;
    std::string description() const override;
    i32 id() const override { return 7; }
    bool merge_with(UndoCommand* other) override;

    const StableId& node_id() const { return node_id_; }
    const std::string& param_name() const { return param_name_; }

private:
    StableId node_id_;
    std::string param_name_;
    std::string old_val_;
    std::string new_val_;
};

// ============================================================================
// CompoundCommand - 复合命令（事务）
// ============================================================================
class CompoundCommand : public UndoCommand {
public:
    explicit CompoundCommand(const std::string& desc);

    void execute() override;
    void undo() override;
    void redo() override;
    std::string description() const override;

    void add_command(std::unique_ptr<UndoCommand> cmd);
    i32 command_count() const { return static_cast<i32>(commands_.size()); }
    bool is_empty() const { return commands_.empty(); }

private:
    std::string desc_;
    std::vector<std::unique_ptr<UndoCommand>> commands_;
};

// ============================================================================
// UndoStack - 撤销栈
// ============================================================================
class UndoStack {
public:
    UndoStack();
    ~UndoStack();

    void push(std::unique_ptr<UndoCommand> cmd);
    void undo();
    void redo();

    bool can_undo() const;
    bool can_redo() const;

    std::string undo_text() const;
    std::string redo_text() const;

    void clear();

    i32 max_depth() const { return max_depth_; }
    void set_max_depth(i32 depth) { max_depth_ = depth; }

    void begin_compound(const std::string& description);
    void end_compound();
    bool is_in_compound() const { return compound_depth_ > 0; }

    bool is_clean() const { return current_index_ == clean_index_; }
    void set_clean();

    i32 count() const { return static_cast<i32>(commands_.size()); }
    i32 current_index() const { return current_index_; }

    const UndoCommand* command(i32 index) const;

    Signal<> on_state_changed;

private:
    void trim_to_max_depth();
    bool try_merge_command(UndoCommand* cmd);
    i64 current_time_ms() const;

    std::vector<std::unique_ptr<UndoCommand>> commands_;
    i32 current_index_ = 0;
    i32 max_depth_ = 500;
    i32 clean_index_ = 0;
    i32 compound_depth_ = 0;
    std::unique_ptr<CompoundCommand> active_compound_;
};

// ============================================================================
// UndoHistory - 撤销历史（用于UI展示）
// ============================================================================
class UndoHistory {
public:
    struct Entry {
        i32 index;
        std::string description;
        i64 timestamp;
    };

    explicit UndoHistory(UndoStack* stack);

    std::vector<Entry> entries() const;
    i32 current_index() const;
    void go_to(i32 index);

private:
    UndoStack* stack_;
};

// ============================================================================
// UndoManager - 全局撤销管理器
// ============================================================================
class UndoManager {
public:
    UndoManager();
    ~UndoManager();

    void register_stack(const std::string& id, std::unique_ptr<UndoStack> stack);
    void remove_stack(const std::string& id);

    UndoStack* active_stack() const;
    void set_active_stack(const std::string& id);
    const std::string& active_id() const { return active_id_; }

    UndoStack* get_stack(const std::string& id) const;
    std::vector<std::string> stack_ids() const;

    void global_undo();
    void global_redo();

private:
    std::map<std::string, std::unique_ptr<UndoStack>> stacks_;
    std::string active_id_;
};

} // namespace hola
