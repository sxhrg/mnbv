#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ui {

enum class WorkbenchReviewState : i32 {
    Draft = 0,
    Pending,
    ChangesRequested,
    Approved,
    Archived,
};

enum class WorkbenchCollaborationEntryKind : i32 {
    Handoff = 0,
    Comment,
    ReviewDecision,
    Automation,
};

struct WorkbenchCollaborationEntry {
    StableId entry_id;
    StableId thread_id;
    StableId manifest_id;
    StableId deployment_id;
    StableId bundle_id;
    StableId revision_id;
    StableId task_id;
    i64 created_at_ms = 0;
    std::string actor = "system";
    WorkbenchCollaborationEntryKind kind = WorkbenchCollaborationEntryKind::Comment;
    WorkbenchReviewState review_state = WorkbenchReviewState::Draft;
    std::string summary;
    std::string detail;
    std::string delivery_path;
    std::vector<std::string> mentions;
    std::vector<std::string> tags;
};

struct WorkbenchCollaborationThread {
    StableId thread_id;
    std::string workspace_key = "default";
    std::string thread_key;
    std::string title;
    std::string actor = "system";
    std::string manifest_key;
    std::string bundle_label;
    std::string delivery_path;
    StableId manifest_id;
    StableId deployment_id;
    StableId bundle_id;
    StableId revision_id;
    WorkbenchReviewState review_state = WorkbenchReviewState::Draft;
    bool archived = false;
    i64 created_at_ms = 0;
    i64 updated_at_ms = 0;
    i64 last_activity_ms = 0;
    std::string latest_summary;
    std::vector<std::string> participants;
    std::vector<std::string> reviewers;
    std::vector<std::string> tags;
};

struct WorkbenchCollaborationSummary {
    i64 thread_count = 0;
    i64 open_thread_count = 0;
    i64 pending_review_count = 0;
    i64 changes_requested_count = 0;
    i64 approved_count = 0;
    i64 archived_count = 0;
    i64 entry_count = 0;
};

struct WorkbenchCollaborationSnapshot {
    StableId snapshot_id;
    SemanticVersion schema_version{1, 0, 0};
    std::string workspace_key = "default";
    i64 exported_at_ms = 0;
    std::vector<WorkbenchCollaborationThread> threads;
    std::vector<WorkbenchCollaborationEntry> entries;
};

struct WorkbenchDeliveryHandoffRecord {
    std::string thread_key;
    std::string title;
    std::string actor = "system";
    std::string manifest_key;
    std::string bundle_label;
    std::string delivery_path;
    StableId manifest_id;
    StableId deployment_id;
    StableId bundle_id;
    StableId revision_id;
    std::vector<std::string> participants;
    std::vector<std::string> reviewers;
    std::vector<std::string> mentions;
    std::vector<std::string> tags;
    std::string summary;
    std::string detail;
};

struct WorkbenchCollaborationOptions {
    std::string workspace_key = "default";
    bool mirror_state_to_metadata = true;
    bool mirror_state_to_lifecycle = true;
};

Status validate_workbench_collaboration_snapshot(const WorkbenchCollaborationSnapshot& snapshot);
WorkbenchCollaborationSummary summarize_workbench_collaboration(
    const WorkbenchCollaborationSnapshot& snapshot);
Result<std::string> serialize_workbench_collaboration_snapshot(
    const WorkbenchCollaborationSnapshot& snapshot);
Result<WorkbenchCollaborationSnapshot> deserialize_workbench_collaboration_snapshot(
    std::string_view json);

class WorkbenchCollaborationController final {
public:
    explicit WorkbenchCollaborationController(WorkbenchCollaborationOptions options = {});

    const StableId& id() const;
    const WorkbenchCollaborationOptions& options() const;

    void set_anchor_object(const StableId& object_id);
    void attach_registry(ObjectRegistry* registry);
    void attach_metadata_store(IMetadataStore* metadata_store);
    void attach_lifecycle_kernel(core::LifecycleKernel* lifecycle);

    Result<StableId> open_thread(WorkbenchCollaborationThread thread);
    Result<StableId> add_entry(const StableId& thread_id, WorkbenchCollaborationEntry entry);
    Result<StableId> add_comment(const StableId& thread_id,
                                 std::string_view actor,
                                 std::string_view summary,
                                 std::string_view detail = {},
                                 const std::vector<std::string>& mentions = {},
                                 const std::vector<std::string>& tags = {});
    Result<StableId> record_delivery_handoff(WorkbenchDeliveryHandoffRecord record);
    Status record_review_decision(const StableId& thread_id,
                                  std::string_view actor,
                                  WorkbenchReviewState decision,
                                  std::string_view summary = {},
                                  std::string_view detail = {});
    Status import_snapshot(const WorkbenchCollaborationSnapshot& snapshot);

    std::optional<WorkbenchCollaborationThread> thread(const StableId& thread_id) const;
    std::optional<WorkbenchCollaborationThread> thread_by_key(std::string_view thread_key) const;
    std::vector<WorkbenchCollaborationThread> threads() const;
    std::vector<WorkbenchCollaborationEntry> entries() const;
    std::vector<WorkbenchCollaborationEntry> entries_for_thread(const StableId& thread_id) const;
    std::optional<WorkbenchCollaborationThread> latest_thread() const;
    WorkbenchCollaborationSnapshot snapshot() const;
    WorkbenchCollaborationSummary summary() const;

    Signal<const WorkbenchCollaborationThread&> on_thread_changed;
    Signal<const WorkbenchCollaborationEntry&> on_entry_added;

private:
    StableId metadata_anchor_locked() const;
    void sync_thread_locked(const WorkbenchCollaborationThread& thread);
    void sync_entry_locked(const WorkbenchCollaborationEntry& entry);
    void sync_summary_locked(std::string_view last_thread_id = {},
                             WorkbenchReviewState last_review_state = WorkbenchReviewState::Draft);
    void sync_existing_state_locked();
    void note_lifecycle_fact_locked(std::string_view key, std::string_view value) const;
    static i64 now_ms();

    StableId id_ = StableId::generate();
    WorkbenchCollaborationOptions options_;
    StableId anchor_object_id_;
    ObjectRegistry* registry_ = nullptr;
    IMetadataStore* metadata_store_ = nullptr;
    core::LifecycleKernel* lifecycle_ = nullptr;

    mutable std::mutex mutex_;
    std::unordered_map<StableId, WorkbenchCollaborationThread, StableIdHash> threads_;
    std::unordered_map<std::string, StableId> thread_keys_;
    std::unordered_map<StableId, WorkbenchCollaborationEntry, StableIdHash> entries_;
    std::vector<StableId> entry_order_;
};

} // namespace hola::ui
