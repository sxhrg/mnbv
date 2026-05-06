#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media_fmt/volume_layout.h"

#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace hola::media {

enum class DiscoveryEventKind : i32 {
    Added = 0,
    Modified,
    Removed,
};

enum class IngestQueueItemState : i32 {
    Pending = 0,
    Claimed,
    Completed,
    Ignored,
    Failed,
};

struct DiscoveryRoot {
    std::string path;
    bool inspect_root = true;
    bool scan_children = true;
    bool include_hidden_directories = false;
    bool stop_at_volume_boundary = true;
    bool auto_queue = true;
    i32 max_depth = 2;
    i32 priority = 0;
};

struct DiscoveryRequest {
    std::vector<DiscoveryRoot> roots;
    bool include_generic_filesystem = true;
    bool include_unknown_layouts = false;
    i32 minimum_media_files = 1;
};

struct DiscoveryProgress {
    i32 root_index = 0;
    i32 root_count = 0;
    i32 current_depth = 0;
    i64 scanned_directories = 0;
    i64 discovered_volumes = 0;
    i64 current_files = 0;
    i64 current_bytes = 0;
    std::string watch_root_path;
    std::string current_path;
    std::string message;
};

struct DiscoveredVolume {
    StableId discovery_id;
    std::string watch_root_path;
    std::string root_path;
    std::string fingerprint;
    media_fmt::VolumeInventory inventory;
    i32 depth = 0;
    i32 priority = 0;
    bool auto_queue = true;
    i64 first_seen_utc_seconds = 0;
    i64 last_seen_utc_seconds = 0;
};

struct DiscoverySnapshot {
    DiscoveryRequest request;
    std::vector<DiscoveredVolume> volumes;
    i64 scanned_utc_seconds = 0;
};

struct DiscoveryEvent {
    DiscoveryEventKind kind = DiscoveryEventKind::Added;
    std::string reason;
    DiscoveredVolume previous_volume;
    DiscoveredVolume current_volume;
};

struct DiscoveryRefreshResult {
    DiscoverySnapshot snapshot;
    std::vector<DiscoveryEvent> events;
};

struct DiscoveryWatchRequest {
    DiscoveryRequest discovery_request;
    i32 poll_interval_ms = 1000;
    bool emit_initial_update = true;
    bool emit_empty_refreshes = false;
};

struct DiscoveryWatchUpdate {
    DiscoverySnapshot snapshot;
    std::vector<DiscoveryEvent> events;
    i64 refresh_index = 0;
    size_t queue_size = 0;
    size_t pending_queue_items = 0;
    bool initial_scan = false;
};

struct DiscoveryWatchState {
    bool running = false;
    i64 refresh_index = 0;
    i64 last_refresh_utc_seconds = 0;
    size_t queue_size = 0;
    size_t pending_queue_items = 0;
    Status last_error;
};

struct IngestQueueItem {
    StableId queue_id;
    StableId discovery_id;
    std::string watch_root_path;
    std::string root_path;
    std::string volume_name;
    std::string fingerprint;
    media_fmt::VolumeKind kind = media_fmt::VolumeKind::Unknown;
    media_fmt::VolumeLayoutKind layout = media_fmt::VolumeLayoutKind::Unknown;
    i64 total_bytes = 0;
    i64 media_bytes = 0;
    i64 clip_count = 0;
    i32 priority = 0;
    i32 attempt_count = 0;
    bool present = true;
    IngestQueueItemState state = IngestQueueItemState::Pending;
    i64 first_seen_utc_seconds = 0;
    i64 last_seen_utc_seconds = 0;
    i64 updated_utc_seconds = 0;
    std::string note;
};

std::string_view discovery_event_kind_name(DiscoveryEventKind kind);
std::string_view ingest_queue_item_state_name(IngestQueueItemState state);

class IngestQueue;

class IngestDiscovery {
public:
    static Result<DiscoverySnapshot> scan(const DiscoveryRequest& request,
                                          Signal<DiscoveryProgress>* progress = nullptr,
                                          CancelToken* cancel = nullptr);

    static Result<DiscoveryRefreshResult> refresh(const DiscoveryRequest& request,
                                                  const DiscoverySnapshot& previous,
                                                  Signal<DiscoveryProgress>* progress = nullptr,
                                                  CancelToken* cancel = nullptr);
};

class IngestDiscoveryWatcher {
public:
    IngestDiscoveryWatcher() = default;
    ~IngestDiscoveryWatcher();

    IngestDiscoveryWatcher(const IngestDiscoveryWatcher&) = delete;
    IngestDiscoveryWatcher& operator=(const IngestDiscoveryWatcher&) = delete;

    Result<void> start(const DiscoveryWatchRequest& request,
                       IngestQueue* queue = nullptr);
    void stop();

    bool running() const;
    DiscoveryWatchState state() const;
    Result<DiscoverySnapshot> snapshot() const;

    Signal<DiscoveryProgress> on_progress;
    Signal<DiscoveryWatchUpdate> on_update;
    Signal<Status> on_error;

private:
    void run_loop();

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::thread worker_;
    std::unique_ptr<CancelToken> active_cancel_;
    DiscoveryWatchRequest request_;
    DiscoverySnapshot snapshot_;
    bool has_snapshot_ = false;
    bool running_ = false;
    bool stop_requested_ = false;
    i64 refresh_index_ = 0;
    i64 last_refresh_utc_seconds = 0;
    size_t queue_size_ = 0;
    size_t pending_queue_items_ = 0;
    Status last_error_;
    IngestQueue* queue_ = nullptr;
};

class IngestQueue {
public:
    Result<void> apply(const DiscoverySnapshot& snapshot);
    Result<void> apply(const DiscoveryRefreshResult& refresh);

    Result<IngestQueueItem> claim_next();
    // Recovery snapshots can preserve in-flight claims; coordinators call this after restart to resume them.
    size_t recover_claimed_items(std::string_view note = {});
    Result<void> mark_completed(const StableId& queue_id, std::string_view note = {});
    Result<void> mark_failed(const StableId& queue_id, std::string_view note = {});
    Result<void> mark_ignored(const StableId& queue_id, std::string_view note = {});
    Result<void> requeue(const StableId& queue_id, std::string_view note = {});

    Result<IngestQueueItem> find(const StableId& queue_id) const;
    Result<IngestQueueItem> find_by_root(std::string_view root_path) const;

    std::vector<IngestQueueItem> items() const;
    std::vector<IngestQueueItem> items(IngestQueueItemState state) const;

    size_t size() const;
    size_t pending_count() const;

    // Recovery snapshots persist queue item state so a higher-level service can resume after restart.
    Result<void> write_recovery_snapshot(std::string_view output_path) const;
    Result<void> load_recovery_snapshot(std::string_view input_path);

private:
    Result<void> update_item_state(const StableId& queue_id,
                                   IngestQueueItemState state,
                                   std::string_view note);

    mutable std::mutex mutex_;
    std::vector<IngestQueueItem> items_;
};

} // namespace hola::media
