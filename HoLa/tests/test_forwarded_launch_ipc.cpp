#include "test_framework.h"

#include "hola/app/forwarded_launch_contract.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/path_utils.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <string>
#include <thread>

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

class ScopedRuntimeRoot {
public:
    explicit ScopedRuntimeRoot(const char* prefix) {
        path_ = std::filesystem::temp_directory_path() /
            (std::string(prefix) + "_" + hola::StableId::generate().to_string());
        std::filesystem::create_directories(path_);
    }

    ~ScopedRuntimeRoot() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

constexpr std::string_view kRejectedDetail =
    "forwarded launch rejected because no project path was requested and foreground "
    "activation is unavailable in the current application shell";
constexpr std::string_view kIncompatibleStatus =
    "rejected:incompatible_launch_semantics";
constexpr std::string_view kIncompatibleCompatibility =
    "incompatible:safe_mode_mismatch,headless_mismatch";
constexpr std::string_view kIncompatibleDetail =
    "forwarded launch rejected because the primary instance is running with different "
    "launch semantics (requested safe_mode=true, headless=true, primary "
    "safe_mode=false, headless=false); close the current instance and restart with "
    "safe_mode=true, headless=true";
constexpr std::string_view kAcceptedStatus = "accepted";
constexpr std::string_view kAcceptedDetail = "project opened in primary instance";

Result<std::vector<LaunchActivationRequest>> wait_for_launch_requests(LifecycleKernel& primary) {
    Result<std::vector<LaunchActivationRequest>> requests =
        Status::deadline_exceeded("forwarded launch request did not arrive", "tests");
    for (int attempt = 0; attempt < 200; ++attempt) {
        requests = primary.poll_launch_requests();
        if (!requests.ok()) {
            return requests;
        }
        if (!requests.value().empty()) {
            return requests;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return requests;
}

} // namespace

using namespace hola;
using namespace hola::core;

TEST(forwarded_launch_ipc_secondary_receives_no_project_rejection_detail) {
    ScopedRuntimeRoot runtime_root("hola_forwarded_launch_ipc");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.path().string());

    LifecycleKernel primary;
    LaunchRequest primary_request;
    primary_request.application_name = "ForwardedLaunchPrimary";

    const auto primary_begin = primary.begin_launch(primary_request);
    ASSERT_TRUE(primary_begin.ok());
    ASSERT_EQ(primary_begin.value(), LaunchDisposition::Primary);

    LifecycleKernel secondary;
    LaunchRequest secondary_request;
    secondary_request.application_name = "ForwardedLaunchSecondary";

    auto secondary_begin_future = std::async(std::launch::async,
                                             [&secondary, secondary_request]() {
                                                 return secondary.begin_launch(secondary_request);
                                             });

    const auto requests = wait_for_launch_requests(primary);
    ASSERT_TRUE(requests.ok());
    ASSERT_EQ(requests.value().size(), static_cast<size_t>(1));
    const auto& request = requests.value().front();
    ASSERT_TRUE(request.requested_project_path.empty());

    const auto rejection =
        hola::app::reject_forwarded_launch_no_project_activation_unavailable();
    ASSERT_TRUE(!rejection.accepted);
    ASSERT_EQ(rejection.detail, std::string(kRejectedDetail));
    ASSERT_TRUE(
        primary.acknowledge_launch_request(request.request_id, false, rejection.detail).ok());

    ASSERT_EQ(secondary_begin_future.wait_for(std::chrono::seconds(3)),
              std::future_status::ready);
    const auto secondary_begin = secondary_begin_future.get();
    ASSERT_TRUE(!secondary_begin.ok());
    ASSERT_EQ(secondary_begin.error().code(), StatusCode::FailedPrecondition);
    ASSERT_EQ(secondary_begin.error().message(), std::string(kRejectedDetail));

    ASSERT_TRUE(primary.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(primary.finish_shutdown().ok());
    return true;
}

TEST(forwarded_launch_ipc_secondary_receives_incompatible_semantics_rejection_detail) {
    ScopedRuntimeRoot runtime_root("hola_forwarded_launch_ipc");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.path().string());

    LifecycleKernel primary;
    LaunchRequest primary_request;
    primary_request.application_name = "ForwardedLaunchPrimary";

    const auto primary_begin = primary.begin_launch(primary_request);
    ASSERT_TRUE(primary_begin.ok());
    ASSERT_EQ(primary_begin.value(), LaunchDisposition::Primary);

    const auto compatibility = hola::app::evaluate_forwarded_launch_contract(true,
                                                                             true,
                                                                             primary_request.safe_mode,
                                                                             primary_request.headless);
    ASSERT_TRUE(!compatibility.compatible);
    ASSERT_EQ(compatibility.compatibility, std::string(kIncompatibleCompatibility));
    ASSERT_EQ(compatibility.incompatible_detail, std::string(kIncompatibleDetail));

    const auto rejection =
        hola::app::reject_forwarded_launch_incompatible_semantics(compatibility);
    ASSERT_TRUE(!rejection.accepted);
    ASSERT_EQ(rejection.status, std::string(kIncompatibleStatus));
    ASSERT_EQ(rejection.action, "launch.forwarded.rejected_incompatible_semantics");
    ASSERT_EQ(rejection.detail, std::string(kIncompatibleDetail));

    LifecycleKernel secondary;
    LaunchRequest secondary_request;
    secondary_request.application_name = "ForwardedLaunchSecondary";
    secondary_request.safe_mode = true;
    secondary_request.headless = true;

    auto secondary_begin_future = std::async(std::launch::async,
                                             [&secondary, secondary_request]() {
                                                 return secondary.begin_launch(secondary_request);
                                             });

    const auto requests = wait_for_launch_requests(primary);
    ASSERT_TRUE(requests.ok());
    ASSERT_EQ(requests.value().size(), static_cast<size_t>(1));
    const auto& request = requests.value().front();
    ASSERT_TRUE(request.requested_project_path.empty());
    ASSERT_TRUE(request.safe_mode);
    ASSERT_TRUE(request.headless);

    ASSERT_TRUE(primary.acknowledge_launch_request(request.request_id, false, rejection.detail).ok());

    ASSERT_EQ(secondary_begin_future.wait_for(std::chrono::seconds(3)),
              std::future_status::ready);
    const auto secondary_begin = secondary_begin_future.get();
    ASSERT_TRUE(!secondary_begin.ok());
    ASSERT_EQ(secondary_begin.error().code(), StatusCode::FailedPrecondition);
    ASSERT_EQ(secondary_begin.error().message(), std::string(kIncompatibleDetail));

    ASSERT_TRUE(primary.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(primary.finish_shutdown().ok());
    return true;
}

TEST(forwarded_launch_ipc_secondary_receives_project_acceptance_ack_and_successful_forward_launch) {
    ScopedRuntimeRoot runtime_root("hola_forwarded_launch_ipc");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.path().string());

    const std::filesystem::path requested_project_path =
        runtime_root.path() / "projects" / "forwarded_accept.hola";
    std::filesystem::create_directories(requested_project_path.parent_path());
    const std::string expected_project_path = hola::path::normalize(requested_project_path.string());
    const std::string expected_working_dir =
        hola::path::normalize(std::filesystem::current_path().string());

    LifecycleKernel primary;
    LaunchRequest primary_request;
    primary_request.application_name = "ForwardedLaunchPrimary";
    primary_request.safe_mode = true;
    primary_request.headless = true;

    const auto primary_begin = primary.begin_launch(primary_request);
    ASSERT_TRUE(primary_begin.ok());
    ASSERT_EQ(primary_begin.value(), LaunchDisposition::Primary);

    LifecycleKernel secondary;
    LaunchRequest secondary_request;
    secondary_request.application_name = "ForwardedLaunchSecondary";
    secondary_request.requested_project_path = requested_project_path.string();
    secondary_request.safe_mode = primary_request.safe_mode;
    secondary_request.headless = primary_request.headless;

    auto secondary_begin_future = std::async(std::launch::async,
                                             [&secondary, secondary_request]() {
                                                 return secondary.begin_launch(secondary_request);
                                             });

    const auto requests = wait_for_launch_requests(primary);
    ASSERT_TRUE(requests.ok());
    ASSERT_EQ(requests.value().size(), static_cast<size_t>(1));

    const auto& request = requests.value().front();
    ASSERT_TRUE(!request.request_id.is_nil());
    ASSERT_EQ(request.application_name, secondary_request.application_name);
    ASSERT_EQ(request.requested_project_path, expected_project_path);
    ASSERT_EQ(request.working_dir, expected_working_dir);
    ASSERT_TRUE(request.command_line.empty());
    ASSERT_TRUE(request.restore_previous_session);
    ASSERT_TRUE(!request.suppress_recovery);
    ASSERT_TRUE(request.safe_mode);
    ASSERT_TRUE(request.headless);

    const auto compatibility = hola::app::evaluate_forwarded_launch_contract(request.safe_mode,
                                                                             request.headless,
                                                                             primary_request.safe_mode,
                                                                             primary_request.headless);
    ASSERT_TRUE(compatibility.compatible);
    ASSERT_EQ(compatibility.compatibility, "compatible");
    ASSERT_EQ(compatibility.incompatible_detail, "");

    const bool accepted = compatibility.compatible && !request.requested_project_path.empty();
    const std::string status = accepted ? std::string(kAcceptedStatus) : "rejected";
    const std::string detail = accepted ? std::string(kAcceptedDetail) : std::string{};
    ASSERT_TRUE(accepted);
    ASSERT_EQ(status, std::string(kAcceptedStatus));
    ASSERT_EQ(detail, std::string(kAcceptedDetail));
    ASSERT_TRUE(primary.acknowledge_launch_request(request.request_id, accepted, detail).ok());

    ASSERT_EQ(secondary_begin_future.wait_for(std::chrono::seconds(3)),
              std::future_status::ready);
    const auto secondary_begin = secondary_begin_future.get();
    ASSERT_TRUE(secondary_begin.ok());
    ASSERT_EQ(secondary_begin.value(), LaunchDisposition::ForwardedToPrimary);

    ASSERT_TRUE(primary.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(primary.finish_shutdown().ok());
    return true;
}
