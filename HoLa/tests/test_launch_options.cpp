#include "test_framework.h"

#include "hola/app/launch_options.h"

#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace {

hola::Result<hola::app::LaunchOptions> parse_args(
    std::initializer_list<std::string_view> arguments) {
    std::vector<std::string> storage;
    storage.reserve(arguments.size() + 1);
    storage.emplace_back("hola");
    for (const std::string_view argument : arguments) {
        storage.emplace_back(argument);
    }

    std::vector<char*> argv;
    argv.reserve(storage.size());
    for (auto& argument : storage) {
        argv.push_back(argument.data());
    }

    return hola::app::parse_launch_options(static_cast<int>(argv.size()), argv.data());
}

} // namespace

TEST(launch_options_defaults_leave_runtime_config_in_control) {
    const auto parsed = parse_args({});
    ASSERT_TRUE(parsed.ok());
    ASSERT_TRUE(parsed.value().config.restore_previous_session);
    ASSERT_TRUE(!parsed.value().config.restore_previous_session_overridden);
    ASSERT_EQ(parsed.value().config.autosave_interval_seconds, 300);
    ASSERT_TRUE(!parsed.value().config.autosave_interval_seconds_overridden);
    ASSERT_EQ(static_cast<int>(parsed.value().config.command_line.size()), 0);
    return true;
}

TEST(launch_options_restore_flags_are_explicit) {
    const auto no_restore = parse_args({"--no-restore"});
    ASSERT_TRUE(no_restore.ok());
    ASSERT_TRUE(!no_restore.value().config.restore_previous_session);
    ASSERT_TRUE(no_restore.value().config.restore_previous_session_overridden);

    const auto restore = parse_args({"--restore"});
    ASSERT_TRUE(restore.ok());
    ASSERT_TRUE(restore.value().config.restore_previous_session);
    ASSERT_TRUE(restore.value().config.restore_previous_session_overridden);
    return true;
}

TEST(launch_options_autosave_override_tracks_cli_input) {
    const auto parsed = parse_args({"--autosave-seconds", "42", "example.hola"});
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(parsed.value().config.autosave_interval_seconds, 42);
    ASSERT_TRUE(parsed.value().config.autosave_interval_seconds_overridden);
    ASSERT_EQ(parsed.value().config.project_path, "example.hola");
    ASSERT_EQ(static_cast<int>(parsed.value().config.command_line.size()), 3);
    return true;
}

TEST(launch_options_reject_non_positive_autosave_intervals) {
    const auto zero = parse_args({"--autosave-seconds", "0"});
    ASSERT_TRUE(!zero.ok());

    const auto negative = parse_args({"--autosave-seconds", "-5"});
    ASSERT_TRUE(!negative.ok());
    return true;
}
