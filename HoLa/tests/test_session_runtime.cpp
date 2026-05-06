#include "test_framework.h"

#include "hola/app/app_config.h"
#include "hola/app/session_runtime.h"
#include "hola/security/runtime_policy.h"

#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

class ScopedEnvVar {
public:
    ScopedEnvVar(const char* name, std::string value) : name_(name) {
#ifdef HOLA_PLATFORM_WINDOWS
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        _putenv_s(name, value.c_str());
#else
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        setenv(name, value.c_str(), 1);
#endif
    }

    ~ScopedEnvVar() {
#ifdef HOLA_PLATFORM_WINDOWS
        _putenv_s(name_.c_str(), had_previous_ ? previous_value_.c_str() : "");
#else
        if (had_previous_) {
            setenv(name_.c_str(), previous_value_.c_str(), 1);
        } else {
            unsetenv(name_.c_str());
        }
#endif
    }

private:
    std::string name_;
    std::string previous_value_;
    bool had_previous_ = false;
};

std::filesystem::path make_runtime_root(const char* prefix) {
    auto root = std::filesystem::temp_directory_path() /
        (std::string(prefix) + "_" + hola::StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

} // namespace

using namespace hola;

TEST(session_runtime_begin_publishes_runtime_services) {
    const auto runtime_root = make_runtime_root("hola_session_runtime");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    AppConfig config;
    config.title = "SessionRuntimeTest";
    config.headless = false;
    config.safe_mode = false;

    app::SessionRuntime runtime;
    const auto start = runtime.begin(config);
    ASSERT_TRUE(start.ok());
    ASSERT_EQ(start.value().disposition, core::LaunchDisposition::Primary);
    ASSERT_TRUE(runtime.lifecycle() != nullptr);

    const auto session_service = runtime.lifecycle()->resolve_service("app.session_runtime");
    ASSERT_TRUE(session_service.has_value());
    ASSERT_EQ(session_service->contract, std::string("hola.app.session_runtime"));

    const auto policy_service = runtime.lifecycle()->resolve_service("security.runtime_policy");
    ASSERT_TRUE(policy_service.has_value());
    ASSERT_EQ(policy_service->contract, std::string("hola.security.runtime_policy"));

    const auto health_service = runtime.lifecycle()->resolve_service("diag.health");
    ASSERT_TRUE(health_service.has_value());
    ASSERT_EQ(health_service->contract, std::string("hola.diag.health"));

    app::SessionRuntimeLaunchOutcome outcome;
    outcome.active_surface = "hola.workbench";
    outcome.startup_path = start.value().restore_plan.startup_path;
    outcome.restore_mode = "new_session";
    ASSERT_TRUE(runtime.complete_launch(outcome).ok());
    ASSERT_TRUE(runtime.begin_shutdown(core::ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(runtime.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}
