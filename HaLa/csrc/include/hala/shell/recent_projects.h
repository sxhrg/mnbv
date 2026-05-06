/**
 * hala/shell/recent_projects.h - Recent projects management
 *
 * Tracks recently opened projects with persistence, pinning,
 * path validation, and JSON serialization.
 * C++20, Windows-first, no external dependencies.
 */
#pragma once

#include "types.h"

#include <algorithm>
#include <optional>
#include <vector>

namespace hala::shell {

// ── RecentProjectEntry ───────────────────────────────────────────

/// A single entry in the recent projects list.
struct RecentProjectEntry {
    UniqueId          project_id;
    String            project_name;
    String            project_path;       ///< Filesystem path to the project root.
    Timestamp         last_opened_at;
    Timestamp         last_closed_at;
    uint32_t          open_count  = 0;
    bool              pinned      = false;
    String            thumbnail_path;     ///< Optional thumbnail image path.
    std::vector<String> tags;
    bool              is_valid    = true; ///< Whether project_path still exists on disk.

    /// Serialize this entry to a JSON object string.
    [[nodiscard]] String to_json() const;

    /// Deserialize from a JSON object string.
    [[nodiscard]] static ShellResult<RecentProjectEntry> from_json(StringView json);
};

// ── RecentProjects ───────────────────────────────────────────────

/// Manages the list of recently opened projects.
///
/// Provides persistence to disk (JSON format), pinning, path validation,
/// and lookup by id or path. Thread-safety is the caller's responsibility.
class RecentProjects {
public:
    /// Construct with a storage path for persistence and an optional max entry count.
    explicit RecentProjects(String storage_path, size_t max_entries = 50);

    ~RecentProjects() = default;

    // Non-copyable, movable.
    RecentProjects(const RecentProjects&) = delete;
    RecentProjects& operator=(const RecentProjects&) = delete;
    RecentProjects(RecentProjects&&) noexcept = default;
    RecentProjects& operator=(RecentProjects&&) noexcept = default;

    // ── Mutators ─────────────────────────────────────────────────

    /// Add or update a project entry. If the project already exists (by id),
    /// its metadata is updated and it is moved to the front.
    /// If the list exceeds max_entries, the oldest unpinned entry is evicted.
    [[nodiscard]] ShellStatus add_project(RecentProjectEntry entry);

    /// Remove a project by its unique id.
    [[nodiscard]] ShellStatus remove_project(UniqueId id);

    /// Pin a project so it is never evicted.
    [[nodiscard]] ShellStatus pin_project(UniqueId id);

    /// Unpin a project.
    [[nodiscard]] ShellStatus unpin_project(UniqueId id);

    /// Remove all entries whose is_valid flag is false.
    /// Returns the number of entries removed.
    size_t clear_invalid();

    /// Remove all entries.
    void clear_all();

    // ── Queries ──────────────────────────────────────────────────

    /// Get all entries (sorted: pinned first by last_opened_at desc,
    /// then unpinned by last_opened_at desc).
    [[nodiscard]] const std::vector<RecentProjectEntry>& get_all() const noexcept;

    /// Get pointers to all pinned entries.
    [[nodiscard]] std::vector<const RecentProjectEntry*> get_pinned() const;

    /// Find an entry by its filesystem path (case-insensitive on Windows).
    [[nodiscard]] const RecentProjectEntry* find_by_path(StringView path) const;

    /// Find an entry by its unique id.
    [[nodiscard]] const RecentProjectEntry* find_by_id(UniqueId id) const;

    /// Validate all project paths against the filesystem.
    /// Updates each entry's is_valid flag.
    /// Returns the number of entries that are now invalid.
    size_t validate_paths();

    [[nodiscard]] size_t size() const noexcept { return entries_.size(); }
    [[nodiscard]] size_t max_entries() const noexcept { return max_entries_; }

    // ── Persistence ──────────────────────────────────────────────

    /// Save the current list to disk as JSON.
    [[nodiscard]] ShellStatus save_to_disk() const;

    /// Load the list from disk, replacing current entries.
    [[nodiscard]] ShellStatus load_from_disk();

    /// Serialize the entire list to a JSON string.
    [[nodiscard]] String to_json() const;

    /// Deserialize from a JSON string.
    [[nodiscard]] static ShellResult<RecentProjects> from_json(StringView json);

private:
    /// Re-sort entries: pinned first (by last_opened_at desc), then unpinned (by last_opened_at desc).
    void sort_entries();

    /// Evict oldest unpinned entries if we exceed max_entries_.
    void evict_if_needed();

    size_t                          max_entries_;
    std::vector<RecentProjectEntry> entries_;
    String                          storage_path_;
};

} // namespace hala::shell
