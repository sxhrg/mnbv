#include "hola/render/device_backend_workspace.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"
#include "hola/render/device_backend_catalog.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hola::render {

namespace {

using Token = JsonReader::Token;
constexpr char kDeviceBackendWorkspaceDomain[] = "render.device_backend.workspace";

i64 workspace_now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(
        system_clock::now().time_since_epoch()).count();
}

std::string normalize_actor(std::string actor) {
    return actor.empty() ? "system" : actor;
}

bool is_virtual_workspace_path(std::string_view path_value) {
    return path_value.find("://") != std::string_view::npos;
}

bool is_normalized_virtual_workspace_path(std::string_view path_value) {
    const auto scheme_sep = path_value.find(":/");
    if (scheme_sep == std::string_view::npos || scheme_sep == 0) {
        return false;
    }
    if (scheme_sep == 1 && std::isalpha(static_cast<unsigned char>(path_value.front()))) {
        return false;
    }
    if (scheme_sep + 2 < path_value.size() && path_value[scheme_sep + 2] == '/') {
        return false;
    }
    for (size_t index = 0; index < scheme_sep; ++index) {
        const unsigned char ch = static_cast<unsigned char>(path_value[index]);
        if (!(std::isalnum(ch) || ch == '+' || ch == '-' || ch == '.')) {
            return false;
        }
    }
    return true;
}

bool is_persistable_workspace_path(std::string_view path_value) {
    return !path_value.empty() && !is_virtual_workspace_path(path_value);
}

std::string normalize_optional_workspace_path(std::string path_value) {
    if (path_value.empty()) {
        return {};
    }
    if (is_virtual_workspace_path(path_value)) {
        return path_value;
    }
    if (is_normalized_virtual_workspace_path(path_value)) {
        const auto scheme_sep = path_value.find(":/");
        path_value.insert(scheme_sep + 1, "/");
        return path_value;
    }
    return path::normalize(path_value);
}

Result<void> ensure_parent_directory(std::string_view file_path) {
    if (!is_persistable_workspace_path(file_path)) {
        return {};
    }
    const std::string parent_dir(path::parent(file_path));
    if (parent_dir.empty()) {
        return {};
    }
    return path::create_directories(parent_dir);
}

std::string default_binding_key(const DeviceBackendDocument& document) {
    return "render.device_backend." + document.id().to_string();
}

std::string default_primary_path(const DeviceBackendDocument& document) {
    return "render://device-backend/" + document.id().to_string();
}

std::string default_recovery_path(const DeviceBackendDocument& document,
                                  const DeviceBackendDocumentSnapshot& snapshot) {
    return snapshot.recovery_points.empty()
        ? std::string()
        : "render://device-backend/" + document.id().to_string() + "/recovery";
}

bool diagnostics_is_healthy(const DeviceBackendDiagnostics& diagnostics) {
    return diagnostics.health == DeviceBackendHealth::Healthy
        || diagnostics.health == DeviceBackendHealth::Degraded;
}

const char* gpu_backend_name(GpuBackend backend) {
    switch (backend) {
        case GpuBackend::None: return "None";
        case GpuBackend::Vulkan: return "Vulkan";
        case GpuBackend::D3D12: return "D3D12";
        case GpuBackend::Metal: return "Metal";
        default: return "Unknown";
    }
}

Status unexpected_token(std::string_view field) {
    return Status::parse_error(
        "Unexpected JSON token while parsing " + std::string(field),
        kDeviceBackendWorkspaceDomain);
}

template <typename Id>
Result<Id> parse_typed_id(std::string_view text, std::string_view field_name) {
    auto parsed = Id::parse(text);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("Invalid typed id for ") + std::string(field_name),
            kDeviceBackendWorkspaceDomain);
    }
    return parsed.value();
}

Result<SemanticVersion> parse_semantic_version(std::string_view text,
                                               std::string_view field_name) {
    auto parsed = SemanticVersion::parse(text, kDeviceBackendWorkspaceDomain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("Invalid semantic version for ") + std::string(field_name),
            kDeviceBackendWorkspaceDomain);
    }
    return parsed.value();
}

Result<std::string> read_string(JsonReader& reader, Token token, std::string_view field) {
    if (token == Token::Null) {
        return std::string{};
    }
    if (token != Token::String) {
        return unexpected_token(field);
    }
    return std::string(reader.string_value());
}

Result<std::vector<std::string>> read_string_array(JsonReader& reader,
                                                   Token token,
                                                   std::string_view field) {
    if (token != Token::ArrayBegin) {
        return unexpected_token(field);
    }

    std::vector<std::string> values;
    while (true) {
        token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return unexpected_token(field);
        }
        values.emplace_back(reader.string_value());
    }
    return values;
}

void write_string_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<std::string>& values) {
    writer.key(key);
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

void write_id_array(JsonWriter& writer,
                    std::string_view key,
                    const std::vector<StableId>& ids) {
    writer.key(key);
    writer.begin_array();
    for (const auto& id : ids) {
        writer.value_string(id.to_string());
    }
    writer.end_array();
}

Result<std::vector<StableId>> read_id_array(JsonReader& reader,
                                            Token token,
                                            std::string_view field) {
    if (token != Token::ArrayBegin) {
        return unexpected_token(field);
    }

    std::vector<StableId> ids;
    while (true) {
        token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        auto text = read_string(reader, token, field);
        if (!text.ok()) {
            return text.error();
        }
        auto parsed = StableId::parse(text.value(), kDeviceBackendWorkspaceDomain);
        if (!parsed.ok()) {
            return parsed.error();
        }
        ids.push_back(parsed.value());
    }
    return ids;
}

bool skip_if_nested(JsonReader& reader, Token token);

void write_background_task(JsonWriter& writer, const DeviceBackendBackgroundTask& task) {
    writer.begin_object();
    writer.write("id", task.id.to_string());
    writer.write("profile_id", task.profile_id.to_string());
    writer.write("kind", static_cast<i64>(task.kind));
    writer.write("kind_name", std::string(device_backend_task_kind_name(task.kind)));
    writer.write("name", task.name);
    writer.write("state", static_cast<i64>(task.state));
    writer.write("state_name", std::string(device_backend_task_state_name(task.state)));
    writer.write("deep_probe", task.deep_probe);
    writer.write("created_at_ms", task.created_at_ms);
    writer.write("started_at_ms", task.started_at_ms);
    writer.write("finished_at_ms", task.finished_at_ms);
    writer.write("actor", task.actor);
    writer.write("summary", task.summary);
    writer.write("last_error", task.last_error);
    if (task.batch_id.has_value()) {
        writer.write("batch_id", task.batch_id->to_string());
    } else {
        writer.write_null("batch_id");
    }
    writer.end_object();
}

Result<DeviceBackendBackgroundTask> read_background_task(JsonReader& reader,
                                                         Token token,
                                                         std::string_view field) {
    if (token != Token::ObjectBegin) {
        return unexpected_token(field);
    }

    DeviceBackendBackgroundTask task;
    task.id = {};
    task.profile_id = {};
    task.batch_id.reset();

    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token(field);
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "id") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            if (!value.value().empty()) {
                auto parsed = parse_typed_id<DeviceBackendTaskId>(value.value(), key);
                if (!parsed.ok()) return parsed.error();
                task.id = parsed.value();
            }
        } else if (key == "profile_id") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            if (!value.value().empty()) {
                auto parsed = StableId::parse(value.value(), kDeviceBackendWorkspaceDomain);
                if (!parsed.ok()) return parsed.error();
                task.profile_id = parsed.value();
            }
        } else if (key == "kind" && token == Token::Number) {
            task.kind = static_cast<DeviceBackendTaskKind>(reader.integer_value());
        } else if (key == "name") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            task.name = std::move(value.value());
        } else if (key == "state" && token == Token::Number) {
            task.state = static_cast<DeviceBackendTaskState>(reader.integer_value());
        } else if (key == "deep_probe" && token == Token::Bool) {
            task.deep_probe = reader.bool_value();
        } else if (key == "created_at_ms" && token == Token::Number) {
            task.created_at_ms = reader.integer_value();
        } else if (key == "started_at_ms" && token == Token::Number) {
            task.started_at_ms = reader.integer_value();
        } else if (key == "finished_at_ms" && token == Token::Number) {
            task.finished_at_ms = reader.integer_value();
        } else if (key == "actor") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            task.actor = std::move(value.value());
        } else if (key == "summary") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            task.summary = std::move(value.value());
        } else if (key == "last_error") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            task.last_error = std::move(value.value());
        } else if (key == "batch_id") {
            if (token == Token::Null) {
                task.batch_id.reset();
            } else if (token == Token::String) {
                auto parsed = StableId::parse(reader.string_value(), kDeviceBackendWorkspaceDomain);
                if (!parsed.ok()) return parsed.error();
                task.batch_id = parsed.value();
            } else {
                return unexpected_token(key);
            }
        } else if (!skip_if_nested(reader, token)) {
            continue;
        }
    }

    return task;
}

struct LatestBatchContext {
    std::optional<DeviceBackendBatchRecord> batch_record;
    std::optional<DeviceBackendBackgroundTask> batch_task;
    std::optional<DeviceBackendTaskId> batch_task_id;
};

i64 batch_sort_timestamp(const DeviceBackendBatchRecord& batch) {
    return std::max(batch.created_timestamp, batch.completed_timestamp);
}

i64 task_sort_timestamp(const DeviceBackendBackgroundTask& task) {
    return std::max(task.created_at_ms, std::max(task.started_at_ms, task.finished_at_ms));
}

bool batch_matches_profile(const DeviceBackendBatchRecord& batch, const StableId& profile_id) {
    if (profile_id.is_nil()) {
        return true;
    }
    return std::find(batch.profile_ids.begin(), batch.profile_ids.end(), profile_id)
        != batch.profile_ids.end();
}

void maybe_update_latest_batch(const DeviceBackendBatchRecord& candidate,
                               std::optional<DeviceBackendBatchRecord>& latest) {
    if (!latest.has_value()) {
        latest = candidate;
        return;
    }

    const i64 candidate_time = batch_sort_timestamp(candidate);
    const i64 latest_time = batch_sort_timestamp(*latest);
    if (candidate_time > latest_time
        || (candidate_time == latest_time
            && candidate.batch_id.to_string() > latest->batch_id.to_string())) {
        latest = candidate;
    }
}

void maybe_update_latest_batch_task(const DeviceBackendBackgroundTask& candidate,
                                    const StableId& batch_id,
                                    const StableId& profile_id,
                                    std::optional<DeviceBackendBackgroundTask>& latest) {
    if (!candidate.batch_id.has_value() || candidate.batch_id->is_nil()
        || *candidate.batch_id != batch_id) {
        return;
    }
    if (!profile_id.is_nil() && candidate.profile_id != profile_id) {
        return;
    }
    if (!latest.has_value()) {
        latest = candidate;
        return;
    }

    const i64 candidate_time = task_sort_timestamp(candidate);
    const i64 latest_time = task_sort_timestamp(*latest);
    if (candidate_time > latest_time
        || (candidate_time == latest_time && candidate.id.to_string() > latest->id.to_string())) {
        latest = candidate;
    }
}

void maybe_update_latest_task(const DeviceBackendBackgroundTask& candidate,
                              const StableId& profile_id,
                              DeviceBackendTaskKind kind,
                              std::optional<DeviceBackendBackgroundTask>& latest) {
    if (candidate.kind != kind) {
        return;
    }
    if (!profile_id.is_nil() && candidate.profile_id != profile_id) {
        return;
    }
    if (!latest.has_value()) {
        latest = candidate;
        return;
    }

    const i64 candidate_time = task_sort_timestamp(candidate);
    const i64 latest_time = task_sort_timestamp(*latest);
    if (candidate_time > latest_time
        || (candidate_time == latest_time && candidate.id.to_string() > latest->id.to_string())) {
        latest = candidate;
    }
}

void maybe_update_latest_task(const DeviceBackendBackgroundTask& candidate,
                              const StableId& profile_id,
                              std::optional<DeviceBackendBackgroundTask>& latest) {
    if (!profile_id.is_nil() && candidate.profile_id != profile_id) {
        return;
    }
    if (!latest.has_value()) {
        latest = candidate;
        return;
    }

    const i64 candidate_time = task_sort_timestamp(candidate);
    const i64 latest_time = task_sort_timestamp(*latest);
    if (candidate_time > latest_time
        || (candidate_time == latest_time && candidate.id.to_string() > latest->id.to_string())) {
        latest = candidate;
    }
}

LatestBatchContext resolve_latest_batch_context(const DeviceBackendDocumentSnapshot& snapshot,
                                               const StableId& profile_id) {
    LatestBatchContext context;
    for (const auto& batch : snapshot.workspace.batches) {
        if (!batch_matches_profile(batch, profile_id)) {
            continue;
        }
        maybe_update_latest_batch(batch, context.batch_record);
    }

    if (!context.batch_record.has_value()) {
        return context;
    }

    std::optional<DeviceBackendBackgroundTask> latest_task;
    auto consider_tasks = [&](const auto& tasks) {
        for (const auto& task : tasks) {
            maybe_update_latest_batch_task(
                task,
                context.batch_record->batch_id,
                profile_id,
                latest_task);
        }
    };

    consider_tasks(snapshot.pending_tasks);
    consider_tasks(snapshot.running_tasks);
    consider_tasks(snapshot.completed_tasks);
    consider_tasks(snapshot.failed_tasks);
    consider_tasks(snapshot.cancelled_tasks);

    if (latest_task.has_value()) {
        context.batch_task = latest_task;
        context.batch_task_id = latest_task->id;
    }
    return context;
}

std::optional<DeviceBackendBackgroundTask> resolve_latest_task(
    const DeviceBackendDocumentSnapshot& snapshot,
    const StableId& profile_id,
    DeviceBackendTaskKind kind) {
    std::optional<DeviceBackendBackgroundTask> latest_task;
    auto consider_tasks = [&](const auto& tasks) {
        for (const auto& task : tasks) {
            maybe_update_latest_task(task, profile_id, kind, latest_task);
        }
    };

    consider_tasks(snapshot.pending_tasks);
    consider_tasks(snapshot.running_tasks);
    consider_tasks(snapshot.completed_tasks);
    consider_tasks(snapshot.failed_tasks);
    consider_tasks(snapshot.cancelled_tasks);
    return latest_task;
}

std::optional<DeviceBackendBackgroundTask> resolve_latest_task(
    const DeviceBackendDocumentSnapshot& snapshot,
    const StableId& profile_id) {
    std::optional<DeviceBackendBackgroundTask> latest_task;
    auto consider_tasks = [&](const auto& tasks) {
        for (const auto& task : tasks) {
            maybe_update_latest_task(task, profile_id, latest_task);
        }
    };

    consider_tasks(snapshot.pending_tasks);
    consider_tasks(snapshot.running_tasks);
    consider_tasks(snapshot.completed_tasks);
    consider_tasks(snapshot.failed_tasks);
    consider_tasks(snapshot.cancelled_tasks);
    return latest_task;
}

template <typename Set>
std::vector<StableId> sorted_ids(const Set& ids) {
    std::vector<StableId> result(ids.begin(), ids.end());
    std::sort(result.begin(), result.end(), [](const StableId& lhs, const StableId& rhs) {
        return lhs.to_string() < rhs.to_string();
    });
    return result;
}

void collect_route_ids(const node::ObjectLifecycleRoute& route,
                       std::unordered_set<StableId, StableIdHash>& project_ids,
                       std::unordered_set<StableId, StableIdHash>& timeline_ids,
                       std::unordered_set<StableId, StableIdHash>& history_ids,
                       std::unordered_set<StableId, StableIdHash>& delivery_ids) {
    if (!route.project.object_id.is_nil()) {
        project_ids.insert(route.project.object_id);
    }
    if (!route.timeline.object_id.is_nil()) {
        timeline_ids.insert(route.timeline.object_id);
    }
    if (!route.history.object_id.is_nil()) {
        history_ids.insert(route.history.object_id);
    }
    if (!route.delivery.object_id.is_nil()) {
        delivery_ids.insert(route.delivery.object_id);
    }
}

void collect_intent_ids(const DeviceBackendIntent& intent,
                        std::unordered_set<StableId, StableIdHash>& project_ids,
                        std::unordered_set<StableId, StableIdHash>& timeline_ids,
                        std::unordered_set<StableId, StableIdHash>& history_ids,
                        std::unordered_set<StableId, StableIdHash>& delivery_ids) {
    if (!intent.project_id.is_nil()) {
        project_ids.insert(intent.project_id);
    }
    if (!intent.timeline_id.is_nil()) {
        timeline_ids.insert(intent.timeline_id);
    }
    if (!intent.history_id.is_nil()) {
        history_ids.insert(intent.history_id);
    }
    if (!intent.delivery_id.is_nil()) {
        delivery_ids.insert(intent.delivery_id);
    }
}

void write_descriptor(JsonWriter& writer, const DeviceBackendWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("document_id", descriptor.document_id.to_string());
    writer.write("workspace_id", descriptor.workspace_id.to_string());
    writer.write("schema_version", descriptor.schema_version.to_string());
    writer.write("binding_key", descriptor.binding_key);
    writer.write("display_name", descriptor.display_name);
    writer.write("primary_path", descriptor.primary_path);
    writer.write("recovery_path", descriptor.recovery_path);
    writer.write("module", descriptor.module);
    writer.write("surface", descriptor.surface);
    writer.write("kind", descriptor.kind);
    writer.write("actor", descriptor.actor);
    writer.write("governance_health", static_cast<i64>(descriptor.governance_health));
    writer.write("governance_health_name",
                 std::string(device_backend_governance_health_name(descriptor.governance_health)));
    writer.write("profile_count", descriptor.profile_count);
    writer.write("draft_count", descriptor.draft_count);
    writer.write("bridge_count", descriptor.bridge_count);
    writer.write("version_count", descriptor.version_count);
    writer.write("audit_count", descriptor.audit_count);
    writer.write("recovery_point_count", descriptor.recovery_point_count);
    writer.write("batch_count", descriptor.batch_count);
    writer.write("latest_batch_id", descriptor.latest_batch_id.to_string());
    writer.write("latest_batch_name", descriptor.latest_batch_name);
    writer.write("latest_batch_state", descriptor.latest_batch_state);
    if (descriptor.latest_batch_task_id.has_value()) {
        writer.write("latest_batch_task_id", descriptor.latest_batch_task_id->to_string());
    } else {
        writer.write_null("latest_batch_task_id");
    }
    if (descriptor.latest_batch_task.has_value()) {
        writer.key("latest_batch_task");
        write_background_task(writer, *descriptor.latest_batch_task);
    } else {
        writer.write_null("latest_batch_task");
    }
    if (descriptor.latest_diagnostics_task_id.has_value()) {
        writer.write(
            "latest_diagnostics_task_id",
            descriptor.latest_diagnostics_task_id->to_string());
    } else {
        writer.write_null("latest_diagnostics_task_id");
    }
    writer.write("latest_diagnostics_task_name", descriptor.latest_diagnostics_task_name);
    writer.write("latest_diagnostics_task_state", descriptor.latest_diagnostics_task_state);
    if (descriptor.latest_diagnostics_task.has_value()) {
        writer.key("latest_diagnostics_task");
        write_background_task(writer, *descriptor.latest_diagnostics_task);
    } else {
        writer.write_null("latest_diagnostics_task");
    }
    if (descriptor.latest_recovery_task_id.has_value()) {
        writer.write(
            "latest_recovery_task_id",
            descriptor.latest_recovery_task_id->to_string());
    } else {
        writer.write_null("latest_recovery_task_id");
    }
    writer.write("latest_recovery_task_name", descriptor.latest_recovery_task_name);
    writer.write("latest_recovery_task_state", descriptor.latest_recovery_task_state);
    if (descriptor.latest_recovery_task.has_value()) {
        writer.key("latest_recovery_task");
        write_background_task(writer, *descriptor.latest_recovery_task);
    } else {
        writer.write_null("latest_recovery_task");
    }
    if (descriptor.latest_task_id.has_value()) {
        writer.write("latest_task_id", descriptor.latest_task_id->to_string());
    } else {
        writer.write_null("latest_task_id");
    }
    writer.write("latest_task_name", descriptor.latest_task_name);
    writer.write("latest_task_state", descriptor.latest_task_state);
    if (descriptor.latest_task.has_value()) {
        writer.key("latest_task");
        write_background_task(writer, *descriptor.latest_task);
    } else {
        writer.write_null("latest_task");
    }
    writer.write("pending_task_count", descriptor.pending_task_count);
    writer.write("running_task_count", descriptor.running_task_count);
    writer.write("completed_task_count", descriptor.completed_task_count);
    writer.write("failed_task_count", descriptor.failed_task_count);
    writer.write("cancelled_task_count", descriptor.cancelled_task_count);
    writer.write("background_tasks_idle", descriptor.background_tasks_idle);
    writer.write("active_updated_at_ms", descriptor.active_updated_at_ms);
    writer.write("active_profile_id", descriptor.active_profile_id.to_string());
    writer.write("active_selection_id", descriptor.active_selection_id.to_string());
    writer.write("active_backend", descriptor.active_backend);
    writer.write("active_device_name", descriptor.active_device_name);
    writer.write("active_selection_degraded", descriptor.active_selection_degraded);
    writer.write("has_active_selection", descriptor.has_active_selection);
    writer.write("active_selection_validated", descriptor.active_selection_validated);
    writer.write("active_selection_revision", descriptor.active_selection_revision);
    writer.write("active_selection_timestamp", descriptor.active_selection_timestamp);
    writer.write("active_selection_rationale", descriptor.active_selection_rationale);
    writer.write("modified", descriptor.modified);
    writer.write("restore_on_launch", descriptor.restore_on_launch);
    writer.write("lifecycle_bound", descriptor.lifecycle_bound);
    writer.write("diagnostics_available", descriptor.diagnostics_available);
    writer.write("diagnostics_healthy", descriptor.diagnostics_healthy);
    writer.write("recovery_points_available", descriptor.recovery_points_available);
    writer.write("batch_ready", descriptor.batch_ready);
    write_id_array(writer, "project_ids", descriptor.project_ids);
    write_id_array(writer, "timeline_ids", descriptor.timeline_ids);
    write_id_array(writer, "history_ids", descriptor.history_ids);
    write_id_array(writer, "delivery_ids", descriptor.delivery_ids);
    write_string_array(writer, "warnings", descriptor.warnings);
    write_string_array(writer, "blockers", descriptor.blockers);
    writer.end_object();
}

bool skip_if_nested(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return false;
}

Result<DeviceBackendWorkspaceDescriptor> read_descriptor(JsonReader& reader) {
    DeviceBackendWorkspaceDescriptor descriptor;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("descriptor.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "document_id" && token == Token::String) {
            auto parsed = parse_typed_id<DeviceBackendDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.document_id = parsed.value();
        } else if (key == "workspace_id" && token == Token::String) {
            auto parsed = StableId::parse(reader.string_value(), kDeviceBackendWorkspaceDomain);
            if (!parsed.ok()) return parsed.error();
            descriptor.workspace_id = parsed.value();
        } else if (key == "schema_version" && token == Token::String) {
            auto version = parse_semantic_version(reader.string_value(), key);
            if (!version.ok()) return version.error();
            descriptor.schema_version = version.value();
        } else if (key == "binding_key") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.binding_key = std::move(value.value());
        } else if (key == "display_name") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.display_name = std::move(value.value());
        } else if (key == "primary_path") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.primary_path = normalize_optional_workspace_path(std::move(value.value()));
        } else if (key == "recovery_path") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.recovery_path = normalize_optional_workspace_path(std::move(value.value()));
        } else if (key == "module") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.module = std::move(value.value());
        } else if (key == "surface") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.surface = std::move(value.value());
        } else if (key == "kind") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.kind = std::move(value.value());
        } else if (key == "actor") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.actor = std::move(value.value());
        } else if (key == "governance_health" && token == Token::Number) {
            descriptor.governance_health =
                static_cast<DeviceBackendGovernanceHealth>(reader.integer_value());
        } else if (key == "profile_count" && token == Token::Number) {
            descriptor.profile_count = reader.integer_value();
        } else if (key == "draft_count" && token == Token::Number) {
            descriptor.draft_count = reader.integer_value();
        } else if (key == "bridge_count" && token == Token::Number) {
            descriptor.bridge_count = reader.integer_value();
        } else if (key == "version_count" && token == Token::Number) {
            descriptor.version_count = reader.integer_value();
        } else if (key == "audit_count" && token == Token::Number) {
            descriptor.audit_count = reader.integer_value();
        } else if (key == "recovery_point_count" && token == Token::Number) {
            descriptor.recovery_point_count = reader.integer_value();
        } else if (key == "batch_count" && token == Token::Number) {
            descriptor.batch_count = reader.integer_value();
        } else if (key == "latest_batch_id" && token == Token::String) {
            auto parsed = StableId::parse(reader.string_value(), kDeviceBackendWorkspaceDomain);
            if (!parsed.ok()) return parsed.error();
            descriptor.latest_batch_id = parsed.value();
        } else if (key == "latest_batch_name") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_batch_name = std::move(value.value());
        } else if (key == "latest_batch_state") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_batch_state = std::move(value.value());
        } else if (key == "latest_batch_task_id") {
            if (token == Token::Null) {
                descriptor.latest_batch_task_id.reset();
            } else if (token == Token::String) {
                auto parsed = parse_typed_id<DeviceBackendTaskId>(reader.string_value(), key);
                if (!parsed.ok()) return parsed.error();
                descriptor.latest_batch_task_id = parsed.value();
            } else {
                return unexpected_token(key);
            }
        } else if (key == "latest_batch_task") {
            if (token == Token::Null) {
                descriptor.latest_batch_task.reset();
            } else {
                auto task = read_background_task(reader, token, key);
                if (!task.ok()) return task.error();
                descriptor.latest_batch_task = std::move(task.value());
            }
        } else if (key == "latest_diagnostics_task_id") {
            if (token == Token::Null) {
                descriptor.latest_diagnostics_task_id.reset();
            } else if (token == Token::String) {
                auto parsed = parse_typed_id<DeviceBackendTaskId>(reader.string_value(), key);
                if (!parsed.ok()) return parsed.error();
                descriptor.latest_diagnostics_task_id = parsed.value();
            } else {
                return unexpected_token(key);
            }
        } else if (key == "latest_diagnostics_task_name") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_diagnostics_task_name = std::move(value.value());
        } else if (key == "latest_diagnostics_task_state") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_diagnostics_task_state = std::move(value.value());
        } else if (key == "latest_diagnostics_task") {
            if (token == Token::Null) {
                descriptor.latest_diagnostics_task.reset();
            } else {
                auto task = read_background_task(reader, token, key);
                if (!task.ok()) return task.error();
                descriptor.latest_diagnostics_task = std::move(task.value());
            }
        } else if (key == "latest_recovery_task_id") {
            if (token == Token::Null) {
                descriptor.latest_recovery_task_id.reset();
            } else if (token == Token::String) {
                auto parsed = parse_typed_id<DeviceBackendTaskId>(reader.string_value(), key);
                if (!parsed.ok()) return parsed.error();
                descriptor.latest_recovery_task_id = parsed.value();
            } else {
                return unexpected_token(key);
            }
        } else if (key == "latest_recovery_task_name") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_recovery_task_name = std::move(value.value());
        } else if (key == "latest_recovery_task_state") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_recovery_task_state = std::move(value.value());
        } else if (key == "latest_recovery_task") {
            if (token == Token::Null) {
                descriptor.latest_recovery_task.reset();
            } else {
                auto task = read_background_task(reader, token, key);
                if (!task.ok()) return task.error();
                descriptor.latest_recovery_task = std::move(task.value());
            }
        } else if (key == "latest_task_id") {
            if (token == Token::Null) {
                descriptor.latest_task_id.reset();
            } else if (token == Token::String) {
                auto parsed = parse_typed_id<DeviceBackendTaskId>(reader.string_value(), key);
                if (!parsed.ok()) return parsed.error();
                descriptor.latest_task_id = parsed.value();
            } else {
                return unexpected_token(key);
            }
        } else if (key == "latest_task_name") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_task_name = std::move(value.value());
        } else if (key == "latest_task_state") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.latest_task_state = std::move(value.value());
        } else if (key == "latest_task") {
            if (token == Token::Null) {
                descriptor.latest_task.reset();
            } else {
                auto task = read_background_task(reader, token, key);
                if (!task.ok()) return task.error();
                descriptor.latest_task = std::move(task.value());
            }
        } else if (key == "pending_task_count" && token == Token::Number) {
            descriptor.pending_task_count = reader.integer_value();
        } else if (key == "running_task_count" && token == Token::Number) {
            descriptor.running_task_count = reader.integer_value();
        } else if (key == "completed_task_count" && token == Token::Number) {
            descriptor.completed_task_count = reader.integer_value();
        } else if (key == "failed_task_count" && token == Token::Number) {
            descriptor.failed_task_count = reader.integer_value();
        } else if (key == "cancelled_task_count" && token == Token::Number) {
            descriptor.cancelled_task_count = reader.integer_value();
        } else if (key == "background_tasks_idle" && token == Token::Bool) {
            descriptor.background_tasks_idle = reader.bool_value();
        } else if (key == "active_updated_at_ms" && token == Token::Number) {
            descriptor.active_updated_at_ms = reader.integer_value();
        } else if (key == "active_profile_id" && token == Token::String) {
            auto parsed = StableId::parse(reader.string_value(), kDeviceBackendWorkspaceDomain);
            if (!parsed.ok()) return parsed.error();
            descriptor.active_profile_id = parsed.value();
        } else if (key == "active_selection_id" && token == Token::String) {
            auto parsed = StableId::parse(reader.string_value(), kDeviceBackendWorkspaceDomain);
            if (!parsed.ok()) return parsed.error();
            descriptor.active_selection_id = parsed.value();
        } else if (key == "active_backend") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.active_backend = std::move(value.value());
        } else if (key == "active_device_name") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.active_device_name = std::move(value.value());
        } else if (key == "active_selection_degraded" && token == Token::Bool) {
            descriptor.active_selection_degraded = reader.bool_value();
        } else if (key == "has_active_selection" && token == Token::Bool) {
            descriptor.has_active_selection = reader.bool_value();
        } else if (key == "active_selection_validated" && token == Token::Bool) {
            descriptor.active_selection_validated = reader.bool_value();
        } else if (key == "active_selection_revision" && token == Token::Number) {
            descriptor.active_selection_revision = reader.integer_value();
        } else if (key == "active_selection_timestamp" && token == Token::Number) {
            descriptor.active_selection_timestamp = reader.integer_value();
        } else if (key == "active_selection_rationale") {
            auto value = read_string(reader, token, key);
            if (!value.ok()) return value.error();
            descriptor.active_selection_rationale = std::move(value.value());
        } else if (key == "modified" && token == Token::Bool) {
            descriptor.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && token == Token::Bool) {
            descriptor.restore_on_launch = reader.bool_value();
        } else if (key == "lifecycle_bound" && token == Token::Bool) {
            descriptor.lifecycle_bound = reader.bool_value();
        } else if (key == "diagnostics_available" && token == Token::Bool) {
            descriptor.diagnostics_available = reader.bool_value();
        } else if (key == "diagnostics_healthy" && token == Token::Bool) {
            descriptor.diagnostics_healthy = reader.bool_value();
        } else if (key == "recovery_points_available" && token == Token::Bool) {
            descriptor.recovery_points_available = reader.bool_value();
        } else if (key == "batch_ready" && token == Token::Bool) {
            descriptor.batch_ready = reader.bool_value();
        } else if (key == "project_ids") {
            auto ids = read_id_array(reader, token, key);
            if (!ids.ok()) return ids.error();
            descriptor.project_ids = std::move(ids.value());
        } else if (key == "timeline_ids") {
            auto ids = read_id_array(reader, token, key);
            if (!ids.ok()) return ids.error();
            descriptor.timeline_ids = std::move(ids.value());
        } else if (key == "history_ids") {
            auto ids = read_id_array(reader, token, key);
            if (!ids.ok()) return ids.error();
            descriptor.history_ids = std::move(ids.value());
        } else if (key == "delivery_ids") {
            auto ids = read_id_array(reader, token, key);
            if (!ids.ok()) return ids.error();
            descriptor.delivery_ids = std::move(ids.value());
        } else if (key == "warnings") {
            auto values = read_string_array(reader, token, key);
            if (!values.ok()) return values.error();
            descriptor.warnings = std::move(values.value());
        } else if (key == "blockers") {
            auto values = read_string_array(reader, token, key);
            if (!values.ok()) return values.error();
            descriptor.blockers = std::move(values.value());
        } else if (!skip_if_nested(reader, token)) {
            continue;
        }
    }
    if (!descriptor.latest_task.has_value()) {
        if (descriptor.latest_recovery_task.has_value()) {
            descriptor.latest_task = descriptor.latest_recovery_task;
        }
        if (descriptor.latest_diagnostics_task.has_value()) {
            maybe_update_latest_task(
                *descriptor.latest_diagnostics_task,
                descriptor.active_profile_id,
                descriptor.latest_task);
        }
        if (descriptor.latest_batch_task.has_value()) {
            maybe_update_latest_task(
                *descriptor.latest_batch_task,
                descriptor.active_profile_id,
                descriptor.latest_task);
        }
    }
    if (descriptor.latest_task.has_value()) {
        if (!descriptor.latest_task_id.has_value()) {
            descriptor.latest_task_id = descriptor.latest_task->id;
        }
        if (descriptor.latest_task_name.empty()) {
            descriptor.latest_task_name = descriptor.latest_task->name;
        }
        if (descriptor.latest_task_state.empty()) {
            descriptor.latest_task_state =
                device_backend_task_state_name(descriptor.latest_task->state);
        }
    }
    descriptor.background_tasks_idle =
        descriptor.pending_task_count == 0 && descriptor.running_task_count == 0;
    return descriptor;
}

bool options_have_persistable_targets(const DeviceBackendWorkspaceBindingOptions& options) {
    return (options.write_primary_copy && is_persistable_workspace_path(options.primary_path))
        || (options.write_recovery_copy && is_persistable_workspace_path(options.recovery_path));
}

} // namespace

Result<void> DeviceBackendWorkspaceBridge::save_document(
    const DeviceBackendDocument& document,
    std::string_view path_value) {
    register_device_backend_types();

    if (!is_persistable_workspace_path(path_value)) {
        return Status::invalid_argument(
            "Device backend workspace path must reference a writable file path",
            kDeviceBackendWorkspaceDomain);
    }

    const std::string normalized_path = path::normalize(path_value);
    HOLA_TRY(ensure_parent_directory(normalized_path));
    return document.save(normalized_path);
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendWorkspaceBridge::load_document(
    std::string_view path_value,
    Config* project_config) {
    register_device_backend_types();

    if (!is_persistable_workspace_path(path_value)) {
        return Status::invalid_argument(
            "Device backend workspace path must reference a readable file path",
            kDeviceBackendWorkspaceDomain);
    }

    return DeviceBackendDocument::load(path::normalize(path_value), project_config);
}

Result<DeviceBackendWorkspaceDescriptor> DeviceBackendWorkspaceBridge::describe_document(
    DeviceBackendDocument& document,
    DeviceBackendWorkspaceBindingOptions options) {
    register_device_backend_types();

    const auto snapshot = document.snapshot();

    DeviceBackendWorkspaceDescriptor descriptor;
    descriptor.document_id = document.id();
    descriptor.workspace_id = document.workspace_id();
    descriptor.schema_version = document.schema_version();
    descriptor.binding_key = options.binding_key.empty()
        ? default_binding_key(document)
        : std::move(options.binding_key);
    descriptor.display_name = options.display_name.empty()
        ? document.name()
        : std::move(options.display_name);
    descriptor.primary_path = normalize_optional_workspace_path(
        options.primary_path.empty()
            ? default_primary_path(document)
            : std::move(options.primary_path));
    descriptor.recovery_path = normalize_optional_workspace_path(
        options.recovery_path.empty()
            ? default_recovery_path(document, snapshot)
            : std::move(options.recovery_path));
    descriptor.module = options.module.empty() ? "render" : std::move(options.module);
    descriptor.surface = options.surface.empty()
        ? "render.device_backend"
        : std::move(options.surface);
    descriptor.kind = options.kind.empty()
        ? "device-backend"
        : std::move(options.kind);
    descriptor.actor = normalize_actor(std::move(options.actor));
    descriptor.profile_count = static_cast<i64>(snapshot.workspace.profiles.size());
    descriptor.draft_count = static_cast<i64>(snapshot.workspace.drafts.size());
    descriptor.bridge_count = static_cast<i64>(snapshot.bridge_records.size());
    descriptor.version_count = static_cast<i64>(snapshot.version_records.size());
    descriptor.audit_count = static_cast<i64>(snapshot.audit_log.size());
    descriptor.recovery_point_count = static_cast<i64>(snapshot.recovery_points.size());
    descriptor.batch_count = static_cast<i64>(snapshot.workspace.batches.size());
    descriptor.pending_task_count = static_cast<i64>(snapshot.pending_tasks.size());
    descriptor.running_task_count = static_cast<i64>(snapshot.running_tasks.size());
    descriptor.completed_task_count = static_cast<i64>(snapshot.completed_tasks.size());
    descriptor.failed_task_count = static_cast<i64>(snapshot.failed_tasks.size());
    descriptor.cancelled_task_count = static_cast<i64>(snapshot.cancelled_tasks.size());
    descriptor.background_tasks_idle =
        descriptor.pending_task_count == 0 && descriptor.running_task_count == 0;
    descriptor.modified =
        descriptor.draft_count > 0
        || descriptor.pending_task_count > 0
        || descriptor.running_task_count > 0
        || descriptor.failed_task_count > 0;
    descriptor.restore_on_launch = options.restore_on_launch;

    if (snapshot.workspace.active_selection.has_value()) {
        descriptor.has_active_selection = true;
        descriptor.active_profile_id = snapshot.workspace.active_selection->profile_id;
        descriptor.active_selection_id = snapshot.workspace.active_selection->selection_id;
        descriptor.active_backend = gpu_backend_name(snapshot.workspace.active_selection->backend);
        descriptor.active_device_name = snapshot.workspace.active_selection->device_name;
        descriptor.active_selection_degraded = snapshot.workspace.active_selection->degraded;
        descriptor.active_selection_validated = snapshot.workspace.active_selection->validated;
        descriptor.active_selection_revision = snapshot.workspace.active_selection->revision;
        descriptor.active_selection_timestamp = snapshot.workspace.active_selection->timestamp;
        descriptor.active_selection_rationale = snapshot.workspace.active_selection->rationale;
        descriptor.active_updated_at_ms = std::max(
            descriptor.active_updated_at_ms,
            descriptor.active_selection_timestamp);
    }

    std::unordered_map<StableId, node::ObjectLifecycleRoute, StableIdHash> routes_by_profile;
    for (const auto& binding : snapshot.lifecycle_bindings) {
        routes_by_profile[binding.profile_id] = binding.route;
    }

    std::unordered_map<StableId, i64, StableIdHash> bridge_count_by_profile;
    for (const auto& bridge : snapshot.bridge_records) {
        ++bridge_count_by_profile[bridge.profile_id];
    }

    std::unordered_map<StableId, i64, StableIdHash> recovery_count_by_profile;
    for (const auto& recovery_point : snapshot.recovery_points) {
        ++recovery_count_by_profile[recovery_point.profile_id];
    }

    std::unordered_map<StableId, DeviceBackendDiagnostics, StableIdHash> diagnostics_by_profile;
    for (const auto& diagnostics : snapshot.workspace.diagnostics) {
        diagnostics_by_profile[diagnostics.profile_id] = diagnostics;
        descriptor.active_updated_at_ms = std::max(descriptor.active_updated_at_ms, diagnostics.timestamp);
    }

    const auto latest_batch = resolve_latest_batch_context(snapshot, descriptor.active_profile_id);
    if (latest_batch.batch_record.has_value()) {
        descriptor.latest_batch_id = latest_batch.batch_record->batch_id;
        descriptor.latest_batch_name = latest_batch.batch_record->name;
        descriptor.latest_batch_state =
            device_backend_batch_state_name(latest_batch.batch_record->state);
        descriptor.latest_batch_task_id = latest_batch.batch_task_id;
        descriptor.latest_batch_task = latest_batch.batch_task;
        descriptor.active_updated_at_ms = std::max(
            descriptor.active_updated_at_ms,
            batch_sort_timestamp(*latest_batch.batch_record));
    }

    if (auto latest_diagnostics_task = resolve_latest_task(
            snapshot,
            descriptor.active_profile_id,
            DeviceBackendTaskKind::Diagnostics);
        latest_diagnostics_task.has_value()) {
        descriptor.latest_diagnostics_task_id = latest_diagnostics_task->id;
        descriptor.latest_diagnostics_task_name = latest_diagnostics_task->name;
        descriptor.latest_diagnostics_task_state =
            device_backend_task_state_name(latest_diagnostics_task->state);
        descriptor.latest_diagnostics_task = latest_diagnostics_task;
    }

    if (auto latest_recovery_task = resolve_latest_task(
            snapshot,
            descriptor.active_profile_id,
            DeviceBackendTaskKind::Recovery);
        latest_recovery_task.has_value()) {
        descriptor.latest_recovery_task_id = latest_recovery_task->id;
        descriptor.latest_recovery_task_name = latest_recovery_task->name;
        descriptor.latest_recovery_task_state =
            device_backend_task_state_name(latest_recovery_task->state);
        descriptor.latest_recovery_task = latest_recovery_task;
    }

    if (auto latest_task = resolve_latest_task(snapshot, descriptor.active_profile_id);
        latest_task.has_value()) {
        descriptor.latest_task_id = latest_task->id;
        descriptor.latest_task_name = latest_task->name;
        descriptor.latest_task_state = device_backend_task_state_name(latest_task->state);
        descriptor.latest_task = latest_task;
    }

    std::unordered_set<StableId, StableIdHash> audited_profiles;
    for (const auto& audit : snapshot.audit_log) {
        if (!audit.profile_id.is_nil()) {
            audited_profiles.insert(audit.profile_id);
        }
        descriptor.active_updated_at_ms = std::max(descriptor.active_updated_at_ms, audit.timestamp_ms);
    }

    std::unordered_set<StableId, StableIdHash> active_version_profiles;
    for (const auto& version : snapshot.version_records) {
        descriptor.active_updated_at_ms = std::max(descriptor.active_updated_at_ms, version.updated_at_ms);
        if (version.state == DeviceBackendVersionState::Active) {
            active_version_profiles.insert(version.profile_id);
        }
    }

    auto update_from_task = [&](const DeviceBackendBackgroundTask& task) {
        descriptor.active_updated_at_ms = std::max(descriptor.active_updated_at_ms, task.created_at_ms);
        descriptor.active_updated_at_ms = std::max(descriptor.active_updated_at_ms, task.started_at_ms);
        descriptor.active_updated_at_ms = std::max(descriptor.active_updated_at_ms, task.finished_at_ms);
    };
    for (const auto& task : snapshot.pending_tasks) update_from_task(task);
    for (const auto& task : snapshot.running_tasks) update_from_task(task);
    for (const auto& task : snapshot.completed_tasks) update_from_task(task);
    for (const auto& task : snapshot.failed_tasks) update_from_task(task);
    for (const auto& task : snapshot.cancelled_tasks) update_from_task(task);

    std::unordered_set<StableId, StableIdHash> project_ids;
    std::unordered_set<StableId, StableIdHash> timeline_ids;
    std::unordered_set<StableId, StableIdHash> history_ids;
    std::unordered_set<StableId, StableIdHash> delivery_ids;

    bool any_profiles = false;
    bool all_lifecycle_bound = true;
    bool all_diagnostics_available = true;
    bool all_diagnostics_healthy = true;
    bool all_batch_ready = true;
    bool any_recovery_points = false;

    for (const auto& profile : snapshot.workspace.profiles) {
        any_profiles = true;
        collect_intent_ids(profile.intent, project_ids, timeline_ids, history_ids, delivery_ids);

        bool lifecycle_bound = false;
        auto route_it = routes_by_profile.find(profile.profile_id);
        if (route_it != routes_by_profile.end()) {
            collect_route_ids(route_it->second, project_ids, timeline_ids, history_ids, delivery_ids);
            lifecycle_bound = route_it->second.is_bound() && route_it->second.validate().ok();
        }

        const bool has_bridge = bridge_count_by_profile[profile.profile_id] > 0;
        const auto diagnostics_it = diagnostics_by_profile.find(profile.profile_id);
        const bool diagnostics_available = diagnostics_it != diagnostics_by_profile.end();
        const bool diagnostics_healthy =
            diagnostics_available && diagnostics_is_healthy(diagnostics_it->second);
        const bool batch_like_mode =
            profile.intent.mode == DeviceBackendMode::BatchCompute
            || profile.intent.mode == DeviceBackendMode::Delivery;
        const bool batch_ready = !batch_like_mode || profile.intent.background_safe;
        const bool has_recovery_points = recovery_count_by_profile[profile.profile_id] > 0;
        const bool has_audit_log = audited_profiles.find(profile.profile_id) != audited_profiles.end();
        const bool has_active_version =
            active_version_profiles.find(profile.profile_id) != active_version_profiles.end();
        const bool has_active_selection =
            descriptor.has_active_selection && descriptor.active_profile_id == profile.profile_id;

        all_lifecycle_bound &= lifecycle_bound;
        all_diagnostics_available &= diagnostics_available;
        all_diagnostics_healthy &= diagnostics_healthy;
        all_batch_ready &= batch_ready;
        any_recovery_points |= has_recovery_points;

        if (snapshot.governance_rules.require_lifecycle_route && !lifecycle_bound) {
            descriptor.blockers.push_back(
                "Profile '" + profile.name + "' is missing a bound lifecycle route.");
        }
        if (snapshot.governance_rules.require_bridge_attachment && !has_bridge) {
            descriptor.blockers.push_back(
                "Profile '" + profile.name + "' has no attached cross-direction bridge.");
        }
        if (snapshot.governance_rules.require_recent_diagnostics && !diagnostics_available) {
            descriptor.blockers.push_back(
                "Profile '" + profile.name + "' has no captured diagnostics.");
        } else if (diagnostics_available && !diagnostics_healthy) {
            descriptor.blockers.push_back(
                "Profile '" + profile.name + "' diagnostics are "
                + std::string(device_backend_health_name(diagnostics_it->second.health))
                + ".");
        } else if (diagnostics_available
                   && diagnostics_it->second.health == DeviceBackendHealth::Degraded) {
            descriptor.warnings.push_back(
                "Profile '" + profile.name + "' diagnostics are degraded.");
        }
        if (snapshot.governance_rules.require_valid_active_selection && has_active_version) {
            if (!has_active_selection) {
                descriptor.blockers.push_back(
                    "Profile '" + profile.name + "' has an active version without an active device selection.");
            } else if (!descriptor.active_selection_validated) {
                descriptor.blockers.push_back(
                    "Profile '" + profile.name + "' active device selection is not validated.");
            }
        }
        if (snapshot.governance_rules.require_recovery_points_for_activation
            && !has_recovery_points) {
            descriptor.warnings.push_back(
                "Profile '" + profile.name + "' has no recorded recovery point.");
        }
        if (snapshot.governance_rules.require_audit_log && !has_audit_log) {
            descriptor.warnings.push_back(
                "Profile '" + profile.name + "' has no audit trail.");
        }
        if (snapshot.governance_rules.require_background_safe_batches && !batch_ready) {
            descriptor.blockers.push_back(
                "Profile '" + profile.name + "' requires background-safe execution for batch/delivery mode.");
        }
    }

    descriptor.project_ids = sorted_ids(project_ids);
    descriptor.timeline_ids = sorted_ids(timeline_ids);
    descriptor.history_ids = sorted_ids(history_ids);
    descriptor.delivery_ids = sorted_ids(delivery_ids);
    descriptor.lifecycle_bound = any_profiles && all_lifecycle_bound;
    descriptor.diagnostics_available = any_profiles && all_diagnostics_available;
    descriptor.diagnostics_healthy = any_profiles && all_diagnostics_healthy;
    descriptor.recovery_points_available = any_recovery_points;
    descriptor.batch_ready = any_profiles && all_batch_ready;

    if (!any_profiles) {
        descriptor.governance_health = DeviceBackendGovernanceHealth::Unknown;
    } else if (!descriptor.blockers.empty()) {
        descriptor.governance_health = DeviceBackendGovernanceHealth::Blocked;
    } else if (!descriptor.warnings.empty()) {
        descriptor.governance_health = DeviceBackendGovernanceHealth::AttentionNeeded;
    } else {
        descriptor.governance_health = DeviceBackendGovernanceHealth::Nominal;
    }

    if (descriptor.active_updated_at_ms == 0) {
        descriptor.active_updated_at_ms = workspace_now_ms();
    }
    return descriptor;
}

Result<std::string> DeviceBackendWorkspaceBridge::serialize_descriptor_json(
    const DeviceBackendWorkspaceDescriptor& descriptor) {
    JsonWriter writer;
    write_descriptor(writer, descriptor);
    return writer.to_string();
}

Result<DeviceBackendWorkspaceDescriptor> DeviceBackendWorkspaceBridge::deserialize_descriptor_json(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            "Device backend workspace descriptor expected object",
            kDeviceBackendWorkspaceDomain);
    }
    return read_descriptor(reader);
}

Result<core::SessionWorkspaceEntry> DeviceBackendWorkspaceBridge::make_workspace_entry(
    DeviceBackendDocument& document,
    DeviceBackendWorkspaceBindingOptions options) {
    auto descriptor = describe_document(document, std::move(options));
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    auto metadata_json = serialize_descriptor_json(descriptor.value());
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    core::SessionWorkspaceEntry entry;
    entry.entry_id = descriptor.value().document_id.raw();
    entry.binding_key = descriptor.value().binding_key;
    entry.module = descriptor.value().module;
    entry.surface = descriptor.value().surface;
    entry.kind = descriptor.value().kind;
    entry.display_name = descriptor.value().display_name;
    entry.primary_path = descriptor.value().primary_path;
    entry.recovery_path = descriptor.value().recovery_path;
    entry.modified = descriptor.value().modified;
    entry.restore_on_launch = descriptor.value().restore_on_launch;
    entry.last_touched_at = descriptor.value().active_updated_at_ms != 0
        ? descriptor.value().active_updated_at_ms
        : workspace_now_ms();
    entry.metadata_json = std::move(metadata_json.value());
    return entry;
}

Result<void> DeviceBackendWorkspaceBridge::persist_workspace(
    const DeviceBackendDocument& document,
    DeviceBackendWorkspaceBindingOptions options) {
    const std::string primary_path = normalize_optional_workspace_path(options.primary_path);
    const std::string recovery_path = normalize_optional_workspace_path(options.recovery_path);
    const bool write_primary =
        options.write_primary_copy && is_persistable_workspace_path(primary_path);
    const bool write_recovery =
        options.write_recovery_copy && is_persistable_workspace_path(recovery_path);
    if (!write_primary && !write_recovery) {
        return Status::invalid_argument(
            "Device backend workspace persistence requires a readable primary or recovery file path",
            kDeviceBackendWorkspaceDomain);
    }

    if (write_primary) {
        HOLA_TRY(save_document(document, primary_path));
    }
    if (write_recovery && (!write_primary || recovery_path != primary_path)) {
        HOLA_TRY(save_document(document, recovery_path));
    }
    return {};
}

Result<void> DeviceBackendWorkspaceBridge::sync_workspace(
    core::LifecycleKernel& lifecycle,
    DeviceBackendDocument& document,
    DeviceBackendWorkspaceBindingOptions options) {
    if (options_have_persistable_targets(options)) {
        HOLA_TRY(persist_workspace(document, options));
    }

    auto entry = make_workspace_entry(document, std::move(options));
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendWorkspaceBridge::restore_document(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery,
    Config* project_config) {
    std::string primary_path = normalize_optional_workspace_path(entry.primary_path);
    std::string recovery_path = normalize_optional_workspace_path(entry.recovery_path);
    if (!entry.metadata_json.empty()) {
        auto descriptor = deserialize_descriptor_json(entry.metadata_json);
        if (descriptor.ok()) {
            // The descriptor is the canonical workspace contract; entry paths may have been
            // normalized or drifted by lifecycle persistence.
            if (!descriptor.value().primary_path.empty()) {
                primary_path = descriptor.value().primary_path;
            }
            if (!descriptor.value().recovery_path.empty()) {
                recovery_path = descriptor.value().recovery_path;
            }
        }
    }

    auto try_load = [&](const std::string& candidate_path)
        -> Result<std::shared_ptr<DeviceBackendDocument>> {
        if (!is_persistable_workspace_path(candidate_path) || !path::is_file(candidate_path)) {
            return Status::not_found(
                "Device backend workspace file not found: " + candidate_path,
                kDeviceBackendWorkspaceDomain);
        }
        return load_document(candidate_path, project_config);
    };

    Status last_error = Status::not_found(
        "Device backend workspace entry does not reference a readable document",
        kDeviceBackendWorkspaceDomain);

    auto attempt = [&](const std::string& candidate_path)
        -> std::optional<std::shared_ptr<DeviceBackendDocument>> {
        auto loaded = try_load(candidate_path);
        if (loaded.ok()) {
            return loaded.value();
        }
        last_error = loaded.error();
        return std::nullopt;
    };

    if (prefer_recovery) {
        if (auto restored = attempt(recovery_path); restored.has_value()) {
            return std::move(restored.value());
        }
        if (auto restored = attempt(primary_path); restored.has_value()) {
            return std::move(restored.value());
        }
    } else {
        if (auto restored = attempt(primary_path); restored.has_value()) {
            return std::move(restored.value());
        }
        if (auto restored = attempt(recovery_path); restored.has_value()) {
            return std::move(restored.value());
        }
    }

    return last_error;
}

} // namespace hola::render
