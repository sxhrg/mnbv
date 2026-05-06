#include "hola/app/launch_options.h"

#include <charconv>
#include <cstring>
#include <system_error>
#include <string_view>

namespace hola::app {

namespace {

Result<i32> parse_i32(std::string_view text) {
    i32 value = 0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    const auto parsed = std::from_chars(begin, end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        return Status::invalid_argument("invalid integer value: " + std::string(text), "app.launch");
    }
    return value;
}

} // namespace

Result<LaunchOptions> parse_launch_options(int argc, char* argv[]) {
    LaunchOptions options;
    options.config.command_line.reserve(argc > 0 ? static_cast<size_t>(argc - 1) : 0);

    for (int i = 1; i < argc; ++i) {
        const std::string_view argument(argv[i]);
        options.config.command_line.emplace_back(argument);

        if (argument == "--help" || argument == "-h" || argument == "/?") {
            options.show_help = true;
            continue;
        }
        if (argument == "--vulkan") {
            options.config.gpu_backend = GpuBackend::Vulkan;
            continue;
        }
        if (argument == "--d3d12") {
            options.config.gpu_backend = GpuBackend::D3D12;
            continue;
        }
        if (argument == "--metal") {
            options.config.gpu_backend = GpuBackend::Metal;
            continue;
        }
        if (argument == "--debug") {
            options.config.log_level = LogLevel::Debug;
            continue;
        }
        if (argument == "--trace") {
            options.config.log_level = LogLevel::Trace;
            continue;
        }
        if (argument == "--safe-mode") {
            options.config.safe_mode = true;
            continue;
        }
        if (argument == "--headless" || argument == "--no-ui") {
            options.config.headless = true;
            continue;
        }
        if (argument == "--restore") {
            options.config.restore_previous_session = true;
            options.config.restore_previous_session_overridden = true;
            continue;
        }
        if (argument == "--no-restore") {
            options.config.restore_previous_session = false;
            options.config.restore_previous_session_overridden = true;
            continue;
        }
        if (argument == "--suppress-recovery") {
            options.config.suppress_recovery = true;
            continue;
        }

        auto require_value = [&](const char* flag_name) -> Result<std::string> {
            if (i + 1 >= argc) {
                return Status::invalid_argument("missing value for " + std::string(flag_name), "app.launch");
            }
            ++i;
            options.config.command_line.emplace_back(argv[i]);
            return std::string(argv[i]);
        };

        if (argument == "--ocio") {
            auto value = require_value("--ocio");
            if (!value.ok()) {
                return value.error();
            }
            options.config.ocio_config = std::move(value.value());
            continue;
        }
        if (argument == "--ofx-path") {
            auto value = require_value("--ofx-path");
            if (!value.ok()) {
                return value.error();
            }
            options.config.ofx_plugin_path = std::move(value.value());
            continue;
        }
        if (argument == "--project") {
            auto value = require_value("--project");
            if (!value.ok()) {
                return value.error();
            }
            options.config.project_path = std::move(value.value());
            continue;
        }
        if (argument == "--autosave-seconds") {
            auto value = require_value("--autosave-seconds");
            if (!value.ok()) {
                return value.error();
            }
            auto seconds = parse_i32(value.value());
            if (!seconds.ok()) {
                return seconds.error();
            }
            if (seconds.value() <= 0) {
                return Status::invalid_argument("autosave interval must be positive", "app.launch");
            }
            options.config.autosave_interval_seconds = seconds.value();
            options.config.autosave_interval_seconds_overridden = true;
            continue;
        }
        if (argument == "--run-until-idle-ms") {
            auto value = require_value("--run-until-idle-ms");
            if (!value.ok()) {
                return value.error();
            }
            auto milliseconds = parse_i32(value.value());
            if (!milliseconds.ok()) {
                return milliseconds.error();
            }
            if (milliseconds.value() < 0) {
                return Status::invalid_argument("run-until-idle must be zero or positive",
                                                "app.launch");
            }
            options.config.run_until_idle_ms = milliseconds.value();
            continue;
        }
        if (argument == "--run-loop-sleep-ms") {
            auto value = require_value("--run-loop-sleep-ms");
            if (!value.ok()) {
                return value.error();
            }
            auto milliseconds = parse_i32(value.value());
            if (!milliseconds.ok()) {
                return milliseconds.error();
            }
            if (milliseconds.value() <= 0) {
                return Status::invalid_argument("run-loop sleep must be positive",
                                                "app.launch");
            }
            options.config.run_loop_sleep_ms = milliseconds.value();
            continue;
        }

        if (!argument.empty() && argument.front() == '-') {
            return Status::invalid_argument("unknown option: " + std::string(argument), "app.launch");
        }

        options.config.project_path = std::string(argument);
    }

    return options;
}

std::string launch_options_usage() {
    return
        "Usage: hola [project.hola] [options]\n"
        "  --project <path>           Open a project on launch\n"
        "  --vulkan|--d3d12|--metal   Select GPU backend\n"
        "  --ocio <path>              Load OCIO config\n"
        "  --ofx-path <path>          Scan additional OFX plugins\n"
        "  --autosave-seconds <n>     Override autosave interval\n"
        "  --safe-mode                Disable optional runtime integrations\n"
        "  --headless                 Skip window/UI startup\n"
        "  --no-ui                    Alias of --headless\n"
        "  --run-until-idle-ms <n>    Keep the host loop alive until idle for n ms\n"
        "  --run-loop-sleep-ms <n>    Sleep n ms between persistent host-loop ticks\n"
        "  --restore                  Force previous-session restore\n"
        "  --no-restore               Do not restore the previous session\n"
        "  --suppress-recovery        Ignore recovery autosaves\n"
        "  --debug|--trace            Raise log verbosity\n"
        "  --help                     Show this help\n";
}

} // namespace hola::app
