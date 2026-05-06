#include "hola/ml/runtime_workspace.h"

#include "hola/core/file_io.h"

#include <algorithm>
#include <chrono>
#include <set>
#include <utility>

namespace hola::ml {
namespace {

using Token = JsonReader::Token;

constexpr std::string_view kArchiveDomain = "ml.runtime_workspace_archive";
constexpr std::string_view kArchiveSchemaVersion = "1.0.0";

i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

template <typename Id>
std::string id_to_string(const Id& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

template <typename Id>
Result<Id> parse_typed_id_or_nil(std::string_view text) {
    if (text.empty()) {
        return Id{};
    }
    return Id::parse(text);
}

Result<StableId> parse_stable_id_or_nil(std::string_view text) {
    if (text.empty()) {
        return StableId{};
    }
    return StableId::parse(text, std::string(kArchiveDomain));
}

bool skip_unknown(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return true;
}

void write_lifecycle_route(JsonWriter& writer, const node::ObjectLifecycleRoute& route);
Result<node::ObjectLifecycleRoute> parse_lifecycle_route(JsonReader& reader);
void write_batch_object(JsonWriter& writer, const RuntimeBatchObject& object);
Result<RuntimeBatchObject> parse_batch_object(JsonReader& reader);

bool is_resumable_background_task_state(RuntimeBackgroundTaskState state) {
    switch (state) {
    case RuntimeBackgroundTaskState::Queued:
    case RuntimeBackgroundTaskState::Submitted:
    case RuntimeBackgroundTaskState::Running:
        return true;
    case RuntimeBackgroundTaskState::Completed:
    case RuntimeBackgroundTaskState::Failed:
    case RuntimeBackgroundTaskState::Cancelled:
        return false;
    }
    return false;
}

bool is_terminal_execution_state(RuntimeExecutionState state) {
    switch (state) {
    case RuntimeExecutionState::Completed:
    case RuntimeExecutionState::Failed:
    case RuntimeExecutionState::Cancelled:
        return true;
    case RuntimeExecutionState::Draft:
    case RuntimeExecutionState::Queued:
    case RuntimeExecutionState::Running:
        return false;
    }
    return false;
}

bool is_terminal_batch_state(RuntimeBatchState state) {
    switch (state) {
    case RuntimeBatchState::Completed:
    case RuntimeBatchState::Failed:
    case RuntimeBatchState::Cancelled:
        return true;
    case RuntimeBatchState::Queued:
    case RuntimeBatchState::Running:
        return false;
    }
    return false;
}

std::string missing_resume_payload_error(RuntimeBackgroundTaskKind kind) {
    switch (kind) {
    case RuntimeBackgroundTaskKind::WorkflowSubmission:
        return "Legacy archive compatibility: missing resume.prepared_execution payload for "
               "archived background workflow task; marking the task failed instead of attempting "
               "resume";
    case RuntimeBackgroundTaskKind::BatchSubmission:
        return "Legacy archive compatibility: missing resume.prepared_batch payload for archived "
               "background batch task; marking the task and batch failed instead of attempting "
               "resume";
    }
    return "Legacy archive compatibility: archived background task is missing a resume payload; "
           "marking the task failed instead of attempting resume";
}

std::string runtime_model_label(const RuntimeModelObject& model) {
    if (!model.artifact.runtime_name.empty()) {
        return model.artifact.runtime_name;
    }
    if (!model.display_name.empty()) {
        return model.display_name;
    }
    if (!model.artifact.info.name.empty()) {
        return model.artifact.info.name;
    }
    return model.id.to_string();
}

std::string join_labels(const std::vector<std::string>& labels) {
    std::string joined;
    for (size_t index = 0; index < labels.size(); ++index) {
        if (index > 0) {
            joined += ", ";
        }
        joined += "'" + labels[index] + "'";
    }
    return joined;
}

std::string background_resume_model_error(const RuntimeModelObject& model) {
    return "Archived background resume was blocked because model '" +
           runtime_model_label(model) +
           "' has no live model instance; reload the model artifact before resuming queued work";
}

std::string background_resume_batch_model_error(const std::vector<std::string>& labels) {
    if (labels.size() == 1) {
        return "Archived background batch resume was blocked because model " +
               join_labels(labels) +
               " has no live model instance; reload the model artifact before resuming queued work";
    }
    return "Archived background batch resume was blocked because models " +
           join_labels(labels) +
           " have no live model instances; reload the model artifacts before resuming queued work";
}

template <typename Map>
std::vector<typename Map::mapped_type> snapshot_map_values(const Map& values) {
    std::vector<typename Map::mapped_type> result;
    result.reserve(values.size());
    for (const auto& [_, value] : values) {
        result.push_back(value);
    }
    return result;
}

template <typename T>
void sort_by_id(std::vector<T>& values) {
    std::sort(values.begin(), values.end(), [](const T& a, const T& b) {
        return a.id.to_string() < b.id.to_string();
    });
}

std::vector<std::string> sorted_string_keys(
    const std::unordered_map<std::string, std::string>& values) {
    std::vector<std::string> keys;
    keys.reserve(values.size());
    for (const auto& [key, _] : values) {
        keys.push_back(key);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

template <typename Value>
std::vector<std::string> sorted_value_keys(
    const std::unordered_map<std::string, Value>& values) {
    std::vector<std::string> keys;
    keys.reserve(values.size());
    for (const auto& [key, _] : values) {
        keys.push_back(key);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

void write_string_map(JsonWriter& writer,
                      const std::unordered_map<std::string, std::string>& values) {
    writer.begin_object();
    for (const auto& key : sorted_string_keys(values)) {
        writer.write(key, values.at(key));
    }
    writer.end_object();
}

Result<std::unordered_map<std::string, std::string>> parse_string_map(JsonReader& reader) {
    std::unordered_map<std::string, std::string> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected object key", std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (token == Token::String) {
            result.insert_or_assign(std::move(key), std::string(reader.string_value()));
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip object field", std::string(kArchiveDomain));
        }
    }
    return result;
}

void write_string_array(JsonWriter& writer, const std::vector<std::string>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

Result<std::vector<std::string>> parse_string_array(JsonReader& reader) {
    std::vector<std::string> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("Expected string array item", std::string(kArchiveDomain));
        }
        result.emplace_back(reader.string_value());
    }
    return result;
}

void write_i32_array(JsonWriter& writer, const std::vector<i32>& values) {
    writer.begin_array();
    for (i32 value : values) {
        writer.value_i64(value);
    }
    writer.end_array();
}

Result<std::vector<i32>> parse_i32_array(JsonReader& reader) {
    std::vector<i32> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::Number) {
            return Status::parse_error("Expected numeric array item", std::string(kArchiveDomain));
        }
        result.push_back(static_cast<i32>(reader.integer_value()));
    }
    return result;
}

template <typename Id>
void write_id_array(JsonWriter& writer, const std::vector<Id>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(id_to_string(value));
    }
    writer.end_array();
}

template <typename Id>
Result<std::vector<Id>> parse_id_array(JsonReader& reader) {
    std::vector<Id> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("Expected id array item", std::string(kArchiveDomain));
        }
        auto parsed = parse_typed_id_or_nil<Id>(reader.string_value());
        if (!parsed.ok()) {
            return parsed.error();
        }
        result.push_back(parsed.value());
    }
    return result;
}

Result<SemanticVersion> parse_semantic_version(std::string_view text) {
    auto parsed = SemanticVersion::parse(text, kArchiveDomain);
    if (!parsed.ok()) {
        return parsed.error();
    }
    return parsed.value();
}

void write_model_info(JsonWriter& writer, const ModelInfo& info) {
    writer.begin_object();
    writer.write("name", info.name);
    writer.write("version", info.version);
    writer.write("format", info.format);
    writer.key("input_names");
    write_string_array(writer, info.input_names);
    writer.key("output_names");
    write_string_array(writer, info.output_names);
    writer.key("input_shapes");
    writer.begin_object();
    for (const auto& key : sorted_value_keys(info.input_shapes)) {
        writer.key(key);
        write_i32_array(writer, info.input_shapes.at(key));
    }
    writer.end_object();
    writer.key("output_shapes");
    writer.begin_object();
    for (const auto& key : sorted_value_keys(info.output_shapes)) {
        writer.key(key);
        write_i32_array(writer, info.output_shapes.at(key));
    }
    writer.end_object();
    writer.write("parameter_count", info.parameter_count);
    writer.write("model_size_bytes", info.model_size_bytes);
    writer.end_object();
}

Result<ModelInfo> parse_model_info(JsonReader& reader) {
    ModelInfo info;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected ModelInfo key", std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "name" && token == Token::String) {
            info.name = std::string(reader.string_value());
        } else if (key == "version" && token == Token::String) {
            info.version = std::string(reader.string_value());
        } else if (key == "format" && token == Token::String) {
            info.format = std::string(reader.string_value());
        } else if (key == "input_names" && token == Token::ArrayBegin) {
            auto parsed = parse_string_array(reader);
            if (!parsed.ok()) return parsed.error();
            info.input_names = std::move(parsed.value());
        } else if (key == "output_names" && token == Token::ArrayBegin) {
            auto parsed = parse_string_array(reader);
            if (!parsed.ok()) return parsed.error();
            info.output_names = std::move(parsed.value());
        } else if (key == "input_shapes" && token == Token::ObjectBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ObjectEnd) break;
                if (token != Token::Key) {
                    return Status::parse_error("Expected input shape key", std::string(kArchiveDomain));
                }
                std::string shape_key(reader.string_value());
                if (reader.next() != Token::ArrayBegin) {
                    return Status::parse_error("Expected input shape array", std::string(kArchiveDomain));
                }
                auto parsed = parse_i32_array(reader);
                if (!parsed.ok()) return parsed.error();
                info.input_shapes.insert_or_assign(std::move(shape_key), std::move(parsed.value()));
            }
        } else if (key == "output_shapes" && token == Token::ObjectBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ObjectEnd) break;
                if (token != Token::Key) {
                    return Status::parse_error("Expected output shape key", std::string(kArchiveDomain));
                }
                std::string shape_key(reader.string_value());
                if (reader.next() != Token::ArrayBegin) {
                    return Status::parse_error("Expected output shape array", std::string(kArchiveDomain));
                }
                auto parsed = parse_i32_array(reader);
                if (!parsed.ok()) return parsed.error();
                info.output_shapes.insert_or_assign(std::move(shape_key), std::move(parsed.value()));
            }
        } else if (key == "parameter_count" && token == Token::Number) {
            info.parameter_count = reader.integer_value();
        } else if (key == "model_size_bytes" && token == Token::Number) {
            info.model_size_bytes = reader.integer_value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip ModelInfo field", std::string(kArchiveDomain));
        }
    }
    return info;
}

void write_tensor_descriptor(JsonWriter& writer, const TensorArtifactDescriptor& descriptor) {
    writer.begin_object();
    writer.write("name", descriptor.name);
    writer.key("shape");
    write_i32_array(writer, descriptor.shape);
    writer.write("dtype", static_cast<i64>(descriptor.dtype));
    writer.write("element_count", descriptor.element_count);
    writer.write("byte_size", descriptor.byte_size);
    writer.write("layout", descriptor.layout);
    writer.write("checksum", descriptor.checksum);
    writer.end_object();
}

Result<TensorArtifactDescriptor> parse_tensor_descriptor(JsonReader& reader) {
    TensorArtifactDescriptor descriptor;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected TensorArtifactDescriptor key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "name" && token == Token::String) {
            descriptor.name = std::string(reader.string_value());
        } else if (key == "shape" && token == Token::ArrayBegin) {
            auto parsed = parse_i32_array(reader);
            if (!parsed.ok()) return parsed.error();
            descriptor.shape = std::move(parsed.value());
        } else if (key == "dtype" && token == Token::Number) {
            descriptor.dtype = static_cast<DataType>(reader.integer_value());
        } else if (key == "element_count" && token == Token::Number) {
            descriptor.element_count = reader.integer_value();
        } else if (key == "byte_size" && token == Token::Number) {
            descriptor.byte_size = reader.integer_value();
        } else if (key == "layout" && token == Token::String) {
            descriptor.layout = std::string(reader.string_value());
        } else if (key == "checksum" && token == Token::String) {
            descriptor.checksum = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip tensor descriptor field",
                                       std::string(kArchiveDomain));
        }
    }
    return descriptor;
}

void write_model_artifact(JsonWriter& writer, const ModelArtifact& artifact) {
    writer.begin_object();
    writer.write("id", id_to_string(artifact.id));
    writer.write("contract_version", artifact.contract_version.to_string());
    writer.write("runtime_name", artifact.runtime_name);
    writer.key("info");
    write_model_info(writer, artifact.info);
    writer.write("checksum", artifact.checksum);
    writer.write("registered_at_us", artifact.registered_at_us);
    writer.key("metadata");
    write_string_map(writer, artifact.metadata);
    writer.end_object();
}

Result<ModelArtifact> parse_model_artifact(JsonReader& reader) {
    ModelArtifact artifact;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected ModelArtifact key", std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<ModelArtifactId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            artifact.id = parsed.value();
        } else if (key == "contract_version" && token == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            artifact.contract_version = parsed.value();
        } else if (key == "runtime_name" && token == Token::String) {
            artifact.runtime_name = std::string(reader.string_value());
        } else if (key == "info" && token == Token::ObjectBegin) {
            auto parsed = parse_model_info(reader);
            if (!parsed.ok()) return parsed.error();
            artifact.info = std::move(parsed.value());
        } else if (key == "checksum" && token == Token::String) {
            artifact.checksum = std::string(reader.string_value());
        } else if (key == "registered_at_us" && token == Token::Number) {
            artifact.registered_at_us = reader.integer_value();
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            artifact.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip model artifact field",
                                       std::string(kArchiveDomain));
        }
    }
    return artifact;
}

void write_tensor_artifact_ref(JsonWriter& writer, const TensorArtifact& artifact) {
    writer.begin_object();
    writer.write("id", id_to_string(artifact.id));
    writer.write("schema_version", artifact.schema_version.to_string());
    writer.write("parent_id", id_to_string(artifact.parent_id));
    writer.write("role", static_cast<i64>(artifact.role));
    writer.key("descriptor");
    write_tensor_descriptor(writer, artifact.descriptor);
    writer.write("created_at_us", artifact.created_at_us);
    writer.key("metadata");
    write_string_map(writer, artifact.metadata);
    writer.end_object();
}

Result<TensorArtifact> parse_tensor_artifact_ref(JsonReader& reader) {
    TensorArtifact artifact;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected TensorArtifact key", std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<TensorArtifactId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            artifact.id = parsed.value();
        } else if (key == "schema_version" && token == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            artifact.schema_version = parsed.value();
        } else if (key == "parent_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<TensorArtifactId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            artifact.parent_id = parsed.value();
        } else if (key == "role" && token == Token::Number) {
            artifact.role = static_cast<TensorArtifactRole>(reader.integer_value());
        } else if (key == "descriptor" && token == Token::ObjectBegin) {
            auto parsed = parse_tensor_descriptor(reader);
            if (!parsed.ok()) return parsed.error();
            artifact.descriptor = std::move(parsed.value());
        } else if (key == "created_at_us" && token == Token::Number) {
            artifact.created_at_us = reader.integer_value();
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            artifact.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip tensor artifact field",
                                       std::string(kArchiveDomain));
        }
    }
    return artifact;
}

void write_runtime_workspace_object_handle(JsonWriter& writer,
                                           const RuntimeWorkspaceObjectHandle& handle) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(handle.kind));
    writer.write("id", stable_id_to_string(handle.id));
    writer.end_object();
}

Result<RuntimeWorkspaceObjectHandle> parse_runtime_workspace_object_handle(JsonReader& reader) {
    RuntimeWorkspaceObjectHandle handle;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeWorkspaceObjectHandle key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "kind" && token == Token::Number) {
            handle.kind = static_cast<RuntimeWorkspaceObjectKind>(reader.integer_value());
        } else if (key == "id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            handle.id = parsed.value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip object handle field",
                                       std::string(kArchiveDomain));
        }
    }
    return handle;
}

void write_runtime_lifecycle_state(JsonWriter& writer, const RuntimeLifecycleState& lifecycle) {
    writer.begin_object();
    writer.write("approval_state", static_cast<i64>(lifecycle.approval_state));
    writer.write("delivery_state", static_cast<i64>(lifecycle.delivery_state));
    writer.write("created_at_us", lifecycle.created_at_us);
    writer.write("updated_at_us", lifecycle.updated_at_us);
    writer.end_object();
}

Result<RuntimeLifecycleState> parse_runtime_lifecycle_state(JsonReader& reader) {
    RuntimeLifecycleState lifecycle;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeLifecycleState key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "approval_state" && token == Token::Number) {
            lifecycle.approval_state = static_cast<RuntimeApprovalState>(reader.integer_value());
        } else if (key == "delivery_state" && token == Token::Number) {
            lifecycle.delivery_state = static_cast<RuntimeDeliveryState>(reader.integer_value());
        } else if (key == "created_at_us" && token == Token::Number) {
            lifecycle.created_at_us = reader.integer_value();
        } else if (key == "updated_at_us" && token == Token::Number) {
            lifecycle.updated_at_us = reader.integer_value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip lifecycle field",
                                       std::string(kArchiveDomain));
        }
    }
    return lifecycle;
}

void write_runtime_bridge_ref(JsonWriter& writer, const RuntimeBridgeRef& bridge) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(bridge.kind));
    writer.write("object_id", stable_id_to_string(bridge.object_id));
    writer.write("core_route", bridge.core_route);
    writer.write("type_name", bridge.type_name);
    writer.write("display_name", bridge.display_name);
    writer.write("external_key", bridge.external_key);
    writer.key("metadata");
    write_string_map(writer, bridge.metadata);
    writer.end_object();
}

Result<RuntimeBridgeRef> parse_runtime_bridge_ref(JsonReader& reader) {
    RuntimeBridgeRef bridge;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeBridgeRef key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "kind" && token == Token::Number) {
            bridge.kind = static_cast<RuntimeBridgeKind>(reader.integer_value());
        } else if (key == "object_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            bridge.object_id = parsed.value();
        } else if (key == "core_route" && token == Token::String) {
            bridge.core_route = std::string(reader.string_value());
        } else if (key == "type_name" && token == Token::String) {
            bridge.type_name = std::string(reader.string_value());
        } else if (key == "display_name" && token == Token::String) {
            bridge.display_name = std::string(reader.string_value());
        } else if (key == "external_key" && token == Token::String) {
            bridge.external_key = std::string(reader.string_value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            bridge.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip bridge field",
                                       std::string(kArchiveDomain));
        }
    }
    return bridge;
}

void write_runtime_bridge_array(JsonWriter& writer, const std::vector<RuntimeBridgeRef>& bridges) {
    writer.begin_array();
    for (const auto& bridge : bridges) {
        write_runtime_bridge_ref(writer, bridge);
    }
    writer.end_array();
}

Result<std::vector<RuntimeBridgeRef>> parse_runtime_bridge_array(JsonReader& reader) {
    std::vector<RuntimeBridgeRef> bridges;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) break;
        if (token != Token::ObjectBegin) {
            return Status::parse_error("Expected RuntimeBridgeRef object",
                                       std::string(kArchiveDomain));
        }
        auto parsed = parse_runtime_bridge_ref(reader);
        if (!parsed.ok()) return parsed.error();
        bridges.push_back(std::move(parsed.value()));
    }
    return bridges;
}

void write_runtime_tensor_contract(JsonWriter& writer, const RuntimeTensorContract& contract) {
    writer.begin_object();
    writer.write("name", contract.name);
    writer.key("shape");
    write_i32_array(writer, contract.shape);
    writer.write("dtype", static_cast<i64>(contract.dtype));
    writer.write("optional", contract.optional);
    writer.write("validate_dtype", contract.validate_dtype);
    writer.write("semantic_label", contract.semantic_label);
    writer.end_object();
}

Result<RuntimeTensorContract> parse_runtime_tensor_contract(JsonReader& reader) {
    RuntimeTensorContract contract;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeTensorContract key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "name" && token == Token::String) {
            contract.name = std::string(reader.string_value());
        } else if (key == "shape" && token == Token::ArrayBegin) {
            auto parsed = parse_i32_array(reader);
            if (!parsed.ok()) return parsed.error();
            contract.shape = std::move(parsed.value());
        } else if (key == "dtype" && token == Token::Number) {
            contract.dtype = static_cast<DataType>(reader.integer_value());
        } else if (key == "optional" && token == Token::Bool) {
            contract.optional = reader.bool_value();
        } else if (key == "validate_dtype" && token == Token::Bool) {
            contract.validate_dtype = reader.bool_value();
        } else if (key == "semantic_label" && token == Token::String) {
            contract.semantic_label = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip tensor contract field",
                                       std::string(kArchiveDomain));
        }
    }
    return contract;
}

void write_runtime_tensor_contract_array(JsonWriter& writer,
                                         const std::vector<RuntimeTensorContract>& contracts) {
    writer.begin_array();
    for (const auto& contract : contracts) {
        write_runtime_tensor_contract(writer, contract);
    }
    writer.end_array();
}

Result<std::vector<RuntimeTensorContract>> parse_runtime_tensor_contract_array(JsonReader& reader) {
    std::vector<RuntimeTensorContract> contracts;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) break;
        if (token != Token::ObjectBegin) {
            return Status::parse_error("Expected RuntimeTensorContract object",
                                       std::string(kArchiveDomain));
        }
        auto parsed = parse_runtime_tensor_contract(reader);
        if (!parsed.ok()) return parsed.error();
        contracts.push_back(std::move(parsed.value()));
    }
    return contracts;
}

void write_runtime_input_binding(JsonWriter& writer, const RuntimeInputBinding& binding) {
    writer.begin_object();
    writer.write("name", binding.name);
    writer.write("tensor_id", id_to_string(binding.tensor_id));
    writer.write("optional", binding.optional);
    writer.end_object();
}

Result<RuntimeInputBinding> parse_runtime_input_binding(JsonReader& reader) {
    RuntimeInputBinding binding;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeInputBinding key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "name" && token == Token::String) {
            binding.name = std::string(reader.string_value());
        } else if (key == "tensor_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeTensorId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            binding.tensor_id = parsed.value();
        } else if (key == "optional" && token == Token::Bool) {
            binding.optional = reader.bool_value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip input binding field",
                                       std::string(kArchiveDomain));
        }
    }
    return binding;
}

void write_runtime_input_binding_array(JsonWriter& writer,
                                       const std::vector<RuntimeInputBinding>& bindings) {
    writer.begin_array();
    for (const auto& binding : bindings) {
        write_runtime_input_binding(writer, binding);
    }
    writer.end_array();
}

Result<std::vector<RuntimeInputBinding>> parse_runtime_input_binding_array(JsonReader& reader) {
    std::vector<RuntimeInputBinding> bindings;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) break;
        if (token != Token::ObjectBegin) {
            return Status::parse_error("Expected RuntimeInputBinding object",
                                       std::string(kArchiveDomain));
        }
        auto parsed = parse_runtime_input_binding(reader);
        if (!parsed.ok()) return parsed.error();
        bindings.push_back(std::move(parsed.value()));
    }
    return bindings;
}

void write_runtime_tensor_binding(JsonWriter& writer, const RuntimeTensorBinding& binding) {
    writer.begin_object();
    writer.write("name", binding.name);
    writer.write("tensor_id", id_to_string(binding.tensor_id));
    writer.write("role", static_cast<i64>(binding.role));
    writer.key("descriptor");
    write_tensor_descriptor(writer, binding.descriptor);
    writer.write("optional", binding.optional);
    writer.end_object();
}

Result<RuntimeTensorBinding> parse_runtime_tensor_binding(JsonReader& reader) {
    RuntimeTensorBinding binding;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeTensorBinding key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "name" && token == Token::String) {
            binding.name = std::string(reader.string_value());
        } else if (key == "tensor_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeTensorId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            binding.tensor_id = parsed.value();
        } else if (key == "role" && token == Token::Number) {
            binding.role = static_cast<TensorArtifactRole>(reader.integer_value());
        } else if (key == "descriptor" && token == Token::ObjectBegin) {
            auto parsed = parse_tensor_descriptor(reader);
            if (!parsed.ok()) return parsed.error();
            binding.descriptor = std::move(parsed.value());
        } else if (key == "optional" && token == Token::Bool) {
            binding.optional = reader.bool_value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip tensor binding field",
                                       std::string(kArchiveDomain));
        }
    }
    return binding;
}

void write_runtime_tensor_binding_array(JsonWriter& writer,
                                        const std::vector<RuntimeTensorBinding>& bindings) {
    writer.begin_array();
    for (const auto& binding : bindings) {
        write_runtime_tensor_binding(writer, binding);
    }
    writer.end_array();
}

Result<std::vector<RuntimeTensorBinding>> parse_runtime_tensor_binding_array(JsonReader& reader) {
    std::vector<RuntimeTensorBinding> bindings;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) break;
        if (token != Token::ObjectBegin) {
            return Status::parse_error("Expected RuntimeTensorBinding object",
                                       std::string(kArchiveDomain));
        }
        auto parsed = parse_runtime_tensor_binding(reader);
        if (!parsed.ok()) return parsed.error();
        bindings.push_back(std::move(parsed.value()));
    }
    return bindings;
}

void write_pending_execution_context(JsonWriter& writer,
                                     const RuntimeWorkspace::PendingExecutionContext& context) {
    writer.begin_object();
    writer.write("workflow_id", id_to_string(context.workflow_id));
    writer.write("workflow_version_id", stable_id_to_string(context.workflow_version_id));
    writer.write("workflow_name", context.workflow_name);
    writer.write("label", context.label);
    writer.write("model_id", id_to_string(context.model_id));
    writer.write("model_version_id", stable_id_to_string(context.model_version_id));
    writer.key("route");
    write_lifecycle_route(writer, context.route);
    writer.key("workflow_lifecycle");
    write_runtime_lifecycle_state(writer, context.workflow_lifecycle);
    writer.key("bridges");
    write_runtime_bridge_array(writer, context.bridges);
    writer.key("inputs");
    write_runtime_input_binding_array(writer, context.inputs);
    writer.key("metadata");
    write_string_map(writer, context.metadata);
    writer.write("actor", context.actor);
    writer.write("summary", context.summary);
    writer.write("publish_outputs", context.publish_outputs);
    writer.write("batch_id", id_to_string(context.batch_id));
    writer.write("batch_item_index",
                 context.batch_item_index == static_cast<size_t>(-1)
                     ? static_cast<i64>(-1)
                     : static_cast<i64>(context.batch_item_index));
    writer.end_object();
}

Result<RuntimeWorkspace::PendingExecutionContext> parse_pending_execution_context(
    JsonReader& reader) {
    RuntimeWorkspace::PendingExecutionContext context;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected PendingExecutionContext key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "workflow_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkflowId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            context.workflow_id = parsed.value();
        } else if (key == "workflow_version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            context.workflow_version_id = parsed.value();
        } else if (key == "workflow_name" && token == Token::String) {
            context.workflow_name = std::string(reader.string_value());
        } else if (key == "label" && token == Token::String) {
            context.label = std::string(reader.string_value());
        } else if (key == "model_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeModelId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            context.model_id = parsed.value();
        } else if (key == "model_version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            context.model_version_id = parsed.value();
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            context.route = std::move(parsed.value());
        } else if (key == "workflow_lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            context.workflow_lifecycle = std::move(parsed.value());
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            context.bridges = std::move(parsed.value());
        } else if (key == "inputs" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_input_binding_array(reader);
            if (!parsed.ok()) return parsed.error();
            context.inputs = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            context.metadata = std::move(parsed.value());
        } else if (key == "actor" && token == Token::String) {
            context.actor = std::string(reader.string_value());
        } else if (key == "summary" && token == Token::String) {
            context.summary = std::string(reader.string_value());
        } else if (key == "publish_outputs" && token == Token::Bool) {
            context.publish_outputs = reader.bool_value();
        } else if (key == "batch_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeBatchRecordId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            context.batch_id = parsed.value();
        } else if (key == "batch_item_index" && token == Token::Number) {
            const i64 index = reader.integer_value();
            context.batch_item_index = index < 0
                ? static_cast<size_t>(-1)
                : static_cast<size_t>(index);
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip pending execution context field",
                                       std::string(kArchiveDomain));
        }
    }
    return context;
}

void write_prepared_execution(JsonWriter& writer,
                              const RuntimeWorkspace::PreparedExecution& prepared) {
    writer.begin_object();
    writer.key("plan");
    writer.begin_object();
    writer.write("id", id_to_string(prepared.plan.id));
    writer.write("model_id", id_to_string(prepared.plan.model_id));
    writer.write("contract_version", prepared.plan.contract_version.to_string());
    writer.write("model_name", prepared.plan.model_name);
    writer.write("workflow_name", prepared.plan.workflow_name);
    writer.write("state", static_cast<i64>(prepared.plan.state));
    writer.write("priority", static_cast<i64>(prepared.plan.priority));
    writer.write("created_at_us", prepared.plan.created_at_us);
    writer.key("inputs");
    write_runtime_tensor_binding_array(writer, prepared.plan.inputs);
    writer.key("expected_outputs");
    write_runtime_tensor_binding_array(writer, prepared.plan.expected_outputs);
    writer.key("bridge_refs");
    write_string_map(writer, prepared.plan.bridge_refs);
    writer.key("metadata");
    write_string_map(writer, prepared.plan.metadata);
    writer.end_object();
    writer.key("context");
    write_pending_execution_context(writer, prepared.context);
    writer.end_object();
}

Result<RuntimeWorkspace::PreparedExecution> parse_prepared_execution(JsonReader& reader) {
    RuntimeWorkspace::PreparedExecution prepared;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected PreparedExecution key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "plan" && token == Token::ObjectBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ObjectEnd) break;
                if (token != Token::Key) {
                    return Status::parse_error("Expected PreparedExecution plan key",
                                               std::string(kArchiveDomain));
                }
                std::string plan_key(reader.string_value());
                token = reader.next();
                if (plan_key == "id" && token == Token::String) {
                    auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
                    if (!parsed.ok()) return parsed.error();
                    prepared.plan.id = parsed.value();
                } else if (plan_key == "model_id" && token == Token::String) {
                    auto parsed = parse_typed_id_or_nil<RuntimeModelId>(reader.string_value());
                    if (!parsed.ok()) return parsed.error();
                    prepared.plan.model_id = parsed.value();
                } else if (plan_key == "contract_version" && token == Token::String) {
                    auto parsed = parse_semantic_version(reader.string_value());
                    if (!parsed.ok()) return parsed.error();
                    prepared.plan.contract_version = parsed.value();
                } else if (plan_key == "model_name" && token == Token::String) {
                    prepared.plan.model_name = std::string(reader.string_value());
                } else if (plan_key == "workflow_name" && token == Token::String) {
                    prepared.plan.workflow_name = std::string(reader.string_value());
                } else if (plan_key == "state" && token == Token::Number) {
                    prepared.plan.state = static_cast<RuntimeExecutionState>(reader.integer_value());
                } else if (plan_key == "priority" && token == Token::Number) {
                    prepared.plan.priority = static_cast<i32>(reader.integer_value());
                } else if (plan_key == "created_at_us" && token == Token::Number) {
                    prepared.plan.created_at_us = reader.integer_value();
                } else if (plan_key == "inputs" && token == Token::ArrayBegin) {
                    auto parsed = parse_runtime_tensor_binding_array(reader);
                    if (!parsed.ok()) return parsed.error();
                    prepared.plan.inputs = std::move(parsed.value());
                } else if (plan_key == "expected_outputs" && token == Token::ArrayBegin) {
                    auto parsed = parse_runtime_tensor_binding_array(reader);
                    if (!parsed.ok()) return parsed.error();
                    prepared.plan.expected_outputs = std::move(parsed.value());
                } else if (plan_key == "bridge_refs" && token == Token::ObjectBegin) {
                    auto parsed = parse_string_map(reader);
                    if (!parsed.ok()) return parsed.error();
                    prepared.plan.bridge_refs = std::move(parsed.value());
                } else if (plan_key == "metadata" && token == Token::ObjectBegin) {
                    auto parsed = parse_string_map(reader);
                    if (!parsed.ok()) return parsed.error();
                    prepared.plan.metadata = std::move(parsed.value());
                } else if (!skip_unknown(reader, token)) {
                    return Status::parse_error("Failed to skip PreparedExecution plan field",
                                               std::string(kArchiveDomain));
                }
            }
        } else if (key == "context" && token == Token::ObjectBegin) {
            auto parsed = parse_pending_execution_context(reader);
            if (!parsed.ok()) return parsed.error();
            prepared.context = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip PreparedExecution field",
                                       std::string(kArchiveDomain));
        }
    }
    prepared.context.execution_id = prepared.plan.id;
    return prepared;
}

void write_prepared_batch_submission(JsonWriter& writer,
                                     const RuntimeWorkspace::PreparedBatchSubmission& prepared) {
    writer.begin_object();
    writer.key("batch");
    write_batch_object(writer, prepared.batch);
    writer.key("requests");
    writer.begin_array();
    for (const auto& request : prepared.requests) {
        write_prepared_execution(writer, request);
    }
    writer.end_array();
    writer.write("actor", prepared.actor);
    writer.write("summary", prepared.summary);
    writer.end_object();
}

Result<RuntimeWorkspace::PreparedBatchSubmission> parse_prepared_batch_submission(
    JsonReader& reader) {
    RuntimeWorkspace::PreparedBatchSubmission prepared;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected PreparedBatchSubmission key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "batch" && token == Token::ObjectBegin) {
            auto parsed = parse_batch_object(reader);
            if (!parsed.ok()) return parsed.error();
            prepared.batch = std::move(parsed.value());
        } else if (key == "requests" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected PreparedExecution object",
                                               std::string(kArchiveDomain));
                }
                auto parsed = parse_prepared_execution(reader);
                if (!parsed.ok()) return parsed.error();
                prepared.requests.push_back(std::move(parsed.value()));
            }
        } else if (key == "actor" && token == Token::String) {
            prepared.actor = std::string(reader.string_value());
        } else if (key == "summary" && token == Token::String) {
            prepared.summary = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip PreparedBatchSubmission field",
                                       std::string(kArchiveDomain));
        }
    }
    return prepared;
}

void write_runtime_recovery_action(JsonWriter& writer, const RuntimeRecoveryAction& action) {
    writer.begin_object();
    writer.write("action", action.action);
    writer.write("reason", action.reason);
    writer.key("attributes");
    write_string_map(writer, action.attributes);
    writer.end_object();
}

Result<RuntimeRecoveryAction> parse_runtime_recovery_action(JsonReader& reader) {
    RuntimeRecoveryAction action;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeRecoveryAction key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "action" && token == Token::String) {
            action.action = std::string(reader.string_value());
        } else if (key == "reason" && token == Token::String) {
            action.reason = std::string(reader.string_value());
        } else if (key == "attributes" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            action.attributes = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip recovery action field",
                                       std::string(kArchiveDomain));
        }
    }
    return action;
}

void write_runtime_recovery_action_array(JsonWriter& writer,
                                         const std::vector<RuntimeRecoveryAction>& actions) {
    writer.begin_array();
    for (const auto& action : actions) {
        write_runtime_recovery_action(writer, action);
    }
    writer.end_array();
}

Result<std::vector<RuntimeRecoveryAction>> parse_runtime_recovery_action_array(JsonReader& reader) {
    std::vector<RuntimeRecoveryAction> actions;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) break;
        if (token != Token::ObjectBegin) {
            return Status::parse_error("Expected RuntimeRecoveryAction object",
                                       std::string(kArchiveDomain));
        }
        auto parsed = parse_runtime_recovery_action(reader);
        if (!parsed.ok()) return parsed.error();
        actions.push_back(std::move(parsed.value()));
    }
    return actions;
}

void write_lifecycle_anchor(JsonWriter& writer, const node::LifecycleAnchor& anchor) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(anchor.kind));
    writer.write("object_id", stable_id_to_string(anchor.object_id));
    writer.write("interface_name", anchor.interface_name);
    writer.write("external_locator", anchor.external_locator);
    writer.end_object();
}

Result<node::LifecycleAnchor> parse_lifecycle_anchor(JsonReader& reader, const char* label) {
    node::LifecycleAnchor anchor;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "kind" && token == Token::Number) {
            anchor.kind = static_cast<node::ObjectKind>(reader.integer_value());
        } else if (key == "object_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            anchor.object_id = parsed.value();
        } else if (key == "interface_name" && token == Token::String) {
            anchor.interface_name = std::string(reader.string_value());
        } else if (key == "external_locator" && token == Token::String) {
            anchor.external_locator = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error(std::string(label) + ": failed to skip field",
                                       std::string(kArchiveDomain));
        }
    }
    if (anchor.is_valid()) {
        HOLA_TRY(anchor.validate());
    }
    return anchor;
}

void write_lifecycle_route(JsonWriter& writer, const node::ObjectLifecycleRoute& route) {
    writer.begin_object();
    writer.key("project");
    write_lifecycle_anchor(writer, route.project);
    writer.key("timeline");
    write_lifecycle_anchor(writer, route.timeline);
    writer.key("history");
    write_lifecycle_anchor(writer, route.history);
    writer.key("delivery");
    write_lifecycle_anchor(writer, route.delivery);
    writer.end_object();
}

Result<node::ObjectLifecycleRoute> parse_lifecycle_route(JsonReader& reader) {
    node::ObjectLifecycleRoute route;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("ObjectLifecycleRoute: expected key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        if (reader.next() != Token::ObjectBegin) {
            return Status::parse_error("ObjectLifecycleRoute: expected anchor object",
                                       std::string(kArchiveDomain));
        }
        if (key == "project") {
            auto parsed = parse_lifecycle_anchor(reader, "ObjectLifecycleRoute.project");
            if (!parsed.ok()) return parsed.error();
            route.project = parsed.value();
        } else if (key == "timeline") {
            auto parsed = parse_lifecycle_anchor(reader, "ObjectLifecycleRoute.timeline");
            if (!parsed.ok()) return parsed.error();
            route.timeline = parsed.value();
        } else if (key == "history") {
            auto parsed = parse_lifecycle_anchor(reader, "ObjectLifecycleRoute.history");
            if (!parsed.ok()) return parsed.error();
            route.history = parsed.value();
        } else if (key == "delivery") {
            auto parsed = parse_lifecycle_anchor(reader, "ObjectLifecycleRoute.delivery");
            if (!parsed.ok()) return parsed.error();
            route.delivery = parsed.value();
        } else {
            return Status::parse_error("ObjectLifecycleRoute: unexpected key",
                                       std::string(kArchiveDomain));
        }
    }
    HOLA_TRY(route.validate());
    return route;
}

void write_version_boundary(JsonWriter& writer, const node::VersionBoundary& version) {
    writer.begin_object();
    writer.write("lineage_id", stable_id_to_string(version.lineage_id));
    writer.write("version_id", stable_id_to_string(version.version_id));
    writer.write("parent_version_id", stable_id_to_string(version.parent_version_id));
    writer.write("schema_version", version.schema_version.to_string());
    writer.write("revision", static_cast<i64>(version.revision));
    writer.write("generation", version.generation);
    writer.write("locked", version.locked);
    writer.write("label", version.label);
    writer.end_object();
}

Result<node::VersionBoundary> parse_version_boundary(JsonReader& reader) {
    node::VersionBoundary version;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected VersionBoundary key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "lineage_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            version.lineage_id = parsed.value();
        } else if (key == "version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            version.version_id = parsed.value();
        } else if (key == "parent_version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            version.parent_version_id = parsed.value();
        } else if (key == "schema_version" && token == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            version.schema_version = parsed.value();
        } else if (key == "revision" && token == Token::Number) {
            version.revision = static_cast<u32>(reader.integer_value());
        } else if (key == "generation" && token == Token::Number) {
            version.generation = reader.integer_value();
        } else if (key == "locked" && token == Token::Bool) {
            version.locked = reader.bool_value();
        } else if (key == "label" && token == Token::String) {
            version.label = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip VersionBoundary field",
                                       std::string(kArchiveDomain));
        }
    }
    return version;
}

void write_version_boundary_array(JsonWriter& writer,
                                  const std::vector<node::VersionBoundary>& versions) {
    writer.begin_array();
    for (const auto& version : versions) {
        write_version_boundary(writer, version);
    }
    writer.end_array();
}

Result<std::vector<node::VersionBoundary>> parse_version_boundary_array(JsonReader& reader) {
    std::vector<node::VersionBoundary> versions;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) break;
        if (token != Token::ObjectBegin) {
            return Status::parse_error("Expected VersionBoundary object",
                                       std::string(kArchiveDomain));
        }
        auto parsed = parse_version_boundary(reader);
        if (!parsed.ok()) return parsed.error();
        versions.push_back(std::move(parsed.value()));
    }
    return versions;
}

void write_health_check(JsonWriter& writer, const diag::HealthCheck& check) {
    writer.begin_object();
    writer.write("name", check.name);
    writer.write("category", check.category);
    writer.write("status", static_cast<i64>(check.status));
    writer.write("message", check.message);
    writer.write("value", check.value);
    writer.write("unit", check.unit);
    writer.end_object();
}

Result<diag::HealthCheck> parse_health_check(JsonReader& reader) {
    diag::HealthCheck check;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected HealthCheck key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "name" && token == Token::String) {
            check.name = std::string(reader.string_value());
        } else if (key == "category" && token == Token::String) {
            check.category = std::string(reader.string_value());
        } else if (key == "status" && token == Token::Number) {
            check.status = static_cast<diag::HealthCheck::Status>(reader.integer_value());
        } else if (key == "message" && token == Token::String) {
            check.message = std::string(reader.string_value());
        } else if (key == "value" && token == Token::Number) {
            check.value = reader.number_value();
        } else if (key == "unit" && token == Token::String) {
            check.unit = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip HealthCheck field",
                                       std::string(kArchiveDomain));
        }
    }
    return check;
}

void write_diagnostics_snapshot(JsonWriter& writer,
                                const RuntimeDiagnosticsSnapshot& diagnostics) {
    writer.begin_object();
    writer.write("timestamp_us", diagnostics.timestamp_us);
    writer.write("memory_budget_bytes", diagnostics.memory_budget_bytes);
    writer.write("memory_used_bytes", diagnostics.memory_used_bytes);
    writer.write("pending_requests", static_cast<i64>(diagnostics.pending_requests));
    writer.write("running_requests", static_cast<i64>(diagnostics.running_requests));
    writer.write("completed_requests", static_cast<i64>(diagnostics.completed_requests));
    writer.write("total_requests", diagnostics.total_requests);
    writer.write("registered_models", diagnostics.registered_models);
    writer.write("live_models", diagnostics.live_models);
    writer.write("cold_model_artifacts", diagnostics.cold_model_artifacts);
    writer.write("tracked_tensors", diagnostics.tracked_tensors);
    writer.write("average_inference_ms", diagnostics.average_inference_ms);
    writer.key("checks");
    writer.begin_array();
    for (const auto& check : diagnostics.checks) {
        write_health_check(writer, check);
    }
    writer.end_array();
    writer.end_object();
}

Result<RuntimeDiagnosticsSnapshot> parse_diagnostics_snapshot(JsonReader& reader) {
    RuntimeDiagnosticsSnapshot diagnostics;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeDiagnosticsSnapshot key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "timestamp_us" && token == Token::Number) {
            diagnostics.timestamp_us = reader.integer_value();
        } else if (key == "memory_budget_bytes" && token == Token::Number) {
            diagnostics.memory_budget_bytes = reader.integer_value();
        } else if (key == "memory_used_bytes" && token == Token::Number) {
            diagnostics.memory_used_bytes = reader.integer_value();
        } else if (key == "pending_requests" && token == Token::Number) {
            diagnostics.pending_requests = static_cast<i32>(reader.integer_value());
        } else if (key == "running_requests" && token == Token::Number) {
            diagnostics.running_requests = static_cast<i32>(reader.integer_value());
        } else if (key == "completed_requests" && token == Token::Number) {
            diagnostics.completed_requests = static_cast<i32>(reader.integer_value());
        } else if (key == "total_requests" && token == Token::Number) {
            diagnostics.total_requests = reader.integer_value();
        } else if (key == "registered_models" && token == Token::Number) {
            diagnostics.registered_models = reader.integer_value();
        } else if (key == "live_models" && token == Token::Number) {
            diagnostics.live_models = reader.integer_value();
        } else if (key == "cold_model_artifacts" && token == Token::Number) {
            diagnostics.cold_model_artifacts = reader.integer_value();
        } else if (key == "tracked_tensors" && token == Token::Number) {
            diagnostics.tracked_tensors = reader.integer_value();
        } else if (key == "average_inference_ms" && token == Token::Number) {
            diagnostics.average_inference_ms = reader.number_value();
        } else if (key == "checks" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected HealthCheck object",
                                               std::string(kArchiveDomain));
                }
                auto parsed = parse_health_check(reader);
                if (!parsed.ok()) return parsed.error();
                diagnostics.checks.push_back(std::move(parsed.value()));
            }
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip diagnostics field",
                                       std::string(kArchiveDomain));
        }
    }
    return diagnostics;
}

void write_workspace_audit_record(JsonWriter& writer,
                                  const RuntimeWorkspaceAuditRecord& record) {
    writer.begin_object();
    writer.write("id", id_to_string(record.id));
    writer.key("subject");
    write_runtime_workspace_object_handle(writer, record.subject);
    writer.write("severity", static_cast<i64>(record.severity));
    writer.write("category", record.category);
    writer.write("action", record.action);
    writer.write("message", record.message);
    writer.write("timestamp_us", record.timestamp_us);
    writer.key("attributes");
    write_string_map(writer, record.attributes);
    writer.end_object();
}

Result<RuntimeWorkspaceAuditRecord> parse_workspace_audit_record(JsonReader& reader) {
    RuntimeWorkspaceAuditRecord record;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeWorkspaceAuditRecord key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkspaceAuditId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.id = parsed.value();
        } else if (key == "subject" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_workspace_object_handle(reader);
            if (!parsed.ok()) return parsed.error();
            record.subject = parsed.value();
        } else if (key == "severity" && token == Token::Number) {
            record.severity = static_cast<RuntimeSeverity>(reader.integer_value());
        } else if (key == "category" && token == Token::String) {
            record.category = std::string(reader.string_value());
        } else if (key == "action" && token == Token::String) {
            record.action = std::string(reader.string_value());
        } else if (key == "message" && token == Token::String) {
            record.message = std::string(reader.string_value());
        } else if (key == "timestamp_us" && token == Token::Number) {
            record.timestamp_us = reader.integer_value();
        } else if (key == "attributes" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            record.attributes = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip workspace audit field",
                                       std::string(kArchiveDomain));
        }
    }
    return record;
}

void write_background_task_record(JsonWriter& writer,
                                  const RuntimeBackgroundTaskRecord& record) {
    writer.begin_object();
    writer.write("id", id_to_string(record.id));
    writer.write("kind", static_cast<i64>(record.kind));
    writer.write("state", static_cast<i64>(record.state));
    writer.key("subject");
    write_runtime_workspace_object_handle(writer, record.subject);
    writer.write("execution_id", id_to_string(record.execution_id));
    writer.write("batch_id", id_to_string(record.batch_id));
    writer.write("runtime_batch_id", id_to_string(record.runtime_batch_id));
    writer.write("name", record.name);
    writer.write("actor", record.actor);
    writer.write("summary", record.summary);
    writer.write("last_error", record.last_error);
    writer.write("created_at_us", record.created_at_us);
    writer.write("started_at_us", record.started_at_us);
    writer.write("finished_at_us", record.finished_at_us);
    writer.key("metadata");
    write_string_map(writer, record.metadata);
    writer.end_object();
}

Result<RuntimeBackgroundTaskRecord> parse_background_task_record(JsonReader& reader) {
    RuntimeBackgroundTaskRecord record;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeBackgroundTaskRecord key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeBackgroundTaskId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.id = parsed.value();
        } else if (key == "kind" && token == Token::Number) {
            record.kind = static_cast<RuntimeBackgroundTaskKind>(reader.integer_value());
        } else if (key == "state" && token == Token::Number) {
            record.state = static_cast<RuntimeBackgroundTaskState>(reader.integer_value());
        } else if (key == "subject" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_workspace_object_handle(reader);
            if (!parsed.ok()) return parsed.error();
            record.subject = parsed.value();
        } else if (key == "execution_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.execution_id = parsed.value();
        } else if (key == "batch_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeBatchRecordId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.batch_id = parsed.value();
        } else if (key == "runtime_batch_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeBatchId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.runtime_batch_id = parsed.value();
        } else if (key == "name" && token == Token::String) {
            record.name = std::string(reader.string_value());
        } else if (key == "actor" && token == Token::String) {
            record.actor = std::string(reader.string_value());
        } else if (key == "summary" && token == Token::String) {
            record.summary = std::string(reader.string_value());
        } else if (key == "last_error" && token == Token::String) {
            record.last_error = std::string(reader.string_value());
        } else if (key == "created_at_us" && token == Token::Number) {
            record.created_at_us = reader.integer_value();
        } else if (key == "started_at_us" && token == Token::Number) {
            record.started_at_us = reader.integer_value();
        } else if (key == "finished_at_us" && token == Token::Number) {
            record.finished_at_us = reader.integer_value();
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            record.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip background task field",
                                       std::string(kArchiveDomain));
        }
    }
    if (record.execution_id.is_nil()) {
        if (const auto it = record.metadata.find("execution_id"); it != record.metadata.end()) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(it->second);
            if (!parsed.ok()) return parsed.error();
            record.execution_id = parsed.value();
        }
    }
    if (record.batch_id.is_nil()) {
        if (const auto it = record.metadata.find("batch_id"); it != record.metadata.end()) {
            auto parsed = parse_typed_id_or_nil<RuntimeBatchRecordId>(it->second);
            if (!parsed.ok()) return parsed.error();
            record.batch_id = parsed.value();
        } else if (record.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
                   !record.subject.id.is_nil()) {
            record.batch_id = RuntimeBatchRecordId(record.subject.id);
        }
    }
    if (record.runtime_batch_id.is_nil()) {
        if (const auto it = record.metadata.find("runtime_batch_id"); it != record.metadata.end()) {
            auto parsed = parse_typed_id_or_nil<RuntimeBatchId>(it->second);
            if (!parsed.ok()) return parsed.error();
            record.runtime_batch_id = parsed.value();
        }
    }
    return record;
}

void write_batch_item(JsonWriter& writer, const RuntimeBatchItem& item) {
    writer.begin_object();
    writer.write("workflow_id", id_to_string(item.workflow_id));
    writer.write("workflow_version_id", stable_id_to_string(item.workflow_version_id));
    writer.write("workflow_name", item.workflow_name);
    writer.write("label", item.label);
    writer.write("execution_id", id_to_string(item.execution_id));
    writer.write("status_code", static_cast<i64>(item.status_code));
    writer.write("error_message", item.error_message);
    writer.key("inputs");
    write_runtime_input_binding_array(writer, item.inputs);
    writer.end_object();
}

Result<RuntimeBatchItem> parse_batch_item(JsonReader& reader) {
    RuntimeBatchItem item;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeBatchItem key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "workflow_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkflowId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            item.workflow_id = parsed.value();
        } else if (key == "workflow_version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            item.workflow_version_id = parsed.value();
        } else if (key == "workflow_name" && token == Token::String) {
            item.workflow_name = std::string(reader.string_value());
        } else if (key == "label" && token == Token::String) {
            item.label = std::string(reader.string_value());
        } else if (key == "execution_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            item.execution_id = parsed.value();
        } else if (key == "status_code" && token == Token::Number) {
            item.status_code = static_cast<StatusCode>(reader.integer_value());
        } else if (key == "error_message" && token == Token::String) {
            item.error_message = std::string(reader.string_value());
        } else if (key == "inputs" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_input_binding_array(reader);
            if (!parsed.ok()) return parsed.error();
            item.inputs = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip batch item field",
                                       std::string(kArchiveDomain));
        }
    }
    return item;
}

template <typename Id>
void write_string_to_id_map(JsonWriter& writer,
                            const std::unordered_map<std::string, Id>& values) {
    writer.begin_object();
    for (const auto& key : sorted_value_keys(values)) {
        writer.write(key, id_to_string(values.at(key)));
    }
    writer.end_object();
}

template <typename Id>
Result<std::unordered_map<std::string, Id>> parse_string_to_id_map(JsonReader& reader) {
    std::unordered_map<std::string, Id> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected object key", std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        if (reader.next() != Token::String) {
            return Status::parse_error("Expected id string value", std::string(kArchiveDomain));
        }
        auto parsed = parse_typed_id_or_nil<Id>(reader.string_value());
        if (!parsed.ok()) return parsed.error();
        result.insert_or_assign(std::move(key), parsed.value());
    }
    return result;
}

void write_model_revision_record(JsonWriter& writer, const RuntimeModelRevisionRecord& record) {
    writer.begin_object();
    writer.write("revision_id", stable_id_to_string(record.revision_id));
    writer.write("model_id", id_to_string(record.model_id));
    writer.key("artifact");
    write_model_artifact(writer, record.artifact);
    writer.write("display_name", record.display_name);
    writer.key("version");
    write_version_boundary(writer, record.version);
    writer.key("route");
    write_lifecycle_route(writer, record.route);
    writer.key("lifecycle");
    write_runtime_lifecycle_state(writer, record.lifecycle);
    writer.key("bridges");
    write_runtime_bridge_array(writer, record.bridges);
    writer.key("metadata");
    write_string_map(writer, record.metadata);
    writer.write("recorded_at_us", record.recorded_at_us);
    writer.write("actor", record.actor);
    writer.write("summary", record.summary);
    writer.end_object();
}

Result<RuntimeModelRevisionRecord> parse_model_revision_record(JsonReader& reader) {
    RuntimeModelRevisionRecord record;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeModelRevisionRecord key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "revision_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.revision_id = parsed.value();
        } else if (key == "model_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeModelId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.model_id = parsed.value();
        } else if (key == "artifact" && token == Token::ObjectBegin) {
            auto parsed = parse_model_artifact(reader);
            if (!parsed.ok()) return parsed.error();
            record.artifact = std::move(parsed.value());
        } else if (key == "display_name" && token == Token::String) {
            record.display_name = std::string(reader.string_value());
        } else if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(reader);
            if (!parsed.ok()) return parsed.error();
            record.version = parsed.value();
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            record.route = parsed.value();
        } else if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            record.lifecycle = parsed.value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            record.bridges = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            record.metadata = std::move(parsed.value());
        } else if (key == "recorded_at_us" && token == Token::Number) {
            record.recorded_at_us = reader.integer_value();
        } else if (key == "actor" && token == Token::String) {
            record.actor = std::string(reader.string_value());
        } else if (key == "summary" && token == Token::String) {
            record.summary = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip model revision field",
                                       std::string(kArchiveDomain));
        }
    }
    return record;
}

void write_workflow_revision_record(JsonWriter& writer,
                                    const RuntimeWorkflowRevisionRecord& record) {
    writer.begin_object();
    writer.write("revision_id", stable_id_to_string(record.revision_id));
    writer.write("workflow_id", id_to_string(record.workflow_id));
    writer.write("model_id", id_to_string(record.model_id));
    writer.write("model_version_id", stable_id_to_string(record.model_version_id));
    writer.write("name", record.name);
    writer.write("description", record.description);
    writer.key("version");
    write_version_boundary(writer, record.version);
    writer.key("route");
    write_lifecycle_route(writer, record.route);
    writer.key("lifecycle");
    write_runtime_lifecycle_state(writer, record.lifecycle);
    writer.key("bridges");
    write_runtime_bridge_array(writer, record.bridges);
    writer.key("input_contracts");
    write_runtime_tensor_contract_array(writer, record.input_contracts);
    writer.key("output_contracts");
    write_runtime_tensor_contract_array(writer, record.output_contracts);
    writer.key("metadata");
    write_string_map(writer, record.metadata);
    writer.write("recorded_at_us", record.recorded_at_us);
    writer.write("actor", record.actor);
    writer.write("summary", record.summary);
    writer.end_object();
}

Result<RuntimeWorkflowRevisionRecord> parse_workflow_revision_record(JsonReader& reader) {
    RuntimeWorkflowRevisionRecord record;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeWorkflowRevisionRecord key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "revision_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.revision_id = parsed.value();
        } else if (key == "workflow_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkflowId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.workflow_id = parsed.value();
        } else if (key == "model_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeModelId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.model_id = parsed.value();
        } else if (key == "model_version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.model_version_id = parsed.value();
        } else if (key == "name" && token == Token::String) {
            record.name = std::string(reader.string_value());
        } else if (key == "description" && token == Token::String) {
            record.description = std::string(reader.string_value());
        } else if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(reader);
            if (!parsed.ok()) return parsed.error();
            record.version = parsed.value();
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            record.route = parsed.value();
        } else if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            record.lifecycle = parsed.value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            record.bridges = std::move(parsed.value());
        } else if (key == "input_contracts" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_tensor_contract_array(reader);
            if (!parsed.ok()) return parsed.error();
            record.input_contracts = std::move(parsed.value());
        } else if (key == "output_contracts" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_tensor_contract_array(reader);
            if (!parsed.ok()) return parsed.error();
            record.output_contracts = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            record.metadata = std::move(parsed.value());
        } else if (key == "recorded_at_us" && token == Token::Number) {
            record.recorded_at_us = reader.integer_value();
        } else if (key == "actor" && token == Token::String) {
            record.actor = std::string(reader.string_value());
        } else if (key == "summary" && token == Token::String) {
            record.summary = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip workflow revision field",
                                       std::string(kArchiveDomain));
        }
    }
    return record;
}

void write_model_object(JsonWriter& writer, const RuntimeModelObject& object) {
    writer.begin_object();
    writer.write("id", id_to_string(object.id));
    writer.key("artifact");
    write_model_artifact(writer, object.artifact);
    writer.write("display_name", object.display_name);
    writer.key("version");
    write_version_boundary(writer, object.version);
    writer.key("archived_versions");
    write_version_boundary_array(writer, object.archived_versions);
    writer.key("route");
    write_lifecycle_route(writer, object.route);
    writer.key("lifecycle");
    write_runtime_lifecycle_state(writer, object.lifecycle);
    writer.key("bridges");
    write_runtime_bridge_array(writer, object.bridges);
    writer.key("workflow_ids");
    write_id_array(writer, object.workflow_ids);
    writer.key("metadata");
    write_string_map(writer, object.metadata);
    writer.end_object();
}

Result<RuntimeModelObject> parse_model_object(JsonReader& reader) {
    RuntimeModelObject object;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeModelObject key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeModelId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.id = parsed.value();
        } else if (key == "artifact" && token == Token::ObjectBegin) {
            auto parsed = parse_model_artifact(reader);
            if (!parsed.ok()) return parsed.error();
            object.artifact = std::move(parsed.value());
        } else if (key == "display_name" && token == Token::String) {
            object.display_name = std::string(reader.string_value());
        } else if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(reader);
            if (!parsed.ok()) return parsed.error();
            object.version = parsed.value();
        } else if (key == "archived_versions" && token == Token::ArrayBegin) {
            auto parsed = parse_version_boundary_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.archived_versions = std::move(parsed.value());
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            object.route = parsed.value();
        } else if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            object.lifecycle = parsed.value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.bridges = std::move(parsed.value());
        } else if (key == "workflow_ids" && token == Token::ArrayBegin) {
            auto parsed = parse_id_array<RuntimeWorkflowId>(reader);
            if (!parsed.ok()) return parsed.error();
            object.workflow_ids = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            object.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip model object field",
                                       std::string(kArchiveDomain));
        }
    }
    return object;
}

void write_workflow_object(JsonWriter& writer, const RuntimeWorkflowObject& object) {
    writer.begin_object();
    writer.write("id", id_to_string(object.id));
    writer.write("model_id", id_to_string(object.model_id));
    writer.write("name", object.name);
    writer.write("description", object.description);
    writer.key("version");
    write_version_boundary(writer, object.version);
    writer.key("archived_versions");
    write_version_boundary_array(writer, object.archived_versions);
    writer.key("route");
    write_lifecycle_route(writer, object.route);
    writer.key("lifecycle");
    write_runtime_lifecycle_state(writer, object.lifecycle);
    writer.key("bridges");
    write_runtime_bridge_array(writer, object.bridges);
    writer.key("input_contracts");
    write_runtime_tensor_contract_array(writer, object.input_contracts);
    writer.key("output_contracts");
    write_runtime_tensor_contract_array(writer, object.output_contracts);
    writer.key("output_heads");
    write_string_to_id_map(writer, object.output_heads);
    writer.write("last_execution_id", id_to_string(object.last_execution_id));
    writer.key("execution_ids");
    write_id_array(writer, object.execution_ids);
    writer.key("metadata");
    write_string_map(writer, object.metadata);
    writer.end_object();
}

Result<RuntimeWorkflowObject> parse_workflow_object(JsonReader& reader) {
    RuntimeWorkflowObject object;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeWorkflowObject key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkflowId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.id = parsed.value();
        } else if (key == "model_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeModelId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.model_id = parsed.value();
        } else if (key == "name" && token == Token::String) {
            object.name = std::string(reader.string_value());
        } else if (key == "description" && token == Token::String) {
            object.description = std::string(reader.string_value());
        } else if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(reader);
            if (!parsed.ok()) return parsed.error();
            object.version = parsed.value();
        } else if (key == "archived_versions" && token == Token::ArrayBegin) {
            auto parsed = parse_version_boundary_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.archived_versions = std::move(parsed.value());
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            object.route = parsed.value();
        } else if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            object.lifecycle = parsed.value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.bridges = std::move(parsed.value());
        } else if (key == "input_contracts" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_tensor_contract_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.input_contracts = std::move(parsed.value());
        } else if (key == "output_contracts" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_tensor_contract_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.output_contracts = std::move(parsed.value());
        } else if (key == "output_heads" && token == Token::ObjectBegin) {
            auto parsed = parse_string_to_id_map<RuntimeTensorId>(reader);
            if (!parsed.ok()) return parsed.error();
            object.output_heads = std::move(parsed.value());
        } else if (key == "last_execution_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.last_execution_id = parsed.value();
        } else if (key == "execution_ids" && token == Token::ArrayBegin) {
            auto parsed = parse_id_array<RuntimeExecutionObjectId>(reader);
            if (!parsed.ok()) return parsed.error();
            object.execution_ids = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            object.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip workflow object field",
                                       std::string(kArchiveDomain));
        }
    }
    return object;
}

void write_tensor_object(JsonWriter& writer, const RuntimeTensorObject& object) {
    writer.begin_object();
    writer.write("id", id_to_string(object.id));
    writer.key("artifact");
    write_tensor_artifact_ref(writer, object.artifact);
    writer.write("workflow_id", id_to_string(object.workflow_id));
    writer.write("execution_id", id_to_string(object.execution_id));
    writer.key("version");
    write_version_boundary(writer, object.version);
    writer.key("archived_versions");
    write_version_boundary_array(writer, object.archived_versions);
    writer.key("route");
    write_lifecycle_route(writer, object.route);
    writer.key("lifecycle");
    write_runtime_lifecycle_state(writer, object.lifecycle);
    writer.key("bridges");
    write_runtime_bridge_array(writer, object.bridges);
    writer.key("metadata");
    write_string_map(writer, object.metadata);
    writer.end_object();
}

Result<RuntimeTensorObject> parse_tensor_object(JsonReader& reader) {
    RuntimeTensorObject object;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeTensorObject key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeTensorId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.id = parsed.value();
        } else if (key == "artifact" && token == Token::ObjectBegin) {
            auto parsed = parse_tensor_artifact_ref(reader);
            if (!parsed.ok()) return parsed.error();
            object.artifact = std::move(parsed.value());
        } else if (key == "workflow_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkflowId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.workflow_id = parsed.value();
        } else if (key == "execution_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.execution_id = parsed.value();
        } else if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(reader);
            if (!parsed.ok()) return parsed.error();
            object.version = parsed.value();
        } else if (key == "archived_versions" && token == Token::ArrayBegin) {
            auto parsed = parse_version_boundary_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.archived_versions = std::move(parsed.value());
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            object.route = parsed.value();
        } else if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            object.lifecycle = parsed.value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.bridges = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            object.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip tensor object field",
                                       std::string(kArchiveDomain));
        }
    }
    return object;
}

void write_execution_object(JsonWriter& writer, const RuntimeExecutionObject& object) {
    writer.begin_object();
    writer.write("id", id_to_string(object.id));
    writer.write("workflow_id", id_to_string(object.workflow_id));
    writer.write("workflow_version_id", stable_id_to_string(object.workflow_version_id));
    writer.write("workflow_name", object.workflow_name);
    writer.write("label", object.label);
    writer.write("model_id", id_to_string(object.model_id));
    writer.write("model_version_id", stable_id_to_string(object.model_version_id));
    writer.key("version");
    write_version_boundary(writer, object.version);
    writer.key("archived_versions");
    write_version_boundary_array(writer, object.archived_versions);
    writer.key("route");
    write_lifecycle_route(writer, object.route);
    writer.key("lifecycle");
    write_runtime_lifecycle_state(writer, object.lifecycle);
    writer.write("state", static_cast<i64>(object.state));
    writer.write("status_code", static_cast<i64>(object.status_code));
    writer.write("error_message", object.error_message);
    writer.key("input_bindings");
    write_runtime_input_binding_array(writer, object.input_bindings);
    writer.key("input_tensor_ids");
    write_id_array(writer, object.input_tensor_ids);
    writer.key("output_tensor_ids");
    write_id_array(writer, object.output_tensor_ids);
    writer.key("output_heads");
    write_string_to_id_map(writer, object.output_heads);
    writer.write("publish_outputs", object.publish_outputs);
    writer.write("actor", object.actor);
    writer.write("summary", object.summary);
    writer.key("audit_ids");
    write_id_array(writer, object.audit_ids);
    writer.write("recovery_id", id_to_string(object.recovery_id));
    writer.key("diagnostics");
    write_diagnostics_snapshot(writer, object.diagnostics);
    writer.key("bridges");
    write_runtime_bridge_array(writer, object.bridges);
    writer.key("metadata");
    write_string_map(writer, object.metadata);
    writer.write("created_at_us", object.created_at_us);
    writer.write("started_at_us", object.started_at_us);
    writer.write("finished_at_us", object.finished_at_us);
    writer.write("inference_time_ms", object.inference_time_ms);
    writer.end_object();
}

Result<RuntimeExecutionObject> parse_execution_object(JsonReader& reader) {
    RuntimeExecutionObject object;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeExecutionObject key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.id = parsed.value();
        } else if (key == "workflow_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkflowId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.workflow_id = parsed.value();
        } else if (key == "workflow_version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.workflow_version_id = parsed.value();
        } else if (key == "workflow_name" && token == Token::String) {
            object.workflow_name = std::string(reader.string_value());
        } else if (key == "label" && token == Token::String) {
            object.label = std::string(reader.string_value());
        } else if (key == "model_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeModelId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.model_id = parsed.value();
        } else if (key == "model_version_id" && token == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.model_version_id = parsed.value();
        } else if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(reader);
            if (!parsed.ok()) return parsed.error();
            object.version = parsed.value();
        } else if (key == "archived_versions" && token == Token::ArrayBegin) {
            auto parsed = parse_version_boundary_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.archived_versions = std::move(parsed.value());
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            object.route = parsed.value();
        } else if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            object.lifecycle = parsed.value();
        } else if (key == "state" && token == Token::Number) {
            object.state = static_cast<RuntimeExecutionState>(reader.integer_value());
        } else if (key == "status_code" && token == Token::Number) {
            object.status_code = static_cast<StatusCode>(reader.integer_value());
        } else if (key == "error_message" && token == Token::String) {
            object.error_message = std::string(reader.string_value());
        } else if (key == "input_bindings" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_input_binding_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.input_bindings = std::move(parsed.value());
        } else if (key == "input_tensor_ids" && token == Token::ArrayBegin) {
            auto parsed = parse_id_array<RuntimeTensorId>(reader);
            if (!parsed.ok()) return parsed.error();
            object.input_tensor_ids = std::move(parsed.value());
        } else if (key == "output_tensor_ids" && token == Token::ArrayBegin) {
            auto parsed = parse_id_array<RuntimeTensorId>(reader);
            if (!parsed.ok()) return parsed.error();
            object.output_tensor_ids = std::move(parsed.value());
        } else if (key == "output_heads" && token == Token::ObjectBegin) {
            auto parsed = parse_string_to_id_map<RuntimeTensorId>(reader);
            if (!parsed.ok()) return parsed.error();
            object.output_heads = std::move(parsed.value());
        } else if (key == "publish_outputs" && token == Token::Bool) {
            object.publish_outputs = reader.bool_value();
        } else if (key == "actor" && token == Token::String) {
            object.actor = std::string(reader.string_value());
        } else if (key == "summary" && token == Token::String) {
            object.summary = std::string(reader.string_value());
        } else if (key == "audit_ids" && token == Token::ArrayBegin) {
            auto parsed = parse_id_array<RuntimeAuditId>(reader);
            if (!parsed.ok()) return parsed.error();
            object.audit_ids = std::move(parsed.value());
        } else if (key == "recovery_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeRecoveryCaseId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.recovery_id = parsed.value();
        } else if (key == "diagnostics" && token == Token::ObjectBegin) {
            auto parsed = parse_diagnostics_snapshot(reader);
            if (!parsed.ok()) return parsed.error();
            object.diagnostics = std::move(parsed.value());
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.bridges = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            object.metadata = std::move(parsed.value());
        } else if (key == "created_at_us" && token == Token::Number) {
            object.created_at_us = reader.integer_value();
        } else if (key == "started_at_us" && token == Token::Number) {
            object.started_at_us = reader.integer_value();
        } else if (key == "finished_at_us" && token == Token::Number) {
            object.finished_at_us = reader.integer_value();
        } else if (key == "inference_time_ms" && token == Token::Number) {
            object.inference_time_ms = reader.number_value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip execution object field",
                                       std::string(kArchiveDomain));
        }
    }
    return object;
}

void write_batch_object(JsonWriter& writer, const RuntimeBatchObject& object) {
    writer.begin_object();
    writer.write("id", id_to_string(object.id));
    writer.write("runtime_batch_id", id_to_string(object.runtime_batch_id));
    writer.write("name", object.name);
    writer.key("version");
    write_version_boundary(writer, object.version);
    writer.key("route");
    write_lifecycle_route(writer, object.route);
    writer.key("lifecycle");
    write_runtime_lifecycle_state(writer, object.lifecycle);
    writer.write("submission_state", static_cast<i64>(object.submission_state));
    writer.write("state", static_cast<i64>(object.state));
    writer.write("created_at_us", object.created_at_us);
    writer.write("started_at_us", object.started_at_us);
    writer.write("finished_at_us", object.finished_at_us);
    writer.write("total_requests", static_cast<i64>(object.total_requests));
    writer.write("completed_requests", static_cast<i64>(object.completed_requests));
    writer.write("failed_requests", static_cast<i64>(object.failed_requests));
    writer.write("progress", static_cast<f64>(object.progress));
    writer.key("bridges");
    write_runtime_bridge_array(writer, object.bridges);
    writer.key("items");
    writer.begin_array();
    for (const auto& item : object.items) {
        write_batch_item(writer, item);
    }
    writer.end_array();
    writer.key("errors");
    write_string_array(writer, object.errors);
    writer.key("metadata");
    write_string_map(writer, object.metadata);
    writer.end_object();
}

Result<RuntimeBatchObject> parse_batch_object(JsonReader& reader) {
    RuntimeBatchObject object;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeBatchObject key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeBatchRecordId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.id = parsed.value();
        } else if (key == "runtime_batch_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeBatchId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            object.runtime_batch_id = parsed.value();
        } else if (key == "name" && token == Token::String) {
            object.name = std::string(reader.string_value());
        } else if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(reader);
            if (!parsed.ok()) return parsed.error();
            object.version = parsed.value();
        } else if (key == "route" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(reader);
            if (!parsed.ok()) return parsed.error();
            object.route = parsed.value();
        } else if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_runtime_lifecycle_state(reader);
            if (!parsed.ok()) return parsed.error();
            object.lifecycle = parsed.value();
        } else if (key == "submission_state" && token == Token::Number) {
            object.submission_state = static_cast<RuntimeBackgroundTaskState>(reader.integer_value());
        } else if (key == "state" && token == Token::Number) {
            object.state = static_cast<RuntimeBatchState>(reader.integer_value());
        } else if (key == "created_at_us" && token == Token::Number) {
            object.created_at_us = reader.integer_value();
        } else if (key == "started_at_us" && token == Token::Number) {
            object.started_at_us = reader.integer_value();
        } else if (key == "finished_at_us" && token == Token::Number) {
            object.finished_at_us = reader.integer_value();
        } else if (key == "total_requests" && token == Token::Number) {
            object.total_requests = static_cast<i32>(reader.integer_value());
        } else if (key == "completed_requests" && token == Token::Number) {
            object.completed_requests = static_cast<i32>(reader.integer_value());
        } else if (key == "failed_requests" && token == Token::Number) {
            object.failed_requests = static_cast<i32>(reader.integer_value());
        } else if (key == "progress" && token == Token::Number) {
            object.progress = static_cast<f32>(reader.number_value());
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.bridges = std::move(parsed.value());
        } else if (key == "items" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeBatchItem object",
                                               std::string(kArchiveDomain));
                }
                auto parsed = parse_batch_item(reader);
                if (!parsed.ok()) return parsed.error();
                object.items.push_back(std::move(parsed.value()));
            }
        } else if (key == "errors" && token == Token::ArrayBegin) {
            auto parsed = parse_string_array(reader);
            if (!parsed.ok()) return parsed.error();
            object.errors = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            object.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip batch object field",
                                       std::string(kArchiveDomain));
        }
    }
    return object;
}

void write_recovery_case(JsonWriter& writer, const RuntimeRecoveryCase& recovery) {
    writer.begin_object();
    writer.write("id", id_to_string(recovery.id));
    writer.write("execution_id", id_to_string(recovery.execution_id));
    writer.write("workflow_id", id_to_string(recovery.workflow_id));
    writer.write("state", static_cast<i64>(recovery.state));
    writer.write("reason", recovery.reason);
    writer.key("actions");
    write_runtime_recovery_action_array(writer, recovery.actions);
    writer.key("diagnostics");
    write_diagnostics_snapshot(writer, recovery.diagnostics);
    writer.write("applied_execution_id", id_to_string(recovery.applied_execution_id));
    writer.write("apply_attempts", static_cast<i64>(recovery.apply_attempts));
    writer.write("apply_status_code", static_cast<i64>(recovery.apply_status_code));
    writer.write("last_error", recovery.last_error);
    writer.write("created_at_us", recovery.created_at_us);
    writer.write("applied_at_us", recovery.applied_at_us);
    writer.key("bridges");
    write_runtime_bridge_array(writer, recovery.bridges);
    writer.key("metadata");
    write_string_map(writer, recovery.metadata);
    writer.end_object();
}

Result<RuntimeRecoveryCase> parse_recovery_case(JsonReader& reader) {
    RuntimeRecoveryCase recovery;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeRecoveryCase key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeRecoveryCaseId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            recovery.id = parsed.value();
        } else if (key == "execution_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            recovery.execution_id = parsed.value();
        } else if (key == "workflow_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkflowId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            recovery.workflow_id = parsed.value();
        } else if (key == "state" && token == Token::Number) {
            recovery.state = static_cast<RuntimeRecoveryState>(reader.integer_value());
        } else if (key == "reason" && token == Token::String) {
            recovery.reason = std::string(reader.string_value());
        } else if (key == "actions" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_recovery_action_array(reader);
            if (!parsed.ok()) return parsed.error();
            recovery.actions = std::move(parsed.value());
        } else if (key == "diagnostics" && token == Token::ObjectBegin) {
            auto parsed = parse_diagnostics_snapshot(reader);
            if (!parsed.ok()) return parsed.error();
            recovery.diagnostics = std::move(parsed.value());
        } else if (key == "applied_execution_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeExecutionObjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            recovery.applied_execution_id = parsed.value();
        } else if (key == "apply_attempts" && token == Token::Number) {
            recovery.apply_attempts = static_cast<i32>(reader.integer_value());
        } else if (key == "apply_status_code" && token == Token::Number) {
            recovery.apply_status_code = static_cast<StatusCode>(reader.integer_value());
        } else if (key == "last_error" && token == Token::String) {
            recovery.last_error = std::string(reader.string_value());
        } else if (key == "created_at_us" && token == Token::Number) {
            recovery.created_at_us = reader.integer_value();
        } else if (key == "applied_at_us" && token == Token::Number) {
            recovery.applied_at_us = reader.integer_value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            auto parsed = parse_runtime_bridge_array(reader);
            if (!parsed.ok()) return parsed.error();
            recovery.bridges = std::move(parsed.value());
        } else if (key == "metadata" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            recovery.metadata = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip recovery case field",
                                       std::string(kArchiveDomain));
        }
    }
    return recovery;
}

void write_governance_rules(JsonWriter& writer, const RuntimeGovernanceRules& governance) {
    writer.begin_object();
    writer.write("schema_version", governance.schema_version.to_string());
    writer.write("require_project_binding", governance.require_project_binding);
    writer.write("require_contract_validation", governance.require_contract_validation);
    writer.write("require_non_destructive_lineage", governance.require_non_destructive_lineage);
    writer.write("require_runtime_audit", governance.require_runtime_audit);
    writer.write("require_recovery_case_for_failures", governance.require_recovery_case_for_failures);
    writer.write("require_route_for_published_outputs", governance.require_route_for_published_outputs);
    writer.write("mirror_security_audit", governance.mirror_security_audit);
    writer.end_object();
}

Result<RuntimeGovernanceRules> parse_governance_rules(JsonReader& reader) {
    RuntimeGovernanceRules governance;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeGovernanceRules key",
                                       std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "schema_version" && token == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            governance.schema_version = parsed.value();
        } else if (key == "require_project_binding" && token == Token::Bool) {
            governance.require_project_binding = reader.bool_value();
        } else if (key == "require_contract_validation" && token == Token::Bool) {
            governance.require_contract_validation = reader.bool_value();
        } else if (key == "require_non_destructive_lineage" && token == Token::Bool) {
            governance.require_non_destructive_lineage = reader.bool_value();
        } else if (key == "require_runtime_audit" && token == Token::Bool) {
            governance.require_runtime_audit = reader.bool_value();
        } else if (key == "require_recovery_case_for_failures" && token == Token::Bool) {
            governance.require_recovery_case_for_failures = reader.bool_value();
        } else if (key == "require_route_for_published_outputs" && token == Token::Bool) {
            governance.require_route_for_published_outputs = reader.bool_value();
        } else if (key == "mirror_security_audit" && token == Token::Bool) {
            governance.mirror_security_audit = reader.bool_value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip governance field",
                                       std::string(kArchiveDomain));
        }
    }
    return governance;
}

} // namespace

Result<std::string> RuntimeWorkspace::serialize_prepared_execution(
    const PreparedExecution& prepared) {
    JsonWriter writer;
    write_prepared_execution(writer, prepared);
    return writer.to_string();
}

Result<RuntimeWorkspace::PreparedExecution> RuntimeWorkspace::deserialize_prepared_execution(
    std::string_view payload) {
    if (payload.empty()) {
        return Status::invalid_argument("Prepared execution payload is empty",
                                        std::string(kArchiveDomain));
    }

    std::string text(payload);
    JsonReader reader(text);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("Prepared execution payload must begin with an object",
                                   std::string(kArchiveDomain));
    }
    return parse_prepared_execution(reader);
}

Result<std::string> RuntimeWorkspace::serialize_prepared_batch(
    const PreparedBatchSubmission& prepared) {
    JsonWriter writer;
    write_prepared_batch_submission(writer, prepared);
    return writer.to_string();
}

Result<RuntimeWorkspace::PreparedBatchSubmission> RuntimeWorkspace::deserialize_prepared_batch(
    std::string_view payload) {
    if (payload.empty()) {
        return Status::invalid_argument("Prepared batch payload is empty",
                                        std::string(kArchiveDomain));
    }

    std::string text(payload);
    JsonReader reader(text);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("Prepared batch payload must begin with an object",
                                   std::string(kArchiveDomain));
    }
    return parse_prepared_batch_submission(reader);
}

Result<void> RuntimeWorkspace::restore_queued_background_tasks(
    std::string actor,
    std::string summary,
    bool restore_archived_runtime_submissions) {
    struct DeferredAudit {
        RuntimeWorkspaceObjectHandle subject;
        RuntimeSeverity severity = RuntimeSeverity::Info;
        std::string category;
        std::string action;
        std::string message;
        std::unordered_map<std::string, std::string> attributes;
    };
    struct DeferredTaskUpdate {
        RuntimeBackgroundTaskRecord task;
        std::optional<RuntimeBatchObject> batch;
        std::optional<DeferredAudit> audit;
    };

    std::vector<std::pair<RuntimeBackgroundTaskId, PreparedExecution>> workflow_tasks;
    std::vector<std::pair<RuntimeBackgroundTaskId, PreparedBatchSubmission>> batch_tasks;
    std::vector<DeferredTaskUpdate> deferred_updates;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto has_live_background_handle = [&](RuntimeBackgroundTaskId task_id) {
            return std::any_of(background_task_handles_.begin(),
                               background_task_handles_.end(),
                               [&](const auto& entry) { return entry.second == task_id; });
        };
        for (auto& [task_id, record] : background_tasks_) {
            if (has_live_background_handle(task_id)) {
                continue;
            }

            if (record.kind == RuntimeBackgroundTaskKind::WorkflowSubmission) {
                const auto execution_it = record.execution_id.is_nil()
                    ? executions_.end()
                    : executions_.find(record.execution_id);
                const bool restore_archived_execution =
                    restore_archived_runtime_submissions &&
                    record.state == RuntimeBackgroundTaskState::Completed &&
                    execution_it != executions_.end() &&
                    !is_terminal_execution_state(execution_it->second.state);
                if (!is_resumable_background_task_state(record.state) &&
                    !restore_archived_execution) {
                    continue;
                }

                if (execution_it != executions_.end() &&
                    !restore_archived_execution) {
                    record.state = RuntimeBackgroundTaskState::Completed;
                    if (record.finished_at_us == 0) {
                        record.finished_at_us = now_us();
                    }
                    continue;
                }

                const auto payload_it =
                    record.metadata.find(std::string(kPreparedExecutionMetadataKey));
                if (payload_it == record.metadata.end()) {
                    record.state = RuntimeBackgroundTaskState::Failed;
                    record.last_error =
                        missing_resume_payload_error(RuntimeBackgroundTaskKind::WorkflowSubmission);
                    record.started_at_us = 0;
                    record.finished_at_us = now_us();
                    DeferredTaskUpdate update;
                    update.task = record;
                    update.audit = DeferredAudit{
                        record.subject,
                        RuntimeSeverity::Warning,
                        "background",
                        "resume_missing_payload",
                        record.last_error,
                        {{"background_task_id", task_id.to_string()},
                         {"execution_id", record.execution_id.to_string()},
                         {"actor", actor},
                         {"summary", summary}}};
                    deferred_updates.push_back(std::move(update));
                    continue;
                }

                auto prepared = deserialize_prepared_execution(payload_it->second);
                if (!prepared.ok()) {
                    return prepared.error().with_context("background workflow resume");
                }

                if (restore_archived_execution) {
                    record.execution_id = prepared.value().plan.id;
                }
                auto model_it = models_.find(prepared.value().context.model_id);
                if (model_it == models_.end()) {
                    return Status::data_loss(
                        "Background workflow resume references a missing model object",
                        std::string(kArchiveDomain));
                }
                pending_executions_[prepared.value().plan.id] = prepared.value().context;
                if (!runtime_.has_live_model(model_it->first)) {
                    record.state = RuntimeBackgroundTaskState::Queued;
                    record.started_at_us = 0;
                    record.finished_at_us = 0;
                    record.last_error = background_resume_model_error(model_it->second);
                    DeferredTaskUpdate update;
                    update.task = record;
                    update.audit = DeferredAudit{
                        record.subject,
                        RuntimeSeverity::Warning,
                        "background",
                        "resume_waiting_live_model",
                        record.last_error,
                        {{"background_task_id", task_id.to_string()},
                         {"execution_id", record.execution_id.to_string()},
                         {"model_id", model_it->first.to_string()},
                         {"runtime_name", runtime_model_label(model_it->second)},
                         {"resume_mode",
                          restore_archived_execution
                              ? "archived_detached_runtime_execution"
                              : "queued_background_submission"},
                         {"actor", actor},
                         {"summary", summary}}};
                    deferred_updates.push_back(std::move(update));
                    continue;
                }

                record.state = RuntimeBackgroundTaskState::Queued;
                record.started_at_us = 0;
                record.finished_at_us = 0;
                record.last_error.clear();
                DeferredTaskUpdate update;
                update.task = record;
                update.audit = DeferredAudit{
                    record.subject,
                    RuntimeSeverity::Info,
                    "background",
                    "resumed",
                    restore_archived_execution
                        ? "Requeued archived in-flight background workflow submission"
                        : "Queued background workflow submission for resume",
                    {{"background_task_id", task_id.to_string()},
                     {"execution_id", record.execution_id.to_string()},
                     {"model_id", model_it->first.to_string()},
                     {"runtime_name", runtime_model_label(model_it->second)},
                     {"resume_mode",
                      restore_archived_execution
                          ? "archived_detached_runtime_execution"
                          : "queued_background_submission"},
                     {"actor", actor},
                     {"summary", summary}}};
                deferred_updates.push_back(std::move(update));
                workflow_tasks.emplace_back(task_id, std::move(prepared.value()));
                continue;
            }

            if (record.kind == RuntimeBackgroundTaskKind::BatchSubmission) {
                auto batch_it = batches_.find(record.batch_id);
                if (batch_it == batches_.end()) {
                    return Status::data_loss(
                        "Background batch task references a missing batch object",
                        std::string(kArchiveDomain));
                }

                const bool restore_archived_batch =
                    restore_archived_runtime_submissions &&
                    record.state == RuntimeBackgroundTaskState::Completed &&
                    !batch_it->second.runtime_batch_id.is_nil() &&
                    !is_terminal_batch_state(batch_it->second.state);
                if (!is_resumable_background_task_state(record.state) &&
                    !restore_archived_batch) {
                    continue;
                }

                if (!batch_it->second.runtime_batch_id.is_nil() &&
                    !restore_archived_batch) {
                    record.state = RuntimeBackgroundTaskState::Completed;
                    if (record.finished_at_us == 0) {
                        record.finished_at_us = batch_it->second.finished_at_us == 0
                            ? now_us()
                            : batch_it->second.finished_at_us;
                    }
                    continue;
                }

                const auto payload_it =
                    record.metadata.find(std::string(kPreparedBatchMetadataKey));
                if (payload_it == record.metadata.end()) {
                    const i64 failed_at_us = now_us();
                    record.state = RuntimeBackgroundTaskState::Failed;
                    record.last_error =
                        missing_resume_payload_error(RuntimeBackgroundTaskKind::BatchSubmission);
                    record.finished_at_us = failed_at_us;

                    batch_it->second.submission_state = RuntimeBackgroundTaskState::Failed;
                    batch_it->second.state = RuntimeBatchState::Failed;
                    batch_it->second.finished_at_us = failed_at_us;
                    if (std::find(batch_it->second.errors.begin(),
                                  batch_it->second.errors.end(),
                                  record.last_error) == batch_it->second.errors.end()) {
                        batch_it->second.errors.push_back(record.last_error);
                    }
                    for (auto& item : batch_it->second.items) {
                        if (!item.execution_id.is_nil() && !executions_.contains(item.execution_id)) {
                            item.execution_id = RuntimeExecutionObjectId{};
                            if (item.error_message.empty()) {
                                item.error_message = record.last_error;
                            }
                        }
                    }
                    DeferredTaskUpdate update;
                    update.task = record;
                    update.batch = batch_it->second;
                    update.audit = DeferredAudit{
                        record.subject,
                        RuntimeSeverity::Warning,
                        "background",
                        "resume_missing_payload",
                        record.last_error,
                        {{"background_task_id", task_id.to_string()},
                         {"batch_id", record.batch_id.to_string()},
                         {"actor", actor},
                         {"summary", summary}}};
                    deferred_updates.push_back(std::move(update));
                    continue;
                }

                auto prepared = deserialize_prepared_batch(payload_it->second);
                if (!prepared.ok()) {
                    return prepared.error().with_context("background batch resume");
                }
                if (prepared.value().batch.id != record.batch_id) {
                    return Status::data_loss(
                        "Background batch resume payload does not match the stored batch id",
                        std::string(kArchiveDomain));
                }

                auto prepared_batch = std::move(prepared.value());
                if (restore_archived_batch) {
                    runtime_batch_index_.erase(batch_it->second.runtime_batch_id);
                    batch_it->second.runtime_batch_id = {};
                    batch_it->second.submission_state = RuntimeBackgroundTaskState::Queued;
                    batch_it->second.state = RuntimeBatchState::Queued;
                    batch_it->second.started_at_us = 0;
                    batch_it->second.finished_at_us = 0;
                    record.runtime_batch_id = {};
                }

                std::vector<PreparedExecution> resumable_requests;
                resumable_requests.reserve(prepared_batch.requests.size());
                std::vector<std::string> missing_model_labels;
                for (auto& request : prepared_batch.requests) {
                    const auto execution_it = executions_.find(request.plan.id);
                    if (execution_it != executions_.end() &&
                        is_terminal_execution_state(execution_it->second.state)) {
                        continue;
                    }

                    auto model_it = models_.find(request.context.model_id);
                    if (model_it == models_.end()) {
                        return Status::data_loss(
                            "Background batch resume references a missing model object",
                            std::string(kArchiveDomain));
                    }
                    pending_executions_[request.plan.id] = request.context;
                    if (!runtime_.has_live_model(model_it->first)) {
                        const auto label = runtime_model_label(model_it->second);
                        if (std::find(missing_model_labels.begin(),
                                      missing_model_labels.end(),
                                      label) == missing_model_labels.end()) {
                            missing_model_labels.push_back(label);
                        }
                    }
                    resumable_requests.push_back(std::move(request));
                }
                prepared_batch.requests = std::move(resumable_requests);
                if (prepared_batch.requests.empty()) {
                    record.state = RuntimeBackgroundTaskState::Completed;
                    record.finished_at_us = batch_it->second.finished_at_us == 0
                        ? now_us()
                        : batch_it->second.finished_at_us;
                    DeferredTaskUpdate update;
                    update.task = record;
                    update.batch = batch_it->second;
                    update.audit = DeferredAudit{
                        record.subject,
                        RuntimeSeverity::Info,
                        "background",
                        "resume_not_required",
                        "Archived background batch no longer needs resume",
                        {{"background_task_id", task_id.to_string()},
                         {"batch_id", record.batch_id.to_string()},
                         {"resume_mode",
                          restore_archived_batch
                              ? "archived_detached_runtime_batch"
                              : "queued_background_submission"},
                         {"actor", actor},
                         {"summary", summary}}};
                    deferred_updates.push_back(std::move(update));
                    continue;
                }
                if (!missing_model_labels.empty()) {
                    record.state = RuntimeBackgroundTaskState::Queued;
                    record.started_at_us = 0;
                    record.finished_at_us = 0;
                    record.runtime_batch_id = {};
                    record.last_error =
                        background_resume_batch_model_error(missing_model_labels);

                    batch_it->second.submission_state = RuntimeBackgroundTaskState::Queued;
                    batch_it->second.state = RuntimeBatchState::Queued;
                    batch_it->second.started_at_us = 0;
                    batch_it->second.finished_at_us = 0;
                    if (!restore_archived_batch) {
                        batch_it->second.completed_requests = 0;
                        batch_it->second.failed_requests = 0;
                        batch_it->second.progress = 0.0f;
                        batch_it->second.errors.clear();
                    }
                    DeferredTaskUpdate update;
                    update.task = record;
                    update.batch = batch_it->second;
                    update.audit = DeferredAudit{
                        record.subject,
                        RuntimeSeverity::Warning,
                        "background",
                        "resume_waiting_live_model",
                        record.last_error,
                        {{"background_task_id", task_id.to_string()},
                         {"batch_id", record.batch_id.to_string()},
                         {"missing_model_count",
                          std::to_string(missing_model_labels.size())},
                         {"resume_mode",
                          restore_archived_batch
                              ? "archived_detached_runtime_batch"
                              : "queued_background_submission"},
                         {"actor", actor},
                         {"summary", summary}}};
                    deferred_updates.push_back(std::move(update));
                    continue;
                }

                batch_it->second.submission_state = RuntimeBackgroundTaskState::Queued;
                batch_it->second.state = RuntimeBatchState::Queued;
                batch_it->second.started_at_us = 0;
                batch_it->second.finished_at_us = 0;
                if (!restore_archived_batch) {
                    batch_it->second.completed_requests = 0;
                    batch_it->second.failed_requests = 0;
                    batch_it->second.progress = 0.0f;
                    batch_it->second.errors.clear();
                }

                for (const auto& request : prepared_batch.requests) {
                    pending_executions_[request.plan.id] = request.context;
                }

                record.state = RuntimeBackgroundTaskState::Queued;
                record.started_at_us = 0;
                record.finished_at_us = 0;
                record.last_error.clear();
                record.runtime_batch_id = {};
                DeferredTaskUpdate update;
                update.task = record;
                update.batch = batch_it->second;
                update.audit = DeferredAudit{
                    record.subject,
                    RuntimeSeverity::Info,
                    "background",
                    "resumed",
                    restore_archived_batch
                        ? "Requeued archived in-flight background batch submission"
                        : "Queued background batch submission for resume",
                    {{"background_task_id", task_id.to_string()},
                     {"batch_id", record.batch_id.to_string()},
                     {"request_count", std::to_string(prepared_batch.requests.size())},
                     {"resume_mode",
                      restore_archived_batch
                          ? "archived_detached_runtime_batch"
                          : "queued_background_submission"},
                     {"actor", actor},
                     {"summary", summary}}};
                deferred_updates.push_back(std::move(update));
                batch_tasks.emplace_back(task_id, std::move(prepared_batch));
            }
        }
    }

    for (auto& [task_id, prepared] : workflow_tasks) {
        auto task = std::make_shared<automation::LambdaTask>(
            "ml.runtime.submit_workflow",
            [this, prepared = std::move(prepared)](CancelTokenPtr cancel) mutable -> Result<void> {
                auto result = submit_prepared_execution(std::move(prepared), std::move(cancel));
                if (!result.ok()) {
                    return result.error();
                }
                return {};
            });

        {
            std::lock_guard<std::mutex> lock(mutex_);
            background_task_handles_[task.get()] = task_id;
        }
        background_queue_.enqueue(task);
    }

    for (auto& [task_id, prepared] : batch_tasks) {
        auto task = std::make_shared<automation::LambdaTask>(
            "ml.runtime.submit_batch",
            [this, prepared = std::move(prepared)](CancelTokenPtr cancel) mutable -> Result<void> {
                auto result = submit_prepared_batch(std::move(prepared), std::move(cancel));
                if (!result.ok()) {
                    return result.error();
                }
                return {};
            });

        {
            std::lock_guard<std::mutex> lock(mutex_);
            background_task_handles_[task.get()] = task_id;
        }
        background_queue_.enqueue(task);
    }

    for (const auto& update : deferred_updates) {
        if (update.audit.has_value()) {
            emit_workspace_audit(update.audit->subject,
                                 update.audit->severity,
                                 update.audit->category,
                                 update.audit->action,
                                 update.audit->message,
                                 update.audit->attributes);
        }
        if (update.batch.has_value()) {
            batch_recorded.emit(*update.batch);
        }
        background_task_recorded.emit(update.task);
    }

    return {};
}

Result<void> RuntimeWorkspace::save_archive(const RuntimeWorkspaceArchivePaths& paths) const {
    HOLA_TRY(validate());
    HOLA_TRY(runtime_.save_workspace(paths.runtime_manifest_path, paths.tensor_store_path));

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", std::string(kArchiveSchemaVersion));

    std::vector<RuntimeModelObject> models;
    std::vector<RuntimeWorkflowObject> workflows;
    std::vector<RuntimeTensorObject> tensors;
    std::vector<RuntimeExecutionObject> executions;
    std::vector<RuntimeBatchObject> batches;
    std::vector<RuntimeRecoveryCase> recoveries;
    std::vector<RuntimeBackgroundTaskRecord> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
    std::vector<RuntimeModelRevisionRecord> model_revisions;
    std::vector<RuntimeWorkflowRevisionRecord> workflow_revisions;
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        workspace_id = workspace_id_;
        project_id = project_id_;
        project_name = project_name_;
        governance = governance_;
        models = snapshot_map_values(models_);
        workflows = snapshot_map_values(workflows_);
        tensors = snapshot_map_values(tensors_);
        executions = snapshot_map_values(executions_);
        batches = snapshot_map_values(batches_);
        recoveries = snapshot_map_values(recoveries_);
        background_tasks = snapshot_map_values(background_tasks_);
        audits = audits_;
        for (const auto& [_, records] : model_revisions_) {
            model_revisions.insert(model_revisions.end(), records.begin(), records.end());
        }
        for (const auto& [_, records] : workflow_revisions_) {
            workflow_revisions.insert(workflow_revisions.end(), records.begin(), records.end());
        }
    }

    sort_by_id(models);
    sort_by_id(workflows);
    sort_by_id(tensors);
    sort_by_id(executions);
    sort_by_id(batches);
    sort_by_id(recoveries);
    sort_by_id(background_tasks);
    std::sort(audits.begin(), audits.end(), [](const auto& a, const auto& b) {
        if (a.timestamp_us != b.timestamp_us) {
            return a.timestamp_us < b.timestamp_us;
        }
        return a.id.to_string() < b.id.to_string();
    });

    writer.write("workspace_id", id_to_string(workspace_id));
    writer.write("project_id", id_to_string(project_id));
    writer.write("project_name", project_name);
    writer.key("governance");
    write_governance_rules(writer, governance);

    writer.key("models");
    writer.begin_array();
    for (const auto& object : models) {
        write_model_object(writer, object);
    }
    writer.end_array();

    writer.key("model_revisions");
    writer.begin_array();
    for (const auto& record : model_revisions) {
        write_model_revision_record(writer, record);
    }
    writer.end_array();

    writer.key("workflows");
    writer.begin_array();
    for (const auto& object : workflows) {
        write_workflow_object(writer, object);
    }
    writer.end_array();

    writer.key("workflow_revisions");
    writer.begin_array();
    for (const auto& record : workflow_revisions) {
        write_workflow_revision_record(writer, record);
    }
    writer.end_array();

    writer.key("tensors");
    writer.begin_array();
    for (const auto& object : tensors) {
        write_tensor_object(writer, object);
    }
    writer.end_array();

    writer.key("executions");
    writer.begin_array();
    for (const auto& object : executions) {
        write_execution_object(writer, object);
    }
    writer.end_array();

    writer.key("batches");
    writer.begin_array();
    for (const auto& object : batches) {
        write_batch_object(writer, object);
    }
    writer.end_array();

    writer.key("recoveries");
    writer.begin_array();
    for (const auto& object : recoveries) {
        write_recovery_case(writer, object);
    }
    writer.end_array();

    writer.key("background_tasks");
    writer.begin_array();
    for (const auto& record : background_tasks) {
        write_background_task_record(writer, record);
    }
    writer.end_array();

    writer.key("audits");
    writer.begin_array();
    for (const auto& record : audits) {
        write_workspace_audit_record(writer, record);
    }
    writer.end_array();

    writer.end_object();
    return io::write_text_file(paths.workspace_manifest_path, writer.to_string());
}

Result<void> RuntimeWorkspace::load_archive(const RuntimeWorkspaceArchivePaths& paths) {
    auto manifest = io::read_text_file(paths.workspace_manifest_path);
    if (!manifest.ok()) {
        return manifest.error();
    }

    JsonReader reader(manifest.value());
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("Runtime workspace archive must begin with an object",
                                   std::string(kArchiveDomain));
    }

    RuntimeWorkspaceId loaded_workspace_id;
    ProjectId loaded_project_id;
    std::string loaded_project_name;
    RuntimeGovernanceRules loaded_governance;
    std::unordered_map<RuntimeModelId, RuntimeModelObject, TypedIdHash<ModelArtifactIdTag>> loaded_models;
    std::unordered_map<RuntimeModelId, std::vector<RuntimeModelRevisionRecord>, TypedIdHash<ModelArtifactIdTag>>
        loaded_model_revisions;
    std::unordered_map<RuntimeWorkflowId, RuntimeWorkflowObject, TypedIdHash<RuntimeWorkflowIdTag>> loaded_workflows;
    std::unordered_map<RuntimeWorkflowId, std::vector<RuntimeWorkflowRevisionRecord>, TypedIdHash<RuntimeWorkflowIdTag>>
        loaded_workflow_revisions;
    std::unordered_map<RuntimeTensorId, RuntimeTensorObject, TypedIdHash<TensorArtifactIdTag>> loaded_tensors;
    std::unordered_map<RuntimeExecutionObjectId, RuntimeExecutionObject, TypedIdHash<RuntimeExecutionIdTag>>
        loaded_executions;
    std::unordered_map<RuntimeBatchRecordId, RuntimeBatchObject, TypedIdHash<RuntimeBatchRecordIdTag>>
        loaded_batches;
    std::unordered_map<RuntimeRecoveryCaseId, RuntimeRecoveryCase, TypedIdHash<RuntimeRecoveryIdTag>>
        loaded_recoveries;
    std::unordered_map<RuntimeBackgroundTaskId, RuntimeBackgroundTaskRecord, TypedIdHash<RuntimeBackgroundTaskIdTag>>
        loaded_background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> loaded_audits;

    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected workspace archive key", std::string(kArchiveDomain));
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "schema_version" && token == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value());
            if (!parsed.ok()) return parsed.error();
        } else if (key == "workspace_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<RuntimeWorkspaceId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            loaded_workspace_id = parsed.value();
        } else if (key == "project_id" && token == Token::String) {
            auto parsed = parse_typed_id_or_nil<ProjectId>(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            loaded_project_id = parsed.value();
        } else if (key == "project_name" && token == Token::String) {
            loaded_project_name = std::string(reader.string_value());
        } else if (key == "governance" && token == Token::ObjectBegin) {
            auto parsed = parse_governance_rules(reader);
            if (!parsed.ok()) return parsed.error();
            loaded_governance = parsed.value();
        } else if (key == "models" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeModelObject", std::string(kArchiveDomain));
                }
                auto parsed = parse_model_object(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_models.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "model_revisions" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeModelRevisionRecord", std::string(kArchiveDomain));
                }
                auto parsed = parse_model_revision_record(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_model_revisions[parsed.value().model_id].push_back(std::move(parsed.value()));
            }
        } else if (key == "workflows" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeWorkflowObject", std::string(kArchiveDomain));
                }
                auto parsed = parse_workflow_object(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_workflows.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "workflow_revisions" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeWorkflowRevisionRecord", std::string(kArchiveDomain));
                }
                auto parsed = parse_workflow_revision_record(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_workflow_revisions[parsed.value().workflow_id].push_back(std::move(parsed.value()));
            }
        } else if (key == "tensors" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeTensorObject", std::string(kArchiveDomain));
                }
                auto parsed = parse_tensor_object(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_tensors.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "executions" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeExecutionObject", std::string(kArchiveDomain));
                }
                auto parsed = parse_execution_object(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_executions.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "batches" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeBatchObject", std::string(kArchiveDomain));
                }
                auto parsed = parse_batch_object(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_batches.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "recoveries" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeRecoveryCase", std::string(kArchiveDomain));
                }
                auto parsed = parse_recovery_case(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_recoveries.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "background_tasks" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeBackgroundTaskRecord", std::string(kArchiveDomain));
                }
                auto parsed = parse_background_task_record(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_background_tasks.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "audits" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected RuntimeWorkspaceAuditRecord", std::string(kArchiveDomain));
                }
                auto parsed = parse_workspace_audit_record(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_audits.push_back(std::move(parsed.value()));
            }
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip workspace archive field",
                                       std::string(kArchiveDomain));
        }
    }

    HOLA_TRY(runtime_.load_workspace(paths.runtime_manifest_path, paths.tensor_store_path));

    for (auto& [id, object] : loaded_models) {
        if (const auto* runtime_model = runtime_.find_model(id)) {
            object.artifact = *runtime_model;
        }
    }
    for (auto& [id, object] : loaded_tensors) {
        if (const auto* runtime_tensor = runtime_.find_tensor(id)) {
            object.artifact = *runtime_tensor;
        }
    }

    std::unordered_map<std::string, RuntimeModelId> loaded_runtime_name_index;
    for (const auto& [id, object] : loaded_models) {
        loaded_runtime_name_index.insert_or_assign(object.artifact.runtime_name, id);
    }

    std::unordered_map<std::string, RuntimeWorkflowId> loaded_workflow_name_index;
    for (const auto& [id, object] : loaded_workflows) {
        loaded_workflow_name_index.insert_or_assign(object.name, id);
    }

    std::unordered_map<RuntimeBatchId, RuntimeBatchRecordId, TypedIdHash<RuntimeBatchIdTag>>
        loaded_runtime_batch_index;
    for (const auto& [id, batch] : loaded_batches) {
        if (!batch.runtime_batch_id.is_nil()) {
            loaded_runtime_batch_index.insert_or_assign(batch.runtime_batch_id, id);
        }
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        workspace_id_ = loaded_workspace_id.is_nil() ? RuntimeWorkspaceId::generate() : loaded_workspace_id;
        project_id_ = loaded_project_id;
        project_name_ = loaded_project_name;
        governance_ = loaded_governance;
        models_ = std::move(loaded_models);
        model_revisions_ = std::move(loaded_model_revisions);
        runtime_name_index_ = std::move(loaded_runtime_name_index);
        workflows_ = std::move(loaded_workflows);
        workflow_revisions_ = std::move(loaded_workflow_revisions);
        workflow_name_index_ = std::move(loaded_workflow_name_index);
        tensors_ = std::move(loaded_tensors);
        executions_ = std::move(loaded_executions);
        batches_ = std::move(loaded_batches);
        runtime_batch_index_ = std::move(loaded_runtime_batch_index);
        recoveries_ = std::move(loaded_recoveries);
        background_tasks_ = std::move(loaded_background_tasks);
        audits_ = std::move(loaded_audits);
        pending_executions_.clear();
        background_task_handles_.clear();
        rebuild_bridge_bindings_locked();
    }

    background_queue_.clear();
    auto restore = restore_queued_background_tasks({}, {}, true);
    if (!restore.ok()) {
        clear();
        return restore.error().with_context("runtime workspace archive");
    }

    auto validation = validate();
    if (!validation.ok()) {
        clear();
        return validation.error().with_context("runtime workspace archive");
    }
    return {};
}

Result<void> RuntimeWorkspace::export_workspace_audit_log(std::string_view path) const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", std::string(kArchiveSchemaVersion));
    writer.key("audits");
    writer.begin_array();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& record : audits_) {
            write_workspace_audit_record(writer, record);
        }
    }
    writer.end_array();
    writer.end_object();
    return io::write_text_file(path, writer.to_string());
}

std::vector<RuntimeBridgeBindingView> RuntimeWorkspace::bridge_bindings() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return bridge_bindings_;
}

std::vector<RuntimeWorkspaceObjectHandle> RuntimeWorkspace::find_bridge_subjects(
    const StableId& object_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = bridge_object_index_.find(object_id);
    return it == bridge_object_index_.end() ? std::vector<RuntimeWorkspaceObjectHandle>{}
                                            : it->second;
}

std::vector<RuntimeWorkspaceObjectHandle> RuntimeWorkspace::find_bridge_subjects(
    std::string_view external_key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = bridge_external_index_.find(std::string(external_key));
    return it == bridge_external_index_.end() ? std::vector<RuntimeWorkspaceObjectHandle>{}
                                              : it->second;
}

} // namespace hola::ml
