// hola/automation/macro_player.cpp - Macro playback engine implementation
#include "hola/automation/macro_player.h"
#include "hola/core/logger.h"
#include <chrono>
#include <thread>

namespace hola::automation {

void MacroPlayer::set_resolver(ActionResolver resolver) {
    resolver_ = std::move(resolver);
}

Result<void> MacroPlayer::play_action(const MacroAction& action) {
    if (!resolver_) {
        return Status::failed_precondition("No action resolver set", "macro_player");
    }

    on_action_start.emit(action.command_name);

    auto cmd = resolver_(action);
    if (!cmd) {
        actions_failed_++;
        std::string msg = "Failed to resolve action: " + action.command_name;
        on_error.emit(msg);
        return Status::not_found(msg, "macro_player");
    }

    auto result = cmd->execute();
    if (!result.ok()) {
        actions_failed_++;
        on_error.emit(result.error().message());
        return result;
    }

    actions_played_++;
    return {};
}

Result<void> MacroPlayer::play(const Macro& macro, CancelTokenPtr cancel) {
    if (!resolver_) {
        return Status::failed_precondition("No action resolver set", "macro_player");
    }

    auto& actions = macro.actions();
    i32 total = static_cast<i32>(actions.size());

    auto start = std::chrono::steady_clock::now();

    for (i32 i = 0; i < total; ++i) {
        if (cancel && cancel->is_cancelled()) {
            auto end = std::chrono::steady_clock::now();
            total_time_ms_ += std::chrono::duration<f64, std::milli>(end - start).count();
            return Status::cancelled("Macro playback cancelled", "macro_player");
        }

        on_progress.emit(i, total);

        auto result = play_action(actions[static_cast<size_t>(i)]);
        if (!result.ok()) {
            auto end = std::chrono::steady_clock::now();
            total_time_ms_ += std::chrono::duration<f64, std::milli>(end - start).count();
            return result;
        }
    }

    on_progress.emit(total, total);

    auto end = std::chrono::steady_clock::now();
    total_time_ms_ += std::chrono::duration<f64, std::milli>(end - start).count();

    return {};
}

Result<void> MacroPlayer::play_with_delay(const Macro& macro, i32 delay_ms, CancelTokenPtr cancel) {
    if (!resolver_) {
        return Status::failed_precondition("No action resolver set", "macro_player");
    }

    auto& actions = macro.actions();
    i32 total = static_cast<i32>(actions.size());

    auto start = std::chrono::steady_clock::now();

    for (i32 i = 0; i < total; ++i) {
        if (cancel && cancel->is_cancelled()) {
            auto end = std::chrono::steady_clock::now();
            total_time_ms_ += std::chrono::duration<f64, std::milli>(end - start).count();
            return Status::cancelled("Macro playback cancelled", "macro_player");
        }

        on_progress.emit(i, total);

        auto result = play_action(actions[static_cast<size_t>(i)]);
        if (!result.ok()) {
            auto end = std::chrono::steady_clock::now();
            total_time_ms_ += std::chrono::duration<f64, std::milli>(end - start).count();
            return result;
        }

        if (delay_ms > 0 && i + 1 < total) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
        }
    }

    on_progress.emit(total, total);

    auto end = std::chrono::steady_clock::now();
    total_time_ms_ += std::chrono::duration<f64, std::milli>(end - start).count();

    return {};
}

Result<void> MacroPlayer::repeat(const Macro& macro, i32 count, CancelTokenPtr cancel) {
    for (i32 i = 0; i < count; ++i) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Macro repeat cancelled", "macro_player");
        }
        HOLA_TRY(play(macro, cancel));
    }
    return {};
}

void MacroPlayer::reset_stats() {
    actions_played_ = 0;
    actions_failed_ = 0;
    total_time_ms_ = 0;
}

} // namespace hola::automation
