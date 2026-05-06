/**
 * hala/shell/crash_recovery.h - Crash recovery snapshot system
 *
 * Periodic snapshots of workspace state for crash recovery.
 * Auto-save via background thread, unsaved document backup,
 * clean-shutdown detection.
 * C++20, Windows-first, no external dependencies.
 */
#pragma once

#include "types.h"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace hala::shell {

// Forward declarations (avoid heavy includes in the header)
class WorkspaceSession;
class PanelLayout;

// ── DocumentState ────────────────────────────────────────────────

/// Captured state of a single open document at snapshot time.
struct DocumentState {
    UniqueId document_id;
    String   file_path;
    int32_t  cursor_line     = 0;
    int32_t  cursor_column   = 0;
    int32_t  scroll_position = 0;
    bool     is_modified     = false;

    [[nodiscard]] String to_json() const;
    [[nodiscard]] static ShellResult<DocumentState> from_json(StringView json);
};

// ── UnsavedChange ────────────────────────────────────────────────

/// Describes a single unsaved change that needs backup.
enum class ChangeType : uint32_t {
    TextEdit     = 0,
    FileCreate   = 1,
    FileDelete   = 2,
    ConfigChange = 3,
};

struct UnsavedChange {
    UniqueId   document_id;
    ChangeType change_type = ChangeType::TextEdit;
    String     description;
    String     backup_path;   ///< Path to the backup file on disk.

    [[nodiscard]] String to_json() const;
    [[nodiscard]] static ShellResult<UnsavedChange> from_json(StringView json);
};

// ── CrashRecoverySnapshot ────────────────────────────────────────

/// A complete point-in-time snapshot of the workspace for recovery.
struct CrashRecoverySnapshot {
    UniqueId                   snapshot_id;
    Timestamp                  created_at;
    String                     session_state_json;   ///< Serialized WorkspaceSession.
    String                     layout_state_json;    ///< Serialized PanelLayout.
    std::vector<DocumentState> open_documents;
    std::vector<UnsavedChange> unsaved_changes;
    String                     active_context_json;  ///< Arbitrary context blob.

    [[nodiscard]] String to_json() const;
    [[nodiscard]] static ShellResult<CrashRecoverySnapshot> from_json(StringView json);
};

// ── CrashRecoveryManager ─────────────────────────────────────────

/// Callback type used by auto-save to collect the current snapshot data.
/// The manager calls this on the auto-save thread to obtain a fresh snapshot.
using SnapshotProvider = std::function<CrashRecoverySnapshot()>;

/// Manages crash recovery snapshots: creation, persistence, auto-save,
/// unsaved-document backup, and clean-shutdown bookkeeping.
///
/// Thread-safe: internal mutex protects all mutable state.
class CrashRecoveryManager {
public:
    /// Construct with a directory for recovery files.
    /// @param recovery_dir       Directory where snapshots and backups are stored.
    /// @param auto_save_interval Auto-save period in milliseconds (default 30 s).
    /// @param max_snapshots      Maximum number of snapshots to keep on disk.
    explicit CrashRecoveryManager(String recovery_dir,
                                  uint32_t auto_save_interval_ms = 30000,
                                  size_t   max_snapshots         = 5);

    ~CrashRecoveryManager();

    // Non-copyable, non-movable (owns a thread).
    CrashRecoveryManager(const CrashRecoveryManager&) = delete;
    CrashRecoveryManager& operator=(const CrashRecoveryManager&) = delete;

    // ── Snapshot lifecycle ────────────────────────────────────────

    /// Create a new snapshot from the given session and layout.
    /// open_documents and unsaved_changes are captured as-is.
    /// active_context_json is an opaque blob the caller provides.
    [[nodiscard]] ShellResult<UniqueId> create_snapshot(
        const WorkspaceSession& session,
        const PanelLayout&      layout,
        std::vector<DocumentState> open_documents,
        std::vector<UnsavedChange> unsaved_changes,
        String active_context_json = {});

    /// Get the most recent snapshot (from disk if needed).
    [[nodiscard]] ShellResult<CrashRecoverySnapshot> get_latest_snapshot() const;

    /// Get all snapshots sorted by creation time (newest first).
    [[nodiscard]] std::vector<CrashRecoverySnapshot> get_all_snapshots() const;

    /// Delete a specific snapshot and its associated backup files.
    [[nodiscard]] ShellStatus delete_snapshot(UniqueId snapshot_id);

    /// Remove old snapshots exceeding max_snapshots. Returns count removed.
    size_t cleanup_old_snapshots();

    /// Returns true if there is at least one snapshot on disk.
    [[nodiscard]] bool has_recovery_data() const;

    // ── Disk I/O ─────────────────────────────────────────────────

    /// Write a snapshot to disk as a JSON file in recovery_dir.
    [[nodiscard]] ShellStatus save_snapshot_to_disk(const CrashRecoverySnapshot& snapshot) const;

    /// Load a specific snapshot from disk by its id.
    [[nodiscard]] ShellResult<CrashRecoverySnapshot> load_snapshot_from_disk(UniqueId snapshot_id) const;

    // ── Unsaved document backup ──────────────────────────────────

    /// Backup the content of an unsaved document to recovery_dir/backups/.
    [[nodiscard]] ShellStatus backup_unsaved_document(UniqueId doc_id, StringView content);

    /// Retrieve the backed-up content for a document.
    [[nodiscard]] ShellResult<String> get_backup_content(UniqueId doc_id) const;

    // ── Auto-save ────────────────────────────────────────────────

    /// Start the auto-save background thread.
    /// The provider callback is invoked periodically to obtain a snapshot.
    [[nodiscard]] ShellStatus start_auto_save(SnapshotProvider provider);

    /// Stop the auto-save background thread.
    [[nodiscard]] ShellStatus stop_auto_save();

    [[nodiscard]] bool is_auto_save_running() const noexcept { return running_.load(); }

    // ── Clean shutdown bookkeeping ───────────────────────────────

    /// Write a marker file indicating a clean shutdown.
    [[nodiscard]] ShellStatus mark_clean_shutdown();

    /// Check whether the last shutdown was clean (marker file exists).
    [[nodiscard]] bool was_clean_shutdown() const;

    // ── Accessors ────────────────────────────────────────────────

    [[nodiscard]] const String& recovery_dir() const noexcept { return recovery_dir_; }
    [[nodiscard]] uint32_t auto_save_interval_ms() const noexcept { return auto_save_interval_ms_; }
    [[nodiscard]] size_t   max_snapshots() const noexcept { return max_snapshots_; }

private:
    /// Background thread entry point for auto-save.
    void auto_save_loop();

    /// Build the file path for a snapshot JSON file.
    [[nodiscard]] String snapshot_path(UniqueId id) const;

    /// Build the file path for a document backup.
    [[nodiscard]] String backup_path(UniqueId doc_id) const;

    /// Build the path for the clean-shutdown marker file.
    [[nodiscard]] String clean_shutdown_marker_path() const;

    /// Ensure a directory exists, creating it recursively if needed.
    [[nodiscard]] static ShellStatus ensure_directory(const String& path);

    /// List all snapshot ids found on disk (by scanning recovery_dir).
    [[nodiscard]] std::vector<UniqueId> list_snapshot_ids_on_disk() const;

    String   recovery_dir_;
    uint32_t auto_save_interval_ms_;
    size_t   max_snapshots_;

    // Auto-save thread state
    std::thread             auto_save_thread_;
    std::atomic<bool>       running_{false};
    std::mutex              cv_mutex_;
    std::condition_variable cv_;
    SnapshotProvider        snapshot_provider_;

    mutable std::mutex      data_mutex_;
};

} // namespace hala::shell
