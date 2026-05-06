#include "hola/animation/production_session.h"
#include "hola/animation/motion_graphics_bridge.h"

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

void assert_animation_production_types_registered() {
    auto& registry = TypeRegistry::instance();

    require(registry.find_by_name("hola.animation.AnimationDocument") == nullptr,
            "animation production contract types should start unregistered");

    AnimationDocument document("Direction09 Contract Smoke");
    const size_t size_after_document_registration = registry.size();

    require(registry.find_by_name("hola.animation.AnimationObject") != nullptr,
            "missing registered dependency type: hola.animation.AnimationObject");
    require(registry.find_by_name("hola.node.ObjectRef") != nullptr,
            "missing registered dependency type: hola.node.ObjectRef");
    require_registered("hola.animation.BridgeManifestEntry");
    require_registered("hola.animation.BridgeManifest");
    require_registered("hola.animation.GovernanceReport");
    require_registered("hola.animation.AnimationDocument");
    require_registered("hola.animation.AnimationWorkflowKind");
    require_registered("hola.animation.AnimationBackgroundTaskSummary");
    require_registered("hola.animation.AnimationProductionSessionOptions");
    require_registered("hola.animation.AnimationWorkspaceBindingContext");
    require_registered("hola.animation.AnimationWorkspaceEntryView");
    require_registered("hola.animation.AnimationGovernanceSnapshot");
    require_registered("hola.animation.AnimationWorkflowRequest");
    require_registered("hola.animation.AnimationWorkflowSession");
    require_registered("hola.animation.AnimationWorkflowCommitReport");
    require_registered("hola.animation.AnimationProductionSession");
    require_registered("hola.animation.MotionGraphicsTemplateParameter");
    require_registered("hola.animation.MotionGraphicsValueSourceKind");
    require_registered("hola.animation.MotionGraphicsValueSource");
    require_registered("hola.animation.MotionGraphicsChannelDescriptor");
    require_registered("hola.animation.MotionGraphicsAnimationDescriptor");
    require_registered("hola.animation.MotionGraphicsObjectDescriptor");
    require_registered("hola.animation.MotionGraphicsTemplateDescriptor");
    require_registered("hola.animation.MotionGraphicsInstanceEntry.ChannelEntry");
    require_registered("hola.animation.MotionGraphicsInstanceEntry");
    require_registered("hola.animation.MotionGraphicsInstanceParameterEntry");
    require_registered("hola.animation.MotionGraphicsInstanceManifest");
    require_registered("hola.animation.MotionGraphicsInstantiationOptions");

    AnimationProductionSession session(&document, nullptr);
    (void)session;
    require(registry.size() == size_after_document_registration,
            "animation production session auto-registration must be idempotent");

    register_animation_motion_graphics_types();
    require(registry.size() == size_after_document_registration,
            "explicit animation motion graphics type registration must be idempotent");

    register_animation_production_types();
    require(registry.size() == size_after_document_registration,
            "explicit animation production type registration must be idempotent");

    register_animation_production_types();
    require(registry.size() == size_after_document_registration,
            "repeated animation production type registration must be idempotent");
}

} // namespace

int main() {
    assert_animation_production_types_registered();
    return 0;
}
