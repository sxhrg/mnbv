#pragma once

#include "hola/core/lifecycle_bridge.h"
#include "hola/core/status.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::core {

struct LaunchPipelineStep {
    std::string key;
    std::string module = "app";
    std::string component;
    std::string service_name;
    SemanticVersion service_version{1, 0, 0};
    std::string service_contract;
    std::string service_endpoint;
    std::vector<std::string> service_capabilities;
    BootStage stage = BootStage::Idle;
    bool required = true;
    std::string begin_detail;
};

struct LaunchPipelineOutcome {
    ModuleAssemblyState component_state = ModuleAssemblyState::Ready;
    std::optional<ServiceState> service_state;
    std::string detail;
};

class LaunchPipeline {
public:
    explicit LaunchPipeline(LifecycleKernel* lifecycle = nullptr) : bridge_(lifecycle) {}

    void attach(LifecycleKernel* lifecycle) { bridge_.attach(lifecycle); }
    LifecycleKernel* lifecycle() const { return bridge_.lifecycle(); }
    bool available() const { return bridge_.available(); }

    Result<void> update_step(const LaunchPipelineStep& step,
                             ModuleAssemblyState state,
                             std::string_view detail = {},
                             std::optional<ServiceState> service_state = std::nullopt) const;

    Result<LaunchPipelineOutcome> run_step(
        const LaunchPipelineStep& step,
        const std::function<Result<LaunchPipelineOutcome>()>& task) const;

private:
    LifecycleBridge bridge_;
};

bool launch_pipeline_step_success(ModuleAssemblyState state);

} // namespace hola::core
