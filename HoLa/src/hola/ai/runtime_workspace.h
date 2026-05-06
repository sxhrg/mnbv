#pragma once

#include "hola/core/stable_id.h"
#include "hola/ml/runtime_workspace.h"

#include <algorithm>
#include <string>

namespace hola::ai {

using RuntimeWorkspace = ml::RuntimeWorkspace;
using RuntimeWorkspaceId = ml::RuntimeWorkspaceId;
using RuntimeWorkflowId = ml::RuntimeWorkflowId;
using RuntimeBatchRecordId = ml::RuntimeBatchRecordId;
using RuntimeModelId = ml::RuntimeModelId;
using RuntimeTensorId = ml::RuntimeTensorId;
using RuntimeExecutionObjectId = ml::RuntimeExecutionObjectId;
using RuntimeRecoveryCaseId = ml::RuntimeRecoveryCaseId;
using RuntimeBackgroundTaskId = ml::RuntimeBackgroundTaskId;

using RuntimeWorkspaceObjectKind = ml::RuntimeWorkspaceObjectKind;
using RuntimeBridgeKind = ml::RuntimeBridgeKind;
using RuntimeApprovalState = ml::RuntimeApprovalState;
using RuntimeDeliveryState = ml::RuntimeDeliveryState;
using RuntimeBackgroundTaskState = ml::RuntimeBackgroundTaskState;
using RuntimeBackgroundTaskKind = ml::RuntimeBackgroundTaskKind;
using RuntimeGovernanceReadiness = ml::RuntimeGovernanceReadiness;
using RuntimeSeverity = ml::RuntimeSeverity;
using RuntimeExecutionState = ml::RuntimeExecutionState;
using RuntimeBatchState = ml::RuntimeBatchState;
using RuntimeRecoveryState = ml::RuntimeRecoveryState;
using RuntimeLineageEdgeKind = ml::RuntimeLineageEdgeKind;

using RuntimeWorkspaceObjectHandle = ml::RuntimeWorkspaceObjectHandle;
using RuntimeLineageEdge = ml::RuntimeLineageEdge;
using RuntimeLineageSnapshot = ml::RuntimeLineageSnapshot;
using RuntimeLifecycleState = ml::RuntimeLifecycleState;
using RuntimeLifecycleUpdate = ml::RuntimeLifecycleUpdate;
using RuntimeBridgeRef = ml::RuntimeBridgeRef;
using RuntimeBridgeBindingView = ml::RuntimeBridgeBindingView;
using RuntimeTensorContract = ml::RuntimeTensorContract;
using RuntimeGovernanceRules = ml::RuntimeGovernanceRules;
using RuntimeWorkspaceArchivePaths = ml::RuntimeWorkspaceArchivePaths;
using RuntimeModelRegistration = ml::RuntimeModelRegistration;
using RuntimeWorkflowCreateInfo = ml::RuntimeWorkflowCreateInfo;
using RuntimeTensorStageInfo = ml::RuntimeTensorStageInfo;
using RuntimeInputBinding = ml::RuntimeInputBinding;
using RuntimeWorkflowRunRequest = ml::RuntimeWorkflowRunRequest;
using RuntimeBatchSubmitInfo = ml::RuntimeBatchSubmitInfo;
using RuntimeBatchHandoff = ml::RuntimeBatchHandoff;

using RuntimeModelObject = ml::RuntimeModelObject;
using RuntimeModelRevisionRecord = ml::RuntimeModelRevisionRecord;
using RuntimeWorkflowObject = ml::RuntimeWorkflowObject;
using RuntimeWorkflowRevisionRecord = ml::RuntimeWorkflowRevisionRecord;
using RuntimeTensorObject = ml::RuntimeTensorObject;
using RuntimeTensorRevisionRecord = ml::RuntimeTensorRevisionRecord;
using RuntimeExecutionObject = ml::RuntimeExecutionObject;
using RuntimeBatchObject = ml::RuntimeBatchObject;
using RuntimeRecoveryCase = ml::RuntimeRecoveryCase;
using RuntimeWorkspaceAuditRecord = ml::RuntimeWorkspaceAuditRecord;
using RuntimeBackgroundTaskRecord = ml::RuntimeBackgroundTaskRecord;
using RuntimeWorkspaceDiagnostics = ml::RuntimeWorkspaceDiagnostics;
using RuntimeGovernanceFinding = ml::RuntimeGovernanceFinding;
using RuntimeGovernanceReport = ml::RuntimeGovernanceReport;

inline RuntimeBridgeRef make_image_bridge(const StableId& object_id,
                                          std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::ImageDocument,
                                      "core.img.document",
                                      "hola.img.ImageDocument",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_image_bridge(std::string external_key,
                                          std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::ImageDocument,
                                        "core.img.document",
                                        "hola.img.ImageDocument",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline RuntimeBridgeRef make_audio_bridge(const StableId& object_id,
                                          std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::AudioObject,
                                      "core.audio.object",
                                      "hola.audio.AudioProjectObject",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_audio_bridge(std::string external_key,
                                          std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::AudioObject,
                                        "core.audio.object",
                                        "hola.audio.AudioProjectObject",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline RuntimeBridgeRef make_video_bridge(const StableId& object_id,
                                          std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::VideoObject,
                                      "core.video.object",
                                      "hola.video.VideoObject",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_video_bridge(std::string external_key,
                                          std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::VideoObject,
                                        "core.video.object",
                                        "hola.video.VideoObject",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline RuntimeBridgeRef make_timeline_bridge(const StableId& object_id,
                                             std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::TimelineNode,
                                      "core.timeline.node",
                                      "hola.timeline.Node",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_timeline_bridge(std::string external_key,
                                             std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::TimelineNode,
                                        "core.timeline.node",
                                        "hola.timeline.Node",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline RuntimeBridgeRef make_project_bridge(const StableId& object_id,
                                            std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::Project,
                                      "core.project",
                                      "hola.project.Project",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_project_bridge(std::string external_key,
                                            std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::Project,
                                        "core.project",
                                        "hola.project.Project",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline RuntimeBridgeRef make_history_bridge(const StableId& object_id,
                                            std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "hola.history.Record",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_history_bridge(std::string external_key,
                                            std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::HistoryRecord,
                                        "core.history",
                                        "hola.history.Record",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline RuntimeBridgeRef make_timeline_clip_bridge(const StableId& object_id,
                                                  std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::TimelineClip,
                                      "core.timeline.clip",
                                      "hola.timeline.Clip",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_timeline_clip_bridge(std::string external_key,
                                                  std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::TimelineClip,
                                        "core.timeline.clip",
                                        "hola.timeline.Clip",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline RuntimeBridgeRef make_delivery_bridge(const StableId& object_id,
                                             std::string display_name = {}) {
    return ml::make_object_bridge_ref(RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "hola.delivery.Package",
                                      object_id,
                                      std::move(display_name));
}

inline RuntimeBridgeRef make_delivery_bridge(std::string external_key,
                                             std::string display_name = {}) {
    return ml::make_external_bridge_ref(RuntimeBridgeKind::DeliveryPackage,
                                        "core.delivery.package",
                                        "hola.delivery.Package",
                                        std::move(external_key),
                                        std::move(display_name));
}

inline void append_unique_bridge(std::vector<RuntimeBridgeRef>& bridges,
                                 RuntimeBridgeRef bridge) {
    const std::string key = bridge.dedupe_key();
    const auto duplicate = std::find_if(
        bridges.begin(),
        bridges.end(),
        [&key](const RuntimeBridgeRef& existing) {
            return existing.dedupe_key() == key;
        });
    if (duplicate == bridges.end()) {
        bridges.push_back(std::move(bridge));
    }
}

inline std::vector<RuntimeBridgeRef> make_route_bridges(
    const node::ObjectLifecycleRoute& route) {
    std::vector<RuntimeBridgeRef> bridges;
    const auto append_anchor_bridges =
        [&bridges](const node::LifecycleAnchor& anchor,
                   auto make_object,
                   auto make_external) {
            if (!anchor.object_id.is_nil()) {
                append_unique_bridge(bridges, make_object(anchor.object_id));
            }
            if (!anchor.external_locator.empty()) {
                append_unique_bridge(bridges, make_external(anchor.external_locator));
            }
        };

    append_anchor_bridges(
        route.project,
        [](const StableId& object_id) { return make_project_bridge(object_id); },
        [](std::string external_key) { return make_project_bridge(std::move(external_key)); });
    append_anchor_bridges(
        route.timeline,
        [](const StableId& object_id) { return make_timeline_bridge(object_id); },
        [](std::string external_key) { return make_timeline_bridge(std::move(external_key)); });
    append_anchor_bridges(
        route.history,
        [](const StableId& object_id) { return make_history_bridge(object_id); },
        [](std::string external_key) { return make_history_bridge(std::move(external_key)); });
    append_anchor_bridges(
        route.delivery,
        [](const StableId& object_id) { return make_delivery_bridge(object_id); },
        [](std::string external_key) { return make_delivery_bridge(std::move(external_key)); });

    return bridges;
}

inline std::vector<RuntimeBridgeRef> merge_runtime_bridges(
    const std::vector<RuntimeBridgeRef>& first,
    const std::vector<RuntimeBridgeRef>& second) {
    std::vector<RuntimeBridgeRef> merged = first;
    for (const auto& bridge : second) {
        append_unique_bridge(merged, bridge);
    }
    return merged;
}

inline std::vector<RuntimeBridgeRef> merge_runtime_bridges(
    const node::ObjectLifecycleRoute& route,
    const std::vector<RuntimeBridgeRef>& bridges) {
    return merge_runtime_bridges(bridges, make_route_bridges(route));
}

} // namespace hola::ai
