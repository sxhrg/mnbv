#include "hola/ui/workbench_collaboration.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <unordered_set>
#include <utility>

namespace hola::ui {

namespace {

using Token = JsonReader::Token;

constexpr std::string_view kMetadataDomain = "ui.workbench_collaboration";

static i64 collaboration_now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

static std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

static Result<void> parse_stable_id(std::string_view text,
                                    StableId& out,
                                    std::string_view domain) {
    if (text.empty()) {
        out = {};
        return {};
    }
    auto parsed = StableId::parse(text, domain);
    if (!parsed.ok()) {
        return parsed.error();
    }
    out = parsed.value();
    return {};
}

static Result<std::string> read_string(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::String) {
        return Status::parse_error(std::string(message), "ui.workbench_collaboration");
    }
    return std::string(reader.string_value());
}

static Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), "ui.workbench_collaboration");
    }
    return reader.integer_value();
}

static Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), "ui.workbench_collaboration");
    }
    return reader.bool_value();
}

static void write_string_array(JsonWriter& writer, const std::vector<std::string>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

static Result<std::vector<std::string>> parse_string_array(JsonReader& reader) {
    std::vector<std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ArrayEnd) {
            break;
        }
        if (token != Token::String) {
            return Status::parse_error("expected string array item", "ui.workbench_collaboration");
        }
        values.emplace_back(reader.string_value());
    }
    return values;
}

static std::string sanitize_token(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        const auto value = static_cast<unsigned char>(ch);
        if (std::isalnum(value) != 0 || ch == '_' || ch == '-' || ch == '.') {
            out.push_back(static_cast<char>(value));
        } else if (std::isspace(value) != 0) {
            out.push_back('_');
        }
    }
    return out;
}

static bool thread_workspace_matches_snapshot(std::string_view thread_workspace_key,
                                              std::string_view snapshot_workspace_key) {
    return thread_workspace_key == "default" || thread_workspace_key == snapshot_workspace_key;
}

static std::string collaboration_thread_identifier(const WorkbenchCollaborationThread& thread) {
    if (!thread.thread_key.empty()) {
        return thread.thread_key;
    }
    if (!thread.title.empty()) {
        return thread.title;
    }
    if (!thread.thread_id.is_nil()) {
        return thread.thread_id.to_string();
    }
    return "<unknown>";
}

static void sort_unique_strings(std::vector<std::string>& values) {
    values.erase(std::remove_if(values.begin(),
                                values.end(),
                                [](const std::string& value) { return value.empty(); }),
                 values.end());
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
}

static std::string review_state_name(WorkbenchReviewState state) {
    switch (state) {
        case WorkbenchReviewState::Draft:
            return "draft";
        case WorkbenchReviewState::Pending:
            return "pending";
        case WorkbenchReviewState::ChangesRequested:
            return "changes_requested";
        case WorkbenchReviewState::Approved:
            return "approved";
        case WorkbenchReviewState::Archived:
            return "archived";
        default:
            return "draft";
    }
}

static Result<WorkbenchReviewState> parse_review_state(std::string_view name) {
    if (name == "draft") return WorkbenchReviewState::Draft;
    if (name == "pending") return WorkbenchReviewState::Pending;
    if (name == "changes_requested") return WorkbenchReviewState::ChangesRequested;
    if (name == "approved") return WorkbenchReviewState::Approved;
    if (name == "archived") return WorkbenchReviewState::Archived;
    return Status::parse_error("unknown review state: " + std::string(name),
                               "ui.workbench_collaboration");
}

static std::string entry_kind_name(WorkbenchCollaborationEntryKind kind) {
    switch (kind) {
        case WorkbenchCollaborationEntryKind::Handoff:
            return "handoff";
        case WorkbenchCollaborationEntryKind::Comment:
            return "comment";
        case WorkbenchCollaborationEntryKind::ReviewDecision:
            return "review_decision";
        case WorkbenchCollaborationEntryKind::Automation:
            return "automation";
        default:
            return "comment";
    }
}

static Result<WorkbenchCollaborationEntryKind> parse_entry_kind(std::string_view name) {
    if (name == "handoff") return WorkbenchCollaborationEntryKind::Handoff;
    if (name == "comment") return WorkbenchCollaborationEntryKind::Comment;
    if (name == "review_decision") return WorkbenchCollaborationEntryKind::ReviewDecision;
    if (name == "automation") return WorkbenchCollaborationEntryKind::Automation;
    return Status::parse_error("unknown collaboration entry kind: " + std::string(name),
                               "ui.workbench_collaboration");
}

static std::string default_thread_title(const WorkbenchCollaborationThread& thread) {
    if (!thread.title.empty()) {
        return thread.title;
    }
    if (!thread.bundle_label.empty()) {
        return "Review " + thread.bundle_label;
    }
    if (!thread.manifest_key.empty()) {
        return "Review " + thread.manifest_key;
    }
    return "Workbench Collaboration";
}

static std::string default_thread_key(const WorkbenchCollaborationThread& thread) {
    if (!thread.thread_key.empty()) {
        return thread.thread_key;
    }
    if (!thread.bundle_id.is_nil()) {
        return "delivery." + thread.bundle_id.to_string();
    }
    if (!thread.deployment_id.is_nil()) {
        return "deployment." + thread.deployment_id.to_string();
    }
    if (!thread.manifest_key.empty()) {
        return "manifest." + sanitize_token(thread.manifest_key);
    }
    auto token = sanitize_token(default_thread_title(thread));
    if (token.empty()) {
        token = "thread";
    }
    return "thread." + token;
}

static std::string default_entry_summary(const WorkbenchCollaborationEntry& entry) {
    switch (entry.kind) {
        case WorkbenchCollaborationEntryKind::Handoff:
            return "Delivery handoff submitted";
        case WorkbenchCollaborationEntryKind::Comment:
            return "Comment added";
        case WorkbenchCollaborationEntryKind::ReviewDecision:
            return "Review marked " + review_state_name(entry.review_state);
        case WorkbenchCollaborationEntryKind::Automation:
            return "Automation update posted";
        default:
            return "Collaboration entry recorded";
    }
}

static std::string default_thread_summary(const WorkbenchCollaborationThread& thread) {
    if (!thread.latest_summary.empty()) {
        return thread.latest_summary;
    }
    switch (thread.review_state) {
        case WorkbenchReviewState::Draft:
            return "Draft collaboration thread";
        case WorkbenchReviewState::Pending:
            return "Awaiting review";
        case WorkbenchReviewState::ChangesRequested:
            return "Changes requested";
        case WorkbenchReviewState::Approved:
            return "Approved";
        case WorkbenchReviewState::Archived:
            return "Archived";
        default:
            return "Collaboration thread";
    }
}

static bool thread_is_open(const WorkbenchCollaborationThread& thread) {
    if (thread.archived) {
        return false;
    }
    return thread.review_state == WorkbenchReviewState::Draft ||
           thread.review_state == WorkbenchReviewState::Pending ||
           thread.review_state == WorkbenchReviewState::ChangesRequested;
}

static std::vector<WorkbenchCollaborationThread> sort_threads(
    const std::unordered_map<StableId, WorkbenchCollaborationThread, StableIdHash>& threads) {
    std::vector<WorkbenchCollaborationThread> out;
    out.reserve(threads.size());
    for (const auto& [thread_id, thread] : threads) {
        (void)thread_id;
        out.push_back(thread);
    }
    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.last_activity_ms != rhs.last_activity_ms) {
            return lhs.last_activity_ms > rhs.last_activity_ms;
        }
        if (lhs.created_at_ms != rhs.created_at_ms) {
            return lhs.created_at_ms < rhs.created_at_ms;
        }
        return lhs.thread_key < rhs.thread_key;
    });
    return out;
}

static std::vector<WorkbenchCollaborationEntry> sort_entries(
    const std::unordered_map<StableId, WorkbenchCollaborationEntry, StableIdHash>& entries,
    const std::vector<StableId>& order,
    const StableId* thread_id = nullptr) {
    std::vector<WorkbenchCollaborationEntry> out;
    out.reserve(order.size());
    std::unordered_set<StableId, StableIdHash> seen;
    seen.reserve(order.size());

    for (const auto& entry_id : order) {
        if (!seen.insert(entry_id).second) {
            continue;
        }
        const auto it = entries.find(entry_id);
        if (it == entries.end()) {
            continue;
        }
        if (thread_id != nullptr && it->second.thread_id != *thread_id) {
            continue;
        }
        out.push_back(it->second);
    }

    for (const auto& [entry_id, entry] : entries) {
        if (seen.find(entry_id) != seen.end()) {
            continue;
        }
        if (thread_id != nullptr && entry.thread_id != *thread_id) {
            continue;
        }
        out.push_back(entry);
    }

    std::sort(out.begin(), out.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.created_at_ms != rhs.created_at_ms) {
            return lhs.created_at_ms < rhs.created_at_ms;
        }
        return lhs.entry_id.to_string() < rhs.entry_id.to_string();
    });
    return out;
}

static void write_thread(JsonWriter& writer, const WorkbenchCollaborationThread& thread) {
    writer.begin_object();
    writer.write("thread_id", stable_id_to_string(thread.thread_id));
    writer.write("workspace_key", thread.workspace_key);
    writer.write("thread_key", thread.thread_key);
    writer.write("title", thread.title);
    writer.write("actor", thread.actor);
    writer.write("manifest_key", thread.manifest_key);
    writer.write("bundle_label", thread.bundle_label);
    writer.write("delivery_path", thread.delivery_path);
    writer.write("manifest_id", stable_id_to_string(thread.manifest_id));
    writer.write("deployment_id", stable_id_to_string(thread.deployment_id));
    writer.write("bundle_id", stable_id_to_string(thread.bundle_id));
    writer.write("revision_id", stable_id_to_string(thread.revision_id));
    writer.write("review_state", review_state_name(thread.review_state));
    writer.write("archived", thread.archived);
    writer.write("created_at_ms", thread.created_at_ms);
    writer.write("updated_at_ms", thread.updated_at_ms);
    writer.write("last_activity_ms", thread.last_activity_ms);
    writer.write("latest_summary", thread.latest_summary);
    writer.key("participants");
    write_string_array(writer, thread.participants);
    writer.key("reviewers");
    write_string_array(writer, thread.reviewers);
    writer.key("tags");
    write_string_array(writer, thread.tags);
    writer.end_object();
}

static Result<WorkbenchCollaborationThread> parse_thread(JsonReader& reader) {
    WorkbenchCollaborationThread thread;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("thread expected key", "ui.workbench_collaboration");
        }

        const std::string key(reader.string_value());
        if (key == "thread_id") {
            auto value = read_string(reader, "thread_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), thread.thread_id, "ui.workbench_collaboration"));
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            thread.workspace_key = std::move(value.value());
        } else if (key == "thread_key") {
            auto value = read_string(reader, "thread_key must be a string");
            if (!value.ok()) return value.error();
            thread.thread_key = std::move(value.value());
        } else if (key == "title") {
            auto value = read_string(reader, "title must be a string");
            if (!value.ok()) return value.error();
            thread.title = std::move(value.value());
        } else if (key == "actor") {
            auto value = read_string(reader, "actor must be a string");
            if (!value.ok()) return value.error();
            thread.actor = std::move(value.value());
        } else if (key == "manifest_key") {
            auto value = read_string(reader, "manifest_key must be a string");
            if (!value.ok()) return value.error();
            thread.manifest_key = std::move(value.value());
        } else if (key == "bundle_label") {
            auto value = read_string(reader, "bundle_label must be a string");
            if (!value.ok()) return value.error();
            thread.bundle_label = std::move(value.value());
        } else if (key == "delivery_path") {
            auto value = read_string(reader, "delivery_path must be a string");
            if (!value.ok()) return value.error();
            thread.delivery_path = std::move(value.value());
        } else if (key == "manifest_id") {
            auto value = read_string(reader, "manifest_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), thread.manifest_id, "ui.workbench_collaboration"));
        } else if (key == "deployment_id") {
            auto value = read_string(reader, "deployment_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), thread.deployment_id, "ui.workbench_collaboration"));
        } else if (key == "bundle_id") {
            auto value = read_string(reader, "bundle_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), thread.bundle_id, "ui.workbench_collaboration"));
        } else if (key == "revision_id") {
            auto value = read_string(reader, "revision_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), thread.revision_id, "ui.workbench_collaboration"));
        } else if (key == "review_state") {
            auto value = read_string(reader, "review_state must be a string");
            if (!value.ok()) return value.error();
            auto state = parse_review_state(value.value());
            if (!state.ok()) return state.error();
            thread.review_state = state.value();
        } else if (key == "archived") {
            auto value = read_bool(reader, "archived must be a bool");
            if (!value.ok()) return value.error();
            thread.archived = value.value();
        } else if (key == "created_at_ms") {
            auto value = read_i64(reader, "created_at_ms must be a number");
            if (!value.ok()) return value.error();
            thread.created_at_ms = value.value();
        } else if (key == "updated_at_ms") {
            auto value = read_i64(reader, "updated_at_ms must be a number");
            if (!value.ok()) return value.error();
            thread.updated_at_ms = value.value();
        } else if (key == "last_activity_ms") {
            auto value = read_i64(reader, "last_activity_ms must be a number");
            if (!value.ok()) return value.error();
            thread.last_activity_ms = value.value();
        } else if (key == "latest_summary") {
            auto value = read_string(reader, "latest_summary must be a string");
            if (!value.ok()) return value.error();
            thread.latest_summary = std::move(value.value());
        } else if (key == "participants") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("participants must be an array",
                                           "ui.workbench_collaboration");
            }
            auto values = parse_string_array(reader);
            if (!values.ok()) return values.error();
            thread.participants = std::move(values.value());
        } else if (key == "reviewers") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("reviewers must be an array",
                                           "ui.workbench_collaboration");
            }
            auto values = parse_string_array(reader);
            if (!values.ok()) return values.error();
            thread.reviewers = std::move(values.value());
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("tags must be an array", "ui.workbench_collaboration");
            }
            auto values = parse_string_array(reader);
            if (!values.ok()) return values.error();
            thread.tags = std::move(values.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return thread;
}

static void write_entry(JsonWriter& writer, const WorkbenchCollaborationEntry& entry) {
    writer.begin_object();
    writer.write("entry_id", stable_id_to_string(entry.entry_id));
    writer.write("thread_id", stable_id_to_string(entry.thread_id));
    writer.write("manifest_id", stable_id_to_string(entry.manifest_id));
    writer.write("deployment_id", stable_id_to_string(entry.deployment_id));
    writer.write("bundle_id", stable_id_to_string(entry.bundle_id));
    writer.write("revision_id", stable_id_to_string(entry.revision_id));
    writer.write("task_id", stable_id_to_string(entry.task_id));
    writer.write("created_at_ms", entry.created_at_ms);
    writer.write("actor", entry.actor);
    writer.write("kind", entry_kind_name(entry.kind));
    writer.write("review_state", review_state_name(entry.review_state));
    writer.write("summary", entry.summary);
    writer.write("detail", entry.detail);
    writer.write("delivery_path", entry.delivery_path);
    writer.key("mentions");
    write_string_array(writer, entry.mentions);
    writer.key("tags");
    write_string_array(writer, entry.tags);
    writer.end_object();
}

static Result<WorkbenchCollaborationEntry> parse_entry(JsonReader& reader) {
    WorkbenchCollaborationEntry entry;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("entry expected key", "ui.workbench_collaboration");
        }

        const std::string key(reader.string_value());
        if (key == "entry_id") {
            auto value = read_string(reader, "entry_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), entry.entry_id, "ui.workbench_collaboration"));
        } else if (key == "thread_id") {
            auto value = read_string(reader, "thread_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), entry.thread_id, "ui.workbench_collaboration"));
        } else if (key == "manifest_id") {
            auto value = read_string(reader, "manifest_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), entry.manifest_id, "ui.workbench_collaboration"));
        } else if (key == "deployment_id") {
            auto value = read_string(reader, "deployment_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), entry.deployment_id, "ui.workbench_collaboration"));
        } else if (key == "bundle_id") {
            auto value = read_string(reader, "bundle_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), entry.bundle_id, "ui.workbench_collaboration"));
        } else if (key == "revision_id") {
            auto value = read_string(reader, "revision_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), entry.revision_id, "ui.workbench_collaboration"));
        } else if (key == "task_id") {
            auto value = read_string(reader, "task_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(), entry.task_id, "ui.workbench_collaboration"));
        } else if (key == "created_at_ms") {
            auto value = read_i64(reader, "created_at_ms must be a number");
            if (!value.ok()) return value.error();
            entry.created_at_ms = value.value();
        } else if (key == "actor") {
            auto value = read_string(reader, "actor must be a string");
            if (!value.ok()) return value.error();
            entry.actor = std::move(value.value());
        } else if (key == "kind") {
            auto value = read_string(reader, "kind must be a string");
            if (!value.ok()) return value.error();
            auto kind = parse_entry_kind(value.value());
            if (!kind.ok()) return kind.error();
            entry.kind = kind.value();
        } else if (key == "review_state") {
            auto value = read_string(reader, "review_state must be a string");
            if (!value.ok()) return value.error();
            auto state = parse_review_state(value.value());
            if (!state.ok()) return state.error();
            entry.review_state = state.value();
        } else if (key == "summary") {
            auto value = read_string(reader, "summary must be a string");
            if (!value.ok()) return value.error();
            entry.summary = std::move(value.value());
        } else if (key == "detail") {
            auto value = read_string(reader, "detail must be a string");
            if (!value.ok()) return value.error();
            entry.detail = std::move(value.value());
        } else if (key == "delivery_path") {
            auto value = read_string(reader, "delivery_path must be a string");
            if (!value.ok()) return value.error();
            entry.delivery_path = std::move(value.value());
        } else if (key == "mentions") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("mentions must be an array",
                                           "ui.workbench_collaboration");
            }
            auto values = parse_string_array(reader);
            if (!values.ok()) return values.error();
            entry.mentions = std::move(values.value());
        } else if (key == "tags") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("tags must be an array", "ui.workbench_collaboration");
            }
            auto values = parse_string_array(reader);
            if (!values.ok()) return values.error();
            entry.tags = std::move(values.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return entry;
}

static void normalize_thread(WorkbenchCollaborationThread& thread,
                             std::string_view workspace_key,
                             bool preserve_empty_key = false) {
    const i64 now = collaboration_now_ms();
    if (thread.workspace_key.empty() || thread.workspace_key == "default") {
        thread.workspace_key = std::string(workspace_key.empty() ? "default" : workspace_key);
    }
    if (thread.thread_key.empty() && !preserve_empty_key) {
        thread.thread_key = default_thread_key(thread);
    }
    if (thread.title.empty()) {
        thread.title = default_thread_title(thread);
    }
    if (thread.actor.empty()) {
        thread.actor = "system";
    }
    if (thread.created_at_ms <= 0) {
        thread.created_at_ms = now;
    }
    if (thread.updated_at_ms <= 0) {
        thread.updated_at_ms = thread.created_at_ms;
    }
    if (thread.last_activity_ms <= 0) {
        thread.last_activity_ms = thread.updated_at_ms;
    }
    if (thread.latest_summary.empty()) {
        thread.latest_summary = default_thread_summary(thread);
    }
    if (!thread.actor.empty()) {
        thread.participants.push_back(thread.actor);
    }
    sort_unique_strings(thread.participants);
    sort_unique_strings(thread.reviewers);
    sort_unique_strings(thread.tags);
    if (thread.review_state == WorkbenchReviewState::Archived) {
        thread.archived = true;
    }
}

static void normalize_entry(WorkbenchCollaborationEntry& entry) {
    if (entry.entry_id.is_nil()) {
        entry.entry_id = StableId::generate();
    }
    if (entry.created_at_ms <= 0) {
        entry.created_at_ms = collaboration_now_ms();
    }
    if (entry.actor.empty()) {
        entry.actor = "system";
    }
    if (entry.summary.empty()) {
        entry.summary = default_entry_summary(entry);
    }
    sort_unique_strings(entry.mentions);
    sort_unique_strings(entry.tags);
}

} // namespace

Status validate_workbench_collaboration_snapshot(const WorkbenchCollaborationSnapshot& snapshot) {
    if (snapshot.workspace_key.empty()) {
        return Status::invalid_argument("workspace_key cannot be empty",
                                        "ui.workbench_collaboration");
    }

    std::unordered_set<StableId, StableIdHash> thread_ids;
    std::unordered_set<std::string> thread_keys;
    thread_ids.reserve(snapshot.threads.size());
    thread_keys.reserve(snapshot.threads.size());

    for (const auto& thread : snapshot.threads) {
        if (thread.thread_id.is_nil()) {
            return Status::invalid_argument("thread_id cannot be nil",
                                            "ui.workbench_collaboration");
        }
        if (thread.title.empty()) {
            return Status::invalid_argument("thread title cannot be empty",
                                            "ui.workbench_collaboration");
        }
        if (thread.workspace_key.empty()) {
            return Status::invalid_argument("thread workspace_key cannot be empty",
                                            "ui.workbench_collaboration");
        }
        if (!thread_workspace_matches_snapshot(thread.workspace_key, snapshot.workspace_key)) {
            return Status::invalid_argument(
                "thread " + collaboration_thread_identifier(thread) +
                    " workspace_key must match snapshot workspace_key",
                "ui.workbench_collaboration");
        }
        if (!thread_ids.insert(thread.thread_id).second) {
            return Status::invalid_argument("duplicate collaboration thread_id",
                                            "ui.workbench_collaboration");
        }
        if (!thread.thread_key.empty() && !thread_keys.insert(thread.thread_key).second) {
            return Status::invalid_argument("duplicate collaboration thread_key",
                                            "ui.workbench_collaboration");
        }
    }

    std::unordered_set<StableId, StableIdHash> entry_ids;
    entry_ids.reserve(snapshot.entries.size());
    for (const auto& entry : snapshot.entries) {
        if (entry.entry_id.is_nil()) {
            return Status::invalid_argument("entry_id cannot be nil",
                                            "ui.workbench_collaboration");
        }
        if (entry.thread_id.is_nil()) {
            return Status::invalid_argument("entry thread_id cannot be nil",
                                            "ui.workbench_collaboration");
        }
        if (thread_ids.find(entry.thread_id) == thread_ids.end()) {
            return Status::invalid_argument("entry references unknown thread_id",
                                            "ui.workbench_collaboration");
        }
        if (!entry_ids.insert(entry.entry_id).second) {
            return Status::invalid_argument("duplicate collaboration entry_id",
                                            "ui.workbench_collaboration");
        }
    }

    return {};
}

WorkbenchCollaborationSummary summarize_workbench_collaboration(
    const WorkbenchCollaborationSnapshot& snapshot) {
    WorkbenchCollaborationSummary summary;
    summary.thread_count = static_cast<i64>(snapshot.threads.size());
    summary.entry_count = static_cast<i64>(snapshot.entries.size());

    for (const auto& thread : snapshot.threads) {
        if (thread_is_open(thread)) {
            ++summary.open_thread_count;
        }
        switch (thread.review_state) {
            case WorkbenchReviewState::Pending:
                ++summary.pending_review_count;
                break;
            case WorkbenchReviewState::ChangesRequested:
                ++summary.changes_requested_count;
                break;
            case WorkbenchReviewState::Approved:
                ++summary.approved_count;
                break;
            case WorkbenchReviewState::Archived:
                ++summary.archived_count;
                break;
            case WorkbenchReviewState::Draft:
            default:
                break;
        }
    }

    return summary;
}

Result<std::string> serialize_workbench_collaboration_snapshot(
    const WorkbenchCollaborationSnapshot& snapshot) {
    const auto validation = validate_workbench_collaboration_snapshot(snapshot);
    if (!validation.ok()) {
        return validation;
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("snapshot_id", stable_id_to_string(snapshot.snapshot_id));
    writer.write("schema_version", snapshot.schema_version.to_string());
    writer.write("workspace_key", snapshot.workspace_key);
    writer.write("exported_at_ms", snapshot.exported_at_ms);
    writer.key("threads");
    writer.begin_array();
    for (const auto& thread : snapshot.threads) {
        write_thread(writer, thread);
    }
    writer.end_array();
    writer.key("entries");
    writer.begin_array();
    for (const auto& entry : snapshot.entries) {
        write_entry(writer, entry);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

Result<WorkbenchCollaborationSnapshot> deserialize_workbench_collaboration_snapshot(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("expected collaboration snapshot object",
                                   "ui.workbench_collaboration");
    }

    WorkbenchCollaborationSnapshot snapshot;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("snapshot expected key", "ui.workbench_collaboration");
        }

        const std::string key(reader.string_value());
        if (key == "snapshot_id") {
            auto value = read_string(reader, "snapshot_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(parse_stable_id(value.value(),
                                     snapshot.snapshot_id,
                                     "ui.workbench_collaboration"));
        } else if (key == "schema_version") {
            auto value = read_string(reader, "schema_version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value());
            if (!version.ok()) return version.error();
            snapshot.schema_version = version.value();
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "workspace_key must be a string");
            if (!value.ok()) return value.error();
            snapshot.workspace_key = std::move(value.value());
        } else if (key == "exported_at_ms") {
            auto value = read_i64(reader, "exported_at_ms must be a number");
            if (!value.ok()) return value.error();
            snapshot.exported_at_ms = value.value();
        } else if (key == "threads") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("threads must be an array",
                                           "ui.workbench_collaboration");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("thread entries must be objects",
                                               "ui.workbench_collaboration");
                }
                auto thread = parse_thread(reader);
                if (!thread.ok()) return thread.error();
                snapshot.threads.push_back(std::move(thread.value()));
            }
        } else if (key == "entries") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("entries must be an array",
                                           "ui.workbench_collaboration");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("entry items must be objects",
                                               "ui.workbench_collaboration");
                }
                auto entry = parse_entry(reader);
                if (!entry.ok()) return entry.error();
                snapshot.entries.push_back(std::move(entry.value()));
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    for (auto& thread : snapshot.threads) {
        normalize_thread(thread, snapshot.workspace_key, true);
    }
    for (auto& entry : snapshot.entries) {
        normalize_entry(entry);
    }

    if (snapshot.snapshot_id.is_nil()) {
        snapshot.snapshot_id = StableId::generate();
    }
    if (snapshot.exported_at_ms <= 0) {
        snapshot.exported_at_ms = collaboration_now_ms();
    }

    const auto validation = validate_workbench_collaboration_snapshot(snapshot);
    if (!validation.ok()) {
        return validation;
    }

    return snapshot;
}

WorkbenchCollaborationController::WorkbenchCollaborationController(
    WorkbenchCollaborationOptions options)
    : options_(std::move(options)) {
    if (options_.workspace_key.empty()) {
        options_.workspace_key = "default";
    }
}

const StableId& WorkbenchCollaborationController::id() const {
    return id_;
}

const WorkbenchCollaborationOptions& WorkbenchCollaborationController::options() const {
    return options_;
}

void WorkbenchCollaborationController::set_anchor_object(const StableId& object_id) {
    std::lock_guard lock(mutex_);
    anchor_object_id_ = object_id;
    sync_existing_state_locked();
}

void WorkbenchCollaborationController::attach_registry(ObjectRegistry* registry) {
    std::lock_guard lock(mutex_);
    registry_ = registry;
    sync_existing_state_locked();
}

void WorkbenchCollaborationController::attach_metadata_store(IMetadataStore* metadata_store) {
    std::lock_guard lock(mutex_);
    metadata_store_ = metadata_store;
    sync_existing_state_locked();
}

void WorkbenchCollaborationController::attach_lifecycle_kernel(core::LifecycleKernel* lifecycle) {
    std::lock_guard lock(mutex_);
    lifecycle_ = lifecycle;
    sync_existing_state_locked();
}

Result<StableId> WorkbenchCollaborationController::open_thread(WorkbenchCollaborationThread thread) {
    normalize_thread(thread, options_.workspace_key);

    WorkbenchCollaborationThread emitted;
    {
        std::lock_guard lock(mutex_);

        if (!thread.thread_key.empty()) {
            const auto key_it = thread_keys_.find(thread.thread_key);
            if (key_it != thread_keys_.end()) {
                thread.thread_id = key_it->second;
            }
        }

        if (thread.thread_id.is_nil()) {
            thread.thread_id = StableId::generate();
        }

        const auto existing_it = threads_.find(thread.thread_id);
        if (existing_it != threads_.end()) {
            const i64 created_at_ms = existing_it->second.created_at_ms;
            const std::string previous_key = existing_it->second.thread_key;
            thread.created_at_ms = created_at_ms > 0 ? created_at_ms : thread.created_at_ms;
            if (thread.updated_at_ms < existing_it->second.updated_at_ms) {
                thread.updated_at_ms = existing_it->second.updated_at_ms;
            }
            if (thread.last_activity_ms < existing_it->second.last_activity_ms) {
                thread.last_activity_ms = existing_it->second.last_activity_ms;
            }
            if (thread.latest_summary.empty()) {
                thread.latest_summary = existing_it->second.latest_summary;
            }
            if (!previous_key.empty() && previous_key != thread.thread_key) {
                thread_keys_.erase(previous_key);
            }
        }

        threads_[thread.thread_id] = thread;
        thread_keys_[thread.thread_key] = thread.thread_id;
        emitted = thread;

        sync_thread_locked(emitted);
        sync_summary_locked(emitted.thread_id.to_string(), emitted.review_state);
    }

    on_thread_changed.emit(emitted);
    return emitted.thread_id;
}

Result<StableId> WorkbenchCollaborationController::add_entry(const StableId& thread_id,
                                                             WorkbenchCollaborationEntry entry) {
    if (thread_id.is_nil()) {
        return Status::invalid_argument("thread_id cannot be nil", "ui.workbench_collaboration");
    }

    WorkbenchCollaborationThread thread_emitted;
    WorkbenchCollaborationEntry entry_emitted;
    {
        std::lock_guard lock(mutex_);
        auto thread_it = threads_.find(thread_id);
        if (thread_it == threads_.end()) {
            return Status::not_found("collaboration thread not found",
                                     "ui.workbench_collaboration");
        }

        entry.thread_id = thread_id;
        entry.manifest_id = entry.manifest_id.is_nil() ? thread_it->second.manifest_id : entry.manifest_id;
        entry.deployment_id =
            entry.deployment_id.is_nil() ? thread_it->second.deployment_id : entry.deployment_id;
        entry.bundle_id = entry.bundle_id.is_nil() ? thread_it->second.bundle_id : entry.bundle_id;
        entry.revision_id =
            entry.revision_id.is_nil() ? thread_it->second.revision_id : entry.revision_id;
        if (entry.review_state == WorkbenchReviewState::Draft &&
            entry.kind == WorkbenchCollaborationEntryKind::Handoff) {
            entry.review_state = WorkbenchReviewState::Pending;
        }
        if (entry.review_state == WorkbenchReviewState::Draft &&
            entry.kind == WorkbenchCollaborationEntryKind::ReviewDecision) {
            return Status::invalid_argument("review decision entries require a non-draft state",
                                            "ui.workbench_collaboration");
        }
        if (entry.delivery_path.empty()) {
            entry.delivery_path = thread_it->second.delivery_path;
        }
        normalize_entry(entry);

        if (entries_.find(entry.entry_id) == entries_.end()) {
            entry_order_.push_back(entry.entry_id);
        }
        entries_[entry.entry_id] = entry;
        entry_emitted = entry;

        auto& thread = thread_it->second;
        if (!entry.actor.empty()) {
            thread.participants.push_back(entry.actor);
        }
        sort_unique_strings(thread.participants);
        if (entry.kind == WorkbenchCollaborationEntryKind::ReviewDecision) {
            thread.review_state = entry.review_state;
            if (entry.review_state == WorkbenchReviewState::Archived) {
                thread.archived = true;
            }
        } else if (entry.kind == WorkbenchCollaborationEntryKind::Handoff) {
            thread.review_state = entry.review_state;
            thread.archived = false;
        }

        if (thread.manifest_id.is_nil()) {
            thread.manifest_id = entry.manifest_id;
        }
        if (thread.deployment_id.is_nil()) {
            thread.deployment_id = entry.deployment_id;
        }
        if (thread.bundle_id.is_nil()) {
            thread.bundle_id = entry.bundle_id;
        }
        if (thread.revision_id.is_nil()) {
            thread.revision_id = entry.revision_id;
        }
        if (thread.delivery_path.empty()) {
            thread.delivery_path = entry.delivery_path;
        }
        thread.updated_at_ms = std::max(thread.updated_at_ms, entry.created_at_ms);
        thread.last_activity_ms = std::max(thread.last_activity_ms, entry.created_at_ms);
        thread.latest_summary = entry.summary;
        normalize_thread(thread, options_.workspace_key);
        thread_emitted = thread;

        sync_entry_locked(entry_emitted);
        sync_thread_locked(thread_emitted);
        sync_summary_locked(thread_emitted.thread_id.to_string(), thread_emitted.review_state);
    }

    on_thread_changed.emit(thread_emitted);
    on_entry_added.emit(entry_emitted);
    return entry_emitted.entry_id;
}

Result<StableId> WorkbenchCollaborationController::add_comment(
    const StableId& thread_id,
    std::string_view actor,
    std::string_view summary,
    std::string_view detail,
    const std::vector<std::string>& mentions,
    const std::vector<std::string>& tags) {
    WorkbenchCollaborationEntry entry;
    entry.actor = std::string(actor.empty() ? "system" : actor);
    entry.kind = WorkbenchCollaborationEntryKind::Comment;
    entry.summary = std::string(summary);
    entry.detail = std::string(detail);
    entry.mentions = mentions;
    entry.tags = tags;
    return add_entry(thread_id, std::move(entry));
}

Result<StableId> WorkbenchCollaborationController::record_delivery_handoff(
    WorkbenchDeliveryHandoffRecord record) {
    if (record.actor.empty()) {
        record.actor = "system";
    }
    if (record.thread_key.empty()) {
        if (!record.bundle_id.is_nil()) {
            record.thread_key = "delivery." + record.bundle_id.to_string();
        } else if (!record.deployment_id.is_nil()) {
            record.thread_key = "deployment." + record.deployment_id.to_string();
        } else if (!record.manifest_key.empty()) {
            record.thread_key = "manifest." + sanitize_token(record.manifest_key);
        } else if (!record.bundle_label.empty()) {
            record.thread_key = "delivery." + sanitize_token(record.bundle_label);
        } else {
            record.thread_key = "delivery." + std::to_string(now_ms());
        }
    }
    if (record.title.empty()) {
        if (!record.bundle_label.empty()) {
            record.title = "Review " + record.bundle_label;
        } else if (!record.manifest_key.empty()) {
            record.title = "Review " + record.manifest_key;
        } else {
            record.title = "Workbench Delivery Review";
        }
    }
    if (record.summary.empty()) {
        record.summary = "Delivery handoff submitted";
    }

    WorkbenchCollaborationThread thread;
    thread.thread_key = record.thread_key;
    thread.title = record.title;
    thread.actor = record.actor;
    thread.manifest_key = record.manifest_key;
    thread.bundle_label = record.bundle_label;
    thread.delivery_path = record.delivery_path;
    thread.manifest_id = record.manifest_id;
    thread.deployment_id = record.deployment_id;
    thread.bundle_id = record.bundle_id;
    thread.revision_id = record.revision_id;
    thread.review_state = WorkbenchReviewState::Pending;
    thread.participants = record.participants;
    thread.reviewers = record.reviewers;
    thread.tags = record.tags;
    thread.latest_summary = record.summary;
    thread.participants.push_back(record.actor);
    thread.participants.insert(thread.participants.end(),
                               record.reviewers.begin(),
                               record.reviewers.end());

    auto thread_id = open_thread(std::move(thread));
    if (!thread_id.ok()) {
        return thread_id.error();
    }

    WorkbenchCollaborationEntry entry;
    entry.actor = record.actor;
    entry.kind = WorkbenchCollaborationEntryKind::Handoff;
    entry.review_state = WorkbenchReviewState::Pending;
    entry.summary = record.summary;
    entry.detail = record.detail;
    entry.delivery_path = record.delivery_path;
    entry.manifest_id = record.manifest_id;
    entry.deployment_id = record.deployment_id;
    entry.bundle_id = record.bundle_id;
    entry.revision_id = record.revision_id;
    entry.mentions = record.mentions;
    entry.tags = record.tags;

    auto entry_id = add_entry(thread_id.value(), std::move(entry));
    if (!entry_id.ok()) {
        return entry_id.error();
    }
    return thread_id.value();
}

Status WorkbenchCollaborationController::record_review_decision(const StableId& thread_id,
                                                                std::string_view actor,
                                                                WorkbenchReviewState decision,
                                                                std::string_view summary,
                                                                std::string_view detail) {
    if (decision == WorkbenchReviewState::Draft) {
        return Status::invalid_argument("review decision cannot use draft state",
                                        "ui.workbench_collaboration");
    }

    WorkbenchCollaborationEntry entry;
    entry.actor = std::string(actor.empty() ? "system" : actor);
    entry.kind = WorkbenchCollaborationEntryKind::ReviewDecision;
    entry.review_state = decision;
    entry.summary = summary.empty()
        ? "Review marked " + review_state_name(decision)
        : std::string(summary);
    entry.detail = std::string(detail);

    auto entry_id = add_entry(thread_id, std::move(entry));
    if (!entry_id.ok()) {
        return entry_id.error();
    }
    return {};
}

Status WorkbenchCollaborationController::import_snapshot(
    const WorkbenchCollaborationSnapshot& snapshot) {
    const auto validation = validate_workbench_collaboration_snapshot(snapshot);
    if (!validation.ok()) {
        return validation;
    }

    if (!options_.workspace_key.empty() &&
        options_.workspace_key != "default" &&
        snapshot.workspace_key != options_.workspace_key) {
        return Status::invalid_argument("snapshot workspace_key does not match controller",
                                        "ui.workbench_collaboration");
    }

    std::unordered_map<StableId, StableId, StableIdHash> thread_ids;
    thread_ids.reserve(snapshot.threads.size());

    for (auto thread : snapshot.threads) {
        const StableId original_id = thread.thread_id;
        auto thread_id = open_thread(std::move(thread));
        if (!thread_id.ok()) {
            return thread_id.error();
        }
        thread_ids[original_id] = thread_id.value();
    }

    for (auto entry : snapshot.entries) {
        const auto thread_it = thread_ids.find(entry.thread_id);
        if (thread_it == thread_ids.end()) {
            return Status::internal("thread mapping missing while importing collaboration snapshot",
                                    "ui.workbench_collaboration");
        }
        entry.thread_id = thread_it->second;
        auto entry_id = add_entry(entry.thread_id, std::move(entry));
        if (!entry_id.ok()) {
            return entry_id.error();
        }
    }

    return {};
}

std::optional<WorkbenchCollaborationThread> WorkbenchCollaborationController::thread(
    const StableId& thread_id) const {
    std::lock_guard lock(mutex_);
    const auto it = threads_.find(thread_id);
    if (it == threads_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::optional<WorkbenchCollaborationThread> WorkbenchCollaborationController::thread_by_key(
    std::string_view thread_key) const {
    std::lock_guard lock(mutex_);
    const auto key_it = thread_keys_.find(std::string(thread_key));
    if (key_it == thread_keys_.end()) {
        return std::nullopt;
    }
    const auto thread_it = threads_.find(key_it->second);
    if (thread_it == threads_.end()) {
        return std::nullopt;
    }
    return thread_it->second;
}

std::vector<WorkbenchCollaborationThread> WorkbenchCollaborationController::threads() const {
    std::lock_guard lock(mutex_);
    return sort_threads(threads_);
}

std::vector<WorkbenchCollaborationEntry> WorkbenchCollaborationController::entries() const {
    std::lock_guard lock(mutex_);
    return sort_entries(entries_, entry_order_);
}

std::vector<WorkbenchCollaborationEntry> WorkbenchCollaborationController::entries_for_thread(
    const StableId& thread_id) const {
    std::lock_guard lock(mutex_);
    return sort_entries(entries_, entry_order_, &thread_id);
}

std::optional<WorkbenchCollaborationThread> WorkbenchCollaborationController::latest_thread() const {
    std::lock_guard lock(mutex_);
    auto sorted = sort_threads(threads_);
    if (sorted.empty()) {
        return std::nullopt;
    }
    return sorted.front();
}

WorkbenchCollaborationSnapshot WorkbenchCollaborationController::snapshot() const {
    std::lock_guard lock(mutex_);
    WorkbenchCollaborationSnapshot snapshot;
    snapshot.snapshot_id = StableId::generate();
    snapshot.workspace_key = options_.workspace_key;
    snapshot.exported_at_ms = now_ms();
    snapshot.threads = sort_threads(threads_);
    snapshot.entries = sort_entries(entries_, entry_order_);
    return snapshot;
}

WorkbenchCollaborationSummary WorkbenchCollaborationController::summary() const {
    return summarize_workbench_collaboration(snapshot());
}

StableId WorkbenchCollaborationController::metadata_anchor_locked() const {
    return anchor_object_id_.is_nil() ? id_ : anchor_object_id_;
}

void WorkbenchCollaborationController::sync_thread_locked(
    const WorkbenchCollaborationThread& thread) {
    if (registry_ != nullptr) {
        registry_->register_object<WorkbenchCollaborationThread>(
            thread.thread_id,
            std::make_shared<WorkbenchCollaborationThread>(thread));
    }

    if (!options_.mirror_state_to_metadata || metadata_store_ == nullptr) {
        return;
    }

    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.thread_key",
                               thread.thread_key,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.title",
                               thread.title,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.workspace_key",
                               thread.workspace_key,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.review_state",
                               review_state_name(thread.review_state),
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.archived",
                               thread.archived,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.manifest_key",
                               thread.manifest_key,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.bundle_label",
                               thread.bundle_label,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.delivery_path",
                               thread.delivery_path,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.latest_summary",
                               thread.latest_summary,
                               kMetadataDomain);
    (void)metadata_store_->set(thread.thread_id,
                               "ui.workbench.collaboration.updated_at_ms",
                               thread.updated_at_ms,
                               kMetadataDomain);
}

void WorkbenchCollaborationController::sync_entry_locked(const WorkbenchCollaborationEntry& entry) {
    if (registry_ != nullptr) {
        registry_->register_object<WorkbenchCollaborationEntry>(
            entry.entry_id,
            std::make_shared<WorkbenchCollaborationEntry>(entry));
    }

    if (!options_.mirror_state_to_metadata || metadata_store_ == nullptr) {
        return;
    }

    (void)metadata_store_->set(entry.entry_id,
                               "ui.workbench.collaboration.thread_id",
                               entry.thread_id.to_string(),
                               kMetadataDomain);
    (void)metadata_store_->set(entry.entry_id,
                               "ui.workbench.collaboration.kind",
                               entry_kind_name(entry.kind),
                               kMetadataDomain);
    (void)metadata_store_->set(entry.entry_id,
                               "ui.workbench.collaboration.actor",
                               entry.actor,
                               kMetadataDomain);
    (void)metadata_store_->set(entry.entry_id,
                               "ui.workbench.collaboration.summary",
                               entry.summary,
                               kMetadataDomain);
    (void)metadata_store_->set(entry.entry_id,
                               "ui.workbench.collaboration.review_state",
                               review_state_name(entry.review_state),
                               kMetadataDomain);
    (void)metadata_store_->set(entry.entry_id,
                               "ui.workbench.collaboration.delivery_path",
                               entry.delivery_path,
                               kMetadataDomain);
    (void)metadata_store_->set(entry.entry_id,
                               "ui.workbench.collaboration.created_at_ms",
                               entry.created_at_ms,
                               kMetadataDomain);
}

void WorkbenchCollaborationController::sync_summary_locked(std::string_view last_thread_id,
                                                           WorkbenchReviewState last_review_state) {
    if (!options_.mirror_state_to_metadata && !options_.mirror_state_to_lifecycle) {
        return;
    }

    WorkbenchCollaborationSnapshot snapshot;
    snapshot.workspace_key = options_.workspace_key;
    snapshot.threads = sort_threads(threads_);
    snapshot.entries = sort_entries(entries_, entry_order_);
    const auto summary = summarize_workbench_collaboration(snapshot);

    if (options_.mirror_state_to_metadata && metadata_store_ != nullptr) {
        const auto anchor = metadata_anchor_locked();
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.controller_id",
                                   id_.to_string(),
                                   kMetadataDomain);
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.workspace_key",
                                   options_.workspace_key,
                                   kMetadataDomain);
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.thread_count",
                                   summary.thread_count,
                                   kMetadataDomain);
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.open_thread_count",
                                   summary.open_thread_count,
                                   kMetadataDomain);
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.pending_review_count",
                                   summary.pending_review_count,
                                   kMetadataDomain);
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.changes_requested_count",
                                   summary.changes_requested_count,
                                   kMetadataDomain);
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.approved_count",
                                   summary.approved_count,
                                   kMetadataDomain);
        (void)metadata_store_->set(anchor,
                                   "ui.workbench.collaboration.entry_count",
                                   summary.entry_count,
                                   kMetadataDomain);
        if (!last_thread_id.empty()) {
            (void)metadata_store_->set(anchor,
                                       "ui.workbench.collaboration.last_thread_id",
                                       std::string(last_thread_id),
                                       kMetadataDomain);
            (void)metadata_store_->set(anchor,
                                       "ui.workbench.collaboration.last_review_state",
                                       review_state_name(last_review_state),
                                       kMetadataDomain);
        }
    }

    note_lifecycle_fact_locked("ui.workbench.collaboration.thread_count",
                               std::to_string(summary.thread_count));
    note_lifecycle_fact_locked("ui.workbench.collaboration.pending_review_count",
                               std::to_string(summary.pending_review_count));
    note_lifecycle_fact_locked("ui.workbench.collaboration.entry_count",
                               std::to_string(summary.entry_count));
    if (!last_thread_id.empty()) {
        note_lifecycle_fact_locked("ui.workbench.collaboration.last_thread_id",
                                   std::string(last_thread_id));
        note_lifecycle_fact_locked("ui.workbench.collaboration.last_review_state",
                                   review_state_name(last_review_state));
    }
}

void WorkbenchCollaborationController::sync_existing_state_locked() {
    for (const auto& [thread_id, thread] : threads_) {
        (void)thread_id;
        sync_thread_locked(thread);
    }
    for (const auto& [entry_id, entry] : entries_) {
        (void)entry_id;
        sync_entry_locked(entry);
    }
    sync_summary_locked();
}

void WorkbenchCollaborationController::note_lifecycle_fact_locked(std::string_view key,
                                                                  std::string_view value) const {
    if (options_.mirror_state_to_lifecycle && lifecycle_ != nullptr) {
        lifecycle_->set_session_fact(key, value);
    }
}

i64 WorkbenchCollaborationController::now_ms() {
    return collaboration_now_ms();
}

} // namespace hola::ui
