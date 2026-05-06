#include "test_framework.h"

#include "hola/core/lifecycle_kernel.h"
#include "hola/diag/health_session_reporter.h"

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
using namespace hola::core;

TEST(health_session_reporter_publishes_discoverable_health_service) {
    const auto runtime_root = make_runtime_root("hola_health_reporter");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "HealthSessionReporterTest";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    diag::HealthSessionReporter reporter(&kernel);
    reporter.register_default_checks(kernel.paths());
    const auto snapshot = reporter.publish("diag.health", false);
    ASSERT_TRUE(snapshot.publish_status.ok());
    ASSERT_TRUE(!snapshot.report_path.empty());

    const auto service = kernel.resolve_service("diag.health");
    ASSERT_TRUE(service.has_value());
    ASSERT_EQ(service->contract, std::string("hola.diag.health"));
    ASSERT_EQ(service->endpoint, snapshot.report_path);

    const auto by_contract = kernel.discover_services_by_contract("hola.diag.health");
    ASSERT_EQ(by_contract.size(), static_cast<size_t>(1));
    ASSERT_EQ(by_contract[0].name, std::string("diag.health"));

    const auto by_capability = kernel.discover_services_by_capability("health");
    ASSERT_EQ(by_capability.size(), static_cast<size_t>(1));
    ASSERT_EQ(by_capability[0].name, std::string("diag.health"));

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());
    std::filesystem::remove_all(runtime_root);
    return true;
}
