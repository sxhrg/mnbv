#include "test_framework.h"

#include "hola/core/launch_pipeline.h"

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

TEST(launch_pipeline_publishes_service_contract_on_success) {
    const auto runtime_root = make_runtime_root("hola_launch_pipeline_success");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LaunchPipelineSuccess";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    LaunchPipeline pipeline(&kernel);
    LaunchPipelineStep step;
    step.key = "render.bootstrap";
    step.module = "render";
    step.component = "bootstrap";
    step.service_name = "render.bootstrap";
    step.service_contract = "hola.render.bootstrap";
    step.service_endpoint = "ipc://render/bootstrap";
    step.service_capabilities = {"frame_graph", "render"};
    step.stage = BootStage::Services;
    step.required = true;
    step.begin_detail = "render bootstrap";

    const auto result = pipeline.run_step(step, []() -> Result<LaunchPipelineOutcome> {
        LaunchPipelineOutcome outcome;
        outcome.component_state = ModuleAssemblyState::Ready;
        outcome.service_state = ServiceState::Running;
        outcome.detail = "bootstrap ready";
        return outcome;
    });
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().component_state, ModuleAssemblyState::Ready);

    const auto record = kernel.module_record("render.bootstrap");
    ASSERT_TRUE(record.has_value());
    ASSERT_EQ(record->state, ModuleAssemblyState::Ready);

    const auto service = kernel.resolve_service("render.bootstrap");
    ASSERT_TRUE(service.has_value());
    ASSERT_EQ(service->contract, std::string("hola.render.bootstrap"));
    ASSERT_EQ(service->endpoint, std::string("ipc://render/bootstrap"));

    const auto capability = kernel.discover_services_by_capability("frame_graph");
    ASSERT_EQ(capability.size(), static_cast<size_t>(1));
    ASSERT_EQ(capability[0].name, std::string("render.bootstrap"));

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());
    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(launch_pipeline_marks_failed_service_undiscoverable) {
    const auto runtime_root = make_runtime_root("hola_launch_pipeline_failure");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel kernel;
    LaunchRequest request;
    request.application_name = "LaunchPipelineFailure";
    ASSERT_TRUE(kernel.begin_launch(request).ok());

    LaunchPipeline pipeline(&kernel);
    LaunchPipelineStep step;
    step.key = "codec.bootstrap";
    step.module = "codec";
    step.component = "bootstrap";
    step.service_name = "codec.bootstrap";
    step.service_contract = "hola.codec.bootstrap";
    step.service_endpoint = "ipc://codec/bootstrap";
    step.service_capabilities = {"decode"};
    step.stage = BootStage::Services;
    step.required = true;
    step.begin_detail = "codec bootstrap";

    const auto result = pipeline.run_step(step, []() -> Result<LaunchPipelineOutcome> {
        return Status::failed_precondition("decoder init failed", "tests");
    });
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::FailedPrecondition);

    const auto record = kernel.module_record("codec.bootstrap");
    ASSERT_TRUE(record.has_value());
    ASSERT_EQ(record->state, ModuleAssemblyState::Failed);

    ASSERT_TRUE(!kernel.resolve_service("codec.bootstrap").has_value());
    ASSERT_EQ(kernel.discover_services_by_contract("hola.codec.bootstrap").size(), static_cast<size_t>(0));

    ASSERT_TRUE(kernel.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(kernel.finish_shutdown().ok());
    std::filesystem::remove_all(runtime_root);
    return true;
}
