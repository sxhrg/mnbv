#include "hola/render/device_backend_system.h"

#include "hola/gpu/device_caps.h"
#include "hola/render/device_backend_document.h"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <utility>

namespace hola::render {

namespace {

constexpr std::string_view kDomain = "render.device_backend.system";

struct ImportedProfilePayload {
    DeviceBackendProfile profile;
    std::optional<DeviceBackendDraft> draft;
};

struct DeviceBackendProbeContext {
    DeviceBackendProbe probe;
    std::optional<GpuDeviceInfo> device;
};

struct DeviceBackendSelectionAnalysis {
    std::vector<DeviceBackendProbeContext> probes;
    std::optional<size_t> matching_probe_index;
    std::optional<size_t> degraded_probe_index;
    std::optional<size_t> runtime_blocked_probe_index;
    std::optional<size_t> active_probe_index;
    std::optional<size_t> preserved_probe_index;
    size_t cpu_probe_index = 0;
};

i64 now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

i64 device_capability_score(const GpuDeviceInfo& info) {
    constexpr u64 kGiB = 1024ULL * 1024ULL * 1024ULL;

    i64 score = static_cast<i64>(info.tier) * 1'000'000;
    score += info.supports_compute ? 250'000 : 0;
    score += info.supports_video_decode ? 120'000 : 0;
    score += info.supports_video_encode ? 120'000 : 0;
    score += info.supports_f16 ? 40'000 : 0;
    score += info.supports_f64 ? 20'000 : 0;
    score += info.supports_int64_atomics ? 20'000 : 0;
    score += info.supports_bc_compression ? 10'000 : 0;
    score += info.supports_astc_compression ? 10'000 : 0;
    score += static_cast<i64>(std::min<u64>(info.vram_bytes / kGiB, 64ULL)) * 8'000;
    score += static_cast<i64>(std::min<u64>(info.shared_memory_bytes / kGiB, 256ULL)) * 50;
    score += static_cast<i64>(std::min<i32>(info.compute_units, 4'096)) * 8;
    score += static_cast<i64>(std::min<i32>(info.max_texture_size, 32'768));
    score += static_cast<i64>(std::min<i32>(info.max_compute_work_group_size, 4'096)) * 2;
    score += static_cast<i64>(std::min<i32>(info.max_compute_work_groups, 65'535));
    return score;
}

i64 device_detail_score(const GpuDeviceInfo& info) {
    i64 score = 0;
    score += !info.name.empty() ? 32 : 0;
    score += !info.vendor.empty() ? 16 : 0;
    score += !info.driver_version.empty() ? 16 : 0;
    score += !info.api.empty() ? 16 : 0;
    return score;
}

bool prefer_device_candidate(const GpuDeviceInfo& candidate, const GpuDeviceInfo& current) {
    const i64 candidate_score = device_capability_score(candidate);
    const i64 current_score = device_capability_score(current);
    if (candidate_score != current_score) {
        return candidate_score > current_score;
    }

    const i64 candidate_detail = device_detail_score(candidate);
    const i64 current_detail = device_detail_score(current);
    if (candidate_detail != current_detail) {
        return candidate_detail > current_detail;
    }

    if (candidate.vram_bytes != current.vram_bytes) {
        return candidate.vram_bytes > current.vram_bytes;
    }
    if (candidate.compute_units != current.compute_units) {
        return candidate.compute_units > current.compute_units;
    }

    return candidate.name < current.name;
}

void merge_backend_device(
    std::vector<GpuDeviceInfo>& merged_devices,
    GpuDeviceInfo candidate) {
    if (candidate.backend == GpuBackend::None) {
        return;
    }

    const auto existing = std::find_if(
        merged_devices.begin(),
        merged_devices.end(),
        [&](const GpuDeviceInfo& info) { return info.backend == candidate.backend; });
    if (existing == merged_devices.end()) {
        merged_devices.push_back(std::move(candidate));
        return;
    }

    if (prefer_device_candidate(candidate, *existing)) {
        *existing = std::move(candidate);
    }
}

std::vector<GpuDeviceInfo> enumerate_backend_devices() {
    std::vector<GpuDeviceInfo> merged_devices;

    const auto merge_devices = [&](std::vector<GpuDeviceInfo> devices) {
        for (auto& device : devices) {
            merge_backend_device(merged_devices, std::move(device));
        }
    };

    merge_devices(GpuDevice::enumerate());

    auto capability_devices = enumerate_devices();
    if (capability_devices.ok()) {
        merge_devices(std::move(capability_devices.value()));
    }

    return merged_devices;
}

void ensure_draft_identity(DeviceBackendDraft& draft, const StableId& workspace_id) {
    if (draft.draft_id.is_nil()) {
        draft.draft_id = StableId::generate();
    }
    draft.workspace_id = workspace_id;
    draft.staged_profile.workspace_id = workspace_id;
    if (draft.staged_profile.profile_id.is_nil()) {
        draft.staged_profile.profile_id = draft.profile_id;
    }
}

const char* gpu_backend_name(GpuBackend backend) {
    switch (backend) {
        case GpuBackend::None: return "CPU";
        case GpuBackend::Vulkan: return "Vulkan";
        case GpuBackend::D3D12: return "D3D12";
        case GpuBackend::Metal: return "Metal";
    }
    return "Unknown";
}

bool is_batch_like_mode(DeviceBackendMode mode) {
    return mode == DeviceBackendMode::BatchCompute
        || mode == DeviceBackendMode::Delivery;
}

bool supports_intent(const GpuDeviceInfo& info, const DeviceBackendIntent& intent) {
    if (intent.capabilities.require_compute && !info.supports_compute) {
        return false;
    }
    if (intent.capabilities.require_video_decode && !info.supports_video_decode) {
        return false;
    }
    if (intent.capabilities.require_video_encode && !info.supports_video_encode) {
        return false;
    }
    if (intent.capabilities.minimum_vram_bytes > 0
        && info.vram_bytes < intent.capabilities.minimum_vram_bytes) {
        return false;
    }
    return true;
}

std::vector<GpuBackend> ordered_backends(const std::vector<GpuBackend>& preferred_backends) {
    std::vector<GpuBackend> result;

    auto push_unique = [&](GpuBackend backend) {
        if (std::find(result.begin(), result.end(), backend) == result.end()) {
            result.push_back(backend);
        }
    };

    for (const auto backend : preferred_backends) {
        push_unique(backend);
    }

    push_unique(GpuBackend::D3D12);
    push_unique(GpuBackend::Vulkan);
    push_unique(GpuBackend::Metal);
    return result;
}

std::optional<GpuDeviceInfo> find_device_for_backend(
    const std::vector<GpuDeviceInfo>& devices,
    GpuBackend backend) {
    const auto it = std::find_if(
        devices.begin(),
        devices.end(),
        [&](const GpuDeviceInfo& info) { return info.backend == backend; });
    if (it == devices.end()) {
        return std::nullopt;
    }
    return *it;
}

std::string build_probe_message(const DeviceBackendProbe& probe) {
    if (!probe.available) {
        return "Backend is not available on this machine.";
    }

    std::string message = probe.meets_requirements
        ? "Backend satisfies the requested profile."
        : "Backend is available but does not satisfy all requested capabilities.";
    if (probe.runtime_validation_attempted) {
        message += probe.runtime_ready
            ? " Runtime validation succeeded."
            : " Runtime validation failed.";
    }
    return message;
}

void append_probe_note(std::string& message, std::string_view note) {
    if (note.empty()) {
        return;
    }
    if (!message.empty() && message.back() != ' ') {
        message += ' ';
    }
    message += note;
}

std::optional<DeviceBackendSelection> selection_for_profile(
    std::optional<DeviceBackendSelection> selection,
    const StableId& profile_id) {
    if (!selection.has_value() || profile_id.is_nil() || selection->profile_id != profile_id) {
        return std::nullopt;
    }
    return selection;
}

GpuDeviceRequest make_device_request(const GpuDeviceInfo& device, bool strict_identity_match) {
    GpuDeviceRequest request;
    request.backend = device.backend;
    request.device_name = device.name;
    request.device_vram_bytes = device.vram_bytes;
    request.strict_identity_match = strict_identity_match;
    return request;
}

GpuDeviceRequest make_device_request(
    const DeviceBackendSelection& selection,
    bool strict_identity_match) {
    GpuDeviceRequest request;
    request.backend = selection.backend;
    request.device_name = selection.device_name;
    request.device_vram_bytes = selection.device_vram_bytes;
    request.strict_identity_match = strict_identity_match;
    return request;
}

std::string describe_runtime_target(const DeviceBackendSelection& selection) {
    if (selection.backend == GpuBackend::None) {
        return "CPU fallback";
    }

    std::string target = std::string(gpu_backend_name(selection.backend)) + " backend";
    if (!selection.device_name.empty()) {
        target += " '" + selection.device_name + "'";
    }
    return target;
}

DeviceBackendSelection adopt_runtime_validated_selection(
    const DeviceBackendSelection& active_selection,
    DeviceBackendSelection validated_selection) {
    validated_selection.selection_id = active_selection.selection_id;
    validated_selection.revision = active_selection.revision;
    validated_selection.timestamp = active_selection.timestamp;
    return validated_selection;
}

std::string build_stale_active_selection_summary(
    const DeviceBackendSelection& active_selection,
    const DeviceBackendSelection& validated_selection,
    bool allow_preview_selection) {
    std::string summary =
        "Active selection "
        + describe_runtime_target(active_selection)
        + " is not currently runtime-ready on this machine.";

    if (allow_preview_selection) {
        if (validated_selection.backend == GpuBackend::None) {
            summary += " Preview resolution falls back to CPU.";
        } else {
            summary +=
                " Preview resolution selects "
                + describe_runtime_target(validated_selection)
                + " instead.";
        }
    } else if (validated_selection.backend == GpuBackend::None) {
        summary += " No GPU preview backend is currently available.";
    } else {
        summary +=
            " A preview target "
            + describe_runtime_target(validated_selection)
            + " is available, but preview selection is disabled.";
    }

    if (!validated_selection.rationale.empty()) {
        summary += " " + validated_selection.rationale;
    }
    return summary;
}

std::optional<size_t> find_probe_index_by_backend(
    const std::vector<DeviceBackendProbeContext>& probes,
    GpuBackend backend) {
    const auto it = std::find_if(
        probes.begin(),
        probes.end(),
        [&](const DeviceBackendProbeContext& context) {
            return context.probe.backend == backend;
        });
    if (it == probes.end()) {
        return std::nullopt;
    }
    return static_cast<size_t>(std::distance(probes.begin(), it));
}

bool probe_runtime_ready(const DeviceBackendProbeContext& probe, bool validate_runtime) {
    return probe.device.has_value()
        && (!validate_runtime || !probe.probe.runtime_validation_attempted || probe.probe.runtime_ready);
}

DeviceBackendSelectionAnalysis analyze_backend_selection(
    const DeviceBackendIntent& intent,
    bool validate_runtime,
    const std::optional<DeviceBackendSelection>& active_selection = std::nullopt) {
    DeviceBackendSelectionAnalysis analysis;

    const auto devices = enumerate_backend_devices();
    const auto preferred_order = ordered_backends(intent.preferred_backends);
    analysis.probes.reserve(preferred_order.size() + 1);

    for (size_t index = 0; index < preferred_order.size(); ++index) {
        const auto backend = preferred_order[index];

        DeviceBackendProbeContext context;
        context.probe.backend = backend;
        const auto preferred_it = std::find(
            intent.preferred_backends.begin(),
            intent.preferred_backends.end(),
            backend);
        context.probe.preferred = preferred_it != intent.preferred_backends.end();
        if (context.probe.preferred) {
            context.probe.preference_rank =
                static_cast<i32>(std::distance(intent.preferred_backends.begin(), preferred_it));
        } else {
            context.probe.preference_rank = static_cast<i32>(index);
        }

        context.device = find_device_for_backend(devices, backend);
        if (context.device.has_value()) {
            context.probe.device_name = context.device->name;
            context.probe.device_vram_bytes = context.device->vram_bytes;
            context.probe.available = true;
            context.probe.meets_requirements = supports_intent(*context.device, intent);
            context.probe.supports_compute = context.device->supports_compute;
            context.probe.supports_video_decode = context.device->supports_video_decode;
            context.probe.supports_video_encode = context.device->supports_video_encode;
            if (validate_runtime) {
                context.probe.runtime_validation_attempted = true;
                context.probe.runtime_ready =
                    GpuDevice::create(make_device_request(*context.device, true)) != nullptr;
            }
        }

        context.probe.message = build_probe_message(context.probe);
        analysis.probes.push_back(std::move(context));
    }

    DeviceBackendProbeContext cpu_context;
    cpu_context.probe.backend = GpuBackend::None;
    cpu_context.probe.device_name = "CPU Fallback";
    cpu_context.probe.available = true;
    cpu_context.probe.supports_compute = true;
    cpu_context.probe.meets_requirements = !intent.capabilities.require_graphics;
    cpu_context.probe.preference_rank = static_cast<i32>(preferred_order.size());
    cpu_context.probe.message = cpu_context.probe.meets_requirements
        ? "CPU fallback satisfies the profile."
        : "CPU fallback is only available in degraded mode.";
    analysis.cpu_probe_index = analysis.probes.size();
    analysis.probes.push_back(std::move(cpu_context));

    if (active_selection.has_value()) {
        if (active_selection->backend == GpuBackend::None) {
            analysis.active_probe_index = analysis.cpu_probe_index;
        } else {
            analysis.active_probe_index =
                find_probe_index_by_backend(analysis.probes, active_selection->backend);
        }

        if (intent.preserve_active_backend
            && active_selection->backend != GpuBackend::None
            && analysis.active_probe_index.has_value()) {
            const auto& active_probe = analysis.probes[*analysis.active_probe_index];
            if (active_probe.device.has_value()
                && active_probe.probe.meets_requirements
                && probe_runtime_ready(active_probe, validate_runtime)) {
                analysis.preserved_probe_index = analysis.active_probe_index;
            }
        }
    }

    for (size_t index = 0; index < analysis.probes.size(); ++index) {
        if (index == analysis.cpu_probe_index) {
            continue;
        }

        const auto& probe = analysis.probes[index];
        if (!probe.device.has_value()) {
            continue;
        }

        if (probe.probe.meets_requirements) {
            if (probe_runtime_ready(probe, validate_runtime)) {
                analysis.matching_probe_index = index;
                break;
            }
            if (!analysis.runtime_blocked_probe_index.has_value()) {
                analysis.runtime_blocked_probe_index = index;
            }
            continue;
        }

        if (!analysis.degraded_probe_index.has_value()
            && probe_runtime_ready(probe, validate_runtime)) {
            analysis.degraded_probe_index = index;
        }
    }

    if (analysis.preserved_probe_index.has_value()) {
        analysis.probes[*analysis.preserved_probe_index].probe.selected = true;
    } else if (analysis.matching_probe_index.has_value()) {
        analysis.probes[*analysis.matching_probe_index].probe.selected = true;
    } else if (analysis.degraded_probe_index.has_value() && intent.allow_degraded_mode) {
        analysis.probes[*analysis.degraded_probe_index].probe.selected = true;
    } else {
        analysis.probes[analysis.cpu_probe_index].probe.selected = true;
    }

    if (intent.preserve_active_backend
        && active_selection.has_value()
        && analysis.active_probe_index.has_value()) {
        auto& active_probe = analysis.probes[*analysis.active_probe_index].probe;
        if (analysis.preserved_probe_index.has_value()
            && *analysis.preserved_probe_index == *analysis.active_probe_index) {
            append_probe_note(active_probe.message, "Current active backend is preserved.");
        } else if (!active_probe.available) {
            append_probe_note(active_probe.message, "Current active backend is unavailable.");
        } else if (!active_probe.meets_requirements) {
            append_probe_note(
                active_probe.message,
                "Current active backend no longer satisfies the updated profile.");
        } else if (active_probe.runtime_validation_attempted && !active_probe.runtime_ready) {
            append_probe_note(
                active_probe.message,
                "Current active backend failed runtime validation.");
        }
    }

    return analysis;
}

DeviceBackendSelection make_selection(
    const DeviceBackendIntent& intent,
    const StableId& workspace_id,
    const StableId& profile_id,
    bool validate,
    std::optional<GpuDeviceInfo> device,
    const DeviceBackendProbe* probe = nullptr,
    std::string rationale_override = {}) {
    DeviceBackendSelection selection;
    selection.selection_id = StableId::generate();
    selection.profile_id = profile_id;
    selection.workspace_id = workspace_id;
    selection.timestamp = now_ms();

    if (!device.has_value()) {
        selection.backend = GpuBackend::None;
        selection.device_name = "CPU Fallback";
        selection.degraded = intent.capabilities.require_graphics
            || is_batch_like_mode(intent.mode)
            || intent.capabilities.require_video_decode
            || intent.capabilities.require_video_encode
            || intent.capabilities.minimum_vram_bytes > 0;
        selection.validated = !validate || intent.allow_degraded_mode || !selection.degraded;
        selection.rationale = !rationale_override.empty()
            ? std::move(rationale_override)
            : (selection.degraded
                ? "No available GPU backend satisfied the requested capabilities; using CPU fallback."
                : "Using CPU fallback.");
        return selection;
    }

    selection.backend = device->backend;
    selection.device_name = device->name;
    selection.device_vram_bytes = device->vram_bytes;
    const bool meets_requirements = probe != nullptr
        ? probe->meets_requirements
        : supports_intent(*device, intent);
    const bool runtime_ready = !validate
        || (probe != nullptr
            && (!probe->runtime_validation_attempted || probe->runtime_ready));
    selection.degraded = !meets_requirements || !runtime_ready;
    selection.validated = !validate || runtime_ready;
    selection.rationale =
        std::string("Selected ")
        + gpu_backend_name(device->backend)
        + " backend '"
        + device->name
        + "'.";
    if (!rationale_override.empty()) {
        selection.rationale = std::move(rationale_override);
    } else if (probe != nullptr) {
        if (!meets_requirements) {
            selection.rationale += " Candidate is available only in degraded mode.";
        } else {
            selection.rationale += " Candidate satisfies the requested capabilities.";
        }
        if (probe->runtime_validation_attempted) {
            selection.rationale += probe->runtime_ready
                ? " Runtime validation succeeded."
                : " Runtime validation failed.";
        }
    }
    return selection;
}

DeviceBackendSelection select_backend_from_analysis(
    const DeviceBackendIntent& intent,
    const StableId& workspace_id,
    const StableId& profile_id,
    bool validate,
    const DeviceBackendSelectionAnalysis& analysis) {
    if (analysis.preserved_probe_index.has_value()) {
        const auto& probe = analysis.probes[*analysis.preserved_probe_index];
        std::string rationale =
            "Preserved active "
            + std::string(gpu_backend_name(probe.probe.backend))
            + " backend '"
            + probe.probe.device_name
            + "' because it still satisfies the requested capabilities.";
        if (probe.probe.runtime_validation_attempted) {
            rationale += probe.probe.runtime_ready
                ? " Runtime validation succeeded."
                : " Runtime validation failed.";
        }
        return make_selection(
            intent,
            workspace_id,
            profile_id,
            validate,
            probe.device,
            std::addressof(probe.probe),
            std::move(rationale));
    }

    if (analysis.matching_probe_index.has_value()) {
        const auto& probe = analysis.probes[*analysis.matching_probe_index];
        return make_selection(
            intent,
            workspace_id,
            profile_id,
            validate,
            probe.device,
            std::addressof(probe.probe));
    }

    if (analysis.degraded_probe_index.has_value() && intent.allow_degraded_mode) {
        const auto& probe = analysis.probes[*analysis.degraded_probe_index];
        return make_selection(
            intent,
            workspace_id,
            profile_id,
            validate,
            probe.device,
            std::addressof(probe.probe));
    }

    std::string rationale;
    if (analysis.runtime_blocked_probe_index.has_value()) {
        const auto& probe = analysis.probes[*analysis.runtime_blocked_probe_index].probe;
        rationale =
            "No available GPU backend passed runtime validation; using CPU fallback.";
        if (!probe.device_name.empty()) {
            rationale =
                "Backend '" + probe.device_name
                + "' matched the requested capabilities but failed runtime validation; using CPU fallback.";
        }
    } else if (!intent.allow_degraded_mode) {
        rationale =
            "No available GPU backend satisfied the requested capabilities and degraded mode is disabled; using CPU fallback.";
    }

    return make_selection(
        intent,
        workspace_id,
        profile_id,
        validate,
        std::nullopt,
        std::addressof(analysis.probes[analysis.cpu_probe_index].probe),
        std::move(rationale));
}

DeviceBackendSelectionDecision make_selection_decision(
    const DeviceBackendIntent& intent,
    const StableId& workspace_id,
    const StableId& profile_id,
    bool validate_runtime,
    const DeviceBackendSelectionAnalysis& analysis,
    const DeviceBackendSelection& selection) {
    DeviceBackendSelectionDecision decision;
    decision.profile_id = profile_id;
    decision.workspace_id = workspace_id;
    decision.timestamp = now_ms();
    decision.validate_runtime = validate_runtime;
    decision.preserve_active_requested = intent.preserve_active_backend;
    decision.preserved_active = analysis.preserved_probe_index.has_value();
    decision.allow_degraded_mode = intent.allow_degraded_mode;
    decision.used_cpu_fallback = selection.backend == GpuBackend::None;
    decision.selected_degraded = selection.degraded;
    decision.selected_validated = selection.validated;
    decision.selected_backend = selection.backend;
    decision.selected_device_name = selection.device_name;
    decision.preferred_candidate_count =
        static_cast<i32>(intent.preferred_backends.size());
    decision.probe_count = static_cast<i32>(analysis.probes.size());
    decision.rationale = selection.rationale;

    if (analysis.preserved_probe_index.has_value()) {
        decision.kind = DeviceBackendSelectionDecisionKind::PreservedActive;
    } else if (analysis.matching_probe_index.has_value()) {
        decision.kind = DeviceBackendSelectionDecisionKind::PreferredMatch;
    } else if (analysis.degraded_probe_index.has_value() && intent.allow_degraded_mode) {
        decision.kind = DeviceBackendSelectionDecisionKind::DegradedFallback;
    } else if (decision.used_cpu_fallback) {
        decision.kind = DeviceBackendSelectionDecisionKind::CpuFallback;
    }

    for (size_t index = 0; index < analysis.probes.size(); ++index) {
        const auto& context = analysis.probes[index];
        const auto& probe = context.probe;
        if (probe.selected) {
            decision.selected_probe_index = static_cast<i32>(index);
        }
        if (probe.backend == GpuBackend::None) {
            continue;
        }

        ++decision.gpu_candidate_count;
        if (probe.available) {
            ++decision.available_gpu_candidate_count;
        }
        if (!probe.available) {
            continue;
        }

        const bool runtime_ready = probe_runtime_ready(context, validate_runtime);
        if (probe.meets_requirements && runtime_ready) {
            ++decision.matching_gpu_candidate_count;
        } else if (!probe.meets_requirements && runtime_ready) {
            ++decision.degraded_gpu_candidate_count;
        }
        if (probe.meets_requirements
            && probe.runtime_validation_attempted
            && !probe.runtime_ready) {
            ++decision.runtime_blocked_gpu_candidate_count;
        }
    }

    return decision;
}

const DeviceBackendProfile* find_profile_in_snapshot(
    const DeviceBackendWorkspaceSnapshot& snapshot,
    const StableId& profile_id) {
    const auto it = std::find_if(
        snapshot.profiles.begin(),
        snapshot.profiles.end(),
        [&](const DeviceBackendProfile& profile) {
            return profile.profile_id == profile_id;
        });
    return it == snapshot.profiles.end() ? nullptr : std::addressof(*it);
}

std::optional<DeviceBackendDraft> find_draft_in_snapshot(
    const DeviceBackendWorkspaceSnapshot& snapshot,
    const StableId& profile_id) {
    const auto it = std::find_if(
        snapshot.drafts.begin(),
        snapshot.drafts.end(),
        [&](const DeviceBackendDraft& draft) {
            return draft.profile_id == profile_id;
        });
    if (it == snapshot.drafts.end()) {
        return std::nullopt;
    }
    return *it;
}

Result<ImportedProfilePayload> load_imported_profile_payload(
    std::string_view path,
    Config* project_config) {
    auto document = DeviceBackendDocument::load(path, project_config);
    if (!document.ok()) {
        return document.error();
    }

    const auto snapshot = document.value()->snapshot().workspace;
    if (snapshot.profiles.empty()) {
        return Status::parse_error(
            "Imported device backend document does not contain any profiles",
            std::string(kDomain));
    }

    const DeviceBackendProfile* selected_profile = nullptr;
    if (snapshot.profiles.size() == 1) {
        selected_profile = std::addressof(snapshot.profiles.front());
    } else if (snapshot.active_selection.has_value()) {
        selected_profile = find_profile_in_snapshot(snapshot, snapshot.active_selection->profile_id);
    }

    if (selected_profile == nullptr) {
        return Status::parse_error(
            "Imported device backend document must contain exactly one profile or an active selection",
            std::string(kDomain));
    }

    ImportedProfilePayload payload;
    payload.profile = *selected_profile;
    payload.draft = find_draft_in_snapshot(snapshot, selected_profile->profile_id);
    return payload;
}

} // namespace

const char* device_backend_mode_name(DeviceBackendMode mode) {
    switch (mode) {
        case DeviceBackendMode::InteractivePreview: return "interactive_preview";
        case DeviceBackendMode::ScenePlayback: return "scene_playback";
        case DeviceBackendMode::BatchCompute: return "batch_compute";
        case DeviceBackendMode::Delivery: return "delivery";
        case DeviceBackendMode::Recovery: return "recovery";
    }
    return "unknown";
}

const char* device_backend_health_name(DeviceBackendHealth health) {
    switch (health) {
        case DeviceBackendHealth::Unknown: return "unknown";
        case DeviceBackendHealth::Healthy: return "healthy";
        case DeviceBackendHealth::Degraded: return "degraded";
        case DeviceBackendHealth::Failed: return "failed";
    }
    return "unknown";
}

const char* device_backend_issue_severity_name(DeviceBackendIssueSeverity severity) {
    switch (severity) {
        case DeviceBackendIssueSeverity::Info: return "info";
        case DeviceBackendIssueSeverity::Warning: return "warning";
        case DeviceBackendIssueSeverity::Error: return "error";
        case DeviceBackendIssueSeverity::Critical: return "critical";
    }
    return "unknown";
}

const char* device_backend_recovery_action_name(DeviceBackendRecoveryAction action) {
    switch (action) {
        case DeviceBackendRecoveryAction::None: return "none";
        case DeviceBackendRecoveryAction::RetryCurrent: return "retry_current";
        case DeviceBackendRecoveryAction::SwitchBackend: return "switch_backend";
        case DeviceBackendRecoveryAction::DisableCompute: return "disable_compute";
        case DeviceBackendRecoveryAction::CpuFallback: return "cpu_fallback";
    }
    return "unknown";
}

const char* device_backend_batch_state_name(DeviceBackendBatchState state) {
    switch (state) {
        case DeviceBackendBatchState::Pending: return "pending";
        case DeviceBackendBatchState::Running: return "running";
        case DeviceBackendBatchState::Completed: return "completed";
        case DeviceBackendBatchState::Failed: return "failed";
        case DeviceBackendBatchState::Cancelled: return "cancelled";
    }
    return "unknown";
}

const char* device_backend_runtime_state_name(DeviceBackendRuntimeState state) {
    switch (state) {
        case DeviceBackendRuntimeState::Unknown: return "unknown";
        case DeviceBackendRuntimeState::Ready: return "ready";
        case DeviceBackendRuntimeState::CpuFallback: return "cpu_fallback";
        case DeviceBackendRuntimeState::Degraded: return "degraded";
        case DeviceBackendRuntimeState::Failed: return "failed";
    }
    return "unknown";
}

const char* device_backend_selection_decision_kind_name(
    DeviceBackendSelectionDecisionKind kind) {
    switch (kind) {
        case DeviceBackendSelectionDecisionKind::Unknown: return "unknown";
        case DeviceBackendSelectionDecisionKind::PreservedActive: return "preserved_active";
        case DeviceBackendSelectionDecisionKind::PreferredMatch: return "preferred_match";
        case DeviceBackendSelectionDecisionKind::DegradedFallback: return "degraded_fallback";
        case DeviceBackendSelectionDecisionKind::CpuFallback: return "cpu_fallback";
    }
    return "unknown";
}

Result<std::shared_ptr<DeviceBackendWorkspace>> DeviceBackendWorkspace::create(
    std::string_view name,
    Config* project_config) {
    if (name.empty()) {
        return Status::invalid_argument(
            "Device backend workspace requires a non-empty name",
            std::string(kDomain));
    }

    return std::shared_ptr<DeviceBackendWorkspace>(
        new DeviceBackendWorkspace(std::string(name), project_config));
}

DeviceBackendWorkspace::DeviceBackendWorkspace(std::string name, Config* project_config)
    : name_(std::move(name))
    , workspace_id_(StableId::generate())
    , project_config_(project_config) {}

DeviceBackendWorkspace::~DeviceBackendWorkspace() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        shutting_down_ = true;
        worker_running_ = false;
    }
    batch_cv_.notify_all();
    background_pool_.wait_all();
}

void DeviceBackendWorkspace::attach_config(Config* project_config) {
    std::lock_guard<std::mutex> lock(mutex_);
    project_config_ = project_config;
    persist_active_selection_locked();
}

Result<DeviceBackendProfile> DeviceBackendWorkspace::create_profile(
    std::string_view name,
    const DeviceBackendIntent& intent,
    std::string_view description) {
    if (name.empty()) {
        return Status::invalid_argument(
            "Device backend profile requires a non-empty name",
            std::string(kDomain));
    }

    DeviceBackendProfile profile;
    profile.profile_id = StableId::generate();
    profile.workspace_id = workspace_id_;
    profile.created_timestamp = now_ms();
    profile.updated_timestamp = profile.created_timestamp;
    profile.name = std::string(name);
    profile.description = std::string(description);
    profile.intent = intent;
    if (profile.intent.name.empty()) {
        profile.intent.name = profile.name;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    profiles_[profile.profile_id] = profile;
    return profile;
}

Result<void> DeviceBackendWorkspace::upsert_profile(const DeviceBackendProfile& profile) {
    if (profile.profile_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend profile id cannot be nil",
            std::string(kDomain));
    }

    std::lock_guard<std::mutex> lock(mutex_);
    DeviceBackendProfile stored = profile;
    stored.workspace_id = workspace_id_;
    stored.updated_timestamp = now_ms();

    const auto it = profiles_.find(profile.profile_id);
    if (it != profiles_.end()) {
        stored.created_timestamp = it->second.created_timestamp;
        if (stored.revision <= it->second.revision) {
            stored.revision = it->second.revision + 1;
        }
    } else {
        if (stored.created_timestamp == 0) {
            stored.created_timestamp = stored.updated_timestamp;
        }
        if (stored.revision <= 0) {
            stored.revision = 1;
        }
    }

    profiles_[stored.profile_id] = std::move(stored);
    if (active_selection_.has_value() && active_selection_->profile_id == profile.profile_id) {
        active_selection_.reset();
        persist_active_selection_locked();
    }
    return {};
}

Result<void> DeviceBackendWorkspace::erase_profile(const StableId& profile_id) {
    if (profile_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend profile id cannot be nil",
            std::string(kDomain));
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const auto erased = profiles_.erase(profile_id);
    drafts_.erase(profile_id);
    diagnostics_.erase(profile_id);
    recovery_plans_.erase(profile_id);
    if (active_selection_.has_value() && active_selection_->profile_id == profile_id) {
        active_selection_.reset();
        persist_active_selection_locked();
    }

    if (erased == 0) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }
    return {};
}

std::optional<DeviceBackendProfile> DeviceBackendWorkspace::profile(const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = profiles_.find(profile_id);
    if (it == profiles_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<DeviceBackendProfile> DeviceBackendWorkspace::profiles() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<DeviceBackendProfile> result;
    result.reserve(profiles_.size());
    for (const auto& [profile_id, profile] : profiles_) {
        (void)profile_id;
        result.push_back(profile);
    }
    std::sort(result.begin(), result.end(), [](const DeviceBackendProfile& lhs,
                                               const DeviceBackendProfile& rhs) {
        return lhs.profile_id.to_string() < rhs.profile_id.to_string();
    });
    return result;
}

Result<DeviceBackendDraft> DeviceBackendWorkspace::stage_profile_update(
    const StableId& profile_id,
    const DeviceBackendIntent& intent,
    std::string_view reason) {
    if (profile_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend profile id cannot be nil",
            std::string(kDomain));
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = profiles_.find(profile_id);
    if (it == profiles_.end()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    DeviceBackendDraft draft;
    draft.draft_id = StableId::generate();
    draft.profile_id = profile_id;
    draft.workspace_id = workspace_id_;
    draft.base_revision = it->second.revision;
    draft.created_timestamp = now_ms();
    draft.reason = std::string(reason);
    draft.staged_profile = it->second;
    draft.staged_profile.intent = intent;
    draft.staged_profile.updated_timestamp = draft.created_timestamp;
    draft.staged_profile.revision = it->second.revision + 1;
    if (draft.staged_profile.intent.name.empty()) {
        draft.staged_profile.intent.name = draft.staged_profile.name;
    }

    drafts_[profile_id] = draft;
    return draft;
}

Result<void> DeviceBackendWorkspace::discard_draft(const StableId& profile_id) {
    if (profile_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend profile id cannot be nil",
            std::string(kDomain));
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const auto erased = drafts_.erase(profile_id);
    if (erased == 0) {
        return Status::not_found("Device backend draft not found", std::string(kDomain));
    }
    return {};
}

std::optional<DeviceBackendDraft> DeviceBackendWorkspace::draft(const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = drafts_.find(profile_id);
    if (it == drafts_.end()) {
        return std::nullopt;
    }
    return it->second;
}

Result<DeviceBackendSelection> DeviceBackendWorkspace::select_backend(
    const DeviceBackendIntent& intent,
    const StableId& profile_id,
    bool validate) const {
    std::optional<DeviceBackendSelection> current_selection;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current_selection = selection_for_profile(active_selection_, profile_id);
    }

    const auto analysis = analyze_backend_selection(intent, validate, current_selection);
    return select_backend_from_analysis(intent, workspace_id_, profile_id, validate, analysis);
}

Result<DeviceBackendRuntimeActivation> DeviceBackendWorkspace::resolve_runtime_activation(
    const StableId& profile_id,
    bool allow_preview_selection) const {
    if (profile_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend runtime activation requires a non-nil profile id",
            std::string(kDomain));
    }

    const auto stored = profile(profile_id);
    if (!stored.has_value()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    DeviceBackendRuntimeActivation activation;
    activation.profile_id = profile_id;
    activation.workspace_id = workspace_id_;
    activation.diagnostics = last_diagnostics(profile_id);
    activation.recovery_plan = last_recovery_plan(profile_id);

    std::optional<DeviceBackendSelection> persisted_selection;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        persisted_selection = selection_for_profile(active_selection_, profile_id);
    }

    if (persisted_selection.has_value()) {
        auto validated_selection = select_backend(stored->intent, profile_id, true);
        if (!validated_selection.ok()) {
            return validated_selection.error();
        }
        auto runtime_selection = validated_selection.value();

        if (runtime_selection.backend == persisted_selection->backend) {
            activation.selection = adopt_runtime_validated_selection(
                *persisted_selection,
                runtime_selection);
            activation.used_active_selection = true;
        } else if (allow_preview_selection) {
            activation.selection = runtime_selection;
            activation.summary = build_stale_active_selection_summary(
                *persisted_selection,
                activation.selection,
                true);
        } else {
            activation.selection = *persisted_selection;
            activation.selection.validated = false;
            activation.selection.degraded = true;
            activation.summary = build_stale_active_selection_summary(
                *persisted_selection,
                runtime_selection,
                false);
        }
    } else {
        if (!allow_preview_selection) {
            return Status::failed_precondition(
                "Device backend profile does not have an active runtime selection",
                std::string(kDomain));
        }

        auto resolved = select_backend(stored->intent, profile_id, true);
        if (!resolved.ok()) {
            return resolved.error();
        }
        activation.selection = resolved.value();
    }

    activation.cpu_fallback = activation.selection.backend == GpuBackend::None;
    if (activation.cpu_fallback) {
        activation.state = DeviceBackendRuntimeState::CpuFallback;
        if (activation.summary.empty()) {
            activation.summary = activation.selection.rationale.empty()
                ? "Profile resolved to CPU fallback; no GPU runtime device is available."
                : activation.selection.rationale;
        }
        return activation;
    }

    if (!activation.selection.validated) {
        activation.state = DeviceBackendRuntimeState::Failed;
        if (activation.summary.empty()) {
            activation.summary = activation.selection.rationale.empty()
                ? "Selected backend failed runtime validation and is not ready for device activation."
                : activation.selection.rationale;
        }
        return activation;
    }

    activation.device_ready = true;
    if (activation.selection.degraded) {
        activation.state = DeviceBackendRuntimeState::Degraded;
        if (activation.summary.empty()) {
            activation.summary = activation.selection.rationale.empty()
                ? "Selected backend can be created, but it is running in degraded mode."
                : activation.selection.rationale;
        }
        return activation;
    }

    activation.state = DeviceBackendRuntimeState::Ready;
    if (activation.summary.empty()) {
        activation.summary = activation.selection.rationale.empty()
            ? "Selected backend is ready for runtime device activation."
            : activation.selection.rationale;
    }
    return activation;
}

Result<DeviceBackendRuntimeActivation> DeviceBackendWorkspace::resolve_active_runtime_activation(
    bool allow_preview_selection) const {
    StableId active_profile_id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (active_selection_.has_value()) {
            active_profile_id = active_selection_->profile_id;
        }
    }
    if (!active_profile_id.is_nil()) {
        return resolve_runtime_activation(active_profile_id, false);
    }

    const auto current_profiles = profiles();
    if (current_profiles.size() == 1) {
        return resolve_runtime_activation(
            current_profiles.front().profile_id,
            allow_preview_selection);
    }

    return Status::failed_precondition(
        "No active device backend profile is available for runtime activation",
        std::string(kDomain));
}

Result<DeviceBackendSelection> DeviceBackendWorkspace::apply_draft(const StableId& profile_id) {
    DeviceBackendDraft staged;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = drafts_.find(profile_id);
        if (it == drafts_.end()) {
            return Status::not_found("Device backend draft not found", std::string(kDomain));
        }
        staged = it->second;
    }

    HOLA_TRY(upsert_profile(staged.staged_profile));
    HOLA_TRY(discard_draft(profile_id));
    return apply_profile(profile_id);
}

Result<DeviceBackendSelection> DeviceBackendWorkspace::apply_profile(const StableId& profile_id) {
    const auto stored = profile(profile_id);
    if (!stored.has_value()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    auto selection = select_backend(stored->intent, profile_id, true);
    if (!selection.ok()) {
        return selection.error();
    }

    DeviceBackendSelection committed = selection.value();
    committed.revision = stored->revision;
    committed.timestamp = now_ms();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        active_selection_ = committed;
        persist_active_selection_locked();
    }
    on_selection_changed.emit(committed);
    return committed;
}

std::optional<DeviceBackendSelection> DeviceBackendWorkspace::active_selection() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_selection_;
}

Result<std::unique_ptr<GpuDevice>> DeviceBackendWorkspace::create_profile_device(
    const StableId& profile_id,
    bool allow_preview_selection) const {
    auto activation = resolve_runtime_activation(profile_id, allow_preview_selection);
    if (!activation.ok()) {
        return activation.error();
    }
    if (activation.value().cpu_fallback) {
        return Status::unsupported(
            activation.value().summary,
            std::string(kDomain));
    }
    if (!activation.value().device_ready) {
        return Status::failed_precondition(
            activation.value().summary,
            std::string(kDomain));
    }
    return create_device(activation.value().selection);
}

Result<std::unique_ptr<GpuDevice>> DeviceBackendWorkspace::create_device(
    const DeviceBackendSelection& selection) const {
    if (selection.backend == GpuBackend::None) {
        return Status::unsupported(
            "CPU fallback does not expose a GPU runtime device",
            std::string(kDomain));
    }

    auto device = GpuDevice::create(make_device_request(selection, true));
    if (!device) {
        return Status::failed_precondition(
            "Failed to create the selected backend runtime device",
            std::string(kDomain));
    }
    return device;
}

Result<std::unique_ptr<GpuDevice>> DeviceBackendWorkspace::create_active_device() const {
    auto activation = resolve_active_runtime_activation(false);
    if (!activation.ok()) {
        return activation.error();
    }
    if (activation.value().cpu_fallback) {
        return Status::unsupported(
            activation.value().summary,
            std::string(kDomain));
    }
    if (!activation.value().device_ready) {
        return Status::failed_precondition(
            activation.value().summary,
            std::string(kDomain));
    }
    return create_device(activation.value().selection);
}

Result<DeviceBackendDiagnostics> DeviceBackendWorkspace::diagnose(
    const StableId& profile_id,
    bool deep_probe) {
    const auto stored = profile(profile_id);
    if (!stored.has_value()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    std::optional<DeviceBackendSelection> current_selection;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current_selection = selection_for_profile(active_selection_, profile_id);
    }

    DeviceBackendDiagnostics diagnostics;
    diagnostics.profile_id = profile_id;
    diagnostics.workspace_id = workspace_id_;
    diagnostics.timestamp = now_ms();

    const auto analysis = analyze_backend_selection(stored->intent, deep_probe, current_selection);
    diagnostics.probes.reserve(analysis.probes.size());
    for (const auto& probe : analysis.probes) {
        diagnostics.probes.push_back(probe.probe);
    }

    diagnostics.recommended_selection = select_backend_from_analysis(
        stored->intent,
        workspace_id_,
        profile_id,
        deep_probe,
        analysis);
    diagnostics.selection_decision = make_selection_decision(
        stored->intent,
        workspace_id_,
        profile_id,
        deep_probe,
        analysis,
        diagnostics.recommended_selection);
    if (diagnostics.recommended_selection.backend == GpuBackend::None) {
        diagnostics.health = DeviceBackendHealth::Degraded;

        DeviceBackendIssue issue;
        issue.severity = DeviceBackendIssueSeverity::Warning;
        issue.code = "cpu_fallback";
        issue.message = "Only CPU fallback is currently available for this profile.";
        issue.suggested_action = "Use a GPU backend or reduce profile requirements.";
        diagnostics.issues.push_back(std::move(issue));

        if (analysis.runtime_blocked_probe_index.has_value()) {
            const auto& blocked_probe =
                analysis.probes[*analysis.runtime_blocked_probe_index].probe;
            DeviceBackendIssue runtime_issue;
            runtime_issue.severity = DeviceBackendIssueSeverity::Error;
            runtime_issue.code = "runtime_unavailable";
            runtime_issue.message =
                blocked_probe.device_name.empty()
                ? "A GPU backend matched the requested capabilities but failed runtime validation."
                : "Backend '" + blocked_probe.device_name
                    + "' matched the requested capabilities but failed runtime validation.";
            runtime_issue.suggested_action =
                "Verify backend runtime initialization or switch to a runtime-ready backend.";
            diagnostics.issues.push_back(std::move(runtime_issue));
        }
    } else if (diagnostics.recommended_selection.degraded
               || !diagnostics.recommended_selection.validated) {
        diagnostics.health = DeviceBackendHealth::Degraded;

        DeviceBackendIssue issue;
        issue.severity = DeviceBackendIssueSeverity::Warning;
        issue.code = "degraded_selection";
        issue.message = "The selected backend is degraded or could not be fully validated.";
        issue.suggested_action = "Review recovery guidance before promotion.";
        diagnostics.issues.push_back(std::move(issue));
    } else {
        diagnostics.health = DeviceBackendHealth::Healthy;
    }

    if (stored->intent.capabilities.require_compute) {
        const bool any_compute = std::any_of(
            diagnostics.probes.begin(),
            diagnostics.probes.end(),
            [](const DeviceBackendProbe& probe) {
                return probe.available && probe.supports_compute;
            });
        if (!any_compute) {
            diagnostics.health = DeviceBackendHealth::Failed;

            DeviceBackendIssue issue;
            issue.severity = DeviceBackendIssueSeverity::Error;
            issue.code = "missing_compute";
            issue.message = "No available backend satisfies the compute requirement.";
            issue.suggested_action = "Disable compute or switch to a compute-capable backend.";
            diagnostics.issues.push_back(std::move(issue));
        }
    }

    if (stored->intent.preserve_active_backend
        && current_selection.has_value()
        && current_selection->backend != GpuBackend::None) {
        DeviceBackendIssue issue;
        issue.code = analysis.preserved_probe_index.has_value()
            ? "active_backend_preserved"
            : "active_backend_not_preserved";
        issue.suggested_action = analysis.preserved_probe_index.has_value()
            ? "No backend switch is required for this profile update."
            : "Review the new backend recommendation before promotion.";

        if (analysis.preserved_probe_index.has_value()) {
            issue.severity = DeviceBackendIssueSeverity::Info;
            issue.message = current_selection->device_name.empty()
                ? "The current active backend still satisfies this profile and will be preserved."
                : "The current active backend '" + current_selection->device_name
                    + "' still satisfies this profile and will be preserved.";
        } else if (analysis.active_probe_index.has_value()) {
            const auto& active_probe = analysis.probes[*analysis.active_probe_index].probe;
            issue.severity = active_probe.available
                ? DeviceBackendIssueSeverity::Warning
                : DeviceBackendIssueSeverity::Error;
            if (!active_probe.available) {
                issue.message = current_selection->device_name.empty()
                    ? "The current active backend is no longer available and cannot be preserved."
                    : "The current active backend '" + current_selection->device_name
                        + "' is no longer available and cannot be preserved.";
            } else if (!active_probe.meets_requirements) {
                issue.message = current_selection->device_name.empty()
                    ? "The current active backend no longer satisfies the updated profile and cannot be preserved."
                    : "The current active backend '" + current_selection->device_name
                        + "' no longer satisfies the updated profile and cannot be preserved.";
            } else if (active_probe.runtime_validation_attempted && !active_probe.runtime_ready) {
                issue.message = current_selection->device_name.empty()
                    ? "The current active backend failed runtime validation and cannot be preserved."
                    : "The current active backend '" + current_selection->device_name
                        + "' failed runtime validation and cannot be preserved.";
            }
        } else {
            issue.severity = DeviceBackendIssueSeverity::Warning;
            issue.message = current_selection->device_name.empty()
                ? "The current active backend could not be matched to an available backend probe."
                : "The current active backend '" + current_selection->device_name
                    + "' could not be matched to an available backend probe.";
        }
        diagnostics.issues.push_back(std::move(issue));
    }

    diagnostics.rhi_command_count = deep_probe ? static_cast<i32>(diagnostics.probes.size()) : 0;
    diagnostics.render_graph_pass_count = deep_probe
        ? std::max<i32>(1, static_cast<i32>(stored->intent.preferred_backends.size()))
        : 0;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        diagnostics_[profile_id] = diagnostics;
    }
    on_diagnostics_ready.emit(diagnostics);
    return diagnostics;
}

std::optional<DeviceBackendDiagnostics> DeviceBackendWorkspace::last_diagnostics(
    const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = diagnostics_.find(profile_id);
    if (it == diagnostics_.end()) {
        return std::nullopt;
    }
    return it->second;
}

Result<DeviceBackendRecoveryPlan> DeviceBackendWorkspace::plan_recovery(
    const DeviceBackendDiagnostics& diagnostics) {
    DeviceBackendRecoveryPlan plan;
    plan.profile_id = diagnostics.profile_id;
    plan.workspace_id = workspace_id_;
    plan.timestamp = now_ms();

    if (diagnostics.health == DeviceBackendHealth::Healthy) {
        plan.action = DeviceBackendRecoveryAction::None;
        plan.message = "Diagnostics are healthy; no recovery action is required.";
    } else if (std::any_of(
                   diagnostics.issues.begin(),
                   diagnostics.issues.end(),
                   [](const DeviceBackendIssue& issue) {
                       return issue.code == "missing_compute";
                   })) {
        plan.action = DeviceBackendRecoveryAction::DisableCompute;
        plan.message = "Relax compute requirements and retry backend selection.";
        plan.requires_operator_review = true;
    } else if (diagnostics.recommended_selection.backend != GpuBackend::None) {
        plan.action = diagnostics.recommended_selection.degraded
            ? DeviceBackendRecoveryAction::SwitchBackend
            : DeviceBackendRecoveryAction::RetryCurrent;
        plan.target_backend = diagnostics.recommended_selection.backend;
        plan.message = diagnostics.recommended_selection.degraded
            ? "Switch to the recommended degraded backend after operator review."
            : "Retry the current backend selection.";
        plan.requires_operator_review = diagnostics.recommended_selection.degraded;
    } else {
        plan.action = DeviceBackendRecoveryAction::CpuFallback;
        plan.message = "Use CPU fallback until a compliant GPU backend is available.";
        plan.requires_operator_review = true;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        recovery_plans_[diagnostics.profile_id] = plan;
    }
    on_recovery_planned.emit(plan);
    return plan;
}

std::optional<DeviceBackendRecoveryPlan> DeviceBackendWorkspace::last_recovery_plan(
    const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = recovery_plans_.find(profile_id);
    if (it == recovery_plans_.end()) {
        return std::nullopt;
    }
    return it->second;
}

Result<DeviceBackendSelection> DeviceBackendWorkspace::recover(const StableId& profile_id) {
    auto stored = profile(profile_id);
    if (!stored.has_value()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    auto diagnostics = last_diagnostics(profile_id);
    if (!diagnostics.has_value()) {
        auto captured = diagnose(profile_id, true);
        if (!captured.ok()) {
            return captured.error();
        }
        diagnostics = captured.value();
    }

    auto plan = last_recovery_plan(profile_id);
    if (!plan.has_value()) {
        auto created = plan_recovery(*diagnostics);
        if (!created.ok()) {
            return created.error();
        }
        plan = created.value();
    }

    DeviceBackendProfile updated = *stored;
    if (plan->action == DeviceBackendRecoveryAction::DisableCompute) {
        updated.intent.capabilities.require_compute = false;
        updated.intent.allow_degraded_mode = true;
    } else if (plan->action == DeviceBackendRecoveryAction::SwitchBackend
               && plan->target_backend != GpuBackend::None) {
        std::vector<GpuBackend> reordered;
        reordered.push_back(plan->target_backend);
        for (const auto backend : updated.intent.preferred_backends) {
            if (backend != plan->target_backend) {
                reordered.push_back(backend);
            }
        }
        updated.intent.preferred_backends = std::move(reordered);
    } else if (plan->action == DeviceBackendRecoveryAction::CpuFallback) {
        updated.intent.preferred_backends.clear();
        updated.intent.allow_degraded_mode = true;
    }

    if (updated.intent.preferred_backends != stored->intent.preferred_backends
        || updated.intent.capabilities.require_compute != stored->intent.capabilities.require_compute
        || updated.intent.allow_degraded_mode != stored->intent.allow_degraded_mode) {
        updated.revision = stored->revision + 1;
        HOLA_TRY(upsert_profile(updated));
    }

    return apply_profile(profile_id);
}

Result<void> DeviceBackendWorkspace::restore_profile_runtime_state(
    const StableId& profile_id,
    std::optional<DeviceBackendDiagnostics> diagnostics,
    std::optional<DeviceBackendRecoveryPlan> recovery_plan) {
    if (profile_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend profile id cannot be nil",
            std::string(kDomain));
    }

    if (!profile(profile_id).has_value()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    std::optional<DeviceBackendDiagnostics> restored_diagnostics;
    std::optional<DeviceBackendRecoveryPlan> restored_recovery_plan;
    {
        std::lock_guard<std::mutex> lock(mutex_);

        if (diagnostics.has_value()) {
            diagnostics->profile_id = profile_id;
            diagnostics->workspace_id = workspace_id_;
            diagnostics_[profile_id] = *diagnostics;
            restored_diagnostics = diagnostics_[profile_id];
        } else {
            diagnostics_.erase(profile_id);
        }

        if (recovery_plan.has_value()) {
            recovery_plan->profile_id = profile_id;
            recovery_plan->workspace_id = workspace_id_;
            recovery_plans_[profile_id] = *recovery_plan;
            restored_recovery_plan = recovery_plans_[profile_id];
        } else {
            recovery_plans_.erase(profile_id);
        }
    }

    if (restored_diagnostics.has_value()) {
        on_diagnostics_ready.emit(*restored_diagnostics);
    }
    if (restored_recovery_plan.has_value()) {
        on_recovery_planned.emit(*restored_recovery_plan);
    }
    return {};
}

Result<void> DeviceBackendWorkspace::export_profile(
    const StableId& profile_id,
    std::string_view path) const {
    if (profile_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend profile id cannot be nil",
            std::string(kDomain));
    }
    if (path.empty()) {
        return Status::invalid_argument(
            "Device backend profile export path is empty",
            std::string(kDomain));
    }

    const auto workspace_snapshot = snapshot();
    const auto* stored_profile = find_profile_in_snapshot(workspace_snapshot, profile_id);
    if (stored_profile == nullptr) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    DeviceBackendDocumentSnapshot export_snapshot;
    export_snapshot.name = workspace_snapshot.name.empty()
        ? stored_profile->name
        : workspace_snapshot.name;
    export_snapshot.workspace.workspace_id = workspace_snapshot.workspace_id;
    export_snapshot.workspace.name = workspace_snapshot.name;
    export_snapshot.workspace.profiles.push_back(*stored_profile);
    if (auto draft = find_draft_in_snapshot(workspace_snapshot, profile_id); draft.has_value()) {
        export_snapshot.workspace.drafts.push_back(*draft);
    }

    auto document = DeviceBackendDocument::create(
        export_snapshot.name.empty() ? "Device Backend Profile Export" : export_snapshot.name,
        nullptr);
    if (!document.ok()) {
        return document.error();
    }

    HOLA_TRY(document.value()->restore_snapshot(
        export_snapshot,
        false,
        true));
    return document.value()->save(path);
}

Result<DeviceBackendProfile> DeviceBackendWorkspace::import_profile(std::string_view path) {
    if (path.empty()) {
        return Status::invalid_argument(
            "Device backend profile import path is empty",
            std::string(kDomain));
    }

    auto payload = load_imported_profile_payload(path, project_config_);
    if (!payload.ok()) {
        return payload.error();
    }

    auto imported_profile = payload.value().profile;
    if (imported_profile.name.empty()) {
        return Status::parse_error(
            "Imported device backend profile is missing a name",
            std::string(kDomain));
    }
    if (imported_profile.profile_id.is_nil()) {
        imported_profile.profile_id = StableId::generate();
    }
    imported_profile.workspace_id = workspace_id_;
    if (imported_profile.intent.name.empty()) {
        imported_profile.intent.name = imported_profile.name;
    }

    HOLA_TRY(upsert_profile(imported_profile));

    auto stored_profile = profile(imported_profile.profile_id);
    if (!stored_profile.has_value()) {
        return Status::failed_precondition(
            "Imported device backend profile was not persisted",
            std::string(kDomain));
    }

    if (payload.value().draft.has_value()) {
        auto imported_draft = *payload.value().draft;
        imported_draft.profile_id = stored_profile->profile_id;
        ensure_draft_identity(imported_draft, workspace_id_);
        imported_draft.staged_profile.profile_id = stored_profile->profile_id;
        imported_draft.base_revision = stored_profile->revision;
        if (imported_draft.staged_profile.intent.name.empty()) {
            imported_draft.staged_profile.intent.name = imported_draft.staged_profile.name;
        }
        if (imported_draft.staged_profile.revision <= imported_draft.base_revision) {
            imported_draft.staged_profile.revision = imported_draft.base_revision + 1;
        }

        std::lock_guard<std::mutex> lock(mutex_);
        drafts_[stored_profile->profile_id] = std::move(imported_draft);
    }

    return *stored_profile;
}

Result<StableId> DeviceBackendWorkspace::submit_batch(const DeviceBackendBatchRequest& request) {
    if (request.profile_ids.empty()) {
        return Status::invalid_argument(
            "Device backend batch requires at least one profile id",
            std::string(kDomain));
    }

    DeviceBackendBatchRecord batch;
    batch.batch_id = request.requested_batch_id.is_nil()
        ? StableId::generate()
        : request.requested_batch_id;
    batch.workspace_id = workspace_id_;
    batch.name = request.name.empty() ? "device-backend-batch" : request.name;
    batch.profile_ids = request.profile_ids;
    batch.created_timestamp = now_ms();
    batch.run_diagnostics = request.run_diagnostics;
    batch.auto_recover = request.auto_recover;
    batch.stop_on_failure = request.stop_on_failure;

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& profile_id : request.profile_ids) {
        if (profiles_.find(profile_id) == profiles_.end()) {
            return Status::not_found(
                "Device backend batch references an unknown profile",
                std::string(kDomain));
        }
    }
    batches_[batch.batch_id] = batch;
    on_batch_updated.emit(batch);
    return batch.batch_id;
}

Result<void> DeviceBackendWorkspace::wait_batch(
    const StableId& batch_id,
    CancelTokenPtr cancel,
    DeviceBackendBatchExecutionHooks hooks) {
    if (batch_id.is_nil()) {
        return Status::invalid_argument(
            "Device backend batch id cannot be nil",
            std::string(kDomain));
    }

    while (true) {
        DeviceBackendBatchState state = DeviceBackendBatchState::Pending;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            const auto it = batches_.find(batch_id);
            if (it == batches_.end()) {
                return Status::not_found("Device backend batch not found", std::string(kDomain));
            }
            state = it->second.state;
            if (state == DeviceBackendBatchState::Completed) {
                return {};
            }
            if (state == DeviceBackendBatchState::Failed) {
                return Status::failed_precondition(
                    "Device backend batch failed",
                    std::string(kDomain));
            }
            if (state == DeviceBackendBatchState::Cancelled) {
                return Status::cancelled(
                    "Device backend batch was cancelled",
                    std::string(kDomain));
            }
        }

        if (cancel && cancel->is_cancelled()) {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = batches_.find(batch_id);
            if (it != batches_.end()) {
                it->second.state = DeviceBackendBatchState::Cancelled;
                it->second.completed_timestamp = now_ms();
                batch_cv_.notify_all();
                on_batch_updated.emit(it->second);
            }
            return Status::cancelled(
                "Device backend batch execution cancelled",
                std::string(kDomain));
        }

        if (state == DeviceBackendBatchState::Pending) {
            return execute_batch(batch_id, std::move(cancel), hooks);
        }

        std::unique_lock<std::mutex> lock(mutex_);
        batch_cv_.wait_for(lock, std::chrono::milliseconds(10));
    }
}

void DeviceBackendWorkspace::enqueue_background_task(automation::AutoTaskPtr task) {
    if (!task) {
        return;
    }

    task_queue_.enqueue(std::move(task));
    ensure_background_worker();
}

std::optional<DeviceBackendBatchRecord> DeviceBackendWorkspace::batch(const StableId& batch_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = batches_.find(batch_id);
    if (it == batches_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<DeviceBackendBatchRecord> DeviceBackendWorkspace::batches() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<DeviceBackendBatchRecord> result;
    result.reserve(batches_.size());
    for (const auto& [batch_id, batch] : batches_) {
        (void)batch_id;
        result.push_back(batch);
    }
    std::sort(result.begin(), result.end(), [](const DeviceBackendBatchRecord& lhs,
                                               const DeviceBackendBatchRecord& rhs) {
        return lhs.batch_id.to_string() < rhs.batch_id.to_string();
    });
    return result;
}

DeviceBackendWorkspaceSnapshot DeviceBackendWorkspace::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);

    DeviceBackendWorkspaceSnapshot snapshot;
    snapshot.workspace_id = workspace_id_;
    snapshot.name = name_;
    snapshot.active_selection = active_selection_;

    for (const auto& [profile_id, profile] : profiles_) {
        (void)profile_id;
        snapshot.profiles.push_back(profile);
    }
    for (const auto& [profile_id, draft] : drafts_) {
        (void)profile_id;
        snapshot.drafts.push_back(draft);
    }
    for (const auto& [profile_id, diagnostics] : diagnostics_) {
        (void)profile_id;
        snapshot.diagnostics.push_back(diagnostics);
    }
    for (const auto& [profile_id, plan] : recovery_plans_) {
        (void)profile_id;
        snapshot.recovery_plans.push_back(plan);
    }
    for (const auto& [batch_id, batch] : batches_) {
        (void)batch_id;
        snapshot.batches.push_back(batch);
    }
    return snapshot;
}

Result<void> DeviceBackendWorkspace::restore_snapshot(
    const DeviceBackendWorkspaceSnapshot& snapshot,
    bool adopt_workspace_identity) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (adopt_workspace_identity && !snapshot.workspace_id.is_nil()) {
        workspace_id_ = snapshot.workspace_id;
    }
    if (!snapshot.name.empty()) {
        name_ = snapshot.name;
    }

    profiles_.clear();
    drafts_.clear();
    diagnostics_.clear();
    recovery_plans_.clear();
    batches_.clear();

    for (auto profile : snapshot.profiles) {
        profile.workspace_id = workspace_id_;
        profiles_[profile.profile_id] = std::move(profile);
    }
    for (auto draft : snapshot.drafts) {
        ensure_draft_identity(draft, workspace_id_);
        drafts_[draft.profile_id] = std::move(draft);
    }
    for (auto diagnostics : snapshot.diagnostics) {
        diagnostics.workspace_id = workspace_id_;
        diagnostics_[diagnostics.profile_id] = std::move(diagnostics);
    }
    for (auto plan : snapshot.recovery_plans) {
        plan.workspace_id = workspace_id_;
        recovery_plans_[plan.profile_id] = std::move(plan);
    }
    for (auto batch : snapshot.batches) {
        batch.workspace_id = workspace_id_;
        batches_[batch.batch_id] = std::move(batch);
    }

    active_selection_ = snapshot.active_selection;
    if (active_selection_.has_value()) {
        active_selection_->workspace_id = workspace_id_;
    }
    persist_active_selection_locked();
    return {};
}

Result<void> DeviceBackendWorkspace::execute_batch(
    const StableId& batch_id,
    CancelTokenPtr cancel,
    const DeviceBackendBatchExecutionHooks& hooks) {
    DeviceBackendBatchRecord current;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = batches_.find(batch_id);
        if (it == batches_.end()) {
            return Status::not_found("Device backend batch not found", std::string(kDomain));
        }
        it->second.state = DeviceBackendBatchState::Running;
        current = it->second;
    }
    on_batch_updated.emit(current);

    for (const auto& profile_id : current.profile_ids) {
        if (cancel && cancel->is_cancelled()) {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = batches_.find(batch_id);
            if (it != batches_.end()) {
                it->second.state = DeviceBackendBatchState::Cancelled;
                it->second.completed_timestamp = now_ms();
                batch_cv_.notify_all();
                on_batch_updated.emit(it->second);
            }
            return Status::cancelled(
                "Device backend batch execution cancelled",
                std::string(kDomain));
        }

        std::optional<DeviceBackendSelection> promoted_selection;

        if (current.run_diagnostics) {
            auto diagnostics = hooks.diagnose
                ? hooks.diagnose(profile_id)
                : diagnose(profile_id, true);
            if (!diagnostics.ok()) {
                std::lock_guard<std::mutex> lock(mutex_);
                auto& batch = batches_.at(batch_id);
                ++batch.failed_profiles;
                batch.errors.push_back(diagnostics.error().message());
                if (batch.stop_on_failure) {
                    batch.state = DeviceBackendBatchState::Failed;
                    batch.completed_timestamp = now_ms();
                    batch_cv_.notify_all();
                    on_batch_updated.emit(batch);
                    return diagnostics.error();
                }
                continue;
            }

            if (current.auto_recover
                && diagnostics.value().health == DeviceBackendHealth::Failed) {
                auto recovered = hooks.recover
                    ? hooks.recover(profile_id)
                    : recover(profile_id);
                if (!recovered.ok()) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    auto& batch = batches_.at(batch_id);
                    ++batch.failed_profiles;
                    batch.errors.push_back(recovered.error().message());
                    if (batch.stop_on_failure) {
                        batch.state = DeviceBackendBatchState::Failed;
                        batch.completed_timestamp = now_ms();
                        batch_cv_.notify_all();
                        on_batch_updated.emit(batch);
                        return recovered.error();
                    }
                    continue;
                }
                promoted_selection = recovered.value();
            }
        }

        if (!promoted_selection.has_value()) {
            auto selection = hooks.activate
                ? hooks.activate(profile_id)
                : apply_profile(profile_id);
            if (!selection.ok()) {
                std::lock_guard<std::mutex> lock(mutex_);
                auto& batch = batches_.at(batch_id);
                ++batch.failed_profiles;
                batch.errors.push_back(selection.error().message());
                if (batch.stop_on_failure) {
                    batch.state = DeviceBackendBatchState::Failed;
                    batch.completed_timestamp = now_ms();
                    batch_cv_.notify_all();
                    on_batch_updated.emit(batch);
                    return selection.error();
                }
                continue;
            }
            promoted_selection = selection.value();
        }

        std::lock_guard<std::mutex> lock(mutex_);
        auto& batch = batches_.at(batch_id);
        ++batch.completed_profiles;
        batch.selections.push_back(*promoted_selection);
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto& batch = batches_.at(batch_id);
        batch.completed_timestamp = now_ms();
        batch.state = batch.failed_profiles > 0
            ? DeviceBackendBatchState::Failed
            : DeviceBackendBatchState::Completed;
        batch_cv_.notify_all();
        on_batch_updated.emit(batch);
        if (batch.state == DeviceBackendBatchState::Failed) {
            return Status::failed_precondition(
                "Device backend batch completed with failures",
                std::string(kDomain));
        }
    }
    return {};
}

Result<void> DeviceBackendWorkspace::process_task_queue_background() {
    return task_queue_.process_all();
}

void DeviceBackendWorkspace::run_background_worker() {
    for (;;) {
        (void)process_task_queue_background();

        bool should_exit = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (shutting_down_ || task_queue_.empty()) {
                worker_running_ = false;
                should_exit = true;
            }
        }

        if (should_exit) {
            return;
        }
    }
}

void DeviceBackendWorkspace::ensure_background_worker() {
    bool launch_worker = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!shutting_down_ && !worker_running_ && !task_queue_.empty()) {
            worker_running_ = true;
            launch_worker = true;
        }
    }

    if (launch_worker) {
        background_pool_.submit([this] { run_background_worker(); });
    }
}

void DeviceBackendWorkspace::persist_active_selection_locked() const {
    if (!project_config_) {
        return;
    }

    const std::string prefix = "render.device_backend.workspace."
        + workspace_id_.to_string() + ".active_selection";

    if (!active_selection_.has_value()) {
        project_config_->remove(prefix + ".profile_id");
        project_config_->remove(prefix + ".backend");
        project_config_->remove(prefix + ".device_name");
        project_config_->remove(prefix + ".validated");
        return;
    }

    project_config_->set(prefix + ".profile_id", active_selection_->profile_id.to_string());
    project_config_->set(prefix + ".backend", std::string(gpu_backend_name(active_selection_->backend)));
    project_config_->set(prefix + ".device_name", active_selection_->device_name);
    project_config_->set(prefix + ".validated", active_selection_->validated);
}

} // namespace hola::render
