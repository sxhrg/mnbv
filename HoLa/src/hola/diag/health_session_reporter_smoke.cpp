#include "hola/diag/health_session_reporter.h"

#include "hola/core/lifecycle_kernel.h"
#include "hola/core/path_utils.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace hola;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

class ScopedEnvVar {
public:
    ScopedEnvVar(const char* name, std::string value) : name_(name) {
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
#ifdef HOLA_PLATFORM_WINDOWS
        _putenv_s(name, value.c_str());
#else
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

std::filesystem::path make_runtime_root() {
    auto root = std::filesystem::temp_directory_path() /
        ("hola_health_session_reporter_smoke_" + StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

HealthCheck passing_check() {
    HealthCheck check;
    check.name = "stale_path_guard";
    check.category = "diag";
    check.status = HealthCheck::Status::Ok;
    check.message = "ok";
    check.value = 1.0;
    check.unit = "count";
    return check;
}

void assert_failed_report_write_clears_report_path_fact() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    core::LifecycleKernel lifecycle;
    core::LaunchRequest request;
    request.application_name = "HealthSessionReporterSmoke";
    request.headless = true;
    request.safe_mode = true;
    require_ok(lifecycle.begin_launch(request),
               "health reporter smoke should begin a lifecycle launch");

    HealthSessionReporter reporter(&lifecycle);
    reporter.checker().register_check("stale_path_guard", "diag", passing_check);

    const auto first_snapshot = reporter.publish("diag.health", false);
    require(first_snapshot.publish_status.ok(),
            "initial health publish should write the report");
    require(!first_snapshot.report_path.empty(),
            "initial health publish should return a report path");
    require(lifecycle.session_fact("diag.health.report_path") == first_snapshot.report_path,
            "initial health publish should publish the report path fact");

    const auto report_dir = std::filesystem::path(path::to_native(
        path::join(lifecycle.paths().cache_dir, "diag")));
    std::filesystem::remove_all(report_dir);
    {
        std::ofstream blocker(report_dir, std::ios::out | std::ios::trunc);
        require(blocker.is_open(),
                "health reporter smoke should create a file where the report directory belongs");
        blocker << "blocks health report directory creation";
    }

    const auto failed_snapshot = reporter.publish("diag.health", false);
    require(!failed_snapshot.publish_status.ok(),
            "blocked report directory should make health publish report a failure status");
    require(failed_snapshot.report_path.empty(),
            "failed health publish should not retain a stale report path in its snapshot");
    require(lifecycle.session_fact("diag.health.report_path").empty(),
            "failed health publish should clear the stale report path fact");
    require(lifecycle.session_fact("diag.health.check_count") == "1",
            "failed health publish should still publish fresh check facts");
    require(lifecycle.session_fact("diag.health.check.stale_path_guard.status") == "ok",
            "failed health publish should keep the latest check status fact");

    std::filesystem::remove_all(runtime_root);
}

} // namespace

int main() {
    assert_failed_report_write_clears_report_path_fact();
    std::cout << "health_session_reporter_smoke_ok" << std::endl;
    return 0;
}
