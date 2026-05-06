#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media/card_ingest.h"
#include "hola/media/ingest_discovery.h"

#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::media {

enum class IngestSessionState : i32 {
    Completed = 0,
    CompletedWithIssues,
    Failed,
    Cancelled,
};

struct IngestSessionManifest {
    std::string root_path;
    std::string manifest_path;
    std::string manifest_sha256;
};

struct IngestSessionIssue {
    StatusCode code = StatusCode::Ok;
    std::string origin;
    std::string stage;
    std::string path;
    std::string destination_path;
    std::string detail;
    bool fatal = false;
};

struct IngestSessionCloneRecord {
    CardCloneTarget target;
    std::string destination_root;
    bool verification_requested = false;
    bool verification_complete = false;
    bool success = false;
    i64 copied_files = 0;
    i64 verified_files = 0;
    i64 copied_bytes = 0;
    std::vector<IngestSessionIssue> issues;
};

struct IngestSessionRecord {
    StableId session_id;
    StableId queue_id;
    StableId discovery_id;
    StableId previous_session_id;
    std::string ingest_id;
    std::string previous_ingest_id;
    std::string source_root;
    std::string source_fingerprint;
    std::string watch_root_path;
    std::string asset_root;
    std::string project_name;
    std::string operator_name;
    std::string note;
    std::string manifest_sha256;
    IngestSessionState state = IngestSessionState::Completed;
    IngestQueueItemState queue_state = IngestQueueItemState::Pending;
    std::string queue_note;
    bool assets_registered = false;
    i64 started_utc_seconds = 0;
    i64 finished_utc_seconds = 0;
    media_fmt::VolumeInventory source_volume;
    i64 planned_file_count = 0;
    i64 planned_total_bytes = 0;
    std::vector<std::string> planned_directories;
    std::vector<IngestSessionManifest> manifests;
    std::vector<IngestSessionCloneRecord> clones;
    std::vector<CardIngestAssetRecord> assets;
    std::vector<IngestSessionIssue> issues;
};

struct IngestSessionContext {
    StableId session_id;
    StableId queue_id;
    StableId discovery_id;
    StableId previous_session_id;
    std::string previous_ingest_id;
    std::string source_fingerprint;
    std::string watch_root_path;
    IngestSessionState state = IngestSessionState::Completed;
    IngestQueueItemState queue_state = IngestQueueItemState::Pending;
    std::string queue_note;
    std::vector<IngestSessionManifest> manifests;
    std::vector<IngestSessionIssue> supplemental_issues;
};

std::string_view ingest_session_state_name(IngestSessionState state);

class IngestSession {
public:
    static IngestSessionRecord build(const CardIngestResult& ingest_result,
                                     const IngestSessionContext& context = {});

    static IngestSessionRecord build_failed(const CardIngestRequest& request,
                                            const Status& status,
                                            const IngestSessionContext& context = {});

    static std::string json(const IngestSessionRecord& record);
    static Result<void> write_json(const IngestSessionRecord& record,
                                   std::string_view output_path);
};

class IngestLedger {
public:
    StableId record_session(IngestSessionRecord record);

    Result<void> update_session(const StableId& session_id,
                                const IngestSessionRecord& record);

    const IngestSessionRecord* find(const StableId& session_id) const;
    const IngestSessionRecord* find_by_ingest_id(std::string_view ingest_id) const;
    const IngestSessionRecord* find_latest_by_queue_id(const StableId& queue_id) const;
    const IngestSessionRecord* find_latest_by_source_fingerprint(
        std::string_view source_fingerprint) const;

    std::vector<const IngestSessionRecord*> sessions() const;

    size_t size() const;
    void clear();

    // Recovery snapshots persist the session index needed for queue/session linkage after restart.
    // Nested manifests, clone details, assets, and source_volume are intentionally not reconstructed.
    Result<void> write_recovery_snapshot(std::string_view output_path) const;
    Result<void> load_recovery_snapshot(std::string_view input_path);

private:
    mutable std::mutex mutex_;
    std::unordered_map<StableId, IngestSessionRecord, StableIdHash> sessions_;
};

} // namespace hola::media
