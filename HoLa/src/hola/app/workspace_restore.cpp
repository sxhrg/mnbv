#include "hola/app/workspace_restore.h"

#include "hola/animation/production_session.h"
#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/lifecycle_bridge.h"
#include "hola/core/logger.h"
#include "hola/core/path_utils.h"
#include "hola/ide/command_palette.h"
#include "hola/ide/editor_session_bridge.h"
#include "hola/notebook/notebook_session_bridge.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hola::app {

namespace {

constexpr std::string_view kDomain = "app.workspace_restore";
constexpr std::string_view kDefaultPreferredSurface = "hola.workbench";

struct RestoreCandidate {
    std::string path;
    bool from_recovery = false;
};

struct RestoreAttemptFailure {
    RestoreCandidate candidate;
    Status status;
};

struct EditorRestoreMetadata {
    ide::DocumentType document_type = ide::DocumentType::PlainText;
    std::string language;
};

struct OrderedRestoreEntry {
    const core::SessionWorkspaceEntry* entry = nullptr;
    size_t original_index = 0;
};

bool is_recovery_candidate_preferred(const core::SessionRestorePlan& plan,
                                     const WorkspaceRestorePolicy& policy,
                                     const core::SessionWorkspaceEntry& entry) {
    if (!policy.allow_recovery) {
        return false;
    }
    if (policy.prefer_recovery) {
        return true;
    }
    if (plan.previous_session_unclean) {
        return true;
    }
    return entry.modified;
}

RestoredWorkspaceKind classify_workspace_entry(const core::SessionWorkspaceEntry& entry) {
    if (entry.kind == "project") {
        return RestoredWorkspaceKind::Project;
    }
    if (entry.kind == "notebook" || entry.module == "notebook" || entry.surface == "hola.notebook") {
        return RestoredWorkspaceKind::Notebook;
    }
    if (entry.kind == "editor" || entry.module == "ide" || entry.surface == "hola.ide") {
        return RestoredWorkspaceKind::Editor;
    }
    if (entry.kind == "animation_document" ||
        entry.module == "animation" ||
        entry.surface == "hola.animation") {
        return RestoredWorkspaceKind::Animation;
    }
    if (entry.module == "app" || entry.surface == "hola.app") {
        return RestoredWorkspaceKind::Project;
    }
    return RestoredWorkspaceKind::Unknown;
}

std::string default_surface_for_kind(RestoredWorkspaceKind kind) {
    switch (kind) {
        case RestoredWorkspaceKind::Notebook:
            return "hola.notebook";
        case RestoredWorkspaceKind::Editor:
            return "hola.ide";
        case RestoredWorkspaceKind::Animation:
            return "hola.animation";
        case RestoredWorkspaceKind::Project:
            return "hola.app";
        default:
            return "hola.app";
    }
}

std::string bool_text(bool value) {
    return value ? "true" : "false";
}

bool is_generic_restore_surface(std::string_view surface) {
    return surface.empty() ||
           surface == "hola.app" ||
           surface == "hola.workbench" ||
           surface == "hola.headless";
}

std::string join_failure_messages(const std::vector<RestoreAttemptFailure>& failures) {
    std::ostringstream stream;
    for (size_t i = 0; i < failures.size(); ++i) {
        if (i > 0u) {
            stream << "; ";
        }
        stream << (failures[i].candidate.from_recovery ? "recovery" : "primary")
               << " [" << failures[i].candidate.path << "]: "
               << failures[i].status.to_string();
    }
    return stream.str();
}

void append_issue(std::vector<WorkspaceRestoreIssue>& issues,
                  RestoredWorkspaceKind kind,
                  const core::SessionWorkspaceEntry& entry,
                  std::string_view reason,
                  std::string_view attempted_path = {},
                  bool skipped = false) {
    WorkspaceRestoreIssue issue;
    issue.kind = kind;
    issue.binding_key = entry.binding_key;
    issue.module = entry.module;
    issue.surface = entry.surface;
    issue.primary_path = entry.primary_path;
    issue.recovery_path = entry.recovery_path;
    issue.attempted_path = std::string(attempted_path);
    issue.reason = std::string(reason);
    issue.skipped = skipped;
    issues.push_back(std::move(issue));
}

void note_component_state(core::LifecycleBridge& bridge,
                          core::ModuleAssemblyState state,
                          std::string_view detail) {
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = "app.workspace_restore";
    descriptor.module = "app";
    descriptor.component = "workspace_restore";
    descriptor.required = false;

    if (const auto result = bridge.set_component_state(descriptor, state, detail); !result.ok()) {
        HOLA_WARN("Workspace restore component state sync failed: %s",
                  result.error().to_string().c_str());
    }
}

void update_restore_facts(core::LifecycleKernel& lifecycle,
                          const WorkspaceRestorePolicy& policy,
                          const core::SessionRestorePlan& plan,
                          const WorkspaceRestoreSummary& summary,
                          size_t issue_count,
                          std::string_view preferred_surface,
                          std::string_view preferred_notebook_binding_key,
                          std::string_view preferred_editor_binding_key,
                          std::string_view preferred_animation_binding_key) {
    lifecycle.set_session_fact("workspace.restore.policy.restore_previous_session",
                               bool_text(policy.restore_previous_session));
    lifecycle.set_session_fact("workspace.restore.policy.explicit_project_requested",
                               bool_text(policy.explicit_project_requested));
    lifecycle.set_session_fact("workspace.restore.policy.prefer_recovery",
                               bool_text(policy.prefer_recovery));
    lifecycle.set_session_fact("workspace.restore.policy.allow_recovery",
                               bool_text(policy.allow_recovery));
    lifecycle.set_session_fact("workspace.restore.plan.entry_count",
                               std::to_string(plan.workspace_entries.size()));
    lifecycle.set_session_fact("workspace.restore.plan.previous_session_unclean",
                               bool_text(plan.previous_session_unclean));
    lifecycle.set_session_fact("workspace.restore.plan.surface", plan.surface);
    lifecycle.set_session_fact("workspace.restore.plan.startup_path", plan.startup_path);
    lifecycle.set_session_fact("workspace.restore.plan.fallback_path", plan.fallback_path);
    lifecycle.set_session_fact("workspace.restore.plan.use_recovery",
                               bool_text(plan.use_recovery));
    lifecycle.set_session_fact("workspace.restore.restored_notebook_count",
                               std::to_string(summary.restored_notebook_count));
    lifecycle.set_session_fact("workspace.restore.restored_editor_count",
                               std::to_string(summary.restored_editor_count));
    lifecycle.set_session_fact("workspace.restore.restored_animation_count",
                               std::to_string(summary.restored_animation_count));
    lifecycle.set_session_fact("workspace.restore.deferred_count",
                               std::to_string(summary.deferred_count));
    lifecycle.set_session_fact("workspace.restore.skipped_count",
                               std::to_string(summary.skipped_count));
    lifecycle.set_session_fact("workspace.restore.failed_count",
                               std::to_string(summary.failed_count));
    lifecycle.set_session_fact("workspace.restore.removed_stale_count",
                               std::to_string(summary.removed_stale_count));
    lifecycle.set_session_fact("workspace.restore.issue_count",
                               std::to_string(issue_count));
    lifecycle.set_session_fact("workspace.restore.preferred.surface",
                               std::string(preferred_surface));
    lifecycle.set_session_fact("workspace.restore.preferred.notebook_binding_key",
                               std::string(preferred_notebook_binding_key));
    lifecycle.set_session_fact("workspace.restore.preferred.editor_binding_key",
                               std::string(preferred_editor_binding_key));
    lifecycle.set_session_fact("workspace.restore.preferred.animation_binding_key",
                               std::string(preferred_animation_binding_key));
}

std::string restore_summary_detail(const WorkspaceRestoreSummary& summary) {
    std::ostringstream detail;
    detail << "notebooks=" << summary.restored_notebook_count
           << ", editors=" << summary.restored_editor_count
           << ", animations=" << summary.restored_animation_count
           << ", deferred=" << summary.deferred_count
           << ", skipped=" << summary.skipped_count
           << ", failed=" << summary.failed_count
           << ", removed_stale=" << summary.removed_stale_count;
    return detail.str();
}

std::string restored_workspace_kind_name(RestoredWorkspaceKind kind) {
    switch (kind) {
        case RestoredWorkspaceKind::Project:
            return "project";
        case RestoredWorkspaceKind::Notebook:
            return "notebook";
        case RestoredWorkspaceKind::Editor:
            return "editor";
        case RestoredWorkspaceKind::Animation:
            return "animation";
        default:
            return "unknown";
    }
}

std::string restore_fact_prefix(std::string_view kind,
                                std::string_view binding_key,
                                const StableId& entry_id) {
    std::string prefix = "workspace.restore.entries.";
    if (!binding_key.empty()) {
        prefix += binding_key;
        return prefix;
    }

    prefix += kind.empty() ? "workspace" : std::string(kind);
    if (!entry_id.is_nil()) {
        prefix += '.';
        prefix += entry_id.to_string();
    }
    return prefix;
}

void clear_restore_issue_facts(core::LifecycleKernel& lifecycle) {
    std::vector<std::string> stale_keys;
    for (const auto& fact : lifecycle.session().facts) {
        if (fact.key.rfind("workspace.restore.issues.", 0) == 0) {
            stale_keys.push_back(fact.key);
        }
    }

    for (const auto& key : stale_keys) {
        lifecycle.clear_session_fact(key);
    }
}

void clear_restore_entry_facts(core::LifecycleKernel& lifecycle) {
    std::vector<std::string> stale_keys;
    for (const auto& fact : lifecycle.session().facts) {
        if (fact.key.rfind("workspace.restore.entries.", 0) == 0) {
            stale_keys.push_back(fact.key);
        }
    }

    for (const auto& key : stale_keys) {
        lifecycle.clear_session_fact(key);
    }
}

void clear_restore_preference_facts(core::LifecycleKernel& lifecycle) {
    std::vector<std::string> stale_keys;
    for (const auto& fact : lifecycle.session().facts) {
        if (fact.key.rfind("workspace.restore.preferred.", 0) == 0) {
            stale_keys.push_back(fact.key);
        }
    }

    for (const auto& key : stale_keys) {
        lifecycle.clear_session_fact(key);
    }
}

void clear_restore_runtime_facts(core::LifecycleKernel& lifecycle) {
    std::vector<std::string> stale_keys;
    for (const auto& fact : lifecycle.session().facts) {
        if (fact.key.rfind("workspace.restore.", 0) == 0) {
            stale_keys.push_back(fact.key);
        }
    }

    for (const auto& key : stale_keys) {
        lifecycle.clear_session_fact(key);
    }
}

void sync_restore_issue_facts(core::LifecycleKernel& lifecycle,
                              const std::vector<WorkspaceRestoreIssue>& issues) {
    clear_restore_issue_facts(lifecycle);

    for (size_t index = 0; index < issues.size(); ++index) {
        const auto& issue = issues[index];
        const std::string prefix = "workspace.restore.issues." + std::to_string(index);
        lifecycle.set_session_fact(prefix + ".kind",
                                   restored_workspace_kind_name(issue.kind));
        lifecycle.set_session_fact(prefix + ".binding_key", issue.binding_key);
        lifecycle.set_session_fact(prefix + ".module", issue.module);
        lifecycle.set_session_fact(prefix + ".surface", issue.surface);
        lifecycle.set_session_fact(prefix + ".primary_path", issue.primary_path);
        lifecycle.set_session_fact(prefix + ".recovery_path", issue.recovery_path);
        lifecycle.set_session_fact(prefix + ".attempted_path", issue.attempted_path);
        lifecycle.set_session_fact(prefix + ".reason", issue.reason);
        lifecycle.set_session_fact(prefix + ".skipped", bool_text(issue.skipped));
    }
}

void sync_deferred_restore_entry_facts(
    core::LifecycleKernel& lifecycle,
    const std::vector<DeferredWorkspaceRestore>& deferred_entries) {
    for (const auto& deferred : deferred_entries) {
        const auto& entry = deferred.source_entry;
        const std::string prefix = restore_fact_prefix(entry.kind,
                                                       entry.binding_key,
                                                       entry.entry_id);
        lifecycle.set_session_fact(prefix + ".state", "deferred");
        lifecycle.set_session_fact(prefix + ".kind",
                                   entry.kind.empty()
                                       ? restored_workspace_kind_name(deferred.kind)
                                       : entry.kind);
        lifecycle.set_session_fact(prefix + ".module", entry.module);
        lifecycle.set_session_fact(prefix + ".surface",
                                   deferred.surface.empty()
                                       ? entry.surface
                                       : deferred.surface);
        lifecycle.set_session_fact(prefix + ".binding_key", entry.binding_key);
        lifecycle.set_session_fact(prefix + ".display_name", entry.display_name);
        lifecycle.set_session_fact(prefix + ".primary_path", entry.primary_path);
        lifecycle.set_session_fact(prefix + ".recovery_path", entry.recovery_path);
        lifecycle.set_session_fact(prefix + ".modified", bool_text(entry.modified));
        lifecycle.set_session_fact(prefix + ".restore_on_launch",
                                   bool_text(entry.restore_on_launch));
    }
}

Result<void> remove_workspace_entry_best_effort(core::LifecycleKernel& lifecycle,
                                                const core::SessionWorkspaceEntry& entry) {
    Result<void> result;
    if (!entry.binding_key.empty()) {
        result = lifecycle.remove_workspace_entry(entry.binding_key);
    } else if (!entry.entry_id.is_nil()) {
        result = lifecycle.remove_workspace_entry(entry.entry_id);
    } else {
        return {};
    }

    if (!result.ok() && result.error().code() != StatusCode::NotFound) {
        return result.error();
    }
    return {};
}

std::optional<core::SessionWorkspaceEntry> find_workspace_entry(
    const core::LifecycleKernel& lifecycle,
    std::string_view binding_key,
    const StableId& entry_id) {
    if (!binding_key.empty()) {
        return lifecycle.workspace_entry(binding_key);
    }

    if (entry_id.is_nil()) {
        return std::nullopt;
    }

    const auto& workspace_entries = lifecycle.session().workspace_entries;
    const auto it = std::find_if(workspace_entries.begin(),
                                 workspace_entries.end(),
                                 [&](const core::SessionWorkspaceEntry& entry) {
                                     return entry.entry_id == entry_id;
                                 });
    if (it == workspace_entries.end()) {
        return std::nullopt;
    }

    return *it;
}

Result<void> refresh_source_entry_from_lifecycle(core::LifecycleKernel& lifecycle,
                                                 std::string_view binding_key,
                                                 const StableId& entry_id,
                                                 core::SessionWorkspaceEntry& source_entry) {
    const auto entry = find_workspace_entry(lifecycle, binding_key, entry_id);
    if (!entry.has_value()) {
        return Status::not_found("restored workspace entry is unavailable after lifecycle sync",
                                 std::string(kDomain));
    }

    source_entry = *entry;
    return {};
}

void append_candidate_if_file(std::vector<RestoreCandidate>& candidates,
                              std::string_view path_text,
                              bool from_recovery) {
    if (path_text.empty() || !path::is_file(path_text)) {
        return;
    }

    const std::string normalized = path::normalize(path_text);
    const auto existing = std::find_if(candidates.begin(), candidates.end(),
        [&](const RestoreCandidate& candidate) {
            return candidate.path == normalized;
        });
    if (existing == candidates.end()) {
        candidates.push_back({normalized, from_recovery});
    }
}

std::vector<RestoreCandidate> build_candidates(const core::SessionRestorePlan& plan,
                                               const WorkspaceRestorePolicy& policy,
                                               const core::SessionWorkspaceEntry& entry) {
    std::vector<RestoreCandidate> candidates;
    const bool prefer_recovery = is_recovery_candidate_preferred(plan, policy, entry);
    if (prefer_recovery) {
        if (policy.allow_recovery) {
            append_candidate_if_file(candidates, entry.recovery_path, true);
        }
        append_candidate_if_file(candidates, entry.primary_path, false);
    } else {
        append_candidate_if_file(candidates, entry.primary_path, false);
        if (policy.allow_recovery) {
            append_candidate_if_file(candidates, entry.recovery_path, true);
        }
    }
    return candidates;
}

std::vector<OrderedRestoreEntry> ordered_restore_entries(
    const std::vector<core::SessionWorkspaceEntry>& entries) {
    std::vector<OrderedRestoreEntry> ordered;
    ordered.reserve(entries.size());
    for (size_t index = 0; index < entries.size(); ++index) {
        ordered.push_back({&entries[index], index});
    }

    std::stable_sort(ordered.begin(), ordered.end(),
        [](const OrderedRestoreEntry& lhs, const OrderedRestoreEntry& rhs) {
            const i64 lhs_touch = lhs.entry == nullptr ? 0 : lhs.entry->last_touched_at;
            const i64 rhs_touch = rhs.entry == nullptr ? 0 : rhs.entry->last_touched_at;
            if (lhs_touch != rhs_touch) {
                return lhs_touch > rhs_touch;
            }
            return lhs.original_index < rhs.original_index;
        });
    return ordered;
}

EditorRestoreMetadata parse_editor_metadata(std::string_view json_text) {
    EditorRestoreMetadata metadata;
    if (json_text.empty()) {
        return metadata;
    }

    JsonReader reader(json_text);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return metadata;
    }

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd ||
            token == JsonReader::Token::End ||
            token == JsonReader::Token::Error) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            break;
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "document_type" && value_token == JsonReader::Token::String) {
            const std::string value(reader.string_value());
            if (value == "script") {
                metadata.document_type = ide::DocumentType::Script;
            } else if (value == "notebook") {
                metadata.document_type = ide::DocumentType::Notebook;
            } else if (value == "rich_text") {
                metadata.document_type = ide::DocumentType::RichText;
            } else if (value == "config") {
                metadata.document_type = ide::DocumentType::Config;
            } else if (value == "binary") {
                metadata.document_type = ide::DocumentType::Binary;
            } else {
                metadata.document_type = ide::DocumentType::PlainText;
            }
        } else if (key == "language" && value_token == JsonReader::Token::String) {
            metadata.language = std::string(reader.string_value());
        } else if (value_token == JsonReader::Token::ObjectBegin ||
                   value_token == JsonReader::Token::ArrayBegin) {
            (void)reader.skip_value();
        }
    }
    return metadata;
}

Result<notebook::NotebookSession> load_notebook_recovery_snapshot(std::string_view recovery_path) {
    const auto text = io::read_text_file(recovery_path);
    if (!text.ok()) {
        return text.error();
    }

    JsonReader reader(text.value());
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Notebook recovery snapshot must be a JSON object",
                                   std::string(kDomain));
    }

    auto session = notebook::NotebookSession::deserialize(reader);
    if (!session.ok()) {
        return session.error();
    }

    session.value().set_state(notebook::SessionState::Ready);
    return session;
}

Result<ide::Editor> load_editor_recovery_snapshot(std::string_view recovery_path) {
    const auto text = io::read_text_file(recovery_path);
    if (!text.ok()) {
        return text.error();
    }

    JsonReader reader(text.value());
    auto editor = ide::Editor::deserialize(reader);
    if (!editor.ok()) {
        return editor.error();
    }
    return editor;
}

Result<ide::Editor> load_editor_primary_file(const core::SessionWorkspaceEntry& entry) {
    const auto metadata = parse_editor_metadata(entry.metadata_json);
    ide::Editor editor(metadata.document_type, entry.primary_path);
    HOLA_TRY(editor.load(entry.primary_path));
    if (!metadata.language.empty()) {
        editor.document().set_language(metadata.language);
    }
    return editor;
}

Result<std::unique_ptr<animation::AnimationDocument>> load_animation_document_file(
    std::string_view path) {
    auto document = std::make_unique<animation::AnimationDocument>();
    HOLA_TRY(document->load_from_json(path));
    return document;
}

std::string resolved_surface(const core::SessionWorkspaceEntry& entry,
                             RestoredWorkspaceKind kind) {
    return entry.surface.empty() ? default_surface_for_kind(kind) : entry.surface;
}

template <typename RestoredWorkspace>
std::string_view resolved_binding_key(const RestoredWorkspace& restored) {
    return restored.binding_key.empty()
        ? std::string_view(restored.source_entry.binding_key)
        : std::string_view(restored.binding_key);
}

template <typename RestoredWorkspace>
bool has_restored_workspace_binding(const std::vector<RestoredWorkspace>& restored_workspaces,
                                    std::string_view binding_key) {
    if (binding_key.empty()) {
        return false;
    }

    return std::any_of(restored_workspaces.begin(),
                       restored_workspaces.end(),
                       [&](const RestoredWorkspace& restored) {
                           return resolved_binding_key(restored) == binding_key;
                       });
}

template <typename RestoredWorkspace>
WorkspaceRestoreActivationTarget resolve_activation_target(
    const core::LifecycleKernel* lifecycle,
    const std::vector<RestoredWorkspace>& restored_workspaces,
    std::string_view binding_fact_key,
    std::string_view panel_host_fact_key,
    std::string_view fallback_binding_key,
    std::string_view fallback_panel_host) {
    if (lifecycle == nullptr) {
        return WorkspaceRestoreActivationTarget{
            .binding_key = std::string(fallback_binding_key),
            .panel_host = fallback_binding_key.empty() ? std::string() : std::string(fallback_panel_host),
            .from_persisted_context = false,
        };
    }

    const std::string persisted_binding_key = lifecycle->session_fact(binding_fact_key);
    const std::string persisted_panel_host = lifecycle->session_fact(panel_host_fact_key);
    if (has_restored_workspace_binding(restored_workspaces, persisted_binding_key)) {
        return WorkspaceRestoreActivationTarget{
            .binding_key = persisted_binding_key,
            .panel_host = persisted_panel_host.empty()
                ? std::string(fallback_panel_host)
                : persisted_panel_host,
            .from_persisted_context = true,
        };
    }

    return WorkspaceRestoreActivationTarget{
        .binding_key = std::string(fallback_binding_key),
        .panel_host = fallback_binding_key.empty() ? std::string() : std::string(fallback_panel_host),
        .from_persisted_context = false,
    };
}

void update_preferred_binding_key(std::string_view preferred_surface,
                                  std::string_view restored_surface,
                                  std::string_view binding_key,
                                  bool& already_matches_surface,
                                  std::string& preferred_binding_key) {
    if (binding_key.empty()) {
        return;
    }

    const bool matches_surface =
        !preferred_surface.empty() && restored_surface == preferred_surface;
    if (preferred_binding_key.empty()) {
        preferred_binding_key = std::string(binding_key);
        already_matches_surface = matches_surface;
        return;
    }

    if (matches_surface && !already_matches_surface) {
        preferred_binding_key = std::string(binding_key);
        already_matches_surface = true;
    }
}

animation::AnimationWorkspaceBindingContext make_animation_workspace_context(
    const core::SessionWorkspaceEntry& entry) {
    animation::AnimationWorkspaceBindingContext context;
    context.binding_key = entry.binding_key;
    context.surface = resolved_surface(entry, RestoredWorkspaceKind::Animation);
    context.kind = entry.kind.empty() ? "animation_document" : entry.kind;
    context.primary_path = entry.primary_path;
    context.recovery_path = entry.recovery_path;
    context.display_name = entry.display_name;
    context.modified = entry.modified;
    context.restore_on_launch = entry.restore_on_launch;
    return context;
}

animation::AnimationWorkspaceBindingContext make_animation_runtime_sync_context(
    const RestoredAnimationWorkspace& restored) {
    auto context = make_animation_workspace_context(restored.source_entry);
    if (restored.restored_from_recovery) {
        context.recovery_path.clear();
    }
    return context;
}

Result<RestoredNotebookWorkspace> restore_notebook_entry(
    const core::SessionWorkspaceEntry& entry,
    const std::vector<RestoreCandidate>& candidates,
    core::LifecycleKernel& lifecycle,
    std::vector<RestoreAttemptFailure>& failures) {
    for (const auto& candidate : candidates) {
        Result<notebook::NotebookSession> session = candidate.from_recovery
            ? load_notebook_recovery_snapshot(candidate.path)
            : notebook::NotebookSession::load_from_file(candidate.path);
        if (!session.ok()) {
            failures.push_back({candidate, session.error()});
            continue;
        }

        if (entry.binding_key.empty() && !entry.entry_id.is_nil()) {
            const auto remove_result = remove_workspace_entry_best_effort(lifecycle, entry);
            if (!remove_result.ok()) {
                failures.push_back({candidate, remove_result.error()});
                continue;
            }
        }

        notebook::NotebookSessionBridge bridge(&session.value(), &lifecycle);
        const std::string surface = resolved_surface(entry, RestoredWorkspaceKind::Notebook);
        const auto sync = bridge.sync_workspace_entry(entry.binding_key, surface);
        if (!sync.ok()) {
            failures.push_back({candidate, sync.error()});
            continue;
        }
        const auto view = bridge.describe_workspace_entry(entry.binding_key, surface);
        const auto fact_sync = bridge.sync_session_facts(
            notebook::notebook_workspace_restore_fact_prefix(view.binding_key, view.entry_id),
            view.binding_key,
            view.surface);
        if (!fact_sync.ok()) {
            failures.push_back({candidate, fact_sync.error()});
            continue;
        }

        RestoredNotebookWorkspace restored;
        restored.source_entry = entry;
        restored.binding_key = view.binding_key;
        restored.surface = view.surface;
        restored.session = std::move(session.value());
        restored.restored_from_recovery = candidate.from_recovery;
        HOLA_TRY(refresh_source_entry_from_lifecycle(lifecycle,
                                                    view.binding_key,
                                                    view.entry_id,
                                                    restored.source_entry));
        return restored;
    }

    return Status::not_found("No viable notebook restore source", std::string(kDomain));
}

Result<RestoredEditorWorkspace> restore_editor_entry(
    const core::SessionWorkspaceEntry& entry,
    const std::vector<RestoreCandidate>& candidates,
    core::LifecycleKernel& lifecycle,
    std::vector<RestoreAttemptFailure>& failures) {
    for (const auto& candidate : candidates) {
        Result<ide::Editor> editor = candidate.from_recovery
            ? load_editor_recovery_snapshot(candidate.path)
            : load_editor_primary_file(entry);
        if (!editor.ok()) {
            failures.push_back({candidate, editor.error()});
            continue;
        }

        if (entry.binding_key.empty() && !entry.entry_id.is_nil()) {
            const auto remove_result = remove_workspace_entry_best_effort(lifecycle, entry);
            if (!remove_result.ok()) {
                failures.push_back({candidate, remove_result.error()});
                continue;
            }
        }

        ide::EditorSessionBridge bridge(&editor.value(), &lifecycle);
        const std::string surface = resolved_surface(entry, RestoredWorkspaceKind::Editor);
        const auto sync = bridge.sync_workspace_entry(entry.binding_key, surface);
        if (!sync.ok()) {
            failures.push_back({candidate, sync.error()});
            continue;
        }
        const auto view = bridge.describe_workspace_entry(entry.binding_key, surface);
        const auto fact_sync = bridge.sync_session_facts(
            restore_fact_prefix("editor", view.binding_key, view.entry_id));
        if (!fact_sync.ok()) {
            failures.push_back({candidate, fact_sync.error()});
            continue;
        }

        RestoredEditorWorkspace restored;
        restored.source_entry = entry;
        restored.binding_key = view.binding_key;
        restored.surface = view.surface;
        restored.editor = std::move(editor.value());
        restored.restored_from_recovery = candidate.from_recovery;
        HOLA_TRY(refresh_source_entry_from_lifecycle(lifecycle,
                                                    view.binding_key,
                                                    view.entry_id,
                                                    restored.source_entry));
        return restored;
    }

    return Status::not_found("No viable editor restore source", std::string(kDomain));
}

Result<RestoredAnimationWorkspace> restore_animation_entry(
    const core::SessionWorkspaceEntry& entry,
    const std::vector<RestoreCandidate>& candidates,
    core::LifecycleKernel& lifecycle,
    std::vector<RestoreAttemptFailure>& failures) {
    for (const auto& candidate : candidates) {
        auto document = load_animation_document_file(candidate.path);
        if (!document.ok()) {
            failures.push_back({candidate, document.error()});
            continue;
        }

        if (entry.binding_key.empty() && !entry.entry_id.is_nil()) {
            const auto remove_result = remove_workspace_entry_best_effort(lifecycle, entry);
            if (!remove_result.ok()) {
                failures.push_back({candidate, remove_result.error()});
                continue;
            }
        }

        auto session = std::make_unique<animation::AnimationProductionSession>(
            document.value().get(),
            &lifecycle);
        const auto context = make_animation_workspace_context(entry);
        const auto sync = session->sync_workspace_entry(context);
        if (!sync.ok()) {
            failures.push_back({candidate, sync.error()});
            continue;
        }

        const auto view = session->describe_workspace_entry(context);
        const auto fact_sync = session->sync_session_facts(
            restore_fact_prefix("animation", view.binding_key, view.entry_id),
            context);
        if (!fact_sync.ok()) {
            failures.push_back({candidate, fact_sync.error()});
            continue;
        }

        RestoredAnimationWorkspace restored;
        restored.source_entry = entry;
        restored.binding_key = view.binding_key;
        restored.surface = view.surface;
        restored.document = std::move(document.value());
        restored.session = std::move(session);
        restored.restored_from_recovery = candidate.from_recovery;
        HOLA_TRY(refresh_source_entry_from_lifecycle(lifecycle,
                                                    view.binding_key,
                                                    view.entry_id,
                                                    restored.source_entry));
        return restored;
    }

    return Status::not_found("No viable animation restore source", std::string(kDomain));
}

} // namespace

app::AnimationWorkspaceContextHost::TargetEntry* AnimationWorkspaceContextHost::find_animation(
    std::string_view binding_key) {
    const auto it = std::find_if(targets_.begin(), targets_.end(),
        [&](const TargetEntry& entry) {
            return entry.binding_key == binding_key;
        });
    return it == targets_.end() ? nullptr : &(*it);
}

const app::AnimationWorkspaceContextHost::TargetEntry*
AnimationWorkspaceContextHost::find_animation(std::string_view binding_key) const {
    const auto it = std::find_if(targets_.begin(), targets_.end(),
        [&](const TargetEntry& entry) {
            return entry.binding_key == binding_key;
        });
    return it == targets_.end() ? nullptr : &(*it);
}

void AnimationWorkspaceContextHost::clear_active_context() {
    active_binding_key_.clear();
    active_panel_host_.clear();
}

Result<void> AnimationWorkspaceContextHost::attach_animation(
    std::string_view binding_key,
    animation::AnimationDocument* document,
    animation::AnimationProductionSession* session) {
    if (binding_key.empty()) {
        return Status::invalid_argument("animation binding key is empty", std::string(kDomain));
    }
    if (document == nullptr) {
        return Status::failed_precondition("animation document is unavailable", std::string(kDomain));
    }
    if (session == nullptr) {
        return Status::failed_precondition("animation session is unavailable", std::string(kDomain));
    }

    if (auto* existing = find_animation(binding_key); existing != nullptr) {
        existing->document = document;
        existing->session = session;
        return {};
    }

    TargetEntry entry;
    entry.binding_key = std::string(binding_key);
    entry.document = document;
    entry.session = session;
    targets_.push_back(std::move(entry));
    return {};
}

Result<void> AnimationWorkspaceContextHost::take_over_panel(std::string_view binding_key,
                                                            std::string_view panel_host) {
    if (binding_key.empty()) {
        return Status::invalid_argument("animation binding key is empty", std::string(kDomain));
    }
    if (panel_host.empty()) {
        return Status::invalid_argument("animation panel host is empty", std::string(kDomain));
    }
    if (find_animation(binding_key) == nullptr) {
        return Status::not_found("animation binding key is not attached: " + std::string(binding_key),
                                 std::string(kDomain));
    }

    active_binding_key_ = std::string(binding_key);
    active_panel_host_ = std::string(panel_host);
    return {};
}

Result<void> AnimationWorkspaceContextHost::remove_animation(std::string_view binding_key) {
    const auto before = targets_.size();
    targets_.erase(
        std::remove_if(targets_.begin(), targets_.end(),
            [&](const TargetEntry& entry) {
                return entry.binding_key == binding_key;
            }),
        targets_.end());
    if (targets_.size() == before) {
        return Status::not_found("animation binding key is not attached: " + std::string(binding_key),
                                 std::string(kDomain));
    }

    if (active_binding_key_ == binding_key) {
        clear_active_context();
    }
    return {};
}

animation::AnimationDocument* AnimationWorkspaceContextHost::current_document() {
    const auto* self = std::as_const(*this).current_document();
    return const_cast<animation::AnimationDocument*>(self);
}

const animation::AnimationDocument* AnimationWorkspaceContextHost::current_document() const {
    if (active_binding_key_.empty()) {
        return nullptr;
    }
    const auto* entry = find_animation(active_binding_key_);
    return entry == nullptr ? nullptr : entry->document;
}

animation::AnimationProductionSession* AnimationWorkspaceContextHost::current_session() {
    const auto* self = std::as_const(*this).current_session();
    return const_cast<animation::AnimationProductionSession*>(self);
}

const animation::AnimationProductionSession* AnimationWorkspaceContextHost::current_session() const {
    if (active_binding_key_.empty()) {
        return nullptr;
    }
    const auto* entry = find_animation(active_binding_key_);
    return entry == nullptr ? nullptr : entry->session;
}

Result<WorkspaceRestoreSummary> WorkspaceRestoreCatalog::restore(
    const core::SessionRestorePlan& plan,
    const WorkspaceRestorePolicy& policy,
    core::LifecycleKernel& lifecycle) {
    clear();
    preferred_surface_ = plan.surface;
    const std::string requested_surface = preferred_surface_;
    clear_restore_entry_facts(lifecycle);
    clear_restore_issue_facts(lifecycle);
    clear_restore_preference_facts(lifecycle);

    WorkspaceRestoreSummary summary;
    core::LifecycleBridge bridge(&lifecycle);
    core::LifecycleStageScope stage_scope(&lifecycle,
                                          core::BootStage::SessionRestore,
                                          "restoring workspace catalog");
    note_component_state(bridge, core::ModuleAssemblyState::Starting, "restoring workspace catalog");
    bool preferred_notebook_matches_surface = false;
    bool preferred_editor_matches_surface = false;
    bool preferred_animation_matches_surface = false;
    bool restored_requested_surface = false;
    std::string first_restored_surface;
    bool restored_multiple_surfaces = false;
    auto note_restored_surface = [&](std::string_view surface) {
        if (surface.empty()) {
            return;
        }
        if (first_restored_surface.empty()) {
            first_restored_surface = std::string(surface);
            return;
        }
        if (first_restored_surface != surface) {
            restored_multiple_surfaces = true;
        }
    };

    for (const auto& ordered_entry : ordered_restore_entries(plan.workspace_entries)) {
        const auto& entry = *ordered_entry.entry;
        const RestoredWorkspaceKind kind = classify_workspace_entry(entry);
        const bool supported_kind =
            kind == RestoredWorkspaceKind::Notebook ||
            kind == RestoredWorkspaceKind::Editor ||
            kind == RestoredWorkspaceKind::Animation;

        if (!policy.restore_previous_session) {
            if (supported_kind) {
                if (policy.explicit_project_requested) {
                    ++summary.skipped_count;
                    append_issue(issues_,
                                 kind,
                                 entry,
                                 "workspace restore deferred for explicit startup project",
                                 {},
                                 true);
                } else {
                    const auto remove_result = remove_workspace_entry_best_effort(lifecycle, entry);
                    if (!remove_result.ok()) {
                        ++summary.failed_count;
                        append_issue(issues_,
                                     kind,
                                     entry,
                                     remove_result.error().to_string(),
                                     {},
                                     true);
                    } else {
                        ++summary.skipped_count;
                        append_issue(issues_,
                                     kind,
                                     entry,
                                     "workspace restore disabled by policy",
                                     {},
                                     true);
                    }
                }
            }
            continue;
        }

        if (!entry.restore_on_launch) {
            if (supported_kind) {
                const auto remove_result = remove_workspace_entry_best_effort(lifecycle, entry);
                if (!remove_result.ok()) {
                    ++summary.failed_count;
                    append_issue(issues_,
                                 kind,
                                 entry,
                                 remove_result.error().to_string(),
                                 {},
                                 true);
                } else {
                    ++summary.skipped_count;
                    append_issue(issues_,
                                 kind,
                                 entry,
                                 "workspace entry is marked do-not-restore",
                                 {},
                                 true);
                }
            } else {
                ++summary.skipped_count;
                append_issue(issues_,
                             kind,
                             entry,
                             "workspace entry is marked do-not-restore",
                             {},
                             true);
            }
            continue;
        }

        if (kind == RestoredWorkspaceKind::Project) {
            ++summary.skipped_count;
            append_issue(issues_,
                         kind,
                         entry,
                         "project restore is handled by the application startup path",
                         {},
                         true);
            continue;
        }

        if (!supported_kind) {
            DeferredWorkspaceRestore deferred;
            deferred.kind = kind;
            deferred.source_entry = entry;
            deferred.surface = resolved_surface(entry, kind);
            deferred_entries_.push_back(std::move(deferred));
            ++summary.deferred_count;
            continue;
        }

        const auto candidates = build_candidates(plan, policy, entry);
        if (candidates.empty()) {
            const auto remove_result = remove_workspace_entry_best_effort(lifecycle, entry);
            if (!remove_result.ok()) {
                ++summary.failed_count;
                append_issue(issues_,
                             kind,
                             entry,
                             remove_result.error().to_string(),
                             {},
                             false);
            } else {
                ++summary.failed_count;
                ++summary.removed_stale_count;
                append_issue(issues_,
                             kind,
                             entry,
                             "no restore source exists on disk",
                             {},
                             false);
            }
            continue;
        }

        std::vector<RestoreAttemptFailure> failures;
        if (kind == RestoredWorkspaceKind::Notebook) {
            auto restored = restore_notebook_entry(entry, candidates, lifecycle, failures);
            if (restored.ok()) {
                note_restored_surface(restored.value().surface);
                restored_requested_surface =
                    restored_requested_surface || restored.value().surface == requested_surface;
                update_preferred_binding_key(preferred_surface_,
                                             restored.value().surface,
                                             resolved_binding_key(restored.value()),
                                             preferred_notebook_matches_surface,
                                             preferred_notebook_binding_key_);
                notebooks_.push_back(std::move(restored.value()));
                ++summary.restored_notebook_count;
                continue;
            }

            ++summary.failed_count;
            const std::string attempted_path = candidates.front().path;
            append_issue(issues_,
                         kind,
                         entry,
                         join_failure_messages(failures),
                         attempted_path,
                         false);
            HOLA_WARN("Notebook workspace restore failed for %s: %s",
                      entry.binding_key.c_str(),
                      issues_.back().reason.c_str());
            continue;
        }

        if (kind == RestoredWorkspaceKind::Animation) {
            auto restored = restore_animation_entry(entry, candidates, lifecycle, failures);
            if (restored.ok()) {
                note_restored_surface(restored.value().surface);
                restored_requested_surface =
                    restored_requested_surface || restored.value().surface == requested_surface;
                update_preferred_binding_key(preferred_surface_,
                                             restored.value().surface,
                                             resolved_binding_key(restored.value()),
                                             preferred_animation_matches_surface,
                                             preferred_animation_binding_key_);
                animations_.push_back(std::move(restored.value()));
                ++summary.restored_animation_count;
                continue;
            }

            ++summary.failed_count;
            const std::string attempted_path = candidates.front().path;
            append_issue(issues_,
                         kind,
                         entry,
                         join_failure_messages(failures),
                         attempted_path,
                         false);
            HOLA_WARN("Animation workspace restore failed for %s: %s",
                      entry.binding_key.c_str(),
                      issues_.back().reason.c_str());
            continue;
        }

        auto restored = restore_editor_entry(entry, candidates, lifecycle, failures);
        if (restored.ok()) {
            note_restored_surface(restored.value().surface);
            restored_requested_surface =
                restored_requested_surface || restored.value().surface == requested_surface;
            update_preferred_binding_key(preferred_surface_,
                                         restored.value().surface,
                                         resolved_binding_key(restored.value()),
                                         preferred_editor_matches_surface,
                                         preferred_editor_binding_key_);
            editors_.push_back(std::move(restored.value()));
            ++summary.restored_editor_count;
            continue;
        }

        ++summary.failed_count;
        const std::string attempted_path = candidates.front().path;
        append_issue(issues_,
                     kind,
                     entry,
                     join_failure_messages(failures),
                     attempted_path,
                     false);
        HOLA_WARN("Editor workspace restore failed for %s: %s",
                  entry.binding_key.c_str(),
                  issues_.back().reason.c_str());
    }

    const bool restored_any_workspace =
        !notebooks_.empty() || !editors_.empty() || !animations_.empty();
    if (!restored_any_workspace) {
        preferred_surface_ = std::string(kDefaultPreferredSurface);
    } else if (!restored_requested_surface &&
               !first_restored_surface.empty() &&
               !is_generic_restore_surface(requested_surface)) {
        preferred_surface_ = first_restored_surface;
    } else if (is_generic_restore_surface(requested_surface) &&
               !restored_multiple_surfaces &&
               !first_restored_surface.empty()) {
        preferred_surface_ = first_restored_surface;
    }

    sync_deferred_restore_entry_facts(lifecycle, deferred_entries_);
    sync_restore_issue_facts(lifecycle, issues_);
    update_restore_facts(lifecycle,
                         policy,
                         plan,
                         summary,
                         issues_.size(),
                         preferred_surface_,
                         preferred_notebook_binding_key_,
                         preferred_editor_binding_key_,
                         preferred_animation_binding_key_);

    const std::string detail = restore_summary_detail(summary);
    note_component_state(bridge,
                         summary.failed_count > 0
                             ? core::ModuleAssemblyState::Degraded
                             : core::ModuleAssemblyState::Ready,
                         detail);
    (void)stage_scope.finish(summary.failed_count == 0, detail);

    return summary;
}

Result<void> WorkspaceRestoreCatalog::sync_restored_runtime(core::LifecycleKernel& lifecycle) {
    for (auto& restored : notebooks_) {
        const std::string_view binding_key = resolved_binding_key(restored);
        const std::string_view surface = restored.surface.empty()
            ? std::string_view(restored.source_entry.surface)
            : std::string_view(restored.surface);

        notebook::NotebookSessionBridge bridge(&restored.session, &lifecycle);
        HOLA_TRY(bridge.sync_workspace_entry(binding_key, surface));

        const auto view = bridge.describe_workspace_entry(binding_key, surface);
        HOLA_TRY(bridge.sync_session_facts(
            notebook::notebook_workspace_restore_fact_prefix(view.binding_key, view.entry_id),
            view.binding_key,
            view.surface));

        restored.binding_key = view.binding_key;
        restored.surface = view.surface;
        HOLA_TRY(refresh_source_entry_from_lifecycle(lifecycle,
                                                    view.binding_key,
                                                    view.entry_id,
                                                    restored.source_entry));
    }

    for (auto& restored : editors_) {
        const std::string_view binding_key = resolved_binding_key(restored);
        const std::string_view surface = restored.surface.empty()
            ? std::string_view(restored.source_entry.surface)
            : std::string_view(restored.surface);

        ide::EditorSessionBridge bridge(&restored.editor, &lifecycle);
        HOLA_TRY(bridge.sync_workspace_entry(binding_key, surface));

        const auto view = bridge.describe_workspace_entry(binding_key, surface);
        HOLA_TRY(bridge.sync_session_facts(
            restore_fact_prefix("editor", view.binding_key, view.entry_id)));

        restored.binding_key = view.binding_key;
        restored.surface = view.surface;
        HOLA_TRY(refresh_source_entry_from_lifecycle(lifecycle,
                                                    view.binding_key,
                                                    view.entry_id,
                                                    restored.source_entry));
    }

    for (auto& restored : animations_) {
        if (restored.document == nullptr) {
            return Status::failed_precondition("restored animation document is unavailable",
                                               std::string(kDomain));
        }
        if (restored.session == nullptr) {
            return Status::failed_precondition("restored animation session is unavailable",
                                               std::string(kDomain));
        }

        auto context = make_animation_runtime_sync_context(restored);
        if (!restored.binding_key.empty()) {
            context.binding_key = restored.binding_key;
        }
        if (!restored.surface.empty()) {
            context.surface = restored.surface;
        }

        HOLA_TRY(restored.session->sync_workspace_entry(context));

        const auto view = restored.session->describe_workspace_entry(context);
        context.binding_key = view.binding_key;
        context.surface = view.surface;
        HOLA_TRY(restored.session->sync_session_facts(
            restore_fact_prefix("animation", view.binding_key, view.entry_id),
            context));

        restored.binding_key = view.binding_key;
        restored.surface = view.surface;
        HOLA_TRY(refresh_source_entry_from_lifecycle(lifecycle,
                                                    view.binding_key,
                                                    view.entry_id,
                                                    restored.source_entry));
    }

    for (auto& deferred : deferred_entries_) {
        const std::string_view binding_key = deferred.source_entry.binding_key;
        HOLA_TRY(refresh_source_entry_from_lifecycle(lifecycle,
                                                    binding_key,
                                                    deferred.source_entry.entry_id,
                                                    deferred.source_entry));
        if (deferred.surface.empty()) {
            deferred.surface = resolved_surface(deferred.source_entry, deferred.kind);
        }
    }

    sync_deferred_restore_entry_facts(lifecycle, deferred_entries_);
    return {};
}

Result<void> WorkspaceRestoreCatalog::import_restored_animations(
    AnimationWorkspaceContextHost& host,
    std::string_view active_binding_key,
    std::string_view panel_host) {
    for (auto& restored : animations_) {
        const std::string& binding_key = restored.binding_key.empty()
            ? restored.source_entry.binding_key
            : restored.binding_key;
        if (binding_key.empty()) {
            return Status::failed_precondition("restored animation binding key is unavailable",
                                               std::string(kDomain));
        }
        HOLA_TRY(host.attach_animation(binding_key,
                                       restored.document.get(),
                                       restored.session.get()));
    }

    std::string_view activation_binding_key = active_binding_key;
    if (activation_binding_key.empty() && !panel_host.empty()) {
        activation_binding_key = preferred_animation_binding_key_;
        if (activation_binding_key.empty()) {
            return Status::not_found("no restored animation is available to activate",
                                     std::string(kDomain));
        }
    }

    if (!activation_binding_key.empty()) {
        if (panel_host.empty()) {
            return Status::invalid_argument(
                "panel host must not be empty when activating a restored animation",
                std::string(kDomain));
        }
        HOLA_TRY(host.take_over_panel(activation_binding_key, panel_host));
    }

    return {};
}

Result<void> WorkspaceRestoreCatalog::import_restored_notebooks(
    notebook::NotebookSessionContextHost& host,
    std::string_view active_binding_key,
    std::string_view panel_host) {
    for (auto& restored : notebooks_) {
        const std::string& binding_key = restored.binding_key.empty()
            ? restored.source_entry.binding_key
            : restored.binding_key;
        if (binding_key.empty()) {
            return Status::failed_precondition("restored notebook binding key is unavailable",
                                               std::string(kDomain));
        }
        HOLA_TRY(host.attach_notebook(binding_key, &restored.session));
    }

    std::string_view activation_binding_key = active_binding_key;
    if (activation_binding_key.empty() && !panel_host.empty()) {
        activation_binding_key = preferred_notebook_binding_key_;
        if (activation_binding_key.empty()) {
            return Status::not_found("no restored notebook is available to activate",
                                     std::string(kDomain));
        }
    }

    if (!activation_binding_key.empty()) {
        if (panel_host.empty()) {
            return Status::invalid_argument(
                "panel host must not be empty when activating a restored notebook",
                std::string(kDomain));
        }
        HOLA_TRY(host.take_over_panel(activation_binding_key, panel_host));
    }

    return {};
}

Result<void> WorkspaceRestoreCatalog::import_restored_editors(
    ide::EditorCommandContextHost& host,
    std::string_view active_binding_key,
    std::string_view panel_host) {
    for (auto& restored : editors_) {
        const std::string& binding_key = restored.binding_key.empty()
            ? restored.source_entry.binding_key
            : restored.binding_key;
        if (binding_key.empty()) {
            return Status::failed_precondition("restored editor binding key is unavailable",
                                               std::string(kDomain));
        }
        HOLA_TRY(host.attach_editor(binding_key, &restored.editor));
    }

    std::string_view activation_binding_key = active_binding_key;
    if (activation_binding_key.empty() && !panel_host.empty()) {
        activation_binding_key = preferred_editor_binding_key_;
        if (activation_binding_key.empty()) {
            return Status::not_found("no restored editor is available to activate",
                                     std::string(kDomain));
        }
    }

    if (!activation_binding_key.empty()) {
        if (panel_host.empty()) {
            return Status::invalid_argument(
                "panel host must not be empty when activating a restored editor",
                std::string(kDomain));
        }
        HOLA_TRY(host.take_over_panel(activation_binding_key, panel_host));
    }

    return {};
}

Result<void> WorkspaceRestoreCatalog::discard_restored_runtime(core::LifecycleKernel& lifecycle) {
    auto remove_entry = [&](Result<void> result) -> Result<void> {
        if (result.ok() || result.error().code() == StatusCode::NotFound) {
            return {};
        }
        return result.error();
    };

    for (auto& restored : notebooks_) {
        const std::string_view binding_key = resolved_binding_key(restored);
        if (!binding_key.empty()) {
            notebook::NotebookSessionBridge bridge(&restored.session, &lifecycle);
            HOLA_TRY(remove_entry(bridge.remove_workspace_entry(binding_key)));
        } else {
            HOLA_TRY(remove_workspace_entry_best_effort(lifecycle, restored.source_entry));
        }
    }

    for (auto& restored : editors_) {
        const std::string_view binding_key = resolved_binding_key(restored);
        if (!binding_key.empty()) {
            ide::EditorSessionBridge bridge(&restored.editor, &lifecycle);
            HOLA_TRY(remove_entry(bridge.remove_workspace_entry(binding_key)));
        } else {
            HOLA_TRY(remove_workspace_entry_best_effort(lifecycle, restored.source_entry));
        }
    }

    for (auto& restored : animations_) {
        const std::string_view binding_key = resolved_binding_key(restored);
        if (restored.session != nullptr && !binding_key.empty()) {
            HOLA_TRY(remove_entry(restored.session->remove_workspace_entry(binding_key)));
        } else {
            HOLA_TRY(remove_workspace_entry_best_effort(lifecycle, restored.source_entry));
        }
    }

    for (auto& deferred : deferred_entries_) {
        HOLA_TRY(remove_workspace_entry_best_effort(lifecycle, deferred.source_entry));
    }

    clear_restore_runtime_facts(lifecycle);
    clear();
    return {};
}

WorkspaceRestoreActivationTarget WorkspaceRestoreCatalog::resolve_notebook_activation_target(
    const core::LifecycleKernel* lifecycle,
    std::string_view fallback_panel_host) const {
    return resolve_activation_target(lifecycle,
                                     notebooks_,
                                     "workspace.context.active.notebook_binding_key",
                                     "workspace.context.active.notebook_panel_host",
                                     preferred_notebook_binding_key_,
                                     fallback_panel_host);
}

WorkspaceRestoreActivationTarget WorkspaceRestoreCatalog::resolve_editor_activation_target(
    const core::LifecycleKernel* lifecycle,
    std::string_view fallback_panel_host) const {
    return resolve_activation_target(lifecycle,
                                     editors_,
                                     "workspace.context.active.editor_binding_key",
                                     "workspace.context.active.editor_panel_host",
                                     preferred_editor_binding_key_,
                                     fallback_panel_host);
}

WorkspaceRestoreActivationTarget WorkspaceRestoreCatalog::resolve_animation_activation_target(
    const core::LifecycleKernel* lifecycle,
    std::string_view fallback_panel_host) const {
    return resolve_activation_target(lifecycle,
                                     animations_,
                                     "workspace.context.active.animation_binding_key",
                                     "workspace.context.active.animation_panel_host",
                                     preferred_animation_binding_key_,
                                     fallback_panel_host);
}

void WorkspaceRestoreCatalog::clear() {
    preferred_surface_.clear();
    preferred_notebook_binding_key_.clear();
    preferred_editor_binding_key_.clear();
    preferred_animation_binding_key_.clear();
    notebooks_.clear();
    editors_.clear();
    animations_.clear();
    deferred_entries_.clear();
    issues_.clear();
}

} // namespace hola::app
