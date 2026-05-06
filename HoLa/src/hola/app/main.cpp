#include "hola/app/application.h"
#include "hola/app/launch_options.h"
#include "hola/core/logger.h"

#include <cstdio>

int main(int argc, char* argv[]) {
    const auto parsed = hola::app::parse_launch_options(argc, argv);
    if (!parsed.ok()) {
        std::fprintf(stderr, "%s\n\n%s",
                     parsed.error().to_string().c_str(),
                     hola::app::launch_options_usage().c_str());
        return 2;
    }

    const auto& options = parsed.value();
    if (options.show_help) {
        std::fputs(hola::app::launch_options_usage().c_str(), stdout);
        return 0;
    }

    auto& application = hola::Application::instance();
    if (!application.init(options.config)) {
        HOLA_FATAL("Failed to initialize Hola");
        return 1;
    }

    const int exit_code = application.run();
    application.shutdown();
    return exit_code;
}
