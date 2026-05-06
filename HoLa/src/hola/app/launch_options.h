#pragma once

#include "hola/app/application.h"
#include "hola/core/status.h"

#include <string>

namespace hola::app {

struct LaunchOptions {
    AppConfig config;
    bool show_help = false;
};

Result<LaunchOptions> parse_launch_options(int argc, char* argv[]);
std::string launch_options_usage();

} // namespace hola::app
