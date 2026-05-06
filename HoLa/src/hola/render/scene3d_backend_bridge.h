#pragma once

#include "hola/core/rational.h"
#include "hola/core/json_writer.h"
#include "hola/node/object_model.h"
#include "hola/render/device_backend_document.h"
#include "hola/render/device_backend_system.h"
#include "hola/scene3d/renderer3d.h"

namespace hola::render {

struct Scene3DDeviceBackendBinding {
    DeviceBackendDocumentId document_id;
    StableId workspace_id;
    node::ObjectRef document_ref;
    node::ObjectLifecycleRoute lifecycle_route;
    std::string name = "Scene3D";
    std::string actor = "system";
    std::string summary;
    Rational time;
    std::string execution_mode = "runtime";
    StableId scene_object_id;
    StableId project_id;
    StableId timeline_id;
    StableId history_id;
    StableId delivery_id;
    StableId profile_id;
    bool created_profile = false;
    bool staged_update = false;
    bool lifecycle_bound = false;
    bool background_batch = false;
    bool require_compute = false;
    std::optional<DeviceBackendProfile> profile;
    std::optional<DeviceBackendDraft> draft;
    DeviceBackendBridgeRecord bridge;
};

inline DeviceBackendIntent make_scene3d_device_backend_intent(
    std::string_view name,
    const scene3d::RenderSettings& settings,
    StableId project_id = {},
    StableId timeline_id = {},
    StableId history_id = {},
    StableId delivery_id = {},
    bool background_batch = false,
    bool require_compute = false) {
    DeviceBackendIntent intent;
    intent.project_id = project_id;
    intent.timeline_id = timeline_id;
    intent.history_id = history_id;
    intent.delivery_id = delivery_id;
    intent.name = std::string(name);
    intent.audit_subject = "scene3d";
    intent.mode = background_batch
        ? DeviceBackendMode::Delivery
        : DeviceBackendMode::ScenePlayback;
    intent.preferred_backends = {
        GpuBackend::D3D12,
        GpuBackend::Vulkan,
        GpuBackend::Metal,
    };
    intent.capabilities.require_compute =
        require_compute
        || (!settings.wireframe
            && static_cast<i64>(settings.width) * static_cast<i64>(settings.height)
                >= 3840LL * 2160LL);
    intent.capabilities.minimum_vram_bytes =
        static_cast<u64>(settings.width > 0 ? settings.width : 1920)
        * static_cast<u64>(settings.height > 0 ? settings.height : 1080)
        * 8ULL;
    intent.target_width = settings.width;
    intent.target_height = settings.height;
    intent.allow_degraded_mode = true;
    intent.preserve_active_backend = true;
    intent.background_safe = background_batch;
    return intent;
}

inline DeviceBackendBridgeRecord make_scene3d_device_backend_bridge(
    const StableId& profile_id,
    std::string_view bridge_key,
    const scene3d::RenderSettings& settings,
    StableId scene_object_id = {},
    const node::ObjectLifecycleRoute& route = {},
    StableId project_object_id = {},
    StableId timeline_object_id = {},
    StableId history_object_id = {},
    StableId delivery_object_id = {},
    std::string_view source_route = "scene3d.render.settings",
    std::string_view target_route = "render.device_backend.intent",
    bool background_batch = false,
    bool require_compute = false,
    std::string_view request_name = {},
    std::string_view actor = {},
    std::string_view summary = {},
    Rational time = {},
    std::string_view execution_mode = "runtime") {
    if (project_object_id.is_nil()) {
        project_object_id = route.project.object_id;
    }
    if (timeline_object_id.is_nil()) {
        timeline_object_id = route.timeline.object_id;
    }
    if (history_object_id.is_nil()) {
        history_object_id = route.history.object_id;
    }
    if (delivery_object_id.is_nil()) {
        delivery_object_id = route.delivery.object_id;
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("name", std::string(request_name));
    writer.write("actor", actor.empty() ? "system" : std::string(actor));
    writer.write("summary", std::string(summary));
    writer.write("time_num", time.num());
    writer.write("time_den", time.den());
    writer.write(
        "execution_mode",
        execution_mode.empty() ? "runtime" : std::string(execution_mode));
    writer.write("scene_object_id", scene_object_id.to_string());
    writer.write("project_object_id", project_object_id.to_string());
    writer.write("timeline_object_id", timeline_object_id.to_string());
    writer.write("history_object_id", history_object_id.to_string());
    writer.write("delivery_object_id", delivery_object_id.to_string());
    writer.write("width", static_cast<i64>(settings.width));
    writer.write("height", static_cast<i64>(settings.height));
    writer.write("wireframe", settings.wireframe);
    writer.write("backface_cull", settings.backface_cull);
    writer.write("ambient_light", static_cast<f64>(settings.ambient_light));
    writer.write("background_r", static_cast<f64>(settings.background_color.x));
    writer.write("background_g", static_cast<f64>(settings.background_color.y));
    writer.write("background_b", static_cast<f64>(settings.background_color.z));
    writer.write("background_batch", background_batch);
    writer.write("require_compute", require_compute);
    writer.end_object();

    DeviceBackendBridgeRecord bridge;
    bridge.profile_id = profile_id;
    bridge.bridge_key = bridge_key.empty()
        ? "scene3d.device_backend"
        : std::string(bridge_key);
    bridge.source_route = std::string(source_route);
    bridge.target_route = std::string(target_route);
    bridge.payload = writer.to_string();
    return bridge;
}

inline Result<Scene3DDeviceBackendBinding> bind_scene3d_device_backend(
    DeviceBackendDocument& document,
    std::string_view name,
    const scene3d::RenderSettings& settings,
    const node::ObjectLifecycleRoute& route = {},
    StableId profile_id = {},
    StableId scene_object_id = {},
    std::string_view actor = {},
    std::string_view summary = {},
    bool stage_update = true,
    bool background_batch = false,
    bool require_compute = false,
    StableId project_id = {},
    StableId timeline_id = {},
    StableId history_id = {},
    StableId delivery_id = {},
    std::string_view bridge_key = {},
    std::string_view source_route = "scene3d.render.settings",
    std::string_view target_route = "render.device_backend.intent",
    Rational time = {},
    std::string_view execution_mode = "runtime") {
    if (route.is_bound()) {
        HOLA_TRY(route.validate());
    }

    if (project_id.is_nil() && !route.project.object_id.is_nil()) {
        project_id = route.project.object_id;
    }
    if (timeline_id.is_nil() && !route.timeline.object_id.is_nil()) {
        timeline_id = route.timeline.object_id;
    }
    if (history_id.is_nil() && !route.history.object_id.is_nil()) {
        history_id = route.history.object_id;
    }
    if (delivery_id.is_nil() && !route.delivery.object_id.is_nil()) {
        delivery_id = route.delivery.object_id;
    }

    auto intent = make_scene3d_device_backend_intent(
        name,
        settings,
        project_id,
        timeline_id,
        history_id,
        delivery_id,
        background_batch,
        require_compute);

    Scene3DDeviceBackendBinding binding;
    binding.document_id = document.id();
    binding.workspace_id = document.workspace_id();
    binding.document_ref = document.to_ref();
    binding.lifecycle_route = route;
    binding.name = name.empty() ? "Scene3D" : std::string(name);
    binding.actor = actor.empty() ? "system" : std::string(actor);
    binding.summary = std::string(summary);
    binding.time = time;
    binding.execution_mode = execution_mode.empty()
        ? "runtime"
        : std::string(execution_mode);
    binding.scene_object_id = scene_object_id;
    binding.project_id = project_id;
    binding.timeline_id = timeline_id;
    binding.history_id = history_id;
    binding.delivery_id = delivery_id;
    binding.lifecycle_bound = route.is_bound();
    binding.background_batch = background_batch;
    binding.require_compute = require_compute;
    auto rollback_binding = [&](const Status& status) -> Result<Scene3DDeviceBackendBinding> {
        if (binding.profile_id.is_nil()) {
            return status;
        }
        if (binding.staged_update) {
            (void)document.discard_draft(binding.profile_id, actor);
        }
        if (binding.created_profile) {
            (void)document.erase_profile(binding.profile_id, actor, "scene3d binding rollback");
        }
        return status;
    };

    if (profile_id.is_nil()) {
        auto created = document.create_profile(name, intent, actor, summary);
        if (!created.ok()) {
            return created.error();
        }
        binding.profile_id = created.value().profile_id;
        binding.created_profile = true;
        binding.profile = created.value();
    } else {
        binding.profile_id = profile_id;
        if (stage_update) {
            auto staged = document.stage_profile_update(
                profile_id,
                intent,
                summary.empty() ? "scene3d bridge update" : summary,
                actor);
            if (!staged.ok()) {
                return staged.error();
            }
            binding.staged_update = true;
            binding.draft = staged.value();
        } else {
            auto stored = document.profile(profile_id);
            if (!stored.has_value()) {
                return Status::not_found("Scene3D device backend profile not found", "render.scene3d_bridge");
            }

            DeviceBackendProfile updated = *stored;
            updated.intent = intent;
            auto upsert = document.upsert_profile(
                updated,
                actor,
                summary.empty() ? "scene3d bridge update" : summary);
            if (!upsert.ok()) {
                return upsert.error();
            }
            binding.profile = document.profile(profile_id);
        }
    }

    if (route.is_bound()) {
        auto attached = document.attach_lifecycle_route(
            binding.profile_id,
            route,
            actor,
            summary.empty() ? "scene3d lifecycle attached" : summary);
        if (!attached.ok()) {
            return rollback_binding(attached.error());
        }
    }

    binding.bridge = make_scene3d_device_backend_bridge(
        binding.profile_id,
        bridge_key,
        settings,
        scene_object_id,
        route,
        project_id,
        timeline_id,
        history_id,
        delivery_id,
        source_route,
        target_route,
        background_batch,
        require_compute,
        binding.name,
        binding.actor,
        binding.summary,
        binding.time,
        binding.execution_mode);
    auto bridge_result = document.attach_bridge(
        binding.profile_id,
        binding.bridge,
        actor,
        summary.empty() ? "scene3d bridge attached" : summary);
    if (!bridge_result.ok()) {
        return rollback_binding(bridge_result.error());
    }

    return binding;
}

} // namespace hola::render
