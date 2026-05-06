/**
 * hala/shell/result_dock.h - Result docking manager
 *
 * Manages computation results produced by tasks: storage, lookup,
 * pinning, LRU eviction, and capacity enforcement.
 *
 * C++20, no external dependencies.
 */
#pragma once

#include "types.h"

#include <optional>
#include <unordered_map>
#include <vector>

namespace hala::shell {

// ── ResultType ───────────────────────────────────────────────────

enum class ResultType : uint32_t {
    Scalar  = 0,
    Array   = 1,
    Table   = 2,
    Plot    = 3,
    Image   = 4,
    Model3D = 5,
    Report  = 6,
    Log     = 7,
    Custom  = 100,
};

constexpr StringView result_type_to_string(ResultType rt) noexcept {
    switch (rt) {
        case ResultType::Scalar:  return "Scalar";
        case ResultType::Array:   return "Array";
        case ResultType::Table:   return "Table";
        case ResultType::Plot:    return "Plot";
        case ResultType::Image:   return "Image";
        case ResultType::Model3D: return "Model3D";
        case ResultType::Report:  return "Report";
        case ResultType::Log:     return "Log";
        case ResultType::Custom:  return "Custom";
    }
    return "Unknown";
}

ResultType result_type_from_string(StringView sv) noexcept;

// ── ResultEntry ──────────────────────────────────────────────────

/// A single computation result stored in the dock.
struct ResultEntry {
    UniqueId    result_id       = UniqueId::null();
    UniqueId    source_task_id  = UniqueId::null();
    ResultType  result_type     = ResultType::Scalar;
    String      title;
    String      summary;
    Timestamp   created_at      = {};
    bool        pinned          = false;
    size_t      data_size_bytes = 0;
    std::unordered_map<String, String> metadata;
};

// ── ResultDock ───────────────────────────────────────────────────

/// Manages a collection of ResultEntry objects with capacity limits
/// and LRU eviction for unpinned entries.
///
/// Capacity policy:
///   - max_entries: hard limit on the number of stored results.
///   - max_total_bytes: soft limit on aggregate data_size_bytes.
///   When either limit is exceeded on add_result(), the oldest
///   unpinned entries are evicted automatically.
class ResultDock {
public:
    static constexpr size_t kDefaultMaxEntries    = 1000;
    static constexpr size_t kDefaultMaxTotalBytes = size_t{1} << 30; // 1 GiB

    /// Construct with a new random dock_id.
    ResultDock();

    /// Construct with a specific dock_id.
    explicit ResultDock(UniqueId dock_id);

    // ── Identification ───────────────────────────────────────────

    [[nodiscard]] UniqueId dock_id() const noexcept { return dock_id_; }

    // ── Capacity configuration ───────────────────────────────────

    [[nodiscard]] size_t max_entries()     const noexcept { return max_entries_; }
    [[nodiscard]] size_t max_total_bytes() const noexcept { return max_total_bytes_; }

    void set_max_entries(size_t n)     noexcept { max_entries_ = n; }
    void set_max_total_bytes(size_t b) noexcept { max_total_bytes_ = b; }

    // ── CRUD operations ──────────────────────────────────────────

    /// Add a result. Triggers automatic eviction if capacity is exceeded.
    [[nodiscard]] ShellStatus add_result(ResultEntry entry);

    /// Remove a result by its id.
    [[nodiscard]] ShellStatus remove_result(UniqueId result_id);

    /// Pin a result so it is exempt from eviction.
    [[nodiscard]] ShellStatus pin_result(UniqueId result_id);

    /// Unpin a result, making it eligible for eviction again.
    [[nodiscard]] ShellStatus unpin_result(UniqueId result_id);

    // ── Lookup ───────────────────────────────────────────────────

    /// Find a result by id. Returns nullptr if not found.
    [[nodiscard]] const ResultEntry* find_result(UniqueId result_id) const;

    /// Find all results produced by a given task.
    [[nodiscard]] std::vector<const ResultEntry*> find_by_task(UniqueId task_id) const;

    /// Find all results of a given type.
    [[nodiscard]] std::vector<const ResultEntry*> find_by_type(ResultType type) const;

    /// Get the N most recently added results (newest first).
    [[nodiscard]] std::vector<const ResultEntry*> get_recent(size_t count) const;

    /// Get all pinned results.
    [[nodiscard]] std::vector<const ResultEntry*> get_pinned() const;

    // ── Eviction / cleanup ───────────────────────────────────────

    /// Remove all unpinned entries. Returns the number removed.
    [[nodiscard]] size_t clear_unpinned();

    /// Evict oldest unpinned entries until total_size_bytes() <= target_bytes.
    /// Returns the number of entries evicted.
    [[nodiscard]] size_t evict_oldest(size_t target_bytes);

    // ── Statistics ───────────────────────────────────────────────

    /// Sum of data_size_bytes across all entries.
    [[nodiscard]] size_t total_size_bytes() const noexcept { return total_bytes_; }

    /// Number of entries currently stored.
    [[nodiscard]] size_t count() const noexcept { return entries_.size(); }

    // ── Serialization ────────────────────────────────────────────

    [[nodiscard]] String to_json() const;
    [[nodiscard]] static ShellResult<ResultDock> from_json(StringView json);

private:
    /// Enforce capacity limits by evicting oldest unpinned entries.
    void enforce_limits();

    /// Find the internal index of an entry by result_id.
    /// Returns entries_.size() if not found.
    [[nodiscard]] size_t find_index(UniqueId result_id) const;

    UniqueId dock_id_;
    std::vector<ResultEntry> entries_;   // insertion order preserved
    size_t max_entries_    = kDefaultMaxEntries;
    size_t max_total_bytes_ = kDefaultMaxTotalBytes;
    size_t total_bytes_    = 0;
};

} // namespace hala::shell
