#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>

namespace hola {

struct RelinkEntry {
    std::string original_path;
    std::string current_path;       // empty if missing
    std::string filename;           // just the filename
    i64 expected_size = 0;
    std::string expected_checksum;  // empty if not available

    enum class Status { Found, Missing, Moved, Changed } status = Status::Missing;
};

class RelinkEngine {
public:
    // Add a media reference to track
    void add_reference(std::string original_path, i64 expected_size = 0, std::string checksum = "");

    // Check all references against filesystem
    void check_all();

    // Search for missing files in a directory (recursive)
    Result<i32> search_directory(std::string_view search_path);

    // Manually relink a specific file
    Result<void> relink(std::string_view original_path, std::string_view new_path);

    // Auto-relink: try to find all missing files
    Result<i32> auto_relink(const std::vector<std::string>& search_paths);

    // Get all entries
    const std::vector<RelinkEntry>& entries() const { return entries_; }

    // Get missing entries
    std::vector<const RelinkEntry*> missing_entries() const;

    // Get relink map (original -> new path)
    std::unordered_map<std::string, std::string> relink_map() const;

    i32 total_count() const;
    i32 found_count() const;
    i32 missing_count() const;

private:
    std::vector<RelinkEntry> entries_;

    bool match_file(const RelinkEntry& entry, std::string_view candidate_path) const;
};

} // namespace hola
