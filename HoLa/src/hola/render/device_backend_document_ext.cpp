#include "hola/render/device_backend_document.h"

#include "hola/core/json_reader.h"
#include "hola/node/object_model.h"

#include <algorithm>
#include <unordered_set>

namespace hola::render {

namespace {

constexpr std::string_view kDomain = "render.device_backend.document.ext";

void collect_payload_object_ids(JsonReader& reader,
                                JsonReader::Token token,
                                std::string_view current_key,
                                std::vector<StableId>& out_ids) {
    using Token = JsonReader::Token;

    if (token == Token::ObjectBegin) {
        while (true) {
            token = reader.next();
            if (token == Token::ObjectEnd || token == Token::End || token == Token::Error) {
                return;
            }
            if (token != Token::Key) {
                if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
                    auto skipped = reader.skip_value();
                    (void)skipped;
                }
                continue;
            }

            const std::string key(reader.string_value());
            token = reader.next();
            collect_payload_object_ids(reader, token, key, out_ids);
        }
    }

    if (token == Token::ArrayBegin) {
        while (true) {
            token = reader.next();
            if (token == Token::ArrayEnd || token == Token::End || token == Token::Error) {
                return;
            }
            collect_payload_object_ids(reader, token, current_key, out_ids);
        }
    }

    if (token == Token::String) {
        const bool looks_like_id_field =
            current_key == "object_id"
            || current_key == "source_object_id"
            || current_key == "target_object_id"
            || current_key == "scene_object_id"
            || (current_key.size() > 10
                && current_key.substr(current_key.size() - 10) == "_object_id");
        if (!looks_like_id_field) {
            return;
        }

        auto parsed = StableId::parse(reader.string_value(), std::string(kDomain));
        if (parsed.ok() && !parsed.value().is_nil()) {
            out_ids.push_back(parsed.value());
        }
    }
}

std::vector<StableId> extract_payload_object_ids(std::string_view payload) {
    std::vector<StableId> ids;
    if (payload.empty()) {
        return ids;
    }

    JsonReader reader(payload);
    const auto token = reader.next();
    if (token != JsonReader::Token::ObjectBegin && token != JsonReader::Token::ArrayBegin) {
        return ids;
    }

    collect_payload_object_ids(reader, token, {}, ids);
    std::sort(ids.begin(), ids.end(), [](const StableId& lhs, const StableId& rhs) {
        return lhs.to_string() < rhs.to_string();
    });
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

void append_lifecycle_route_object_ids(const node::ObjectLifecycleRoute& route,
                                       std::vector<StableId>& out_ids) {
    const auto append_if_valid = [&](const node::LifecycleAnchor& anchor) {
        if (!anchor.object_id.is_nil()) {
            out_ids.push_back(anchor.object_id);
        }
    };

    append_if_valid(route.project);
    append_if_valid(route.timeline);
    append_if_valid(route.history);
    append_if_valid(route.delivery);
}

bool diagnostics_is_healthy(const DeviceBackendDiagnostics& diagnostics) {
    return diagnostics.health == DeviceBackendHealth::Healthy
        || diagnostics.health == DeviceBackendHealth::Degraded;
}

bool diagnostics_is_degraded(const DeviceBackendDiagnostics& diagnostics) {
    return diagnostics.health == DeviceBackendHealth::Degraded;
}

i64 background_task_sort_timestamp(const DeviceBackendBackgroundTask& task) {
    if (task.finished_at_ms > 0) {
        return task.finished_at_ms;
    }
    if (task.started_at_ms > 0) {
        return task.started_at_ms;
    }
    return task.created_at_ms;
}

bool is_newer_background_task(
    const DeviceBackendBackgroundTask& candidate,
    const DeviceBackendBackgroundTask& current) {
    const i64 candidate_time = background_task_sort_timestamp(candidate);
    const i64 current_time = background_task_sort_timestamp(current);
    if (candidate_time != current_time) {
        return candidate_time > current_time;
    }
    return candidate.id.to_string() > current.id.to_string();
}

void remember_latest_background_task(
    std::optional<DeviceBackendBackgroundTask>& latest,
    const DeviceBackendBackgroundTask& task) {
    if (!latest.has_value() || is_newer_background_task(task, *latest)) {
        latest = task;
    }
}

} // namespace

node::ObjectRef DeviceBackendDocument::to_ref() const {
    node::ObjectRef ref;
    ref.kind = node::ObjectKind::NodeGraphDocument;
    ref.object_id = id_.raw();
    ref.type_name = "hola.render.DeviceBackendDocument";
    ref.interface_name = "hola.render.device_backend";

    if (workspace_) {
        const auto active = workspace_->active_selection();
        if (active.has_value()) {
            const auto version = active_version(active->profile_id);
            if (version.has_value()) {
                ref.version_id = version->boundary.version_id;
            }
        }
    }

    return ref;
}

std::vector<DeviceBackendBridgeBindingView> DeviceBackendDocument::bridge_bindings() const {
    std::vector<DeviceBackendBridgeBindingView> views;
    std::lock_guard<std::mutex> lock(mutex_);

    for (const auto& [profile_id, bridges] : bridge_records_) {
        (void)profile_id;
        for (const auto& bridge : bridges) {
            DeviceBackendBridgeBindingView view;
            view.profile_id = bridge.profile_id;
            view.bridge_id = bridge.bridge_id;
            view.bridge_key = bridge.bridge_key.empty()
                ? bridge.bridge_id.to_string()
                : bridge.bridge_key;
            view.source_route = bridge.source_route;
            view.target_route = bridge.target_route;
            view.payload = bridge.payload;
            view.enabled = bridge.enabled;
            view.object_ids = extract_payload_object_ids(bridge.payload);
            const auto route_it = lifecycle_routes_.find(bridge.profile_id);
            if (route_it != lifecycle_routes_.end()) {
                append_lifecycle_route_object_ids(route_it->second, view.object_ids);
                std::sort(view.object_ids.begin(), view.object_ids.end(), [](const StableId& lhs,
                                                                             const StableId& rhs) {
                    return lhs.to_string() < rhs.to_string();
                });
                view.object_ids.erase(
                    std::unique(view.object_ids.begin(), view.object_ids.end()),
                    view.object_ids.end());
            }
            views.push_back(std::move(view));
        }
    }

    std::sort(views.begin(), views.end(), [](const DeviceBackendBridgeBindingView& lhs,
                                             const DeviceBackendBridgeBindingView& rhs) {
        if (lhs.profile_id != rhs.profile_id) {
            return lhs.profile_id.to_string() < rhs.profile_id.to_string();
        }
        if (lhs.bridge_key != rhs.bridge_key) {
            return lhs.bridge_key < rhs.bridge_key;
        }
        return lhs.bridge_id.to_string() < rhs.bridge_id.to_string();
    });
    return views;
}

std::vector<StableId> DeviceBackendDocument::find_bridge_profiles(const StableId& object_id) const {
    if (object_id.is_nil()) {
        return {};
    }

    std::unordered_set<StableId, StableIdHash> unique_ids;
    for (const auto& binding : bridge_bindings()) {
        if (std::find(binding.object_ids.begin(), binding.object_ids.end(), object_id)
            != binding.object_ids.end()) {
            unique_ids.insert(binding.profile_id);
        }
    }

    std::vector<StableId> result(unique_ids.begin(), unique_ids.end());
    std::sort(result.begin(), result.end(), [](const StableId& lhs, const StableId& rhs) {
        return lhs.to_string() < rhs.to_string();
    });
    return result;
}

Result<DeviceBackendGovernanceReport> DeviceBackendDocument::governance_report(
    const StableId& profile_id,
    bool refresh_diagnostics,
    bool deep_probe) {
    HOLA_TRY(ensure_profile_exists(profile_id));

    auto stored = profile(profile_id);
    if (!stored.has_value()) {
        return Status::not_found("Profile not found", std::string(kDomain));
    }

    DeviceBackendGovernanceReport report;
    report.profile_id = profile_id;
    report.bridges = bridge_bindings();
    report.bridges.erase(
        std::remove_if(
            report.bridges.begin(),
            report.bridges.end(),
            [&](const DeviceBackendBridgeBindingView& view) {
                return view.profile_id != profile_id;
            }),
        report.bridges.end());
    report.bridges_attached = !report.bridges.empty();

    const auto route = lifecycle_route(profile_id);
    report.lifecycle_bound =
        route.has_value() && route->is_bound() && route->validate().ok();

    if (refresh_diagnostics || (governance_rules_.require_recent_diagnostics
                                && !runtime_workspace()->last_diagnostics(profile_id).has_value())) {
        auto diagnostics = diagnose_profile(profile_id, deep_probe, "system", "governance refresh");
        if (diagnostics.ok()) {
            report.diagnostics = diagnostics.value();
        } else {
            report.blockers.push_back(
                "Failed to capture diagnostics: " + diagnostics.error().message());
        }
    } else if (const auto diagnostics = runtime_workspace()->last_diagnostics(profile_id);
               diagnostics.has_value()) {
        report.diagnostics = *diagnostics;
    }

    report.diagnostics_available = report.diagnostics.has_value();
    report.diagnostics_healthy =
        report.diagnostics.has_value() && diagnostics_is_healthy(*report.diagnostics);

    if (report.diagnostics.has_value()) {
        auto recovery = runtime_workspace()->plan_recovery(*report.diagnostics);
        if (recovery.ok()) {
            report.recovery_plan = recovery.value();
        } else {
            report.warnings.push_back(
                "Recovery planning is unavailable: " + recovery.error().message());
        }
    }

    const auto recovery_history = recovery_points(profile_id);
    report.recovery_points_available = !recovery_history.empty();

    const auto active_selection = runtime_workspace()->active_selection();
    if (active_selection.has_value() && active_selection->profile_id == profile_id) {
        report.active_selection = active_selection;
        report.active_selection_available = true;
        report.active_selection_validated = active_selection->validated;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto remember_task = [&](const DeviceBackendBackgroundTask& task) {
            if (task.profile_id != profile_id) {
                return;
            }
            remember_latest_background_task(report.latest_task, task);
            switch (task.state) {
                case DeviceBackendTaskState::Pending:
                    ++report.pending_task_count;
                    break;
                case DeviceBackendTaskState::Running:
                    ++report.running_task_count;
                    break;
                case DeviceBackendTaskState::Completed:
                    ++report.completed_task_count;
                    break;
                case DeviceBackendTaskState::Failed:
                    ++report.failed_task_count;
                    break;
                case DeviceBackendTaskState::Cancelled:
                    ++report.cancelled_task_count;
                    break;
            }
        };
        for (const auto& task : pending_) {
            remember_task(task.meta);
        }
        for (const auto& task : running_) {
            remember_task(task);
        }
        for (const auto& task : completed_) {
            remember_task(task);
        }
        for (const auto& task : failed_) {
            remember_task(task);
        }
        for (const auto& task : cancelled_) {
            remember_task(task);
        }
        report.background_tasks_idle =
            report.pending_task_count == 0 && report.running_task_count == 0;

        report.audit_log_available = std::any_of(
            audit_log_.begin(),
            audit_log_.end(),
            [&](const DeviceBackendAuditEntry& entry) {
                return entry.profile_id == profile_id;
            });
    }

    const bool batch_like_mode =
        stored->intent.mode == DeviceBackendMode::BatchCompute
        || stored->intent.mode == DeviceBackendMode::Delivery;
    report.batch_ready =
        !batch_like_mode
        || !governance_rules_.require_background_safe_batches
        || stored->intent.background_safe;

    if (governance_rules_.require_lifecycle_route && !report.lifecycle_bound) {
        report.blockers.push_back("Lifecycle route is not fully bound.");
    }
    if (governance_rules_.require_bridge_attachment && !report.bridges_attached) {
        report.blockers.push_back("No cross-direction bridge is attached.");
    }
    if (governance_rules_.require_recent_diagnostics && !report.diagnostics_available) {
        report.blockers.push_back("Diagnostics have not been captured for this profile.");
    }
    if (report.diagnostics.has_value()) {
        if (!report.diagnostics_healthy) {
            report.blockers.push_back(
                "Diagnostics health is "
                + std::string(device_backend_health_name(report.diagnostics->health))
                + ".");
        } else if (diagnostics_is_degraded(*report.diagnostics)) {
            report.warnings.push_back("Diagnostics are degraded and require operator review.");
        }
    }

    const bool has_active_version = active_version(profile_id).has_value();
    if (governance_rules_.require_valid_active_selection && has_active_version) {
        if (!report.active_selection_available) {
            report.blockers.push_back("The active version is not backed by a live device selection.");
        } else if (!report.active_selection_validated) {
            report.blockers.push_back("The active device selection has not been validated.");
        }
    }

    if (governance_rules_.require_recovery_points_for_activation
        && !report.recovery_points_available) {
        report.warnings.push_back("No recovery checkpoint has been recorded for this profile.");
    }
    if (governance_rules_.require_audit_log && !report.audit_log_available) {
        report.warnings.push_back("No document audit entries were recorded for this profile.");
    }
    if (governance_rules_.require_background_safe_batches && !report.batch_ready) {
        report.blockers.push_back("Batch or delivery mode requires background-safe execution.");
    }
    if (report.failed_task_count > 0 && report.latest_task.has_value()
        && report.latest_task->state == DeviceBackendTaskState::Failed) {
        report.blockers.push_back(
            report.latest_task->last_error.empty()
                ? "Latest background task failed."
                : "Latest background task failed: " + report.latest_task->last_error);
    } else if (report.cancelled_task_count > 0 && report.latest_task.has_value()
               && report.latest_task->state == DeviceBackendTaskState::Cancelled) {
        report.warnings.push_back("Latest background task was cancelled.");
    }
    if (!report.background_tasks_idle) {
        report.warnings.push_back("Background task is still pending or running.");
    }

    for (const auto& bridge : report.bridges) {
        if (!bridge.enabled) {
            report.warnings.push_back(
                "Bridge '" + bridge.bridge_key + "' is disabled.");
        }
        if (bridge.object_ids.empty()) {
            report.warnings.push_back(
                "Bridge '" + bridge.bridge_key + "' does not expose a bound object id in its payload.");
        }
    }

    if (!report.blockers.empty()) {
        report.health = DeviceBackendGovernanceHealth::Blocked;
    } else if (!report.warnings.empty()) {
        report.health = DeviceBackendGovernanceHealth::AttentionNeeded;
    } else {
        report.health = DeviceBackendGovernanceHealth::Nominal;
    }
    return report;
}

} // namespace hola::render
