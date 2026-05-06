#include "hola/media/ingest_workflow.h"

#include "hola/core/file_io.h"
#include "hola/core/logger.h"
#include "hola/core/path_utils.h"
#include "hola/media_fmt/sha256.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <optional>
#include <unordered_set>

namespace hola::media {

namespace {

namespace fs = std::filesystem;
constexpr std::string_view kSessionFileName = "hola_ingest_session.json";
constexpr std::string_view kStaleClaimQueueNote = "volume_changed_since_claim";

struct PreviousSourceSessionLink {
    StableId session_id;
    std::string ingest_id;
};

std::string to_upper_ascii(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return out;
}

bool is_reserved_windows_device_name(std::string_view text) {
    size_t stem_end = text.find('.');
    if (stem_end == std::string_view::npos) {
        stem_end = text.size();
    }

    std::string stem = to_upper_ascii(text.substr(0, stem_end));
    while (!stem.empty() && (stem.back() == ' ' || stem.back() == '.')) {
        stem.pop_back();
    }
    if (stem.empty()) {
        return false;
    }

    static const std::unordered_set<std::string> k_reserved = {
        "CON",  "PRN",  "AUX",  "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
    };
    return k_reserved.contains(stem);
}

std::string sanitize_file_name(std::string_view text) {
    std::string sanitized;
    sanitized.reserve(text.size());

    for (char ch : text) {
        switch (ch) {
            case '<':
            case '>':
            case ':':
            case '"':
            case '/':
            case '\\':
            case '|':
            case '?':
            case '*':
                sanitized.push_back('_');
                break;
            default:
                sanitized.push_back(static_cast<unsigned char>(ch) < 32u ? '_' : ch);
                break;
        }
    }

    while (!sanitized.empty() && (sanitized.back() == ' ' || sanitized.back() == '.')) {
        sanitized.pop_back();
    }
    if (sanitized.empty()) {
        sanitized = "hola_ingest_manifest.json";
    }
    if (is_reserved_windows_device_name(sanitized)) {
        sanitized.insert(sanitized.begin(), '_');
    }
    return sanitized;
}

IngestWorkflowIssue make_issue(const Status& status,
                               std::string path,
                               bool fatal) {
    IngestWorkflowIssue issue;
    issue.code = status.code();
    issue.path = std::move(path);
    issue.detail = status.to_string();
    issue.fatal = fatal;
    return issue;
}

Status make_stale_claim_status(std::string_view source_root,
                               std::string_view claimed_fingerprint,
                               std::string_view actual_fingerprint) {
    return Status::failed_precondition(
        "Ingest source volume changed since it was claimed: " +
            path::normalize(std::string(source_root)) +
            " claimed=" + std::string(claimed_fingerprint) +
            " actual=" + std::string(actual_fingerprint),
        "media.ingest_workflow");
}

bool has_fatal_ingest_issue(const CardIngestResult& result) {
    return std::any_of(result.issues.begin(), result.issues.end(), [](const CardIngestIssue& issue) {
        return issue.fatal;
    });
}

bool has_clone_failure(const CardIngestResult& result) {
    return std::any_of(result.clones.begin(), result.clones.end(), [](const CardIngestCloneResult& clone) {
        return !clone.success;
    });
}

bool has_successful_clone(const CardIngestResult& result) {
    return std::any_of(result.clones.begin(), result.clones.end(), [](const CardIngestCloneResult& clone) {
        return clone.success;
    });
}

bool has_fatal_workflow_issue(const std::vector<IngestWorkflowIssue>& issues) {
    return std::any_of(issues.begin(), issues.end(), [](const IngestWorkflowIssue& issue) {
        return issue.fatal;
    });
}

std::optional<PreviousSourceSessionLink> find_previous_source_session(
    const IngestWorkflowRequest& request,
    const IngestLedger* ledger) {
    if (ledger == nullptr) {
        return std::nullopt;
    }

    const IngestSessionRecord* previous = nullptr;
    if (!request.queue_item.queue_id.is_nil()) {
        previous = ledger->find_latest_by_queue_id(request.queue_item.queue_id);
    }
    if (previous == nullptr && !request.queue_item.fingerprint.empty()) {
        previous = ledger->find_latest_by_source_fingerprint(request.queue_item.fingerprint);
    }
    if (previous == nullptr) {
        return std::nullopt;
    }

    PreviousSourceSessionLink link;
    link.session_id = previous->session_id;
    link.ingest_id = previous->ingest_id;
    return link;
}

void append_unique_root(std::string root,
                        std::vector<std::string>& output_roots,
                        std::unordered_set<std::string>& seen_roots) {
    const std::string normalized_root = path::normalize(root);
    if (!seen_roots.insert(normalized_root).second) {
        return;
    }
    output_roots.push_back(normalized_root);
}

std::string build_root_relative_path(std::string_view root_path,
                                     std::string_view relative_path) {
    if (root_path.empty()) {
        return std::string(relative_path);
    }
    if (relative_path.empty()) {
        return path::normalize(std::string(root_path));
    }
    return path::normalize((fs::path(std::string(root_path)) / fs::path(std::string(relative_path))).generic_string());
}

std::string manifest_sha256(std::string_view manifest_json) {
    media_fmt::Sha256 sha;
    sha.update(manifest_json.data(), manifest_json.size());
    return sha.final_hex();
}

Result<void> write_text_artifact(std::string_view output_path,
                                 std::string_view content,
                                 std::string_view status_domain) {
    const fs::path artifact_path{std::string(output_path)};
    const fs::path parent = artifact_path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        fs::create_directories(parent, ec);
        if (ec) {
            return Status::io_error(
                "Failed to create artifact parent directory: " + parent.generic_string(),
                std::string(status_domain));
        }
    }
    return io::write_text_file(output_path, content);
}

std::string asset_relative_path(const CardIngestAssetRecord& asset) {
    if (!asset.source_relative_path.empty()) {
        return asset.source_relative_path;
    }
    if (!asset.primary_paths.empty()) {
        return asset.primary_paths.front();
    }
    return {};
}

CardIngestResult localize_ingest_result(const CardIngestResult& ingest_result,
                                        std::string_view asset_root,
                                        std::string_view manifest_sha256_override = {}) {
    CardIngestResult localized = ingest_result;
    if (asset_root.empty()) {
        if (!manifest_sha256_override.empty()) {
            localized.manifest_sha256 = std::string(manifest_sha256_override);
        }
        return localized;
    }

    const std::string normalized_asset_root = path::normalize(std::string(asset_root));
    localized.asset_root = normalized_asset_root;
    if (!manifest_sha256_override.empty()) {
        localized.manifest_sha256 = std::string(manifest_sha256_override);
    }

    const auto clone_it = std::find_if(localized.clones.begin(),
                                       localized.clones.end(),
                                       [&](const CardIngestCloneResult& clone) {
                                           return path::normalize(clone.destination_root) == normalized_asset_root;
                                       });
    if (clone_it != localized.clones.end()) {
        const size_t clone_index = static_cast<size_t>(std::distance(localized.clones.begin(), clone_it));

        CardIngestCloneResult clone = std::move(*clone_it);
        localized.clones.clear();
        localized.clones.push_back(std::move(clone));

        if (clone_index < localized.plan.clones.size()) {
            CardIngestClonePlan clone_plan = std::move(localized.plan.clones[clone_index]);
            localized.plan.clones.clear();
            localized.plan.clones.push_back(std::move(clone_plan));
        } else {
            localized.plan.clones.clear();
        }

        if (clone_index < localized.plan.request.clone_targets.size()) {
            CardCloneTarget clone_target = std::move(localized.plan.request.clone_targets[clone_index]);
            localized.plan.request.clone_targets.clear();
            localized.plan.request.clone_targets.push_back(std::move(clone_target));
        } else {
            localized.plan.request.clone_targets.clear();
        }

        for (auto& file : localized.files) {
            if (clone_index < file.clones.size()) {
                CardIngestCloneFileResult file_clone = std::move(file.clones[clone_index]);
                file.clones.clear();
                file.clones.push_back(std::move(file_clone));
            } else {
                file.clones.clear();
            }
        }
    }

    for (auto& asset : localized.assets) {
        asset.asset_primary_paths.clear();
        asset.asset_primary_paths.reserve(asset.primary_paths.size());
        for (const auto& relative_path : asset.primary_paths) {
            asset.asset_primary_paths.push_back(build_root_relative_path(normalized_asset_root, relative_path));
        }

        asset.asset_companion_paths.clear();
        asset.asset_companion_paths.reserve(asset.companion_paths.size());
        for (const auto& relative_path : asset.companion_paths) {
            asset.asset_companion_paths.push_back(build_root_relative_path(normalized_asset_root, relative_path));
        }

        const std::string relative_path = asset_relative_path(asset);
        if (!relative_path.empty()) {
            asset.asset_path = build_root_relative_path(normalized_asset_root, relative_path);
            asset.asset.source_path = asset.asset_path;
        }
    }

    return localized;
}

IngestSessionManifest make_session_manifest(const IngestWorkflowManifest& manifest) {
    IngestSessionManifest session_manifest;
    session_manifest.root_path = manifest.root_path;
    session_manifest.manifest_path = manifest.manifest_path;
    session_manifest.manifest_sha256 = manifest.manifest_sha256;
    return session_manifest;
}

const IngestWorkflowManifest* find_manifest_for_root(const std::vector<IngestWorkflowManifest>& manifests,
                                                     std::string_view root_path) {
    const std::string normalized_root = path::normalize(std::string(root_path));
    const auto it = std::find_if(manifests.begin(), manifests.end(), [&](const IngestWorkflowManifest& manifest) {
        return manifest.root_path == normalized_root;
    });
    return it == manifests.end() ? nullptr : &*it;
}

std::vector<std::string> collect_artifact_roots(const CardIngestResult& ingest_result,
                                                bool write_to_successful_clones,
                                                bool write_to_source_when_clone_free) {
    std::vector<std::string> output_roots;
    std::unordered_set<std::string> seen_roots;

    if (write_to_successful_clones) {
        for (const auto& clone : ingest_result.clones) {
            if (!clone.success || clone.destination_root.empty()) {
                continue;
            }
            append_unique_root(clone.destination_root, output_roots, seen_roots);
        }
    }

    if (ingest_result.plan.clones.empty() &&
        write_to_source_when_clone_free &&
        !ingest_result.plan.volume.normalized_root_path.empty()) {
        append_unique_root(ingest_result.plan.volume.normalized_root_path,
                           output_roots,
                           seen_roots);
    }

    return output_roots;
}

std::vector<IngestWorkflowManifest> collect_manifest_targets(
    const IngestWorkflowRequest& request,
    const CardIngestResult& ingest_result) {
    std::vector<IngestWorkflowManifest> manifests;
    if (request.manifest_file_name.empty()) {
        return manifests;
    }

    const std::vector<std::string> output_roots = collect_artifact_roots(
        ingest_result,
        request.write_manifest_to_successful_clones,
        request.write_manifest_to_source_when_clone_free);
    const std::string manifest_name = sanitize_file_name(request.manifest_file_name);

    manifests.reserve(output_roots.size());
    for (const auto& output_root : output_roots) {
        IngestWorkflowManifest manifest;
        manifest.root_path = output_root;
        manifest.manifest_path = path::normalize(
            (fs::path(output_root) / fs::path(manifest_name)).generic_string());
        manifests.push_back(std::move(manifest));
    }

    return manifests;
}

std::vector<std::string> collect_session_targets(const IngestWorkflowRequest& request,
                                                 const CardIngestResult& ingest_result) {
    return collect_artifact_roots(ingest_result,
                                  request.write_session_to_successful_clones,
                                  request.write_session_to_source_when_clone_free);
}

void write_manifest_outputs(const CardIngestResult& ingest_result,
                            const std::vector<IngestWorkflowManifest>& manifest_targets,
                            std::vector<IngestWorkflowManifest>& written_manifests,
                            std::vector<IngestWorkflowIssue>& issues) {
    written_manifests.clear();
    written_manifests.reserve(manifest_targets.size());
    issues.clear();
    issues.reserve(manifest_targets.size());

    for (const auto& manifest_target : manifest_targets) {
        CardIngestResult localized = localize_ingest_result(ingest_result, manifest_target.root_path);
        const std::string manifest_json = CardIngest::manifest_json(localized);
        auto write_result = write_text_artifact(
            manifest_target.manifest_path,
            manifest_json,
            "media.ingest_workflow");
        if (!write_result) {
            issues.push_back(make_issue(write_result.error(), manifest_target.manifest_path, true));
            continue;
        }

        IngestWorkflowManifest manifest = manifest_target;
        manifest.manifest_sha256 = manifest_sha256(manifest_json);
        written_manifests.push_back(std::move(manifest));
    }
}

IngestSessionRecord build_localized_session_record(const IngestWorkflowRequest& request,
                                                   const IngestWorkflowResult& result,
                                                   const StableId& session_id,
                                                   std::string_view output_root);

void write_session_outputs(const IngestWorkflowRequest& request,
                           const IngestWorkflowResult& workflow_result,
                           const StableId& session_id,
                           const std::vector<std::string>& output_roots,
                           std::vector<std::string>& session_paths,
                           std::vector<IngestWorkflowIssue>& issues) {
    session_paths.clear();
    session_paths.reserve(output_roots.size());
    issues.clear();
    issues.reserve(output_roots.size());

    for (const auto& output_root : output_roots) {
        const std::string session_path = path::normalize(
            (fs::path(output_root) / fs::path(kSessionFileName)).generic_string());
        const IngestSessionRecord session =
            build_localized_session_record(request, workflow_result, session_id, output_root);
        auto write_result = IngestSession::write_json(session, session_path);
        if (!write_result) {
            issues.push_back(make_issue(write_result.error(), session_path, false));
            continue;
        }
        session_paths.push_back(session_path);
    }
}

void rewrite_session_outputs(const IngestWorkflowRequest& request,
                             const IngestWorkflowResult& workflow_result,
                             const StableId& session_id,
                             std::vector<std::string>& session_paths,
                             std::vector<IngestWorkflowIssue>& issues) {
    std::vector<std::string> rewritten_paths;
    rewritten_paths.reserve(session_paths.size());
    issues.clear();
    issues.reserve(session_paths.size());

    for (const auto& session_path : session_paths) {
        const std::string output_root = path::normalize(fs::path(session_path).parent_path().generic_string());
        const IngestSessionRecord session =
            build_localized_session_record(request, workflow_result, session_id, output_root);
        auto write_result = IngestSession::write_json(session, session_path);
        if (!write_result) {
            issues.push_back(make_issue(write_result.error(), session_path, false));
            continue;
        }
        rewritten_paths.push_back(session_path);
    }

    session_paths = std::move(rewritten_paths);
}

IngestWorkflowOutcome classify_outcome(const CardIngestResult& ingest_result,
                                       const std::vector<IngestWorkflowIssue>& workflow_issues) {
    if (has_fatal_ingest_issue(ingest_result) ||
        has_fatal_workflow_issue(workflow_issues) ||
        (!ingest_result.plan.clones.empty() && !has_successful_clone(ingest_result))) {
        return IngestWorkflowOutcome::Failed;
    }

    if (!ingest_result.issues.empty() ||
        !workflow_issues.empty() ||
        has_clone_failure(ingest_result)) {
        return IngestWorkflowOutcome::CompletedWithIssues;
    }

    return IngestWorkflowOutcome::Completed;
}

IngestQueueItemState queue_state_from_outcome(const IngestWorkflowRequest& request,
                                              IngestWorkflowOutcome outcome) {
    switch (outcome) {
        case IngestWorkflowOutcome::Completed:
            return IngestQueueItemState::Completed;

        case IngestWorkflowOutcome::CompletedWithIssues:
            return request.queue_fail_on_completed_with_issues
                ? IngestQueueItemState::Failed
                : IngestQueueItemState::Completed;

        case IngestWorkflowOutcome::Failed:
        default:
            return IngestQueueItemState::Failed;
    }
}

std::string build_queue_note(const IngestWorkflowResult& result);

void refresh_workflow_summary(const IngestWorkflowRequest& request,
                              IngestWorkflowResult& workflow_result) {
    workflow_result.outcome = classify_outcome(workflow_result.ingest, workflow_result.issues);
    workflow_result.queue_state = queue_state_from_outcome(request, workflow_result.outcome);
    workflow_result.queue_note = build_queue_note(workflow_result);
}

std::string build_queue_note(const IngestWorkflowResult& result) {
    const size_t issue_count = result.ingest.issues.size() + result.issues.size();
    return std::string(ingest_workflow_outcome_name(result.outcome)) +
           " issues=" + std::to_string(issue_count) +
           " manifests=" + std::to_string(result.manifests.size());
}

IngestSessionIssue make_session_issue(const IngestWorkflowIssue& issue) {
    IngestSessionIssue session_issue;
    session_issue.code = issue.code;
    session_issue.origin = "workflow";
    session_issue.stage = "workflow";
    session_issue.path = issue.path;
    session_issue.detail = issue.detail;
    session_issue.fatal = issue.fatal;
    return session_issue;
}

IngestSessionState session_state_from_outcome(IngestWorkflowOutcome outcome) {
    switch (outcome) {
        case IngestWorkflowOutcome::Completed: return IngestSessionState::Completed;
        case IngestWorkflowOutcome::CompletedWithIssues: return IngestSessionState::CompletedWithIssues;
        case IngestWorkflowOutcome::Failed: return IngestSessionState::Failed;
        default: return IngestSessionState::Failed;
    }
}

IngestSessionContext make_session_context(const IngestWorkflowRequest& request,
                                          const IngestWorkflowResult& result) {
    IngestSessionContext context;
    context.queue_id = request.queue_item.queue_id;
    context.discovery_id = request.queue_item.discovery_id;
    context.previous_session_id = result.previous_session_id;
    context.previous_ingest_id = result.previous_ingest_id;
    context.source_fingerprint = request.queue_item.fingerprint;
    context.watch_root_path = request.queue_item.watch_root_path;
    context.state = session_state_from_outcome(result.outcome);
    context.queue_state = result.queue_state;
    context.queue_note = result.queue_note;

    context.manifests.reserve(result.manifests.size());
    for (const auto& manifest : result.manifests) {
        context.manifests.push_back(make_session_manifest(manifest));
    }

    context.supplemental_issues.reserve(result.issues.size());
    for (const auto& issue : result.issues) {
        context.supplemental_issues.push_back(make_session_issue(issue));
    }
    return context;
}

IngestSessionRecord build_session_record(const IngestWorkflowRequest& request,
                                         const IngestWorkflowResult& result,
                                         const StableId& session_id) {
    IngestSessionContext context = make_session_context(request, result);
    context.session_id = session_id;
    IngestSessionRecord session = IngestSession::build(result.ingest, context);
    if (result.manifests.empty()) {
        session.manifest_sha256.clear();
    }
    return session;
}

IngestSessionRecord build_localized_session_record(const IngestWorkflowRequest& request,
                                                   const IngestWorkflowResult& result,
                                                   const StableId& session_id,
                                                   std::string_view output_root) {
    const IngestWorkflowManifest* manifest = find_manifest_for_root(result.manifests, output_root);
    CardIngestResult localized = localize_ingest_result(result.ingest, output_root);
    if (manifest != nullptr) {
        localized.manifest_sha256 = manifest->manifest_sha256;
    } else {
        localized.manifest_sha256.clear();
    }
    IngestSessionContext context = make_session_context(request, result);
    context.session_id = session_id;
    context.manifests.clear();
    if (manifest != nullptr) {
        context.manifests.push_back(make_session_manifest(*manifest));
    }
    return IngestSession::build(localized, context);
}

void finalize_session_outputs(const IngestWorkflowRequest& request,
                              const StableId& session_id,
                              IngestWorkflowResult& workflow_result) {
    while (!workflow_result.session_paths.empty()) {
        workflow_result.session = build_session_record(request, workflow_result, session_id);

        std::vector<IngestWorkflowIssue> final_write_issues;
        rewrite_session_outputs(request,
                                workflow_result,
                                session_id,
                                workflow_result.session_paths,
                                final_write_issues);

        if (final_write_issues.empty()) {
            return;
        }

        workflow_result.issues.insert(workflow_result.issues.end(),
                                      final_write_issues.begin(),
                                      final_write_issues.end());
        refresh_workflow_summary(request, workflow_result);
    }

    workflow_result.session = build_session_record(request, workflow_result, session_id);
}

void record_failed_session_if_requested(const IngestWorkflowRequest& request,
                                        const CardIngestRequest& ingest_request,
                                        const Status& status,
                                        IngestLedger* ledger,
                                        const std::optional<PreviousSourceSessionLink>& previous_session,
                                        const std::optional<IngestWorkflowIssue>& queue_update_issue =
                                            std::nullopt) {
    if (ledger == nullptr) {
        return;
    }

    IngestSessionContext context;
    context.queue_id = request.queue_item.queue_id;
    context.discovery_id = request.queue_item.discovery_id;
    if (previous_session.has_value()) {
        context.previous_session_id = previous_session->session_id;
        context.previous_ingest_id = previous_session->ingest_id;
    }
    context.source_fingerprint = request.queue_item.fingerprint;
    context.watch_root_path = request.queue_item.watch_root_path;
    context.state = status.code() == StatusCode::Cancelled
        ? IngestSessionState::Cancelled
        : IngestSessionState::Failed;
    context.queue_state = status.code() == StatusCode::Cancelled && request.requeue_on_cancel
        ? IngestQueueItemState::Pending
        : IngestQueueItemState::Failed;
    context.queue_note = status.code() == StatusCode::Cancelled && request.requeue_on_cancel
        ? "ingest_cancelled"
        : status.to_string();
    if (queue_update_issue.has_value()) {
        context.supplemental_issues.push_back(make_session_issue(*queue_update_issue));
    }

    ledger->record_session(IngestSession::build_failed(ingest_request, status, context));
}

std::optional<IngestWorkflowIssue> try_requeue_stale_claim(const IngestWorkflowRequest& request,
                                                           IngestQueue* queue) {
    if (queue == nullptr || request.queue_item.queue_id.is_nil()) {
        return std::nullopt;
    }

    auto queue_update = queue->requeue(request.queue_item.queue_id, kStaleClaimQueueNote);
    if (!queue_update) {
        HOLA_WARN("IngestWorkflow queue update failed after stale claim detection: %s",
                  queue_update.error().to_string().c_str());
        return make_issue(queue_update.error(), {}, true);
    }
    return std::nullopt;
}

void record_stale_claim_session_if_requested(
    const IngestWorkflowRequest& request,
    const CardIngestRequest& ingest_request,
    const Status& status,
    std::string_view actual_source_fingerprint,
    IngestLedger* ledger,
    const std::optional<PreviousSourceSessionLink>& previous_session,
    const std::optional<IngestWorkflowIssue>& queue_update_issue = std::nullopt) {
    if (ledger == nullptr) {
        return;
    }

    IngestSessionContext context;
    context.queue_id = request.queue_item.queue_id;
    context.discovery_id = request.queue_item.discovery_id;
    if (previous_session.has_value()) {
        context.previous_session_id = previous_session->session_id;
        context.previous_ingest_id = previous_session->ingest_id;
    }
    context.source_fingerprint.assign(actual_source_fingerprint.begin(), actual_source_fingerprint.end());
    context.watch_root_path = request.queue_item.watch_root_path;
    context.state = IngestSessionState::Failed;
    context.queue_state = request.queue_item.queue_id.is_nil()
        ? request.queue_item.state
        : IngestQueueItemState::Pending;
    context.queue_note = std::string(kStaleClaimQueueNote);
    if (queue_update_issue.has_value()) {
        context.supplemental_issues.push_back(make_session_issue(*queue_update_issue));
    }

    ledger->record_session(IngestSession::build_failed(ingest_request, status, context));
}

std::optional<IngestWorkflowIssue> try_update_queue_on_error(const IngestWorkflowRequest& request,
                                                             IngestQueue* queue,
                                                             const Status& status) {
    if (queue == nullptr || request.queue_item.queue_id.is_nil()) {
        return std::nullopt;
    }

    Result<void> queue_update = status.code() == StatusCode::Cancelled && request.requeue_on_cancel
        ? queue->requeue(request.queue_item.queue_id, "ingest_cancelled")
        : queue->mark_failed(request.queue_item.queue_id, status.to_string());
    if (!queue_update) {
        HOLA_WARN("IngestWorkflow queue update failed after ingest error: %s",
                  queue_update.error().to_string().c_str());
        return make_issue(queue_update.error(), {}, true);
    }
    return std::nullopt;
}

} // namespace

std::string_view ingest_workflow_outcome_name(IngestWorkflowOutcome outcome) {
    switch (outcome) {
        case IngestWorkflowOutcome::Completed: return "completed";
        case IngestWorkflowOutcome::CompletedWithIssues: return "completed_with_issues";
        case IngestWorkflowOutcome::Failed: return "failed";
        default: return "unknown";
    }
}

CardIngestRequest IngestWorkflow::make_card_request(const IngestWorkflowRequest& request) {
    CardIngestRequest ingest_request = request.ingest_request;
    if (!request.queue_item.root_path.empty()) {
        ingest_request.source_root = request.queue_item.root_path;
    }
    if (ingest_request.ingest_name.empty() && !request.queue_item.volume_name.empty()) {
        ingest_request.ingest_name = request.queue_item.volume_name;
    }
    if (ingest_request.note.empty() && !request.queue_item.note.empty()) {
        ingest_request.note = request.queue_item.note;
    }
    return ingest_request;
}

Result<IngestWorkflowResult> IngestWorkflow::run(const IngestWorkflowRequest& request,
                                                 IngestQueue* queue,
                                                 AssetRegistry* registry,
                                                 IngestLedger* ledger,
                                                 Signal<CardIngestProgress>* progress,
                                                 CancelToken* cancel) {
    CardIngestRequest ingest_request = make_card_request(request);
    const auto previous_session = find_previous_source_session(request, ledger);
    if (ingest_request.source_root.empty()) {
        const Status status = Status::invalid_argument(
            "Ingest workflow source_root is empty",
            "media.ingest_workflow");
        const auto queue_update_issue = try_update_queue_on_error(request, queue, status);
        record_failed_session_if_requested(
            request, ingest_request, status, ledger, previous_session, queue_update_issue);
        return status;
    }

    auto ingest_plan = CardIngest::plan(ingest_request, progress, cancel);
    if (!ingest_plan) {
        const auto queue_update_issue = try_update_queue_on_error(request, queue, ingest_plan.error());
        record_failed_session_if_requested(
            request, ingest_request, ingest_plan.error(), ledger, previous_session, queue_update_issue);
        return ingest_plan.error();
    }

    if (!request.queue_item.fingerprint.empty() &&
        ingest_plan.value().volume.directory_fingerprint != request.queue_item.fingerprint) {
        const Status status = make_stale_claim_status(
            ingest_request.source_root,
            request.queue_item.fingerprint,
            ingest_plan.value().volume.directory_fingerprint);
        const auto queue_update_issue = try_requeue_stale_claim(request, queue);
        record_stale_claim_session_if_requested(request,
                                                ingest_request,
                                                status,
                                                ingest_plan.value().volume.directory_fingerprint,
                                                ledger,
                                                previous_session,
                                                queue_update_issue);
        return status;
    }

    auto ingest_result = CardIngest::run(ingest_plan.value(), registry, progress, cancel);
    if (!ingest_result) {
        const auto queue_update_issue = try_update_queue_on_error(request, queue, ingest_result.error());
        record_failed_session_if_requested(
            request, ingest_request, ingest_result.error(), ledger, previous_session, queue_update_issue);
        return ingest_result.error();
    }

    IngestWorkflowResult workflow_result;
    workflow_result.queue_id = request.queue_item.queue_id;
    workflow_result.queue_state = request.queue_item.state;
    if (previous_session.has_value()) {
        workflow_result.previous_session_id = previous_session->session_id;
        workflow_result.previous_ingest_id = previous_session->ingest_id;
    }
    workflow_result.ingest = std::move(ingest_result.value());
    const StableId session_id = StableId::generate();
    const std::vector<std::string> session_targets =
        collect_session_targets(request, workflow_result.ingest);

    std::vector<IngestWorkflowManifest> manifest_targets =
        collect_manifest_targets(request, workflow_result.ingest);
    std::vector<IngestWorkflowIssue> manifest_write_issues;
    write_manifest_outputs(workflow_result.ingest,
                           manifest_targets,
                           workflow_result.manifests,
                           manifest_write_issues);
    if (!manifest_write_issues.empty()) {
        workflow_result.issues.insert(workflow_result.issues.end(),
                                      manifest_write_issues.begin(),
                                      manifest_write_issues.end());
    }

    refresh_workflow_summary(request, workflow_result);

    std::vector<IngestWorkflowIssue> session_write_issues;
    write_session_outputs(request,
                          workflow_result,
                          session_id,
                          session_targets,
                          workflow_result.session_paths,
                          session_write_issues);
    if (!session_write_issues.empty()) {
        workflow_result.issues.insert(workflow_result.issues.end(),
                                      session_write_issues.begin(),
                                      session_write_issues.end());
        refresh_workflow_summary(request, workflow_result);
    }

    if (queue != nullptr && !request.queue_item.queue_id.is_nil()) {
        Result<void> queue_update;
        switch (workflow_result.outcome) {
            case IngestWorkflowOutcome::Completed:
                queue_update = queue->mark_completed(request.queue_item.queue_id, workflow_result.queue_note);
                break;

            case IngestWorkflowOutcome::CompletedWithIssues:
                if (request.queue_fail_on_completed_with_issues) {
                    queue_update = queue->mark_failed(request.queue_item.queue_id, workflow_result.queue_note);
                } else {
                    queue_update = queue->mark_completed(request.queue_item.queue_id, workflow_result.queue_note);
                }
                break;

            case IngestWorkflowOutcome::Failed:
                queue_update = queue->mark_failed(request.queue_item.queue_id, workflow_result.queue_note);
                break;
        }

        if (!queue_update) {
            workflow_result.issues.push_back(make_issue(queue_update.error(), {}, true));
            refresh_workflow_summary(request, workflow_result);
        }
    }

    finalize_session_outputs(request, session_id, workflow_result);
    if (ledger != nullptr) {
        ledger->record_session(workflow_result.session);
    }
    return workflow_result;
}

} // namespace hola::media
