#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media/card_ingest.h"
#include "hola/media/ingest_discovery.h"
#include "hola/media/ingest_session.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::media {

enum class IngestWorkflowOutcome : i32 {
    Completed = 0,
    CompletedWithIssues,
    Failed,
};

struct IngestWorkflowManifest {
    std::string root_path;
    std::string manifest_path;
    std::string manifest_sha256;
};

struct IngestWorkflowIssue {
    StatusCode code = StatusCode::Ok;
    std::string path;
    std::string detail;
    bool fatal = false;
};

struct IngestWorkflowRequest {
    IngestQueueItem queue_item;
    CardIngestRequest ingest_request;
    std::string manifest_file_name = "hola_ingest_manifest.json";
    bool write_manifest_to_successful_clones = true;
    bool write_manifest_to_source_when_clone_free = true;
    bool write_session_to_successful_clones = true;
    bool write_session_to_source_when_clone_free = true;
    bool queue_fail_on_completed_with_issues = true;
    bool requeue_on_cancel = true;
};

struct IngestWorkflowResult {
    StableId queue_id;
    IngestWorkflowOutcome outcome = IngestWorkflowOutcome::Completed;
    IngestQueueItemState queue_state = IngestQueueItemState::Pending;
    std::string queue_note;
    StableId previous_session_id;
    std::string previous_ingest_id;
    CardIngestResult ingest;
    IngestSessionRecord session;
    std::vector<IngestWorkflowManifest> manifests;
    std::vector<std::string> session_paths;
    std::vector<IngestWorkflowIssue> issues;
};

std::string_view ingest_workflow_outcome_name(IngestWorkflowOutcome outcome);

class IngestWorkflow {
public:
    static CardIngestRequest make_card_request(const IngestWorkflowRequest& request);

    static Result<IngestWorkflowResult> run(const IngestWorkflowRequest& request,
                                            IngestQueue* queue = nullptr,
                                            AssetRegistry* registry = nullptr,
                                            IngestLedger* ledger = nullptr,
                                            Signal<CardIngestProgress>* progress = nullptr,
                                            CancelToken* cancel = nullptr);
};

} // namespace hola::media
