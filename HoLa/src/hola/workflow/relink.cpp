// hola/workflow/relink.cpp - Media relinking engine
#include "hola/workflow/relink.h"
#include <filesystem>
#include <algorithm>
#include <cctype>

namespace hola {

namespace {

namespace fs = std::filesystem;

std::string extract_filename(std::string_view path) {
    auto pos = path.find_last_of("/\\");
    if (pos == std::string_view::npos) return std::string(path);
    return std::string(path.substr(pos + 1));
}

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

} // anonymous namespace

void RelinkEngine::add_reference(std::string original_path, i64 expected_size, std::string checksum) {
    RelinkEntry entry;
    entry.original_path = std::move(original_path);
    entry.filename = extract_filename(entry.original_path);
    entry.expected_size = expected_size;
    entry.expected_checksum = std::move(checksum);
    entry.status = RelinkEntry::Status::Missing;
    entries_.push_back(std::move(entry));
}

void RelinkEngine::check_all() {
    for (auto& entry : entries_) {
        std::error_code ec;
        if (fs::exists(entry.original_path, ec)) {
            // File exists at original location
            if (entry.expected_size > 0) {
                i64 actual_size = static_cast<i64>(fs::file_size(entry.original_path, ec));
                if (actual_size != entry.expected_size) {
                    entry.status = RelinkEntry::Status::Changed;
                    entry.current_path = entry.original_path;
                    continue;
                }
            }
            entry.status = RelinkEntry::Status::Found;
            entry.current_path = entry.original_path;
        } else if (!entry.current_path.empty() && fs::exists(entry.current_path, ec)) {
            // File was previously relinked
            entry.status = RelinkEntry::Status::Moved;
        } else {
            entry.status = RelinkEntry::Status::Missing;
            entry.current_path.clear();
        }
    }
}

Result<i32> RelinkEngine::search_directory(std::string_view search_path) {
    std::error_code ec;
    if (!fs::exists(std::string(search_path), ec))
        return Status::not_found("search directory does not exist: " + std::string(search_path), "relink");

    i32 relinked = 0;

    for (const auto& dir_entry : fs::recursive_directory_iterator(std::string(search_path), ec)) {
        if (!dir_entry.is_regular_file()) continue;

        std::string candidate = dir_entry.path().string();

        for (auto& entry : entries_) {
            if (entry.status == RelinkEntry::Status::Found) continue;

            if (match_file(entry, candidate)) {
                entry.current_path = candidate;
                entry.status = RelinkEntry::Status::Moved;
                ++relinked;
            }
        }
    }

    return relinked;
}

Result<void> RelinkEngine::relink(std::string_view original_path, std::string_view new_path) {
    // Find the entry
    for (auto& entry : entries_) {
        if (entry.original_path == original_path) {
            std::error_code ec;
            if (!fs::exists(std::string(new_path), ec))
                return Status::not_found("target file does not exist: " + std::string(new_path), "relink");

            entry.current_path = std::string(new_path);
            entry.status = RelinkEntry::Status::Moved;
            return {};
        }
    }
    return Status::not_found("no reference found for: " + std::string(original_path), "relink");
}

Result<i32> RelinkEngine::auto_relink(const std::vector<std::string>& search_paths) {
    i32 total_relinked = 0;
    for (const auto& path : search_paths) {
        auto result = search_directory(path);
        if (result.ok()) {
            total_relinked += result.value();
        }
        // If all entries are found, stop early
        if (missing_count() == 0) break;
    }
    return total_relinked;
}

std::vector<const RelinkEntry*> RelinkEngine::missing_entries() const {
    std::vector<const RelinkEntry*> result;
    for (const auto& entry : entries_) {
        if (entry.status == RelinkEntry::Status::Missing)
            result.push_back(&entry);
    }
    return result;
}

std::unordered_map<std::string, std::string> RelinkEngine::relink_map() const {
    std::unordered_map<std::string, std::string> map;
    for (const auto& entry : entries_) {
        if (!entry.current_path.empty() && entry.current_path != entry.original_path) {
            map[entry.original_path] = entry.current_path;
        }
    }
    return map;
}

i32 RelinkEngine::total_count() const {
    return static_cast<i32>(entries_.size());
}

i32 RelinkEngine::found_count() const {
    i32 count = 0;
    for (const auto& e : entries_) {
        if (e.status == RelinkEntry::Status::Found || e.status == RelinkEntry::Status::Moved)
            ++count;
    }
    return count;
}

i32 RelinkEngine::missing_count() const {
    i32 count = 0;
    for (const auto& e : entries_) {
        if (e.status == RelinkEntry::Status::Missing)
            ++count;
    }
    return count;
}

bool RelinkEngine::match_file(const RelinkEntry& entry, std::string_view candidate_path) const {
    // Compare filename (case-insensitive)
    std::string candidate_name = extract_filename(candidate_path);
    if (!iequals(entry.filename, candidate_name)) return false;

    // If expected size is set, verify it
    if (entry.expected_size > 0) {
        std::error_code ec;
        i64 actual_size = static_cast<i64>(fs::file_size(std::string(candidate_path), ec));
        if (ec || actual_size != entry.expected_size) return false;
    }

    return true;
}

} // namespace hola
