#include "hola/app/workspace_restore.h"
#include "hola/animation/production_session.h"
#include "hola/timeline/sequence.h"

#include "hola/core/json_reader.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::animation;
using namespace hola::app;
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

std::string require_json_string(std::string_view json,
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
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string JSON value for " + std::string(key));
            }
            return std::string(reader.string_value());
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }

    fail(message + ": missing JSON key " + std::string(key));
}

bool require_json_bool(std::string_view json,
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
            if (value_token != JsonReader::Token::Bool) {
                fail(message + ": expected bool JSON value for " + std::string(key));
            }
            return reader.bool_value();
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

i64 require_json_top_level_array_length(std::string_view json, const std::string& message) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ArrayBegin) {
        fail(message + ": expected top-level JSON array");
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
            fail(message + ": failed to skip top-level array item");
        }
    }
}

std::vector<std::string> parse_json_string_array(JsonReader& reader, const std::string& message) {
    std::vector<std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            return values;
        }
        if (token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }
        if (token != JsonReader::Token::String) {
            fail(message + ": expected string array item");
        }
        values.emplace_back(reader.string_value());
    }
}

std::vector<std::string> require_json_string_array(std::string_view json,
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
            return parse_json_string_array(reader, message);
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }

    fail(message + ": missing JSON key " + std::string(key));
}

std::vector<std::string> require_json_top_level_string_array(std::string_view json,
                                                             const std::string& message) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ArrayBegin) {
        fail(message + ": expected top-level JSON array");
    }
    return parse_json_string_array(reader, message);
}

i64 require_json_nested_i64(std::string_view json,
                            std::string_view key,
                            std::string_view nested_key,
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
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object JSON value for " + std::string(key));
            }
            while (true) {
                const auto nested_token = reader.next();
                if (nested_token == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (nested_token != JsonReader::Token::Key) {
                    fail(message + ": expected nested JSON key");
                }

                const std::string current_nested_key(reader.string_value());
                const auto nested_value_token = reader.next();
                if (nested_value_token == JsonReader::Token::Error) {
                    fail(message + ": " + reader.error_message());
                }
                if (current_nested_key == nested_key) {
                    if (nested_value_token != JsonReader::Token::Number) {
                        fail(message + ": expected numeric nested JSON value for " +
                             std::string(nested_key));
                    }
                    return reader.integer_value();
                }
                if ((nested_value_token == JsonReader::Token::ObjectBegin ||
                     nested_value_token == JsonReader::Token::ArrayBegin) &&
                    !reader.skip_value().ok()) {
                    fail(message + ": failed to skip nested JSON value");
                }
            }
            fail(message + ": missing nested JSON key " + std::string(nested_key));
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }

    fail(message + ": missing JSON key " + std::string(key));
}

bool require_json_nested_bool(std::string_view json,
                              std::string_view key,
                              std::string_view nested_key,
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
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object JSON value for " + std::string(key));
            }
            while (true) {
                const auto nested_token = reader.next();
                if (nested_token == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (nested_token != JsonReader::Token::Key) {
                    fail(message + ": expected nested JSON key");
                }

                const std::string current_nested_key(reader.string_value());
                const auto nested_value_token = reader.next();
                if (nested_value_token == JsonReader::Token::Error) {
                    fail(message + ": " + reader.error_message());
                }
                if (current_nested_key == nested_key) {
                    if (nested_value_token != JsonReader::Token::Bool) {
                        fail(message + ": expected bool nested JSON value for " +
                             std::string(nested_key));
                    }
                    return reader.bool_value();
                }
                if ((nested_value_token == JsonReader::Token::ObjectBegin ||
                     nested_value_token == JsonReader::Token::ArrayBegin) &&
                    !reader.skip_value().ok()) {
                    fail(message + ": failed to skip nested JSON value");
                }
            }
            fail(message + ": missing nested JSON key " + std::string(nested_key));
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }

    fail(message + ": missing JSON key " + std::string(key));
}

i64 require_json_nested_array_length(std::string_view json,
                                     std::string_view key,
                                     std::string_view nested_key,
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
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object JSON value for " + std::string(key));
            }
            while (true) {
                const auto nested_token = reader.next();
                if (nested_token == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (nested_token != JsonReader::Token::Key) {
                    fail(message + ": expected nested JSON key");
                }

                const std::string current_nested_key(reader.string_value());
                const auto nested_value_token = reader.next();
                if (nested_value_token == JsonReader::Token::Error) {
                    fail(message + ": " + reader.error_message());
                }
                if (current_nested_key == nested_key) {
                    if (nested_value_token != JsonReader::Token::ArrayBegin) {
                        fail(message + ": expected nested array JSON value for " +
                             std::string(nested_key));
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
                            fail(message + ": failed to skip nested array item");
                        }
                    }
                }
                if ((nested_value_token == JsonReader::Token::ObjectBegin ||
                     nested_value_token == JsonReader::Token::ArrayBegin) &&
                    !reader.skip_value().ok()) {
                    fail(message + ": failed to skip nested JSON value");
                }
            }
            fail(message + ": missing nested JSON key " + std::string(nested_key));
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }

    fail(message + ": missing JSON key " + std::string(key));
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

bool has_audit_event(const std::vector<AuditEntry>& audit_log,
                     std::string_view action,
                     std::string_view detail_fragment = {}) {
    return std::any_of(
        audit_log.begin(),
        audit_log.end(),
        [&](const AuditEntry& entry) {
            return entry.action == action &&
                   (detail_fragment.empty() ||
                    entry.detail.find(detail_fragment) != std::string::npos);
        });
}

std::vector<std::string> stable_id_strings(const std::vector<StableId>& ids) {
    std::vector<std::string> values;
    values.reserve(ids.size());
    for (const auto& id : ids) {
        values.push_back(id.to_string());
    }
    return values;
}

std::vector<std::string> address_strings(const std::vector<expr::ParameterAddress>& addresses) {
    std::vector<std::string> values;
    values.reserve(addresses.size());
    for (const auto& address : addresses) {
        values.push_back(expr::address_to_string(address));
    }
    return values;
}

void require_string_set_matches(std::vector<std::string> actual,
                                std::vector<std::string> expected,
                                const std::string& message) {
    std::sort(actual.begin(), actual.end());
    std::sort(expected.begin(), expected.end());
    require(actual == expected, message + ": string set mismatch");
}

void require_workflow_subject_scope_matches(const AnimationWorkflowCommitReport& report,
                                            const std::vector<StableId>& expected_subject_ids,
                                            const std::vector<expr::ParameterAddress>& expected_addresses,
                                            const std::string& message) {
    require_string_set_matches(
        stable_id_strings(report.subject_ids),
        stable_id_strings(expected_subject_ids),
        message + ": subject_ids");
    require_string_set_matches(
        address_strings(report.subject_addresses),
        address_strings(expected_addresses),
        message + ": subject_addresses");
}

void require_workflow_subject_scope_matches(const AnimationWorkspaceEntryView& view,
                                            const std::vector<StableId>& expected_subject_ids,
                                            const std::vector<expr::ParameterAddress>& expected_addresses,
                                            const std::string& message) {
    require_string_set_matches(
        stable_id_strings(view.last_workflow_subject_ids),
        stable_id_strings(expected_subject_ids),
        message + ": last_workflow_subject_ids");
    require_string_set_matches(
        address_strings(view.last_workflow_subject_addresses),
        address_strings(expected_addresses),
        message + ": last_workflow_subject_addresses");
}

void require_last_workflow_surface_matches(const AnimationWorkflowCommitReport& report,
                                           const AnimationWorkspaceEntryView& view,
                                           const std::string& message) {
    require(view.last_workflow_id == report.workflow_id,
            message + ": last_workflow_id mismatch");
    require(view.last_workflow_key == report.workflow_key,
            message + ": last_workflow_key mismatch");
    require(view.last_workflow_actor == report.actor,
            message + ": last_workflow_actor mismatch");
    require(view.last_workflow_kind == report.kind,
            message + ": last_workflow_kind mismatch");
    require(view.last_workflow_baseline_revision == report.baseline_revision,
            message + ": last_workflow_baseline_revision mismatch");
    require(view.last_workflow_committed_revision == report.committed_revision,
            message + ": last_workflow_committed_revision mismatch");
    require(view.last_workflow_baseline_recovery_id == report.baseline_recovery_id,
            message + ": last_workflow_baseline_recovery_id mismatch");
    require(view.last_version_id == report.version_id,
            message + ": last_version_id mismatch");
    require(view.last_workflow_started_at_ms == report.started_at_ms,
            message + ": last_workflow_started_at_ms mismatch");
}

void require_governance_background_counts(const GovernanceReport& report,
                                          u32 pending,
                                          u32 completed,
                                          u32 failed,
                                          u32 cancelled,
                                          const std::string& message) {
    require(report.pending_background_tasks == pending,
            message + ": pending_background_tasks mismatch");
    require(report.completed_background_tasks == completed,
            message + ": completed_background_tasks mismatch");
    require(report.failed_background_tasks == failed,
            message + ": failed_background_tasks mismatch");
    require(report.cancelled_background_tasks == cancelled,
            message + ": cancelled_background_tasks mismatch");
}

void require_time_property_counts(const TimePropertyManifest& manifest,
                                  u32 total,
                                  u32 timed,
                                  u32 bridgeable,
                                  u32 blocked,
                                  bool fully_bridgeable,
                                  const std::string& message) {
    require(manifest.total_channels == total,
            message + ": time_property total_channels mismatch");
    require(manifest.timed_channels == timed,
            message + ": time_property timed_channels mismatch");
    require(manifest.bridgeable_channels == bridgeable,
            message + ": time_property bridgeable_channels mismatch");
    require(manifest.blocked_channels == blocked,
            message + ": time_property blocked_channels mismatch");
    require(manifest.fully_bridgeable == fully_bridgeable,
            message + ": time_property fully_bridgeable mismatch");
}

void require_time_bridge_application_counts(const TimeBridgeApplicationManifest& manifest,
                                            u32 total,
                                            u32 ready,
                                            u32 blocked,
                                            bool fully_resolved,
                                            const std::string& message) {
    require(manifest.total_entries == total,
            message + ": time_bridge total_entries mismatch");
    require(manifest.ready_entries == ready,
            message + ": time_bridge ready_entries mismatch");
    require(manifest.blocked_entries == blocked,
            message + ": time_bridge blocked_entries mismatch");
    require(manifest.fully_resolved == fully_resolved,
            message + ": time_bridge fully_resolved mismatch");
}

std::string stable_id_text(const StableId& id) {
    return id.is_nil() ? std::string() : id.to_string();
}

const char* source_kind_name(SourceKind kind) {
    switch (kind) {
    case SourceKind::Static: return "static";
    case SourceKind::Curve: return "curve";
    case SourceKind::Expression: return "expression";
    }
    return "unknown";
}

const char* channel_time_wrap_mode_name(TimeWrapMode wrap) {
    switch (wrap) {
    case TimeWrapMode::Clamp: return "clamp";
    case TimeWrapMode::Loop: return "loop";
    case TimeWrapMode::PingPong: return "ping_pong";
    }
    return "unknown";
}

const char* nested_time_wrap_contract_name(node::TimeWrapContract wrap) {
    switch (wrap) {
    case node::TimeWrapContract::Clamp: return "clamp";
    case node::TimeWrapContract::Loop: return "loop";
    case node::TimeWrapContract::PingPong: return "ping_pong";
    }
    return "unknown";
}

void require_json_f64_token(JsonReader& reader,
                            JsonReader::Token token,
                            f64 expected,
                            const std::string& message) {
    if (token != JsonReader::Token::Number) {
        fail(message + ": expected numeric JSON value");
    }
    if (std::abs(reader.number_value() - expected) > 1e-9) {
        fail(message + ": numeric JSON value mismatch");
    }
}

void require_rational_json_object_matches(JsonReader& reader,
                                          const Rational& expected,
                                          const std::string& message) {
    i64 num = 0;
    i64 den = 1;
    bool has_num = false;
    bool has_den = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected rational JSON key");
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (key == "num") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric rational numerator");
            }
            num = reader.integer_value();
            has_num = true;
            continue;
        }
        if (key == "den") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric rational denominator");
            }
            den = reader.integer_value();
            has_den = true;
            continue;
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip rational JSON value");
        }
    }

    require(has_num, message + ": missing rational numerator");
    require(has_den, message + ": missing rational denominator");
    require(num == expected.num(), message + ": rational numerator mismatch");
    require(den == expected.den(), message + ": rational denominator mismatch");
}

void require_time_model_json_object_matches(JsonReader& reader,
                                            const ChannelTimeModel& expected,
                                            const std::string& message) {
    bool has_enabled = false;
    bool has_offset = false;
    bool has_scale = false;
    bool has_range_start = false;
    bool has_range_end = false;
    bool has_wrap = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected time_model JSON key");
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (key == "enabled") {
            if (value_token != JsonReader::Token::Bool) {
                fail(message + ": expected bool time_model.enabled");
            }
            require(reader.bool_value() == expected.enabled,
                    message + ": time_model.enabled mismatch");
            has_enabled = true;
            continue;
        }
        if (key == "offset") {
            require_json_f64_token(reader, value_token, expected.offset,
                                   message + ": time_model.offset");
            has_offset = true;
            continue;
        }
        if (key == "scale") {
            require_json_f64_token(reader, value_token, expected.scale,
                                   message + ": time_model.scale");
            has_scale = true;
            continue;
        }
        if (key == "range_start") {
            require_json_f64_token(reader, value_token, expected.range_start,
                                   message + ": time_model.range_start");
            has_range_start = true;
            continue;
        }
        if (key == "range_end") {
            require_json_f64_token(reader, value_token, expected.range_end,
                                   message + ": time_model.range_end");
            has_range_end = true;
            continue;
        }
        if (key == "wrap") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string time_model.wrap");
            }
            require(std::string(reader.string_value()) ==
                        channel_time_wrap_mode_name(expected.wrap),
                    message + ": time_model.wrap mismatch");
            has_wrap = true;
            continue;
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip time_model JSON value");
        }
    }

    require(has_enabled, message + ": missing time_model.enabled");
    require(has_offset, message + ": missing time_model.offset");
    require(has_scale, message + ": missing time_model.scale");
    require(has_range_start, message + ": missing time_model.range_start");
    require(has_range_end, message + ": missing time_model.range_end");
    require(has_wrap, message + ": missing time_model.wrap");
}

void require_nested_time_map_json_object_matches(JsonReader& reader,
                                                 const node::NestedTimeMap& expected,
                                                 const std::string& message) {
    bool has_container_in = false;
    bool has_source_in = false;
    bool has_duration = false;
    bool has_source_duration = false;
    bool has_speed = false;
    bool has_wrap = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected nested_time_map JSON key");
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (key == "container_in") {
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object nested_time_map.container_in");
            }
            require_rational_json_object_matches(reader,
                                                 expected.container_in,
                                                 message + ": nested_time_map.container_in");
            has_container_in = true;
            continue;
        }
        if (key == "source_in") {
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object nested_time_map.source_in");
            }
            require_rational_json_object_matches(reader,
                                                 expected.source_in,
                                                 message + ": nested_time_map.source_in");
            has_source_in = true;
            continue;
        }
        if (key == "duration") {
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object nested_time_map.duration");
            }
            require_rational_json_object_matches(reader,
                                                 expected.duration,
                                                 message + ": nested_time_map.duration");
            has_duration = true;
            continue;
        }
        if (key == "source_duration") {
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object nested_time_map.source_duration");
            }
            require_rational_json_object_matches(reader,
                                                 expected.source_duration,
                                                 message + ": nested_time_map.source_duration");
            has_source_duration = true;
            continue;
        }
        if (key == "speed") {
            require_json_f64_token(reader, value_token, expected.speed,
                                   message + ": nested_time_map.speed");
            has_speed = true;
            continue;
        }
        if (key == "wrap") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string nested_time_map.wrap");
            }
            require(std::string(reader.string_value()) ==
                        nested_time_wrap_contract_name(expected.wrap),
                    message + ": nested_time_map.wrap mismatch");
            has_wrap = true;
            continue;
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip nested_time_map JSON value");
        }
    }

    require(has_container_in, message + ": missing nested_time_map.container_in");
    require(has_source_in, message + ": missing nested_time_map.source_in");
    require(has_duration, message + ": missing nested_time_map.duration");
    require(has_source_duration, message + ": missing nested_time_map.source_duration");
    require(has_speed, message + ": missing nested_time_map.speed");
    require(has_wrap, message + ": missing nested_time_map.wrap");
}

void require_time_property_json_object_matches(JsonReader& reader,
                                               const TimePropertyBridgeEntry& expected,
                                               const std::string& message) {
    bool has_object_id = false;
    bool has_channel_id = false;
    bool has_object_name = false;
    bool has_address = false;
    bool has_alias = false;
    bool has_source_kind = false;
    bool has_value_type = false;
    bool has_timed = false;
    bool has_bridgeable = false;
    bool has_status_ok = false;
    bool has_status = false;
    bool has_time_model = false;
    bool has_nested_time_map = false;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected time property JSON key");
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (key == "object_id") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string object_id");
            }
            require(std::string(reader.string_value()) == stable_id_text(expected.object_id),
                    message + ": object_id mismatch");
            has_object_id = true;
            continue;
        }
        if (key == "channel_id") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string channel_id");
            }
            require(std::string(reader.string_value()) == stable_id_text(expected.channel_id),
                    message + ": channel_id mismatch");
            has_channel_id = true;
            continue;
        }
        if (key == "object_name") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string object_name");
            }
            require(std::string(reader.string_value()) == expected.object_name,
                    message + ": object_name mismatch");
            has_object_name = true;
            continue;
        }
        if (key == "address") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string address");
            }
            require(std::string(reader.string_value()) == expr::address_to_string(expected.address),
                    message + ": address mismatch");
            has_address = true;
            continue;
        }
        if (key == "alias") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string alias");
            }
            require(std::string(reader.string_value()) == expected.alias,
                    message + ": alias mismatch");
            has_alias = true;
            continue;
        }
        if (key == "source_kind") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string source_kind");
            }
            require(std::string(reader.string_value()) == source_kind_name(expected.source_kind),
                    message + ": source_kind mismatch");
            has_source_kind = true;
            continue;
        }
        if (key == "value_type") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string value_type");
            }
            require(std::string(reader.string_value()) == expr::type_name(expected.value_type),
                    message + ": value_type mismatch");
            has_value_type = true;
            continue;
        }
        if (key == "timed") {
            if (value_token != JsonReader::Token::Bool) {
                fail(message + ": expected bool timed");
            }
            require(reader.bool_value() == expected.timed,
                    message + ": timed mismatch");
            has_timed = true;
            continue;
        }
        if (key == "bridgeable") {
            if (value_token != JsonReader::Token::Bool) {
                fail(message + ": expected bool bridgeable");
            }
            require(reader.bool_value() == expected.bridgeable,
                    message + ": bridgeable mismatch");
            has_bridgeable = true;
            continue;
        }
        if (key == "status_ok") {
            if (value_token != JsonReader::Token::Bool) {
                fail(message + ": expected bool status_ok");
            }
            require(reader.bool_value() == expected.status.ok(),
                    message + ": status_ok mismatch");
            has_status_ok = true;
            continue;
        }
        if (key == "status") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string status");
            }
            require(std::string(reader.string_value()) == expected.status.to_string(),
                    message + ": status mismatch");
            has_status = true;
            continue;
        }
        if (key == "time_model") {
            if (value_token != JsonReader::Token::ObjectBegin) {
                fail(message + ": expected object time_model");
            }
            require_time_model_json_object_matches(reader,
                                                   expected.time_model,
                                                   message + ": time_model");
            has_time_model = true;
            continue;
        }
        if (key == "nested_time_map") {
            if (!expected.nested_time_map.has_value()) {
                if (value_token != JsonReader::Token::Null) {
                    fail(message + ": expected null nested_time_map");
                }
            } else {
                if (value_token != JsonReader::Token::ObjectBegin) {
                    fail(message + ": expected object nested_time_map");
                }
                require_nested_time_map_json_object_matches(reader,
                                                            *expected.nested_time_map,
                                                            message + ": nested_time_map");
            }
            has_nested_time_map = true;
            continue;
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip time property JSON value");
        }
    }

    require(has_object_id, message + ": missing object_id");
    require(has_channel_id, message + ": missing channel_id");
    require(has_object_name, message + ": missing object_name");
    require(has_address, message + ": missing address");
    require(has_alias, message + ": missing alias");
    require(has_source_kind, message + ": missing source_kind");
    require(has_value_type, message + ": missing value_type");
    require(has_timed, message + ": missing timed");
    require(has_bridgeable, message + ": missing bridgeable");
    require(has_status_ok, message + ": missing status_ok");
    require(has_status, message + ": missing status");
    require(has_time_model, message + ": missing time_model");
    require(has_nested_time_map, message + ": missing nested_time_map");
}

void require_time_property_array_matches(JsonReader& reader,
                                         const std::vector<TimePropertyBridgeEntry>& expected,
                                         const std::string& message) {
    size_t index = 0;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            break;
        }
        if (token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }
        if (token != JsonReader::Token::ObjectBegin) {
            fail(message + ": expected time property object");
        }
        if (index >= expected.size()) {
            fail(message + ": unexpected extra time property entry");
        }
        require_time_property_json_object_matches(
            reader,
            expected[index],
            message + ": time_property[" + std::to_string(index) + "]");
        ++index;
    }
    require(index == expected.size(), message + ": time property count mismatch");
}

void require_time_property_metadata(std::string_view metadata_json,
                                    const std::vector<TimePropertyBridgeEntry>& expected,
                                    const std::string& message) {
    JsonReader reader(metadata_json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        fail(message + ": expected metadata JSON object");
    }

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected metadata JSON key");
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (key == "time_properties") {
            if (value_token != JsonReader::Token::ArrayBegin) {
                fail(message + ": expected time_properties array");
            }
            require_time_property_array_matches(reader, expected, message);
            return;
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip metadata JSON value");
        }
    }

    fail(message + ": missing time_properties array");
}

void require_time_property_json_fact(std::string_view json,
                                     const std::vector<TimePropertyBridgeEntry>& expected,
                                     const std::string& message) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ArrayBegin) {
        fail(message + ": expected top-level JSON array");
    }
    require_time_property_array_matches(reader, expected, message);
}

void require_summary_background_counts(std::string_view summary,
                                       u32 pending,
                                       u32 completed,
                                       u32 failed,
                                       u32 cancelled,
                                       const std::string& message) {
    const std::string expected =
        "tasks=" + std::to_string(pending) +
        "/" + std::to_string(completed) +
        "/" + std::to_string(failed) +
        "/" + std::to_string(cancelled);
    require(std::string(summary).find(expected) != std::string::npos,
            message + ": missing summary background counts " + expected);
}

void require_summary_time_property_counts(std::string_view summary,
                                          u32 bridgeable,
                                          u32 timed,
                                          const std::string& message) {
    const std::string expected =
        "time=" + std::to_string(bridgeable) + "/" + std::to_string(timed);
    require(std::string(summary).find(expected) != std::string::npos,
            message + ": missing summary time counts " + expected);
}

void require_summary_time_bridge_counts(std::string_view summary,
                                        u32 ready,
                                        u32 total,
                                        const std::string& message) {
    const std::string expected =
        "time_bridge=" + std::to_string(ready) + "/" + std::to_string(total);
    require(std::string(summary).find(expected) != std::string::npos,
            message + ": missing summary time bridge counts " + expected);
}

void require_summary_runtime_health(std::string_view summary,
                                    i32 failed_bindings,
                                    i32 bindings_needing_recovery,
                                    u32 total_recovery_count,
                                    bool runtime_status_ok,
                                    const std::string& message) {
    const std::string expected_failures =
        "runtime_failures=" + std::to_string(failed_bindings);
    require(std::string(summary).find(expected_failures) != std::string::npos,
            message + ": missing summary runtime failures " + expected_failures);

    const std::string expected_recovery =
        "runtime_recovery=" + std::to_string(bindings_needing_recovery) +
        "/" + std::to_string(total_recovery_count);
    require(std::string(summary).find(expected_recovery) != std::string::npos,
            message + ": missing summary runtime recovery " + expected_recovery);

    const std::string expected_status =
        "runtime_status_ok=" + std::string(runtime_status_ok ? "true" : "false");
    require(std::string(summary).find(expected_status) != std::string::npos,
            message + ": missing summary runtime status " + expected_status);
}

void require_status_matches(const Status& actual,
                            const Status& expected,
                            const std::string& message) {
    require(actual.ok() == expected.ok(), message + ": status.ok mismatch");
    require(actual.to_string() == expected.to_string(), message + ": status mismatch");
}

void require_runtime_binding_health_matches(const expr::RuntimeBindingHealth& actual,
                                            const expr::RuntimeBindingHealth& expected,
                                            const std::string& message) {
    require(expr::address_to_string(actual.address) == expr::address_to_string(expected.address),
            message + ": address mismatch");
    require(actual.alias == expected.alias, message + ": alias mismatch");
    require(actual.status.ok() == expected.status.ok(), message + ": status.ok mismatch");
    require(actual.status.to_string() == expected.status.to_string(),
            message + ": status mismatch");
    require(actual.last_failure_reason == expected.last_failure_reason,
            message + ": last_failure_reason mismatch");
    require(actual.enabled == expected.enabled, message + ": enabled mismatch");
    require(actual.compiled == expected.compiled, message + ": compiled mismatch");
    require(actual.needs_recovery == expected.needs_recovery,
            message + ": needs_recovery mismatch");
    require(actual.recoverable == expected.recoverable, message + ": recoverable mismatch");
    require(actual.has_last_context == expected.has_last_context,
            message + ": has_last_context mismatch");
    require(actual.evaluation_count == expected.evaluation_count,
            message + ": evaluation_count mismatch");
    require(actual.recovery_count == expected.recovery_count,
            message + ": recovery_count mismatch");
}

void require_runtime_diagnostic_matches(const expr::RuntimeDiagnostic& actual,
                                        const expr::RuntimeDiagnostic& expected,
                                        const std::string& message) {
    require(actual.severity == expected.severity, message + ": severity mismatch");
    require(actual.status.ok() == expected.status.ok(), message + ": status.ok mismatch");
    require(actual.status.to_string() == expected.status.to_string(),
            message + ": status mismatch");
    require(expr::address_to_string(actual.address) == expr::address_to_string(expected.address),
            message + ": address mismatch");
    require(actual.alias == expected.alias, message + ": alias mismatch");
    require(actual.stage == expected.stage, message + ": stage mismatch");
    require(actual.message == expected.message, message + ": message mismatch");
    require(actual.recoverable == expected.recoverable,
            message + ": recoverable mismatch");
    require(actual.recovered == expected.recovered, message + ": recovered mismatch");
    require(actual.timestamp_ms == expected.timestamp_ms, message + ": timestamp_ms mismatch");
}

void require_runtime_summary_matches(const expr::RuntimeEvaluationSummary& actual,
                                     const expr::RuntimeEvaluationSummary& expected,
                                     const std::string& message) {
    require(actual.total_bindings == expected.total_bindings,
            message + ": total_bindings mismatch");
    require(actual.evaluated_bindings == expected.evaluated_bindings,
            message + ": evaluated_bindings mismatch");
    require(actual.disabled_bindings == expected.disabled_bindings,
            message + ": disabled_bindings mismatch");
    require(actual.failed_bindings == expected.failed_bindings,
            message + ": failed_bindings mismatch");
    require(actual.recovered_bindings == expected.recovered_bindings,
            message + ": recovered_bindings mismatch");
    require(actual.started_at_ms == expected.started_at_ms,
            message + ": started_at_ms mismatch");
    require(actual.finished_at_ms == expected.finished_at_ms,
            message + ": finished_at_ms mismatch");
    require(actual.status.ok() == expected.status.ok(), message + ": status.ok mismatch");
    require(actual.status.to_string() == expected.status.to_string(),
            message + ": status mismatch");
    require(actual.order.size() == expected.order.size(), message + ": order size mismatch");
    for (size_t index = 0; index < actual.order.size(); ++index) {
        require(expr::address_to_string(actual.order[index]) ==
                    expr::address_to_string(expected.order[index]),
                message + ": order mismatch at index " + std::to_string(index));
    }
}

void require_workspace_view_governance_parity(const AnimationWorkspaceEntryView& view,
                                              const AnimationGovernanceSnapshot& snapshot,
                                              const std::string& message) {
    require(view.object_count == snapshot.governance.object_count,
            message + ": object_count mismatch");
    require(view.channel_count == snapshot.governance.channel_count,
            message + ": channel_count mismatch");
    require(view.version_count == snapshot.governance.version_count,
            message + ": version_count mismatch");
    require(view.recovery_point_count == snapshot.governance.recovery_point_count,
            message + ": recovery_point_count mismatch");
    require(view.last_recovered == snapshot.last_recovered,
            message + ": last_recovered mismatch");
    require(view.lifecycle_bound_objects == snapshot.governance.lifecycle_bound_objects,
            message + ": lifecycle_bound_objects mismatch");
    require(view.bridge_total == snapshot.governance.bridge_manifest.total_entries,
            message + ": bridge_total mismatch");
    require(view.bridge_resolved == snapshot.governance.bridge_manifest.resolved_entries,
            message + ": bridge_resolved mismatch");
    require(view.bridge_unresolved == snapshot.governance.bridge_manifest.unresolved_entries,
            message + ": bridge_unresolved mismatch");
    require(view.time_property_total_channels ==
                snapshot.governance.time_property_manifest.total_channels,
            message + ": time_property_total_channels mismatch");
    require(view.time_property_timed_channels ==
                snapshot.governance.time_property_manifest.timed_channels,
            message + ": time_property_timed_channels mismatch");
    require(view.time_property_bridgeable_channels ==
                snapshot.governance.time_property_manifest.bridgeable_channels,
            message + ": time_property_bridgeable_channels mismatch");
    require(view.time_property_blocked_channels ==
                snapshot.governance.time_property_manifest.blocked_channels,
            message + ": time_property_blocked_channels mismatch");
    require(view.time_property_fully_bridgeable ==
                snapshot.governance.time_property_manifest.fully_bridgeable,
            message + ": time_property_fully_bridgeable mismatch");
    require(view.time_properties.size() ==
                snapshot.governance.time_property_manifest.channels.size(),
            message + ": time_properties size mismatch");
    for (size_t index = 0; index < view.time_properties.size(); ++index) {
        const auto& view_entry = view.time_properties[index];
        const auto& snapshot_entry = snapshot.governance.time_property_manifest.channels[index];
        require(view_entry.object_id == snapshot_entry.object_id,
                message + ": time_properties object_id mismatch");
        require(view_entry.channel_id == snapshot_entry.channel_id,
                message + ": time_properties channel_id mismatch");
        require(expr::address_to_string(view_entry.address) ==
                    expr::address_to_string(snapshot_entry.address),
                message + ": time_properties address mismatch");
        require(view_entry.alias == snapshot_entry.alias,
                message + ": time_properties alias mismatch");
        require(view_entry.timed == snapshot_entry.timed,
                message + ": time_properties timed mismatch");
        require(view_entry.bridgeable == snapshot_entry.bridgeable,
                message + ": time_properties bridgeable mismatch");
        require(view_entry.status.ok() == snapshot_entry.status.ok(),
                message + ": time_properties status mismatch");
        require(view_entry.nested_time_map.has_value() ==
                    snapshot_entry.nested_time_map.has_value(),
                message + ": time_properties nested_time_map presence mismatch");
        if (view_entry.nested_time_map.has_value() && snapshot_entry.nested_time_map.has_value()) {
            require(view_entry.nested_time_map->duration ==
                        snapshot_entry.nested_time_map->duration,
                    message + ": time_properties nested duration mismatch");
            require(view_entry.nested_time_map->source_duration ==
                        snapshot_entry.nested_time_map->source_duration,
                    message + ": time_properties nested source duration mismatch");
        }
    }
    require(view.time_bridge_total_entries ==
                snapshot.governance.time_bridge_application_manifest.total_entries,
            message + ": time_bridge_total_entries mismatch");
    require(view.time_bridge_ready_entries ==
                snapshot.governance.time_bridge_application_manifest.ready_entries,
            message + ": time_bridge_ready_entries mismatch");
    require(view.time_bridge_blocked_entries ==
                snapshot.governance.time_bridge_application_manifest.blocked_entries,
            message + ": time_bridge_blocked_entries mismatch");
    require(view.time_bridge_fully_resolved ==
                snapshot.governance.time_bridge_application_manifest.fully_resolved,
            message + ": time_bridge_fully_resolved mismatch");
    require(view.time_bridge_entries.size() ==
                snapshot.governance.time_bridge_application_manifest.entries.size(),
            message + ": time_bridge_entries size mismatch");
    for (size_t index = 0; index < view.time_bridge_entries.size(); ++index) {
        const auto& view_entry = view.time_bridge_entries[index];
        const auto& snapshot_entry =
            snapshot.governance.time_bridge_application_manifest.entries[index];
        require(expr::address_to_string(view_entry.property.address) ==
                    expr::address_to_string(snapshot_entry.property.address),
                message + ": time_bridge_entries property address mismatch");
        require(view_entry.property.bridgeable == snapshot_entry.property.bridgeable,
                message + ": time_bridge_entries property bridgeable mismatch");
        require(view_entry.bridge.has_value() == snapshot_entry.bridge.has_value(),
                message + ": time_bridge_entries bridge presence mismatch");
        require(view_entry.ready == snapshot_entry.ready,
                message + ": time_bridge_entries ready mismatch");
        require(view_entry.status.ok() == snapshot_entry.status.ok(),
                message + ": time_bridge_entries status mismatch");
    }
    require(view.runtime_bindings_needing_recovery ==
                snapshot.governance.runtime_health.bindings_needing_recovery,
            message + ": runtime_bindings_needing_recovery mismatch");
    require(view.runtime_total_bindings == snapshot.governance.runtime_health.total_bindings,
            message + ": runtime_total_bindings mismatch");
    require(view.runtime_compiled_bindings == snapshot.governance.runtime_health.compiled_bindings,
            message + ": runtime_compiled_bindings mismatch");
    require(view.runtime_disabled_bindings == snapshot.governance.runtime_health.disabled_bindings,
            message + ": runtime_disabled_bindings mismatch");
    require(view.runtime_failed_bindings ==
                snapshot.governance.runtime_health.failed_bindings,
            message + ": runtime_failed_bindings mismatch");
    require(view.runtime_recovered_bindings ==
                snapshot.governance.runtime_health.recovered_bindings,
            message + ": runtime_recovered_bindings mismatch");
    require(view.runtime_total_recovery_count ==
                snapshot.governance.runtime_health.total_recovery_count,
            message + ": runtime_total_recovery_count mismatch");
    require(view.runtime_has_errors == snapshot.governance.runtime_health.has_errors,
            message + ": runtime_has_errors mismatch");
    require(view.runtime_recovery_required ==
                snapshot.governance.runtime_health.recovery_required,
            message + ": runtime_recovery_required mismatch");
    require(view.runtime_bindings.size() == snapshot.governance.runtime_health.bindings.size(),
            message + ": runtime_bindings size mismatch");
    for (size_t index = 0; index < view.runtime_bindings.size(); ++index) {
        require_runtime_binding_health_matches(
            view.runtime_bindings[index],
            snapshot.governance.runtime_health.bindings[index],
            message + ": runtime_bindings[" + std::to_string(index) + "]");
    }
    require(view.runtime_diagnostics.size() == snapshot.governance.runtime_health.diagnostics.size(),
            message + ": runtime_diagnostics size mismatch");
    for (size_t index = 0; index < view.runtime_diagnostics.size(); ++index) {
        require_runtime_diagnostic_matches(
            view.runtime_diagnostics[index],
            snapshot.governance.runtime_health.diagnostics[index],
            message + ": runtime_diagnostics[" + std::to_string(index) + "]");
    }
    require_runtime_summary_matches(
        view.runtime_last_summary,
        snapshot.governance.runtime_health.last_summary,
        message + ": runtime_last_summary");
    require_status_matches(view.runtime_status,
                           snapshot.governance.runtime_health.status,
                           message + ": runtime_status");
    require(view.has_blockers == snapshot.governance.has_blockers,
            message + ": has_blockers mismatch");
    require(view.non_destructive_ready == snapshot.governance.non_destructive_ready,
            message + ": non_destructive_ready mismatch");
    require(view.batch_ready == snapshot.governance.batch_ready,
            message + ": batch_ready mismatch");
    require(view.delivery_ready == snapshot.governance.delivery_ready,
            message + ": delivery_ready mismatch");
    require(view.module_state == snapshot.module_state,
            message + ": module_state mismatch");
    require(view.summary == snapshot.summary,
            message + ": summary mismatch");
}

const AnimationBackgroundTaskSummary& require_background_task_summary(
    const std::vector<AnimationBackgroundTaskSummary>& summaries,
    const StableId& task_id,
    const std::string& message) {
    const auto it = std::find_if(
        summaries.begin(),
        summaries.end(),
        [&](const AnimationBackgroundTaskSummary& summary) {
            return summary.task_id == task_id;
        });
    if (it == summaries.end()) {
        fail(message + ": missing background task summary " + task_id.to_string());
    }
    return *it;
}

void require_background_task_summary_matches(const AnimationBackgroundTaskSummary& summary,
                                             const BackgroundTask& task,
                                             const std::string& message) {
    require(summary.task_id == task.task_id, message + ": task_id mismatch");
    require(summary.name == task.name, message + ": name mismatch");
    require(summary.label == (task.request.label.empty() ? task.name : task.request.label),
            message + ": label mismatch");
    require(summary.state == task.state, message + ": state mismatch");
    require(summary.processed_targets == task.processed_targets,
            message + ": processed_targets mismatch");
    require(summary.total_targets == task.total_targets,
            message + ": total_targets mismatch");
    require(summary.evaluated_count ==
                (task.report.has_value() ? task.report->evaluated_count : 0),
            message + ": evaluated_count mismatch");
    require(summary.recovered_count ==
                (task.report.has_value() ? task.report->recovered_count : 0),
            message + ": recovered_count mismatch");
    require(summary.created_at_ms == task.created_at_ms,
            message + ": created_at_ms mismatch");
    require(summary.started_at_ms == task.started_at_ms,
            message + ": started_at_ms mismatch");
    require(summary.finished_at_ms == task.finished_at_ms,
            message + ": finished_at_ms mismatch");
    require(summary.has_report == task.report.has_value(),
            message + ": has_report mismatch");
    require(summary.report_ok ==
                (task.report.has_value() && task.report->status.ok()),
            message + ": report_ok mismatch");
    require(summary.last_error == task.last_error, message + ": last_error mismatch");
}

void require_background_task_order(const std::vector<AnimationBackgroundTaskSummary>& summaries,
                                   std::initializer_list<StableId> task_ids,
                                   const std::string& message) {
    require(summaries.size() == task_ids.size(),
            message + ": background_tasks size mismatch");
    size_t index = 0;
    for (const auto& task_id : task_ids) {
        require(summaries[index].task_id == task_id,
                message + ": unexpected task ordering at index " + std::to_string(index));
        ++index;
    }
}

void require_latest_background_task_facts(const LifecycleKernel& lifecycle,
                                          std::string_view fact_prefix,
                                          const BackgroundTask& task,
                                          size_t task_count,
                                          const std::string& message) {
    const std::string prefix =
        std::string(fact_prefix) + (fact_prefix.empty() ? "" : ".");
    require(lifecycle.session_fact(prefix + "background_task_count") ==
                std::to_string(task_count),
            message + ": background_task_count fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_id") ==
                task.task_id.to_string(),
            message + ": latest_background_task_id fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_name") ==
                task.name,
            message + ": latest_background_task_name fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_label") ==
                (task.request.label.empty() ? task.name : task.request.label),
            message + ": latest_background_task_label fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_state") ==
                animation_background_task_state_name(task.state),
            message + ": latest_background_task_state fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_processed_targets") ==
                std::to_string(task.processed_targets),
            message + ": latest_background_task_processed_targets fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_total_targets") ==
                std::to_string(task.total_targets),
            message + ": latest_background_task_total_targets fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_evaluated_count") ==
                std::to_string(task.report.has_value() ? task.report->evaluated_count : 0),
            message + ": latest_background_task_evaluated_count fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_recovered_count") ==
                std::to_string(task.report.has_value() ? task.report->recovered_count : 0),
            message + ": latest_background_task_recovered_count fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_created_at_ms") ==
                std::to_string(task.created_at_ms),
            message + ": latest_background_task_created_at_ms fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_started_at_ms") ==
                std::to_string(task.started_at_ms),
            message + ": latest_background_task_started_at_ms fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_finished_at_ms") ==
                std::to_string(task.finished_at_ms),
            message + ": latest_background_task_finished_at_ms fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_has_report") ==
                std::string(task.report.has_value() ? "true" : "false"),
            message + ": latest_background_task_has_report fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_report_ok") ==
                std::string(task.report.has_value() && task.report->status.ok() ? "true" : "false"),
            message + ": latest_background_task_report_ok fact mismatch");
    require(lifecycle.session_fact(prefix + "latest_background_task_error") ==
                task.last_error,
            message + ": latest_background_task_error fact mismatch");
}

void require_latest_background_task_metadata(std::string_view metadata_json,
                                             const BackgroundTask& task,
                                             size_t task_count,
                                             const std::string& message) {
    require(require_json_i64(metadata_json,
                             "background_task_count",
                             message + " background_task_count") ==
                static_cast<i64>(task_count),
            message + ": metadata background_task_count mismatch");
    require(require_json_array_length(metadata_json,
                                      "background_tasks",
                                      message + " background_tasks array") ==
                static_cast<i64>(task_count),
            message + ": metadata background_tasks array length mismatch");
    require(require_json_string(metadata_json,
                                "latest_background_task_id",
                                message + " latest_background_task_id") ==
                task.task_id.to_string(),
            message + ": metadata latest_background_task_id mismatch");
    require(require_json_string(metadata_json,
                                "latest_background_task_name",
                                message + " latest_background_task_name") ==
                task.name,
            message + ": metadata latest_background_task_name mismatch");
    require(require_json_string(metadata_json,
                                "latest_background_task_label",
                                message + " latest_background_task_label") ==
                (task.request.label.empty() ? task.name : task.request.label),
            message + ": metadata latest_background_task_label mismatch");
    require(require_json_string(metadata_json,
                                "latest_background_task_state",
                                message + " latest_background_task_state") ==
                animation_background_task_state_name(task.state),
            message + ": metadata latest_background_task_state mismatch");
    require(require_json_i64(metadata_json,
                             "latest_background_task_processed_targets",
                             message + " latest_background_task_processed_targets") ==
                static_cast<i64>(task.processed_targets),
            message + ": metadata latest_background_task_processed_targets mismatch");
    require(require_json_i64(metadata_json,
                             "latest_background_task_total_targets",
                             message + " latest_background_task_total_targets") ==
                static_cast<i64>(task.total_targets),
            message + ": metadata latest_background_task_total_targets mismatch");
    require(require_json_i64(metadata_json,
                             "latest_background_task_evaluated_count",
                             message + " latest_background_task_evaluated_count") ==
                static_cast<i64>(task.report.has_value() ? task.report->evaluated_count : 0),
            message + ": metadata latest_background_task_evaluated_count mismatch");
    require(require_json_i64(metadata_json,
                             "latest_background_task_recovered_count",
                             message + " latest_background_task_recovered_count") ==
                static_cast<i64>(task.report.has_value() ? task.report->recovered_count : 0),
            message + ": metadata latest_background_task_recovered_count mismatch");
    require(require_json_i64(metadata_json,
                             "latest_background_task_created_at_ms",
                             message + " latest_background_task_created_at_ms") ==
                task.created_at_ms,
            message + ": metadata latest_background_task_created_at_ms mismatch");
    require(require_json_i64(metadata_json,
                             "latest_background_task_started_at_ms",
                             message + " latest_background_task_started_at_ms") ==
                task.started_at_ms,
            message + ": metadata latest_background_task_started_at_ms mismatch");
    require(require_json_i64(metadata_json,
                             "latest_background_task_finished_at_ms",
                             message + " latest_background_task_finished_at_ms") ==
                task.finished_at_ms,
            message + ": metadata latest_background_task_finished_at_ms mismatch");
    require(require_json_bool(metadata_json,
                              "latest_background_task_has_report",
                              message + " latest_background_task_has_report") ==
                task.report.has_value(),
            message + ": metadata latest_background_task_has_report mismatch");
    require(require_json_bool(metadata_json,
                              "latest_background_task_report_ok",
                              message + " latest_background_task_report_ok") ==
                (task.report.has_value() && task.report->status.ok()),
            message + ": metadata latest_background_task_report_ok mismatch");
    require(require_json_string(metadata_json,
                                "latest_background_task_error",
                                message + " latest_background_task_error") ==
                task.last_error,
            message + ": metadata latest_background_task_error mismatch");
}

void require_workspace_contract_metadata(std::string_view metadata_json,
                                         const AnimationWorkspaceEntryView& view,
                                         const LifecycleKernel& lifecycle,
                                         std::string_view fact_prefix,
                                         const std::string& message) {
    const auto workspace_entry = lifecycle.workspace_entry(view.binding_key);
    require(workspace_entry.has_value(),
            message + ": workspace entry missing for metadata parity");
    require(require_json_string(metadata_json,
                                "binding_key",
                                message + " binding_key") == view.binding_key,
            message + ": metadata binding_key mismatch");
    require(require_json_string(metadata_json,
                                "surface",
                                message + " surface") == view.surface,
            message + ": metadata surface mismatch");
    require(require_json_string(metadata_json,
                                "kind",
                                message + " kind") == view.kind,
            message + ": metadata kind mismatch");
    require(require_json_string(metadata_json,
                                "display_name",
                                message + " display_name") == view.display_name,
            message + ": metadata display_name mismatch");
    require(require_json_string(metadata_json,
                                "primary_path",
                                message + " primary_path") == view.primary_path,
            message + ": metadata primary_path mismatch");
    require(require_json_string(metadata_json,
                                "recovery_path",
                                message + " recovery_path") == view.recovery_path,
            message + ": metadata recovery_path mismatch");
    require(require_json_bool(metadata_json,
                              "restore_on_launch",
                              message + " restore_on_launch") == view.restore_on_launch,
            message + ": metadata restore_on_launch mismatch");
    require(require_json_string(metadata_json,
                                "summary",
                                message + " summary") == view.summary,
            message + ": metadata summary mismatch");
    require(require_json_i64(metadata_json,
                             "time_property_total_channels",
                             message + " time_property_total_channels") ==
                static_cast<i64>(view.time_property_total_channels),
            message + ": metadata time_property_total_channels mismatch");
    require(require_json_i64(metadata_json,
                             "time_property_timed_channels",
                             message + " time_property_timed_channels") ==
                static_cast<i64>(view.time_property_timed_channels),
            message + ": metadata time_property_timed_channels mismatch");
    require(require_json_i64(metadata_json,
                             "time_property_bridgeable_channels",
                             message + " time_property_bridgeable_channels") ==
                static_cast<i64>(view.time_property_bridgeable_channels),
            message + ": metadata time_property_bridgeable_channels mismatch");
    require(require_json_i64(metadata_json,
                             "time_property_blocked_channels",
                             message + " time_property_blocked_channels") ==
                static_cast<i64>(view.time_property_blocked_channels),
            message + ": metadata time_property_blocked_channels mismatch");
    require(require_json_bool(metadata_json,
                              "time_property_fully_bridgeable",
                              message + " time_property_fully_bridgeable") ==
                view.time_property_fully_bridgeable,
            message + ": metadata time_property_fully_bridgeable mismatch");
    require_time_property_metadata(metadata_json,
                                   view.time_properties,
                                   message + " time_properties");
    require(require_json_i64(metadata_json,
                             "time_bridge_total_entries",
                             message + " time_bridge_total_entries") ==
                static_cast<i64>(view.time_bridge_total_entries),
            message + ": metadata time_bridge_total_entries mismatch");
    require(require_json_i64(metadata_json,
                             "time_bridge_ready_entries",
                             message + " time_bridge_ready_entries") ==
                static_cast<i64>(view.time_bridge_ready_entries),
            message + ": metadata time_bridge_ready_entries mismatch");
    require(require_json_i64(metadata_json,
                             "time_bridge_blocked_entries",
                             message + " time_bridge_blocked_entries") ==
                static_cast<i64>(view.time_bridge_blocked_entries),
            message + ": metadata time_bridge_blocked_entries mismatch");
    require(require_json_bool(metadata_json,
                              "time_bridge_fully_resolved",
                              message + " time_bridge_fully_resolved") ==
                view.time_bridge_fully_resolved,
            message + ": metadata time_bridge_fully_resolved mismatch");
    require(require_json_array_length(metadata_json,
                                      "time_bridge_entries",
                                      message + " time_bridge_entries") ==
                static_cast<i64>(view.time_bridge_entries.size()),
            message + ": metadata time_bridge_entries length mismatch");
    require(require_json_i64(metadata_json,
                             "runtime_total_bindings",
                             message + " runtime_total_bindings") ==
                static_cast<i64>(view.runtime_total_bindings),
            message + ": metadata runtime_total_bindings mismatch");
    require(require_json_i64(metadata_json,
                             "runtime_compiled_bindings",
                             message + " runtime_compiled_bindings") ==
                static_cast<i64>(view.runtime_compiled_bindings),
            message + ": metadata runtime_compiled_bindings mismatch");
    require(require_json_i64(metadata_json,
                             "runtime_disabled_bindings",
                             message + " runtime_disabled_bindings") ==
                static_cast<i64>(view.runtime_disabled_bindings),
            message + ": metadata runtime_disabled_bindings mismatch");
    require(require_json_array_length(metadata_json,
                                      "runtime_bindings",
                                      message + " runtime_bindings") ==
                static_cast<i64>(view.runtime_bindings.size()),
            message + ": metadata runtime_bindings length mismatch");
    require(require_json_i64(metadata_json,
                             "runtime_bindings_needing_recovery",
                             message + " runtime_bindings_needing_recovery") ==
                static_cast<i64>(view.runtime_bindings_needing_recovery),
            message + ": metadata runtime_bindings_needing_recovery mismatch");
    require(require_json_i64(metadata_json,
                             "runtime_failed_bindings",
                             message + " runtime_failed_bindings") ==
                static_cast<i64>(view.runtime_failed_bindings),
            message + ": metadata runtime_failed_bindings mismatch");
    require(require_json_i64(metadata_json,
                             "runtime_recovered_bindings",
                             message + " runtime_recovered_bindings") ==
                static_cast<i64>(view.runtime_recovered_bindings),
            message + ": metadata runtime_recovered_bindings mismatch");
    require(require_json_array_length(metadata_json,
                                      "runtime_diagnostics",
                                      message + " runtime_diagnostics") ==
                static_cast<i64>(view.runtime_diagnostics.size()),
            message + ": metadata runtime_diagnostics length mismatch");
    require(require_json_nested_i64(metadata_json,
                                    "runtime_last_summary",
                                    "total_bindings",
                                    message + " runtime_last_summary total_bindings") ==
                static_cast<i64>(view.runtime_last_summary.total_bindings),
            message + ": metadata runtime_last_summary total_bindings mismatch");
    require(require_json_nested_i64(metadata_json,
                                    "runtime_last_summary",
                                    "evaluated_bindings",
                                    message + " runtime_last_summary evaluated_bindings") ==
                static_cast<i64>(view.runtime_last_summary.evaluated_bindings),
            message + ": metadata runtime_last_summary evaluated_bindings mismatch");
    require(require_json_nested_i64(metadata_json,
                                    "runtime_last_summary",
                                    "failed_bindings",
                                    message + " runtime_last_summary failed_bindings") ==
                static_cast<i64>(view.runtime_last_summary.failed_bindings),
            message + ": metadata runtime_last_summary failed_bindings mismatch");
    require(require_json_nested_i64(metadata_json,
                                    "runtime_last_summary",
                                    "recovered_bindings",
                                    message + " runtime_last_summary recovered_bindings") ==
                static_cast<i64>(view.runtime_last_summary.recovered_bindings),
            message + ": metadata runtime_last_summary recovered_bindings mismatch");
    require(require_json_nested_array_length(metadata_json,
                                             "runtime_last_summary",
                                             "order",
                                             message + " runtime_last_summary order") ==
                static_cast<i64>(view.runtime_last_summary.order.size()),
            message + ": metadata runtime_last_summary order length mismatch");
    require(require_json_nested_bool(metadata_json,
                                     "runtime_last_summary",
                                     "status_ok",
                                     message + " runtime_last_summary status_ok") ==
                view.runtime_last_summary.status.ok(),
            message + ": metadata runtime_last_summary status_ok mismatch");
    require(require_json_bool(metadata_json,
                              "runtime_status_ok",
                              message + " runtime_status_ok") == view.runtime_status.ok(),
            message + ": metadata runtime_status_ok mismatch");
    require(require_json_string(metadata_json,
                                "runtime_status",
                                message + " runtime_status") ==
                view.runtime_status.to_string(),
            message + ": metadata runtime_status mismatch");
    require(require_json_i64(metadata_json,
                             "runtime_total_recovery_count",
                             message + " runtime_total_recovery_count") ==
                static_cast<i64>(view.runtime_total_recovery_count),
            message + ": metadata runtime_total_recovery_count mismatch");
    require(require_json_bool(metadata_json,
                              "runtime_has_errors",
                              message + " runtime_has_errors") == view.runtime_has_errors,
            message + ": metadata runtime_has_errors mismatch");
    require(require_json_bool(metadata_json,
                              "runtime_recovery_required",
                              message + " runtime_recovery_required") ==
                view.runtime_recovery_required,
            message + ": metadata runtime_recovery_required mismatch");

    const std::string prefix(fact_prefix);
    require(lifecycle.session_fact(prefix + ".binding_key") == view.binding_key,
            message + ": session fact binding_key mismatch");
    require(lifecycle.session_fact(prefix + ".surface") == view.surface,
            message + ": session fact surface mismatch");
    require(lifecycle.session_fact(prefix + ".kind") == view.kind,
            message + ": session fact kind mismatch");
    require(lifecycle.session_fact(prefix + ".display_name") == view.display_name,
            message + ": session fact display_name mismatch");
    require(lifecycle.session_fact(prefix + ".primary_path") == view.primary_path,
            message + ": session fact primary_path mismatch");
    require(lifecycle.session_fact(prefix + ".recovery_path") == view.recovery_path,
            message + ": session fact recovery_path mismatch");
    require(lifecycle.session_fact(prefix + ".restore_on_launch") ==
                (view.restore_on_launch ? "true" : "false"),
            message + ": session fact restore_on_launch mismatch");
    require(lifecycle.session_fact(prefix + ".summary") == view.summary,
            message + ": session fact summary mismatch");
    const bool has_last_workflow = !view.last_workflow_id.is_nil();
    require(has_last_workflow ==
                !lifecycle.session_fact(prefix + ".last_workflow_id").empty(),
            message + ": session fact last_workflow_id presence mismatch");
    if (has_last_workflow) {
        require(require_json_string(metadata_json,
                                    "last_workflow_id",
                                    message + " last_workflow_id") ==
                    view.last_workflow_id.to_string(),
                message + ": metadata last_workflow_id mismatch");
        require(require_json_string(metadata_json,
                                    "last_workflow_key",
                                    message + " last_workflow_key") ==
                    view.last_workflow_key,
                message + ": metadata last_workflow_key mismatch");
        require(require_json_string(metadata_json,
                                    "last_workflow_actor",
                                    message + " last_workflow_actor") ==
                    view.last_workflow_actor,
                message + ": metadata last_workflow_actor mismatch");
        require(require_json_string(metadata_json,
                                    "last_workflow_kind",
                                    message + " last_workflow_kind") ==
                    animation_workflow_kind_name(view.last_workflow_kind),
                message + ": metadata last_workflow_kind mismatch");
        require(require_json_i64(metadata_json,
                                 "last_workflow_baseline_revision",
                                 message + " last_workflow_baseline_revision") ==
                    static_cast<i64>(view.last_workflow_baseline_revision),
                message + ": metadata last_workflow_baseline_revision mismatch");
        require(require_json_i64(metadata_json,
                                 "last_workflow_committed_revision",
                                 message + " last_workflow_committed_revision") ==
                    static_cast<i64>(view.last_workflow_committed_revision),
                message + ": metadata last_workflow_committed_revision mismatch");
        require(require_json_string(metadata_json,
                                    "last_workflow_baseline_recovery_id",
                                    message + " last_workflow_baseline_recovery_id") ==
                    (view.last_workflow_baseline_recovery_id.is_nil()
                         ? std::string()
                         : view.last_workflow_baseline_recovery_id.to_string()),
                message + ": metadata last_workflow_baseline_recovery_id mismatch");
        require(require_json_string(metadata_json,
                                    "last_version_id",
                                    message + " last_version_id") ==
                    (view.last_version_id.is_nil()
                         ? std::string()
                         : view.last_version_id.to_string()),
                message + ": metadata last_version_id mismatch");
        require(require_json_i64(metadata_json,
                                 "last_workflow_started_at_ms",
                                 message + " last_workflow_started_at_ms") ==
                    view.last_workflow_started_at_ms,
                message + ": metadata last_workflow_started_at_ms mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_id") ==
                    view.last_workflow_id.to_string(),
                message + ": session fact last_workflow_id mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_key") ==
                    view.last_workflow_key,
                message + ": session fact last_workflow_key mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_actor") ==
                    view.last_workflow_actor,
                message + ": session fact last_workflow_actor mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_kind") ==
                    animation_workflow_kind_name(view.last_workflow_kind),
                message + ": session fact last_workflow_kind mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_baseline_revision") ==
                    std::to_string(view.last_workflow_baseline_revision),
                message + ": session fact last_workflow_baseline_revision mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_committed_revision") ==
                    std::to_string(view.last_workflow_committed_revision),
                message + ": session fact last_workflow_committed_revision mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_baseline_recovery_id") ==
                    (view.last_workflow_baseline_recovery_id.is_nil()
                         ? std::string()
                         : view.last_workflow_baseline_recovery_id.to_string()),
                message + ": session fact last_workflow_baseline_recovery_id mismatch");
        require(lifecycle.session_fact(prefix + ".last_version_id") ==
                    (view.last_version_id.is_nil()
                         ? std::string()
                         : view.last_version_id.to_string()),
                message + ": session fact last_version_id mismatch");
        require(lifecycle.session_fact(prefix + ".last_workflow_started_at_ms") ==
                    std::to_string(view.last_workflow_started_at_ms),
                message + ": session fact last_workflow_started_at_ms mismatch");
        const auto expected_subject_ids = stable_id_strings(view.last_workflow_subject_ids);
        const auto expected_subject_addresses =
            address_strings(view.last_workflow_subject_addresses);

        require(require_json_i64(metadata_json,
                                 "last_workflow_subject_count",
                                 message + " last_workflow_subject_count") ==
                    static_cast<i64>(view.last_workflow_subject_ids.size()),
                message + ": metadata last_workflow_subject_count mismatch");
        require_string_set_matches(
            require_json_string_array(metadata_json,
                                      "last_workflow_subject_ids",
                                      message + " last_workflow_subject_ids"),
            expected_subject_ids,
            message + ": metadata last_workflow_subject_ids");
        require(require_json_i64(metadata_json,
                                 "last_workflow_subject_address_count",
                                 message + " last_workflow_subject_address_count") ==
                    static_cast<i64>(view.last_workflow_subject_addresses.size()),
                message + ": metadata last_workflow_subject_address_count mismatch");
        require_string_set_matches(
            require_json_string_array(metadata_json,
                                      "last_workflow_subject_addresses",
                                      message + " last_workflow_subject_addresses"),
            expected_subject_addresses,
            message + ": metadata last_workflow_subject_addresses");

        require(lifecycle.session_fact(prefix + ".last_workflow_subject_count") ==
                    std::to_string(view.last_workflow_subject_ids.size()),
                message + ": session fact last_workflow_subject_count mismatch");
        require_string_set_matches(
            require_json_top_level_string_array(
                lifecycle.session_fact(prefix + ".last_workflow_subject_ids_json"),
                message + " last_workflow_subject_ids_json"),
            expected_subject_ids,
            message + ": session fact last_workflow_subject_ids_json");
        require(lifecycle.session_fact(prefix + ".last_workflow_subject_address_count") ==
                    std::to_string(view.last_workflow_subject_addresses.size()),
                message + ": session fact last_workflow_subject_address_count mismatch");
        require_string_set_matches(
            require_json_top_level_string_array(
                lifecycle.session_fact(prefix + ".last_workflow_subject_addresses_json"),
                message + " last_workflow_subject_addresses_json"),
            expected_subject_addresses,
            message + ": session fact last_workflow_subject_addresses_json");
    } else {
        require(lifecycle.session_fact(prefix + ".last_workflow_id").empty(),
                message + ": session fact last_workflow_id should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_key").empty(),
                message + ": session fact last_workflow_key should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_actor").empty(),
                message + ": session fact last_workflow_actor should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_kind").empty(),
                message + ": session fact last_workflow_kind should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_baseline_revision").empty(),
                message + ": session fact last_workflow_baseline_revision should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_committed_revision").empty(),
                message + ": session fact last_workflow_committed_revision should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_baseline_recovery_id").empty(),
                message + ": session fact last_workflow_baseline_recovery_id should be empty");
        require(lifecycle.session_fact(prefix + ".last_version_id").empty(),
                message + ": session fact last_version_id should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_started_at_ms").empty(),
                message + ": session fact last_workflow_started_at_ms should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_subject_count").empty(),
                message + ": session fact last_workflow_subject_count should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_subject_ids_json").empty(),
                message + ": session fact last_workflow_subject_ids_json should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_subject_address_count").empty(),
                message + ": session fact last_workflow_subject_address_count should be empty");
        require(lifecycle.session_fact(prefix + ".last_workflow_subject_addresses_json").empty(),
                message + ": session fact last_workflow_subject_addresses_json should be empty");
    }
    require(lifecycle.session_fact(prefix + ".time_property_total_channels") ==
                std::to_string(view.time_property_total_channels),
            message + ": session fact time_property_total_channels mismatch");
    require(lifecycle.session_fact(prefix + ".time_property_timed_channels") ==
                std::to_string(view.time_property_timed_channels),
            message + ": session fact time_property_timed_channels mismatch");
    require(lifecycle.session_fact(prefix + ".time_property_bridgeable_channels") ==
                std::to_string(view.time_property_bridgeable_channels),
            message + ": session fact time_property_bridgeable_channels mismatch");
    require(lifecycle.session_fact(prefix + ".time_property_blocked_channels") ==
                std::to_string(view.time_property_blocked_channels),
            message + ": session fact time_property_blocked_channels mismatch");
    require(lifecycle.session_fact(prefix + ".time_property_fully_bridgeable") ==
                (view.time_property_fully_bridgeable ? "true" : "false"),
            message + ": session fact time_property_fully_bridgeable mismatch");
    require_time_property_json_fact(
        lifecycle.session_fact(prefix + ".time_properties_json"),
        view.time_properties,
        message + " time_properties_json");
    require(lifecycle.session_fact(prefix + ".time_bridge_total_entries") ==
                std::to_string(view.time_bridge_total_entries),
            message + ": session fact time_bridge_total_entries mismatch");
    require(lifecycle.session_fact(prefix + ".time_bridge_ready_entries") ==
                std::to_string(view.time_bridge_ready_entries),
            message + ": session fact time_bridge_ready_entries mismatch");
    require(lifecycle.session_fact(prefix + ".time_bridge_blocked_entries") ==
                std::to_string(view.time_bridge_blocked_entries),
            message + ": session fact time_bridge_blocked_entries mismatch");
    require(lifecycle.session_fact(prefix + ".time_bridge_fully_resolved") ==
                (view.time_bridge_fully_resolved ? "true" : "false"),
            message + ": session fact time_bridge_fully_resolved mismatch");
    require(require_json_top_level_array_length(
                lifecycle.session_fact(prefix + ".time_bridge_entries_json"),
                message + " time_bridge_entries_json") ==
                static_cast<i64>(view.time_bridge_entries.size()),
            message + ": session fact time_bridge_entries_json length mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_total_bindings") ==
                std::to_string(view.runtime_total_bindings),
            message + ": session fact runtime_total_bindings mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_compiled_bindings") ==
                std::to_string(view.runtime_compiled_bindings),
            message + ": session fact runtime_compiled_bindings mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_disabled_bindings") ==
                std::to_string(view.runtime_disabled_bindings),
            message + ": session fact runtime_disabled_bindings mismatch");
    require(require_json_top_level_array_length(
                lifecycle.session_fact(prefix + ".runtime_bindings_json"),
                message + " runtime_bindings_json") ==
                static_cast<i64>(view.runtime_bindings.size()),
            message + ": session fact runtime_bindings_json length mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_bindings_needing_recovery") ==
                std::to_string(view.runtime_bindings_needing_recovery),
            message + ": session fact runtime_bindings_needing_recovery mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_failed_bindings") ==
                std::to_string(view.runtime_failed_bindings),
            message + ": session fact runtime_failed_bindings mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_recovered_bindings") ==
                std::to_string(view.runtime_recovered_bindings),
            message + ": session fact runtime_recovered_bindings mismatch");
    require(require_json_top_level_array_length(
                lifecycle.session_fact(prefix + ".runtime_diagnostics_json"),
                message + " runtime_diagnostics_json") ==
                static_cast<i64>(view.runtime_diagnostics.size()),
            message + ": session fact runtime_diagnostics_json length mismatch");
    require(require_json_i64(lifecycle.session_fact(prefix + ".runtime_last_summary_json"),
                             "total_bindings",
                             message + " runtime_last_summary_json total_bindings") ==
                static_cast<i64>(view.runtime_last_summary.total_bindings),
            message + ": session fact runtime_last_summary_json total_bindings mismatch");
    require(require_json_i64(lifecycle.session_fact(prefix + ".runtime_last_summary_json"),
                             "evaluated_bindings",
                             message + " runtime_last_summary_json evaluated_bindings") ==
                static_cast<i64>(view.runtime_last_summary.evaluated_bindings),
            message + ": session fact runtime_last_summary_json evaluated_bindings mismatch");
    require(require_json_i64(lifecycle.session_fact(prefix + ".runtime_last_summary_json"),
                             "failed_bindings",
                             message + " runtime_last_summary_json failed_bindings") ==
                static_cast<i64>(view.runtime_last_summary.failed_bindings),
            message + ": session fact runtime_last_summary_json failed_bindings mismatch");
    require(require_json_i64(lifecycle.session_fact(prefix + ".runtime_last_summary_json"),
                             "recovered_bindings",
                             message + " runtime_last_summary_json recovered_bindings") ==
                static_cast<i64>(view.runtime_last_summary.recovered_bindings),
            message + ": session fact runtime_last_summary_json recovered_bindings mismatch");
    require(require_json_array_length(lifecycle.session_fact(prefix + ".runtime_last_summary_json"),
                                      "order",
                                      message + " runtime_last_summary_json order") ==
                static_cast<i64>(view.runtime_last_summary.order.size()),
            message + ": session fact runtime_last_summary_json order length mismatch");
    require(require_json_bool(lifecycle.session_fact(prefix + ".runtime_last_summary_json"),
                              "status_ok",
                              message + " runtime_last_summary_json status_ok") ==
                view.runtime_last_summary.status.ok(),
            message + ": session fact runtime_last_summary_json status_ok mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_status_ok") ==
                (view.runtime_status.ok() ? "true" : "false"),
            message + ": session fact runtime_status_ok mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_status") == view.runtime_status.to_string(),
            message + ": session fact runtime_status mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_total_recovery_count") ==
                std::to_string(view.runtime_total_recovery_count),
            message + ": session fact runtime_total_recovery_count mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_has_errors") ==
                (view.runtime_has_errors ? "true" : "false"),
            message + ": session fact runtime_has_errors mismatch");
    require(lifecycle.session_fact(prefix + ".runtime_recovery_required") ==
                (view.runtime_recovery_required ? "true" : "false"),
            message + ": session fact runtime_recovery_required mismatch");

    require(workspace_entry->surface == view.surface,
            message + ": workspace entry surface mismatch");
    require(workspace_entry->kind == view.kind,
            message + ": workspace entry kind mismatch");
    require(workspace_entry->display_name == view.display_name,
            message + ": workspace entry display_name mismatch");
    require(workspace_entry->primary_path == view.primary_path,
            message + ": workspace entry primary_path mismatch");
    require(workspace_entry->recovery_path == view.recovery_path,
            message + ": workspace entry recovery_path mismatch");
    require(workspace_entry->restore_on_launch == view.restore_on_launch,
            message + ": workspace entry restore_on_launch mismatch");
}

void require_background_task_metadata_order(std::string_view metadata_json,
                                            std::initializer_list<StableId> task_ids,
                                            const std::string& message) {
    const std::string json(metadata_json);
    const size_t background_tasks_pos = json.find("\"background_tasks\"");
    require(background_tasks_pos != std::string::npos,
            message + ": missing background_tasks array in metadata");

    size_t search_from = background_tasks_pos;
    size_t index = 0;
    for (const auto& task_id : task_ids) {
        const size_t task_pos = json.find(task_id.to_string(), search_from);
        require(task_pos != std::string::npos,
                message + ": missing task_id in metadata order at index " +
                    std::to_string(index));
        search_from = task_pos + 1;
        ++index;
    }
}

BackgroundTaskState parse_background_task_state(std::string_view value,
                                                const std::string& message) {
    if (value == "pending") {
        return BackgroundTaskState::Pending;
    }
    if (value == "running") {
        return BackgroundTaskState::Running;
    }
    if (value == "completed") {
        return BackgroundTaskState::Completed;
    }
    if (value == "failed") {
        return BackgroundTaskState::Failed;
    }
    if (value == "cancelled") {
        return BackgroundTaskState::Cancelled;
    }
    fail(message + ": unexpected background task state " + std::string(value));
}

AnimationBackgroundTaskSummary parse_background_task_summary_json(
    JsonReader& reader,
    const std::string& message) {
    AnimationBackgroundTaskSummary summary;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            return summary;
        }
        if (token != JsonReader::Token::Key) {
            fail(message + ": expected JSON key");
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            fail(message + ": " + reader.error_message());
        }

        if (key == "task_id") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string task_id");
            }
            const auto parsed =
                StableId::parse(reader.string_value(), "animation_production_session_smoke");
            if (!parsed.ok()) {
                fail(message + ": invalid task_id " + parsed.error().to_string());
            }
            summary.task_id = parsed.value();
            continue;
        }
        if (key == "name") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string name");
            }
            summary.name = std::string(reader.string_value());
            continue;
        }
        if (key == "label") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string label");
            }
            summary.label = std::string(reader.string_value());
            continue;
        }
        if (key == "state") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string state");
            }
            summary.state = parse_background_task_state(reader.string_value(), message);
            continue;
        }
        if (key == "processed_targets") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric processed_targets");
            }
            summary.processed_targets = static_cast<u32>(reader.integer_value());
            continue;
        }
        if (key == "total_targets") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric total_targets");
            }
            summary.total_targets = static_cast<u32>(reader.integer_value());
            continue;
        }
        if (key == "evaluated_count") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric evaluated_count");
            }
            summary.evaluated_count = static_cast<u32>(reader.integer_value());
            continue;
        }
        if (key == "recovered_count") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric recovered_count");
            }
            summary.recovered_count = static_cast<u32>(reader.integer_value());
            continue;
        }
        if (key == "created_at_ms") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric created_at_ms");
            }
            summary.created_at_ms = reader.integer_value();
            continue;
        }
        if (key == "started_at_ms") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric started_at_ms");
            }
            summary.started_at_ms = reader.integer_value();
            continue;
        }
        if (key == "finished_at_ms") {
            if (value_token != JsonReader::Token::Number) {
                fail(message + ": expected numeric finished_at_ms");
            }
            summary.finished_at_ms = reader.integer_value();
            continue;
        }
        if (key == "has_report") {
            if (value_token != JsonReader::Token::Bool) {
                fail(message + ": expected bool has_report");
            }
            summary.has_report = reader.bool_value();
            continue;
        }
        if (key == "report_ok") {
            if (value_token != JsonReader::Token::Bool) {
                fail(message + ": expected bool report_ok");
            }
            summary.report_ok = reader.bool_value();
            continue;
        }
        if (key == "last_error") {
            if (value_token != JsonReader::Token::String) {
                fail(message + ": expected string last_error");
            }
            summary.last_error = std::string(reader.string_value());
            continue;
        }

        if ((value_token == JsonReader::Token::ObjectBegin ||
             value_token == JsonReader::Token::ArrayBegin) &&
            !reader.skip_value().ok()) {
            fail(message + ": failed to skip JSON value");
        }
    }
}

std::vector<AnimationBackgroundTaskSummary> parse_background_task_summary_array_json(
    std::string_view json,
    const std::string& message) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ArrayBegin) {
        fail(message + ": expected JSON array");
    }

    std::vector<AnimationBackgroundTaskSummary> summaries;
    size_t index = 0;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            return summaries;
        }
        if (token != JsonReader::Token::ObjectBegin) {
            fail(message + ": expected JSON object at index " + std::to_string(index));
        }
        summaries.push_back(parse_background_task_summary_json(
            reader,
            message + ": task[" + std::to_string(index) + "]"));
        ++index;
    }
}

void require_background_task_json_fact(const LifecycleKernel& lifecycle,
                                       std::string_view fact_prefix,
                                       std::initializer_list<const BackgroundTask*> tasks,
                                       const std::string& message) {
    const std::string prefix =
        std::string(fact_prefix) + (fact_prefix.empty() ? "" : ".");
    const auto summaries = parse_background_task_summary_array_json(
        lifecycle.session_fact(prefix + "background_tasks_json"),
        message + " background_tasks_json");
    require(summaries.size() == tasks.size(),
            message + ": background_tasks_json size mismatch");

    size_t index = 0;
    for (const auto* task : tasks) {
        require(task != nullptr,
                message + ": unexpected null task at index " + std::to_string(index));
        require_background_task_summary_matches(
            summaries[index],
            *task,
            message + ": background_tasks_json task[" + std::to_string(index) + "]");
        ++index;
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

class ScopedEnvVar {
public:
    ScopedEnvVar(const char* name, std::string value) : name_(name) {
#ifdef HOLA_PLATFORM_WINDOWS
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        _putenv_s(name, value.c_str());
#else
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        setenv(name, value.c_str(), 1);
#endif
    }

    ~ScopedEnvVar() {
#ifdef HOLA_PLATFORM_WINDOWS
        _putenv_s(name_.c_str(), had_previous_ ? previous_value_.c_str() : "");
#else
        if (had_previous_) {
            setenv(name_.c_str(), previous_value_.c_str(), 1);
        } else {
            unsetenv(name_.c_str());
        }
#endif
    }

private:
    std::string name_;
    std::string previous_value_;
    bool had_previous_ = false;
};

std::filesystem::path make_runtime_root() {
    auto root = std::filesystem::temp_directory_path() /
        ("hola_animation_production_session_smoke_" + StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

void seed_restore_primary_document(AnimationDocument& document) {
    AnimationObject* object = require_ok(
        document.create_object("PrimaryObject", "animation.restore.primary"),
        "create primary animation object");

    const expr::ParameterAddress driver{
        object->object_id,
        "style",
        "driver",
    };
    const expr::ParameterAddress opacity{
        object->object_id,
        "style",
        "opacity",
    };
    require_ok(
        document.object_model().ensure_channel(driver, f64(0.75), expr::ParamType::Double, "driver"),
        "ensure primary driver channel");
    require_ok(
        document.object_model().ensure_channel(opacity, f64(1.0), expr::ParamType::Double, "opacity"),
        "ensure primary opacity channel");
    require_ok(
        document.object_model().set_expression(opacity, "driver * 0.5 + 0.25"),
        "set primary opacity expression");
    require_ok(
        document.object_model().evaluate({}),
        "evaluate primary animation document");
}

void seed_restore_recovery_document(AnimationDocument& document) {
    AnimationObject* object = require_ok(
        document.create_object("RecoveryObject", "animation.restore.recovery"),
        "create recovery animation object");

    const expr::ParameterAddress driver{
        object->object_id,
        "style",
        "driver",
    };
    const expr::ParameterAddress broken{
        object->object_id,
        "style",
        "broken",
    };
    require_ok(
        document.object_model().ensure_channel(driver, f64(0.5), expr::ParamType::Double, "driver"),
        "ensure recovery driver channel");
    require_ok(
        document.object_model().ensure_channel(broken, f64(1.0), expr::ParamType::Double, "broken"),
        "ensure recovery broken channel");
    require_ok(
        document.object_model().set_expression(broken, "missing_value + driver"),
        "set recovery broken expression");
    require_ok(
        document.object_model().evaluate({}),
        "evaluate recovery animation document");
    require(document.object_model().last_recovery_count() > 0,
            "recovery document should expose non-zero last_recovery_count");
    require_ok(
        document.create_recovery_point("restore.baseline", "codex", "baseline"),
        "create recovery baseline");
    require_ok(
        document.create_recovery_point("restore.autosave", "codex", "autosave"),
        "create recovery autosave");
}

void assert_animation_production_session_smoke() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AnimationProductionSessionSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch");

    AnimationDocument document("Direction09 Smoke");
    LifecycleRoute default_route;
    default_route.project = node::make_internal_anchor(node::ObjectKind::Project,
                                                       StableId::generate(),
                                                       "hola.core.project");
    default_route.timeline = node::make_internal_anchor(node::ObjectKind::Timeline,
                                                        StableId::generate(),
                                                        "hola.timeline.sequence");
    document.set_default_lifecycle_route(default_route);
    AnimationObject* object = require_ok(
        document.create_object("SmokeObject", "animation.smoke"),
        "create smoke object");

    const expr::ParameterAddress opacity{
        object->object_id,
        "style",
        "opacity",
    };
    const expr::ParameterAddress driver{
        object->object_id,
        "style",
        "driver",
    };
    require_ok(
        document.object_model().ensure_channel(
            driver,
            f64(0.5),
            expr::ParamType::Double,
            "driver"),
        "ensure driver channel");
    require_ok(
        document.object_model().ensure_channel(
            opacity,
            f64(1.0),
            expr::ParamType::Double,
            "opacity"),
        "ensure opacity channel");
    require_ok(
        document.object_model().set_expression(opacity, "driver * 0.5 + 0.25"),
        "set opacity expression");
    ChannelTimeModel driver_time_model;
    driver_time_model.enabled = true;
    driver_time_model.offset = 0.0;
    driver_time_model.scale = 1.25;
    driver_time_model.wrap = TimeWrapMode::Clamp;
    require_ok(
        document.object_model().set_time_model(driver, driver_time_model),
        "set driver time model");
    ClipNode clip;
    clip.set_in_point(Rational());
    clip.set_out_point(Rational(2, 1));
    clip.set_speed(1.25);
    require_ok(document.attach_clip_bridge(object->object_id, clip),
               "attach smoke clip bridge");
    require_ok(
        document.object_model().set_expression_enabled(opacity, false),
        "disable opacity expression");
    require_ok(
        document.object_model().recover_channel(opacity),
        "recover disabled opacity expression");
    require(document.object_model().last_recovery_count() == 0,
            "disabled expression recovery should report zero recovered bindings");

    AnimationProductionSession session(&document, &lifecycle);

    const std::string raw_primary_path = "C:\\shots\\seq01\\..\\seq01\\anim\\shot01.anim.json";
    const std::string raw_recovery_path =
        "C:\\shots\\seq01\\anim\\autosave\\..\\shot01.anim.autosave.json";

    AnimationWorkflowRequest workflow_request;
    workflow_request.workflow_key = "direction09.smoke";
    workflow_request.actor = "codex";
    workflow_request.summary = "direction09 reduced closure smoke";
    workflow_request.workspace.binding_key = "animation.document.smoke";
    workflow_request.workspace.primary_path = raw_primary_path;
    workflow_request.workspace.recovery_path = raw_recovery_path;
    workflow_request.workspace.display_name = "Direction09 Smoke";
    workflow_request.subject_ids = {object->object_id};
    workflow_request.subject_addresses = {driver, opacity};

    std::optional<AnimationWorkspaceEntryView> synced_workspace_view;
    const auto synced_workspace_connection = session.on_workspace_synced.connect(
        [&synced_workspace_view](const AnimationWorkspaceEntryView& view) {
            synced_workspace_view = view;
        });
    std::optional<AnimationGovernanceSnapshot> published_snapshot;
    const auto published_snapshot_connection = session.on_state_published.connect(
        [&published_snapshot](const AnimationGovernanceSnapshot& snapshot) {
            published_snapshot = snapshot;
        });

    auto workflow_session = require_ok(
        session.begin_workflow(workflow_request),
        "begin production workflow");
    const auto described_view = session.describe_workspace_entry(workflow_request.workspace);
    const auto pre_commit_snapshot = session.snapshot();
    require(described_view.last_recovered == 0,
            "describe_workspace_entry last_recovered mismatch");
    require_workflow_subject_scope_matches(described_view,
                                           {},
                                           {},
                                           "describe_workspace_entry should start without workflow scope");
    require_workspace_view_governance_parity(described_view,
                                             pre_commit_snapshot,
                                             "describe_workspace_entry governance parity before commit");
    require(described_view.background_tasks.empty(),
            "describe_workspace_entry should start with no background task summaries");
    require(pre_commit_snapshot.background_tasks.empty(),
            "pre-commit snapshot should start with no background task summaries");
    const auto report = session.commit_workflow(workflow_session);

    require(report.status.ok(), "commit production workflow: " + report.status.to_string());
    require(report.synced_workspace_entry, "workspace entry was not synced");
    require(report.synced_session_facts, "session facts were not synced");
    require(report.published_component_state, "component state was not published");
    require(!report.version_id.is_nil(), "version snapshot was not created");
    require(!workflow_session.active, "workflow session should be closed after commit");
    require(report.snapshot.module_state == ModuleAssemblyState::Ready,
            "production snapshot did not reach ready state");
    require(report.snapshot.last_recovered == 0,
            "production snapshot last_recovered mismatch");
    require(report.snapshot.governance.last_recovered_binding_count == report.snapshot.last_recovered,
            "snapshot governance recovery count mismatch");
    require(report.snapshot.governance.recovery_point_count > report.snapshot.last_recovered,
            "recovery_point_count should remain distinct from last_recovered");
    require_workflow_subject_scope_matches(report,
                                           workflow_request.subject_ids,
                                           workflow_request.subject_addresses,
                                           "commit workflow scope");
    require(report.snapshot.summary.find("last_recovered=0") != std::string::npos,
            "production summary missing last_recovered");
    require_time_property_counts(report.snapshot.governance.time_property_manifest,
                                 2,
                                 1,
                                 1,
                                 0,
                                 true,
                                 "production snapshot governance time property counts");
    require_time_bridge_application_counts(
        report.snapshot.governance.time_bridge_application_manifest,
        1,
        1,
        0,
        true,
        "production snapshot governance time bridge application counts");
    require_summary_time_property_counts(report.snapshot.summary,
                                         1,
                                         1,
                                         "production summary after workflow commit");
    require_summary_time_bridge_counts(report.snapshot.summary,
                                       1,
                                       1,
                                       "production summary after workflow commit");
    require_summary_background_counts(report.snapshot.summary,
                                      0,
                                      0,
                                      0,
                                      0,
                                      "production summary after workflow commit");
    require_summary_runtime_health(report.snapshot.summary,
                                   report.snapshot.governance.runtime_health.failed_bindings,
                                   report.snapshot.governance.runtime_health.bindings_needing_recovery,
                                   report.snapshot.governance.runtime_health.total_recovery_count,
                                   report.snapshot.governance.runtime_health.status.ok(),
                                   "production summary after workflow commit");

    const auto workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(workspace_entry.has_value(), "workspace entry missing from lifecycle kernel");
    require(workspace_entry->module == "animation", "workspace entry module mismatch");
    require(workspace_entry->surface == "hola.animation", "workspace entry surface mismatch");
    require(workspace_entry->kind == "animation_document", "workspace entry kind mismatch");
    require(!workspace_entry->modified, "workspace entry should be clean after commit sync");
    require(workspace_entry->primary_path == path::normalize(raw_primary_path),
            "workspace primary path was not normalized");
    require(workspace_entry->recovery_path == path::normalize(raw_recovery_path),
            "workspace recovery path was not normalized");
    require(workspace_entry->last_recovered == report.snapshot.last_recovered,
            "lifecycle workspace entry last_recovered mismatch");
    require(synced_workspace_view.has_value(), "synced workspace view was not emitted");
    require(!synced_workspace_view->modified,
            "synced workspace view should be clean after commit sync");
    require(synced_workspace_view->last_recovered == report.snapshot.last_recovered,
            "synced workspace view last_recovered mismatch");
    require_last_workflow_surface_matches(report,
                                          *synced_workspace_view,
                                          "synced workspace view workflow surface after commit");
    require_workflow_subject_scope_matches(*synced_workspace_view,
                                           workflow_request.subject_ids,
                                           workflow_request.subject_addresses,
                                           "synced workspace view workflow scope after commit");
    require_workspace_view_governance_parity(*synced_workspace_view,
                                             report.snapshot,
                                             "synced workspace view governance parity after commit");
    require(!workspace_entry->metadata_json.empty(), "workspace metadata json is empty");
    require(require_json_i64(workspace_entry->metadata_json,
                             "object_count",
                             "workspace metadata object_count") ==
                static_cast<i64>(report.snapshot.governance.object_count),
            "workspace metadata object_count mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "last_recovered",
                             "workspace metadata last_recovered") == 0,
            "workspace metadata last_recovered mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "lifecycle_bound_objects",
                             "workspace metadata lifecycle_bound_objects") ==
                static_cast<i64>(report.snapshot.governance.lifecycle_bound_objects),
            "workspace metadata lifecycle_bound_objects mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "recovery_point_count",
                             "workspace metadata recovery_point_count") ==
                static_cast<i64>(report.snapshot.governance.recovery_point_count),
            "workspace metadata recovery_point_count mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "runtime_failed_bindings",
                             "workspace metadata runtime_failed_bindings") ==
                static_cast<i64>(report.snapshot.governance.runtime_health.failed_bindings),
            "workspace metadata runtime_failed_bindings mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "runtime_total_recovery_count",
                             "workspace metadata runtime_total_recovery_count") ==
                static_cast<i64>(report.snapshot.governance.runtime_health.total_recovery_count),
            "workspace metadata runtime_total_recovery_count mismatch");
    require(require_json_bool(workspace_entry->metadata_json,
                              "runtime_status_ok",
                              "workspace metadata runtime_status_ok") ==
                report.snapshot.governance.runtime_health.status.ok(),
            "workspace metadata runtime_status_ok mismatch");
    require(require_json_string(workspace_entry->metadata_json,
                                "runtime_status",
                                "workspace metadata runtime_status") ==
                report.snapshot.governance.runtime_health.status.to_string(),
            "workspace metadata runtime_status mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "time_property_bridgeable_channels",
                             "workspace metadata time_property_bridgeable_channels") == 1,
            "workspace metadata time_property_bridgeable_channels mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "background_task_count",
                             "workspace metadata background_task_count") == 0,
            "workspace metadata background_task_count should start at zero");
    require(require_json_array_length(workspace_entry->metadata_json,
                                      "background_tasks",
                                      "workspace metadata background_tasks array") == 0,
            "workspace metadata background_tasks array should start empty");
    const auto serialized_session = require_ok(
        serialize_session_snapshot(lifecycle.session()),
        "serialize lifecycle session snapshot");
    const auto restored_session = require_ok(
        deserialize_session_snapshot(serialized_session),
        "deserialize lifecycle session snapshot");
    const SessionWorkspaceEntry* restored_workspace_entry = nullptr;
    for (const auto& entry : restored_session.workspace_entries) {
        if (entry.binding_key == "animation.document.smoke") {
            restored_workspace_entry = &entry;
            break;
        }
    }
    require(restored_workspace_entry != nullptr, "roundtrip workspace entry missing from session snapshot");
    require(restored_workspace_entry->last_recovered == report.snapshot.last_recovered,
            "roundtrip workspace entry last_recovered mismatch");
    require(!restored_workspace_entry->metadata_json.empty(),
            "roundtrip workspace metadata json is empty");
    require(require_json_i64(restored_workspace_entry->metadata_json,
                             "recovery_point_count",
                             "roundtrip workspace metadata recovery_point_count") ==
                static_cast<i64>(report.snapshot.governance.recovery_point_count),
            "roundtrip workspace recovery_point_count mismatch");
    require(require_json_i64(restored_workspace_entry->metadata_json,
                             "background_task_count",
                             "roundtrip workspace metadata background_task_count") == 0,
            "roundtrip workspace background_task_count should remain zero");
    require(require_json_array_length(restored_workspace_entry->metadata_json,
                                      "background_tasks",
                                      "roundtrip workspace background_tasks array") == 0,
            "roundtrip workspace background_tasks array should remain empty");

    require(lifecycle.session_fact("animation.document.document_id") == document.document_id().to_string(),
            "document_id fact mismatch");
    require(lifecycle.session_fact("animation.document.primary_path") == path::normalize(raw_primary_path),
            "primary_path fact mismatch");
    require(lifecycle.session_fact("animation.document.recovery_path") == path::normalize(raw_recovery_path),
            "recovery_path fact mismatch");
    require(lifecycle.session_fact("animation.document.last_workflow_id") == report.workflow_id.to_string(),
            "last_workflow_id fact mismatch");
    require(lifecycle.session_fact("animation.document.last_recovered") == "0",
            "last_recovered fact mismatch");
    require(lifecycle.session_fact("animation.document.object_count") ==
                std::to_string(report.snapshot.governance.object_count),
            "object_count fact mismatch");
    require(lifecycle.session_fact("animation.document.channel_count") ==
                std::to_string(report.snapshot.governance.channel_count),
            "channel_count fact mismatch");
    require(lifecycle.session_fact("animation.document.recovery_point_count") ==
                std::to_string(report.snapshot.governance.recovery_point_count),
            "recovery_point_count fact mismatch");
    require(lifecycle.session_fact("animation.document.lifecycle_bound_objects") ==
                std::to_string(report.snapshot.governance.lifecycle_bound_objects),
            "lifecycle_bound_objects fact mismatch");
    require(lifecycle.session_fact("animation.document.time_property_bridgeable_channels") == "1",
            "time_property_bridgeable_channels fact mismatch");
    require(lifecycle.session_fact("animation.document.time_property_fully_bridgeable") == "true",
            "time_property_fully_bridgeable fact mismatch");
    require(lifecycle.session_fact("animation.document.runtime_failed_bindings") ==
                std::to_string(report.snapshot.governance.runtime_health.failed_bindings),
            "runtime_failed_bindings fact mismatch");
    require(lifecycle.session_fact("animation.document.runtime_total_recovery_count") ==
                std::to_string(report.snapshot.governance.runtime_health.total_recovery_count),
            "runtime_total_recovery_count fact mismatch");
    require(lifecycle.session_fact("animation.document.runtime_status_ok") ==
                (report.snapshot.governance.runtime_health.status.ok() ? "true" : "false"),
            "runtime_status_ok fact mismatch");
    require(lifecycle.session_fact("animation.document.runtime_status") ==
                report.snapshot.governance.runtime_health.status.to_string(),
            "runtime_status fact mismatch");
    require(lifecycle.session_fact("animation.document.runtime_has_errors") == "false",
            "runtime_has_errors fact should be false after commit sync");
    require(lifecycle.session_fact("animation.document.runtime_recovery_required") == "false",
            "runtime_recovery_required fact should be false after commit sync");
    require(lifecycle.session_fact("animation.document.has_blockers") == "false",
            "has_blockers fact should be false after commit sync");
    require(lifecycle.session_fact("animation.document.modified") == "false",
            "modified fact should be false after commit sync");
    require(lifecycle.session_fact("animation.document.module_state") == "ready",
            "module_state fact mismatch");
    require(lifecycle.session_fact("animation.document.background_task_count") == "0",
            "background_task_count fact should start at zero");
    require_background_task_json_fact(lifecycle,
                                      "animation.document",
                                      {},
                                      "background_tasks_json fact should start empty");
    require(lifecycle.session_fact("animation.document.latest_background_task_id").empty(),
            "latest_background_task_id fact should start empty");
    require(lifecycle.session_fact("animation.document.latest_background_task_created_at_ms").empty(),
            "latest_background_task_created_at_ms fact should start empty");
    require(lifecycle.session_fact("animation.document.latest_background_task_started_at_ms").empty(),
            "latest_background_task_started_at_ms fact should start empty");
    require(lifecycle.session_fact("animation.document.latest_background_task_finished_at_ms").empty(),
            "latest_background_task_finished_at_ms fact should start empty");
    require_workspace_contract_metadata(workspace_entry->metadata_json,
                                        *synced_workspace_view,
                                        lifecycle,
                                        "animation.document",
                                        "workspace metadata contract after commit");

    const auto module_record = lifecycle.module_record("animation.document");
    require(module_record.has_value(), "module record missing from lifecycle kernel");
    require(module_record->module == "animation", "module record module mismatch");
    require(module_record->component == "animation_production_session",
            "module record component mismatch");
    require(module_record->state == ModuleAssemblyState::Ready,
            "module record state mismatch");
    const u32 audit_count_after_commit = report.snapshot.audit_entry_count;

    BatchRequest foreground_batch_request;
    foreground_batch_request.label = "direction09.production.foreground";
    foreground_batch_request.include_all_if_empty = false;
    foreground_batch_request.actor = "codex";
    foreground_batch_request.targets = {opacity};
    foreground_batch_request.options.time = 1.0;
    foreground_batch_request.options.frame = 24.0;
    foreground_batch_request.options.fps = 24.0;
    foreground_batch_request.options.duration = 1.0;

    const BatchReport foreground_report = require_ok(
        session.execute_batch(foreground_batch_request),
        "execute production session foreground batch");
    require(foreground_report.status.ok(),
            "foreground batch should execute successfully");
    require(session.last_commit().has_value(),
            "foreground batch should publish a workflow commit");
    require(session.last_commit()->kind == AnimationWorkflowKind::BatchEvaluation,
            "foreground batch should commit as batch_evaluation workflow");
    require(session.last_commit()->version_id.is_nil(),
            "foreground batch workflow should not create a version snapshot");
    require(has_audit_event(document.audit_log(),
                            "batch_executed",
                            foreground_batch_request.label),
            "batch_executed audit entry missing after foreground execution");
    require(require_session_fact_i64(lifecycle,
                                     "animation.document.audit_count",
                                     "foreground batch audit_count fact") ==
                static_cast<i64>(audit_count_after_commit + 1),
            "foreground batch should auto-sync audit_count fact");
    require(synced_workspace_view.has_value(),
            "workspace sync view should update after foreground batch");
    require(synced_workspace_view->audit_entry_count == audit_count_after_commit + 1,
            "workspace sync view audit_entry_count mismatch after foreground batch");
    require(published_snapshot.has_value(),
            "published snapshot should update after foreground batch");
    require(published_snapshot->audit_entry_count == audit_count_after_commit + 1,
            "published snapshot audit_entry_count mismatch after foreground batch");
    require_workspace_view_governance_parity(*synced_workspace_view,
                                             *published_snapshot,
                                             "workspace sync view governance parity after foreground batch");
    require_last_workflow_surface_matches(*session.last_commit(),
                                          *synced_workspace_view,
                                          "foreground batch last_workflow surface");
    require_workflow_subject_scope_matches(*synced_workspace_view,
                                           {opacity.owner_id},
                                           {opacity},
                                           "foreground batch last_workflow scope");
    const auto foreground_workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(foreground_workspace_entry.has_value(),
            "workspace entry should remain present after foreground batch");
    require(require_session_fact_i64(lifecycle,
                                     "animation.document.last_recovered",
                                     "foreground batch last_recovered fact should remain stable") == 0,
            "foreground batch should preserve last_recovered fact");
    require(require_json_i64(foreground_workspace_entry->metadata_json,
                             "audit_count",
                             "workspace metadata audit_count after foreground batch") ==
                audit_count_after_commit + 1,
            "workspace metadata audit_count mismatch after foreground batch");
    require_workspace_contract_metadata(foreground_workspace_entry->metadata_json,
                                        *synced_workspace_view,
                                        lifecycle,
                                        "animation.document",
                                        "workspace metadata contract after foreground batch");
    require(lifecycle.session_fact("animation.document.modified") == "false",
            "foreground batch should not dirty workspace sync state");

    const u32 audit_count_after_foreground = static_cast<u32>(document.audit_log().size());
    const StableId direct_version_id = require_ok(
        document.create_version_snapshot(
            "direction09.production.direct.version",
            "codex",
            "direct version after foreground batch"),
        "create direct version snapshot after foreground batch");
    require(!direct_version_id.is_nil(),
            "direct version snapshot id should not be nil");
    require(require_session_fact_i64(lifecycle,
                                     "animation.document.version_count",
                                     "direct version version_count fact") ==
                static_cast<i64>(report.snapshot.governance.version_count + 1),
            "direct version should auto-sync version_count fact");
    require(require_session_fact_i64(lifecycle,
                                     "animation.document.audit_count",
                                     "direct version audit_count fact") ==
                static_cast<i64>(audit_count_after_foreground + 1),
            "direct version should auto-sync audit_count fact");
    require(synced_workspace_view.has_value(),
            "workspace sync view should update after direct version snapshot");
    require(synced_workspace_view->version_count == report.snapshot.governance.version_count + 1,
            "workspace sync view version_count mismatch after direct version snapshot");
    require(synced_workspace_view->audit_entry_count == audit_count_after_foreground + 1,
            "workspace sync view audit_entry_count mismatch after direct version snapshot");
    require(published_snapshot.has_value(),
            "published snapshot should update after direct version snapshot");
    require(published_snapshot->governance.version_count == report.snapshot.governance.version_count + 1,
            "published snapshot version_count mismatch after direct version snapshot");
    require(published_snapshot->audit_entry_count == audit_count_after_foreground + 1,
            "published snapshot audit_entry_count mismatch after direct version snapshot");
    require_workspace_view_governance_parity(*synced_workspace_view,
                                             *published_snapshot,
                                             "workspace sync view governance parity after direct version snapshot");
    const auto direct_version_workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(direct_version_workspace_entry.has_value(),
            "workspace entry should remain present after direct version snapshot");
    require(require_json_i64(direct_version_workspace_entry->metadata_json,
                             "version_count",
                             "workspace metadata version_count after direct version snapshot") ==
                static_cast<i64>(report.snapshot.governance.version_count + 1),
            "workspace metadata version_count mismatch after direct version snapshot");
    require(require_json_i64(direct_version_workspace_entry->metadata_json,
                             "audit_count",
                             "workspace metadata audit_count after direct version snapshot") ==
                static_cast<i64>(audit_count_after_foreground + 1),
            "workspace metadata audit_count mismatch after direct version snapshot");

    const u32 audit_count_after_direct_version = static_cast<u32>(document.audit_log().size());
    const StableId direct_recovery_id = require_ok(
        document.create_recovery_point(
            "direction09.production.direct.recovery",
            "codex",
            "direct recovery after direct version"),
        "create direct recovery point after direct version snapshot");
    require(!direct_recovery_id.is_nil(),
            "direct recovery point id should not be nil");
    require(require_session_fact_i64(lifecycle,
                                     "animation.document.recovery_point_count",
                                     "direct recovery recovery_point_count fact") ==
                static_cast<i64>(report.snapshot.governance.recovery_point_count + 1),
            "direct recovery should auto-sync recovery_point_count fact");
    require(require_session_fact_i64(lifecycle,
                                     "animation.document.audit_count",
                                     "direct recovery audit_count fact") ==
                static_cast<i64>(audit_count_after_direct_version + 1),
            "direct recovery should auto-sync audit_count fact");
    require(synced_workspace_view->recovery_point_count ==
                report.snapshot.governance.recovery_point_count + 1,
            "workspace sync view recovery_point_count mismatch after direct recovery point");
    require(synced_workspace_view->audit_entry_count == audit_count_after_direct_version + 1,
            "workspace sync view audit_entry_count mismatch after direct recovery point");
    require(published_snapshot->governance.recovery_point_count ==
                report.snapshot.governance.recovery_point_count + 1,
            "published snapshot recovery_point_count mismatch after direct recovery point");
    require(published_snapshot->audit_entry_count == audit_count_after_direct_version + 1,
            "published snapshot audit_entry_count mismatch after direct recovery point");
    require_workspace_view_governance_parity(*synced_workspace_view,
                                             *published_snapshot,
                                             "workspace sync view governance parity after direct recovery point");
    const auto direct_recovery_workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(direct_recovery_workspace_entry.has_value(),
            "workspace entry should remain present after direct recovery point");
    require(require_json_i64(direct_recovery_workspace_entry->metadata_json,
                             "recovery_point_count",
                             "workspace metadata recovery_point_count after direct recovery point") ==
                static_cast<i64>(report.snapshot.governance.recovery_point_count + 1),
            "workspace metadata recovery_point_count mismatch after direct recovery point");
    require(require_json_i64(direct_recovery_workspace_entry->metadata_json,
                             "audit_count",
                             "workspace metadata audit_count after direct recovery point") ==
                static_cast<i64>(audit_count_after_direct_version + 1),
            "workspace metadata audit_count mismatch after direct recovery point");

    BatchRequest batch_request;
    batch_request.label = "direction09.production.queue";
    batch_request.targets = {opacity};
    batch_request.options.time = 1.0;
    batch_request.options.frame = 24.0;
    batch_request.options.fps = 24.0;
    batch_request.options.duration = 1.0;

    const StableId queued_task_id = require_ok(
        session.enqueue_batch("direction09-production-batch", batch_request),
        "enqueue production session background batch");
    const auto* queued_task = document.background_queue().find_task(queued_task_id);
    require(queued_task != nullptr, "queued background task missing from document");
    require(session.last_commit().has_value(),
            "enqueue batch should publish a workflow commit");
    require(session.last_commit()->kind == AnimationWorkflowKind::BatchEvaluation,
            "enqueue batch should commit as batch_evaluation workflow");
    require(queued_task->state == BackgroundTaskState::Pending,
            "queued background task should start pending");
    require(has_audit_event(document.audit_log(),
                            "background_task_pending",
                            queued_task_id.to_string()),
            "background_task_pending audit entry missing after enqueue");
    require(lifecycle.session_fact("animation.document.pending_background_tasks") == "1",
            "pending_background_tasks fact should auto-sync after enqueue");
    require(lifecycle.session_fact("animation.document.completed_background_tasks") == "0",
            "completed_background_tasks fact should remain zero after enqueue");
    require(lifecycle.session_fact("animation.document.modified") == "true",
            "modified fact should become true after background enqueue");
    require(synced_workspace_view.has_value(),
            "workspace sync view should be available after background enqueue");
    require(synced_workspace_view->modified,
            "workspace sync view should become modified after background enqueue");
    require(synced_workspace_view->pending_background_tasks == 1,
            "workspace sync view pending_background_tasks mismatch after enqueue");
    require(synced_workspace_view->completed_background_tasks == 0,
            "workspace sync view completed_background_tasks should remain zero after enqueue");
    require(synced_workspace_view->background_tasks.size() == 1,
            "workspace sync view should expose one pending background task summary after enqueue");
    require_last_workflow_surface_matches(*session.last_commit(),
                                          *synced_workspace_view,
                                          "enqueue batch last_workflow surface");
    require_workflow_subject_scope_matches(*synced_workspace_view,
                                           {queued_task_id, opacity.owner_id},
                                           {opacity},
                                           "enqueue batch last_workflow scope");
    require_background_task_summary_matches(
        require_background_task_summary(
            synced_workspace_view->background_tasks,
            queued_task->task_id,
            "workspace sync view pending background task summary after enqueue"),
        *queued_task,
        "workspace sync view pending background task summary after enqueue");
    const auto pending_workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(pending_workspace_entry.has_value(),
            "workspace entry should remain present after background enqueue");
    require(pending_workspace_entry->modified,
            "workspace entry should become modified after background enqueue");
    require_latest_background_task_facts(lifecycle,
                                         "animation.document",
                                         *queued_task,
                                         1,
                                         "pending background task facts after enqueue");
    require_background_task_json_fact(lifecycle,
                                      "animation.document",
                                      {queued_task},
                                      "pending background task json fact after enqueue");
    require_latest_background_task_metadata(pending_workspace_entry->metadata_json,
                                            *queued_task,
                                            1,
                                            "pending workspace metadata after enqueue");
    require_workspace_contract_metadata(pending_workspace_entry->metadata_json,
                                        *synced_workspace_view,
                                        lifecycle,
                                        "animation.document",
                                        "workspace metadata contract after enqueue");
    require(require_json_i64(workspace_entry->metadata_json,
                             "pending_background_tasks",
                             "workspace metadata pending_background_tasks before batch completion") == 0,
            "stale workspace_entry snapshot should remain at pre-enqueue pending count");

    require_ok(session.process_next_batch(),
               "process production session background batch");
    const auto* completed_task = document.background_queue().find_task(queued_task_id);
    require(completed_task != nullptr, "completed background task missing from document");
    require(session.last_commit().has_value(),
            "process_next_batch should publish a workflow commit on completion");
    require(session.last_commit()->kind == AnimationWorkflowKind::BatchEvaluation,
            "completed background batch should commit as batch_evaluation workflow");
    require(completed_task->state == BackgroundTaskState::Completed,
            "background task should complete after processing");
    require(completed_task->report.has_value(), "completed background task missing report");
    require(completed_task->report->status.ok(), "completed background task report failed");
    require(has_audit_event(document.audit_log(),
                            "background_task_running",
                            queued_task_id.to_string()),
            "background_task_running audit entry missing after completion");
    require(has_audit_event(document.audit_log(),
                            "background_task_completed",
                            queued_task_id.to_string()),
            "background_task_completed audit entry missing after completion");
    require(lifecycle.session_fact("animation.document.pending_background_tasks") == "0",
            "pending_background_tasks fact should auto-sync after completion");
    require(lifecycle.session_fact("animation.document.completed_background_tasks") == "1",
            "completed_background_tasks fact should auto-sync after completion");
    require(lifecycle.session_fact("animation.document.modified") == "false",
            "modified fact should return to false after background completion");
    require(!synced_workspace_view->modified,
            "workspace sync view should return to clean after background completion");
    require(synced_workspace_view->pending_background_tasks == 0,
            "workspace sync view pending_background_tasks mismatch after completion");
    require(synced_workspace_view->completed_background_tasks == 1,
            "workspace sync view completed_background_tasks mismatch after completion");
    require(synced_workspace_view->failed_background_tasks == 0,
            "workspace sync view failed_background_tasks mismatch after completion");
    require(synced_workspace_view->background_tasks.size() == 1,
            "workspace sync view should keep one completed background task summary after completion");
    require_background_task_summary_matches(
        require_background_task_summary(
            synced_workspace_view->background_tasks,
            completed_task->task_id,
            "workspace sync view completed background task summary after completion"),
        *completed_task,
        "workspace sync view completed background task summary after completion");
    require(published_snapshot.has_value(),
            "published snapshot should update after background completion");
    require(published_snapshot->pending_background_tasks == 0,
            "published snapshot pending_background_tasks mismatch after completion");
    require(published_snapshot->completed_background_tasks == 1,
            "published snapshot completed_background_tasks mismatch after completion");
    require(published_snapshot->background_tasks.size() == 1,
            "published snapshot should keep one completed background task summary after completion");
    require_background_task_summary_matches(
        require_background_task_summary(
            published_snapshot->background_tasks,
            completed_task->task_id,
            "published snapshot completed background task summary after completion"),
        *completed_task,
        "published snapshot completed background task summary after completion");
    require_workspace_view_governance_parity(*synced_workspace_view,
                                             *published_snapshot,
                                             "workspace sync view governance parity after completion");
    require_last_workflow_surface_matches(*session.last_commit(),
                                          *synced_workspace_view,
                                          "completed batch last_workflow surface");
    require_workflow_subject_scope_matches(*synced_workspace_view,
                                           {queued_task_id, opacity.owner_id},
                                           {opacity},
                                           "completed batch last_workflow scope");
    require_summary_background_counts(published_snapshot->summary,
                                      0,
                                      1,
                                      0,
                                      0,
                                      "published summary after completion");
    require_summary_runtime_health(published_snapshot->summary,
                                   published_snapshot->governance.runtime_health.failed_bindings,
                                   published_snapshot->governance.runtime_health.bindings_needing_recovery,
                                   published_snapshot->governance.runtime_health.total_recovery_count,
                                   published_snapshot->governance.runtime_health.status.ok(),
                                   "published summary after completion");
    require_governance_background_counts(document.governance_report(),
                                         0,
                                         1,
                                         0,
                                         0,
                                         "document governance after completion");
    require_governance_background_counts(published_snapshot->governance,
                                         0,
                                         1,
                                         0,
                                         0,
                                         "published snapshot governance after completion");

    const auto refreshed_workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(refreshed_workspace_entry.has_value(),
            "workspace entry should remain present after background completion");
    require(!refreshed_workspace_entry->modified,
            "workspace entry should return to clean after background completion");
    require(require_json_i64(refreshed_workspace_entry->metadata_json,
                             "pending_background_tasks",
                             "workspace metadata pending_background_tasks after batch completion") == 0,
            "workspace metadata pending_background_tasks mismatch after completion");
    require(require_json_i64(refreshed_workspace_entry->metadata_json,
                             "completed_background_tasks",
                             "workspace metadata completed_background_tasks after batch completion") == 1,
            "workspace metadata completed_background_tasks mismatch after completion");
    require_latest_background_task_facts(lifecycle,
                                         "animation.document",
                                         *completed_task,
                                         1,
                                         "completed background task facts after completion");
    require_background_task_json_fact(lifecycle,
                                      "animation.document",
                                      {completed_task},
                                      "completed background task json fact after completion");
    require_latest_background_task_metadata(refreshed_workspace_entry->metadata_json,
                                            *completed_task,
                                            1,
                                            "completed workspace metadata after completion");
    require_workspace_contract_metadata(refreshed_workspace_entry->metadata_json,
                                        *synced_workspace_view,
                                        lifecycle,
                                        "animation.document",
                                        "workspace metadata contract after completion");
    require(lifecycle.session_fact("animation.document.has_blockers") == "false",
            "has_blockers fact should remain false after completion");

    BatchRequest failed_batch_request;
    failed_batch_request.label = "direction09.production.failed";
    failed_batch_request.include_all_if_empty = false;
    failed_batch_request.targets = {
        expr::ParameterAddress{
            object->object_id,
            "style",
            "missing",
        },
    };

    const StableId failed_task_id = require_ok(
        session.enqueue_batch("direction09-production-failed-batch", failed_batch_request),
        "enqueue production session failed background batch");
    const auto failed_status = session.process_next_batch();
    require(!failed_status.ok(),
            "failed background batch should surface a non-ok status");
    const auto* failed_task = document.background_queue().find_task(failed_task_id);
    require(failed_task != nullptr, "failed background task missing from document");
    require(session.last_commit().has_value(),
            "failed process_next_batch should publish a workflow commit");
    require(session.last_commit()->kind == AnimationWorkflowKind::BatchEvaluation,
            "failed background batch should commit as batch_evaluation workflow");
    require(failed_task->state == BackgroundTaskState::Failed,
            "background task should fail for an invalid target");
    require(failed_task->report.has_value(), "failed background task missing report");
    require(!failed_task->report->status.ok(), "failed background task report should be non-ok");
    require(has_audit_event(document.audit_log(),
                            "background_task_failed",
                            failed_task_id.to_string()),
            "background_task_failed audit entry missing after failure");
    require(lifecycle.session_fact("animation.document.pending_background_tasks") == "0",
            "pending_background_tasks fact should remain zero after failure");
    require(lifecycle.session_fact("animation.document.completed_background_tasks") == "1",
            "completed_background_tasks fact should preserve completed count after failure");
    require(lifecycle.session_fact("animation.document.failed_background_tasks") == "1",
            "failed_background_tasks fact should auto-sync after failure");
    require(lifecycle.session_fact("animation.document.cancelled_background_tasks") == "0",
            "cancelled_background_tasks fact should remain zero before cancellation");
    require(lifecycle.session_fact("animation.document.has_blockers") == "true",
            "has_blockers fact should become true after failure");
    require(lifecycle.session_fact("animation.document.modified") == "true",
            "modified fact should become true after failed background task");
    require(synced_workspace_view.has_value(),
            "workspace sync view should be available after failed background task");
    require(synced_workspace_view->modified,
            "workspace sync view should become modified after failed background task");
    require(synced_workspace_view->completed_background_tasks == 1,
            "workspace sync view completed_background_tasks should preserve completed count after failure");
    require(synced_workspace_view->failed_background_tasks == 1,
            "workspace sync view failed_background_tasks mismatch after failure");
    require(synced_workspace_view->cancelled_background_tasks == 0,
            "workspace sync view cancelled_background_tasks should remain zero after failure");
    require(synced_workspace_view->background_tasks.size() == 2,
            "workspace sync view should expose completed and failed task summaries after failure");
    require_background_task_order(synced_workspace_view->background_tasks,
                                  {failed_task->task_id, completed_task->task_id},
                                  "workspace sync view background task order after failure");
    require_background_task_summary_matches(
        require_background_task_summary(
            synced_workspace_view->background_tasks,
            failed_task->task_id,
            "workspace sync view failed background task summary after failure"),
        *failed_task,
        "workspace sync view failed background task summary after failure");
    require(published_snapshot.has_value(),
            "published snapshot should update after failed background task");
    require(published_snapshot->failed_background_tasks == 1,
            "published snapshot failed_background_tasks mismatch after failure");
    require(published_snapshot->cancelled_background_tasks == 0,
            "published snapshot cancelled_background_tasks should remain zero after failure");
    require(published_snapshot->background_tasks.size() == 2,
            "published snapshot should expose completed and failed task summaries after failure");
    require_background_task_order(published_snapshot->background_tasks,
                                  {failed_task->task_id, completed_task->task_id},
                                  "published snapshot background task order after failure");
    require_background_task_summary_matches(
        require_background_task_summary(
            published_snapshot->background_tasks,
            failed_task->task_id,
            "published snapshot failed background task summary after failure"),
        *failed_task,
        "published snapshot failed background task summary after failure");
    require_workspace_view_governance_parity(*synced_workspace_view,
                                             *published_snapshot,
                                             "workspace sync view governance parity after failure");
    require_last_workflow_surface_matches(*session.last_commit(),
                                          *synced_workspace_view,
                                          "failed batch last_workflow surface");
    require_workflow_subject_scope_matches(*synced_workspace_view,
                                           {failed_task_id, object->object_id},
                                           failed_batch_request.targets,
                                           "failed batch last_workflow scope");
    require(published_snapshot->module_state == ModuleAssemblyState::Failed,
            "module_state should become failed after failed background task");
    require_summary_background_counts(published_snapshot->summary,
                                      0,
                                      1,
                                      1,
                                      0,
                                      "published summary after failure");
    require_summary_runtime_health(published_snapshot->summary,
                                   published_snapshot->governance.runtime_health.failed_bindings,
                                   published_snapshot->governance.runtime_health.bindings_needing_recovery,
                                   published_snapshot->governance.runtime_health.total_recovery_count,
                                   published_snapshot->governance.runtime_health.status.ok(),
                                   "published summary after failure");
    require_governance_background_counts(document.governance_report(),
                                         0,
                                         1,
                                         1,
                                         0,
                                         "document governance after failure");
    require_governance_background_counts(published_snapshot->governance,
                                         0,
                                         1,
                                         1,
                                         0,
                                         "published snapshot governance after failure");

    const auto failed_workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(failed_workspace_entry.has_value(),
            "workspace entry should remain present after failed background task");
    require(failed_workspace_entry->modified,
            "workspace entry should become modified after failed background task");
    require(require_json_i64(failed_workspace_entry->metadata_json,
                             "failed_background_tasks",
                             "workspace metadata failed_background_tasks after failure") == 1,
            "workspace metadata failed_background_tasks mismatch after failure");
    require(require_json_i64(failed_workspace_entry->metadata_json,
                             "cancelled_background_tasks",
                             "workspace metadata cancelled_background_tasks after failure") == 0,
            "workspace metadata cancelled_background_tasks should remain zero after failure");
    require(require_json_i64(failed_workspace_entry->metadata_json,
                             "lifecycle_bound_objects",
                             "workspace metadata lifecycle_bound_objects after failure") ==
                static_cast<i64>(published_snapshot->governance.lifecycle_bound_objects),
            "workspace metadata lifecycle_bound_objects mismatch after failure");
    require_latest_background_task_facts(lifecycle,
                                         "animation.document",
                                         *failed_task,
                                         2,
                                         "failed background task facts after failure");
    require_background_task_json_fact(lifecycle,
                                      "animation.document",
                                      {failed_task, completed_task},
                                      "failed background task json fact after failure");
    require_latest_background_task_metadata(failed_workspace_entry->metadata_json,
                                            *failed_task,
                                            2,
                                            "failed workspace metadata after failure");
    require_background_task_metadata_order(failed_workspace_entry->metadata_json,
                                           {failed_task->task_id, completed_task->task_id},
                                           "failed workspace metadata order after failure");
    require_workspace_contract_metadata(failed_workspace_entry->metadata_json,
                                        *synced_workspace_view,
                                        lifecycle,
                                        "animation.document",
                                        "workspace metadata contract after failure");

    const StableId cancelled_task_id = require_ok(
        session.enqueue_batch("direction09-production-cancelled-batch", batch_request),
        "enqueue production session cancelled background batch");
    auto cancelled_token = std::make_shared<CancelToken>();
    cancelled_token->cancel_with_reason("direction09 smoke cancel before execution");
    const auto cancelled_status = session.process_next_batch(nullptr, cancelled_token);
    require(cancelled_status.error().code() == StatusCode::Cancelled,
            "cancelled background batch should report cancelled status");
    const auto* cancelled_task = document.background_queue().find_task(cancelled_task_id);
    require(cancelled_task != nullptr, "cancelled background task missing from document");
    require(session.last_commit().has_value(),
            "cancelled process_next_batch should publish a workflow commit");
    require(session.last_commit()->kind == AnimationWorkflowKind::BatchEvaluation,
            "cancelled background batch should commit as batch_evaluation workflow");
    require(cancelled_task->state == BackgroundTaskState::Cancelled,
            "background task should cancel before execution");
    require(!cancelled_task->report.has_value(),
            "cancelled-before-execution task should not have a report");
    require(has_audit_event(document.audit_log(),
                            "background_task_cancelled",
                            cancelled_task_id.to_string()),
            "background_task_cancelled audit entry missing after cancellation");
    require(lifecycle.session_fact("animation.document.pending_background_tasks") == "0",
            "pending_background_tasks fact should remain zero after cancellation");
    require(lifecycle.session_fact("animation.document.completed_background_tasks") == "1",
            "completed_background_tasks fact should preserve completed count after cancellation");
    require(lifecycle.session_fact("animation.document.failed_background_tasks") == "1",
            "failed_background_tasks fact should preserve failed count after cancellation");
    require(lifecycle.session_fact("animation.document.cancelled_background_tasks") == "1",
            "cancelled_background_tasks fact should auto-sync after cancellation");
    require(lifecycle.session_fact("animation.document.has_blockers") == "true",
            "has_blockers fact should remain true after cancellation");
    require(lifecycle.session_fact("animation.document.modified") == "true",
            "modified fact should remain true after failed+cancelled tasks");
    require(synced_workspace_view->completed_background_tasks == 1,
            "workspace sync view completed_background_tasks should preserve completed count after cancellation");
    require(synced_workspace_view->failed_background_tasks == 1,
            "workspace sync view failed_background_tasks mismatch after cancellation");
    require(synced_workspace_view->cancelled_background_tasks == 1,
            "workspace sync view cancelled_background_tasks mismatch after cancellation");
    require(synced_workspace_view->background_tasks.size() == 3,
            "workspace sync view should expose completed, failed, and cancelled task summaries after cancellation");
    require_background_task_order(synced_workspace_view->background_tasks,
                                  {cancelled_task->task_id,
                                   failed_task->task_id,
                                   completed_task->task_id},
                                  "workspace sync view background task order after cancellation");
    require_background_task_summary_matches(
        require_background_task_summary(
            synced_workspace_view->background_tasks,
            cancelled_task->task_id,
            "workspace sync view cancelled background task summary after cancellation"),
        *cancelled_task,
        "workspace sync view cancelled background task summary after cancellation");
    require(published_snapshot->failed_background_tasks == 1,
            "published snapshot failed_background_tasks mismatch after cancellation");
    require(published_snapshot->cancelled_background_tasks == 1,
            "published snapshot cancelled_background_tasks mismatch after cancellation");
    require(published_snapshot->background_tasks.size() == 3,
            "published snapshot should expose completed, failed, and cancelled task summaries after cancellation");
    require_background_task_order(published_snapshot->background_tasks,
                                  {cancelled_task->task_id,
                                   failed_task->task_id,
                                   completed_task->task_id},
                                  "published snapshot background task order after cancellation");
    require_background_task_summary_matches(
        require_background_task_summary(
            published_snapshot->background_tasks,
            cancelled_task->task_id,
            "published snapshot cancelled background task summary after cancellation"),
        *cancelled_task,
        "published snapshot cancelled background task summary after cancellation");
    require_workspace_view_governance_parity(*synced_workspace_view,
                                             *published_snapshot,
                                             "workspace sync view governance parity after cancellation");
    require_last_workflow_surface_matches(*session.last_commit(),
                                          *synced_workspace_view,
                                          "cancelled batch last_workflow surface");
    require_workflow_subject_scope_matches(*synced_workspace_view,
                                           {cancelled_task_id, opacity.owner_id},
                                           {opacity},
                                           "cancelled batch last_workflow scope");
    require(published_snapshot->module_state == ModuleAssemblyState::Failed,
            "module_state should remain failed after cancellation");
    require_summary_background_counts(published_snapshot->summary,
                                      0,
                                      1,
                                      1,
                                      1,
                                      "published summary after cancellation");
    require_summary_runtime_health(published_snapshot->summary,
                                   published_snapshot->governance.runtime_health.failed_bindings,
                                   published_snapshot->governance.runtime_health.bindings_needing_recovery,
                                   published_snapshot->governance.runtime_health.total_recovery_count,
                                   published_snapshot->governance.runtime_health.status.ok(),
                                   "published summary after cancellation");
    require_governance_background_counts(document.governance_report(),
                                         0,
                                         1,
                                         1,
                                         1,
                                         "document governance after cancellation");
    require_governance_background_counts(published_snapshot->governance,
                                         0,
                                         1,
                                         1,
                                         1,
                                         "published snapshot governance after cancellation");

    const auto cancelled_workspace_entry = lifecycle.workspace_entry("animation.document.smoke");
    require(cancelled_workspace_entry.has_value(),
            "workspace entry should remain present after cancelled background task");
    require(cancelled_workspace_entry->modified,
            "workspace entry should remain modified after failed+cancelled tasks");
    require(require_json_i64(cancelled_workspace_entry->metadata_json,
                             "failed_background_tasks",
                             "workspace metadata failed_background_tasks after cancellation") == 1,
            "workspace metadata failed_background_tasks mismatch after cancellation");
    require(require_json_i64(cancelled_workspace_entry->metadata_json,
                             "cancelled_background_tasks",
                             "workspace metadata cancelled_background_tasks after cancellation") == 1,
            "workspace metadata cancelled_background_tasks mismatch after cancellation");
    require(require_json_i64(cancelled_workspace_entry->metadata_json,
                             "lifecycle_bound_objects",
                             "workspace metadata lifecycle_bound_objects after cancellation") ==
                static_cast<i64>(published_snapshot->governance.lifecycle_bound_objects),
            "workspace metadata lifecycle_bound_objects mismatch after cancellation");
    require_latest_background_task_facts(lifecycle,
                                         "animation.document",
                                         *cancelled_task,
                                         3,
                                         "cancelled background task facts after cancellation");
    require_background_task_json_fact(lifecycle,
                                      "animation.document",
                                      {cancelled_task, failed_task, completed_task},
                                      "cancelled background task json fact after cancellation");
    require_latest_background_task_metadata(cancelled_workspace_entry->metadata_json,
                                            *cancelled_task,
                                            3,
                                            "cancelled workspace metadata after cancellation");
    require_background_task_metadata_order(cancelled_workspace_entry->metadata_json,
                                           {cancelled_task->task_id,
                                            failed_task->task_id,
                                            completed_task->task_id},
                                           "cancelled workspace metadata order after cancellation");
    require_workspace_contract_metadata(cancelled_workspace_entry->metadata_json,
                                        *synced_workspace_view,
                                        lifecycle,
                                        "animation.document",
                                        "workspace metadata contract after cancellation");

    session.on_state_published.disconnect(published_snapshot_connection);
    session.on_workspace_synced.disconnect(synced_workspace_connection);

    require_ok(
        session.remove_workspace_entry("animation.document.smoke"),
        "remove workspace entry");
    require(!lifecycle.workspace_entry("animation.document.smoke").has_value(),
            "workspace entry should be removed");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean, "animation_production_session_smoke.shutdown"),
        "begin lifecycle shutdown");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown");

    std::filesystem::remove_all(runtime_root);
}

void assert_animation_restore_runtime_sync_smoke() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AnimationRestoreRuntimeSyncSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for restore runtime sync");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for restore runtime sync");

    const auto workspace_root = runtime_root / "workspace";
    std::filesystem::create_directories(workspace_root / "autosave");
    const auto primary_path = workspace_root / "animation_primary.anim.json";
    const auto recovery_path = workspace_root / "autosave" / "animation_recovery.anim.json";

    AnimationDocument primary_document("Animation Restore Primary");
    seed_restore_primary_document(primary_document);
    require_ok(primary_document.save_to_json(primary_path.string()), "save primary animation restore document");

    AnimationDocument recovery_document("Animation Restore Recovery");
    seed_restore_recovery_document(recovery_document);
    require_ok(recovery_document.save_to_json(recovery_path.string()), "save recovery animation restore document");

    SessionWorkspaceEntry entry;
    entry.binding_key = "animation.document.restore_runtime_sync";
    entry.module = "animation";
    entry.surface = "hola.animation";
    entry.kind = "animation_document";
    entry.display_name = "Animation Restore Runtime Sync";
    entry.primary_path = primary_path.string();
    entry.recovery_path = recovery_path.string();
    entry.modified = true;
    entry.restore_on_launch = true;

    SessionRestorePlan plan;
    plan.surface = "hola.app";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore animation workspace for runtime sync smoke");
    require(summary.restored_animation_count == 1,
            "restore runtime sync smoke should restore one animation workspace");
    require(catalog.animations().size() == 1,
            "restore runtime sync smoke should retain one restored animation workspace");

    const auto& restored = catalog.animations().front();
    require(restored.restored_from_recovery,
            "restore runtime sync smoke should prefer recovery snapshot");
    require(restored.document != nullptr,
            "restore runtime sync smoke should populate restored document");
    require(restored.session != nullptr,
            "restore runtime sync smoke should populate restored session");

    const std::string fact_prefix =
        animation_workspace_restore_fact_prefix(entry.binding_key, restored.document->document_id());
    const auto initial_snapshot = restored.session->snapshot();
    require(initial_snapshot.last_recovered > 0,
            "restored animation runtime sync smoke should start with recovered bindings");

    const auto inherited_view = restored.session->describe_workspace_entry();
    require(inherited_view.binding_key == entry.binding_key,
            "describe_workspace_entry should inherit restored binding key");
    require(inherited_view.surface == entry.surface,
            "describe_workspace_entry should inherit restored surface");
    require(inherited_view.kind == entry.kind,
            "describe_workspace_entry should inherit restored kind");
    require(inherited_view.primary_path == path::normalize(primary_path.string()),
            "describe_workspace_entry should inherit restored primary path");
    require(inherited_view.recovery_path == path::normalize(recovery_path.string()),
            "describe_workspace_entry should inherit restored recovery path");
    require_workspace_view_governance_parity(inherited_view,
                                             initial_snapshot,
                                             "restored inherited view governance parity");
    require(inherited_view.background_tasks.empty(),
            "restored inherited view should start with no background task summaries");
    require(initial_snapshot.background_tasks.empty(),
            "restored initial snapshot should start with no background task summaries");

    require_ok(restored.session->sync_workspace_entry(),
               "sync_workspace_entry should inherit restored runtime context");
    require_ok(restored.session->sync_session_facts(),
               "sync_session_facts should inherit restored runtime context");

    require(lifecycle.session_fact(fact_prefix + ".binding_key") == entry.binding_key,
            "workspace restore binding_key fact mismatch after inherited sync");
    require(lifecycle.session_fact(fact_prefix + ".surface") == entry.surface,
            "workspace restore surface fact mismatch after inherited sync");
    require(lifecycle.session_fact("animation.document.recovery_point_count").empty(),
            "animation.document facts should remain unused after restore");

    const i64 initial_recovery_point_count = require_session_fact_i64(
        lifecycle,
        fact_prefix + ".recovery_point_count",
        "initial restored recovery_point_count");
    const i64 initial_last_recovered = require_session_fact_i64(
        lifecycle,
        fact_prefix + ".last_recovered",
        "initial restored last_recovered");
    require(initial_recovery_point_count ==
                static_cast<i64>(initial_snapshot.governance.recovery_point_count),
            "initial restored recovery_point_count fact should match session snapshot");
    require(initial_last_recovered == static_cast<i64>(initial_snapshot.last_recovered),
            "initial restored last_recovered fact should match session snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".object_count",
                "initial restored object_count") ==
                static_cast<i64>(initial_snapshot.governance.object_count),
            "initial restored object_count fact should match session snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".lifecycle_bound_objects",
                "initial restored lifecycle_bound_objects") ==
                static_cast<i64>(initial_snapshot.governance.lifecycle_bound_objects),
            "initial restored lifecycle_bound_objects fact should match session snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".runtime_failed_bindings",
                "initial restored runtime_failed_bindings") ==
                static_cast<i64>(initial_snapshot.governance.runtime_health.failed_bindings),
            "initial restored runtime_failed_bindings fact should match session snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".runtime_total_recovery_count",
                "initial restored runtime_total_recovery_count") ==
                static_cast<i64>(initial_snapshot.governance.runtime_health.total_recovery_count),
            "initial restored runtime_total_recovery_count fact should match session snapshot");
    require(lifecycle.session_fact(fact_prefix + ".runtime_has_errors") ==
                (initial_snapshot.governance.runtime_health.has_errors ? "true" : "false"),
            "initial restored runtime_has_errors fact should match session snapshot");
    require(lifecycle.session_fact(fact_prefix + ".runtime_recovery_required") ==
                (initial_snapshot.governance.runtime_health.recovery_required ? "true" : "false"),
            "initial restored runtime_recovery_required fact should match session snapshot");
    require(lifecycle.session_fact(fact_prefix + ".has_blockers") ==
                (initial_snapshot.governance.has_blockers ? "true" : "false"),
            "initial restored has_blockers fact should match session snapshot");
    require(lifecycle.session_fact(fact_prefix + ".background_task_count") == "0",
            "initial restored background_task_count fact should start at zero");
    require_background_task_json_fact(lifecycle,
                                      fact_prefix,
                                      {},
                                      "initial restored background_tasks_json fact should start empty");
    require(lifecycle.session_fact(fact_prefix + ".latest_background_task_id").empty(),
            "initial restored latest_background_task_id fact should start empty");
    require(lifecycle.session_fact(fact_prefix + ".latest_background_task_created_at_ms").empty(),
            "initial restored latest_background_task_created_at_ms fact should start empty");
    require(lifecycle.session_fact(fact_prefix + ".latest_background_task_started_at_ms").empty(),
            "initial restored latest_background_task_started_at_ms fact should start empty");
    require(lifecycle.session_fact(fact_prefix + ".latest_background_task_finished_at_ms").empty(),
            "initial restored latest_background_task_finished_at_ms fact should start empty");

    const u32 restored_audit_count_after_initial_sync =
        static_cast<u32>(restored.document->audit_log().size());
    const u32 restored_version_count_after_initial_sync =
        static_cast<u32>(restored.document->versions().size());
    const u32 restored_recovery_count_after_initial_sync =
        static_cast<u32>(restored.document->recovery_points().size());

    const StableId restored_direct_version_id = require_ok(
        restored.document->create_version_snapshot(
            "restore.runtime.direct.version",
            "codex",
            "restore runtime direct version"),
        "create restored direct version snapshot");
    require(!restored_direct_version_id.is_nil(),
            "restored direct version snapshot id should not be nil");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".version_count",
                "restored direct version version_count") ==
                static_cast<i64>(restored_version_count_after_initial_sync + 1),
            "restore fact prefix version_count should update after direct version snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".audit_count",
                "restored direct version audit_count") ==
                static_cast<i64>(restored_audit_count_after_initial_sync + 1),
            "restore fact prefix audit_count should update after direct version snapshot");
    require(lifecycle.session_fact("animation.document.version_count").empty(),
            "restored direct version should not drift sync to animation.document version_count");
    require(lifecycle.session_fact("animation.document.audit_count").empty(),
            "restored direct version should not drift sync to animation.document audit_count");
    const auto restored_direct_version_view = restored.session->describe_workspace_entry();
    require(restored_direct_version_view.version_count ==
                restored_version_count_after_initial_sync + 1,
            "restored workspace view version_count mismatch after direct version snapshot");
    require(restored_direct_version_view.audit_entry_count ==
                restored_audit_count_after_initial_sync + 1,
            "restored workspace view audit_entry_count mismatch after direct version snapshot");
    const auto restored_direct_version_entry = lifecycle.workspace_entry(entry.binding_key);
    require(restored_direct_version_entry.has_value(),
            "restored workspace entry should remain present after direct version snapshot");
    require(require_json_i64(restored_direct_version_entry->metadata_json,
                             "version_count",
                             "restored workspace metadata version_count after direct version snapshot") ==
                static_cast<i64>(restored_version_count_after_initial_sync + 1),
            "restored workspace metadata version_count mismatch after direct version snapshot");
    require(require_json_i64(restored_direct_version_entry->metadata_json,
                             "audit_count",
                             "restored workspace metadata audit_count after direct version snapshot") ==
                static_cast<i64>(restored_audit_count_after_initial_sync + 1),
            "restored workspace metadata audit_count mismatch after direct version snapshot");
    require(require_json_i64(restored_direct_version_entry->metadata_json,
                             "background_task_count",
                             "restored workspace metadata background_task_count after direct version snapshot") == 0,
            "restored workspace metadata background_task_count should remain zero after direct version snapshot");

    const u32 restored_audit_count_after_direct_version =
        static_cast<u32>(restored.document->audit_log().size());
    const StableId restored_direct_recovery_id = require_ok(
        restored.document->create_recovery_point(
            "restore.runtime.direct.recovery",
            "codex",
            "restore runtime direct recovery"),
        "create restored direct recovery point");
    require(!restored_direct_recovery_id.is_nil(),
            "restored direct recovery point id should not be nil");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".recovery_point_count",
                "restored direct recovery recovery_point_count") ==
                static_cast<i64>(restored_recovery_count_after_initial_sync + 1),
            "restore fact prefix recovery_point_count should update after direct recovery point");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".audit_count",
                "restored direct recovery audit_count") ==
                static_cast<i64>(restored_audit_count_after_direct_version + 1),
            "restore fact prefix audit_count should update after direct recovery point");
    require(lifecycle.session_fact("animation.document.recovery_point_count").empty(),
            "restored direct recovery should not drift sync to animation.document recovery_point_count");
    require(lifecycle.session_fact("animation.document.audit_count").empty(),
            "restored direct recovery should not drift sync to animation.document audit_count");
    const auto restored_direct_recovery_view = restored.session->describe_workspace_entry();
    require(restored_direct_recovery_view.recovery_point_count ==
                restored_recovery_count_after_initial_sync + 1,
            "restored workspace view recovery_point_count mismatch after direct recovery point");
    require(restored_direct_recovery_view.audit_entry_count ==
                restored_audit_count_after_direct_version + 1,
            "restored workspace view audit_entry_count mismatch after direct recovery point");
    const auto restored_direct_recovery_entry = lifecycle.workspace_entry(entry.binding_key);
    require(restored_direct_recovery_entry.has_value(),
            "restored workspace entry should remain present after direct recovery point");
    require(require_json_i64(restored_direct_recovery_entry->metadata_json,
                             "recovery_point_count",
                             "restored workspace metadata recovery_point_count after direct recovery point") ==
                static_cast<i64>(restored_recovery_count_after_initial_sync + 1),
            "restored workspace metadata recovery_point_count mismatch after direct recovery point");
    require(require_json_i64(restored_direct_recovery_entry->metadata_json,
                             "audit_count",
                             "restored workspace metadata audit_count after direct recovery point") ==
                static_cast<i64>(restored_audit_count_after_direct_version + 1),
            "restored workspace metadata audit_count mismatch after direct recovery point");
    require(require_json_i64(restored_direct_recovery_entry->metadata_json,
                             "background_task_count",
                             "restored workspace metadata background_task_count after direct recovery point") == 0,
            "restored workspace metadata background_task_count should remain zero after direct recovery point");

    AnimationWorkflowRequest commit_request;
    commit_request.workflow_key = "restore.followup.commit";
    commit_request.actor = "codex";
    commit_request.summary = "post restore workflow commit";

    auto commit_session = require_ok(
        restored.session->begin_workflow(commit_request),
        "begin restored follow-up commit workflow");
    require(commit_session.fact_prefix == fact_prefix,
            "commit workflow should inherit workspace restore fact prefix");
    require(commit_session.workspace.binding_key == entry.binding_key,
            "commit workflow should inherit restored binding key");
    require(commit_session.workspace.surface == entry.surface,
            "commit workflow should inherit restored surface");
    require(commit_session.workspace.kind == entry.kind,
            "commit workflow should inherit restored kind");
    require(commit_session.workspace.primary_path == path::normalize(primary_path.string()),
            "commit workflow should inherit restored primary path");
    require(commit_session.workspace.recovery_path == path::normalize(recovery_path.string()),
            "commit workflow should inherit restored recovery path");

    const auto object_ids = restored.document->object_model().object_ids();
    require(!object_ids.empty(),
            "restored follow-up commit workflow should have at least one animation object");
    const expr::ParameterAddress restored_broken{
        object_ids.front(),
        "style",
        "broken",
    };
    require_ok(
        restored.document->object_model().set_expression(
            restored_broken,
            "driver + 0.5"),
        "repair restored broken expression");
    require_ok(
        restored.document->object_model().evaluate({}),
        "evaluate restored document after repairing recovered expression");

    const auto post_mutation_snapshot = restored.session->snapshot();
    require(post_mutation_snapshot.last_recovered < initial_snapshot.last_recovered,
            "follow-up repair should reduce last_recovered before commit");

    const auto commit_report = restored.session->commit_workflow(commit_session);
    require(commit_report.status.ok(),
            "commit restored follow-up workflow: " + commit_report.status.to_string());
    require(commit_report.synced_workspace_entry,
            "commit restored follow-up workflow should sync workspace entry");
    require(commit_report.synced_session_facts,
            "commit restored follow-up workflow should sync session facts");

    const auto committed_snapshot = restored.session->snapshot();
    const i64 committed_recovery_point_count = require_session_fact_i64(
        lifecycle,
        fact_prefix + ".recovery_point_count",
        "committed restored recovery_point_count");
    const i64 committed_last_recovered = require_session_fact_i64(
        lifecycle,
        fact_prefix + ".last_recovered",
        "committed restored last_recovered");
    require(committed_recovery_point_count > initial_recovery_point_count,
            "recovery_point_count should continue updating under workspace restore prefix");
    require(committed_recovery_point_count ==
                static_cast<i64>(commit_report.snapshot.governance.recovery_point_count),
            "committed recovery_point_count fact should match commit snapshot");
    require(committed_recovery_point_count ==
                static_cast<i64>(committed_snapshot.governance.recovery_point_count),
            "committed recovery_point_count fact should match session snapshot");
    require(committed_last_recovered != initial_last_recovered,
            "last_recovered should continue updating under workspace restore prefix");
    require(committed_last_recovered == static_cast<i64>(commit_report.snapshot.last_recovered),
            "committed last_recovered fact should match commit snapshot");
    require(committed_last_recovered == static_cast<i64>(committed_snapshot.last_recovered),
            "committed last_recovered fact should match session snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".runtime_failed_bindings",
                "committed restored runtime_failed_bindings") ==
                static_cast<i64>(committed_snapshot.governance.runtime_health.failed_bindings),
            "committed runtime_failed_bindings fact should match session snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".runtime_total_recovery_count",
                "committed restored runtime_total_recovery_count") ==
                static_cast<i64>(committed_snapshot.governance.runtime_health.total_recovery_count),
            "committed runtime_total_recovery_count fact should match session snapshot");
    require(lifecycle.session_fact(fact_prefix + ".runtime_has_errors") ==
                (committed_snapshot.governance.runtime_health.has_errors ? "true" : "false"),
            "committed runtime_has_errors fact should match session snapshot");
    require(lifecycle.session_fact(fact_prefix + ".last_workflow_id") ==
                commit_report.workflow_id.to_string(),
            "workspace restore last_workflow_id fact mismatch after commit");
    require(lifecycle.session_fact("animation.document.recovery_point_count").empty(),
            "commit should not drift restored runtime sync back to animation.document facts");

    const auto committed_workspace_entry = lifecycle.workspace_entry(entry.binding_key);
    require(committed_workspace_entry.has_value(),
            "committed restored workspace entry should remain present");
    require(committed_workspace_entry->last_recovered ==
                static_cast<u32>(committed_last_recovered),
            "workspace entry last_recovered should stay aligned after commit");
    const auto committed_view = restored.session->describe_workspace_entry();
    require_last_workflow_surface_matches(commit_report,
                                          committed_view,
                                          "restored follow-up workspace workflow surface");
    require_workspace_contract_metadata(committed_workspace_entry->metadata_json,
                                        committed_view,
                                        lifecycle,
                                        fact_prefix,
                                        "restored follow-up workspace contract");

    AnimationWorkflowRequest rollback_request;
    rollback_request.workflow_key = "restore.followup.rollback";
    rollback_request.actor = "codex";
    rollback_request.summary = "post restore workflow rollback";

    auto rollback_session = require_ok(
        restored.session->begin_workflow(rollback_request),
        "begin restored follow-up rollback workflow");
    require(rollback_session.fact_prefix == fact_prefix,
            "rollback workflow should inherit workspace restore fact prefix");
    require(rollback_session.workspace.binding_key == entry.binding_key,
            "rollback workflow should inherit restored binding key");
    const auto rollback_status = restored.session->rollback_workflow(
        rollback_session,
        "post restore rollback");
    require(rollback_status.ok(),
            "rollback restored follow-up workflow: " + rollback_status.to_string());

    const auto rolled_back_snapshot = restored.session->snapshot();
    const i64 rolled_back_recovery_point_count = require_session_fact_i64(
        lifecycle,
        fact_prefix + ".recovery_point_count",
        "rolled back restored recovery_point_count");
    require(rolled_back_recovery_point_count >
                committed_recovery_point_count,
            "rollback workflow should keep syncing workspace restore recovery_point_count");
    require(rolled_back_recovery_point_count ==
                static_cast<i64>(rolled_back_snapshot.governance.recovery_point_count),
            "rolled back recovery_point_count fact should match session snapshot");
    require(require_session_fact_i64(
                lifecycle,
                fact_prefix + ".last_recovered",
                "rolled back restored last_recovered") ==
                static_cast<i64>(rolled_back_snapshot.last_recovered),
            "rolled back last_recovered fact should match session snapshot");
    require(lifecycle.session_fact("animation.document.recovery_point_count").empty(),
            "rollback should not drift restored runtime sync back to animation.document facts");

    BatchRequest failed_batch_request;
    failed_batch_request.label = "restore.failed.batch";
    failed_batch_request.include_all_if_empty = false;
    failed_batch_request.targets = {
        expr::ParameterAddress{
            restored.document->document_id(),
            "style",
            "missing",
        },
    };
    const StableId failed_task_id = restored.document->enqueue_batch("restore-failed-batch",
                                                                     failed_batch_request);
    const auto failed_status = restored.document->process_next_batch();
    require(!failed_status.ok(),
            "restored failed background batch should surface a non-ok status");
    const auto* failed_task = restored.document->background_queue().find_task(failed_task_id);
    require(failed_task != nullptr, "restored failed background task missing from document");
    require(failed_task->state == BackgroundTaskState::Failed,
            "restored failed background task should enter failed state");
    require(failed_task->report.has_value(), "restored failed background task missing report");
    require(!failed_task->report->status.ok(), "restored failed background task report should be non-ok");

    const auto restored_failed_view = restored.session->describe_workspace_entry();
    require(restored_failed_view.completed_background_tasks == 0,
            "restored workspace view completed_background_tasks should remain zero after failure");
    require(restored_failed_view.failed_background_tasks == 1,
            "restored workspace view failed_background_tasks mismatch after failure");
    require(restored_failed_view.cancelled_background_tasks == 0,
            "restored workspace view cancelled_background_tasks should remain zero after failure");
    require(restored_failed_view.background_tasks.size() == 1,
            "restored workspace view should expose one failed task summary after failure");
    require_background_task_summary_matches(
        require_background_task_summary(
            restored_failed_view.background_tasks,
            failed_task->task_id,
            "restored workspace view failed task summary after failure"),
        *failed_task,
        "restored workspace view failed task summary after failure");
    require_governance_background_counts(restored.document->governance_report(),
                                         0,
                                         0,
                                         1,
                                         0,
                                         "restored document governance after failure");
    const auto restored_failed_snapshot = restored.session->snapshot();
    require_governance_background_counts(restored_failed_snapshot.governance,
                                         0,
                                         0,
                                         1,
                                         0,
                                         "restored snapshot governance after failure");
    require(restored_failed_snapshot.background_tasks.size() == 1,
            "restored snapshot should expose one failed task summary after failure");
    require_background_task_summary_matches(
        require_background_task_summary(
            restored_failed_snapshot.background_tasks,
            failed_task->task_id,
            "restored snapshot failed task summary after failure"),
        *failed_task,
        "restored snapshot failed task summary after failure");
    require_workspace_view_governance_parity(restored_failed_view,
                                             restored_failed_snapshot,
                                             "restored workspace view governance parity after failure");
    require_summary_background_counts(restored_failed_snapshot.summary,
                                      0,
                                      0,
                                      1,
                                      0,
                                      "restored summary after failure");
    require_summary_runtime_health(restored_failed_snapshot.summary,
                                   restored_failed_snapshot.governance.runtime_health.failed_bindings,
                                   restored_failed_snapshot.governance.runtime_health.bindings_needing_recovery,
                                   restored_failed_snapshot.governance.runtime_health.total_recovery_count,
                                   restored_failed_snapshot.governance.runtime_health.status.ok(),
                                   "restored summary after failure");
    require(lifecycle.session_fact(fact_prefix + ".failed_background_tasks") == "1",
            "restore fact prefix failed_background_tasks mismatch after failure");
    require(lifecycle.session_fact(fact_prefix + ".cancelled_background_tasks") == "0",
            "restore fact prefix cancelled_background_tasks should remain zero after failure");
    require(lifecycle.session_fact(fact_prefix + ".has_blockers") == "true",
            "restore fact prefix has_blockers should become true after failure");
    require(lifecycle.session_fact("animation.document.failed_background_tasks").empty(),
            "restored failure should not drift sync to animation.document failed facts");
    require(lifecycle.session_fact("animation.document.cancelled_background_tasks").empty(),
            "restored failure should not drift sync to animation.document cancelled facts");
    const auto restored_failed_entry = lifecycle.workspace_entry(entry.binding_key);
    require(restored_failed_entry.has_value(),
            "restored workspace entry should remain present after failure");
    require(restored_failed_entry->modified,
            "restored workspace entry should become modified after failure");
    require(require_json_i64(restored_failed_entry->metadata_json,
                             "failed_background_tasks",
                             "restored workspace metadata failed_background_tasks after failure") == 1,
            "restored workspace metadata failed_background_tasks mismatch after failure");
    require(require_json_i64(restored_failed_entry->metadata_json,
                             "cancelled_background_tasks",
                             "restored workspace metadata cancelled_background_tasks after failure") == 0,
            "restored workspace metadata cancelled_background_tasks should remain zero after failure");
    require(require_json_i64(restored_failed_entry->metadata_json,
                             "lifecycle_bound_objects",
                             "restored workspace metadata lifecycle_bound_objects after failure") ==
                static_cast<i64>(restored_failed_snapshot.governance.lifecycle_bound_objects),
            "restored workspace metadata lifecycle_bound_objects mismatch after failure");
    require_latest_background_task_facts(lifecycle,
                                         fact_prefix,
                                         *failed_task,
                                         1,
                                         "restored failed background task facts after failure");
    require_background_task_json_fact(lifecycle,
                                      fact_prefix,
                                      {failed_task},
                                      "restored failed background task json fact after failure");
    require_latest_background_task_metadata(restored_failed_entry->metadata_json,
                                            *failed_task,
                                            1,
                                            "restored failed workspace metadata after failure");

    BatchRequest cancelled_batch_request;
    cancelled_batch_request.label = "restore.cancelled.batch";
    cancelled_batch_request.include_all_if_empty = false;
    cancelled_batch_request.targets = {
        expr::ParameterAddress{
            restored.document->document_id(),
            "style",
            "missing",
        },
    };
    const StableId cancelled_task_id = restored.document->enqueue_batch("restore-cancelled-batch",
                                                                        cancelled_batch_request);
    auto cancelled_token = std::make_shared<CancelToken>();
    cancelled_token->cancel_with_reason("restore runtime sync cancel before execution");
    const auto cancelled_status = restored.document->process_next_batch(nullptr, cancelled_token);
    require(cancelled_status.error().code() == StatusCode::Cancelled,
            "restored cancelled batch should report cancelled status");
    const auto* cancelled_task = restored.document->background_queue().find_task(cancelled_task_id);
    require(cancelled_task != nullptr, "restored cancelled background task missing from document");
    require(cancelled_task->state == BackgroundTaskState::Cancelled,
            "restored cancelled background task should enter cancelled state");
    require(!cancelled_task->report.has_value(),
            "restored cancelled-before-execution task should not have a report");

    const auto restored_cancelled_view = restored.session->describe_workspace_entry();
    require(restored_cancelled_view.completed_background_tasks == 0,
            "restored workspace view completed_background_tasks should remain zero after cancellation");
    require(restored_cancelled_view.failed_background_tasks == 1,
            "restored workspace view failed_background_tasks mismatch after cancellation");
    require(restored_cancelled_view.cancelled_background_tasks == 1,
            "restored workspace view cancelled_background_tasks mismatch after cancellation");
    require(restored_cancelled_view.background_tasks.size() == 2,
            "restored workspace view should expose failed and cancelled task summaries after cancellation");
    require_background_task_order(restored_cancelled_view.background_tasks,
                                  {cancelled_task->task_id, failed_task->task_id},
                                  "restored workspace view background task order after cancellation");
    require_background_task_summary_matches(
        require_background_task_summary(
            restored_cancelled_view.background_tasks,
            cancelled_task->task_id,
            "restored workspace view cancelled task summary after cancellation"),
        *cancelled_task,
        "restored workspace view cancelled task summary after cancellation");
    require_governance_background_counts(restored.document->governance_report(),
                                         0,
                                         0,
                                         1,
                                         1,
                                         "restored document governance after cancellation");
    const auto restored_cancelled_snapshot = restored.session->snapshot();
    require_governance_background_counts(restored_cancelled_snapshot.governance,
                                         0,
                                         0,
                                         1,
                                         1,
                                         "restored snapshot governance after cancellation");
    require(restored_cancelled_snapshot.background_tasks.size() == 2,
            "restored snapshot should expose failed and cancelled task summaries after cancellation");
    require_background_task_order(restored_cancelled_snapshot.background_tasks,
                                  {cancelled_task->task_id, failed_task->task_id},
                                  "restored snapshot background task order after cancellation");
    require_background_task_summary_matches(
        require_background_task_summary(
            restored_cancelled_snapshot.background_tasks,
            cancelled_task->task_id,
            "restored snapshot cancelled task summary after cancellation"),
        *cancelled_task,
        "restored snapshot cancelled task summary after cancellation");
    require_workspace_view_governance_parity(restored_cancelled_view,
                                             restored_cancelled_snapshot,
                                             "restored workspace view governance parity after cancellation");
    require_summary_background_counts(restored_cancelled_snapshot.summary,
                                      0,
                                      0,
                                      1,
                                      1,
                                      "restored summary after cancellation");
    require_summary_runtime_health(restored_cancelled_snapshot.summary,
                                   restored_cancelled_snapshot.governance.runtime_health.failed_bindings,
                                   restored_cancelled_snapshot.governance.runtime_health.bindings_needing_recovery,
                                   restored_cancelled_snapshot.governance.runtime_health.total_recovery_count,
                                   restored_cancelled_snapshot.governance.runtime_health.status.ok(),
                                   "restored summary after cancellation");
    require(lifecycle.session_fact(fact_prefix + ".failed_background_tasks") == "1",
            "restore fact prefix failed_background_tasks mismatch after cancellation");
    require(lifecycle.session_fact(fact_prefix + ".cancelled_background_tasks") == "1",
            "restore fact prefix cancelled_background_tasks mismatch after cancellation");
    require(lifecycle.session_fact(fact_prefix + ".has_blockers") == "true",
            "restore fact prefix has_blockers should remain true after cancellation");
    require(lifecycle.session_fact("animation.document.failed_background_tasks").empty(),
            "restored cancellation should not drift sync to animation.document failed facts");
    require(lifecycle.session_fact("animation.document.cancelled_background_tasks").empty(),
            "restored cancellation should not drift sync to animation.document cancelled facts");
    const auto restored_cancelled_entry = lifecycle.workspace_entry(entry.binding_key);
    require(restored_cancelled_entry.has_value(),
            "restored workspace entry should remain present after cancellation");
    require(restored_cancelled_entry->modified,
            "restored workspace entry should remain modified after failed+cancelled tasks");
    require(require_json_i64(restored_cancelled_entry->metadata_json,
                             "failed_background_tasks",
                             "restored workspace metadata failed_background_tasks after cancellation") == 1,
            "restored workspace metadata failed_background_tasks mismatch after cancellation");
    require(require_json_i64(restored_cancelled_entry->metadata_json,
                             "cancelled_background_tasks",
                             "restored workspace metadata cancelled_background_tasks after cancellation") == 1,
            "restored workspace metadata cancelled_background_tasks mismatch after cancellation");
    require(require_json_i64(restored_cancelled_entry->metadata_json,
                             "lifecycle_bound_objects",
                             "restored workspace metadata lifecycle_bound_objects after cancellation") ==
                static_cast<i64>(restored_cancelled_snapshot.governance.lifecycle_bound_objects),
            "restored workspace metadata lifecycle_bound_objects mismatch after cancellation");
    require_latest_background_task_facts(lifecycle,
                                         fact_prefix,
                                         *cancelled_task,
                                         2,
                                         "restored cancelled background task facts after cancellation");
    require_background_task_json_fact(lifecycle,
                                      fact_prefix,
                                      {cancelled_task, failed_task},
                                      "restored cancelled background task json fact after cancellation");
    require_latest_background_task_metadata(restored_cancelled_entry->metadata_json,
                                            *cancelled_task,
                                            2,
                                            "restored cancelled workspace metadata after cancellation");
    require_background_task_metadata_order(restored_cancelled_entry->metadata_json,
                                           {cancelled_task->task_id, failed_task->task_id},
                                           "restored cancelled workspace metadata order after cancellation");

    require_ok(
        restored.session->remove_workspace_entry(),
        "remove restored animation workspace entry");
    require(!lifecycle.workspace_entry(entry.binding_key).has_value(),
            "restored animation workspace entry should be removed");
    require(lifecycle.session_fact(fact_prefix + ".recovery_point_count").empty(),
            "workspace restore facts should clear when restored entry is removed");
    require(lifecycle.session_fact(fact_prefix + ".background_tasks_json").empty(),
            "workspace restore background_tasks_json fact should clear when restored entry is removed");
    require(lifecycle.session_fact(fact_prefix + ".time_properties_json").empty(),
            "workspace restore time_properties_json fact should clear when restored entry is removed");
    require(lifecycle.session_fact(fact_prefix + ".runtime_bindings_json").empty(),
            "workspace restore runtime_bindings_json fact should clear when restored entry is removed");
    require(lifecycle.session_fact(fact_prefix + ".runtime_last_summary_json").empty(),
            "workspace restore runtime_last_summary_json fact should clear when restored entry is removed");
    require(lifecycle.session_fact(fact_prefix + ".runtime_status_ok").empty(),
            "workspace restore runtime_status_ok fact should clear when restored entry is removed");
    require(lifecycle.session_fact(fact_prefix + ".runtime_status").empty(),
            "workspace restore runtime_status fact should clear when restored entry is removed");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean, "animation_restore_runtime_sync_smoke.shutdown"),
        "begin lifecycle shutdown for restore runtime sync");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown for restore runtime sync");

    std::filesystem::remove_all(runtime_root);
}

void assert_animation_restore_clean_runtime_modified_sync_smoke() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AnimationRestoreCleanRuntimeModifiedSyncSmoke";
    require_ok(lifecycle.begin_launch(request),
               "begin lifecycle launch for restore clean runtime modified sync");
    require_ok(lifecycle.finish_launch(),
               "finish lifecycle launch for restore clean runtime modified sync");

    const auto workspace_root = runtime_root / "workspace";
    std::filesystem::create_directories(workspace_root / "autosave");
    const auto primary_path = workspace_root / "animation_primary.anim.json";
    const auto recovery_path = workspace_root / "autosave" / "animation_recovery.anim.json";

    AnimationDocument primary_document("Animation Restore Clean Primary");
    seed_restore_primary_document(primary_document);
    require_ok(primary_document.save_to_json(primary_path.string()),
               "save primary animation restore clean document");

    AnimationDocument recovery_document("Animation Restore Clean Recovery");
    seed_restore_recovery_document(recovery_document);
    require_ok(recovery_document.save_to_json(recovery_path.string()),
               "save recovery animation restore clean document");

    SessionWorkspaceEntry entry;
    entry.binding_key = "animation.document.restore_clean_runtime_sync";
    entry.module = "animation";
    entry.surface = "hola.animation";
    entry.kind = "animation_document";
    entry.display_name = "Animation Restore Clean Runtime Sync";
    entry.primary_path = primary_path.string();
    entry.recovery_path = recovery_path.string();
    entry.modified = false;
    entry.restore_on_launch = true;

    SessionRestorePlan plan;
    plan.surface = "hola.app";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore animation workspace for clean runtime modified sync smoke");
    require(summary.restored_animation_count == 1,
            "restore clean runtime modified sync smoke should restore one animation workspace");
    require(catalog.animations().size() == 1,
            "restore clean runtime modified sync smoke should retain one restored animation workspace");

    const auto& restored = catalog.animations().front();
    require(restored.document != nullptr,
            "restore clean runtime modified sync smoke should populate restored document");
    require(restored.session != nullptr,
            "restore clean runtime modified sync smoke should populate restored session");

    const std::string fact_prefix =
        animation_workspace_restore_fact_prefix(entry.binding_key, restored.document->document_id());
    const auto initial_view = restored.session->describe_workspace_entry();
    require(!initial_view.modified,
            "restored clean workspace view should start clean");
    require(initial_view.background_tasks.empty(),
            "restored clean workspace view should start with no background task summaries");
    require(lifecycle.session_fact(fact_prefix + ".modified") == "false",
            "restored clean modified fact should start false");
    require_background_task_json_fact(lifecycle,
                                      fact_prefix,
                                      {},
                                      "restored clean background_tasks_json fact should start empty");

    const auto initial_entry = lifecycle.workspace_entry(entry.binding_key);
    require(initial_entry.has_value(),
            "restored clean workspace entry should be present after restore");
    require(!initial_entry->modified,
            "restored clean workspace entry should start clean");
    require(!require_json_bool(initial_entry->metadata_json,
                               "modified",
                               "restored clean workspace metadata modified before enqueue"),
            "restored clean workspace metadata modified should start false");
    require_workspace_contract_metadata(initial_entry->metadata_json,
                                        initial_view,
                                        lifecycle,
                                        fact_prefix,
                                        "restored clean workspace metadata contract before enqueue");

    BatchRequest failed_batch_request;
    failed_batch_request.label = "restore.clean.failed.batch";
    failed_batch_request.include_all_if_empty = false;
    failed_batch_request.targets = {
        expr::ParameterAddress{
            restored.document->document_id(),
            "style",
            "missing",
        },
    };

    const StableId failed_task_id = restored.document->enqueue_batch("restore-clean-failed-batch",
                                                                     failed_batch_request);
    const auto* pending_task = restored.document->background_queue().find_task(failed_task_id);
    require(pending_task != nullptr,
            "restored clean pending background task should exist after enqueue");
    require(pending_task->state == BackgroundTaskState::Pending,
            "restored clean pending background task should start pending");

    const auto pending_view = restored.session->describe_workspace_entry();
    require(pending_view.modified,
            "restored clean workspace view should become modified after enqueue");
    require(pending_view.pending_background_tasks == 1,
            "restored clean workspace view pending count mismatch after enqueue");
    require(pending_view.background_tasks.size() == 1,
            "restored clean workspace view should expose one pending task summary after enqueue");
    require_background_task_summary_matches(
        require_background_task_summary(
            pending_view.background_tasks,
            pending_task->task_id,
            "restored clean workspace view pending task summary after enqueue"),
        *pending_task,
        "restored clean workspace view pending task summary after enqueue");
    require(lifecycle.session_fact(fact_prefix + ".modified") == "true",
            "restored clean modified fact should become true after enqueue");
    require(lifecycle.session_fact(fact_prefix + ".pending_background_tasks") == "1",
            "restored clean pending_background_tasks fact mismatch after enqueue");

    const auto pending_entry = lifecycle.workspace_entry(entry.binding_key);
    require(pending_entry.has_value(),
            "restored clean workspace entry should remain present after enqueue");
    require(pending_entry->modified,
            "restored clean workspace entry should become modified after enqueue");
    require(require_json_bool(pending_entry->metadata_json,
                              "modified",
                              "restored clean workspace metadata modified after enqueue"),
            "restored clean workspace metadata modified should become true after enqueue");
    require_latest_background_task_facts(lifecycle,
                                         fact_prefix,
                                         *pending_task,
                                         1,
                                         "restored clean pending background task facts after enqueue");
    require_background_task_json_fact(lifecycle,
                                      fact_prefix,
                                      {pending_task},
                                      "restored clean pending background task json fact after enqueue");
    require_latest_background_task_metadata(pending_entry->metadata_json,
                                            *pending_task,
                                            1,
                                            "restored clean workspace metadata after enqueue");
    require_workspace_contract_metadata(pending_entry->metadata_json,
                                        pending_view,
                                        lifecycle,
                                        fact_prefix,
                                        "restored clean workspace metadata contract after enqueue");

    const auto failed_status = restored.document->process_next_batch();
    require(!failed_status.ok(),
            "restored clean failed background batch should surface a non-ok status");
    const auto* failed_task = restored.document->background_queue().find_task(failed_task_id);
    require(failed_task != nullptr,
            "restored clean failed background task should remain available after failure");
    require(failed_task->state == BackgroundTaskState::Failed,
            "restored clean failed background task should enter failed state");
    require(failed_task->report.has_value(),
            "restored clean failed background task should keep a report after failure");
    require(!failed_task->report->status.ok(),
            "restored clean failed background task report should be non-ok");

    const auto failed_view = restored.session->describe_workspace_entry();
    require(failed_view.modified,
            "restored clean workspace view should remain modified after failure");
    require(failed_view.pending_background_tasks == 0,
            "restored clean workspace view pending count mismatch after failure");
    require(failed_view.failed_background_tasks == 1,
            "restored clean workspace view failed count mismatch after failure");
    require(failed_view.background_tasks.size() == 1,
            "restored clean workspace view should expose one failed task summary after failure");
    require_background_task_summary_matches(
        require_background_task_summary(
            failed_view.background_tasks,
            failed_task->task_id,
            "restored clean workspace view failed task summary after failure"),
        *failed_task,
        "restored clean workspace view failed task summary after failure");
    require(lifecycle.session_fact(fact_prefix + ".modified") == "true",
            "restored clean modified fact should remain true after failure");
    require(lifecycle.session_fact(fact_prefix + ".failed_background_tasks") == "1",
            "restored clean failed_background_tasks fact mismatch after failure");

    const auto failed_entry = lifecycle.workspace_entry(entry.binding_key);
    require(failed_entry.has_value(),
            "restored clean workspace entry should remain present after failure");
    require(failed_entry->modified,
            "restored clean workspace entry should remain modified after failure");
    require(require_json_bool(failed_entry->metadata_json,
                              "modified",
                              "restored clean workspace metadata modified after failure"),
            "restored clean workspace metadata modified should remain true after failure");
    require_latest_background_task_facts(lifecycle,
                                         fact_prefix,
                                         *failed_task,
                                         1,
                                         "restored clean failed background task facts after failure");
    require_background_task_json_fact(lifecycle,
                                      fact_prefix,
                                      {failed_task},
                                      "restored clean failed background task json fact after failure");
    require_latest_background_task_metadata(failed_entry->metadata_json,
                                            *failed_task,
                                            1,
                                            "restored clean workspace metadata after failure");
    require_workspace_contract_metadata(failed_entry->metadata_json,
                                        failed_view,
                                        lifecycle,
                                        fact_prefix,
                                        "restored clean workspace metadata contract after failure");

    require_ok(
        restored.session->remove_workspace_entry(),
        "remove restored clean animation workspace entry");
    require(!lifecycle.workspace_entry(entry.binding_key).has_value(),
            "restored clean animation workspace entry should be removed");

    require_ok(
        lifecycle.begin_shutdown(
            ExitKind::Clean,
            "animation_restore_clean_runtime_modified_sync_smoke.shutdown"),
        "begin lifecycle shutdown for restore clean runtime modified sync");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for restore clean runtime modified sync");

    std::filesystem::remove_all(runtime_root);
}

void assert_animation_diagnostics_recovery_workflow_smoke() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AnimationDiagnosticsRecoveryWorkflowSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for diagnostics recovery");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for diagnostics recovery");

    AnimationDocument document("Animation Diagnostics Recovery");
    AnimationObject* object = require_ok(
        document.create_object("RecoveryWorkflowObject", "animation.recovery.workflow"),
        "create diagnostics recovery object");

    const expr::ParameterAddress driver{object->object_id, "style", "driver"};
    const expr::ParameterAddress broken{object->object_id, "style", "broken"};
    require_ok(document.object_model().ensure_channel(driver,
                                                      f64(0.5),
                                                      expr::ParamType::Double,
                                                      "driver"),
               "ensure diagnostics recovery driver channel");
    require_ok(document.object_model().ensure_channel(broken,
                                                      f64(1.0),
                                                      expr::ParamType::Double,
                                                      "broken"),
               "ensure diagnostics recovery broken channel");
    require(!document.object_model().set_expression(broken, "driver +").ok(),
            "invalid diagnostics recovery expression should fail compilation");

    AnimationProductionSession session(&document, &lifecycle);
    AnimationRecoveryWorkflowRequest recovery_request;
    recovery_request.workflow_key = "direction09.diagnostics_recovery";
    recovery_request.actor = "codex";
    recovery_request.summary = "recover invalid expression binding";
    recovery_request.fact_prefix = "animation.document.recovery.channel";
    recovery_request.workspace.binding_key = "animation.document.recovery";
    recovery_request.workspace.display_name = "Direction09 Diagnostics Recovery";

    const auto report = session.recover_channel(broken, recovery_request);
    require(report.kind == AnimationWorkflowKind::DiagnosticsRecovery,
            "diagnostics recovery workflow kind mismatch");
    require(report.workflow_key == recovery_request.workflow_key,
            "diagnostics recovery workflow key mismatch");
    require(report.actor == recovery_request.actor,
            "diagnostics recovery actor mismatch");
    require(!report.workflow_id.is_nil(),
            "diagnostics recovery workflow id should not be nil");
    require(!report.version_id.is_nil(),
            "diagnostics recovery workflow should create a version snapshot");
    require(!report.status.ok(),
            "diagnostics recovery workflow should preserve degraded runtime status");
    require(report.synced_workspace_entry,
            "diagnostics recovery workflow should sync workspace entry");
    require(report.synced_session_facts,
            "diagnostics recovery workflow should sync session facts");
    require(report.published_component_state,
            "diagnostics recovery workflow should publish component state");
    require_workflow_subject_scope_matches(
        report,
        {object->object_id},
        {broken},
        "diagnostics recovery channel workflow scope");
    require(report.snapshot.last_recovered == 1,
            "diagnostics recovery snapshot last_recovered mismatch");
    require(report.snapshot.governance.runtime_health.total_recovery_count == 1,
            "diagnostics recovery total_recovery_count mismatch");
    require(!report.snapshot.governance.runtime_health.recovery_required,
            "diagnostics recovery should clear pending runtime recovery");
    require(report.snapshot.governance.runtime_health.failed_bindings == 1,
            "diagnostics recovery should keep one failed binding visible");
    require(report.snapshot.module_state == ModuleAssemblyState::Failed,
            "diagnostics recovery snapshot should publish failed module state");
    require(report.snapshot.governance.has_blockers,
            "diagnostics recovery snapshot should keep governance blockers");
    require(report.snapshot.summary.find("last_recovered=1") != std::string::npos,
            "diagnostics recovery summary missing last_recovered");
    require_summary_runtime_health(report.snapshot.summary,
                                   report.snapshot.governance.runtime_health.failed_bindings,
                                   report.snapshot.governance.runtime_health.bindings_needing_recovery,
                                   report.snapshot.governance.runtime_health.total_recovery_count,
                                   report.snapshot.governance.runtime_health.status.ok(),
                                   "diagnostics recovery summary");

    const auto synced_view = session.describe_workspace_entry(recovery_request.workspace);
    require(synced_view.last_recovered == report.snapshot.last_recovered,
            "diagnostics recovery workspace last_recovered mismatch");
    require_workflow_subject_scope_matches(
        synced_view,
        {object->object_id},
        {broken},
        "diagnostics recovery channel workspace scope");
    require_workspace_view_governance_parity(synced_view,
                                             report.snapshot,
                                             "diagnostics recovery workspace parity");

    const auto workspace_entry = lifecycle.workspace_entry(recovery_request.workspace.binding_key);
    require(workspace_entry.has_value(),
            "diagnostics recovery workspace entry should exist");
    require(workspace_entry->last_recovered == report.snapshot.last_recovered,
            "diagnostics recovery lifecycle workspace last_recovered mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "last_recovered",
                             "diagnostics recovery workspace metadata last_recovered") == 1,
            "diagnostics recovery workspace metadata last_recovered mismatch");
    require(require_json_i64(workspace_entry->metadata_json,
                             "runtime_failed_bindings",
                             "diagnostics recovery workspace metadata runtime_failed_bindings") == 1,
            "diagnostics recovery workspace metadata runtime_failed_bindings mismatch");
    require(!require_json_bool(workspace_entry->metadata_json,
                               "runtime_recovery_required",
                               "diagnostics recovery workspace metadata runtime_recovery_required"),
            "diagnostics recovery workspace metadata runtime_recovery_required mismatch");
    require_workspace_contract_metadata(workspace_entry->metadata_json,
                                        synced_view,
                                        lifecycle,
                                        recovery_request.fact_prefix,
                                        "diagnostics recovery channel workspace contract");

    require(lifecycle.session_fact(recovery_request.fact_prefix + ".last_recovered") == "1",
            "diagnostics recovery last_recovered fact mismatch");
    require(lifecycle.session_fact(recovery_request.fact_prefix + ".runtime_total_recovery_count") ==
                "1",
            "diagnostics recovery runtime_total_recovery_count fact mismatch");
    require(lifecycle.session_fact(recovery_request.fact_prefix + ".runtime_failed_bindings") == "1",
            "diagnostics recovery runtime_failed_bindings fact mismatch");
    require(lifecycle.session_fact(recovery_request.fact_prefix + ".runtime_recovery_required") ==
                "false",
            "diagnostics recovery runtime_recovery_required fact mismatch");
    require(lifecycle.session_fact(recovery_request.fact_prefix + ".module_state") == "failed",
            "diagnostics recovery module_state fact mismatch");

    AnimationObject* object_recovery_object = require_ok(
        document.create_object("RecoveryWorkflowObjectGroup", "animation.recovery.workflow.object"),
        "create diagnostics recovery object workflow object");
    const expr::ParameterAddress object_driver{
        object_recovery_object->object_id,
        "style",
        "driver",
    };
    const expr::ParameterAddress object_broken_a{
        object_recovery_object->object_id,
        "style",
        "broken_a",
    };
    const expr::ParameterAddress object_broken_b{
        object_recovery_object->object_id,
        "style",
        "broken_b",
    };
    require_ok(document.object_model().ensure_channel(object_driver,
                                                      f64(0.75),
                                                      expr::ParamType::Double,
                                                      "driver"),
               "ensure object recovery driver channel");
    require_ok(document.object_model().ensure_channel(object_broken_a,
                                                      f64(1.0),
                                                      expr::ParamType::Double,
                                                      "broken_a"),
               "ensure object recovery broken_a channel");
    require_ok(document.object_model().ensure_channel(object_broken_b,
                                                      f64(1.0),
                                                      expr::ParamType::Double,
                                                      "broken_b"),
               "ensure object recovery broken_b channel");
    require(!document.object_model().set_expression(object_broken_a, "driver +").ok(),
            "invalid object recovery broken_a expression should fail compilation");
    require(!document.object_model().set_expression(object_broken_b, "driver *").ok(),
            "invalid object recovery broken_b expression should fail compilation");

    auto object_recovery_request = recovery_request;
    object_recovery_request.workflow_key = "direction09.diagnostics_recovery.object";
    object_recovery_request.summary = "recover invalid object expression bindings";
    object_recovery_request.fact_prefix = "animation.document.recovery.object";

    const auto object_report =
        session.recover_object(object_recovery_object->object_id, object_recovery_request);
    require(object_report.kind == AnimationWorkflowKind::DiagnosticsRecovery,
            "diagnostics object recovery workflow kind mismatch");
    require(object_report.workflow_key == object_recovery_request.workflow_key,
            "diagnostics object recovery workflow key mismatch");
    require(object_report.snapshot.last_recovered == 2,
            "diagnostics object recovery snapshot last_recovered mismatch");
    require_workflow_subject_scope_matches(
        object_report,
        {object_recovery_object->object_id},
        {},
        "diagnostics object recovery workflow scope");

    const auto object_synced_view = session.describe_workspace_entry(object_recovery_request.workspace);
    require(object_synced_view.last_recovered == object_report.snapshot.last_recovered,
            "diagnostics object recovery workspace last_recovered mismatch");
    require_workflow_subject_scope_matches(
        object_synced_view,
        {object_recovery_object->object_id},
        {},
        "diagnostics object recovery workspace scope");
    require_workspace_view_governance_parity(object_synced_view,
                                             object_report.snapshot,
                                             "diagnostics object recovery workspace parity");

    const auto object_workspace_entry =
        lifecycle.workspace_entry(object_recovery_request.workspace.binding_key);
    require(object_workspace_entry.has_value(),
            "diagnostics object recovery workspace entry should exist");
    require_workspace_contract_metadata(object_workspace_entry->metadata_json,
                                        object_synced_view,
                                        lifecycle,
                                        object_recovery_request.fact_prefix,
                                        "diagnostics object recovery workspace contract");

    AnimationObject* all_recovery_object = require_ok(
        document.create_object("RecoveryWorkflowObjectAll", "animation.recovery.workflow.all"),
        "create diagnostics recover_all object");
    const expr::ParameterAddress all_driver{
        all_recovery_object->object_id,
        "style",
        "driver",
    };
    const expr::ParameterAddress all_broken{
        all_recovery_object->object_id,
        "style",
        "broken",
    };
    require_ok(document.object_model().ensure_channel(all_driver,
                                                      f64(0.25),
                                                      expr::ParamType::Double,
                                                      "driver"),
               "ensure recover_all driver channel");
    require_ok(document.object_model().ensure_channel(all_broken,
                                                      f64(1.0),
                                                      expr::ParamType::Double,
                                                      "broken"),
               "ensure recover_all broken channel");
    require(!document.object_model().set_expression(all_broken, "driver +").ok(),
            "invalid recover_all expression should fail compilation");

    AnimationRecoveryWorkflowRequest all_recovery_request;
    all_recovery_request.workflow_key = "direction09.diagnostics_recovery.all";
    all_recovery_request.actor = recovery_request.actor;
    all_recovery_request.summary = "recover all invalid expression bindings";
    all_recovery_request.fact_prefix = "animation.document.recovery.all";
    all_recovery_request.workspace = recovery_request.workspace;

    const std::vector<StableId> expected_all_subject_ids = {
        object->object_id,
        object_recovery_object->object_id,
        all_recovery_object->object_id,
    };
    const std::vector<expr::ParameterAddress> expected_all_subject_addresses = {
        driver,
        broken,
        object_driver,
        object_broken_a,
        object_broken_b,
        all_driver,
        all_broken,
    };

    const auto all_report = session.recover_all(all_recovery_request);
    require(all_report.kind == AnimationWorkflowKind::DiagnosticsRecovery,
            "diagnostics recover_all workflow kind mismatch");
    require(all_report.workflow_key == all_recovery_request.workflow_key,
            "diagnostics recover_all workflow key mismatch");
    require(all_report.snapshot.last_recovered == 1,
            "diagnostics recover_all snapshot last_recovered mismatch");
    require_workflow_subject_scope_matches(all_report,
                                           expected_all_subject_ids,
                                           expected_all_subject_addresses,
                                           "diagnostics recover_all workflow scope");

    const auto all_synced_view = session.describe_workspace_entry(all_recovery_request.workspace);
    require(all_synced_view.last_recovered == all_report.snapshot.last_recovered,
            "diagnostics recover_all workspace last_recovered mismatch");
    require_workflow_subject_scope_matches(all_synced_view,
                                           expected_all_subject_ids,
                                           expected_all_subject_addresses,
                                           "diagnostics recover_all workspace scope");
    require_workspace_view_governance_parity(all_synced_view,
                                             all_report.snapshot,
                                             "diagnostics recover_all workspace parity");

    const auto all_workspace_entry =
        lifecycle.workspace_entry(all_recovery_request.workspace.binding_key);
    require(all_workspace_entry.has_value(),
            "diagnostics recover_all workspace entry should exist");
    require_workspace_contract_metadata(all_workspace_entry->metadata_json,
                                        all_synced_view,
                                        lifecycle,
                                        all_recovery_request.fact_prefix,
                                        "diagnostics recover_all workspace contract");

    require_ok(
        lifecycle.begin_shutdown(
            ExitKind::Clean,
            "animation_diagnostics_recovery_workflow_smoke.shutdown"),
        "begin lifecycle shutdown for diagnostics recovery");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for diagnostics recovery");

    std::filesystem::remove_all(runtime_root);
}

void assert_animation_object_contract_workflow_smoke() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AnimationObjectContractWorkflowSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for object contract");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for object contract");

    AnimationDocument document("Animation Object Contract");
    LifecycleRoute default_route;
    default_route.project = node::make_internal_anchor(node::ObjectKind::Project,
                                                       StableId::generate(),
                                                       "hola.core.project");
    document.set_default_lifecycle_route(default_route);

    const StableId object_id = StableId::generate();
    const expr::ParameterAddress opacity{object_id, "style", "opacity"};
    require_ok(document.object_model().ensure_channel(opacity,
                                                      f64(0.8),
                                                      expr::ParamType::Double,
                                                      "opacity"),
               "ensure placeholder-backed opacity channel");
    require(document.validate().has_errors(),
            "placeholder-backed object should block validation before contract upsert");

    AnimationProductionSession session(&document, &lifecycle);

    AnimationObjectContract contract;
    contract.object_id = object_id;
    contract.name = "Formalized Workflow Object";
    contract.type_id = "animation.workflow.object";
    LifecycleRoute explicit_route;
    explicit_route.history = node::make_internal_anchor(node::ObjectKind::HistoryRecord,
                                                        StableId::generate(),
                                                        "hola.core.history");
    contract.lifecycle = explicit_route;
    contract.metadata = std::unordered_map<std::string, std::string>{
        {"owner", "direction09"},
        {"role", "hero"},
    };

    AnimationWorkflowRequest workflow_request;
    workflow_request.workflow_key = "direction09.object_contract";
    workflow_request.actor = "codex";
    workflow_request.summary = "formalize placeholder object through production workflow";
    workflow_request.fact_prefix = "animation.document.object_contract";
    workflow_request.workspace.binding_key = "animation.document.object_contract";
    workflow_request.workspace.display_name = "Direction09 Object Contract";
    workflow_request.workspace.primary_path = "C:\\shots\\seq03\\anim\\object_contract.anim.json";
    workflow_request.workspace.recovery_path =
        "C:\\shots\\seq03\\anim\\object_contract.autosave.json";

    const auto report = session.upsert_object_contract(contract, workflow_request);
    require(report.kind == AnimationWorkflowKind::ObjectMutation,
            "object contract workflow kind mismatch");
    require(report.status.ok(),
            "commit object contract workflow: " + report.status.to_string());
    require(report.synced_workspace_entry,
            "object contract workflow should sync workspace entry");
    require(report.synced_session_facts,
            "object contract workflow should sync session facts");
    require(report.published_component_state,
            "object contract workflow should publish component state");
    require(!report.version_id.is_nil(),
            "object contract workflow should create a version snapshot");
    require(report.snapshot.module_state == ModuleAssemblyState::Ready,
            "object contract snapshot should reach ready state");
    require(!report.snapshot.governance.has_blockers,
            "object contract snapshot should clear governance blockers");
    require(!report.snapshot.governance.validation.has_errors(),
            "object contract snapshot should validate after formalization");
    require(report.snapshot.governance.object_count == 1,
            "object contract snapshot object_count mismatch");
    require(report.snapshot.governance.channel_count == 1,
            "object contract snapshot channel_count mismatch");
    require_workflow_subject_scope_matches(report,
                                           {object_id},
                                           {},
                                           "object contract workflow scope");

    const AnimationObject* object = document.object_model().find_object(object_id);
    require(object != nullptr, "formalized object should remain addressable");
    require(object->name == contract.name,
            "formalized object should adopt contract name");
    require(object->type_id == contract.type_id,
            "formalized object should adopt contract type");
    require(object->channels.size() == 1,
            "formalized object should preserve placeholder-backed channels");
    require(object->lifecycle.has_project_binding(),
            "formalized object should inherit project binding from document defaults");
    require(object->lifecycle.has_history_binding(),
            "formalized object should preserve explicit history binding");
    require(object->metadata == *contract.metadata,
            "formalized object should persist contract metadata");
    require(has_audit_event(document.audit_log(),
                            "formalize",
                            "formalized placeholder animation object"),
            "formalize audit entry missing after object contract workflow");
    require(has_audit_event(document.audit_log(),
                            "replace",
                            "updated animation object metadata"),
            "metadata audit entry missing after object contract workflow");

    const auto synced_view = session.describe_workspace_entry(workflow_request.workspace);
    require_workflow_subject_scope_matches(synced_view,
                                           {object_id},
                                           {},
                                           "object contract workspace scope");
    require_workspace_view_governance_parity(synced_view,
                                             report.snapshot,
                                             "object contract workspace parity");

    const auto workspace_entry = lifecycle.workspace_entry(workflow_request.workspace.binding_key);
    require(workspace_entry.has_value(),
            "object contract workspace entry should exist");
    require_workspace_contract_metadata(workspace_entry->metadata_json,
                                        synced_view,
                                        lifecycle,
                                        workflow_request.fact_prefix,
                                        "object contract workspace contract");
    require(lifecycle.session_fact(workflow_request.fact_prefix + ".module_state") == "ready",
            "object contract module_state fact mismatch");
    require(lifecycle.session_fact(workflow_request.fact_prefix + ".object_count") == "1",
            "object contract object_count fact mismatch");

    require_ok(
        lifecycle.begin_shutdown(
            ExitKind::Clean,
            "animation_object_contract_workflow_smoke.shutdown"),
        "begin lifecycle shutdown for object contract");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for object contract");

    std::filesystem::remove_all(runtime_root);
}

void assert_animation_time_property_blocker_smoke() {
    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AnimationTimePropertyBlockerSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for time blocker smoke");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for time blocker smoke");

    AnimationDocument document("Direction09 Time Blocker");
    AnimationObject* object = require_ok(
        document.create_object("BlockedTimeObject", "animation.time_blocker"),
        "create blocked time object");

    const expr::ParameterAddress opacity{
        object->object_id,
        "style",
        "opacity",
    };
    require_ok(
        document.object_model().ensure_channel(
            opacity,
            f64(1.0),
            expr::ParamType::Double,
            "opacity"),
        "ensure blocked opacity channel");

    ChannelTimeModel blocked_time_model;
    blocked_time_model.enabled = true;
    blocked_time_model.offset = 2.0;
    blocked_time_model.range_start = 0.0;
    blocked_time_model.range_end = 1.0;
    blocked_time_model.wrap = TimeWrapMode::Clamp;
    require_ok(
        document.object_model().set_time_model(opacity, blocked_time_model),
        "set blocked time model");

    AnimationProductionSession session(&document, &lifecycle);
    AnimationWorkspaceBindingContext workspace;
    workspace.binding_key = "animation.document.time_blocker";
    workspace.primary_path = "C:\\shots\\seq02\\anim\\blocked.anim.json";
    workspace.recovery_path = "C:\\shots\\seq02\\anim\\blocked.autosave.json";
    workspace.display_name = "Direction09 Time Blocker";

    const auto initial_snapshot = session.snapshot();
    require(initial_snapshot.governance.time_property_manifest.total_channels == 1,
            "blocked snapshot should expose one time property channel");
    require(initial_snapshot.governance.time_property_manifest.timed_channels == 1,
            "blocked snapshot should expose one timed time property channel");
    require(initial_snapshot.governance.time_property_manifest.bridgeable_channels == 0,
            "blocked snapshot should expose zero bridgeable timed channels");
    require(initial_snapshot.governance.time_property_manifest.blocked_channels == 1,
            "blocked snapshot should expose one blocked timed channel");
    require(!initial_snapshot.governance.time_property_manifest.fully_bridgeable,
            "blocked snapshot should not be fully bridgeable");
    require_time_bridge_application_counts(
        initial_snapshot.governance.time_bridge_application_manifest,
        1,
        0,
        1,
        false,
        "blocked snapshot time bridge application counts");
    require(initial_snapshot.governance.has_blockers,
            "blocked snapshot should expose governance blockers");
    require(!initial_snapshot.governance.batch_ready,
            "blocked snapshot should disable batch readiness");
    require(!initial_snapshot.governance.delivery_ready,
            "blocked snapshot should disable delivery readiness");
    require(initial_snapshot.module_state == ModuleAssemblyState::Degraded,
            "blocked snapshot should degrade module state");
    require(!initial_snapshot.status.ok(),
            "blocked snapshot status should be non-ok");
    require(initial_snapshot.status.to_string().find("time property manifest has blocked channels") !=
                std::string::npos,
            "blocked snapshot status should mention blocked time properties");
    require_summary_time_property_counts(initial_snapshot.summary,
                                         0,
                                         1,
                                         "blocked snapshot summary");
    require_summary_time_bridge_counts(initial_snapshot.summary,
                                       0,
                                       1,
                                       "blocked snapshot summary");

    const auto blocked_view = session.describe_workspace_entry(workspace);
    require_workspace_view_governance_parity(blocked_view,
                                             initial_snapshot,
                                             "blocked workspace view parity");

    require_ok(session.sync_workspace_entry(workspace), "sync blocked workspace entry");
    require_ok(session.sync_session_facts(workspace.binding_key, workspace),
               "sync blocked session facts");

    const auto synced_view = session.describe_workspace_entry(workspace);
    require_workspace_view_governance_parity(synced_view,
                                             session.snapshot(),
                                             "blocked synced workspace view parity");

    const auto workspace_entry = lifecycle.workspace_entry(workspace.binding_key);
    require(workspace_entry.has_value(), "blocked workspace entry should exist after sync");
    require_workspace_contract_metadata(workspace_entry->metadata_json,
                                        synced_view,
                                        lifecycle,
                                        workspace.binding_key,
                                        "blocked workspace contract parity");

    const auto published_snapshot = session.publish_state("blocked_time_property", false);
    require(published_snapshot.publish_status.ok(),
            "publish blocked snapshot should succeed");
    require(published_snapshot.module_state == ModuleAssemblyState::Degraded,
            "published blocked snapshot should remain degraded");
    require(published_snapshot.governance.has_blockers,
            "published blocked snapshot should preserve blockers");

    AnimationWorkflowRequest workflow_request;
    workflow_request.workflow_key = "direction09.time_blocker";
    workflow_request.actor = "codex";
    workflow_request.summary = "blocked time property workflow";
    workflow_request.workspace = workspace;

    auto workflow_session = require_ok(
        session.begin_workflow(workflow_request),
        "begin blocked workflow");
    const auto report = session.commit_workflow(workflow_session);
    require(!report.status.ok(),
            "blocked workflow commit should fail");
    require(report.status.to_string().find("time property manifest has blocked channels") !=
                std::string::npos,
            "blocked workflow commit should mention blocked time properties");
    require(report.snapshot.governance.has_blockers,
            "blocked workflow report should preserve blockers");
    require(report.snapshot.module_state == ModuleAssemblyState::Degraded,
            "blocked workflow report should remain degraded");
    require(!report.synced_workspace_entry,
            "blocked workflow should not sync workspace entry on failed commit");
    require(!report.synced_session_facts,
            "blocked workflow should not sync session facts on failed commit");
    require(!report.published_component_state,
            "blocked workflow should not publish component state on failed commit");
    require(workflow_session.active,
            "blocked workflow session should remain active after failed commit");

    const auto rollback_status = session.rollback_workflow(
        workflow_session,
        "blocked workflow rollback");
    require(rollback_status.ok(),
            "rollback blocked workflow: " + rollback_status.to_string());
    require(!workflow_session.active,
            "blocked workflow session should close after rollback");

    require_ok(
        lifecycle.begin_shutdown(
            ExitKind::Clean,
            "animation_time_property_blocker_smoke.shutdown"),
        "begin lifecycle shutdown for time blocker smoke");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for time blocker smoke");
}

} // namespace

int main() {
    std::cerr << "smoke:live:start" << std::endl;
    assert_animation_production_session_smoke();
    std::cerr << "smoke:live:done" << std::endl;
    std::cerr << "smoke:restore:start" << std::endl;
    assert_animation_restore_runtime_sync_smoke();
    std::cerr << "smoke:restore:done" << std::endl;
    std::cerr << "smoke:restore-clean:start" << std::endl;
    assert_animation_restore_clean_runtime_modified_sync_smoke();
    std::cerr << "smoke:restore-clean:done" << std::endl;
    std::cerr << "smoke:diagnostics-recovery:start" << std::endl;
    assert_animation_diagnostics_recovery_workflow_smoke();
    std::cerr << "smoke:diagnostics-recovery:done" << std::endl;
    std::cerr << "smoke:object-contract:start" << std::endl;
    assert_animation_object_contract_workflow_smoke();
    std::cerr << "smoke:object-contract:done" << std::endl;
    std::cerr << "smoke:time-blocker:start" << std::endl;
    assert_animation_time_property_blocker_smoke();
    std::cerr << "smoke:time-blocker:done" << std::endl;
    return 0;
}
