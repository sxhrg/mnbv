#pragma once

#include "hola/core/logger.h"
#include "hola/gpu/gpu_device.h"

#include <string>
#include <vector>

namespace hola {

struct AppConfig {
    std::string title = "Hola";
    i32         window_width = 1920;
    i32         window_height = 1080;
    GpuBackend  gpu_backend = GpuBackend::Vulkan;
    std::string ocio_config;
    std::string ofx_plugin_path;
    std::string project_path;
    LogLevel    log_level = LogLevel::Info;
    i32         autosave_interval_seconds = 300;
    bool        autosave_interval_seconds_overridden = false;
    bool        restore_previous_session = true;
    bool        restore_previous_session_overridden = false;
    bool        suppress_recovery = false;
    bool        safe_mode = false;
    bool        headless = false;
    i32         run_until_idle_ms = 0;
    i32         run_loop_sleep_ms = 16;
    std::vector<std::string> command_line;
};

} // namespace hola
