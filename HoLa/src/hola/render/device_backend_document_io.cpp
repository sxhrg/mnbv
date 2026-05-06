#include "hola/render/device_backend_document.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/node/object_model.h"

#include <fstream>
#include <sstream>
#include <string>

namespace hola::render {

namespace {

using Token = JsonReader::Token;
constexpr std::string_view kDomain = "render.device_backend.document.io";

Status unexpected_token(std::string_view field) {
    return Status::parse_error("Unexpected JSON token while parsing " + std::string(field),
                               std::string(kDomain));
}

Result<StableId> parse_stable_id_text(std::string_view text, std::string_view field) {
    if (text.empty()) {
        return StableId{};
    }
    auto parsed = StableId::parse(text, std::string(kDomain));
    if (!parsed.ok()) {
        return parsed.error().with_context(std::string(field));
    }
    return parsed.value();
}

Result<StableId> read_stable_id(JsonReader& reader, Token token, std::string_view field) {
    if (token == Token::Null) {
        return StableId{};
    }
    if (token != Token::String) {
        return unexpected_token(field);
    }
    return parse_stable_id_text(reader.string_value(), field);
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

void write_semantic_version(JsonWriter& writer, std::string_view key, const SemanticVersion& version) {
    writer.key(key);
    writer.begin_object();
    writer.write("major", static_cast<i64>(version.major));
    writer.write("minor", static_cast<i64>(version.minor));
    writer.write("patch", static_cast<i64>(version.patch));
    writer.end_object();
}

Result<SemanticVersion> read_semantic_version(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("semantic_version");
    }

    SemanticVersion version;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("semantic_version.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "major" && token == Token::Number) {
            version.major = static_cast<u32>(reader.integer_value());
        } else if (key == "minor" && token == Token::Number) {
            version.minor = static_cast<u32>(reader.integer_value());
        } else if (key == "patch" && token == Token::Number) {
            version.patch = static_cast<u32>(reader.integer_value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return version;
}

template <typename T, typename WriteFn>
void write_object_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<T>& values,
                        WriteFn write_fn) {
    writer.key(key);
    writer.begin_array();
    for (const auto& value : values) {
        write_fn(writer, value);
    }
    writer.end_array();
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

Result<std::vector<std::string>> read_string_array(JsonReader& reader, Token token) {
    if (token != Token::ArrayBegin) {
        return unexpected_token("string_array");
    }

    std::vector<std::string> result;
    while (true) {
        token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        auto text = read_string(reader, token, "string_array.item");
        if (!text.ok()) {
            return text.error();
        }
        result.push_back(std::move(text.value()));
    }
    return result;
}

void write_id_array(JsonWriter& writer, std::string_view key, const std::vector<StableId>& ids) {
    writer.key(key);
    writer.begin_array();
    for (const auto& id : ids) {
        writer.value_string(id.to_string());
    }
    writer.end_array();
}

Result<std::vector<StableId>> read_id_array(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::ArrayBegin) {
        return unexpected_token(field);
    }

    std::vector<StableId> result;
    while (true) {
        token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        auto id = read_stable_id(reader, token, field);
        if (!id.ok()) {
            return id.error();
        }
        result.push_back(id.value());
    }
    return result;
}

void write_lifecycle_anchor(JsonWriter& writer, std::string_view key, const node::LifecycleAnchor& anchor) {
    writer.key(key);
    writer.begin_object();
    writer.write("kind", static_cast<i64>(anchor.kind));
    writer.write("object_id", anchor.object_id.to_string());
    writer.write("interface_name", anchor.interface_name);
    writer.write("external_locator", anchor.external_locator);
    writer.end_object();
}

Result<node::LifecycleAnchor> read_lifecycle_anchor(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("lifecycle_anchor");
    }

    node::LifecycleAnchor anchor;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("lifecycle_anchor.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "kind" && token == Token::Number) {
            anchor.kind = static_cast<node::ObjectKind>(reader.integer_value());
        } else if (key == "object_id") {
            auto id = read_stable_id(reader, token, "lifecycle_anchor.object_id");
            if (!id.ok()) return id.error();
            anchor.object_id = id.value();
        } else if (key == "interface_name") {
            auto text = read_string(reader, token, "lifecycle_anchor.interface_name");
            if (!text.ok()) return text.error();
            anchor.interface_name = std::move(text.value());
        } else if (key == "external_locator") {
            auto text = read_string(reader, token, "lifecycle_anchor.external_locator");
            if (!text.ok()) return text.error();
            anchor.external_locator = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return anchor;
}

void write_lifecycle_route(JsonWriter& writer,
                           std::string_view key,
                           const node::ObjectLifecycleRoute& route) {
    writer.key(key);
    writer.begin_object();
    write_lifecycle_anchor(writer, "project", route.project);
    write_lifecycle_anchor(writer, "timeline", route.timeline);
    write_lifecycle_anchor(writer, "history", route.history);
    write_lifecycle_anchor(writer, "delivery", route.delivery);
    writer.end_object();
}

Result<node::ObjectLifecycleRoute> read_lifecycle_route(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("lifecycle_route");
    }

    node::ObjectLifecycleRoute route;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("lifecycle_route.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "project") {
            auto parsed = read_lifecycle_anchor(reader, token);
            if (!parsed.ok()) return parsed.error();
            route.project = parsed.value();
        } else if (key == "timeline") {
            auto parsed = read_lifecycle_anchor(reader, token);
            if (!parsed.ok()) return parsed.error();
            route.timeline = parsed.value();
        } else if (key == "history") {
            auto parsed = read_lifecycle_anchor(reader, token);
            if (!parsed.ok()) return parsed.error();
            route.history = parsed.value();
        } else if (key == "delivery") {
            auto parsed = read_lifecycle_anchor(reader, token);
            if (!parsed.ok()) return parsed.error();
            route.delivery = parsed.value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return route;
}

void write_version_boundary(JsonWriter& writer,
                            std::string_view key,
                            const node::VersionBoundary& boundary) {
    writer.key(key);
    writer.begin_object();
    writer.write("lineage_id", boundary.lineage_id.to_string());
    writer.write("version_id", boundary.version_id.to_string());
    writer.write("parent_version_id", boundary.parent_version_id.to_string());
    write_semantic_version(writer, "schema_version", boundary.schema_version);
    writer.write("revision", static_cast<i64>(boundary.revision));
    writer.write("generation", boundary.generation);
    writer.write("locked", boundary.locked);
    writer.write("label", boundary.label);
    writer.end_object();
}

Result<node::VersionBoundary> read_version_boundary(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("version_boundary");
    }

    node::VersionBoundary boundary;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("version_boundary.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "lineage_id") {
            auto id = read_stable_id(reader, token, "version_boundary.lineage_id");
            if (!id.ok()) return id.error();
            boundary.lineage_id = id.value();
        } else if (key == "version_id") {
            auto id = read_stable_id(reader, token, "version_boundary.version_id");
            if (!id.ok()) return id.error();
            boundary.version_id = id.value();
        } else if (key == "parent_version_id") {
            auto id = read_stable_id(reader, token, "version_boundary.parent_version_id");
            if (!id.ok()) return id.error();
            boundary.parent_version_id = id.value();
        } else if (key == "schema_version") {
            auto version = read_semantic_version(reader, token);
            if (!version.ok()) return version.error();
            boundary.schema_version = version.value();
        } else if (key == "revision" && token == Token::Number) {
            boundary.revision = static_cast<u32>(reader.integer_value());
        } else if (key == "generation" && token == Token::Number) {
            boundary.generation = reader.integer_value();
        } else if (key == "locked" && token == Token::Bool) {
            boundary.locked = reader.bool_value();
        } else if (key == "label") {
            auto text = read_string(reader, token, "version_boundary.label");
            if (!text.ok()) return text.error();
            boundary.label = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return boundary;
}

void write_capabilities(JsonWriter& writer, const DeviceBackendCapabilities& capabilities) {
    writer.begin_object();
    writer.write("require_graphics", capabilities.require_graphics);
    writer.write("require_compute", capabilities.require_compute);
    writer.write("require_video_decode", capabilities.require_video_decode);
    writer.write("require_video_encode", capabilities.require_video_encode);
    writer.write("minimum_vram_bytes", static_cast<i64>(capabilities.minimum_vram_bytes));
    writer.end_object();
}

Result<DeviceBackendCapabilities> read_capabilities(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("capabilities");
    }

    DeviceBackendCapabilities capabilities;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("capabilities.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "require_graphics" && token == Token::Bool) {
            capabilities.require_graphics = reader.bool_value();
        } else if (key == "require_compute" && token == Token::Bool) {
            capabilities.require_compute = reader.bool_value();
        } else if (key == "require_video_decode" && token == Token::Bool) {
            capabilities.require_video_decode = reader.bool_value();
        } else if (key == "require_video_encode" && token == Token::Bool) {
            capabilities.require_video_encode = reader.bool_value();
        } else if (key == "minimum_vram_bytes" && token == Token::Number) {
            capabilities.minimum_vram_bytes = static_cast<u64>(reader.integer_value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return capabilities;
}

void write_intent(JsonWriter& writer, const DeviceBackendIntent& intent) {
    writer.begin_object();
    writer.write("project_id", intent.project_id.to_string());
    writer.write("timeline_id", intent.timeline_id.to_string());
    writer.write("history_id", intent.history_id.to_string());
    writer.write("delivery_id", intent.delivery_id.to_string());
    writer.write("name", intent.name);
    writer.write("audit_subject", intent.audit_subject);
    writer.write("mode", static_cast<i64>(intent.mode));
    writer.key("preferred_backends");
    writer.begin_array();
    for (const auto backend : intent.preferred_backends) {
        writer.value_i64(static_cast<i64>(backend));
    }
    writer.end_array();
    writer.key("capabilities");
    write_capabilities(writer, intent.capabilities);
    writer.write("target_width", static_cast<i64>(intent.target_width));
    writer.write("target_height", static_cast<i64>(intent.target_height));
    writer.write("allow_degraded_mode", intent.allow_degraded_mode);
    writer.write("preserve_active_backend", intent.preserve_active_backend);
    writer.write("background_safe", intent.background_safe);
    writer.end_object();
}

Result<DeviceBackendIntent> read_intent(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("intent");
    }

    DeviceBackendIntent intent;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("intent.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "project_id") {
            auto id = read_stable_id(reader, token, "intent.project_id");
            if (!id.ok()) return id.error();
            intent.project_id = id.value();
        } else if (key == "timeline_id") {
            auto id = read_stable_id(reader, token, "intent.timeline_id");
            if (!id.ok()) return id.error();
            intent.timeline_id = id.value();
        } else if (key == "history_id") {
            auto id = read_stable_id(reader, token, "intent.history_id");
            if (!id.ok()) return id.error();
            intent.history_id = id.value();
        } else if (key == "delivery_id") {
            auto id = read_stable_id(reader, token, "intent.delivery_id");
            if (!id.ok()) return id.error();
            intent.delivery_id = id.value();
        } else if (key == "name") {
            auto text = read_string(reader, token, "intent.name");
            if (!text.ok()) return text.error();
            intent.name = std::move(text.value());
        } else if (key == "audit_subject") {
            auto text = read_string(reader, token, "intent.audit_subject");
            if (!text.ok()) return text.error();
            intent.audit_subject = std::move(text.value());
        } else if (key == "mode" && token == Token::Number) {
            intent.mode = static_cast<DeviceBackendMode>(reader.integer_value());
        } else if (key == "preferred_backends" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                if (token != Token::Number) return unexpected_token("intent.preferred_backends.item");
                intent.preferred_backends.push_back(static_cast<GpuBackend>(reader.integer_value()));
            }
        } else if (key == "capabilities") {
            auto capabilities = read_capabilities(reader, token);
            if (!capabilities.ok()) return capabilities.error();
            intent.capabilities = capabilities.value();
        } else if (key == "target_width" && token == Token::Number) {
            intent.target_width = static_cast<i32>(reader.integer_value());
        } else if (key == "target_height" && token == Token::Number) {
            intent.target_height = static_cast<i32>(reader.integer_value());
        } else if (key == "allow_degraded_mode" && token == Token::Bool) {
            intent.allow_degraded_mode = reader.bool_value();
        } else if (key == "preserve_active_backend" && token == Token::Bool) {
            intent.preserve_active_backend = reader.bool_value();
        } else if (key == "background_safe" && token == Token::Bool) {
            intent.background_safe = reader.bool_value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return intent;
}

void write_profile(JsonWriter& writer, const DeviceBackendProfile& profile) {
    writer.begin_object();
    writer.write("profile_id", profile.profile_id.to_string());
    writer.write("workspace_id", profile.workspace_id.to_string());
    write_semantic_version(writer, "schema_version", profile.schema_version);
    writer.write("revision", profile.revision);
    writer.write("created_timestamp", profile.created_timestamp);
    writer.write("updated_timestamp", profile.updated_timestamp);
    writer.write("name", profile.name);
    writer.write("description", profile.description);
    writer.key("intent");
    write_intent(writer, profile.intent);
    writer.end_object();
}

Result<DeviceBackendProfile> read_profile(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("profile");
    }

    DeviceBackendProfile profile;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("profile.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "profile.profile_id");
            if (!id.ok()) return id.error();
            profile.profile_id = id.value();
        } else if (key == "workspace_id") {
            auto id = read_stable_id(reader, token, "profile.workspace_id");
            if (!id.ok()) return id.error();
            profile.workspace_id = id.value();
        } else if (key == "schema_version") {
            auto version = read_semantic_version(reader, token);
            if (!version.ok()) return version.error();
            profile.schema_version = version.value();
        } else if (key == "revision" && token == Token::Number) {
            profile.revision = reader.integer_value();
        } else if (key == "created_timestamp" && token == Token::Number) {
            profile.created_timestamp = reader.integer_value();
        } else if (key == "updated_timestamp" && token == Token::Number) {
            profile.updated_timestamp = reader.integer_value();
        } else if (key == "name") {
            auto text = read_string(reader, token, "profile.name");
            if (!text.ok()) return text.error();
            profile.name = std::move(text.value());
        } else if (key == "description") {
            auto text = read_string(reader, token, "profile.description");
            if (!text.ok()) return text.error();
            profile.description = std::move(text.value());
        } else if (key == "intent") {
            auto intent = read_intent(reader, token);
            if (!intent.ok()) return intent.error();
            profile.intent = intent.value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return profile;
}

void write_draft(JsonWriter& writer, const DeviceBackendDraft& draft) {
    writer.begin_object();
    writer.write("draft_id", draft.draft_id.to_string());
    writer.write("profile_id", draft.profile_id.to_string());
    writer.write("workspace_id", draft.workspace_id.to_string());
    writer.write("base_revision", draft.base_revision);
    writer.write("created_timestamp", draft.created_timestamp);
    writer.write("reason", draft.reason);
    writer.key("staged_profile");
    write_profile(writer, draft.staged_profile);
    writer.end_object();
}

Result<DeviceBackendDraft> read_draft(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("draft");
    }

    DeviceBackendDraft draft;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("draft.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "draft_id") {
            auto id = read_stable_id(reader, token, "draft.draft_id");
            if (!id.ok()) return id.error();
            draft.draft_id = id.value();
        } else if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "draft.profile_id");
            if (!id.ok()) return id.error();
            draft.profile_id = id.value();
        } else if (key == "workspace_id") {
            auto id = read_stable_id(reader, token, "draft.workspace_id");
            if (!id.ok()) return id.error();
            draft.workspace_id = id.value();
        } else if (key == "base_revision" && token == Token::Number) {
            draft.base_revision = reader.integer_value();
        } else if (key == "created_timestamp" && token == Token::Number) {
            draft.created_timestamp = reader.integer_value();
        } else if (key == "reason") {
            auto text = read_string(reader, token, "draft.reason");
            if (!text.ok()) return text.error();
            draft.reason = std::move(text.value());
        } else if (key == "staged_profile") {
            auto profile = read_profile(reader, token);
            if (!profile.ok()) return profile.error();
            draft.staged_profile = profile.value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return draft;
}

void write_selection(JsonWriter& writer, const DeviceBackendSelection& selection) {
    writer.begin_object();
    writer.write("selection_id", selection.selection_id.to_string());
    writer.write("profile_id", selection.profile_id.to_string());
    writer.write("workspace_id", selection.workspace_id.to_string());
    writer.write("backend", static_cast<i64>(selection.backend));
    writer.write("device_name", selection.device_name);
    writer.write("device_vram_bytes", static_cast<i64>(selection.device_vram_bytes));
    writer.write("degraded", selection.degraded);
    writer.write("validated", selection.validated);
    writer.write("revision", selection.revision);
    writer.write("timestamp", selection.timestamp);
    writer.write("rationale", selection.rationale);
    writer.end_object();
}

Result<DeviceBackendSelection> read_selection(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("selection");
    }

    DeviceBackendSelection selection;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("selection.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "selection_id") {
            auto id = read_stable_id(reader, token, "selection.selection_id");
            if (!id.ok()) return id.error();
            selection.selection_id = id.value();
        } else if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "selection.profile_id");
            if (!id.ok()) return id.error();
            selection.profile_id = id.value();
        } else if (key == "workspace_id") {
            auto id = read_stable_id(reader, token, "selection.workspace_id");
            if (!id.ok()) return id.error();
            selection.workspace_id = id.value();
        } else if (key == "backend" && token == Token::Number) {
            selection.backend = static_cast<GpuBackend>(reader.integer_value());
        } else if (key == "device_name") {
            auto text = read_string(reader, token, "selection.device_name");
            if (!text.ok()) return text.error();
            selection.device_name = std::move(text.value());
        } else if (key == "device_vram_bytes" && token == Token::Number) {
            selection.device_vram_bytes = static_cast<u64>(reader.integer_value());
        } else if (key == "degraded" && token == Token::Bool) {
            selection.degraded = reader.bool_value();
        } else if (key == "validated" && token == Token::Bool) {
            selection.validated = reader.bool_value();
        } else if (key == "revision" && token == Token::Number) {
            selection.revision = reader.integer_value();
        } else if (key == "timestamp" && token == Token::Number) {
            selection.timestamp = reader.integer_value();
        } else if (key == "rationale") {
            auto text = read_string(reader, token, "selection.rationale");
            if (!text.ok()) return text.error();
            selection.rationale = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    if (selection.selection_id.is_nil()) {
        selection.selection_id = StableId::generate();
    }
    return selection;
}

void write_probe(JsonWriter& writer, const DeviceBackendProbe& probe) {
    writer.begin_object();
    writer.write("backend", static_cast<i64>(probe.backend));
    writer.write("device_name", probe.device_name);
    writer.write("device_vram_bytes", static_cast<i64>(probe.device_vram_bytes));
    writer.write("available", probe.available);
    writer.write("meets_requirements", probe.meets_requirements);
    writer.write("preferred", probe.preferred);
    writer.write("preference_rank", static_cast<i64>(probe.preference_rank));
    writer.write("supports_compute", probe.supports_compute);
    writer.write("supports_video_decode", probe.supports_video_decode);
    writer.write("supports_video_encode", probe.supports_video_encode);
    writer.write("runtime_validation_attempted", probe.runtime_validation_attempted);
    writer.write("runtime_ready", probe.runtime_ready);
    writer.write("selected", probe.selected);
    writer.write("message", probe.message);
    writer.end_object();
}

Result<DeviceBackendProbe> read_probe(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("probe");
    }

    DeviceBackendProbe probe;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("probe.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "backend" && token == Token::Number) {
            probe.backend = static_cast<GpuBackend>(reader.integer_value());
        } else if (key == "device_name") {
            auto text = read_string(reader, token, "probe.device_name");
            if (!text.ok()) return text.error();
            probe.device_name = std::move(text.value());
        } else if (key == "device_vram_bytes" && token == Token::Number) {
            probe.device_vram_bytes = static_cast<u64>(reader.integer_value());
        } else if (key == "available" && token == Token::Bool) {
            probe.available = reader.bool_value();
        } else if (key == "meets_requirements" && token == Token::Bool) {
            probe.meets_requirements = reader.bool_value();
        } else if (key == "preferred" && token == Token::Bool) {
            probe.preferred = reader.bool_value();
        } else if (key == "preference_rank" && token == Token::Number) {
            probe.preference_rank = static_cast<i32>(reader.integer_value());
        } else if (key == "supports_compute" && token == Token::Bool) {
            probe.supports_compute = reader.bool_value();
        } else if (key == "supports_video_decode" && token == Token::Bool) {
            probe.supports_video_decode = reader.bool_value();
        } else if (key == "supports_video_encode" && token == Token::Bool) {
            probe.supports_video_encode = reader.bool_value();
        } else if (key == "runtime_validation_attempted" && token == Token::Bool) {
            probe.runtime_validation_attempted = reader.bool_value();
        } else if (key == "runtime_ready" && token == Token::Bool) {
            probe.runtime_ready = reader.bool_value();
        } else if (key == "selected" && token == Token::Bool) {
            probe.selected = reader.bool_value();
        } else if (key == "message") {
            auto text = read_string(reader, token, "probe.message");
            if (!text.ok()) return text.error();
            probe.message = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return probe;
}

void write_issue(JsonWriter& writer, const DeviceBackendIssue& issue) {
    writer.begin_object();
    writer.write("severity", static_cast<i64>(issue.severity));
    writer.write("code", issue.code);
    writer.write("message", issue.message);
    writer.write("suggested_action", issue.suggested_action);
    writer.end_object();
}

Result<DeviceBackendIssue> read_issue(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("issue");
    }

    DeviceBackendIssue issue;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("issue.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "severity" && token == Token::Number) {
            issue.severity = static_cast<DeviceBackendIssueSeverity>(reader.integer_value());
        } else if (key == "code") {
            auto text = read_string(reader, token, "issue.code");
            if (!text.ok()) return text.error();
            issue.code = std::move(text.value());
        } else if (key == "message") {
            auto text = read_string(reader, token, "issue.message");
            if (!text.ok()) return text.error();
            issue.message = std::move(text.value());
        } else if (key == "suggested_action") {
            auto text = read_string(reader, token, "issue.suggested_action");
            if (!text.ok()) return text.error();
            issue.suggested_action = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return issue;
}

void write_diagnostics(JsonWriter& writer, const DeviceBackendDiagnostics& diagnostics) {
    writer.begin_object();
    writer.write("profile_id", diagnostics.profile_id.to_string());
    writer.write("workspace_id", diagnostics.workspace_id.to_string());
    writer.write("timestamp", diagnostics.timestamp);
    writer.write("health", static_cast<i64>(diagnostics.health));
    writer.key("recommended_selection");
    write_selection(writer, diagnostics.recommended_selection);
    write_object_array(writer, "probes", diagnostics.probes, [](JsonWriter& w, const DeviceBackendProbe& probe) {
        write_probe(w, probe);
    });
    write_object_array(writer, "issues", diagnostics.issues, [](JsonWriter& w, const DeviceBackendIssue& issue) {
        write_issue(w, issue);
    });
    writer.write("rhi_command_count", static_cast<i64>(diagnostics.rhi_command_count));
    writer.write("render_graph_pass_count", static_cast<i64>(diagnostics.render_graph_pass_count));
    writer.end_object();
}

Result<DeviceBackendDiagnostics> read_diagnostics(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("diagnostics");
    }

    DeviceBackendDiagnostics diagnostics;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("diagnostics.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "diagnostics.profile_id");
            if (!id.ok()) return id.error();
            diagnostics.profile_id = id.value();
        } else if (key == "workspace_id") {
            auto id = read_stable_id(reader, token, "diagnostics.workspace_id");
            if (!id.ok()) return id.error();
            diagnostics.workspace_id = id.value();
        } else if (key == "timestamp" && token == Token::Number) {
            diagnostics.timestamp = reader.integer_value();
        } else if (key == "health" && token == Token::Number) {
            diagnostics.health = static_cast<DeviceBackendHealth>(reader.integer_value());
        } else if (key == "recommended_selection") {
            auto selection = read_selection(reader, token);
            if (!selection.ok()) return selection.error();
            diagnostics.recommended_selection = selection.value();
        } else if (key == "probes" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto probe = read_probe(reader, token);
                if (!probe.ok()) return probe.error();
                diagnostics.probes.push_back(probe.value());
            }
        } else if (key == "issues" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto issue = read_issue(reader, token);
                if (!issue.ok()) return issue.error();
                diagnostics.issues.push_back(issue.value());
            }
        } else if (key == "rhi_command_count" && token == Token::Number) {
            diagnostics.rhi_command_count = static_cast<i32>(reader.integer_value());
        } else if (key == "render_graph_pass_count" && token == Token::Number) {
            diagnostics.render_graph_pass_count = static_cast<i32>(reader.integer_value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return diagnostics;
}

void write_recovery_plan(JsonWriter& writer, const DeviceBackendRecoveryPlan& plan) {
    writer.begin_object();
    writer.write("profile_id", plan.profile_id.to_string());
    writer.write("workspace_id", plan.workspace_id.to_string());
    writer.write("timestamp", plan.timestamp);
    writer.write("action", static_cast<i64>(plan.action));
    writer.write("target_backend", static_cast<i64>(plan.target_backend));
    writer.write("requires_operator_review", plan.requires_operator_review);
    writer.write("message", plan.message);
    writer.end_object();
}

Result<DeviceBackendRecoveryPlan> read_recovery_plan(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("recovery_plan");
    }

    DeviceBackendRecoveryPlan plan;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("recovery_plan.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "recovery_plan.profile_id");
            if (!id.ok()) return id.error();
            plan.profile_id = id.value();
        } else if (key == "workspace_id") {
            auto id = read_stable_id(reader, token, "recovery_plan.workspace_id");
            if (!id.ok()) return id.error();
            plan.workspace_id = id.value();
        } else if (key == "timestamp" && token == Token::Number) {
            plan.timestamp = reader.integer_value();
        } else if (key == "action" && token == Token::Number) {
            plan.action = static_cast<DeviceBackendRecoveryAction>(reader.integer_value());
        } else if (key == "target_backend" && token == Token::Number) {
            plan.target_backend = static_cast<GpuBackend>(reader.integer_value());
        } else if (key == "requires_operator_review" && token == Token::Bool) {
            plan.requires_operator_review = reader.bool_value();
        } else if (key == "message") {
            auto text = read_string(reader, token, "recovery_plan.message");
            if (!text.ok()) return text.error();
            plan.message = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return plan;
}

void write_batch_record(JsonWriter& writer, const DeviceBackendBatchRecord& batch) {
    writer.begin_object();
    writer.write("batch_id", batch.batch_id.to_string());
    writer.write("workspace_id", batch.workspace_id.to_string());
    writer.write("name", batch.name);
    write_id_array(writer, "profile_ids", batch.profile_ids);
    writer.write("created_timestamp", batch.created_timestamp);
    writer.write("completed_timestamp", batch.completed_timestamp);
    writer.write("state", static_cast<i64>(batch.state));
    writer.write("completed_profiles", static_cast<i64>(batch.completed_profiles));
    writer.write("failed_profiles", static_cast<i64>(batch.failed_profiles));
    write_object_array(writer, "selections", batch.selections, [](JsonWriter& w, const DeviceBackendSelection& selection) {
        write_selection(w, selection);
    });
    write_string_array(writer, "errors", batch.errors);
    writer.write("run_diagnostics", batch.run_diagnostics);
    writer.write("auto_recover", batch.auto_recover);
    writer.write("stop_on_failure", batch.stop_on_failure);
    writer.end_object();
}

Result<DeviceBackendBatchRecord> read_batch_record(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("batch_record");
    }

    DeviceBackendBatchRecord batch;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("batch_record.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "batch_id") {
            auto id = read_stable_id(reader, token, "batch_record.batch_id");
            if (!id.ok()) return id.error();
            batch.batch_id = id.value();
        } else if (key == "workspace_id") {
            auto id = read_stable_id(reader, token, "batch_record.workspace_id");
            if (!id.ok()) return id.error();
            batch.workspace_id = id.value();
        } else if (key == "name") {
            auto text = read_string(reader, token, "batch_record.name");
            if (!text.ok()) return text.error();
            batch.name = std::move(text.value());
        } else if (key == "profile_ids") {
            auto ids = read_id_array(reader, token, "batch_record.profile_ids");
            if (!ids.ok()) return ids.error();
            batch.profile_ids = ids.value();
        } else if (key == "created_timestamp" && token == Token::Number) {
            batch.created_timestamp = reader.integer_value();
        } else if (key == "completed_timestamp" && token == Token::Number) {
            batch.completed_timestamp = reader.integer_value();
        } else if (key == "state" && token == Token::Number) {
            batch.state = static_cast<DeviceBackendBatchState>(reader.integer_value());
        } else if (key == "completed_profiles" && token == Token::Number) {
            batch.completed_profiles = static_cast<i32>(reader.integer_value());
        } else if (key == "failed_profiles" && token == Token::Number) {
            batch.failed_profiles = static_cast<i32>(reader.integer_value());
        } else if (key == "selections" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto selection = read_selection(reader, token);
                if (!selection.ok()) return selection.error();
                batch.selections.push_back(selection.value());
            }
        } else if (key == "errors") {
            auto errors = read_string_array(reader, token);
            if (!errors.ok()) return errors.error();
            batch.errors = std::move(errors.value());
        } else if (key == "run_diagnostics" && token == Token::Bool) {
            batch.run_diagnostics = reader.bool_value();
        } else if (key == "auto_recover" && token == Token::Bool) {
            batch.auto_recover = reader.bool_value();
        } else if (key == "stop_on_failure" && token == Token::Bool) {
            batch.stop_on_failure = reader.bool_value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return batch;
}

void write_workspace_snapshot(JsonWriter& writer, const DeviceBackendWorkspaceSnapshot& snapshot) {
    writer.begin_object();
    writer.write("workspace_id", snapshot.workspace_id.to_string());
    writer.write("name", snapshot.name);
    write_object_array(writer, "profiles", snapshot.profiles, [](JsonWriter& w, const DeviceBackendProfile& profile) {
        write_profile(w, profile);
    });
    write_object_array(writer, "drafts", snapshot.drafts, [](JsonWriter& w, const DeviceBackendDraft& draft) {
        write_draft(w, draft);
    });
    write_object_array(writer, "diagnostics", snapshot.diagnostics, [](JsonWriter& w, const DeviceBackendDiagnostics& diagnostics) {
        write_diagnostics(w, diagnostics);
    });
    write_object_array(writer, "recovery_plans", snapshot.recovery_plans, [](JsonWriter& w, const DeviceBackendRecoveryPlan& plan) {
        write_recovery_plan(w, plan);
    });
    write_object_array(writer, "batches", snapshot.batches, [](JsonWriter& w, const DeviceBackendBatchRecord& batch) {
        write_batch_record(w, batch);
    });
    if (snapshot.active_selection.has_value()) {
        writer.key("active_selection");
        write_selection(writer, *snapshot.active_selection);
    } else {
        writer.write_null("active_selection");
    }
    writer.end_object();
}

Result<DeviceBackendWorkspaceSnapshot> read_workspace_snapshot(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("workspace_snapshot");
    }

    DeviceBackendWorkspaceSnapshot snapshot;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("workspace_snapshot.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "workspace_id") {
            auto id = read_stable_id(reader, token, "workspace_snapshot.workspace_id");
            if (!id.ok()) return id.error();
            snapshot.workspace_id = id.value();
        } else if (key == "name") {
            auto text = read_string(reader, token, "workspace_snapshot.name");
            if (!text.ok()) return text.error();
            snapshot.name = std::move(text.value());
        } else if (key == "profiles" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto profile = read_profile(reader, token);
                if (!profile.ok()) return profile.error();
                snapshot.profiles.push_back(profile.value());
            }
        } else if (key == "drafts" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto draft = read_draft(reader, token);
                if (!draft.ok()) return draft.error();
                snapshot.drafts.push_back(draft.value());
            }
        } else if (key == "diagnostics" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto diagnostics = read_diagnostics(reader, token);
                if (!diagnostics.ok()) return diagnostics.error();
                snapshot.diagnostics.push_back(diagnostics.value());
            }
        } else if (key == "recovery_plans" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto plan = read_recovery_plan(reader, token);
                if (!plan.ok()) return plan.error();
                snapshot.recovery_plans.push_back(plan.value());
            }
        } else if (key == "batches" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto batch = read_batch_record(reader, token);
                if (!batch.ok()) return batch.error();
                snapshot.batches.push_back(batch.value());
            }
        } else if (key == "active_selection") {
            if (token == Token::Null) {
                snapshot.active_selection.reset();
            } else {
                auto selection = read_selection(reader, token);
                if (!selection.ok()) return selection.error();
                snapshot.active_selection = selection.value();
            }
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return snapshot;
}

void write_lifecycle_binding(JsonWriter& writer, const DeviceBackendLifecycleBinding& binding) {
    writer.begin_object();
    writer.write("profile_id", binding.profile_id.to_string());
    write_lifecycle_route(writer, "route", binding.route);
    writer.end_object();
}

Result<DeviceBackendLifecycleBinding> read_lifecycle_binding(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("lifecycle_binding");
    }

    DeviceBackendLifecycleBinding binding;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("lifecycle_binding.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "lifecycle_binding.profile_id");
            if (!id.ok()) return id.error();
            binding.profile_id = id.value();
        } else if (key == "route") {
            auto route = read_lifecycle_route(reader, token);
            if (!route.ok()) return route.error();
            binding.route = route.value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return binding;
}

void write_bridge_record(JsonWriter& writer, const DeviceBackendBridgeRecord& bridge) {
    writer.begin_object();
    writer.write("bridge_id", bridge.bridge_id.to_string());
    writer.write("profile_id", bridge.profile_id.to_string());
    writer.write("bridge_key", bridge.bridge_key);
    writer.write("source_route", bridge.source_route);
    writer.write("target_route", bridge.target_route);
    writer.write("payload", bridge.payload);
    writer.write("enabled", bridge.enabled);
    writer.end_object();
}

Result<DeviceBackendBridgeRecord> read_bridge_record(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("bridge_record");
    }

    DeviceBackendBridgeRecord bridge;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("bridge_record.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "bridge_id") {
            auto id = read_stable_id(reader, token, "bridge_record.bridge_id");
            if (!id.ok()) return id.error();
            bridge.bridge_id = id.value();
        } else if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "bridge_record.profile_id");
            if (!id.ok()) return id.error();
            bridge.profile_id = id.value();
        } else if (key == "bridge_key") {
            auto text = read_string(reader, token, "bridge_record.bridge_key");
            if (!text.ok()) return text.error();
            bridge.bridge_key = std::move(text.value());
        } else if (key == "source_route") {
            auto text = read_string(reader, token, "bridge_record.source_route");
            if (!text.ok()) return text.error();
            bridge.source_route = std::move(text.value());
        } else if (key == "target_route") {
            auto text = read_string(reader, token, "bridge_record.target_route");
            if (!text.ok()) return text.error();
            bridge.target_route = std::move(text.value());
        } else if (key == "payload") {
            auto text = read_string(reader, token, "bridge_record.payload");
            if (!text.ok()) return text.error();
            bridge.payload = std::move(text.value());
        } else if (key == "enabled" && token == Token::Bool) {
            bridge.enabled = reader.bool_value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return bridge;
}

void write_version_record(JsonWriter& writer, const DeviceBackendVersionRecord& version) {
    writer.begin_object();
    writer.write("id", version.id.to_string());
    writer.write("profile_id", version.profile_id.to_string());
    write_version_boundary(writer, "boundary", version.boundary);
    writer.key("profile");
    write_profile(writer, version.profile);
    write_lifecycle_route(writer, "lifecycle_route", version.lifecycle_route);
    write_object_array(writer, "bridges", version.bridges, [](JsonWriter& w, const DeviceBackendBridgeRecord& bridge) {
        write_bridge_record(w, bridge);
    });
    writer.write("state", static_cast<i64>(version.state));
    writer.write("created_at_ms", version.created_at_ms);
    writer.write("updated_at_ms", version.updated_at_ms);
    writer.write("actor", version.actor);
    writer.write("summary", version.summary);
    writer.end_object();
}

Result<DeviceBackendVersionRecord> read_version_record(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("version_record");
    }

    DeviceBackendVersionRecord version;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("version_record.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "id") {
            auto text = read_string(reader, token, "version_record.id");
            if (!text.ok()) return text.error();
            auto parsed = DeviceBackendVersionId::parse(text.value());
            if (!parsed.ok()) return parsed.error();
            version.id = parsed.value();
        } else if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "version_record.profile_id");
            if (!id.ok()) return id.error();
            version.profile_id = id.value();
        } else if (key == "boundary") {
            auto boundary = read_version_boundary(reader, token);
            if (!boundary.ok()) return boundary.error();
            version.boundary = boundary.value();
        } else if (key == "profile") {
            auto profile = read_profile(reader, token);
            if (!profile.ok()) return profile.error();
            version.profile = profile.value();
        } else if (key == "lifecycle_route") {
            auto route = read_lifecycle_route(reader, token);
            if (!route.ok()) return route.error();
            version.lifecycle_route = route.value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto bridge = read_bridge_record(reader, token);
                if (!bridge.ok()) return bridge.error();
                version.bridges.push_back(bridge.value());
            }
        } else if (key == "state" && token == Token::Number) {
            version.state = static_cast<DeviceBackendVersionState>(reader.integer_value());
        } else if (key == "created_at_ms" && token == Token::Number) {
            version.created_at_ms = reader.integer_value();
        } else if (key == "updated_at_ms" && token == Token::Number) {
            version.updated_at_ms = reader.integer_value();
        } else if (key == "actor") {
            auto text = read_string(reader, token, "version_record.actor");
            if (!text.ok()) return text.error();
            version.actor = std::move(text.value());
        } else if (key == "summary") {
            auto text = read_string(reader, token, "version_record.summary");
            if (!text.ok()) return text.error();
            version.summary = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return version;
}

void write_audit_entry(JsonWriter& writer, const DeviceBackendAuditEntry& entry) {
    writer.begin_object();
    writer.write("id", entry.id.to_string());
    writer.write("profile_id", entry.profile_id.to_string());
    writer.write("version_id", entry.version_id.to_string());
    writer.write("action", static_cast<i64>(entry.action));
    writer.write("actor", entry.actor);
    writer.write("summary", entry.summary);
    writer.write("timestamp_ms", entry.timestamp_ms);
    writer.write("detail", entry.detail);
    writer.end_object();
}

Result<DeviceBackendAuditEntry> read_audit_entry(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("audit_entry");
    }

    DeviceBackendAuditEntry entry;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("audit_entry.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "id") {
            auto text = read_string(reader, token, "audit_entry.id");
            if (!text.ok()) return text.error();
            auto parsed = DeviceBackendAuditId::parse(text.value());
            if (!parsed.ok()) return parsed.error();
            entry.id = parsed.value();
        } else if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "audit_entry.profile_id");
            if (!id.ok()) return id.error();
            entry.profile_id = id.value();
        } else if (key == "version_id") {
            auto text = read_string(reader, token, "audit_entry.version_id");
            if (!text.ok()) return text.error();
            auto parsed = DeviceBackendVersionId::parse(text.value());
            if (!parsed.ok()) return parsed.error();
            entry.version_id = parsed.value();
        } else if (key == "action" && token == Token::Number) {
            entry.action = static_cast<DeviceBackendAuditAction>(reader.integer_value());
        } else if (key == "actor") {
            auto text = read_string(reader, token, "audit_entry.actor");
            if (!text.ok()) return text.error();
            entry.actor = std::move(text.value());
        } else if (key == "summary") {
            auto text = read_string(reader, token, "audit_entry.summary");
            if (!text.ok()) return text.error();
            entry.summary = std::move(text.value());
        } else if (key == "timestamp_ms" && token == Token::Number) {
            entry.timestamp_ms = reader.integer_value();
        } else if (key == "detail") {
            auto text = read_string(reader, token, "audit_entry.detail");
            if (!text.ok()) return text.error();
            entry.detail = std::move(text.value());
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return entry;
}

void write_recovery_snapshot(JsonWriter& writer, const DeviceBackendRecoverySnapshot& snapshot) {
    writer.begin_object();
    writer.write("id", snapshot.id.to_string());
    writer.write("profile_id", snapshot.profile_id.to_string());
    writer.write("source_version_id", snapshot.source_version_id.to_string());
    writer.write("reason", static_cast<i64>(snapshot.reason));
    writer.write("actor", snapshot.actor);
    writer.write("summary", snapshot.summary);
    writer.write("created_at_ms", snapshot.created_at_ms);
    writer.key("profile_snapshot");
    write_profile(writer, snapshot.profile_snapshot);
    write_lifecycle_route(writer, "lifecycle_route", snapshot.lifecycle_route);
    write_object_array(writer, "bridges", snapshot.bridges, [](JsonWriter& w, const DeviceBackendBridgeRecord& bridge) {
        write_bridge_record(w, bridge);
    });
    if (snapshot.selection_snapshot.has_value()) {
        writer.key("selection_snapshot");
        write_selection(writer, *snapshot.selection_snapshot);
    } else {
        writer.write_null("selection_snapshot");
    }
    if (snapshot.diagnostics_snapshot.has_value()) {
        writer.key("diagnostics_snapshot");
        write_diagnostics(writer, *snapshot.diagnostics_snapshot);
    } else {
        writer.write_null("diagnostics_snapshot");
    }
    if (snapshot.recovery_plan.has_value()) {
        writer.key("recovery_plan");
        write_recovery_plan(writer, *snapshot.recovery_plan);
    } else {
        writer.write_null("recovery_plan");
    }
    writer.end_object();
}

Result<DeviceBackendRecoverySnapshot> read_recovery_snapshot(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("recovery_snapshot");
    }

    DeviceBackendRecoverySnapshot snapshot;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("recovery_snapshot.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "id") {
            auto text = read_string(reader, token, "recovery_snapshot.id");
            if (!text.ok()) return text.error();
            auto parsed = DeviceBackendRecoveryId::parse(text.value());
            if (!parsed.ok()) return parsed.error();
            snapshot.id = parsed.value();
        } else if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "recovery_snapshot.profile_id");
            if (!id.ok()) return id.error();
            snapshot.profile_id = id.value();
        } else if (key == "source_version_id") {
            auto text = read_string(reader, token, "recovery_snapshot.source_version_id");
            if (!text.ok()) return text.error();
            auto parsed = DeviceBackendVersionId::parse(text.value());
            if (!parsed.ok()) return parsed.error();
            snapshot.source_version_id = parsed.value();
        } else if (key == "reason" && token == Token::Number) {
            snapshot.reason = static_cast<DeviceBackendRecoveryReason>(reader.integer_value());
        } else if (key == "actor") {
            auto text = read_string(reader, token, "recovery_snapshot.actor");
            if (!text.ok()) return text.error();
            snapshot.actor = std::move(text.value());
        } else if (key == "summary") {
            auto text = read_string(reader, token, "recovery_snapshot.summary");
            if (!text.ok()) return text.error();
            snapshot.summary = std::move(text.value());
        } else if (key == "created_at_ms" && token == Token::Number) {
            snapshot.created_at_ms = reader.integer_value();
        } else if (key == "profile_snapshot") {
            auto profile = read_profile(reader, token);
            if (!profile.ok()) return profile.error();
            snapshot.profile_snapshot = profile.value();
        } else if (key == "lifecycle_route") {
            auto route = read_lifecycle_route(reader, token);
            if (!route.ok()) return route.error();
            snapshot.lifecycle_route = route.value();
        } else if (key == "bridges" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto bridge = read_bridge_record(reader, token);
                if (!bridge.ok()) return bridge.error();
                snapshot.bridges.push_back(bridge.value());
            }
        } else if (key == "selection_snapshot") {
            if (token == Token::Null) {
                snapshot.selection_snapshot.reset();
            } else {
                auto selection = read_selection(reader, token);
                if (!selection.ok()) return selection.error();
                snapshot.selection_snapshot = selection.value();
            }
        } else if (key == "diagnostics_snapshot") {
            if (token == Token::Null) {
                snapshot.diagnostics_snapshot.reset();
            } else {
                auto diagnostics = read_diagnostics(reader, token);
                if (!diagnostics.ok()) return diagnostics.error();
                snapshot.diagnostics_snapshot = diagnostics.value();
            }
        } else if (key == "recovery_plan") {
            if (token == Token::Null) {
                snapshot.recovery_plan.reset();
            } else {
                auto plan = read_recovery_plan(reader, token);
                if (!plan.ok()) return plan.error();
                snapshot.recovery_plan = plan.value();
            }
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return snapshot;
}

void write_background_task(JsonWriter& writer, const DeviceBackendBackgroundTask& task) {
    writer.begin_object();
    writer.write("id", task.id.to_string());
    writer.write("profile_id", task.profile_id.to_string());
    writer.write("kind", static_cast<i64>(task.kind));
    writer.write("name", task.name);
    writer.write("state", static_cast<i64>(task.state));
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

Result<DeviceBackendBackgroundTask> read_background_task(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("background_task");
    }

    DeviceBackendBackgroundTask task;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("background_task.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "id") {
            auto text = read_string(reader, token, "background_task.id");
            if (!text.ok()) return text.error();
            auto parsed = DeviceBackendTaskId::parse(text.value());
            if (!parsed.ok()) return parsed.error();
            task.id = parsed.value();
        } else if (key == "profile_id") {
            auto id = read_stable_id(reader, token, "background_task.profile_id");
            if (!id.ok()) return id.error();
            task.profile_id = id.value();
        } else if (key == "kind" && token == Token::Number) {
            task.kind = static_cast<DeviceBackendTaskKind>(reader.integer_value());
        } else if (key == "name") {
            auto text = read_string(reader, token, "background_task.name");
            if (!text.ok()) return text.error();
            task.name = std::move(text.value());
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
            auto text = read_string(reader, token, "background_task.actor");
            if (!text.ok()) return text.error();
            task.actor = std::move(text.value());
        } else if (key == "summary") {
            auto text = read_string(reader, token, "background_task.summary");
            if (!text.ok()) return text.error();
            task.summary = std::move(text.value());
        } else if (key == "last_error") {
            auto text = read_string(reader, token, "background_task.last_error");
            if (!text.ok()) return text.error();
            task.last_error = std::move(text.value());
        } else if (key == "batch_id") {
            if (token == Token::Null) {
                task.batch_id.reset();
            } else {
                auto id = read_stable_id(reader, token, "background_task.batch_id");
                if (!id.ok()) return id.error();
                task.batch_id = id.value();
            }
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return task;
}

void write_governance_rules(JsonWriter& writer, const DeviceBackendGovernanceRules& rules) {
    writer.begin_object();
    write_semantic_version(writer, "schema_version", rules.schema_version);
    writer.write("require_lifecycle_route", rules.require_lifecycle_route);
    writer.write("require_bridge_attachment", rules.require_bridge_attachment);
    writer.write("require_recent_diagnostics", rules.require_recent_diagnostics);
    writer.write("require_recovery_points_for_activation", rules.require_recovery_points_for_activation);
    writer.write("require_audit_log", rules.require_audit_log);
    writer.write("require_valid_active_selection", rules.require_valid_active_selection);
    writer.write("require_background_safe_batches", rules.require_background_safe_batches);
    writer.end_object();
}

Result<DeviceBackendGovernanceRules> read_governance_rules(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("governance_rules");
    }

    DeviceBackendGovernanceRules rules;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("governance_rules.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "schema_version") {
            auto version = read_semantic_version(reader, token);
            if (!version.ok()) return version.error();
            rules.schema_version = version.value();
        } else if (key == "require_lifecycle_route" && token == Token::Bool) {
            rules.require_lifecycle_route = reader.bool_value();
        } else if (key == "require_bridge_attachment" && token == Token::Bool) {
            rules.require_bridge_attachment = reader.bool_value();
        } else if (key == "require_recent_diagnostics" && token == Token::Bool) {
            rules.require_recent_diagnostics = reader.bool_value();
        } else if (key == "require_recovery_points_for_activation" && token == Token::Bool) {
            rules.require_recovery_points_for_activation = reader.bool_value();
        } else if (key == "require_audit_log" && token == Token::Bool) {
            rules.require_audit_log = reader.bool_value();
        } else if (key == "require_valid_active_selection" && token == Token::Bool) {
            rules.require_valid_active_selection = reader.bool_value();
        } else if (key == "require_background_safe_batches" && token == Token::Bool) {
            rules.require_background_safe_batches = reader.bool_value();
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return rules;
}

void write_document_snapshot(JsonWriter& writer, const DeviceBackendDocumentSnapshot& snapshot) {
    writer.begin_object();
    writer.write("document_id", snapshot.document_id.to_string());
    write_semantic_version(writer, "schema_version", snapshot.schema_version);
    writer.write("name", snapshot.name);
    writer.key("governance_rules");
    write_governance_rules(writer, snapshot.governance_rules);
    writer.key("workspace");
    write_workspace_snapshot(writer, snapshot.workspace);
    write_object_array(writer, "lifecycle_bindings", snapshot.lifecycle_bindings, [](JsonWriter& w, const DeviceBackendLifecycleBinding& binding) {
        write_lifecycle_binding(w, binding);
    });
    write_object_array(writer, "bridge_records", snapshot.bridge_records, [](JsonWriter& w, const DeviceBackendBridgeRecord& bridge) {
        write_bridge_record(w, bridge);
    });
    write_object_array(writer, "version_records", snapshot.version_records, [](JsonWriter& w, const DeviceBackendVersionRecord& version) {
        write_version_record(w, version);
    });
    write_object_array(writer, "recovery_points", snapshot.recovery_points, [](JsonWriter& w, const DeviceBackendRecoverySnapshot& recovery) {
        write_recovery_snapshot(w, recovery);
    });
    write_object_array(writer, "audit_log", snapshot.audit_log, [](JsonWriter& w, const DeviceBackendAuditEntry& entry) {
        write_audit_entry(w, entry);
    });
    write_object_array(writer, "pending_tasks", snapshot.pending_tasks, [](JsonWriter& w, const DeviceBackendBackgroundTask& task) {
        write_background_task(w, task);
    });
    write_object_array(writer, "completed_tasks", snapshot.completed_tasks, [](JsonWriter& w, const DeviceBackendBackgroundTask& task) {
        write_background_task(w, task);
    });
    write_object_array(writer, "failed_tasks", snapshot.failed_tasks, [](JsonWriter& w, const DeviceBackendBackgroundTask& task) {
        write_background_task(w, task);
    });
    write_object_array(writer, "cancelled_tasks", snapshot.cancelled_tasks, [](JsonWriter& w, const DeviceBackendBackgroundTask& task) {
        write_background_task(w, task);
    });
    writer.end_object();
}

Result<DeviceBackendDocumentSnapshot> read_document_snapshot(JsonReader& reader, Token token) {
    if (token != Token::ObjectBegin) {
        return unexpected_token("document_snapshot");
    }

    DeviceBackendDocumentSnapshot snapshot;
    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("document_snapshot.key");
        }
        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "document_id") {
            auto text = read_string(reader, token, "document_snapshot.document_id");
            if (!text.ok()) return text.error();
            auto parsed = DeviceBackendDocumentId::parse(text.value());
            if (!parsed.ok()) return parsed.error();
            snapshot.document_id = parsed.value();
        } else if (key == "schema_version") {
            auto version = read_semantic_version(reader, token);
            if (!version.ok()) return version.error();
            snapshot.schema_version = version.value();
        } else if (key == "name") {
            auto text = read_string(reader, token, "document_snapshot.name");
            if (!text.ok()) return text.error();
            snapshot.name = std::move(text.value());
        } else if (key == "governance_rules") {
            auto rules = read_governance_rules(reader, token);
            if (!rules.ok()) return rules.error();
            snapshot.governance_rules = rules.value();
        } else if (key == "workspace") {
            auto workspace = read_workspace_snapshot(reader, token);
            if (!workspace.ok()) return workspace.error();
            snapshot.workspace = workspace.value();
        } else if (key == "lifecycle_bindings" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto binding = read_lifecycle_binding(reader, token);
                if (!binding.ok()) return binding.error();
                snapshot.lifecycle_bindings.push_back(binding.value());
            }
        } else if (key == "bridge_records" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto bridge = read_bridge_record(reader, token);
                if (!bridge.ok()) return bridge.error();
                snapshot.bridge_records.push_back(bridge.value());
            }
        } else if (key == "version_records" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto version = read_version_record(reader, token);
                if (!version.ok()) return version.error();
                snapshot.version_records.push_back(version.value());
            }
        } else if (key == "recovery_points" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto recovery = read_recovery_snapshot(reader, token);
                if (!recovery.ok()) return recovery.error();
                snapshot.recovery_points.push_back(recovery.value());
            }
        } else if (key == "audit_log" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto entry = read_audit_entry(reader, token);
                if (!entry.ok()) return entry.error();
                snapshot.audit_log.push_back(entry.value());
            }
        } else if (key == "pending_tasks" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto task = read_background_task(reader, token);
                if (!task.ok()) return task.error();
                snapshot.pending_tasks.push_back(task.value());
            }
        } else if (key == "completed_tasks" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto task = read_background_task(reader, token);
                if (!task.ok()) return task.error();
                snapshot.completed_tasks.push_back(task.value());
            }
        } else if (key == "failed_tasks" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto task = read_background_task(reader, token);
                if (!task.ok()) return task.error();
                snapshot.failed_tasks.push_back(task.value());
            }
        } else if (key == "cancelled_tasks" && token == Token::ArrayBegin) {
            while (true) {
                token = reader.next();
                if (token == Token::ArrayEnd) break;
                auto task = read_background_task(reader, token);
                if (!task.ok()) return task.error();
                snapshot.cancelled_tasks.push_back(task.value());
            }
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }
    return snapshot;
}

} // namespace

Result<std::string> DeviceBackendDocument::serialize_json() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("type", "hola.render.DeviceBackendDocument");
    writer.key("snapshot");
    write_document_snapshot(writer, snapshot());
    writer.end_object();
    return writer.to_string();
}

Result<void> DeviceBackendDocument::save(std::string_view path) const {
    if (path.empty()) {
        return Status::invalid_argument("Device backend document path is empty", std::string(kDomain));
    }

    auto json = serialize_json();
    if (!json.ok()) {
        return json.error();
    }

    std::ofstream out(std::string(path), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return Status::io_error("Failed to open device backend document path for writing", std::string(kDomain));
    }
    out.write(json.value().data(), static_cast<std::streamsize>(json.value().size()));
    if (!out.good()) {
        return Status::io_error("Failed to write device backend document JSON", std::string(kDomain));
    }
    return {};
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendDocument::deserialize_json(
    std::string_view json,
    Config* project_config) {
    if (json.empty()) {
        return Status::invalid_argument("Device backend document JSON is empty", std::string(kDomain));
    }

    JsonReader reader(json);
    auto token = reader.next();
    if (token != Token::ObjectBegin) {
        return unexpected_token("document_root");
    }

    DeviceBackendDocumentSnapshot snapshot;
    bool found_snapshot = false;

    while (true) {
        token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return unexpected_token("document_root.key");
        }

        const std::string key(reader.string_value());
        token = reader.next();
        if (key == "snapshot") {
            auto parsed = read_document_snapshot(reader, token);
            if (!parsed.ok()) {
                return parsed.error();
            }
            snapshot = parsed.value();
            found_snapshot = true;
        } else if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
            HOLA_TRY(reader.skip_value());
        }
    }

    if (!found_snapshot) {
        return Status::parse_error("Device backend document JSON is missing a snapshot payload",
                                   std::string(kDomain));
    }

    auto document = create(snapshot.name, project_config);
    if (!document.ok()) {
        return document.error();
    }
    HOLA_TRY(document.value()->restore_snapshot(snapshot, true, true));
    return document.value();
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendDocument::load(
    std::string_view path,
    Config* project_config) {
    if (path.empty()) {
        return Status::invalid_argument("Device backend document path is empty", std::string(kDomain));
    }

    std::ifstream in(std::string(path), std::ios::binary);
    if (!in.is_open()) {
        return Status::io_error("Failed to open device backend document path for reading", std::string(kDomain));
    }

    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in.good() && !in.eof()) {
        return Status::io_error("Failed to read device backend document JSON", std::string(kDomain));
    }
    return deserialize_json(buffer.str(), project_config);
}

Result<void> DeviceBackendDocument::export_audit_log(std::string_view path) const {
    if (path.empty()) {
        return Status::invalid_argument("Device backend audit export path is empty", std::string(kDomain));
    }

    JsonWriter writer;
    std::vector<DeviceBackendAuditEntry> audit_entries;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        audit_entries = audit_log_;
    }
    writer.begin_object();
    writer.write("type", "hola.render.DeviceBackendAuditLog");
    writer.write("document_id", id_.to_string());
    writer.write("name", name_);
    writer.key("audit_log");
    writer.begin_array();
    for (const auto& entry : audit_entries) {
        writer.begin_object();
        writer.write("id", entry.id.to_string());
        writer.write("profile_id", entry.profile_id.to_string());
        writer.write("version_id", entry.version_id.to_string());
        writer.write("action", device_backend_audit_action_name(entry.action));
        writer.write("actor", entry.actor);
        writer.write("summary", entry.summary);
        writer.write("timestamp_ms", entry.timestamp_ms);
        writer.write("detail", entry.detail);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();

    std::ofstream out(std::string(path), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return Status::io_error("Failed to open audit export path for writing", std::string(kDomain));
    }

    const std::string json = writer.to_string();
    out.write(json.data(), static_cast<std::streamsize>(json.size()));
    if (!out.good()) {
        return Status::io_error("Failed to write device backend audit export", std::string(kDomain));
    }
    return {};
}

} // namespace hola::render
