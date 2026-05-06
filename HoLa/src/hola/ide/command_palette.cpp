// hola/ide/command_palette.cpp
#include "hola/ide/command_palette.h"
#include "hola/ide/editor.h"
#include "hola/core/logger.h"
#include <chrono>
#include <cctype>

namespace hola::ide {

static i64 now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

static std::string to_lower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

static const char* category_name(CommandCategory cat) {
    switch (cat) {
        case CommandCategory::File:      return "File";
        case CommandCategory::Edit:      return "Edit";
        case CommandCategory::View:      return "View";
        case CommandCategory::Navigate:  return "Navigate";
        case CommandCategory::Run:       return "Run";
        case CommandCategory::Debug:     return "Debug";
        case CommandCategory::Terminal:  return "Terminal";
        case CommandCategory::Help:      return "Help";
        case CommandCategory::Extension: return "Extension";
        default:                         return "Custom";
    }
}

static CommandCategory category_from_string(std::string_view s) {
    if (s == "File")      return CommandCategory::File;
    if (s == "Edit")      return CommandCategory::Edit;
    if (s == "View")      return CommandCategory::View;
    if (s == "Navigate")  return CommandCategory::Navigate;
    if (s == "Run")       return CommandCategory::Run;
    if (s == "Debug")     return CommandCategory::Debug;
    if (s == "Terminal")  return CommandCategory::Terminal;
    if (s == "Help")      return CommandCategory::Help;
    if (s == "Extension") return CommandCategory::Extension;
    return CommandCategory::Custom;
}

// ---- Command ----

Status Command::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id", id.to_string());
    w.write("name", name);
    w.write("display_name", display_name);
    w.write("description", description);
    w.write("category", category_name(category));
    w.write("enabled", enabled);
    w.write("icon_name", icon_name);
    w.end_object();
    return {};
}

Result<Command> Command::deserialize(JsonReader& r) {
    if (r.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("Command: expected '{'");
    Command cmd;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("Command: expected key");
        std::string key{r.string_value()};
        auto vtok = r.next();
        if (key == "id") {
            if (vtok != JsonReader::Token::String)
                return Status::parse_error("Command.id: expected string");
            auto res = CommandId::parse(r.string_value());
            if (!res) return res.error();
            cmd.id = res.value();
        } else if (key == "name") {
            cmd.name = std::string{r.string_value()};
        } else if (key == "display_name") {
            cmd.display_name = std::string{r.string_value()};
        } else if (key == "description") {
            cmd.description = std::string{r.string_value()};
        } else if (key == "category") {
            cmd.category = category_from_string(r.string_value());
        } else if (key == "enabled") {
            if (vtok != JsonReader::Token::Bool)
                return Status::parse_error("Command.enabled: expected bool");
            cmd.enabled = r.bool_value();
        } else if (key == "icon_name") {
            cmd.icon_name = std::string{r.string_value()};
        } else {
            auto s = r.skip_value(); if (!s) return s.error();
        }
    }
    return cmd;
}

// ---- KeyBinding ----

std::string KeyBinding::display_string() const {
    std::string result;
    if (static_cast<u32>(modifiers & KeyModifier::Ctrl)  != 0) result += "Ctrl+";
    if (static_cast<u32>(modifiers & KeyModifier::Shift) != 0) result += "Shift+";
    if (static_cast<u32>(modifiers & KeyModifier::Alt)   != 0) result += "Alt+";
    if (static_cast<u32>(modifiers & KeyModifier::Super) != 0) result += "Super+";
    result += key;
    return result;
}

Status KeyBinding::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("command_name", command_name);
    w.write("modifiers", static_cast<i64>(static_cast<u32>(modifiers)));
    w.write("key", key);
    w.write("context", context);
    w.end_object();
    return {};
}

Result<KeyBinding> KeyBinding::deserialize(JsonReader& r) {
    if (r.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("KeyBinding: expected '{'");
    KeyBinding kb;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("KeyBinding: expected key");
        std::string key{r.string_value()};
        auto vtok = r.next();
        if (key == "command_name") {
            kb.command_name = std::string{r.string_value()};
        } else if (key == "modifiers") {
            if (vtok != JsonReader::Token::Number)
                return Status::parse_error("KeyBinding.modifiers: expected number");
            kb.modifiers = static_cast<KeyModifier>(static_cast<u32>(r.integer_value()));
        } else if (key == "key") {
            kb.key = std::string{r.string_value()};
        } else if (key == "context") {
            kb.context = std::string{r.string_value()};
        } else {
            auto s = r.skip_value(); if (!s) return s.error();
        }
    }
    return kb;
}

// ---- KeyConflict ----

Status KeyConflict::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("key_combo", key_combo);
    w.key("conflicting_commands");
    w.begin_array();
    for (const auto& c : conflicting_commands) w.value_string(c);
    w.end_array();
    w.write("resolution", resolution);
    w.write("detected_at_us", detected_at_us);
    w.end_object();
    return {};
}

Result<KeyConflict> KeyConflict::deserialize(JsonReader& r) {
    if (r.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("KeyConflict: expected '{'");
    KeyConflict kc;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("KeyConflict: expected key");
        std::string key{r.string_value()};
        auto vtok = r.next();
        if (key == "key_combo") {
            kc.key_combo = std::string{r.string_value()};
        } else if (key == "conflicting_commands") {
            if (vtok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("KeyConflict.conflicting_commands: expected '['");
            while (true) {
                auto at = r.next();
                if (at == JsonReader::Token::ArrayEnd) break;
                if (at != JsonReader::Token::String)
                    return Status::parse_error("KeyConflict.conflicting_commands: expected string");
                kc.conflicting_commands.push_back(std::string{r.string_value()});
            }
        } else if (key == "resolution") {
            kc.resolution = std::string{r.string_value()};
        } else if (key == "detected_at_us") {
            if (vtok != JsonReader::Token::Number)
                return Status::parse_error("KeyConflict.detected_at_us: expected number");
            kc.detected_at_us = r.integer_value();
        } else {
            auto s = r.skip_value(); if (!s) return s.error();
        }
    }
    return kc;
}

// ---- CommandInvocation ----

Status CommandInvocation::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("command_name", command_name);
    w.write("trigger_source", trigger_source);
    w.write("invoked_at_us", invoked_at_us);
    w.write("duration_us", duration_us);
    w.write("success", success);
    w.write("error_message", error_message);
    w.end_object();
    return {};
}

Result<CommandInvocation> CommandInvocation::deserialize(JsonReader& r) {
    if (r.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("CommandInvocation: expected '{'");
    CommandInvocation ci;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("CommandInvocation: expected key");
        std::string key{r.string_value()};
        auto vtok = r.next();
        if (key == "command_name") {
            ci.command_name = std::string{r.string_value()};
        } else if (key == "trigger_source") {
            ci.trigger_source = std::string{r.string_value()};
        } else if (key == "invoked_at_us") {
            if (vtok != JsonReader::Token::Number)
                return Status::parse_error("CommandInvocation.invoked_at_us: expected number");
            ci.invoked_at_us = r.integer_value();
        } else if (key == "duration_us") {
            if (vtok != JsonReader::Token::Number)
                return Status::parse_error("CommandInvocation.duration_us: expected number");
            ci.duration_us = r.integer_value();
        } else if (key == "success") {
            if (vtok != JsonReader::Token::Bool)
                return Status::parse_error("CommandInvocation.success: expected bool");
            ci.success = r.bool_value();
        } else if (key == "error_message") {
            ci.error_message = std::string{r.string_value()};
        } else {
            auto s = r.skip_value(); if (!s) return s.error();
        }
    }
    return ci;
}

// ---- CommandPalette ----

Result<void> CommandPalette::register_command(Command cmd) {
    if (cmd.name.empty())
        return Status::invalid_argument("command name must not be empty");
    if (find_command(cmd.name) != nullptr)
        return Status::invalid_argument("command already registered: " + cmd.name);
    if (cmd.id.is_nil())
        cmd.id = CommandId::generate();
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandPalette::unregister_command(const std::string& name) {
    auto it = std::find_if(commands_.begin(), commands_.end(),
        [&](const Command& c) { return c.name == name; });
    if (it == commands_.end())
        return Status::not_found("command not found: " + name);
    commands_.erase(it);
    bindings_.erase(std::remove_if(bindings_.begin(), bindings_.end(),
        [&](const KeyBinding& b) { return b.command_name == name; }), bindings_.end());
    return {};
}

Command* CommandPalette::find_command(const std::string& name) {
    for (auto& c : commands_)
        if (c.name == name) return &c;
    return nullptr;
}

const Command* CommandPalette::find_command(const std::string& name) const {
    for (const auto& c : commands_)
        if (c.name == name) return &c;
    return nullptr;
}

std::vector<const Command*> CommandPalette::search_commands(const std::string& query) const {
    std::vector<const Command*> results;
    if (query.empty()) {
        for (const auto& c : commands_) results.push_back(&c);
        return results;
    }
    const std::string q = to_lower(query);
    for (const auto& c : commands_) {
        if (to_lower(c.name).find(q) != std::string::npos ||
            to_lower(c.display_name).find(q) != std::string::npos)
            results.push_back(&c);
    }
    return results;
}

std::vector<const Command*> CommandPalette::commands_in_category(CommandCategory cat) const {
    std::vector<const Command*> results;
    for (const auto& c : commands_)
        if (c.category == cat) results.push_back(&c);
    return results;
}

Result<void> CommandPalette::bind_key(KeyBinding binding) {
    if (binding.command_name.empty())
        return Status::invalid_argument("binding command_name must not be empty");
    if (binding.key.empty())
        return Status::invalid_argument("binding key must not be empty");
    for (auto& b : bindings_) {
        if (b.command_name == binding.command_name) {
            b = std::move(binding);
            conflicts_ = detect_conflicts();
            return {};
        }
    }
    bindings_.push_back(std::move(binding));
    conflicts_ = detect_conflicts();
    return {};
}

Result<void> CommandPalette::unbind_key(const std::string& command_name) {
    auto it = std::find_if(bindings_.begin(), bindings_.end(),
        [&](const KeyBinding& b) { return b.command_name == command_name; });
    if (it == bindings_.end())
        return Status::not_found("no binding for command: " + command_name);
    bindings_.erase(it);
    conflicts_ = detect_conflicts();
    return {};
}

const KeyBinding* CommandPalette::find_binding(const std::string& command_name) const {
    for (const auto& b : bindings_)
        if (b.command_name == command_name) return &b;
    return nullptr;
}

const KeyBinding* CommandPalette::find_binding_for_input(std::string_view key,
                                                         KeyModifier modifiers,
                                                         std::string_view context) const {
    auto find_match = [&](std::string_view desired_context) -> const KeyBinding* {
        for (auto it = bindings_.rbegin(); it != bindings_.rend(); ++it) {
            if (it->key == key &&
                it->modifiers == modifiers &&
                it->context == desired_context) {
                return &(*it);
            }
        }
        return nullptr;
    };

    if (!context.empty()) {
        if (const auto* match = find_match(context); match != nullptr) {
            return match;
        }
    }
    return find_match({});
}

std::vector<KeyConflict> CommandPalette::detect_conflicts() const {
    std::vector<KeyConflict> result;
    for (size_t i = 0; i < bindings_.size(); ++i) {
        const auto& bi = bindings_[i];
        std::vector<std::string> conflicting;
        conflicting.push_back(bi.command_name);
        for (size_t j = i + 1; j < bindings_.size(); ++j) {
            const auto& bj = bindings_[j];
            if (bi.key == bj.key && bi.modifiers == bj.modifiers && bi.context == bj.context)
                conflicting.push_back(bj.command_name);
        }
        if (conflicting.size() > 1) {
            std::string combo = bi.display_string();
            bool already = false;
            for (const auto& kc : result)
                if (kc.key_combo == combo) { already = true; break; }
            if (!already) {
                KeyConflict kc;
                kc.key_combo = combo;
                kc.conflicting_commands = std::move(conflicting);
                kc.resolution = "Last registered binding takes precedence";
                kc.detected_at_us = now_us();
                result.push_back(std::move(kc));
            }
        }
    }
    return result;
}

Result<void> CommandPalette::execute_command(const std::string& name,
                                              const std::string& trigger_source) {
    const Command* cmd = find_command(name);
    if (!cmd)
        return Status::not_found("command not found: " + name);
    if (!cmd->enabled)
        return Status::failed_precondition("command is disabled: " + name);

    CommandInvocation inv;
    inv.command_name   = name;
    inv.trigger_source = trigger_source;
    inv.invoked_at_us  = now_us();

    Status exec_status;
    if (cmd->handler) {
        auto r = cmd->handler();
        if (!r.ok()) exec_status = r.error();
    }

    inv.duration_us   = now_us() - inv.invoked_at_us;
    inv.success       = exec_status.ok();
    inv.error_message = exec_status.ok() ? "" : exec_status.message();

    invocation_log_.push_back(std::move(inv));
    while (invocation_log_.size() > max_log_entries_)
        invocation_log_.erase(invocation_log_.begin());

    if (!exec_status.ok()) {
        HOLA_ERROR("CommandPalette: command '%s' failed: %s",
                   name.c_str(),
                   exec_status.message().c_str());
        return exec_status;
    }
    return {};
}

Result<void> CommandPalette::execute_key_binding(std::string_view key,
                                                 KeyModifier modifiers,
                                                 std::string_view context,
                                                 const std::string& trigger_source) {
    const auto* binding = find_binding_for_input(key, modifiers, context);
    if (binding == nullptr) {
        return Status::not_found("key binding not found");
    }
    return execute_command(binding->command_name,
                           trigger_source.empty() ? "keybinding" : trigger_source);
}

u32 CommandPalette::command_count() const { return static_cast<u32>(commands_.size()); }
u32 CommandPalette::binding_count() const { return static_cast<u32>(bindings_.size()); }
const std::vector<CommandInvocation>& CommandPalette::invocation_log() const { return invocation_log_; }

Status CommandPalette::serialize(JsonWriter& w) const {
    w.begin_object();
    w.key("commands");
    w.begin_array();
    for (const auto& c : commands_) { auto s = c.serialize(w); if (!s.ok()) return s; }
    w.end_array();
    w.key("bindings");
    w.begin_array();
    for (const auto& b : bindings_) { auto s = b.serialize(w); if (!s.ok()) return s; }
    w.end_array();
    w.key("conflicts");
    w.begin_array();
    for (const auto& kc : conflicts_) { auto s = kc.serialize(w); if (!s.ok()) return s; }
    w.end_array();
    w.key("invocation_log");
    w.begin_array();
    for (const auto& inv : invocation_log_) { auto s = inv.serialize(w); if (!s.ok()) return s; }
    w.end_array();
    w.write("max_log_entries", static_cast<i64>(max_log_entries_));
    w.end_object();
    return {};
}

Result<CommandPalette> CommandPalette::deserialize(JsonReader& r) {
    if (r.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("CommandPalette: expected {");
    CommandPalette cp;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("CommandPalette: expected key");
        std::string key{r.string_value()};
        auto vtok = r.next();
        if (key == "commands") {
            if (vtok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("commands: expected [");
            while (true) {
                auto pt = r.next();
                if (pt == JsonReader::Token::ArrayEnd) break;
                if (pt != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("commands[]: expected {");
                Command cmd;
                while (true) {
                    auto ft = r.next();
                    if (ft == JsonReader::Token::ObjectEnd) break;
                    if (ft != JsonReader::Token::Key) return Status::parse_error("Command: expected key");
                    std::string fk{r.string_value()}; r.next();
                    if (fk == "id") { auto res = CommandId::parse(r.string_value()); if (!res) return res.error(); cmd.id = res.value(); }
                    else if (fk == "name") { cmd.name = std::string{r.string_value()}; }
                    else if (fk == "display_name") { cmd.display_name = std::string{r.string_value()}; }
                    else if (fk == "description") { cmd.description = std::string{r.string_value()}; }
                    else if (fk == "category") { cmd.category = category_from_string(r.string_value()); }
                    else if (fk == "enabled") { cmd.enabled = r.bool_value(); }
                    else if (fk == "icon_name") { cmd.icon_name = std::string{r.string_value()}; }
                    else { auto s = r.skip_value(); if (!s) return s.error(); }
                }
                cp.commands_.push_back(std::move(cmd));
            }
        } else if (key == "bindings") {
            if (vtok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("bindings: expected [");
            while (true) {
                auto pt = r.next();
                if (pt == JsonReader::Token::ArrayEnd) break;
                if (pt != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("bindings[]: expected {");
                KeyBinding kb;
                while (true) {
                    auto ft = r.next();
                    if (ft == JsonReader::Token::ObjectEnd) break;
                    if (ft != JsonReader::Token::Key) return Status::parse_error("KeyBinding: expected key");
                    std::string fk{r.string_value()}; r.next();
                    if (fk == "command_name") { kb.command_name = std::string{r.string_value()}; }
                    else if (fk == "modifiers") { kb.modifiers = static_cast<KeyModifier>(static_cast<u32>(r.integer_value())); }
                    else if (fk == "key") { kb.key = std::string{r.string_value()}; }
                    else if (fk == "context") { kb.context = std::string{r.string_value()}; }
                    else { auto s = r.skip_value(); if (!s) return s.error(); }
                }
                cp.bindings_.push_back(std::move(kb));
            }
        } else if (key == "conflicts") {
            if (vtok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("conflicts: expected [");
            while (true) {
                auto pt = r.next();
                if (pt == JsonReader::Token::ArrayEnd) break;
                if (pt != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("conflicts[]: expected {");
                KeyConflict kc;
                while (true) {
                    auto ft = r.next();
                    if (ft == JsonReader::Token::ObjectEnd) break;
                    if (ft != JsonReader::Token::Key) return Status::parse_error("KeyConflict: expected key");
                    std::string fk{r.string_value()}; auto fv = r.next();
                    if (fk == "key_combo") { kc.key_combo = std::string{r.string_value()}; }
                    else if (fk == "conflicting_commands") {
                        if (fv != JsonReader::Token::ArrayBegin) return Status::parse_error("conflicting_commands: expected [");
                        while (true) { auto at = r.next(); if (at == JsonReader::Token::ArrayEnd) break; kc.conflicting_commands.push_back(std::string{r.string_value()}); }
                    }
                    else if (fk == "resolution") { kc.resolution = std::string{r.string_value()}; }
                    else if (fk == "detected_at_us") { kc.detected_at_us = r.integer_value(); }
                    else { auto s = r.skip_value(); if (!s) return s.error(); }
                }
                cp.conflicts_.push_back(std::move(kc));
            }
        } else if (key == "invocation_log") {
            if (vtok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("invocation_log: expected [");
            while (true) {
                auto pt = r.next();
                if (pt == JsonReader::Token::ArrayEnd) break;
                if (pt != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("invocation_log[]: expected {");
                CommandInvocation ci;
                while (true) {
                    auto ft = r.next();
                    if (ft == JsonReader::Token::ObjectEnd) break;
                    if (ft != JsonReader::Token::Key) return Status::parse_error("CommandInvocation: expected key");
                    std::string fk{r.string_value()}; r.next();
                    if (fk == "command_name") { ci.command_name = std::string{r.string_value()}; }
                    else if (fk == "trigger_source") { ci.trigger_source = std::string{r.string_value()}; }
                    else if (fk == "invoked_at_us") { ci.invoked_at_us = r.integer_value(); }
                    else if (fk == "duration_us") { ci.duration_us = r.integer_value(); }
                    else if (fk == "success") { ci.success = r.bool_value(); }
                    else if (fk == "error_message") { ci.error_message = std::string{r.string_value()}; }
                    else { auto s = r.skip_value(); if (!s) return s.error(); }
                }
                cp.invocation_log_.push_back(std::move(ci));
            }
        } else if (key == "max_log_entries") {
            if (vtok != JsonReader::Token::Number)
                return Status::parse_error("max_log_entries: expected number");
            cp.max_log_entries_ = static_cast<u32>(r.integer_value());
        } else {
            auto s = r.skip_value(); if (!s) return s.error();
        }
    }
    return cp;
}

EditorCommandContextHost::EditorCommandContextHost() {
    Command undo;
    undo.name = "edit.undo";
    undo.display_name = "Undo";
    undo.description = "Undo the last edit in the active editor.";
    undo.category = CommandCategory::Edit;
    undo.handler = [this]() -> Result<void> {
        Editor* editor = active_editor();
        if (editor == nullptr) {
            return Status::failed_precondition("no active editor command target");
        }
        HOLA_TRY(editor->undo());
        return {};
    };
    (void)palette_.register_command(std::move(undo));

    Command save;
    save.name = "file.save";
    save.display_name = "Save";
    save.description = "Save the active editor document.";
    save.category = CommandCategory::File;
    save.handler = [this]() -> Result<void> {
        Editor* editor = active_editor();
        if (editor == nullptr) {
            return Status::failed_precondition("no active editor command target");
        }
        const std::string path = default_save_path(*editor);
        if (path.empty()) {
            return Status::failed_precondition("active editor has no save path");
        }
        return editor->save(path);
    };
    (void)palette_.register_command(std::move(save));

    Command select_all;
    select_all.name = "edit.select_all";
    select_all.display_name = "Select All";
    select_all.description = "Select all text in the active editor.";
    select_all.category = CommandCategory::Edit;
    select_all.handler = [this]() -> Result<void> {
        Editor* editor = active_editor();
        if (editor == nullptr) {
            return Status::failed_precondition("no active editor command target");
        }
        return editor->select_all();
    };
    (void)palette_.register_command(std::move(select_all));

    Command deselect_all;
    deselect_all.name = "edit.deselect_all";
    deselect_all.display_name = "Deselect All";
    deselect_all.description = "Clear the active editor selection.";
    deselect_all.category = CommandCategory::Edit;
    deselect_all.handler = [this]() -> Result<void> {
        Editor* editor = active_editor();
        if (editor == nullptr) {
            return Status::failed_precondition("no active editor command target");
        }
        editor->clear_selection();
        return {};
    };
    (void)palette_.register_command(std::move(deselect_all));
}

Result<void> EditorCommandContextHost::attach_editor(std::string_view binding_key, Editor* editor) {
    if (binding_key.empty()) {
        return Status::invalid_argument("workspace binding key must not be empty");
    }
    if (editor == nullptr) {
        return Status::invalid_argument("editor command target must not be null");
    }

    for (auto& entry : targets_) {
        if (entry.binding_key == binding_key) {
            entry.editor = editor;
            return {};
        }
    }

    TargetEntry entry;
    entry.binding_key = std::string(binding_key);
    entry.editor = editor;
    targets_.push_back(std::move(entry));
    return {};
}

Result<void> EditorCommandContextHost::take_over_panel(std::string_view binding_key,
                                                       std::string_view panel_host) {
    if (panel_host.empty()) {
        return Status::invalid_argument("panel host must not be empty");
    }

    Editor* editor = find_editor(binding_key);
    if (editor == nullptr) {
        return Status::not_found("editor command target is not registered");
    }

    active_binding_key_ = std::string(binding_key);
    active_panel_host_ = std::string(panel_host);
    return refresh_active_bindings();
}

Result<void> EditorCommandContextHost::rebind_editor(std::string_view old_binding_key,
                                                     std::string_view new_binding_key) {
    if (old_binding_key.empty() || new_binding_key.empty()) {
        return Status::invalid_argument("workspace binding key must not be empty");
    }

    TargetEntry* source = nullptr;
    for (auto& entry : targets_) {
        if (entry.binding_key == new_binding_key && new_binding_key != old_binding_key) {
            return Status::invalid_argument("workspace binding key already exists");
        }
        if (entry.binding_key == old_binding_key) {
            source = &entry;
        }
    }
    if (source == nullptr) {
        return Status::not_found("editor command target is not registered");
    }

    source->binding_key = std::string(new_binding_key);
    if (active_binding_key_ == old_binding_key) {
        active_binding_key_ = std::string(new_binding_key);
        return refresh_active_bindings();
    }
    return {};
}

Result<void> EditorCommandContextHost::remove_editor(std::string_view binding_key) {
    if (binding_key.empty()) {
        return Status::invalid_argument("workspace binding key must not be empty");
    }

    const auto it = std::find_if(targets_.begin(),
                                 targets_.end(),
                                 [&](const TargetEntry& entry) {
                                     return entry.binding_key == binding_key;
                                 });
    if (it == targets_.end()) {
        return Status::not_found("editor command target is not registered");
    }

    const bool was_active = active_binding_key_ == binding_key;
    targets_.erase(it);
    if (was_active) {
        clear_active_context();
        return refresh_active_bindings();
    }
    return {};
}

Editor* EditorCommandContextHost::current_command_target() {
    return active_editor();
}

const Editor* EditorCommandContextHost::current_command_target() const {
    return active_editor();
}

Result<void> EditorCommandContextHost::execute_command(std::string_view name,
                                                       std::string_view context,
                                                       const std::string& trigger_source) {
    if (active_editor() == nullptr || active_binding_key_.empty()) {
        return Status::failed_precondition("no active editor command target");
    }

    const std::string_view resolved_context = context.empty() ? active_binding_key_ : context;
    if (resolved_context != active_binding_key_) {
        return Status::not_found("command context is not active");
    }

    return palette_.execute_command(std::string(name),
                                    trigger_source.empty() ? "api" : trigger_source);
}

Result<void> EditorCommandContextHost::dispatch_key(std::string_view key,
                                                    KeyModifier modifiers,
                                                    std::string_view context,
                                                    const std::string& trigger_source) {
    if (active_editor() == nullptr || active_binding_key_.empty()) {
        return Status::failed_precondition("no active editor command target");
    }

    const std::string_view resolved_context = context.empty() ? active_binding_key_ : context;
    return palette_.execute_key_binding(key,
                                        modifiers,
                                        resolved_context,
                                        trigger_source.empty() ? "keybinding" : trigger_source);
}

Result<void> EditorCommandContextHost::refresh_active_bindings() {
    const char* kCommands[] = {
        "edit.undo",
        "file.save",
        "edit.select_all",
        "edit.deselect_all",
    };
    for (const char* command_name : kCommands) {
        auto unbind = palette_.unbind_key(command_name);
        if (!unbind.ok() && unbind.error().code() != StatusCode::NotFound) {
            return unbind.error();
        }
    }

    if (active_binding_key_.empty() || active_editor() == nullptr) {
        return {};
    }

    HOLA_TRY(palette_.bind_key({"edit.undo", KeyModifier::Ctrl, "Z", active_binding_key_}));
    HOLA_TRY(palette_.bind_key({"file.save", KeyModifier::Ctrl, "S", active_binding_key_}));
    HOLA_TRY(palette_.bind_key({"edit.select_all", KeyModifier::Ctrl, "A", active_binding_key_}));
    HOLA_TRY(palette_.bind_key(
        {"edit.deselect_all", KeyModifier::Ctrl | KeyModifier::Shift, "A", active_binding_key_}));
    return {};
}

Editor* EditorCommandContextHost::find_editor(std::string_view binding_key) const {
    const auto it = std::find_if(targets_.begin(),
                                 targets_.end(),
                                 [&](const TargetEntry& entry) {
                                     return entry.binding_key == binding_key;
                                 });
    return it == targets_.end() ? nullptr : it->editor;
}

Editor* EditorCommandContextHost::active_editor() const {
    return find_editor(active_binding_key_);
}

std::string EditorCommandContextHost::default_save_path(const Editor& editor) {
    if (!editor.document().file_path().empty()) {
        return editor.document().file_path();
    }
    if (const auto* last_save = editor.audit_log().last_successful_save();
        last_save != nullptr && !last_save->file_path.empty()) {
        return last_save->file_path;
    }
    return {};
}

void EditorCommandContextHost::clear_active_context() {
    active_binding_key_.clear();
    active_panel_host_.clear();
}

} // namespace hola::ide
