#include "hola/animation/object_model.h"

#include "hola/core/type_meta.h"

#include <mutex>
#include <string_view>

namespace hola::animation {
namespace {

const SemanticVersion kAnimationObjectModelTypeVersion{1, 2, 0};

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name), kAnimationObjectModelTypeVersion));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Runtime metadata registration is best-effort for animation object model contracts.
    }
}

} // namespace

void register_animation_object_model_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        node::register_object_model_types();

        register_named_type<BridgeDescriptor::Kind>("hola.animation.BridgeDescriptor.Kind");
        register_named_type<BridgeTimeContext>("hola.animation.BridgeTimeContext");
        register_named_type<BridgeDescriptor>("hola.animation.BridgeDescriptor");
        register_named_type<GovernanceRules>("hola.animation.GovernanceRules");
        register_named_type<AuditEntry>("hola.animation.AuditEntry");
        register_named_type<Diagnostic>("hola.animation.Diagnostic");
        register_named_type<ValidationIssue>("hola.animation.ValidationIssue");
        register_named_type<ValidationReport>("hola.animation.ValidationReport");
        register_named_type<TimePropertyBridgeEntry>("hola.animation.TimePropertyBridgeEntry");
        register_named_type<TimePropertyManifest>("hola.animation.TimePropertyManifest");
        register_named_type<SourceKind>("hola.animation.SourceKind");
        register_named_type<TimeWrapMode>("hola.animation.TimeWrapMode");
        register_named_type<ChannelTimeModel>("hola.animation.ChannelTimeModel");
        register_named_type<AnimationChannel>("hola.animation.AnimationChannel");
        register_named_type<AnimationObject>("hola.animation.AnimationObject");
        register_named_type<EvaluationOptions>("hola.animation.EvaluationOptions");
        register_named_type<BatchRequest>("hola.animation.BatchRequest");
        register_named_type<BatchReport>("hola.animation.BatchReport");
        register_named_type<VersionSnapshot>("hola.animation.VersionSnapshot");
        register_named_type<RecoveryPoint>("hola.animation.RecoveryPoint");
        register_named_type<BackgroundTaskState>("hola.animation.BackgroundTaskState");
        register_named_type<BackgroundTask>("hola.animation.BackgroundTask");
    });
}

} // namespace hola::animation
