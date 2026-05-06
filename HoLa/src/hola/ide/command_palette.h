// hola/ide/command_palette.h - 命令面板与快捷操作
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"

#include <functional>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace hola::ide {

class Editor;

// ---- CommandId ----
struct CommandIdTag {};
using CommandId = hola::TypedId<CommandIdTag>;

// ---- CommandCategory ----
enum class CommandCategory : i32 {
    File      = 0,
    Edit      = 1,
    View      = 2,
    Navigate  = 3,
    Run       = 4,
    Debug     = 5,
    Terminal  = 6,
    Help      = 7,
    Extension = 8,
    Custom    = 9,
};

// ---- Command (冻结对象) ----
struct Command {
    using Handler = std::function<Result<void>()>;

    CommandId       id;
    std::string     name;          // 内部名如 "file.save"
    std::string     display_name;  // 显示名如 "Save File"
    std::string     description;
    CommandCategory category  = CommandCategory::Custom;
    bool            enabled   = true;
    std::string     icon_name;
    Handler         handler;       // 不序列化

    Status serialize(JsonWriter& w) const;
    static Result<Command> deserialize(JsonReader& r);
};

// ---- KeyModifier ----
enum class KeyModifier : u32 {
    None  = 0,
    Ctrl  = 1,
    Shift = 2,
    Alt   = 4,
    Super = 8,
};

inline KeyModifier operator|(KeyModifier a, KeyModifier b) {
    return static_cast<KeyModifier>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline KeyModifier operator&(KeyModifier a, KeyModifier b) {
    return static_cast<KeyModifier>(static_cast<u32>(a) & static_cast<u32>(b));
}

// ---- KeyBinding ----
struct KeyBinding {
    std::string  command_name;
    KeyModifier  modifiers = KeyModifier::None;
    std::string  key;      // 键名如 "S", "Z", "F5", "Enter", "Escape"
    std::string  context;  // 上下文条件，空表示全局

    std::string display_string() const;

    Status serialize(JsonWriter& w) const;
    static Result<KeyBinding> deserialize(JsonReader& r);
};

// ---- KeyConflict (冻结对象) ----
struct KeyConflict {
    std::string              key_combo;             // 如 "Ctrl+S"
    std::vector<std::string> conflicting_commands;  // 冲突的命令名列表
    std::string              resolution;            // 解决方案描述
    i64                      detected_at_us = 0;

    Status serialize(JsonWriter& w) const;
    static Result<KeyConflict> deserialize(JsonReader& r);
};

// ---- CommandInvocation (调用记录，冻结对象) ----
struct CommandInvocation {
    std::string command_name;
    std::string trigger_source;  // "keybinding", "palette", "menu", "api"
    i64         invoked_at_us = 0;
    i64         duration_us   = 0;
    bool        success       = false;
    std::string error_message;

    Status serialize(JsonWriter& w) const;
    static Result<CommandInvocation> deserialize(JsonReader& r);
};

// ---- CommandPalette ----
class CommandPalette {
public:
    CommandPalette() = default;

    // 命令注册
    Result<void> register_command(Command cmd);
    Result<void> unregister_command(const std::string& name);
    Command*       find_command(const std::string& name);
    const Command* find_command(const std::string& name) const;

    // 搜索
    std::vector<const Command*> search_commands(const std::string& query) const;
    std::vector<const Command*> commands_in_category(CommandCategory cat) const;

    // 快捷键
    Result<void>       bind_key(KeyBinding binding);
    Result<void>       unbind_key(const std::string& command_name);
    const KeyBinding*  find_binding(const std::string& command_name) const;
    const KeyBinding*  find_binding_for_input(std::string_view key,
                                              KeyModifier modifiers,
                                              std::string_view context = {}) const;
    std::vector<KeyConflict> detect_conflicts() const;

    // 执行
    Result<void> execute_command(const std::string& name,
                                 const std::string& trigger_source = "api");
    Result<void> execute_key_binding(std::string_view key,
                                     KeyModifier modifiers,
                                     std::string_view context = {},
                                     const std::string& trigger_source = "keybinding");

    // 统计
    u32 command_count() const;
    u32 binding_count() const;
    const std::vector<CommandInvocation>& invocation_log() const;

    // 序列化
    Status serialize(JsonWriter& w) const;
    static Result<CommandPalette> deserialize(JsonReader& r);

private:
    std::vector<Command>           commands_;
    std::vector<KeyBinding>        bindings_;
    std::vector<KeyConflict>       conflicts_;
    std::vector<CommandInvocation> invocation_log_;
    u32                            max_log_entries_ = 1000;
};

class EditorCommandContextHost {
public:
    EditorCommandContextHost();

    Result<void> attach_editor(std::string_view binding_key, Editor* editor);
    Result<void> take_over_panel(std::string_view binding_key, std::string_view panel_host);
    Result<void> rebind_editor(std::string_view old_binding_key, std::string_view new_binding_key);
    Result<void> remove_editor(std::string_view binding_key);

    Editor* current_command_target();
    const Editor* current_command_target() const;
    std::string_view current_command_context() const { return active_binding_key_; }
    std::string_view active_panel_host() const { return active_panel_host_; }

    Result<void> execute_command(std::string_view name,
                                 std::string_view context = {},
                                 const std::string& trigger_source = "api");
    Result<void> dispatch_key(std::string_view key,
                              KeyModifier modifiers,
                              std::string_view context = {},
                              const std::string& trigger_source = "keybinding");

    const CommandPalette& palette() const { return palette_; }

private:
    struct TargetEntry {
        std::string binding_key;
        Editor* editor = nullptr;
    };

    Result<void> refresh_active_bindings();
    Editor* find_editor(std::string_view binding_key) const;
    Editor* active_editor() const;
    static std::string default_save_path(const Editor& editor);
    void clear_active_context();

    CommandPalette palette_;
    std::vector<TargetEntry> targets_;
    std::string active_binding_key_;
    std::string active_panel_host_;
};

} // namespace hola::ide
