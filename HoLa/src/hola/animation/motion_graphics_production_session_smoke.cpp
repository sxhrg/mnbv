#include "hola/animation/motion_graphics_bridge.h"
#include "hola/animation/production_session.h"

#include "hola/core/json_reader.h"
#include "hola/core/lifecycle_kernel.h"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace hola;
using namespace hola::animation;
using namespace hola::core;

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

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_ok(Result<void> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

i64 require_json_i64(std::string_view json,
                     std::string_view key,
                     const std::string& message) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        fail(message + ": expected JSON object");
    }

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected JSON key");
        }

        const std::string current_key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (current_key == key) {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric JSON value for " + std::string(key));
            }
            return reader.integer_value();
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }

    fail(message + ": missing JSON key " + std::string(key));
}

i64 require_json_array_length(std::string_view json,
                              std::string_view key,
                              const std::string& message) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        fail(message + ": expected JSON object");
    }

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected JSON key");
        }

        const std::string current_key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (current_key == key) {
            if (value_token != JsonReader::Token::ArrayBegin) {
                fail(message + ": expected array JSON value for " + std::string(key));
            }

            i64 count = 0;
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    return count;
                }
                if (item_token == JsonReader::Token::Error) {
                    fail(message + ": " + reader.error_message());
                }

                ++count;
                if ((item_token == JsonReader::Token::ObjectBegin ||
                     item_token == JsonReader::Token::ArrayBegin) &&
                    !reader.skip_value().ok()) {
                    fail(message + ": failed to skip array item");
                }
            }
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }

    fail(message + ": missing JSON key " + std::string(key));
}

i64 require_root_array_length(std::string_view json, const std::string& message) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ArrayBegin) {
        fail(message + ": expected root JSON array");
    }

    i64 count = 0;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            return count;
        }
        if (token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        ++count;
        if ((token == JsonReader::Token::ObjectBegin ||
             token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip array value");
        }
    }
}

i64 require_session_fact_i64(const LifecycleKernel& lifecycle,
                             std::string_view key,
                             const std::string& message) {
    const std::string value = lifecycle.session_fact(key);
    if (value.empty()) {
        fail(message + ": missing session fact " + std::string(key));
    }

    try {
        return std::stoll(value);
    } catch (const std::exception&) {
        fail(message + ": invalid numeric session fact " + std::string(key) + "=" + value);
    }
    return 0;
}

MotionGraphicsTemplateDescriptor make_descriptor() {
    MotionGraphicsTemplateDescriptor descriptor;
    descriptor.template_name = "ProductionLowerThird";
    descriptor.category = "lower_third";
    descriptor.duration = 4.0;

    MotionGraphicsTemplateParameter title_text;
    title_text.name = "title_text";
    title_text.display_name = "Title Text";
    title_text.value_type = expr::ParamType::String;
    title_text.default_value = std::string("HoLa");

    MotionGraphicsTemplateParameter layout;
    layout.name = "layout";
    layout.display_name = "Layout";
    layout.value_type = expr::ParamType::String;
    layout.default_value = std::string("stacked");
    layout.choice_values = {"stacked", "inline"};
    layout.choice_display_names = {"Stacked", "Inline"};

    MotionGraphicsTemplateParameter accent_color;
    accent_color.name = "accent_color";
    accent_color.display_name = "Accent Color";
    accent_color.value_type = expr::ParamType::DoubleArray;
    accent_color.default_value = std::vector<f64>{0.12, 0.24, 0.36, 1.0};

    descriptor.parameters = {
        std::move(title_text),
        std::move(layout),
        std::move(accent_color),
    };

    MotionGraphicsObjectDescriptor title;
    title.role = "title";
    title.object_name = "Title";
    title.type_id = "hola.animation.motion_graphics.text";
    title.channels.push_back(
        {"text",
         expr::ParamType::String,
         MotionGraphicsValueSource::template_parameter("title_text")});
    title.channels.push_back(
        {"layout",
         expr::ParamType::String,
         MotionGraphicsValueSource::template_parameter("layout")});

    MotionGraphicsObjectDescriptor accent;
    accent.role = "accent";
    accent.object_name = "Accent";
    accent.type_id = "hola.animation.motion_graphics.shape";
    accent.channels.push_back(
        {"color_r",
         expr::ParamType::Double,
         MotionGraphicsValueSource::template_color_component("accent_color", 0)});
    accent.channels.push_back(
        {"color_g",
         expr::ParamType::Double,
         MotionGraphicsValueSource::template_color_component("accent_color", 1)});
    accent.channels.push_back(
        {"color_b",
         expr::ParamType::Double,
         MotionGraphicsValueSource::template_color_component("accent_color", 2)});
    accent.channels.push_back(
        {"color_a",
         expr::ParamType::Double,
         MotionGraphicsValueSource::template_color_component("accent_color", 3)});

    descriptor.elements = {
        std::move(title),
        std::move(accent),
    };
    return descriptor;
}

void require_motion_graphics_governance_counts(
    const MotionGraphicsGovernanceManifest& governance,
    const MotionGraphicsInstanceManifest& manifest,
    const std::string& message) {
    require(governance.total_instances == 1, message + ": expected one motion graphics instance");
    require(governance.total_objects == manifest.objects.size(),
            message + ": object count mismatch");
    require(governance.total_parameters == manifest.parameters.size(),
            message + ": parameter count mismatch");
    require(governance.total_parameter_channels == manifest.parameter_channels.size(),
            message + ": parameter channel count mismatch");
    require(governance.total_parameter_schema_channels == manifest.parameter_schema_channels.size(),
            message + ": parameter schema channel count mismatch");
    require(
        governance.total_parameter_component_channels ==
            manifest.parameter_component_channels.size(),
        message + ": parameter component channel count mismatch");
    require(governance.instances.size() == 1, message + ": governance instance list mismatch");

    const auto& entry = governance.instances.front();
    require(entry.root_object_id == manifest.root_object_id,
            message + ": root object id mismatch");
    require(entry.template_name == manifest.template_name,
            message + ": template name mismatch");
    require(entry.category == manifest.category,
            message + ": category mismatch");
    require(entry.object_count == manifest.objects.size(),
            message + ": entry object count mismatch");
    require(entry.parameter_count == manifest.parameters.size(),
            message + ": entry parameter count mismatch");
}

} // namespace

int main() {
    AnimationDocument document("Motion Graphics Production Session Smoke");
    const auto descriptor = make_descriptor();
    const auto manifest = require_ok(
        instantiate_motion_template(document, descriptor),
        "instantiate motion graphics template");

    LifecycleKernel lifecycle;
    AnimationProductionSession session(&document, &lifecycle);

    AnimationWorkspaceBindingContext workspace;
    workspace.binding_key = "animation.motion.smoke";
    workspace.display_name = "Motion Graphics Production Smoke";
    workspace.primary_path = "workspace/motion_graphics.hola";
    workspace.recovery_path = "workspace/motion_graphics.recovery";

    const auto snapshot = session.snapshot();
    require_motion_graphics_governance_counts(snapshot.governance.motion_graphics_manifest,
                                              manifest,
                                              "snapshot motion graphics governance");
    require(snapshot.summary.find("motion=1/" + std::to_string(manifest.objects.size()) + "/" +
                                      std::to_string(manifest.parameters.size())) !=
                std::string::npos,
            "snapshot summary missing motion graphics counts");

    const auto view = session.describe_workspace_entry(workspace);
    require(view.motion_graphics_instance_count == 1,
            "workspace view motion graphics instance count mismatch");
    require(view.motion_graphics_object_count == manifest.objects.size(),
            "workspace view motion graphics object count mismatch");
    require(view.motion_graphics_parameter_count == manifest.parameters.size(),
            "workspace view motion graphics parameter count mismatch");
    require(view.motion_graphics_parameter_channel_count == manifest.parameter_channels.size(),
            "workspace view motion graphics parameter channel count mismatch");
    require(view.motion_graphics_parameter_schema_channel_count ==
                manifest.parameter_schema_channels.size(),
            "workspace view motion graphics parameter schema channel count mismatch");
    require(view.motion_graphics_parameter_component_channel_count ==
                manifest.parameter_component_channels.size(),
            "workspace view motion graphics parameter component channel count mismatch");
    require(view.motion_graphics_instances.size() == 1,
            "workspace view motion graphics instances mismatch");
    require(view.motion_graphics_instances.front().template_name == descriptor.template_name,
            "workspace view motion graphics template name mismatch");
    require(require_json_i64(view.metadata_json,
                             "motion_graphics_instance_count",
                             "workspace metadata motion graphics instance count") == 1,
            "workspace metadata motion graphics instance count mismatch");
    require(require_json_i64(view.metadata_json,
                             "motion_graphics_object_count",
                             "workspace metadata motion graphics object count") ==
                static_cast<i64>(manifest.objects.size()),
            "workspace metadata motion graphics object count mismatch");
    require(require_json_i64(view.metadata_json,
                             "motion_graphics_parameter_count",
                             "workspace metadata motion graphics parameter count") ==
                static_cast<i64>(manifest.parameters.size()),
            "workspace metadata motion graphics parameter count mismatch");
    require(require_json_i64(view.metadata_json,
                             "motion_graphics_parameter_component_channel_count",
                             "workspace metadata motion graphics component helper count") ==
                static_cast<i64>(manifest.parameter_component_channels.size()),
            "workspace metadata motion graphics component helper count mismatch");
    require(require_json_array_length(view.metadata_json,
                                      "motion_graphics_instances",
                                      "workspace metadata motion graphics entries") == 1,
            "workspace metadata motion graphics entry array length mismatch");

    require_ok(session.sync_workspace_entry(workspace), "sync motion graphics workspace entry");
    require_ok(session.sync_session_facts(workspace.binding_key, workspace),
               "sync motion graphics session facts");

    const auto workspace_entry = lifecycle.workspace_entry(workspace.binding_key);
    require(workspace_entry.has_value(), "lifecycle workspace entry missing");
    require(require_json_i64(workspace_entry->metadata_json,
                             "motion_graphics_instance_count",
                             "lifecycle metadata motion graphics instance count") == 1,
            "lifecycle metadata motion graphics instance count mismatch");
    require(require_json_array_length(workspace_entry->metadata_json,
                                      "motion_graphics_instances",
                                      "lifecycle metadata motion graphics entries") == 1,
            "lifecycle metadata motion graphics entry array length mismatch");

    const std::string prefix = workspace.binding_key + ".";
    require(require_session_fact_i64(lifecycle,
                                     prefix + "motion_graphics_instance_count",
                                     "motion graphics session fact instance count") == 1,
            "motion graphics session fact instance count mismatch");
    require(require_session_fact_i64(lifecycle,
                                     prefix + "motion_graphics_object_count",
                                     "motion graphics session fact object count") ==
                static_cast<i64>(manifest.objects.size()),
            "motion graphics session fact object count mismatch");
    require(require_session_fact_i64(lifecycle,
                                     prefix + "motion_graphics_parameter_count",
                                     "motion graphics session fact parameter count") ==
                static_cast<i64>(manifest.parameters.size()),
            "motion graphics session fact parameter count mismatch");
    require(require_session_fact_i64(
                lifecycle,
                prefix + "motion_graphics_parameter_component_channel_count",
                "motion graphics session fact component helper count") ==
                static_cast<i64>(manifest.parameter_component_channels.size()),
            "motion graphics session fact component helper count mismatch");
    require(require_root_array_length(
                lifecycle.session_fact(prefix + "motion_graphics_instances_json"),
                "motion graphics instances session fact JSON") == 1,
            "motion graphics session fact entry array length mismatch");

    return 0;
}
