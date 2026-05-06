// hola/automation/macro.h - Macro recording and playback
#pragma once

#include "hola/automation/command.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace hola::automation {

using namespace hola;

// A recorded action in a macro
struct MacroAction {
    std::string command_name;
    std::unordered_map<std::string, std::string> parameters; // string key-value pairs
    i64 timestamp = 0;
};

// A macro is a sequence of recorded actions
class Macro {
public:
    explicit Macro(std::string name);

    const std::string& name() const { return name_; }
    void set_name(std::string name) { name_ = std::move(name); }

    void add_action(MacroAction action);
    const std::vector<MacroAction>& actions() const { return actions_; }
    i32 action_count() const { return static_cast<i32>(actions_.size()); }

    void clear();

    // Serialize to/from JSON string
    std::string to_json() const;
    static Result<Macro> from_json(std::string_view json);

    // Save/load to file
    Result<void> save(std::string_view path) const;
    static Result<Macro> load(std::string_view path);

private:
    std::string name_;
    std::vector<MacroAction> actions_;
};

// Macro recorder - records commands as they execute
class MacroRecorder {
public:
    void start_recording(std::string macro_name);
    void stop_recording();
    bool is_recording() const { return recording_; }

    void record_action(MacroAction action);

    // Get the recorded macro (after stop)
    const Macro& current_macro() const { return current_; }
    Macro take_macro();

private:
    bool recording_ = false;
    Macro current_{"untitled"};
};

} // namespace hola::automation
