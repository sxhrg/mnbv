#include "hola/animation/object_model.h"

#include "hola/core/type_meta.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

using namespace hola;
using namespace hola::animation;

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

void require_registered(std::string_view name) {
    const auto* meta = TypeRegistry::instance().find_by_name(name);
    require(meta != nullptr, "missing registered type: " + std::string(name));
    require(meta->version.to_string() == "1.2.0",
            "unexpected schema version for: " + std::string(name));
}

void assert_animation_object_model_types() {
    auto& registry = TypeRegistry::instance();

    register_animation_object_model_types();
    const size_t size_after_first_registration = registry.size();

    require(registry.find_by_name("hola.node.ObjectRef") != nullptr,
            "missing registered dependency type: hola.node.ObjectRef");
    require_registered("hola.animation.BridgeDescriptor.Kind");
    require_registered("hola.animation.BridgeTimeContext");
    require_registered("hola.animation.BridgeDescriptor");
    require_registered("hola.animation.GovernanceRules");
    require_registered("hola.animation.AuditEntry");
    require_registered("hola.animation.Diagnostic");
    require_registered("hola.animation.ValidationIssue");
    require_registered("hola.animation.ValidationReport");
    require_registered("hola.animation.TimePropertyBridgeEntry");
    require_registered("hola.animation.TimePropertyManifest");
    require_registered("hola.animation.SourceKind");
    require_registered("hola.animation.TimeWrapMode");
    require_registered("hola.animation.ChannelTimeModel");
    require_registered("hola.animation.AnimationChannel");
    require_registered("hola.animation.AnimationObject");
    require_registered("hola.animation.EvaluationOptions");
    require_registered("hola.animation.BatchRequest");
    require_registered("hola.animation.BatchReport");
    require_registered("hola.animation.VersionSnapshot");
    require_registered("hola.animation.RecoveryPoint");
    require_registered("hola.animation.BackgroundTaskState");
    require_registered("hola.animation.BackgroundTask");

    register_animation_object_model_types();
    require(registry.size() == size_after_first_registration,
            "animation object model type registration must be idempotent");
}

} // namespace

int main() {
    assert_animation_object_model_types();
    return 0;
}
