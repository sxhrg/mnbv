// hola/automation/macro_player.h - Macro playback engine
#pragma once

#include "hola/automation/macro.h"
#include "hola/automation/command.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include <functional>

namespace hola::automation {

using namespace hola;

// Callback to resolve a macro action into a command
using ActionResolver = std::function<CommandPtr(const MacroAction& action)>;

class MacroPlayer {
public:
    MacroPlayer() = default;

    // Set the action resolver
    void set_resolver(ActionResolver resolver);

    // Play a macro (blocking)
    Result<void> play(const Macro& macro, CancelTokenPtr cancel = nullptr);

    // Play with delay between actions (for visual feedback)
    Result<void> play_with_delay(const Macro& macro, i32 delay_ms = 100, CancelTokenPtr cancel = nullptr);

    // Play a single action
    Result<void> play_action(const MacroAction& action);

    // Repeat a macro N times
    Result<void> repeat(const Macro& macro, i32 count, CancelTokenPtr cancel = nullptr);

    // Stats
    i32 actions_played() const { return actions_played_; }
    i32 actions_failed() const { return actions_failed_; }
    f64 total_time_ms() const { return total_time_ms_; }

    // Signals
    Signal<i32, i32> on_progress;        // current_action, total_actions
    Signal<std::string> on_action_start;  // action name
    Signal<std::string> on_error;         // error message

    void reset_stats();

private:
    ActionResolver resolver_;
    i32 actions_played_ = 0;
    i32 actions_failed_ = 0;
    f64 total_time_ms_ = 0;
};

} // namespace hola::automation
