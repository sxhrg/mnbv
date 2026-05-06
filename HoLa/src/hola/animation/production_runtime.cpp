#include "hola/animation/production_session.h"
#include "hola/animation/motion_graphics_bridge.h"

#include "hola/core/type_meta.h"

#include <mutex>
#include <string_view>

namespace hola::animation {
namespace {

const SemanticVersion kAnimationProductionTypeVersion{1, 2, 0};

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name), kAnimationProductionTypeVersion));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Runtime metadata registration is best-effort for animation production contracts.
    }
}

} // namespace

void register_animation_production_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_animation_object_model_types();
        register_animation_motion_graphics_types();

        register_named_type<BridgeManifestEntry>("hola.animation.BridgeManifestEntry");
        register_named_type<BridgeManifest>("hola.animation.BridgeManifest");
        register_named_type<TimeBridgeApplicationEntry>(
            "hola.animation.TimeBridgeApplicationEntry");
        register_named_type<TimeBridgeApplicationManifest>(
            "hola.animation.TimeBridgeApplicationManifest");
        register_named_type<GovernanceReport>("hola.animation.GovernanceReport");
        register_named_type<AnimationDocument>("hola.animation.AnimationDocument");
        register_named_type<AnimationWorkflowKind>("hola.animation.AnimationWorkflowKind");
        register_named_type<AnimationBackgroundTaskSummary>(
            "hola.animation.AnimationBackgroundTaskSummary");
        register_named_type<AnimationProductionSessionOptions>(
            "hola.animation.AnimationProductionSessionOptions");
        register_named_type<AnimationWorkspaceBindingContext>(
            "hola.animation.AnimationWorkspaceBindingContext");
        register_named_type<AnimationWorkspaceEntryView>(
            "hola.animation.AnimationWorkspaceEntryView");
        register_named_type<AnimationGovernanceSnapshot>(
            "hola.animation.AnimationGovernanceSnapshot");
        register_named_type<AnimationWorkflowRequest>("hola.animation.AnimationWorkflowRequest");
        register_named_type<AnimationRecoveryWorkflowRequest>(
            "hola.animation.AnimationRecoveryWorkflowRequest");
        register_named_type<AnimationWorkflowSession>("hola.animation.AnimationWorkflowSession");
        register_named_type<AnimationWorkflowCommitReport>(
            "hola.animation.AnimationWorkflowCommitReport");
        register_named_type<AnimationProductionSession>(
            "hola.animation.AnimationProductionSession");
    });
}

} // namespace hola::animation
