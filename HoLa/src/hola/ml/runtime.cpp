#include "hola/ml/runtime.h"

#include "hola/core/logger.h"
#include "hola/diag/metrics.h"
#include "hola/diag/trace.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <utility>

namespace hola::ml {
namespace {

using Token = JsonReader::Token;

constexpr std::string_view kManifestVersion = "1.0.0";

i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

u64 fnv1a_append(u64 hash, const void* data, size_t size) {
    auto* bytes = static_cast<const u8*>(data);
    for (size_t i = 0; i < size; ++i) {
        hash ^= static_cast<u64>(bytes[i]);
        hash *= 1099511628211ull;
    }
    return hash;
}

u64 fnv1a_string(u64 hash, std::string_view text) {
    return fnv1a_append(hash, text.data(), text.size());
}

std::string hex_u64(u64 value) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out(16, '0');
    for (i32 i = 15; i >= 0; --i) {
        out[static_cast<size_t>(i)] = kDigits[value & 0x0f];
        value >>= 4;
    }
    return out;
}

std::string tensor_checksum(const Tensor& tensor) {
    u64 hash = 1469598103934665603ull;
    for (i32 dim : tensor.shape()) {
        hash = fnv1a_append(hash, &dim, sizeof(dim));
    }
    auto dtype = static_cast<u32>(tensor.dtype());
    hash = fnv1a_append(hash, &dtype, sizeof(dtype));
    hash = fnv1a_append(hash, tensor.data(), static_cast<size_t>(tensor.byte_size()));
    return hex_u64(hash);
}

std::string model_checksum(const ModelArtifact& artifact, const TensorStore* weights) {
    u64 hash = 1469598103934665603ull;
    hash = fnv1a_string(hash, artifact.runtime_name);
    hash = fnv1a_string(hash, artifact.info.name);
    hash = fnv1a_string(hash, artifact.info.version);
    hash = fnv1a_string(hash, artifact.info.format);
    for (const auto& name : artifact.info.input_names) {
        hash = fnv1a_string(hash, name);
    }
    for (const auto& name : artifact.info.output_names) {
        hash = fnv1a_string(hash, name);
    }
    if (weights) {
        auto names = weights->names();
        std::sort(names.begin(), names.end());
        for (const auto& name : names) {
            hash = fnv1a_string(hash, name);
            if (const auto* tensor = weights->get(name)) {
                hash = fnv1a_string(hash, tensor_checksum(*tensor));
            }
        }
    }
    return hex_u64(hash);
}

TensorArtifactDescriptor describe_tensor(std::string name, const Tensor& tensor) {
    TensorArtifactDescriptor descriptor;
    descriptor.name = std::move(name);
    descriptor.shape = tensor.shape();
    descriptor.dtype = tensor.dtype();
    descriptor.element_count = tensor.numel();
    descriptor.byte_size = tensor.byte_size();
    descriptor.checksum = tensor_checksum(tensor);
    return descriptor;
}

std::string describe_shape(const std::vector<i32>& shape) {
    std::ostringstream stream;
    stream << "[";
    for (size_t i = 0; i < shape.size(); ++i) {
        if (i > 0) {
            stream << ",";
        }
        stream << shape[i];
    }
    stream << "]";
    return stream.str();
}

bool shape_matches_contract(const std::vector<i32>& expected,
                            const std::vector<i32>& actual) {
    if (expected.empty()) {
        return true;
    }
    if (expected.size() != actual.size()) {
        return false;
    }
    for (size_t i = 0; i < expected.size(); ++i) {
        if (expected[i] > 0 && actual[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

std::string runtime_label(const ModelArtifact& artifact) {
    if (!artifact.runtime_name.empty()) {
        return artifact.runtime_name;
    }
    if (!artifact.info.name.empty()) {
        return artifact.info.name;
    }
    return artifact.id.to_string();
}

Result<void> validate_named_shape_contract(std::string_view kind,
                                           std::string_view name,
                                           const Tensor& tensor,
                                           const std::vector<i32>& expected_shape) {
    if (shape_matches_contract(expected_shape, tensor.shape())) {
        return {};
    }
    return Status::failed_precondition(
        std::string("Runtime ") + std::string(kind) + " '" + std::string(name) +
            "' shape " + describe_shape(tensor.shape()) +
            " does not satisfy contract " + describe_shape(expected_shape),
        "ml");
}

Result<void> validate_model_inputs(const ModelArtifact& artifact,
                                   const std::unordered_map<std::string, Tensor>& inputs) {
    if (!artifact.info.input_names.empty()) {
        for (const auto& input_name : artifact.info.input_names) {
            const auto input_it = inputs.find(input_name);
            if (input_it == inputs.end()) {
                return Status::invalid_argument(
                    "Missing required input '" + input_name + "' for model '" +
                        runtime_label(artifact) + "'",
                    "ml");
            }

            const auto shape_it = artifact.info.input_shapes.find(input_name);
            if (shape_it != artifact.info.input_shapes.end()) {
                HOLA_TRY(validate_named_shape_contract(
                    "input",
                    input_name,
                    input_it->second,
                    shape_it->second));
            }
        }

        for (const auto& [input_name, tensor] : inputs) {
            const auto expected_it =
                std::find(artifact.info.input_names.begin(),
                          artifact.info.input_names.end(),
                          input_name);
            if (expected_it == artifact.info.input_names.end()) {
                return Status::invalid_argument(
                    "Unexpected input '" + input_name + "' for model '" +
                        runtime_label(artifact) + "'",
                    "ml");
            }

            const auto shape_it = artifact.info.input_shapes.find(input_name);
            if (shape_it != artifact.info.input_shapes.end()) {
                HOLA_TRY(validate_named_shape_contract(
                    "input",
                    input_name,
                    tensor,
                    shape_it->second));
            }
        }
        return {};
    }

    for (const auto& [input_name, tensor] : inputs) {
        const auto shape_it = artifact.info.input_shapes.find(input_name);
        if (shape_it != artifact.info.input_shapes.end()) {
            HOLA_TRY(validate_named_shape_contract(
                "input",
                input_name,
                tensor,
                shape_it->second));
        }
    }

    return {};
}

Result<void> validate_model_outputs(const RuntimeExecutionPlan& plan,
                                    const std::unordered_map<std::string, Tensor>& outputs) {
    if (plan.expected_outputs.empty()) {
        return {};
    }

    for (const auto& expected : plan.expected_outputs) {
        const auto output_it = outputs.find(expected.name);
        if (output_it == outputs.end()) {
            if (expected.optional) {
                continue;
            }
            return Status::failed_precondition(
                "Missing required output '" + expected.name + "' for model '" +
                    plan.model_name + "'",
                "ml");
        }

        if (!expected.descriptor.shape.empty()) {
            HOLA_TRY(validate_named_shape_contract(
                "output",
                expected.name,
                output_it->second,
                expected.descriptor.shape));
        }
    }

    for (const auto& [output_name, _] : outputs) {
        const auto expected_it =
            std::find_if(plan.expected_outputs.begin(),
                         plan.expected_outputs.end(),
                         [&output_name](const RuntimeTensorBinding& binding) {
                             return binding.name == output_name;
                         });
        if (expected_it == plan.expected_outputs.end()) {
            return Status::failed_precondition(
                "Unexpected output '" + output_name + "' for model '" +
                    plan.model_name + "'",
                "ml");
        }
    }

    return {};
}

void hydrate_tensor_descriptor(TensorArtifactDescriptor& descriptor,
                               const Tensor& tensor) {
    if (descriptor.shape.empty()) {
        descriptor.shape = tensor.shape();
    }
    if (descriptor.element_count <= 0) {
        descriptor.element_count = tensor.numel();
    }
    if (descriptor.byte_size <= 0) {
        descriptor.byte_size = tensor.byte_size();
    }
    if (descriptor.layout.empty()) {
        descriptor.layout = "contiguous";
    }
    if (descriptor.checksum.empty()) {
        descriptor.checksum = tensor_checksum(tensor);
    }
}

Result<void> validate_tensor_artifact_integrity(const TensorArtifact& artifact) {
    const auto actual = describe_tensor(artifact.descriptor.name, artifact.tensor);

    if (artifact.descriptor.dtype != actual.dtype) {
        return Status::data_loss(
            "Tensor artifact '" + artifact.id.to_string() +
                "' descriptor dtype does not match payload",
            "ml");
    }
    if (artifact.descriptor.shape != actual.shape) {
        return Status::data_loss(
            "Tensor artifact '" + artifact.id.to_string() +
                "' descriptor shape does not match payload",
            "ml");
    }
    if (artifact.descriptor.element_count != actual.element_count) {
        return Status::data_loss(
            "Tensor artifact '" + artifact.id.to_string() +
                "' descriptor element_count does not match payload",
            "ml");
    }
    if (artifact.descriptor.byte_size != actual.byte_size) {
        return Status::data_loss(
            "Tensor artifact '" + artifact.id.to_string() +
                "' descriptor byte_size does not match payload",
            "ml");
    }
    if (artifact.descriptor.checksum != actual.checksum) {
        return Status::data_loss(
            "Tensor artifact '" + artifact.id.to_string() +
                "' descriptor checksum does not match payload",
            "ml");
    }
    return {};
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

TensorArtifact make_tensor_artifact(std::string name,
                                    const Tensor& tensor,
                                    TensorArtifactRole role,
                                    TensorArtifactId parent_id) {
    TensorArtifact artifact;
    artifact.id = TensorArtifactId::generate();
    artifact.parent_id = parent_id;
    artifact.role = role;
    artifact.descriptor = describe_tensor(std::move(name), tensor);
    artifact.tensor = tensor.clone();
    artifact.created_at_us = now_us();
    return artifact;
}

RuntimeTensorBinding make_binding(const TensorArtifact& artifact, bool optional = false) {
    RuntimeTensorBinding binding;
    binding.name = artifact.descriptor.name;
    binding.tensor_id = artifact.id;
    binding.role = artifact.role;
    binding.descriptor = artifact.descriptor;
    binding.optional = optional;
    return binding;
}

void write_string_map(JsonWriter& w, const std::unordered_map<std::string, std::string>& values) {
    w.begin_object();
    std::vector<std::pair<std::string, std::string>> ordered(values.begin(), values.end());
    std::sort(ordered.begin(), ordered.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [key, value] : ordered) {
        w.write(key, value);
    }
    w.end_object();
}

void write_string_array(JsonWriter& w, const std::vector<std::string>& values) {
    w.begin_array();
    for (const auto& value : values) {
        w.value_string(value);
    }
    w.end_array();
}

void write_shape_array(JsonWriter& w, const std::vector<i32>& values) {
    w.begin_array();
    for (i32 value : values) {
        w.value_i64(value);
    }
    w.end_array();
}

template <typename Id>
void write_id_array(JsonWriter& w, const std::vector<Id>& values) {
    w.begin_array();
    for (const auto& value : values) {
        w.value_string(value.to_string());
    }
    w.end_array();
}

std::vector<std::string> sorted_map_keys(
    const std::unordered_map<std::string, std::vector<i32>>& values) {
    std::vector<std::string> keys;
    keys.reserve(values.size());
    for (const auto& [key, _] : values) {
        keys.push_back(key);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

bool skip_unknown(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return true;
}

Result<std::unordered_map<std::string, std::string>> parse_string_map(JsonReader& reader) {
    std::unordered_map<std::string, std::string> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected object key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (token == Token::String) {
            result.insert_or_assign(std::move(key), std::string(reader.string_value()));
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip nested value", "ml");
        }
    }
    return result;
}

Result<std::vector<std::string>> parse_string_array(JsonReader& reader) {
    std::vector<std::string> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("Expected string array item", "ml");
        }
        result.emplace_back(reader.string_value());
    }
    return result;
}

Result<std::vector<i32>> parse_i32_array(JsonReader& reader) {
    std::vector<i32> result;
    while (true) {
        auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::Number) {
            return Status::parse_error("Expected numeric array item", "ml");
        }
        result.push_back(static_cast<i32>(reader.integer_value()));
    }
    return result;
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
            return Status::parse_error("Expected id array item", "ml");
        }
        auto parsed = Id::parse(reader.string_value());
        if (!parsed.ok()) {
            return parsed.error();
        }
        result.push_back(parsed.value());
    }
    return result;
}

Result<SemanticVersion> parse_semantic_version(std::string_view text) {
    auto parsed = SemanticVersion::parse(text, "ml");
    if (!parsed.ok()) {
        return parsed.error();
    }
    return parsed.value();
}

Result<ModelInfo> parse_model_info(JsonReader& reader) {
    ModelInfo info;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("Expected ModelInfo key", "ml");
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
                    return Status::parse_error("Expected input_shapes key", "ml");
                }
                std::string shape_name(reader.string_value());
                token = reader.next();
                if (token != Token::ArrayBegin) {
                    return Status::parse_error("Expected shape array", "ml");
                }
                auto parsed = parse_i32_array(reader);
                if (!parsed.ok()) return parsed.error();
                info.input_shapes.insert_or_assign(std::move(shape_name), std::move(parsed.value()));
            }
        } else if (key == "output_shapes" && token == Token::ObjectBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ObjectEnd) break;
                if (token != Token::Key) {
                    return Status::parse_error("Expected output_shapes key", "ml");
                }
                std::string shape_name(reader.string_value());
                token = reader.next();
                if (token != Token::ArrayBegin) {
                    return Status::parse_error("Expected shape array", "ml");
                }
                auto parsed = parse_i32_array(reader);
                if (!parsed.ok()) return parsed.error();
                info.output_shapes.insert_or_assign(std::move(shape_name), std::move(parsed.value()));
            }
        } else if (key == "parameter_count" && token == Token::Number) {
            info.parameter_count = reader.integer_value();
        } else if (key == "model_size_bytes" && token == Token::Number) {
            info.model_size_bytes = reader.integer_value();
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip ModelInfo field", "ml");
        }
    }
    return info;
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
    for (const auto& key : sorted_map_keys(info.input_shapes)) {
        writer.key(key);
        write_shape_array(writer, info.input_shapes.at(key));
    }
    writer.end_object();
    writer.key("output_shapes");
    writer.begin_object();
    for (const auto& key : sorted_map_keys(info.output_shapes)) {
        writer.key(key);
        write_shape_array(writer, info.output_shapes.at(key));
    }
    writer.end_object();
    writer.write("parameter_count", info.parameter_count);
    writer.write("model_size_bytes", info.model_size_bytes);
    writer.end_object();
}

Result<TensorArtifactDescriptor> parse_tensor_descriptor(JsonReader& reader) {
    TensorArtifactDescriptor descriptor;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected TensorArtifactDescriptor key", "ml");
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
            return Status::parse_error("Failed to skip tensor descriptor field", "ml");
        }
    }
    return descriptor;
}

void write_tensor_descriptor(JsonWriter& writer, const TensorArtifactDescriptor& descriptor) {
    writer.begin_object();
    writer.write("name", descriptor.name);
    writer.key("shape");
    write_shape_array(writer, descriptor.shape);
    writer.write("dtype", static_cast<i64>(descriptor.dtype));
    writer.write("element_count", descriptor.element_count);
    writer.write("byte_size", descriptor.byte_size);
    writer.write("layout", descriptor.layout);
    writer.write("checksum", descriptor.checksum);
    writer.end_object();
}

Result<RuntimeTensorBinding> parse_tensor_binding(JsonReader& reader) {
    RuntimeTensorBinding binding;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeTensorBinding key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "name" && token == Token::String) {
            binding.name = std::string(reader.string_value());
        } else if (key == "tensor_id" && token == Token::String) {
            auto parsed = TensorArtifactId::parse(reader.string_value());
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
            return Status::parse_error("Failed to skip tensor binding field", "ml");
        }
    }
    return binding;
}

void write_tensor_binding(JsonWriter& writer, const RuntimeTensorBinding& binding) {
    writer.begin_object();
    writer.write("name", binding.name);
    writer.write("tensor_id", binding.tensor_id.to_string());
    writer.write("role", static_cast<i64>(binding.role));
    writer.key("descriptor");
    write_tensor_descriptor(writer, binding.descriptor);
    writer.write("optional", binding.optional);
    writer.end_object();
}

Result<RuntimeRecoveryAction> parse_recovery_action(JsonReader& reader) {
    RuntimeRecoveryAction action;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeRecoveryAction key", "ml");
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
            return Status::parse_error("Failed to skip recovery action field", "ml");
        }
    }
    return action;
}

void write_recovery_action(JsonWriter& writer, const RuntimeRecoveryAction& action) {
    writer.begin_object();
    writer.write("action", action.action);
    writer.write("reason", action.reason);
    writer.key("attributes");
    write_string_map(writer, action.attributes);
    writer.end_object();
}

Result<RuntimeRecoveryRecord> parse_recovery_record(JsonReader& reader) {
    RuntimeRecoveryRecord record;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeRecoveryRecord key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = RuntimeRecoveryId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.id = parsed.value();
        } else if (key == "execution_id" && token == Token::String) {
            auto parsed = RuntimeExecutionId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.execution_id = parsed.value();
        } else if (key == "state" && token == Token::Number) {
            record.state = static_cast<RuntimeRecoveryState>(reader.integer_value());
        } else if (key == "reason" && token == Token::String) {
            record.reason = std::string(reader.string_value());
        } else if (key == "created_at_us" && token == Token::Number) {
            record.created_at_us = reader.integer_value();
        } else if (key == "applied_at_us" && token == Token::Number) {
            record.applied_at_us = reader.integer_value();
        } else if (key == "last_status_code" && token == Token::Number) {
            record.last_status_code = static_cast<StatusCode>(reader.integer_value());
        } else if (key == "last_error" && token == Token::String) {
            record.last_error = std::string(reader.string_value());
        } else if (key == "actions" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected recovery action object", "ml");
                }
                auto parsed = parse_recovery_action(reader);
                if (!parsed.ok()) return parsed.error();
                record.actions.push_back(std::move(parsed.value()));
            }
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip recovery record field", "ml");
        }
    }
    return record;
}

void write_recovery_record(JsonWriter& writer, const RuntimeRecoveryRecord& record) {
    writer.begin_object();
    writer.write("id", record.id.to_string());
    writer.write("execution_id", record.execution_id.to_string());
    writer.write("state", static_cast<i64>(record.state));
    writer.write("reason", record.reason);
    writer.write("created_at_us", record.created_at_us);
    writer.write("applied_at_us", record.applied_at_us);
    writer.write("last_status_code", static_cast<i64>(record.last_status_code));
    writer.write("last_error", record.last_error);
    writer.key("actions");
    writer.begin_array();
    for (const auto& action : record.actions) {
        write_recovery_action(writer, action);
    }
    writer.end_array();
    writer.end_object();
}

Result<TensorArtifact> parse_tensor_artifact(JsonReader& reader, const TensorStore& store) {
    TensorArtifact artifact;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected TensorArtifact key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = TensorArtifactId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            artifact.id = parsed.value();
        } else if (key == "schema_version" && token == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            artifact.schema_version = parsed.value();
        } else if (key == "parent_id" && token == Token::String) {
            auto parsed = TensorArtifactId::parse(reader.string_value());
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
            return Status::parse_error("Failed to skip tensor artifact field", "ml");
        }
    }
    if (artifact.id.is_nil()) {
        return Status::parse_error("TensorArtifact is missing id", "ml");
    }
    if (const auto* tensor = store.get(artifact.id.to_string())) {
        artifact.tensor = tensor->clone();
        if (artifact.descriptor.name.empty()) {
            artifact.descriptor = describe_tensor({}, artifact.tensor);
        }
        hydrate_tensor_descriptor(artifact.descriptor, artifact.tensor);
        HOLA_TRY(validate_tensor_artifact_integrity(artifact));
    } else {
        return Status::data_loss("Tensor payload missing for artifact " + artifact.id.to_string(), "ml");
    }
    return artifact;
}

void write_tensor_artifact(JsonWriter& writer, const TensorArtifact& artifact) {
    writer.begin_object();
    writer.write("id", artifact.id.to_string());
    writer.write("schema_version", artifact.schema_version.to_string());
    writer.write("parent_id", artifact.parent_id.to_string());
    writer.write("role", static_cast<i64>(artifact.role));
    writer.key("descriptor");
    write_tensor_descriptor(writer, artifact.descriptor);
    writer.write("created_at_us", artifact.created_at_us);
    writer.key("metadata");
    write_string_map(writer, artifact.metadata);
    writer.end_object();
}

Result<ModelArtifact> parse_model_artifact(JsonReader& reader) {
    ModelArtifact artifact;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected ModelArtifact key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = ModelArtifactId::parse(reader.string_value());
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
            return Status::parse_error("Failed to skip model artifact field", "ml");
        }
    }
    return artifact;
}

void write_model_artifact(JsonWriter& writer, const ModelArtifact& artifact) {
    writer.begin_object();
    writer.write("id", artifact.id.to_string());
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

Result<RuntimeAuditEntry> parse_audit_entry(JsonReader& reader) {
    RuntimeAuditEntry entry;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeAuditEntry key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = RuntimeAuditId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            entry.id = parsed.value();
        } else if (key == "execution_id" && token == Token::String) {
            auto parsed = RuntimeExecutionId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            entry.execution_id = parsed.value();
        } else if (key == "severity" && token == Token::Number) {
            entry.severity = static_cast<RuntimeSeverity>(reader.integer_value());
        } else if (key == "category" && token == Token::String) {
            entry.category = std::string(reader.string_value());
        } else if (key == "action" && token == Token::String) {
            entry.action = std::string(reader.string_value());
        } else if (key == "message" && token == Token::String) {
            entry.message = std::string(reader.string_value());
        } else if (key == "timestamp_us" && token == Token::Number) {
            entry.timestamp_us = reader.integer_value();
        } else if (key == "attributes" && token == Token::ObjectBegin) {
            auto parsed = parse_string_map(reader);
            if (!parsed.ok()) return parsed.error();
            entry.attributes = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip audit entry field", "ml");
        }
    }
    return entry;
}

void write_audit_entry(JsonWriter& writer, const RuntimeAuditEntry& entry) {
    writer.begin_object();
    writer.write("id", entry.id.to_string());
    writer.write("execution_id", entry.execution_id.to_string());
    writer.write("severity", static_cast<i64>(entry.severity));
    writer.write("category", entry.category);
    writer.write("action", entry.action);
    writer.write("message", entry.message);
    writer.write("timestamp_us", entry.timestamp_us);
    writer.key("attributes");
    write_string_map(writer, entry.attributes);
    writer.end_object();
}

Result<RuntimeExecutionRecord> parse_execution_record(JsonReader& reader) {
    RuntimeExecutionRecord record;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeExecutionRecord key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = RuntimeExecutionId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.id = parsed.value();
        } else if (key == "model_id" && token == Token::String) {
            auto parsed = ModelArtifactId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.model_id = parsed.value();
        } else if (key == "state" && token == Token::Number) {
            record.state = static_cast<RuntimeExecutionState>(reader.integer_value());
        } else if (key == "created_at_us" && token == Token::Number) {
            record.created_at_us = reader.integer_value();
        } else if (key == "started_at_us" && token == Token::Number) {
            record.started_at_us = reader.integer_value();
        } else if (key == "finished_at_us" && token == Token::Number) {
            record.finished_at_us = reader.integer_value();
        } else if (key == "inference_time_ms" && token == Token::Number) {
            record.inference_time_ms = reader.number_value();
        } else if (key == "inputs" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected input binding object", "ml");
                }
                auto parsed = parse_tensor_binding(reader);
                if (!parsed.ok()) return parsed.error();
                record.inputs.push_back(std::move(parsed.value()));
            }
        } else if (key == "outputs" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected output binding object", "ml");
                }
                auto parsed = parse_tensor_binding(reader);
                if (!parsed.ok()) return parsed.error();
                record.outputs.push_back(std::move(parsed.value()));
            }
        } else if (key == "audit_ids" && token == Token::ArrayBegin) {
            auto parsed = parse_id_array<RuntimeAuditId>(reader);
            if (!parsed.ok()) return parsed.error();
            record.audit_ids = std::move(parsed.value());
        } else if (key == "recovery_id" && token == Token::String) {
            auto parsed = RuntimeRecoveryId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            record.recovery_id = parsed.value();
        } else if (key == "status_code" && token == Token::Number) {
            record.status_code = static_cast<StatusCode>(reader.integer_value());
        } else if (key == "error_message" && token == Token::String) {
            record.error_message = std::string(reader.string_value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip execution record field", "ml");
        }
    }
    return record;
}

void write_execution_record(JsonWriter& writer, const RuntimeExecutionRecord& record) {
    writer.begin_object();
    writer.write("id", record.id.to_string());
    writer.write("model_id", record.model_id.to_string());
    writer.write("state", static_cast<i64>(record.state));
    writer.write("created_at_us", record.created_at_us);
    writer.write("started_at_us", record.started_at_us);
    writer.write("finished_at_us", record.finished_at_us);
    writer.write("inference_time_ms", record.inference_time_ms);
    writer.key("inputs");
    writer.begin_array();
    for (const auto& binding : record.inputs) {
        write_tensor_binding(writer, binding);
    }
    writer.end_array();
    writer.key("outputs");
    writer.begin_array();
    for (const auto& binding : record.outputs) {
        write_tensor_binding(writer, binding);
    }
    writer.end_array();
    writer.key("audit_ids");
    write_id_array(writer, record.audit_ids);
    writer.write("recovery_id", record.recovery_id.to_string());
    writer.write("status_code", static_cast<i64>(record.status_code));
    writer.write("error_message", record.error_message);
    writer.end_object();
}

Result<RuntimeBatchJob> parse_batch_job(JsonReader& reader) {
    RuntimeBatchJob job;
    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected RuntimeBatchJob key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "id" && token == Token::String) {
            auto parsed = RuntimeBatchId::parse(reader.string_value());
            if (!parsed.ok()) return parsed.error();
            job.id = parsed.value();
        } else if (key == "name" && token == Token::String) {
            job.name = std::string(reader.string_value());
        } else if (key == "state" && token == Token::Number) {
            job.state = static_cast<RuntimeBatchState>(reader.integer_value());
        } else if (key == "created_at_us" && token == Token::Number) {
            job.created_at_us = reader.integer_value();
        } else if (key == "started_at_us" && token == Token::Number) {
            job.started_at_us = reader.integer_value();
        } else if (key == "finished_at_us" && token == Token::Number) {
            job.finished_at_us = reader.integer_value();
        } else if (key == "total_plans" && token == Token::Number) {
            job.total_plans = static_cast<i32>(reader.integer_value());
        } else if (key == "completed_plans" && token == Token::Number) {
            job.completed_plans = static_cast<i32>(reader.integer_value());
        } else if (key == "failed_plans" && token == Token::Number) {
            job.failed_plans = static_cast<i32>(reader.integer_value());
        } else if (key == "progress" && token == Token::Number) {
            job.progress = static_cast<f32>(reader.number_value());
        } else if (key == "execution_ids" && token == Token::ArrayBegin) {
            auto parsed = parse_id_array<RuntimeExecutionId>(reader);
            if (!parsed.ok()) return parsed.error();
            job.execution_ids = std::move(parsed.value());
        } else if (key == "errors" && token == Token::ArrayBegin) {
            auto parsed = parse_string_array(reader);
            if (!parsed.ok()) return parsed.error();
            job.errors = std::move(parsed.value());
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip batch job field", "ml");
        }
    }
    return job;
}

void write_batch_job(JsonWriter& writer, const RuntimeBatchJob& job) {
    writer.begin_object();
    writer.write("id", job.id.to_string());
    writer.write("name", job.name);
    writer.write("state", static_cast<i64>(job.state));
    writer.write("created_at_us", job.created_at_us);
    writer.write("started_at_us", job.started_at_us);
    writer.write("finished_at_us", job.finished_at_us);
    writer.write("total_plans", static_cast<i64>(job.total_plans));
    writer.write("completed_plans", static_cast<i64>(job.completed_plans));
    writer.write("failed_plans", static_cast<i64>(job.failed_plans));
    writer.write("progress", static_cast<f64>(job.progress));
    writer.key("execution_ids");
    write_id_array(writer, job.execution_ids);
    writer.key("errors");
    write_string_array(writer, job.errors);
    writer.end_object();
}

Result<std::string> read_text_file(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to open file: " + std::string(path), "ml");
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

Result<void> write_text_file(std::string_view path, const std::string& content) {
    std::ofstream file(std::string(path), std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        return Status::io_error("Failed to open file for writing: " + std::string(path), "ml");
    }
    file << content;
    if (!file.good()) {
        return Status::io_error("Failed to write file: " + std::string(path), "ml");
    }
    return {};
}

} // namespace

ModelRuntime::ModelRuntime(RuntimePolicy policy)
    : policy_(std::move(policy))
    , pool_(std::make_unique<ThreadPool>(std::max(1, policy_.max_concurrent))) {
    auto& registry = diag::MetricsRegistry::instance();
    registry.gauge("ml.runtime.memory_budget_bytes").set(static_cast<f64>(policy_.memory_budget_bytes));
    registry.gauge("ml.runtime.memory_used_bytes").set(0.0);
}

Result<ModelArtifactId> ModelRuntime::register_model(ModelArtifact artifact,
                                                     ModelPtr model,
                                                     const TensorStore* weights) {
    if (!model) {
        return Status::invalid_argument("ModelRuntime::register_model requires a model instance", "ml");
    }

    if (artifact.runtime_name.empty()) {
        artifact.runtime_name = artifact.info.name;
    }
    if (artifact.runtime_name.empty()) {
        return Status::invalid_argument("ModelRuntime::register_model requires a runtime_name", "ml");
    }

    if (artifact.info.name.empty()) {
        artifact.info = model->info();
        if (artifact.info.name.empty()) {
            artifact.info.name = artifact.runtime_name;
        }
    }
    if (artifact.id.is_nil()) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto existing = model_names_.find(artifact.runtime_name);
        artifact.id = existing != model_names_.end() ? existing->second : ModelArtifactId::generate();
    }
    if (artifact.registered_at_us == 0) {
        artifact.registered_at_us = now_us();
    }
    if (artifact.checksum.empty()) {
        artifact.checksum = model_checksum(artifact, weights);
    }

    RegisteredModel registered;
    registered.artifact = artifact;
    registered.model = std::move(model);
    if (weights) {
        registered.weights = *weights;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auto it = models_.find(artifact.id); it != models_.end()) {
            model_names_.erase(it->second.artifact.runtime_name);
        }
        models_.insert_or_assign(artifact.id, registered);
        model_names_.insert_or_assign(artifact.runtime_name, artifact.id);
    }

    ModelRegistry::instance().register_model(artifact.runtime_name, registered.model);
    diag::MetricsRegistry::instance().gauge("ml.runtime.registered_models")
        .set(static_cast<f64>(model_artifacts().size()));

    if (policy_.warmup_on_register) {
        auto warmup = registered.model->warmup();
        if (!warmup.ok()) {
            emit_audit(RuntimeExecutionId{},
                       RuntimeSeverity::Warning,
                       "registration",
                       "warmup_failed",
                       warmup.error().message(),
                       {{"runtime_name", artifact.runtime_name}});
        }
    }

    return artifact.id;
}

Result<ModelArtifactId> ModelRuntime::register_model(std::string runtime_name,
                                                     ModelPtr model,
                                                     const TensorStore* weights) {
    if (!model) {
        return Status::invalid_argument("ModelRuntime::register_model requires a model instance", "ml");
    }
    ModelArtifact artifact;
    artifact.runtime_name = std::move(runtime_name);
    artifact.info = model->info();
    if (artifact.info.name.empty()) {
        artifact.info.name = artifact.runtime_name;
    }
    return register_model(std::move(artifact), std::move(model), weights);
}

Result<TensorArtifactId> ModelRuntime::stage_tensor(std::string name,
                                                    const Tensor& tensor,
                                                    TensorArtifactRole role,
                                                    TensorArtifactId parent_id) {
    auto artifact = make_tensor_artifact(std::move(name), tensor, role, parent_id);
    auto id = artifact.id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        tensors_.insert_or_assign(id, std::move(artifact));
    }
    diag::MetricsRegistry::instance().gauge("ml.runtime.tracked_tensors")
        .set(static_cast<f64>(tensor_artifacts().size()));
    return id;
}

Result<RuntimeExecutionPlan> ModelRuntime::create_plan(std::string_view runtime_name,
                                                       const std::unordered_map<std::string, Tensor>& inputs,
                                                       std::string workflow_name,
                                                       i32 priority) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto id_it = model_names_.find(std::string(runtime_name));
    if (id_it == model_names_.end()) {
        return Status::not_found("ModelRuntime::create_plan could not find runtime_name '" +
                                 std::string(runtime_name) + "'", "ml");
    }
    auto model_it = models_.find(id_it->second);
    if (model_it == models_.end()) {
        return Status::not_found("ModelRuntime::create_plan lost registered model state", "ml");
    }
    return create_plan_locked(model_it->second.artifact, inputs, std::move(workflow_name), priority);
}

Result<RuntimeExecutionPlan> ModelRuntime::create_plan(ModelArtifactId model_id,
                                                       const std::unordered_map<std::string, Tensor>& inputs,
                                                       std::string workflow_name,
                                                       i32 priority) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto model_it = models_.find(model_id);
    if (model_it == models_.end()) {
        return Status::not_found("ModelRuntime::create_plan could not find model artifact " +
                                 model_id.to_string(), "ml");
    }
    return create_plan_locked(model_it->second.artifact, inputs, std::move(workflow_name), priority);
}

Result<RuntimeExecutionPlan> ModelRuntime::create_plan_locked(
    const ModelArtifact& model_artifact,
    const std::unordered_map<std::string, Tensor>& inputs,
    std::string workflow_name,
    i32 priority) {
    HOLA_TRY(validate_model_inputs(model_artifact, inputs));

    RuntimeExecutionPlan plan;
    plan.id = RuntimeExecutionId::generate();
    plan.model_id = model_artifact.id;
    plan.contract_version = model_artifact.contract_version;
    plan.model_name = model_artifact.runtime_name;
    plan.workflow_name = std::move(workflow_name);
    plan.priority = priority;
    plan.created_at_us = now_us();

    if (!model_artifact.info.input_names.empty()) {
        for (const auto& input_name : model_artifact.info.input_names) {
            auto input_it = inputs.find(input_name);
            if (input_it == inputs.end()) {
                return Status::invalid_argument("Missing required input '" + input_name + "'", "ml");
            }
            auto artifact = make_tensor_artifact(input_name,
                                                 input_it->second,
                                                 TensorArtifactRole::Input,
                                                 {});
            tensors_.insert_or_assign(artifact.id, artifact);
            plan.inputs.push_back(make_binding(artifact));
        }
    } else {
        for (const auto& [input_name, tensor] : inputs) {
            auto artifact = make_tensor_artifact(input_name,
                                                 tensor,
                                                 TensorArtifactRole::Input,
                                                 {});
            tensors_.insert_or_assign(artifact.id, artifact);
            plan.inputs.push_back(make_binding(artifact));
        }
    }

    for (const auto& output_name : model_artifact.info.output_names) {
        RuntimeTensorBinding binding;
        binding.name = output_name;
        binding.role = TensorArtifactRole::Output;
        binding.optional = false;
        binding.descriptor.name = output_name;
        auto shape_it = model_artifact.info.output_shapes.find(output_name);
        if (shape_it != model_artifact.info.output_shapes.end()) {
            binding.descriptor.shape = shape_it->second;
        }
        plan.expected_outputs.push_back(std::move(binding));
    }

    return plan;
}

std::future<RuntimeExecutionRecord> ModelRuntime::submit(RuntimeExecutionPlan plan,
                                                         CancelTokenPtr cancel) {
    pending_requests_.fetch_add(1, std::memory_order_relaxed);
    diag::MetricsRegistry::instance().counter("ml.runtime.submit_total").increment();
    return pool_->submit([this, plan = std::move(plan), cancel = std::move(cancel)]() mutable {
        pending_requests_.fetch_sub(1, std::memory_order_relaxed);
        return run(std::move(plan), std::move(cancel)).value();
    });
}

Result<RuntimeExecutionRecord> ModelRuntime::run(RuntimeExecutionPlan plan,
                                                 CancelTokenPtr cancel) {
    running_requests_.fetch_add(1, std::memory_order_relaxed);
    auto finish_guard = std::shared_ptr<void>(nullptr, [this](void*) {
        running_requests_.fetch_sub(1, std::memory_order_relaxed);
        completed_requests_.fetch_add(1, std::memory_order_relaxed);
        total_requests_.fetch_add(1, std::memory_order_relaxed);
    });

    auto record_result = execute_plan(std::move(plan), std::move(cancel));
    if (!record_result.ok()) {
        return record_result.error();
    }

    total_latency_us_.fetch_add(
        static_cast<i64>(record_result.value().inference_time_ms * 1000.0),
        std::memory_order_relaxed);

    auto avg_ms = diagnostics().average_inference_ms;
    diag::MetricsRegistry::instance().gauge("ml.runtime.average_inference_ms").set(avg_ms);
    return record_result;
}

Result<RuntimeExecutionRecord> ModelRuntime::execute_plan(RuntimeExecutionPlan plan,
                                                          CancelTokenPtr cancel) {
    plan.state = RuntimeExecutionState::Running;

    RuntimeExecutionRecord record;
    record.id = plan.id.is_nil() ? RuntimeExecutionId::generate() : plan.id;
    record.model_id = plan.model_id;
    record.created_at_us = plan.created_at_us == 0 ? now_us() : plan.created_at_us;
    record.started_at_us = now_us();
    record.state = RuntimeExecutionState::Running;
    record.inputs = plan.inputs;

    RegisteredModel registered;
    std::unordered_map<std::string, Tensor> model_inputs;
    i64 input_memory_bytes = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto model_it = models_.find(plan.model_id);
        if (model_it == models_.end()) {
            record.state = RuntimeExecutionState::Failed;
            record.status_code = StatusCode::NotFound;
            record.error_message = "Model artifact not registered";
            record.finished_at_us = now_us();
            executions_.insert_or_assign(record.id, record);
            return record;
        }
        registered = model_it->second;
        for (const auto& binding : plan.inputs) {
            auto tensor_it = tensors_.find(binding.tensor_id);
            if (tensor_it == tensors_.end()) {
                record.state = RuntimeExecutionState::Failed;
                record.status_code = StatusCode::NotFound;
                record.error_message = "Missing staged tensor " + binding.tensor_id.to_string();
                record.finished_at_us = now_us();
                executions_.insert_or_assign(record.id, record);
                return record;
            }
            model_inputs.insert_or_assign(binding.name, tensor_it->second.tensor.clone());
            input_memory_bytes += tensor_it->second.tensor.byte_size();
        }
        auto input_validation = validate_model_inputs(registered.artifact, model_inputs);
        if (!input_validation.ok()) {
            record.state = RuntimeExecutionState::Failed;
            record.status_code = input_validation.error().code();
            record.error_message = input_validation.error().message();
            record.finished_at_us = now_us();
            executions_.insert_or_assign(record.id, record);
            return record;
        }
        executions_.insert_or_assign(record.id, record);
    }

    auto start_audit = emit_audit(record.id,
                                  RuntimeSeverity::Info,
                                  "execution",
                                  "started",
                                  "Execution started",
                                  {{"model_name", registered.artifact.runtime_name}});
    record.audit_ids.push_back(start_audit);

    if (cancel && cancel->is_cancelled()) {
        record.state = RuntimeExecutionState::Cancelled;
        record.status_code = StatusCode::Cancelled;
        record.error_message = "Execution cancelled before dispatch";
        record.finished_at_us = now_us();
        record.inference_time_ms = 0.0;
        auto audit_id = emit_audit(record.id,
                                   RuntimeSeverity::Warning,
                                   "execution",
                                   "cancelled",
                                   record.error_message);
        record.audit_ids.push_back(audit_id);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            executions_.insert_or_assign(record.id, record);
        }
        execution_finished.emit(record);
        return record;
    }

    if (!registered.model) {
        record.state = RuntimeExecutionState::Failed;
        record.status_code = StatusCode::FailedPrecondition;
        record.error_message = "Model artifact has no live model instance";
        record.finished_at_us = now_us();
        auto audit_id = emit_audit(record.id,
                                   RuntimeSeverity::Error,
                                   "execution",
                                   "dispatch_failed",
                                   record.error_message);
        record.audit_ids.push_back(audit_id);
        if (policy_.auto_create_recovery) {
            auto recovery = build_recovery(record.id, record.status_code, record.error_message);
            record.recovery_id = recovery.id;
            std::lock_guard<std::mutex> lock(mutex_);
            recoveries_.insert_or_assign(recovery.id, recovery);
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            executions_.insert_or_assign(record.id, record);
        }
        execution_finished.emit(record);
        return record;
    }

    const i64 used_before = memory_used_bytes_.fetch_add(input_memory_bytes, std::memory_order_relaxed);
    diag::MetricsRegistry::instance().gauge("ml.runtime.memory_used_bytes")
        .set(static_cast<f64>(used_before + input_memory_bytes));

    if (used_before + input_memory_bytes > policy_.memory_budget_bytes) {
        memory_used_bytes_.fetch_sub(input_memory_bytes, std::memory_order_relaxed);
        diag::MetricsRegistry::instance().counter("ml.runtime.memory_budget_exceeded").increment();
        record.state = RuntimeExecutionState::Failed;
        record.status_code = StatusCode::ResourceExhausted;
        record.error_message = "Runtime memory budget exceeded";
        record.finished_at_us = now_us();
        auto audit_id = emit_audit(record.id,
                                   RuntimeSeverity::Error,
                                   "execution",
                                   "budget_rejected",
                                   record.error_message);
        record.audit_ids.push_back(audit_id);
        if (policy_.auto_create_recovery) {
            auto recovery = build_recovery(record.id, record.status_code, record.error_message);
            record.recovery_id = recovery.id;
            std::lock_guard<std::mutex> lock(mutex_);
            recoveries_.insert_or_assign(recovery.id, recovery);
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            executions_.insert_or_assign(record.id, record);
        }
        execution_finished.emit(record);
        return record;
    }

    std::unique_ptr<diag::ScopedSpan> trace_span;
    if (policy_.enable_trace) {
        diag::TraceCollector::instance().set_enabled(true);
        trace_span = std::make_unique<diag::ScopedSpan>("ModelRuntime::execute_plan", "ml");
        trace_span->set_attribute("model_name", registered.artifact.runtime_name);
        trace_span->set_attribute("execution_id", record.id.to_string());
    }

    auto start_time = std::chrono::steady_clock::now();
    Result<std::unordered_map<std::string, Tensor>> infer_result =
        registered.model->infer(model_inputs, cancel);
    auto end_time = std::chrono::steady_clock::now();
    memory_used_bytes_.fetch_sub(input_memory_bytes, std::memory_order_relaxed);
    diag::MetricsRegistry::instance().gauge("ml.runtime.memory_used_bytes")
        .set(static_cast<f64>(memory_used_bytes_.load(std::memory_order_relaxed)));

    record.inference_time_ms =
        std::chrono::duration<f64, std::milli>(end_time - start_time).count();
    diag::MetricsRegistry::instance().histogram(
        "ml.runtime.latency_ms", {1.0, 4.0, 8.0, 16.0, 33.0, 66.0, 125.0, 250.0, 500.0})
        .observe(record.inference_time_ms);

    if (!infer_result.ok()) {
        record.state = infer_result.error().code() == StatusCode::Cancelled
            ? RuntimeExecutionState::Cancelled
            : RuntimeExecutionState::Failed;
        record.status_code = infer_result.error().code();
        record.error_message = infer_result.error().message();
        record.finished_at_us = now_us();
        auto audit_id = emit_audit(record.id,
                                   RuntimeSeverity::Error,
                                   "execution",
                                   "failed",
                                   record.error_message,
                                   {{"status_code", status_code_name(record.status_code)}});
        record.audit_ids.push_back(audit_id);
        if (policy_.auto_create_recovery && record.status_code != StatusCode::Cancelled) {
            auto recovery = build_recovery(record.id, record.status_code, record.error_message);
            record.recovery_id = recovery.id;
            std::lock_guard<std::mutex> lock(mutex_);
            recoveries_.insert_or_assign(recovery.id, recovery);
        }
        diag::MetricsRegistry::instance().counter("ml.runtime.execution_failed_total").increment();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            executions_.insert_or_assign(record.id, record);
        }
        execution_finished.emit(record);
        return record;
    }

    auto output_validation = validate_model_outputs(plan, infer_result.value());
    if (!output_validation.ok()) {
        record.state = RuntimeExecutionState::Failed;
        record.status_code = output_validation.error().code();
        record.error_message = output_validation.error().message();
        record.finished_at_us = now_us();
        auto audit_id = emit_audit(record.id,
                                   RuntimeSeverity::Error,
                                   "execution",
                                   "output_contract_failed",
                                   record.error_message,
                                   {{"status_code", status_code_name(record.status_code)}});
        record.audit_ids.push_back(audit_id);
        if (policy_.auto_create_recovery) {
            auto recovery = build_recovery(record.id, record.status_code, record.error_message);
            record.recovery_id = recovery.id;
            std::lock_guard<std::mutex> lock(mutex_);
            recoveries_.insert_or_assign(recovery.id, recovery);
        }
        diag::MetricsRegistry::instance().counter("ml.runtime.execution_failed_total").increment();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            executions_.insert_or_assign(record.id, record);
        }
        execution_finished.emit(record);
        return record;
    }

    TensorArtifactId parent_id = plan.inputs.empty() ? TensorArtifactId{} : plan.inputs.front().tensor_id;
    std::vector<RuntimeTensorBinding> outputs;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [name, tensor] : infer_result.value()) {
            auto artifact = make_tensor_artifact(name, tensor, TensorArtifactRole::Output, parent_id);
            auto binding = make_binding(artifact);
            tensors_.insert_or_assign(artifact.id, artifact);
            outputs.push_back(std::move(binding));
        }
        executions_.insert_or_assign(record.id, record);
    }
    record.outputs = std::move(outputs);
    record.state = RuntimeExecutionState::Completed;
    record.status_code = StatusCode::Ok;
    record.finished_at_us = now_us();

    auto audit_id = emit_audit(record.id,
                               RuntimeSeverity::Info,
                               "execution",
                               "completed",
                               "Execution completed",
                               {{"output_count", std::to_string(record.outputs.size())}});
    record.audit_ids.push_back(audit_id);
    diag::MetricsRegistry::instance().counter("ml.runtime.execution_completed_total").increment();
    diag::MetricsRegistry::instance().gauge("ml.runtime.tracked_tensors")
        .set(static_cast<f64>(tensor_artifacts().size()));

    {
        std::lock_guard<std::mutex> lock(mutex_);
        executions_.insert_or_assign(record.id, record);
    }

    execution_finished.emit(record);
    return record;
}

Result<RuntimeBatchId> ModelRuntime::enqueue_batch(std::string name,
                                                   std::vector<RuntimeExecutionPlan> plans,
                                                   CancelTokenPtr cancel) {
    RuntimeBatchJob batch;
    batch.id = RuntimeBatchId::generate();
    batch.name = std::move(name);
    batch.created_at_us = now_us();
    batch.total_plans = static_cast<i32>(plans.size());
    auto batch_id = batch.id;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        batches_.insert_or_assign(batch.id, batch);
    }
    batch_updated.emit(batch);

    std::stable_sort(plans.begin(), plans.end(),
                     [](const RuntimeExecutionPlan& a, const RuntimeExecutionPlan& b) {
                         return a.priority > b.priority;
                     });

    auto future = pool_->submit([this, batch_id, plans = std::move(plans), cancel = std::move(cancel)]() mutable {
        RuntimeBatchJob snapshot;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = batches_.find(batch_id);
            if (it == batches_.end()) {
                return;
            }
            it->second.state = RuntimeBatchState::Running;
            it->second.started_at_us = now_us();
            snapshot = it->second;
        }
        batch_updated.emit(snapshot);

        for (const auto& plan : plans) {
            if (cancel && cancel->is_cancelled()) {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = batches_.find(batch_id);
                if (it != batches_.end()) {
                    it->second.state = RuntimeBatchState::Cancelled;
                    it->second.finished_at_us = now_us();
                    snapshot = it->second;
                }
                batch_updated.emit(snapshot);
                return;
            }

            auto result = run(plan, cancel);
            RuntimeExecutionRecord record = result.value();
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = batches_.find(batch_id);
                if (it == batches_.end()) {
                    return;
                }
                it->second.execution_ids.push_back(record.id);
                if (record.state == RuntimeExecutionState::Completed) {
                    ++it->second.completed_plans;
                } else {
                    ++it->second.failed_plans;
                    it->second.errors.push_back(record.error_message);
                }
                it->second.progress = it->second.total_plans == 0
                    ? 1.0f
                    : static_cast<f32>(
                        static_cast<f64>(it->second.completed_plans + it->second.failed_plans) /
                        static_cast<f64>(it->second.total_plans));
                snapshot = it->second;
            }
            batch_updated.emit(snapshot);
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = batches_.find(batch_id);
            if (it == batches_.end()) {
                return;
            }
            it->second.finished_at_us = now_us();
            it->second.progress = 1.0f;
            it->second.state = it->second.failed_plans > 0
                ? RuntimeBatchState::Failed
                : RuntimeBatchState::Completed;
            snapshot = it->second;
        }
        batch_updated.emit(snapshot);
    }).share();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        batch_futures_.insert_or_assign(batch_id, future);
    }

    return batch_id;
}

Result<void> ModelRuntime::wait_batch(RuntimeBatchId id) {
    std::shared_future<void> future;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = batch_futures_.find(id);
        if (it == batch_futures_.end()) {
            return Status::not_found("Batch future not found: " + id.to_string(), "ml");
        }
        future = it->second;
    }
    future.wait();
    return {};
}

RuntimeAuditId ModelRuntime::emit_audit(RuntimeExecutionId execution_id,
                                        RuntimeSeverity severity,
                                        std::string category,
                                        std::string action,
                                        std::string message,
                                        std::unordered_map<std::string, std::string> attributes) {
    RuntimeAuditEntry entry;
    entry.id = RuntimeAuditId::generate();
    entry.execution_id = execution_id;
    entry.severity = severity;
    entry.category = std::move(category);
    entry.action = std::move(action);
    entry.message = std::move(message);
    entry.timestamp_us = now_us();
    entry.attributes = std::move(attributes);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        audits_.push_back(entry);
    }

    if (severity == RuntimeSeverity::Error) {
        diag::MetricsRegistry::instance().counter("ml.runtime.audit_error_total").increment();
    }
    audit_emitted.emit(entry);
    return entry.id;
}

RuntimeRecoveryRecord ModelRuntime::build_recovery(RuntimeExecutionId execution_id,
                                                   StatusCode status_code,
                                                   std::string error_message) const {
    RuntimeRecoveryRecord record;
    record.id = RuntimeRecoveryId::generate();
    record.execution_id = execution_id;
    record.state = RuntimeRecoveryState::Proposed;
    record.reason = std::move(error_message);
    record.created_at_us = now_us();
    record.last_status_code = status_code;
    record.last_error = record.reason;

    auto add_action = [&record](std::string action, std::string reason) {
        RuntimeRecoveryAction item;
        item.action = std::move(action);
        item.reason = std::move(reason);
        record.actions.push_back(std::move(item));
    };

    switch (status_code) {
        case StatusCode::InvalidArgument:
        case StatusCode::ParseError:
            add_action("inspect_tensor_contract", "Validate tensor shapes, dtype, and binding names.");
            add_action("rebuild_execution_plan", "Re-stage inputs and rebuild a clean non-destructive plan.");
            break;
        case StatusCode::ResourceExhausted:
            add_action("reduce_batch_footprint", "Split batch size or shrink staged tensor residency.");
            add_action("retry_after_cleanup", "Retry after memory pressure clears.");
            break;
        case StatusCode::NotFound:
        case StatusCode::FailedPrecondition:
            add_action("reload_model_artifact", "Attach a live model instance to the registered artifact.");
            add_action("revalidate_workspace", "Confirm workspace manifest and live registry agree.");
            break;
        case StatusCode::Cancelled:
        case StatusCode::DeadlineExceeded:
            add_action("retry_when_ready", "Retry after cancellation source is cleared.");
            add_action("capture_partial_diagnostics", "Persist diagnostics before resubmission.");
            break;
        default:
            add_action("capture_diagnostics", "Persist runtime diagnostics and audit context.");
            add_action("retry_once", "Retry a fresh execution from immutable staged inputs.");
            break;
    }

    return record;
}

RuntimeDiagnosticsSnapshot ModelRuntime::diagnostics_locked() const {
    RuntimeDiagnosticsSnapshot snapshot;
    snapshot.timestamp_us = now_us();
    snapshot.memory_budget_bytes = policy_.memory_budget_bytes;
    snapshot.memory_used_bytes = memory_used_bytes_.load(std::memory_order_relaxed);
    snapshot.pending_requests = static_cast<i32>(pending_requests_.load(std::memory_order_relaxed));
    snapshot.running_requests = static_cast<i32>(running_requests_.load(std::memory_order_relaxed));
    snapshot.completed_requests = static_cast<i32>(completed_requests_.load(std::memory_order_relaxed));
    snapshot.total_requests = total_requests_.load(std::memory_order_relaxed);
    snapshot.registered_models = static_cast<i64>(models_.size());
    for (const auto& [_, model] : models_) {
        if (model.model) {
            ++snapshot.live_models;
        }
    }
    snapshot.cold_model_artifacts = snapshot.registered_models - snapshot.live_models;
    snapshot.tracked_tensors = static_cast<i64>(tensors_.size());

    if (snapshot.total_requests > 0) {
        snapshot.average_inference_ms =
            static_cast<f64>(total_latency_us_.load(std::memory_order_relaxed)) /
            static_cast<f64>(snapshot.total_requests) / 1000.0;
    }

    diag::HealthCheck memory_check;
    memory_check.name = "runtime_memory_budget";
    memory_check.category = "ml_runtime";
    memory_check.status = snapshot.memory_used_bytes > snapshot.memory_budget_bytes
        ? diag::HealthCheck::Status::Error
        : diag::HealthCheck::Status::Ok;
    memory_check.message = snapshot.memory_used_bytes > snapshot.memory_budget_bytes
        ? "Runtime memory pressure exceeds budget"
        : "Runtime memory is within budget";
    memory_check.value = static_cast<f64>(snapshot.memory_used_bytes);
    memory_check.unit = "bytes";
    snapshot.checks.push_back(memory_check);

    diag::HealthCheck backlog_check;
    backlog_check.name = "runtime_backlog";
    backlog_check.category = "ml_runtime";
    backlog_check.status = snapshot.pending_requests > policy_.max_concurrent * 2
        ? diag::HealthCheck::Status::Warning
        : diag::HealthCheck::Status::Ok;
    backlog_check.message = backlog_check.status == diag::HealthCheck::Status::Warning
        ? "Runtime request backlog is growing"
        : "Runtime request backlog is stable";
    backlog_check.value = static_cast<f64>(snapshot.pending_requests);
    backlog_check.unit = "requests";
    snapshot.checks.push_back(backlog_check);

    diag::HealthCheck model_check;
    model_check.name = "runtime_model_registry";
    model_check.category = "ml_runtime";
    model_check.status = snapshot.registered_models == 0
        ? diag::HealthCheck::Status::Warning
        : diag::HealthCheck::Status::Ok;
    model_check.message = snapshot.registered_models == 0
        ? "No registered models"
        : "Registered models available";
    model_check.value = static_cast<f64>(snapshot.registered_models);
    model_check.unit = "models";
    snapshot.checks.push_back(model_check);

    diag::HealthCheck live_model_check;
    live_model_check.name = "runtime_live_model_instances";
    live_model_check.category = "ml_runtime";
    live_model_check.status = snapshot.cold_model_artifacts > 0
        ? diag::HealthCheck::Status::Warning
        : diag::HealthCheck::Status::Ok;
    live_model_check.message = snapshot.cold_model_artifacts > 0
        ? "Some model artifacts are registered without a live executable model instance"
        : "All registered model artifacts are executable";
    live_model_check.value = static_cast<f64>(snapshot.cold_model_artifacts);
    live_model_check.unit = "models";
    snapshot.checks.push_back(live_model_check);

    return snapshot;
}

RuntimeDiagnosticsSnapshot ModelRuntime::diagnostics() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return diagnostics_locked();
}

std::vector<ModelArtifact> ModelRuntime::model_artifacts() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ModelArtifact> result;
    result.reserve(models_.size());
    for (const auto& [_, model] : models_) {
        result.push_back(model.artifact);
    }
    return result;
}

std::vector<TensorArtifact> ModelRuntime::tensor_artifacts() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<TensorArtifact> result;
    result.reserve(tensors_.size());
    for (const auto& [_, tensor] : tensors_) {
        result.push_back(tensor);
    }
    return result;
}

std::vector<RuntimeExecutionRecord> ModelRuntime::execution_records() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<RuntimeExecutionRecord> result;
    result.reserve(executions_.size());
    for (const auto& [_, execution] : executions_) {
        result.push_back(execution);
    }
    return result;
}

std::vector<RuntimeBatchJob> ModelRuntime::batch_jobs() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<RuntimeBatchJob> result;
    result.reserve(batches_.size());
    for (const auto& [_, batch] : batches_) {
        result.push_back(batch);
    }
    return result;
}

std::vector<RuntimeAuditEntry> ModelRuntime::audit_log() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return audits_;
}

std::vector<RuntimeRecoveryRecord> ModelRuntime::recovery_log() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<RuntimeRecoveryRecord> result;
    result.reserve(recoveries_.size());
    for (const auto& [_, recovery] : recoveries_) {
        result.push_back(recovery);
    }
    return result;
}

const ModelArtifact* ModelRuntime::find_model(ModelArtifactId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = models_.find(id);
    return it == models_.end() ? nullptr : &it->second.artifact;
}

const ModelArtifact* ModelRuntime::find_model(std::string_view runtime_name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto id_it = model_names_.find(std::string(runtime_name));
    if (id_it == model_names_.end()) {
        return nullptr;
    }
    auto model_it = models_.find(id_it->second);
    return model_it == models_.end() ? nullptr : &model_it->second.artifact;
}

bool ModelRuntime::has_live_model(ModelArtifactId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = models_.find(id);
    return it != models_.end() && static_cast<bool>(it->second.model);
}

bool ModelRuntime::has_live_model(std::string_view runtime_name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto id_it = model_names_.find(std::string(runtime_name));
    if (id_it == model_names_.end()) {
        return false;
    }
    auto model_it = models_.find(id_it->second);
    return model_it != models_.end() && static_cast<bool>(model_it->second.model);
}

const TensorArtifact* ModelRuntime::find_tensor(TensorArtifactId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tensors_.find(id);
    return it == tensors_.end() ? nullptr : &it->second;
}

const RuntimeExecutionRecord* ModelRuntime::find_execution(RuntimeExecutionId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = executions_.find(id);
    return it == executions_.end() ? nullptr : &it->second;
}

const RuntimeBatchJob* ModelRuntime::find_batch(RuntimeBatchId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = batches_.find(id);
    return it == batches_.end() ? nullptr : &it->second;
}

const RuntimeRecoveryRecord* ModelRuntime::find_recovery(RuntimeRecoveryId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = recoveries_.find(id);
    return it == recoveries_.end() ? nullptr : &it->second;
}

Result<void> ModelRuntime::save_workspace(std::string_view manifest_path,
                                          std::string_view tensor_path) const {
    TensorStore store;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& [id, artifact] : tensors_) {
            store.add(id.to_string(), artifact.tensor);
        }
    }
    HOLA_TRY(store.save(tensor_path));

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", std::string(kManifestVersion));

    writer.key("policy");
    writer.begin_object();
    writer.write("schema_version", policy_.schema_version.to_string());
    writer.write("max_concurrent", static_cast<i64>(policy_.max_concurrent));
    writer.write("memory_budget_bytes", policy_.memory_budget_bytes);
    writer.write("enable_audit", policy_.enable_audit);
    writer.write("enable_trace", policy_.enable_trace);
    writer.write("auto_create_recovery", policy_.auto_create_recovery);
    writer.write("warmup_on_register", policy_.warmup_on_register);
    writer.end_object();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        writer.key("models");
        writer.begin_array();
        for (const auto& [_, model] : models_) {
            write_model_artifact(writer, model.artifact);
        }
        writer.end_array();

        writer.key("tensors");
        writer.begin_array();
        for (const auto& [_, artifact] : tensors_) {
            write_tensor_artifact(writer, artifact);
        }
        writer.end_array();

        writer.key("executions");
        writer.begin_array();
        for (const auto& [_, execution] : executions_) {
            write_execution_record(writer, execution);
        }
        writer.end_array();

        writer.key("batches");
        writer.begin_array();
        for (const auto& [_, batch] : batches_) {
            write_batch_job(writer, batch);
        }
        writer.end_array();

        writer.key("audits");
        writer.begin_array();
        for (const auto& audit : audits_) {
            write_audit_entry(writer, audit);
        }
        writer.end_array();

        writer.key("recoveries");
        writer.begin_array();
        for (const auto& [_, recovery] : recoveries_) {
            write_recovery_record(writer, recovery);
        }
        writer.end_array();
    }

    writer.end_object();
    return write_text_file(manifest_path, writer.to_string());
}

Result<void> ModelRuntime::load_workspace(std::string_view manifest_path,
                                          std::string_view tensor_path) {
    auto manifest = read_text_file(manifest_path);
    if (!manifest.ok()) return manifest.error();
    auto tensor_store = TensorStore::load(tensor_path);
    if (!tensor_store.ok()) return tensor_store.error();

    std::unordered_map<std::string, ModelPtr> live_models;
    std::unordered_map<std::string, TensorStore> live_weights;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& [_, model] : models_) {
            if (model.model) {
                live_models.insert_or_assign(model.artifact.runtime_name, model.model);
                live_weights.insert_or_assign(model.artifact.runtime_name, model.weights);
            }
        }
    }

    JsonReader reader(manifest.value());
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("Runtime workspace manifest must begin with an object", "ml");
    }

    RuntimePolicy loaded_policy = policy_;
    std::unordered_map<ModelArtifactId, RegisteredModel> loaded_models;
    std::unordered_map<std::string, ModelArtifactId> loaded_names;
    std::unordered_map<TensorArtifactId, TensorArtifact> loaded_tensors;
    std::unordered_map<RuntimeExecutionId, RuntimeExecutionRecord> loaded_executions;
    std::unordered_map<RuntimeBatchId, RuntimeBatchJob> loaded_batches;
    std::vector<RuntimeAuditEntry> loaded_audits;
    std::unordered_map<RuntimeRecoveryId, RuntimeRecoveryRecord> loaded_recoveries;

    while (true) {
        auto token = reader.next();
        if (token == Token::ObjectEnd) break;
        if (token != Token::Key) {
            return Status::parse_error("Expected workspace manifest key", "ml");
        }
        std::string key(reader.string_value());
        token = reader.next();
        if (key == "schema_version" && token == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value());
            if (!parsed.ok()) return parsed.error();
        } else if (key == "policy" && token == Token::ObjectBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ObjectEnd) break;
                if (token != Token::Key) {
                    return Status::parse_error("Expected policy key", "ml");
                }
                std::string policy_key(reader.string_value());
                token = reader.next();
                if (policy_key == "schema_version" && token == Token::String) {
                    auto parsed = parse_semantic_version(reader.string_value());
                    if (!parsed.ok()) return parsed.error();
                    loaded_policy.schema_version = parsed.value();
                } else if (policy_key == "max_concurrent" && token == Token::Number) {
                    loaded_policy.max_concurrent = static_cast<i32>(reader.integer_value());
                } else if (policy_key == "memory_budget_bytes" && token == Token::Number) {
                    loaded_policy.memory_budget_bytes = reader.integer_value();
                } else if (policy_key == "enable_audit" && token == Token::Bool) {
                    loaded_policy.enable_audit = reader.bool_value();
                } else if (policy_key == "enable_trace" && token == Token::Bool) {
                    loaded_policy.enable_trace = reader.bool_value();
                } else if (policy_key == "auto_create_recovery" && token == Token::Bool) {
                    loaded_policy.auto_create_recovery = reader.bool_value();
                } else if (policy_key == "warmup_on_register" && token == Token::Bool) {
                    loaded_policy.warmup_on_register = reader.bool_value();
                } else if (!skip_unknown(reader, token)) {
                    return Status::parse_error("Failed to skip policy field", "ml");
                }
            }
        } else if (key == "models" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected model artifact object", "ml");
                }
                auto parsed = parse_model_artifact(reader);
                if (!parsed.ok()) return parsed.error();
                RegisteredModel registered;
                registered.artifact = parsed.value();
                auto live_it = live_models.find(registered.artifact.runtime_name);
                if (live_it != live_models.end()) {
                    registered.model = live_it->second;
                    registered.weights = live_weights[registered.artifact.runtime_name];
                }
                loaded_names.insert_or_assign(registered.artifact.runtime_name, registered.artifact.id);
                loaded_models.insert_or_assign(registered.artifact.id, std::move(registered));
            }
        } else if (key == "tensors" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected tensor artifact object", "ml");
                }
                auto parsed = parse_tensor_artifact(reader, tensor_store.value());
                if (!parsed.ok()) return parsed.error();
                loaded_tensors.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "executions" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected execution record object", "ml");
                }
                auto parsed = parse_execution_record(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_executions.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "batches" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected batch job object", "ml");
                }
                auto parsed = parse_batch_job(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_batches.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (key == "audits" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected audit object", "ml");
                }
                auto parsed = parse_audit_entry(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_audits.push_back(std::move(parsed.value()));
            }
        } else if (key == "recoveries" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::ObjectBegin) {
                    return Status::parse_error("Expected recovery object", "ml");
                }
                auto parsed = parse_recovery_record(reader);
                if (!parsed.ok()) return parsed.error();
                loaded_recoveries.insert_or_assign(parsed.value().id, std::move(parsed.value()));
            }
        } else if (!skip_unknown(reader, token)) {
            return Status::parse_error("Failed to skip workspace manifest field", "ml");
        }
    }

    i64 restored_completed_requests = 0;
    i64 restored_total_latency_us = 0;
    for (const auto& [_, execution] : loaded_executions) {
        if (!is_terminal_execution_state(execution.state)) {
            continue;
        }
        ++restored_completed_requests;
        restored_total_latency_us += static_cast<i64>(execution.inference_time_ms * 1000.0);
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        policy_ = loaded_policy;
        models_ = std::move(loaded_models);
        model_names_ = std::move(loaded_names);
        tensors_ = std::move(loaded_tensors);
        executions_ = std::move(loaded_executions);
        batches_ = std::move(loaded_batches);
        batch_futures_.clear();
        audits_ = std::move(loaded_audits);
        recoveries_ = std::move(loaded_recoveries);
    }

    memory_used_bytes_.store(0, std::memory_order_relaxed);
    pending_requests_.store(0, std::memory_order_relaxed);
    running_requests_.store(0, std::memory_order_relaxed);
    completed_requests_.store(restored_completed_requests, std::memory_order_relaxed);
    total_requests_.store(restored_completed_requests, std::memory_order_relaxed);
    total_latency_us_.store(restored_total_latency_us, std::memory_order_relaxed);

    pool_ = std::make_unique<ThreadPool>(std::max(1, policy_.max_concurrent));
    const auto snapshot = diagnostics();
    diag::MetricsRegistry::instance().gauge("ml.runtime.memory_budget_bytes")
        .set(static_cast<f64>(policy_.memory_budget_bytes));
    diag::MetricsRegistry::instance().gauge("ml.runtime.memory_used_bytes")
        .set(static_cast<f64>(snapshot.memory_used_bytes));
    diag::MetricsRegistry::instance().gauge("ml.runtime.registered_models")
        .set(static_cast<f64>(models_.size()));
    diag::MetricsRegistry::instance().gauge("ml.runtime.tracked_tensors")
        .set(static_cast<f64>(tensors_.size()));
    diag::MetricsRegistry::instance().gauge("ml.runtime.average_inference_ms")
        .set(snapshot.average_inference_ms);

    return {};
}

Result<void> ModelRuntime::export_audit_log(std::string_view path) const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", std::string(kManifestVersion));
    writer.key("audits");
    writer.begin_array();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& audit : audits_) {
            write_audit_entry(writer, audit);
        }
    }
    writer.end_array();
    writer.end_object();
    return write_text_file(path, writer.to_string());
}

void ModelRuntime::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    models_.clear();
    model_names_.clear();
    tensors_.clear();
    executions_.clear();
    batches_.clear();
    batch_futures_.clear();
    audits_.clear();
    recoveries_.clear();
    memory_used_bytes_.store(0, std::memory_order_relaxed);
    pending_requests_.store(0, std::memory_order_relaxed);
    running_requests_.store(0, std::memory_order_relaxed);
    completed_requests_.store(0, std::memory_order_relaxed);
    total_requests_.store(0, std::memory_order_relaxed);
    total_latency_us_.store(0, std::memory_order_relaxed);
}

} // namespace hola::ml
