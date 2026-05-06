#include "hola/core/launch_pipeline.h"

#include <utility>

namespace hola::core {

namespace {

constexpr std::string_view kDomain = "core.launch_pipeline";

std::string step_begin_detail(const LaunchPipelineStep& step) {
    if (!step.begin_detail.empty()) {
        return step.begin_detail;
    }
    if (!step.component.empty()) {
        return step.component;
    }
    if (!step.key.empty()) {
        return step.key;
    }
    return "launch step";
}

std::string step_finish_detail(const LaunchPipelineStep& step,
                               const LaunchPipelineOutcome& outcome) {
    if (!outcome.detail.empty()) {
        return outcome.detail;
    }
    if (!step.begin_detail.empty()) {
        return step.begin_detail;
    }
    return "completed";
}

LifecycleComponentDescriptor component_descriptor(const LaunchPipelineStep& step) {
    LifecycleComponentDescriptor descriptor;
    descriptor.key = step.key;
    descriptor.module = step.module.empty() ? "app" : step.module;
    descriptor.component = step.component.empty() ? step.key : step.component;
    descriptor.required = step.required;
    descriptor.service_name = step.service_name;
    descriptor.service_version = step.service_version;
    descriptor.service_contract = step.service_contract;
    descriptor.service_endpoint = step.service_endpoint;
    descriptor.service_capabilities = step.service_capabilities;
    return descriptor;
}

} // namespace

Result<void> LaunchPipeline::update_step(const LaunchPipelineStep& step,
                                         ModuleAssemblyState state,
                                         std::string_view detail,
                                         std::optional<ServiceState> service_state) const {
    if (!bridge_.available()) {
        return Status::failed_precondition("lifecycle kernel is unavailable",
                                           std::string(kDomain));
    }
    if (step.key.empty()) {
        return {};
    }

    return bridge_.set_component_state(component_descriptor(step), state, detail, service_state);
}

Result<LaunchPipelineOutcome> LaunchPipeline::run_step(
    const LaunchPipelineStep& step,
    const std::function<Result<LaunchPipelineOutcome>()>& task) const {
    auto* kernel = bridge_.lifecycle();
    if (kernel == nullptr) {
        return Status::failed_precondition("lifecycle kernel is unavailable",
                                           std::string(kDomain));
    }
    if (!task) {
        return Status::invalid_argument("launch pipeline task is empty", std::string(kDomain));
    }

    std::optional<LifecycleStageScope> stage_scope;
    if (step.stage != BootStage::Idle) {
        stage_scope.emplace(kernel, step.stage, step_begin_detail(step));
    }
    HOLA_TRY(update_step(step, ModuleAssemblyState::Starting, step_begin_detail(step)));

    auto result = task();
    if (!result.ok()) {
        const std::string detail = result.error().to_string();
        (void)update_step(step,
                          ModuleAssemblyState::Failed,
                          detail,
                          step.service_name.empty()
                              ? std::nullopt
                              : std::optional<ServiceState>(ServiceState::Failed));
        if (stage_scope.has_value()) {
            (void)stage_scope->finish(false, detail);
        }
        return result.error();
    }

    LaunchPipelineOutcome outcome = std::move(result.value());
    outcome.detail = step_finish_detail(step, outcome);
    HOLA_TRY(update_step(step, outcome.component_state, outcome.detail, outcome.service_state));
    if (stage_scope.has_value()) {
        HOLA_TRY(stage_scope->finish(launch_pipeline_step_success(outcome.component_state),
                                     outcome.detail));
    }
    return outcome;
}

bool launch_pipeline_step_success(ModuleAssemblyState state) {
    return state != ModuleAssemblyState::Failed;
}

} // namespace hola::core
