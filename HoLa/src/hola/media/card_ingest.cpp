#include "hola/media/card_ingest.h"

#include "hola/core/file_io.h"
#include "hola/core/json_writer.h"
#include "hola/core/logger.h"
#include "hola/core/path_utils.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/metadata.h"
#include "hola/media_fmt/sha256.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace hola::media {

namespace {

namespace fs = std::filesystem;
constexpr std::string_view kDefaultManifestFileName = "hola_ingest_manifest.json";

struct CopyFileResult {
    std::string source_sha256;
    std::string destination_sha256;
    i64 bytes_copied = 0;
    bool reused_existing = false;
};

struct CloneRollbackState {
    bool root_created = false;
    bool cleaned = false;
    std::vector<std::string> created_directories;
    std::vector<std::string> created_files;
};

struct ClipHashMember {
    std::string relative_path;
    const CardIngestFileResult* file_result = nullptr;
};

struct ClipRegistrationPlan {
    const CardIngestFileResult* primary_file = nullptr;
    std::string source_relative_path;
    std::string asset_path;
    std::string primary_media_checksum;
    std::string package_checksum;
    i64 primary_media_bytes = 0;
    i64 package_bytes = 0;
    std::vector<std::string> primary_paths;
    std::vector<std::string> companion_paths;
    std::vector<std::string> asset_primary_paths;
    std::vector<std::string> asset_companion_paths;
};

std::string normalize_absolute_path(const fs::path& value) {
    std::error_code ec;
    fs::path absolute = fs::absolute(value, ec);
    if (ec) {
        absolute = value.lexically_normal();
    } else {
        absolute = absolute.lexically_normal();
    }
    return path::normalize(absolute.generic_string());
}

std::string fold_windows_path(std::string_view value) {
    std::string out(value);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return out;
}

bool path_contains(const std::string& parent, const std::string& child) {
    const std::string folded_parent = fold_windows_path(parent);
    const std::string folded_child = fold_windows_path(child);
    if (folded_parent.empty() || folded_child.empty()) {
        return false;
    }
    if (folded_parent == folded_child) {
        return true;
    }
    if (folded_child.size() <= folded_parent.size()) {
        return false;
    }
    if (folded_child.compare(0, folded_parent.size(), folded_parent) != 0) {
        return false;
    }
    return folded_child[folded_parent.size()] == '/';
}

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

std::string sanitize_path_component(std::string_view text, std::string_view fallback) {
    std::string out;
    out.reserve(text.size());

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
                out.push_back('_');
                break;
            default:
                if (static_cast<unsigned char>(ch) < 32u) {
                    out.push_back('_');
                } else {
                    out.push_back(ch);
                }
                break;
        }
    }

    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    if (out.empty()) {
        out.assign(fallback.begin(), fallback.end());
    }
    if (is_reserved_windows_device_name(out)) {
        out.insert(out.begin(), '_');
    }
    return out;
}

void emit_progress(Signal<CardIngestProgress>* progress,
                   CardIngestStage stage,
                   i32 target_index,
                   i32 target_count,
                   i64 file_index,
                   i64 file_count,
                   i64 bytes_done,
                   i64 bytes_total,
                   const std::string& current_source_path,
                   const std::string& current_destination_path,
                   const std::string& message) {
    if (!progress) {
        return;
    }

    CardIngestProgress state;
    state.stage = stage;
    state.target_index = target_index;
    state.target_count = target_count;
    state.file_index = file_index;
    state.file_count = file_count;
    state.bytes_done = bytes_done;
    state.bytes_total = bytes_total;
    state.current_source_path = current_source_path;
    state.current_destination_path = current_destination_path;
    state.message = message;
    progress->emit(state);
}

CardIngestIssue make_issue(const Status& status,
                           CardIngestStage stage,
                           i32 target_index,
                           const std::string& relative_path,
                           const std::string& destination_path,
                           bool fatal) {
    CardIngestIssue issue;
    issue.code = status.code();
    issue.stage = stage;
    issue.target_index = target_index;
    issue.relative_path = relative_path;
    issue.destination_path = destination_path;
    issue.detail = status.to_string();
    issue.fatal = fatal;
    return issue;
}

bool has_successful_clone_result(const CardIngestResult& result) {
    return std::any_of(result.clones.begin(), result.clones.end(), [](const CardIngestCloneResult& clone) {
        return clone.success;
    });
}

Status build_no_successful_clone_status(const CardIngestResult& result) {
    const auto issue_it = std::find_if(result.issues.begin(),
                                       result.issues.end(),
                                       [](const CardIngestIssue& issue) {
                                           return issue.target_index >= 0;
                                       });
    if (issue_it != result.issues.end()) {
        return Status(issue_it->code,
                      "Card ingest failed because no clone target completed successfully: " +
                          issue_it->detail,
                      "media.card_ingest");
    }

    return Status::failed_precondition(
        "Card ingest failed because no clone target completed successfully",
        "media.card_ingest");
}

Result<bool> ensure_directory(const fs::path& directory_path) {
    std::error_code ec;
    if (directory_path.empty()) {
        return false;
    }
    if (fs::exists(directory_path, ec)) {
        if (!fs::is_directory(directory_path, ec)) {
            return Status::failed_precondition(
                "Path exists but is not a directory: " + directory_path.generic_string(),
                "media.card_ingest");
        }
        return false;
    }

    fs::create_directories(directory_path, ec);
    if (ec) {
        return Status::io_error(
            "Failed to create directory: " + directory_path.generic_string(),
            "media.card_ingest");
    }
    return true;
}

void track_created_path(std::vector<std::string>& paths, const fs::path& value) {
    if (value.empty()) {
        return;
    }
    paths.push_back(normalize_absolute_path(value));
}

void reset_clone_file_result(CardIngestCloneFileResult& file) {
    file.sha256.clear();
    file.copied = false;
    file.verified = false;
    file.reused_existing = false;
}

void reset_failed_clone_records(std::vector<CardIngestFileResult>& files, size_t clone_index) {
    for (auto& file : files) {
        if (clone_index >= file.clones.size()) {
            continue;
        }
        reset_clone_file_result(file.clones[clone_index]);
    }
}

Status make_source_changed_status(std::string_view source_root,
                                  std::string_view planned_fingerprint,
                                  std::string_view actual_fingerprint) {
    return Status::failed_precondition(
        "Card ingest source volume changed during clone: " +
            path::normalize(std::string(source_root)) +
            " planned=" + std::string(planned_fingerprint) +
            " actual=" + std::string(actual_fingerprint),
        "media.card_ingest");
}

Result<void> rollback_clone_destination(const std::string& destination_root,
                                        CloneRollbackState& state) {
    if (state.cleaned) {
        return {};
    }

    std::vector<std::string> created_files = state.created_files;
    std::sort(created_files.begin(), created_files.end());
    created_files.erase(std::unique(created_files.begin(), created_files.end()), created_files.end());

    std::error_code ec;
    for (auto it = created_files.rbegin(); it != created_files.rend(); ++it) {
        const fs::path current{*it};
        const bool exists = fs::exists(current, ec);
        if (ec) {
            return Status::io_error(
                "Failed to inspect partial clone file during rollback: " + current.generic_string(),
                "media.card_ingest");
        }
        if (!exists) {
            continue;
        }
        fs::remove(current, ec);
        if (ec) {
            return Status::io_error(
                "Failed to remove partial clone file: " + current.generic_string(),
                "media.card_ingest");
        }
    }

    std::vector<std::string> created_directories = state.created_directories;
    std::sort(created_directories.begin(), created_directories.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.size() != rhs.size()) {
            return lhs.size() > rhs.size();
        }
        return lhs < rhs;
    });
    created_directories.erase(std::unique(created_directories.begin(), created_directories.end()),
                              created_directories.end());

    for (const auto& path_value : created_directories) {
        const fs::path current{path_value};
        const bool exists = fs::exists(current, ec);
        if (ec) {
            return Status::io_error(
                "Failed to inspect partial clone directory during rollback: " + current.generic_string(),
                "media.card_ingest");
        }
        if (!exists) {
            continue;
        }
        if (!fs::is_directory(current, ec)) {
            return Status::failed_precondition(
                "Partial clone rollback expected a directory but found a file: " + current.generic_string(),
                "media.card_ingest");
        }
        if (ec) {
            return Status::io_error(
                "Failed to inspect partial clone directory during rollback: " + current.generic_string(),
                "media.card_ingest");
        }
        if (!fs::is_empty(current, ec)) {
            if (ec) {
                return Status::io_error(
                    "Failed to inspect partial clone directory during rollback: " + current.generic_string(),
                    "media.card_ingest");
            }
            continue;
        }
        fs::remove(current, ec);
        if (ec) {
            return Status::io_error(
                "Failed to remove partial clone directory: " + current.generic_string(),
                "media.card_ingest");
        }
    }

    if (state.root_created && !destination_root.empty()) {
        const fs::path root{destination_root};
        const bool exists = fs::exists(root, ec);
        if (ec) {
            return Status::io_error(
                "Failed to inspect partial clone root during rollback: " + root.generic_string(),
                "media.card_ingest");
        }
        if (exists) {
            if (!fs::is_directory(root, ec)) {
                return Status::failed_precondition(
                    "Partial clone rollback expected a directory root: " + root.generic_string(),
                    "media.card_ingest");
            }
            if (ec) {
                return Status::io_error(
                    "Failed to inspect partial clone root during rollback: " + root.generic_string(),
                    "media.card_ingest");
            }
            if (!fs::is_empty(root, ec)) {
                if (ec) {
                    return Status::io_error(
                        "Failed to inspect partial clone root during rollback: " + root.generic_string(),
                        "media.card_ingest");
                }
                return Status::failed_precondition(
                    "Partial clone rollback left unexpected entries in destination root: " +
                        root.generic_string(),
                    "media.card_ingest");
            }
            fs::remove(root, ec);
            if (ec) {
                return Status::io_error(
                    "Failed to remove partial clone root: " + root.generic_string(),
                    "media.card_ingest");
            }
        }
    }

    state.created_files.clear();
    state.created_directories.clear();
    state.root_created = false;
    state.cleaned = true;
    return {};
}

Result<void> rollback_all_clone_destinations(const CardIngestPlan& plan,
                                             std::vector<CloneRollbackState>& states) {
    Status first_error;
    bool has_error = false;

    for (size_t i = 0; i < states.size() && i < plan.clones.size(); ++i) {
        auto rollback = rollback_clone_destination(plan.clones[i].destination_root, states[i]);
        if (!rollback && !has_error) {
            first_error = rollback.error();
            has_error = true;
        }
    }

    if (has_error) {
        return first_error;
    }
    return {};
}

Result<void> validate_destination_root_chain(const fs::path& destination_root) {
    std::error_code ec;
    for (fs::path current = destination_root; !current.empty();) {
        const bool exists = fs::exists(current, ec);
        if (ec) {
            return Status::io_error(
                "Failed to inspect destination path: " + current.generic_string(),
                "media.card_ingest");
        }

        if (exists) {
            if (!fs::is_directory(current, ec)) {
                return Status::failed_precondition(
                    "Card ingest destination path is blocked by an existing file: " +
                        normalize_absolute_path(current),
                    "media.card_ingest");
            }
            if (ec) {
                return Status::io_error(
                    "Failed to inspect destination path: " + current.generic_string(),
                    "media.card_ingest");
            }
            return {};
        }

        const fs::path parent = current.parent_path();
        if (parent == current) {
            break;
        }
        current = parent;
    }
    return {};
}

Result<void> validate_existing_destination_entry(const fs::path& destination_root,
                                                 const fs::path& relative_path,
                                                 bool expect_directory,
                                                 bool allow_existing_file_reuse,
                                                 i64 expected_file_size) {
    if (relative_path.empty()) {
        return {};
    }

    std::error_code ec;
    fs::path current = destination_root;
    for (auto it = relative_path.begin(); it != relative_path.end(); ++it) {
        current /= *it;

        const bool exists = fs::exists(current, ec);
        if (ec) {
            return Status::io_error(
                "Failed to inspect destination path: " + current.generic_string(),
                "media.card_ingest");
        }
        if (!exists) {
            continue;
        }

        const bool is_last = std::next(it) == relative_path.end();
        const bool is_directory = fs::is_directory(current, ec);
        if (ec) {
            return Status::io_error(
                "Failed to inspect destination path: " + current.generic_string(),
                "media.card_ingest");
        }

        if (!is_last || expect_directory) {
            if (!is_directory) {
                return Status::failed_precondition(
                    "Card ingest destination path is blocked by an existing file: " +
                        normalize_absolute_path(current),
                    "media.card_ingest");
            }
            continue;
        }

        if (is_directory) {
            return Status::failed_precondition(
                "Card ingest destination file path collides with an existing directory: " +
                    normalize_absolute_path(current),
                "media.card_ingest");
        }
        if (!allow_existing_file_reuse) {
            return Status::failed_precondition(
                "Card ingest destination file already exists: " +
                    normalize_absolute_path(current),
                "media.card_ingest");
        }

        if (expected_file_size >= 0) {
            const auto actual_size = static_cast<i64>(fs::file_size(current, ec));
            if (ec) {
                return Status::io_error(
                    "Failed to inspect destination file size: " + current.generic_string(),
                    "media.card_ingest");
            }
            if (actual_size != expected_file_size) {
                return Status::failed_precondition(
                    "Card ingest existing destination file size does not match source for verified reuse: " +
                        normalize_absolute_path(current),
                    "media.card_ingest");
            }
        }
        return {};
    }

    return {};
}

Result<void> validate_existing_destination_layout(const fs::path& destination_root,
                                                  const std::vector<std::string>& directories,
                                                  const std::vector<CardIngestFilePlan>& files,
                                                  bool allow_existing_file_reuse) {
    HOLA_TRY(validate_destination_root_chain(destination_root));

    for (const auto& relative_dir : directories) {
        HOLA_TRY(validate_existing_destination_entry(destination_root,
                                                     fs::path(relative_dir),
                                                     true,
                                                     false,
                                                     -1));
    }
    for (const auto& file_plan : files) {
        HOLA_TRY(validate_existing_destination_entry(destination_root,
                                                     fs::path(file_plan.relative_path),
                                                     false,
                                                     allow_existing_file_reuse,
                                                     file_plan.file_size));
    }
    return {};
}

Result<std::string> hash_file(const fs::path& file_path,
                              size_t block_bytes,
                              CancelToken* cancel) {
    std::ifstream input(file_path, std::ios::binary);
    if (!input.is_open()) {
        return Status::io_error(
            "Failed to open file for hashing: " + file_path.generic_string(),
            "media.card_ingest");
    }

    std::vector<char> buffer(block_bytes);
    media_fmt::Sha256 sha;

    while (input.good()) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Card ingest cancelled", "media.card_ingest");
        }

        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto read_count = static_cast<size_t>(input.gcount());
        if (read_count == 0) {
            break;
        }
        sha.update(buffer.data(), read_count);
    }

    if (input.bad()) {
        return Status::io_error(
            "Failed to read file while hashing: " + file_path.generic_string(),
            "media.card_ingest");
    }

    return sha.final_hex();
}

Result<CopyFileResult> copy_file_with_optional_hash(const fs::path& source_path,
                                                    const fs::path& destination_path,
                                                    size_t block_bytes,
                                                    bool compute_source_hash,
                                                    bool verify_destination,
                                                    bool reuse_verified_existing_file,
                                                    i64 expected_file_size,
                                                    const std::string& expected_source_hash,
                                                    Signal<CardIngestProgress>* progress,
                                                    CardIngestStage stage,
                                                    i32 target_index,
                                                    i32 target_count,
                                                    i64 file_index,
                                                    i64 file_count,
                                                    i64 bytes_done_before,
                                                    i64 bytes_total,
                                                    CancelToken* cancel) {
    auto ensure_parent = ensure_directory(destination_path.parent_path());
    if (!ensure_parent) {
        return ensure_parent.error();
    }

    std::error_code destination_ec;
    const bool destination_exists = fs::exists(destination_path, destination_ec);
    if (destination_ec) {
        return Status::io_error(
            "Failed to inspect destination file: " + destination_path.generic_string(),
            "media.card_ingest");
    }

    if (destination_exists) {
        const bool destination_is_directory = fs::is_directory(destination_path, destination_ec);
        if (destination_ec) {
            return Status::io_error(
                "Failed to inspect destination file: " + destination_path.generic_string(),
                "media.card_ingest");
        }
        if (destination_is_directory) {
            return Status::failed_precondition(
                "Card ingest destination file path collides with an existing directory: " +
                    normalize_absolute_path(destination_path),
                "media.card_ingest");
        }
        if (!reuse_verified_existing_file) {
            return Status::failed_precondition(
                "Card ingest destination file already exists: " +
                    normalize_absolute_path(destination_path),
                "media.card_ingest");
        }

        const auto destination_size = static_cast<i64>(fs::file_size(destination_path, destination_ec));
        if (destination_ec) {
            return Status::io_error(
                "Failed to inspect destination file size: " + destination_path.generic_string(),
                "media.card_ingest");
        }
        if (expected_file_size >= 0 && destination_size != expected_file_size) {
            return Status::failed_precondition(
                "Card ingest existing destination file size does not match source for verified reuse: " +
                    normalize_absolute_path(destination_path),
                "media.card_ingest");
        }

        std::string source_hash = expected_source_hash;
        if (source_hash.empty()) {
            auto source_hash_result = hash_file(source_path, block_bytes, cancel);
            if (!source_hash_result) {
                return source_hash_result.error();
            }
            source_hash = std::move(source_hash_result.value());
        }

        emit_progress(progress,
                      CardIngestStage::Verifying,
                      target_index,
                      target_count,
                      file_index,
                      file_count,
                      bytes_done_before + std::max<i64>(destination_size, 0),
                      bytes_total,
                      path::normalize(source_path.generic_string()),
                      path::normalize(destination_path.generic_string()),
                      "verifying");

        auto destination_hash = hash_file(destination_path, block_bytes, cancel);
        if (!destination_hash) {
            return destination_hash.error();
        }
        if (destination_hash.value() != source_hash) {
            return Status::failed_precondition(
                "Card ingest existing destination file failed verified reuse: " +
                    normalize_absolute_path(destination_path),
                "media.card_ingest");
        }

        CopyFileResult reuse_result;
        reuse_result.source_sha256 = std::move(source_hash);
        reuse_result.destination_sha256 = std::move(destination_hash.value());
        reuse_result.bytes_copied = std::max<i64>(destination_size, 0);
        reuse_result.reused_existing = true;
        return reuse_result;
    }

    std::ifstream input(source_path, std::ios::binary);
    if (!input.is_open()) {
        return Status::io_error(
            "Failed to open source file: " + source_path.generic_string(),
            "media.card_ingest");
    }

    std::ofstream output(destination_path, std::ios::binary | std::ios::trunc);
    if (!output.is_open()) {
        return Status::io_error(
            "Failed to open destination file: " + destination_path.generic_string(),
            "media.card_ingest");
    }

    std::vector<char> buffer(block_bytes);
    media_fmt::Sha256 source_sha;
    CopyFileResult result;

    while (input.good()) {
        if (cancel && cancel->is_cancelled()) {
            output.close();
            input.close();
            std::error_code cleanup_ec;
            fs::remove(destination_path, cleanup_ec);
            return Status::cancelled("Card ingest cancelled", "media.card_ingest");
        }

        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const size_t read_count = static_cast<size_t>(input.gcount());
        if (read_count == 0) {
            break;
        }

        if (compute_source_hash) {
            source_sha.update(buffer.data(), read_count);
        }

        output.write(buffer.data(), static_cast<std::streamsize>(read_count));
        if (!output.good()) {
            output.close();
            input.close();
            std::error_code cleanup_ec;
            fs::remove(destination_path, cleanup_ec);
            return Status::io_error(
                "Failed to write destination file: " + destination_path.generic_string(),
                "media.card_ingest");
        }

        result.bytes_copied += static_cast<i64>(read_count);
        emit_progress(progress,
                      stage,
                      target_index,
                      target_count,
                      file_index,
                      file_count,
                      bytes_done_before + result.bytes_copied,
                      bytes_total,
                      path::normalize(source_path.generic_string()),
                      path::normalize(destination_path.generic_string()),
                      stage == CardIngestStage::Verifying ? "verifying" : "copying");
    }

    output.flush();
    if (!output.good()) {
        output.close();
        input.close();
        std::error_code cleanup_ec;
        fs::remove(destination_path, cleanup_ec);
        return Status::io_error(
            "Failed to flush destination file: " + destination_path.generic_string(),
            "media.card_ingest");
    }

    if (input.bad()) {
        output.close();
        input.close();
        std::error_code cleanup_ec;
        fs::remove(destination_path, cleanup_ec);
        return Status::io_error(
            "Failed to read source file: " + source_path.generic_string(),
            "media.card_ingest");
    }

    output.close();
    input.close();

    if (compute_source_hash) {
        result.source_sha256 = source_sha.final_hex();
    } else {
        result.source_sha256 = expected_source_hash;
    }

    if (verify_destination) {
        emit_progress(progress,
                      CardIngestStage::Verifying,
                      target_index,
                      target_count,
                      file_index,
                      file_count,
                      bytes_done_before + result.bytes_copied,
                      bytes_total,
                      path::normalize(source_path.generic_string()),
                      path::normalize(destination_path.generic_string()),
                      "verifying");

        auto destination_hash = hash_file(destination_path, block_bytes, cancel);
        if (!destination_hash) {
            return destination_hash.error();
        }

        result.destination_sha256 = destination_hash.value();
        if (!result.source_sha256.empty() && result.destination_sha256 != result.source_sha256) {
            return Status::data_loss(
                "SHA-256 mismatch after clone verification: " + destination_path.generic_string(),
                "media.card_ingest");
        }
    }

    return result;
}

std::string pixel_format_name(PixelFormat format) {
    switch (format) {
        case PixelFormat::RGBA8: return "rgba8";
        case PixelFormat::BGRA8: return "bgra8";
        case PixelFormat::RGB8: return "rgb8";
        case PixelFormat::YUV420P: return "yuv420p";
        case PixelFormat::YUV422P: return "yuv422p";
        case PixelFormat::YUV444P: return "yuv444p";
        case PixelFormat::NV12: return "nv12";
        case PixelFormat::YUV420P10: return "yuv420p10";
        case PixelFormat::YUV422P10: return "yuv422p10";
        case PixelFormat::YUV444P10: return "yuv444p10";
        case PixelFormat::RGBA16F: return "rgba16f";
        case PixelFormat::RGB16F: return "rgb16f";
        case PixelFormat::RGBA32F: return "rgba32f";
        case PixelFormat::RGB32F: return "rgb32f";
        case PixelFormat::R32F: return "r32f";
        case PixelFormat::Alpha8: return "alpha8";
        case PixelFormat::Alpha16F: return "alpha16f";
        case PixelFormat::None:
        default: return "unknown";
    }
}

std::string build_member_checksum(const std::vector<ClipHashMember>& members) {
    if (members.empty()) {
        return {};
    }

    media_fmt::Sha256 sha;
    for (const auto& member : members) {
        if (member.file_result == nullptr || member.file_result->source_sha256.empty()) {
            return {};
        }
        sha.update(member.relative_path);
        sha.update("|");
        sha.update(member.file_result->source_sha256);
        sha.update("|");
        sha.update(std::to_string(member.file_result->file_size));
        sha.update("\n");
    }
    return sha.final_hex();
}

void collect_clip_members(
    const std::vector<std::string>& clip_paths,
    std::string_view asset_root,
    const std::unordered_map<std::string, const CardIngestFileResult*>& file_lookup,
    std::vector<std::string>& relative_paths,
    std::vector<std::string>& asset_paths,
    std::vector<ClipHashMember>& hash_members,
    i64& total_bytes,
    const CardIngestFileResult*& first_file) {
    const fs::path asset_root_path{std::string(asset_root)};

    for (const auto& relative_path : clip_paths) {
        const auto file_it = file_lookup.find(relative_path);
        if (file_it == file_lookup.end()) {
            continue;
        }

        const CardIngestFileResult* file_result = file_it->second;
        if (file_result == nullptr) {
            continue;
        }

        relative_paths.push_back(relative_path);
        asset_paths.push_back(path::normalize((asset_root_path / fs::path(relative_path)).generic_string()));
        hash_members.push_back({relative_path, file_result});
        total_bytes += file_result->file_size;
        if (first_file == nullptr) {
            first_file = file_result;
        }
    }
}

ClipRegistrationPlan build_clip_registration_plan(
    const media_fmt::VolumeClipCandidate& clip,
    std::string_view asset_root,
    const std::unordered_map<std::string, const CardIngestFileResult*>& file_lookup) {
    ClipRegistrationPlan registration;
    const CardIngestFileResult* ignored_file = nullptr;

    std::vector<ClipHashMember> primary_members;
    std::vector<ClipHashMember> companion_members;
    collect_clip_members(clip.primary_paths,
                         asset_root,
                         file_lookup,
                         registration.primary_paths,
                         registration.asset_primary_paths,
                         primary_members,
                         registration.primary_media_bytes,
                         registration.primary_file);
    collect_clip_members(clip.companion_paths,
                         asset_root,
                         file_lookup,
                         registration.companion_paths,
                         registration.asset_companion_paths,
                         companion_members,
                         registration.package_bytes,
                         ignored_file);

    registration.package_bytes += registration.primary_media_bytes;
    registration.primary_media_checksum = build_member_checksum(primary_members);

    std::vector<ClipHashMember> package_members = primary_members;
    package_members.insert(package_members.end(), companion_members.begin(), companion_members.end());
    registration.package_checksum = build_member_checksum(package_members);

    if (!registration.primary_paths.empty()) {
        registration.source_relative_path = registration.primary_paths.front();
        registration.asset_path = registration.asset_primary_paths.front();
    } else if (const auto file_it = file_lookup.find(clip.relative_path); file_it != file_lookup.end()) {
        registration.primary_file = file_it->second;
        registration.source_relative_path = clip.relative_path;
        registration.asset_path = path::normalize(
            (fs::path(std::string(asset_root)) / fs::path(clip.relative_path)).generic_string());
    }

    return registration;
}

AssetInfo build_asset_info(const CardIngestFileResult& file_result,
                           const media_fmt::VolumeClipCandidate& clip,
                           const std::string& asset_path,
                           const std::vector<std::string>& primary_asset_paths,
                           i64 import_time,
                           i64 logical_file_size,
                           std::string_view logical_checksum,
                           Status* probe_error = nullptr,
                           std::map<std::string, std::string>* metadata_tags = nullptr) {
    AssetInfo asset;
    asset.name = clip.clip_name.empty() ? fs::path(file_result.relative_path).stem().string() : clip.clip_name;
    asset.source_path = asset_path;
    asset.checksum = logical_checksum.empty() ? file_result.source_sha256 : std::string(logical_checksum);
    asset.file_size = logical_file_size > 0 ? logical_file_size : file_result.file_size;
    asset.import_timestamp = import_time;

    switch (clip.media_class) {
        case media_fmt::VolumeMediaClass::Video:
            asset.media_type = "video";
            break;
        case media_fmt::VolumeMediaClass::Audio:
            asset.media_type = "audio";
            break;
        case media_fmt::VolumeMediaClass::Image:
            asset.media_type = clip.is_image_sequence ? "image_sequence" : "image";
            break;
        case media_fmt::VolumeMediaClass::Metadata:
        case media_fmt::VolumeMediaClass::Unknown:
        default:
            asset.media_type = "media";
            break;
    }

    bool captured_video_stream = false;
    bool captured_audio_stream = false;
    bool any_probe_succeeded = false;
    bool captured_probe_failure = false;
    Status first_probe_failure;

    const auto consume_probe = [&](const media_fmt::MediaMetadata& metadata) {
        if (asset.file_size <= 0 && metadata.file_size > 0) {
            asset.file_size = metadata.file_size;
        }
        const f64 duration_seconds = metadata.duration_seconds;
        if (duration_seconds > 0.0) {
            asset.duration_seconds += duration_seconds;
        }
        if (asset.codec.empty()) {
            asset.codec = media_fmt::get_format_info(metadata.container).name;
        }
        if (metadata_tags != nullptr) {
            metadata_tags->insert(metadata.tags.begin(), metadata.tags.end());
        }

        if (const media_fmt::StreamInfo* video = metadata.first_video_stream()) {
            if (!captured_video_stream) {
                asset.width = video->width;
                asset.height = video->height;
                asset.frame_rate = video->frame_rate;
                asset.pixel_format = video->pixel_format.empty() ? "unknown" : video->pixel_format;
                captured_video_stream = true;
            }
            asset.codec = video->codec_name.empty() ? asset.codec : video->codec_name;
        }
        if (const media_fmt::StreamInfo* audio = metadata.first_audio_stream()) {
            if (!captured_audio_stream) {
                asset.sample_rate = audio->sample_rate;
                asset.channels = audio->channels;
                captured_audio_stream = true;
            }
            if (asset.codec.empty()) {
                asset.codec = audio->codec_name;
            }
        }
    };

    auto probe_path = [&](std::string_view path_value) {
        auto probe = media_fmt::probe(std::string(path_value));
        if (!probe) {
            if (!captured_probe_failure) {
                first_probe_failure = probe.error().with_context(
                    "Media probe failed during asset registration for " + std::string(path_value));
                captured_probe_failure = true;
            }
            return;
        }

        consume_probe(probe.value());
        any_probe_succeeded = true;
    };

    if (!primary_asset_paths.empty()) {
        for (const auto& primary_asset_path : primary_asset_paths) {
            probe_path(primary_asset_path);
        }
    } else {
        probe_path(asset_path);
    }

    if (captured_probe_failure && probe_error != nullptr) {
        *probe_error = first_probe_failure;
    }

    return asset;
}

std::vector<std::pair<std::string, std::string>> sorted_tags(
    const std::unordered_map<std::string, std::string>& tags) {
    std::vector<std::pair<std::string, std::string>> ordered(tags.begin(), tags.end());
    std::sort(ordered.begin(), ordered.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.first < rhs.first;
    });
    return ordered;
}

void write_string_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<std::string>& values) {
    writer.key(key);
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

void write_issue(JsonWriter& writer, const CardIngestIssue& issue) {
    writer.begin_object();
    writer.write("code", std::string_view(status_code_name(issue.code)));
    writer.write("stage", std::string_view(card_ingest_stage_name(issue.stage)));
    writer.write("target_index", static_cast<i64>(issue.target_index));
    writer.write("relative_path", std::string_view(issue.relative_path));
    writer.write("destination_path", std::string_view(issue.destination_path));
    writer.write("detail", std::string_view(issue.detail));
    writer.write("fatal", issue.fatal);
    writer.end_object();
}

void write_clone_target(JsonWriter& writer, const CardCloneTarget& target) {
    writer.begin_object();
    writer.write("root_path", std::string_view(target.root_path));
    writer.write("folder_name", std::string_view(target.folder_name));
    writer.write("label", std::string_view(target.label));
    writer.write("primary", target.primary);
    writer.write("require_verification", target.require_verification);
    writer.write("allow_existing_directory", target.allow_existing_directory);
    writer.write("reuse_verified_existing_files", target.reuse_verified_existing_files);
    writer.end_object();
}

void write_volume_clip(JsonWriter& writer, const media_fmt::VolumeClipCandidate& clip) {
    writer.begin_object();
    writer.write("clip_name", std::string_view(clip.clip_name));
    writer.write("reel_name", std::string_view(clip.reel_name));
    writer.write("relative_path", std::string_view(clip.relative_path));
    writer.write("group_key", std::string_view(clip.group_key));
    writer.write("logical_clip_id", std::string_view(clip.logical_clip_id));
    writer.write("media_class", std::string_view(media_fmt::volume_media_class_name(clip.media_class)));
    writer.write("is_image_sequence", clip.is_image_sequence);
    writer.write("is_spanned", clip.is_spanned);
    writer.write("total_size", clip.total_size);
    writer.write("package_size", clip.package_size);
    writer.write("primary_file_count", static_cast<i64>(clip.primary_file_count));
    writer.write("companion_file_count", static_cast<i64>(clip.companion_file_count));
    write_string_array(writer, "primary_paths", clip.primary_paths);
    write_string_array(writer, "companion_paths", clip.companion_paths);
    writer.end_object();
}

void write_volume_issue(JsonWriter& writer, const media_fmt::VolumeIssue& issue) {
    writer.begin_object();
    writer.write("severity", std::string_view(media_fmt::volume_issue_severity_name(issue.severity)));
    writer.write("code", std::string_view(media_fmt::volume_issue_code_name(issue.code)));
    writer.write("path", std::string_view(issue.path));
    writer.write("detail", std::string_view(issue.detail));
    writer.end_object();
}

void write_volume_inventory(JsonWriter& writer, const media_fmt::VolumeInventory& volume) {
    writer.begin_object();
    writer.write("root_path", std::string_view(volume.root_path));
    writer.write("normalized_root_path", std::string_view(volume.normalized_root_path));
    writer.write("volume_name", std::string_view(volume.volume_name));
    writer.write("reel_name", std::string_view(volume.reel_name));
    writer.write("kind", std::string_view(media_fmt::volume_kind_name(volume.kind)));
    writer.write("layout", std::string_view(media_fmt::volume_layout_name(volume.layout)));
    writer.write("total_bytes", volume.total_bytes);
    writer.write("media_bytes", volume.media_bytes);
    writer.write("file_count", volume.file_count);
    writer.write("directory_count", volume.directory_count);
    writer.write("media_file_count", volume.media_file_count);
    writer.write("hidden_entry_count", volume.hidden_entry_count);
    writer.write("symlink_count", volume.symlink_count);
    writer.write("clip_count", volume.clip_count);
    writer.write("sidecar_file_count", volume.sidecar_file_count);
    writer.write("info_issue_count", volume.info_issue_count);
    writer.write("warning_issue_count", volume.warning_issue_count);
    writer.write("error_issue_count", volume.error_issue_count);
    writer.write("has_video", volume.has_video);
    writer.write("has_audio", volume.has_audio);
    writer.write("has_image", volume.has_image);
    writer.write("has_hidden_files", volume.has_hidden_files);
    writer.write("has_sidecars", volume.has_sidecars);
    writer.write("has_image_sequences", volume.has_image_sequences);
    writer.write("has_symlinks", volume.has_symlinks);
    writer.write("directory_fingerprint", std::string_view(volume.directory_fingerprint));
    write_string_array(writer, "detected_markers", volume.detected_markers);

    writer.key("clips");
    writer.begin_array();
    for (const auto& clip : volume.clips) {
        write_volume_clip(writer, clip);
    }
    writer.end_array();

    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : volume.issues) {
        write_volume_issue(writer, issue);
    }
    writer.end_array();

    writer.key("tags");
    writer.begin_object();
    for (const auto& [key, value] : sorted_tags(volume.tags)) {
        writer.write(key, std::string_view(value));
    }
    writer.end_object();

    writer.end_object();
}

void write_clone_result(JsonWriter& writer, const CardIngestCloneResult& clone) {
    writer.begin_object();
    writer.key("target");
    write_clone_target(writer, clone.target);
    writer.write("destination_root", std::string_view(clone.destination_root));
    writer.write("success", clone.success);
    writer.write("copied_files", clone.copied_files);
    writer.write("verified_files", clone.verified_files);
    writer.write("copied_bytes", clone.copied_bytes);

    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : clone.issues) {
        write_issue(writer, issue);
    }
    writer.end_array();
    writer.end_object();
}

void write_file_result(JsonWriter& writer, const CardIngestFileResult& file) {
    writer.begin_object();
    writer.write("relative_path", std::string_view(file.relative_path));
    writer.write("source_path", std::string_view(file.source_path));
    writer.write("file_size", file.file_size);
    writer.write("is_media", file.is_media);
    writer.write("source_sha256", std::string_view(file.source_sha256));

    writer.key("clones");
    writer.begin_array();
    for (const auto& clone : file.clones) {
        writer.begin_object();
        writer.write("destination_path", std::string_view(clone.destination_path));
        writer.write("sha256", std::string_view(clone.sha256));
        writer.write("copied", clone.copied);
        writer.write("verified", clone.verified);
        writer.write("reused_existing", clone.reused_existing);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
}

void write_asset_record(JsonWriter& writer, const CardIngestAssetRecord& asset) {
    writer.begin_object();
    writer.write("asset_id", std::string_view(asset.asset_id.to_string()));
    writer.write("asset_path", std::string_view(asset.asset_path));
    writer.write("source_relative_path", std::string_view(asset.source_relative_path));
    writer.write("reel_name", std::string_view(asset.reel_name));
    writer.write("clip_name", std::string_view(asset.clip_name));
    writer.write("logical_clip_id", std::string_view(asset.logical_clip_id));
    writer.write("volume_name", std::string_view(asset.volume_name));
    writer.write("volume_kind", std::string_view(asset.volume_kind));
    writer.write("volume_layout", std::string_view(asset.volume_layout));
    writer.write("media_class", std::string_view(asset.media_class));
    writer.write("is_image_sequence", asset.is_image_sequence);
    writer.write("is_spanned", asset.is_spanned);
    writer.write("primary_media_checksum", std::string_view(asset.primary_media_checksum));
    writer.write("package_checksum", std::string_view(asset.package_checksum));
    writer.write("primary_media_bytes", asset.primary_media_bytes);
    writer.write("package_bytes", asset.package_bytes);

    writer.key("asset");
    writer.begin_object();
    writer.write("id", std::string_view(asset.asset.id.to_string()));
    writer.write("name", std::string_view(asset.asset.name));
    writer.write("source_path", std::string_view(asset.asset.source_path));
    writer.write("proxy_path", std::string_view(asset.asset.proxy_path));
    writer.write("checksum", std::string_view(asset.asset.checksum));
    writer.write("file_size", asset.asset.file_size);
    writer.write("import_timestamp", asset.asset.import_timestamp);
    writer.write("media_type", std::string_view(asset.asset.media_type));
    writer.write("width", static_cast<i64>(asset.asset.width));
    writer.write("height", static_cast<i64>(asset.asset.height));
    writer.write("duration_seconds", asset.asset.duration_seconds);
    writer.write("frame_rate", asset.asset.frame_rate);
    writer.write("sample_rate", static_cast<i64>(asset.asset.sample_rate));
    writer.write("channels", static_cast<i64>(asset.asset.channels));
    writer.write("codec", std::string_view(asset.asset.codec));
    writer.write("pixel_format", std::string_view(asset.asset.pixel_format));
    writer.end_object();

    writer.key("metadata_tags");
    writer.begin_object();
    for (const auto& [key, value] : asset.metadata_tags) {
        writer.write(key, std::string_view(value));
    }
    writer.end_object();

    write_string_array(writer, "primary_paths", asset.primary_paths);
    write_string_array(writer, "companion_paths", asset.companion_paths);
    write_string_array(writer, "asset_primary_paths", asset.asset_primary_paths);
    write_string_array(writer, "asset_companion_paths", asset.asset_companion_paths);
    writer.end_object();
}

void write_plan_summary(JsonWriter& writer, const CardIngestPlan& plan) {
    writer.begin_object();
    writer.write("directory_count", static_cast<i64>(plan.directories.size()));
    writer.write("file_count", plan.total_files);
    writer.write("total_bytes", plan.total_bytes);
    write_string_array(writer, "directories", plan.directories);
    writer.end_object();
}

std::string select_asset_root(const CardIngestPlan& plan, const CardIngestResult& result) {
    if (plan.clones.empty()) {
        return plan.volume.normalized_root_path;
    }

    for (size_t i = 0; i < plan.clones.size(); ++i) {
        if (plan.clones[i].target.primary && result.clones[i].success) {
            return plan.clones[i].destination_root;
        }
    }
    for (size_t i = 0; i < plan.clones.size(); ++i) {
        if (result.clones[i].success) {
            return plan.clones[i].destination_root;
        }
    }
    return {};
}

std::string build_manifest_json(const CardIngestResult& result, bool include_manifest_sha) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("ingest_id", std::string_view(result.plan.ingest_id));
    if (include_manifest_sha) {
        writer.write("manifest_sha256", std::string_view(result.manifest_sha256));
    }
    writer.write("started_utc_seconds", result.started_utc_seconds);
    writer.write("finished_utc_seconds", result.finished_utc_seconds);
    writer.write("asset_root", std::string_view(result.asset_root));
    writer.write("assets_registered", result.assets_registered);

    writer.key("plan");
    write_plan_summary(writer, result.plan);

    writer.key("request");
    writer.begin_object();
    writer.write("source_root", std::string_view(result.plan.request.source_root));
    writer.write("ingest_name", std::string_view(result.plan.request.ingest_name));
    writer.write("operator_name", std::string_view(result.plan.request.operator_name));
    writer.write("project_name", std::string_view(result.plan.request.project_name));
    writer.write("note", std::string_view(result.plan.request.note));
    writer.write("preserve_hidden_files", result.plan.request.preserve_hidden_files);
    writer.write("preserve_empty_directories", result.plan.request.preserve_empty_directories);
    writer.write("register_media_assets", result.plan.request.register_media_assets);
    writer.write("reject_empty_volume", result.plan.request.reject_empty_volume);
    writer.write("reject_symlink_entries", result.plan.request.reject_symlink_entries);
    writer.write("reject_inspection_errors", result.plan.request.reject_inspection_errors);
    writer.write("verify_source_stable_after_copy", result.plan.request.verify_source_stable_after_copy);
    writer.write("copy_block_bytes", result.plan.request.copy_block_bytes);
    writer.key("clone_targets");
    writer.begin_array();
    for (const auto& target : result.plan.request.clone_targets) {
        write_clone_target(writer, target);
    }
    writer.end_array();
    writer.end_object();

    writer.key("volume");
    write_volume_inventory(writer, result.plan.volume);

    writer.key("clones");
    writer.begin_array();
    for (const auto& clone : result.clones) {
        write_clone_result(writer, clone);
    }
    writer.end_array();

    writer.key("files");
    writer.begin_array();
    for (const auto& file : result.files) {
        write_file_result(writer, file);
    }
    writer.end_array();

    writer.key("assets");
    writer.begin_array();
    for (const auto& asset : result.assets) {
        write_asset_record(writer, asset);
    }
    writer.end_array();

    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : result.issues) {
        write_issue(writer, issue);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

std::string build_manifest_hash(const CardIngestResult& result) {
    media_fmt::Sha256 sha;
    sha.update(build_manifest_json(result, false));
    return sha.final_hex();
}

void write_default_clone_manifests(const CardIngestResult& result) {
    for (const auto& clone : result.clones) {
        if (!clone.success || clone.destination_root.empty()) {
            continue;
        }

        const std::string manifest_path = path::normalize(
            (fs::path(clone.destination_root) / fs::path(kDefaultManifestFileName)).generic_string());
        auto write_result = CardIngest::write_manifest(result, manifest_path);
        if (!write_result) {
            HOLA_WARN("CardIngest failed to write default manifest to %s: %s",
                      manifest_path.c_str(),
                      write_result.error().to_string().c_str());
        }
    }
}

const media_fmt::VolumeIssue* first_volume_issue_with_severity(
    const media_fmt::VolumeInventory& volume,
    media_fmt::VolumeIssueSeverity severity) {
    const auto issue_it = std::find_if(volume.issues.begin(), volume.issues.end(),
                                       [severity](const media_fmt::VolumeIssue& issue) {
                                           return issue.severity == severity;
                                       });
    return issue_it != volume.issues.end() ? &*issue_it : nullptr;
}

const media_fmt::VolumeIssue* find_volume_issue_by_code(
    const media_fmt::VolumeInventory& volume,
    media_fmt::VolumeIssueCode code) {
    const auto issue_it = std::find_if(volume.issues.begin(), volume.issues.end(),
                                       [code](const media_fmt::VolumeIssue& issue) {
                                           return issue.code == code;
                                       });
    return issue_it != volume.issues.end() ? &*issue_it : nullptr;
}

i64 now_utc_seconds() {
    const auto now = std::chrono::system_clock::now();
    return static_cast<i64>(std::chrono::duration_cast<std::chrono::seconds>(
        now.time_since_epoch()).count());
}

} // namespace

std::string_view card_ingest_stage_name(CardIngestStage stage) {
    switch (stage) {
        case CardIngestStage::Inspecting: return "inspecting";
        case CardIngestStage::Planning: return "planning";
        case CardIngestStage::Copying: return "copying";
        case CardIngestStage::Verifying: return "verifying";
        case CardIngestStage::Registering: return "registering";
        case CardIngestStage::Finished: return "finished";
        default: return "unknown";
    }
}

Result<CardIngestPlan> CardIngest::plan(const CardIngestRequest& request,
                                        Signal<CardIngestProgress>* progress,
                                        CancelToken* cancel) {
    if (request.source_root.empty()) {
        return Status::invalid_argument("Card ingest source_root is empty", "media.card_ingest");
    }
    if (request.copy_block_bytes <= 0) {
        return Status::invalid_argument(
            "Card ingest copy_block_bytes must be positive",
            "media.card_ingest");
    }

    emit_progress(progress,
                  CardIngestStage::Inspecting,
                  0,
                  static_cast<i32>(request.clone_targets.size()),
                  0,
                  0,
                  0,
                  0,
                  request.source_root,
                  {},
                  "inspecting");

    auto volume_result = media_fmt::VolumeInspector::inspect(request.source_root, nullptr, cancel);
    if (!volume_result) {
        return volume_result.error();
    }

    CardIngestPlan plan;
    plan.request = request;
    plan.volume = std::move(volume_result.value());
    plan.ingest_id = StableId::generate().to_string();

    if (request.reject_empty_volume && plan.volume.media_file_count <= 0) {
        const media_fmt::VolumeIssue* issue =
            find_volume_issue_by_code(plan.volume, media_fmt::VolumeIssueCode::EmptyVolume);
        if (issue == nullptr) {
            issue = find_volume_issue_by_code(plan.volume, media_fmt::VolumeIssueCode::NoMediaFiles);
        }
        return Status::failed_precondition(
            issue != nullptr && !issue->detail.empty()
                ? issue->detail
                : "Card ingest source volume contains no recognized media files",
            "media.card_ingest");
    }

    if (request.reject_symlink_entries && plan.volume.has_symlinks) {
        const media_fmt::VolumeIssue* issue =
            find_volume_issue_by_code(plan.volume, media_fmt::VolumeIssueCode::SymlinkEntriesPresent);
        return Status::failed_precondition(
            issue != nullptr && !issue->detail.empty()
                ? issue->detail
                : "Card ingest source volume contains symlink or reparse-point entries",
            "media.card_ingest");
    }

    if (request.reject_inspection_errors && media_fmt::volume_has_errors(plan.volume)) {
        const media_fmt::VolumeIssue* issue =
            first_volume_issue_with_severity(plan.volume, media_fmt::VolumeIssueSeverity::Error);
        return Status::failed_precondition(
            issue != nullptr && !issue->detail.empty()
                ? issue->detail
                : "Card ingest source volume failed inspection",
            "media.card_ingest");
    }

    const fs::path source_root(plan.volume.normalized_root_path);
    std::set<std::string> unique_directories;
    for (const auto& entry : plan.volume.entries) {
        if (entry.is_hidden && !request.preserve_hidden_files) {
            continue;
        }

        if (entry.is_directory) {
            if (request.preserve_empty_directories) {
                unique_directories.insert(entry.relative_path);
            }
            continue;
        }
        if (entry.is_symlink) {
            continue;
        }

        CardIngestFilePlan file_plan;
        file_plan.relative_path = entry.relative_path;
        file_plan.source_path = path::normalize((source_root / fs::path(entry.relative_path)).generic_string());
        file_plan.file_size = entry.size;
        file_plan.is_media = entry.is_media;
        file_plan.is_hidden = entry.is_hidden;
        plan.files.push_back(std::move(file_plan));
        plan.total_bytes += entry.size;
        plan.total_files += 1;

        fs::path current_parent = fs::path(entry.relative_path).parent_path();
        while (!current_parent.empty()) {
            unique_directories.insert(path::normalize(current_parent.generic_string()));
            current_parent = current_parent.parent_path();
        }
    }

    if (request.reject_empty_volume && plan.files.empty()) {
        return Status::failed_precondition(
            "Card ingest selection contains no files after applying source filters",
            "media.card_ingest");
    }

    plan.directories.assign(unique_directories.begin(), unique_directories.end());

    const std::string source_absolute = plan.volume.normalized_root_path;
    std::unordered_set<std::string> destination_roots;
    bool has_primary = false;

    for (const auto& target : request.clone_targets) {
        if (target.root_path.empty()) {
            return Status::invalid_argument("Card ingest clone target root_path is empty", "media.card_ingest");
        }

        CardIngestClonePlan clone_plan;
        clone_plan.target = target;
        has_primary = has_primary || target.primary;

        std::string folder_name = target.folder_name;
        if (folder_name.empty()) {
            if (!request.ingest_name.empty()) {
                folder_name = request.ingest_name;
            } else {
                folder_name = !plan.volume.reel_name.empty() ? plan.volume.reel_name : plan.volume.volume_name;
            }
        }
        folder_name = sanitize_path_component(folder_name, "INGEST");

        const fs::path destination_root = fs::path(target.root_path) / fs::path(folder_name);
        clone_plan.destination_root = normalize_absolute_path(destination_root);

        if (!destination_roots.insert(fold_windows_path(clone_plan.destination_root)).second) {
            return Status::failed_precondition(
                "Duplicate card ingest destination: " + clone_plan.destination_root,
                "media.card_ingest");
        }

        if (path_contains(source_absolute, clone_plan.destination_root) ||
            path_contains(clone_plan.destination_root, source_absolute)) {
            return Status::failed_precondition(
                "Card ingest destination overlaps with source: " + clone_plan.destination_root,
                "media.card_ingest");
        }

        std::error_code ec;
        const fs::path destination_fs(clone_plan.destination_root);
        if (fs::exists(destination_fs, ec)) {
            if (!fs::is_directory(destination_fs, ec)) {
                return Status::failed_precondition(
                    "Card ingest destination exists and is not a directory: " + clone_plan.destination_root,
                    "media.card_ingest");
            }
            if (!target.allow_existing_directory &&
                !target.reuse_verified_existing_files &&
                !fs::is_empty(destination_fs, ec)) {
                return Status::failed_precondition(
                    "Card ingest destination must be empty: " + clone_plan.destination_root,
                    "media.card_ingest");
            }
        }

        auto validate_destination = validate_existing_destination_layout(destination_fs,
                                                                        plan.directories,
                                                                        plan.files,
                                                                        target.reuse_verified_existing_files);
        if (!validate_destination) {
            return validate_destination.error();
        }

        plan.clones.push_back(std::move(clone_plan));
    }

    if (!has_primary && !plan.clones.empty()) {
        plan.clones.front().target.primary = true;
    }

    emit_progress(progress,
                  CardIngestStage::Planning,
                  0,
                  static_cast<i32>(plan.clones.size()),
                  0,
                  plan.total_files,
                  0,
                  plan.total_bytes,
                  plan.volume.normalized_root_path,
                  {},
                  "planning");

    return plan;
}

Result<CardIngestResult> CardIngest::run(const CardIngestRequest& request,
                                         AssetRegistry* registry,
                                         Signal<CardIngestProgress>* progress,
                                         CancelToken* cancel) {
    auto plan_result = plan(request, progress, cancel);
    if (!plan_result) {
        return plan_result.error();
    }
    return run(plan_result.value(), registry, progress, cancel);
}

Result<CardIngestResult> CardIngest::run(const CardIngestPlan& plan,
                                         AssetRegistry* registry,
                                         Signal<CardIngestProgress>* progress,
                                         CancelToken* cancel) {
    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("Card ingest cancelled", "media.card_ingest");
    }

    CardIngestResult result;
    result.plan = plan;
    result.started_utc_seconds = now_utc_seconds();
    result.clones.reserve(plan.clones.size());
    result.files.reserve(plan.files.size());
    std::vector<CloneRollbackState> clone_states(plan.clones.size());

    const auto cancel_ingest = [&](const Status& status) -> Result<CardIngestResult> {
        auto rollback = rollback_all_clone_destinations(plan, clone_states);
        if (!rollback) {
            HOLA_WARN("CardIngest rollback after cancellation failed: %s",
                      rollback.error().to_string().c_str());
        }
        return status;
    };

    const auto rollback_failed_clone = [&](size_t clone_index,
                                           CardIngestStage stage,
                                           std::string_view relative_path,
                                           std::string_view destination_path,
                                           CardIngestFileResult* current_file_result) {
        if (clone_index >= result.clones.size() || clone_index >= clone_states.size()) {
            return;
        }

        reset_failed_clone_records(result.files, clone_index);
        if (current_file_result != nullptr && clone_index < current_file_result->clones.size()) {
            reset_clone_file_result(current_file_result->clones[clone_index]);
        }

        auto& clone_result = result.clones[clone_index];
        auto rollback = rollback_clone_destination(plan.clones[clone_index].destination_root,
                                                  clone_states[clone_index]);
        if (!rollback) {
            auto issue = make_issue(rollback.error(),
                                    stage,
                                    static_cast<i32>(clone_index),
                                    std::string(relative_path),
                                    std::string(destination_path),
                                    true);
            clone_result.issues.push_back(issue);
            result.issues.push_back(issue);
            return;
        }

        clone_result.copied_files = 0;
        clone_result.verified_files = 0;
        clone_result.copied_bytes = 0;
    };

    std::unordered_set<std::string> asset_member_paths;
    if (plan.request.register_media_assets) {
        for (const auto& clip : plan.volume.clips) {
            asset_member_paths.insert(clip.primary_paths.begin(), clip.primary_paths.end());
            asset_member_paths.insert(clip.companion_paths.begin(), clip.companion_paths.end());
        }
    }

    for (size_t clone_index = 0; clone_index < plan.clones.size(); ++clone_index) {
        const auto& clone_plan = plan.clones[clone_index];
        CardIngestCloneResult clone_result;
        clone_result.target = clone_plan.target;
        clone_result.destination_root = clone_plan.destination_root;
        clone_result.success = true;

        auto create_root = ensure_directory(fs::path(clone_plan.destination_root));
        if (!create_root) {
            clone_result.success = false;
            auto issue = make_issue(create_root.error(),
                                    CardIngestStage::Planning,
                                    static_cast<i32>(clone_index),
                                    {},
                                    clone_plan.destination_root,
                                    true);
            clone_result.issues.push_back(issue);
            result.issues.push_back(issue);
        } else {
            clone_states[clone_index].root_created = create_root.value();
        }

        if (clone_result.success) {
            for (const auto& relative_dir : plan.directories) {
                const fs::path directory_path = fs::path(clone_plan.destination_root) / fs::path(relative_dir);
                auto create_dir = ensure_directory(directory_path);
                if (!create_dir) {
                    clone_result.success = false;
                    auto issue = make_issue(create_dir.error(),
                                            CardIngestStage::Planning,
                                            static_cast<i32>(clone_index),
                                            relative_dir,
                                            path::normalize(directory_path.generic_string()),
                                            true);
                    clone_result.issues.push_back(issue);
                    result.issues.push_back(issue);
                    break;
                }
                if (create_dir.value()) {
                    track_created_path(clone_states[clone_index].created_directories, directory_path);
                }
            }
        }

        result.clones.push_back(std::move(clone_result));
        if (!result.clones.back().success) {
            rollback_failed_clone(clone_index, CardIngestStage::Planning, {}, clone_plan.destination_root, nullptr);
        }
    }

    const size_t hash_block_bytes = static_cast<size_t>(std::max<i64>(64 * 1024, plan.request.copy_block_bytes));
    const i64 copy_bytes_total = plan.total_bytes * static_cast<i64>(std::max<size_t>(1, plan.clones.size()));
    i64 copy_bytes_done = 0;

    for (size_t file_index = 0; file_index < plan.files.size(); ++file_index) {
        if (cancel && cancel->is_cancelled()) {
            return cancel_ingest(Status::cancelled("Card ingest cancelled", "media.card_ingest"));
        }

        const auto& file_plan = plan.files[file_index];
        CardIngestFileResult file_result;
        file_result.relative_path = file_plan.relative_path;
        file_result.source_path = file_plan.source_path;
        file_result.file_size = file_plan.file_size;
        file_result.is_media = file_plan.is_media;
        file_result.clones.resize(plan.clones.size());

        std::string source_sha256;
        const bool need_source_hash =
            plan.request.register_media_assets && asset_member_paths.contains(file_plan.relative_path);

        for (size_t clone_index = 0; clone_index < plan.clones.size(); ++clone_index) {
            auto& clone_result = result.clones[clone_index];
            const auto& clone_plan = plan.clones[clone_index];
            auto& clone_file = file_result.clones[clone_index];

            const fs::path destination_path = fs::path(clone_plan.destination_root) / fs::path(file_plan.relative_path);
            clone_file.destination_path = path::normalize(destination_path.generic_string());

            if (!clone_result.success) {
                continue;
            }

            const bool compute_source_hash =
                source_sha256.empty() && (clone_plan.target.require_verification || need_source_hash);
            const bool verify_destination = clone_plan.target.require_verification;
            std::error_code destination_ec;
            const bool destination_preexists = fs::exists(destination_path, destination_ec);
            if (destination_ec) {
                clone_result.success = false;
                auto issue = make_issue(
                    Status::io_error(
                        "Failed to inspect destination file before copy: " + destination_path.generic_string(),
                        "media.card_ingest"),
                    CardIngestStage::Copying,
                    static_cast<i32>(clone_index),
                    file_plan.relative_path,
                    clone_file.destination_path,
                    false);
                clone_result.issues.push_back(issue);
                result.issues.push_back(issue);
                rollback_failed_clone(clone_index,
                                      CardIngestStage::Copying,
                                      file_plan.relative_path,
                                      clone_file.destination_path,
                                      &file_result);
                continue;
            }

            auto copy_result = copy_file_with_optional_hash(
                fs::path(file_plan.source_path),
                destination_path,
                hash_block_bytes,
                compute_source_hash,
                verify_destination,
                clone_plan.target.reuse_verified_existing_files,
                file_plan.file_size,
                source_sha256,
                progress,
                CardIngestStage::Copying,
                static_cast<i32>(clone_index + 1),
                static_cast<i32>(plan.clones.size()),
                static_cast<i64>(file_index + 1),
                plan.total_files,
                copy_bytes_done,
                copy_bytes_total,
                cancel);

            if (!copy_result) {
                if (copy_result.error().code() == StatusCode::Cancelled) {
                    return cancel_ingest(copy_result.error());
                }

                clone_result.success = false;
                const bool verified_reuse_failure =
                    destination_preexists &&
                    clone_plan.target.reuse_verified_existing_files &&
                    copy_result.error().code() == StatusCode::FailedPrecondition;
                const CardIngestStage issue_stage =
                    copy_result.error().code() == StatusCode::DataLoss || verified_reuse_failure
                        ? CardIngestStage::Verifying
                        : CardIngestStage::Copying;
                auto issue = make_issue(copy_result.error(),
                                        issue_stage,
                                        static_cast<i32>(clone_index),
                                        file_plan.relative_path,
                                        clone_file.destination_path,
                                        false);
                clone_result.issues.push_back(issue);
                result.issues.push_back(issue);
                if (!destination_preexists) {
                    track_created_path(clone_states[clone_index].created_files, destination_path);
                }
                rollback_failed_clone(clone_index,
                                      issue_stage,
                                      file_plan.relative_path,
                                      clone_file.destination_path,
                                      &file_result);
                continue;
            }

            const auto& copy_value = copy_result.value();
            copy_bytes_done += copy_value.bytes_copied;
            clone_result.copied_files += 1;
            clone_result.copied_bytes += copy_value.bytes_copied;
            clone_file.copied = true;
            clone_file.reused_existing = copy_value.reused_existing;
            if (!destination_preexists && !copy_value.reused_existing) {
                track_created_path(clone_states[clone_index].created_files, destination_path);
            }

            if (!copy_value.source_sha256.empty()) {
                source_sha256 = copy_value.source_sha256;
            }
            if (!copy_value.destination_sha256.empty()) {
                clone_file.sha256 = copy_value.destination_sha256;
                clone_file.verified = true;
                clone_result.verified_files += 1;
            }
        }

        if (source_sha256.empty() && need_source_hash) {
            auto source_hash = hash_file(fs::path(file_plan.source_path), hash_block_bytes, cancel);
            if (!source_hash) {
                if (source_hash.error().code() == StatusCode::Cancelled) {
                    return cancel_ingest(source_hash.error());
                }
                auto issue = make_issue(source_hash.error(),
                                        CardIngestStage::Verifying,
                                        -1,
                                        file_plan.relative_path,
                                        {},
                                        false);
                result.issues.push_back(issue);
            } else {
                source_sha256 = source_hash.value();
            }
        }

        file_result.source_sha256 = source_sha256;
        result.files.push_back(std::move(file_result));
    }

    if (!plan.clones.empty() && !has_successful_clone_result(result)) {
        return build_no_successful_clone_status(result);
    }

    if (plan.request.verify_source_stable_after_copy &&
        !plan.volume.directory_fingerprint.empty()) {
        emit_progress(progress,
                      CardIngestStage::Verifying,
                      static_cast<i32>(plan.clones.size()),
                      static_cast<i32>(plan.clones.size()),
                      plan.total_files,
                      plan.total_files,
                      copy_bytes_done,
                      copy_bytes_total,
                      plan.volume.normalized_root_path,
                      {},
                      "verifying_source_stability");

        auto post_copy_volume = media_fmt::VolumeInspector::inspect(
            plan.volume.normalized_root_path.empty()
                ? plan.request.source_root
                : plan.volume.normalized_root_path,
            nullptr,
            cancel);
        if (!post_copy_volume) {
            return cancel_ingest(post_copy_volume.error().with_context(
                "Card ingest failed while rechecking source volume after clone"));
        }

        if (post_copy_volume.value().directory_fingerprint != plan.volume.directory_fingerprint) {
            return cancel_ingest(make_source_changed_status(
                plan.volume.normalized_root_path.empty()
                    ? plan.request.source_root
                    : plan.volume.normalized_root_path,
                plan.volume.directory_fingerprint,
                post_copy_volume.value().directory_fingerprint));
        }
    }

    if (plan.request.register_media_assets) {
        if (cancel && cancel->is_cancelled()) {
            return cancel_ingest(Status::cancelled("Card ingest cancelled", "media.card_ingest"));
        }

        emit_progress(progress,
                      CardIngestStage::Registering,
                      0,
                      static_cast<i32>(plan.clones.size()),
                      plan.total_files,
                      plan.total_files,
                      copy_bytes_done,
                      copy_bytes_total,
                      plan.volume.normalized_root_path,
                      {},
                      "registering");

        bool asset_registration_complete = true;
        result.asset_root = select_asset_root(plan, result);
        if (!plan.clones.empty() && result.asset_root.empty()) {
            auto issue = make_issue(
                Status::failed_precondition(
                    "No successful clone available for media asset registration",
                    "media.card_ingest"),
                CardIngestStage::Registering,
                -1,
                {},
                {},
                true);
            result.issues.push_back(issue);
            asset_registration_complete = false;
        } else {
            if (result.asset_root.empty()) {
                result.asset_root = plan.volume.normalized_root_path;
            }

            std::unordered_map<std::string, const CardIngestFileResult*> file_lookup;
            for (const auto& file : result.files) {
                file_lookup[file.relative_path] = &file;
            }

            for (const auto& clip : plan.volume.clips) {
                if (cancel && cancel->is_cancelled()) {
                    return cancel_ingest(Status::cancelled("Card ingest cancelled", "media.card_ingest"));
                }

                ClipRegistrationPlan registration =
                    build_clip_registration_plan(clip, result.asset_root, file_lookup);
                if (registration.primary_file == nullptr ||
                    registration.source_relative_path.empty() ||
                    registration.asset_path.empty()) {
                    continue;
                }

                Status asset_probe_status;
                std::map<std::string, std::string> metadata_tags;
                AssetInfo asset_info = build_asset_info(
                    *registration.primary_file,
                    clip,
                    registration.asset_path,
                    registration.asset_primary_paths,
                    result.started_utc_seconds,
                    registration.package_bytes,
                    registration.package_checksum.empty()
                        ? std::string_view(registration.primary_media_checksum)
                        : std::string_view(registration.package_checksum),
                    &asset_probe_status,
                    &metadata_tags);
                if (!asset_probe_status.ok()) {
                    auto issue = make_issue(asset_probe_status,
                                            CardIngestStage::Registering,
                                            -1,
                                            registration.source_relative_path,
                                            registration.asset_path,
                                            false);
                    result.issues.push_back(issue);
                }

                CardIngestAssetRecord record;
                record.source_relative_path = registration.source_relative_path;
                record.asset_path = registration.asset_path;
                record.reel_name = clip.reel_name;
                record.clip_name = clip.clip_name;
                record.logical_clip_id = clip.logical_clip_id;
                record.volume_name = plan.volume.volume_name;
                record.volume_kind = std::string(media_fmt::volume_kind_name(plan.volume.kind));
                record.volume_layout = std::string(media_fmt::volume_layout_name(plan.volume.layout));
                record.media_class = std::string(media_fmt::volume_media_class_name(clip.media_class));
                record.is_image_sequence = clip.is_image_sequence;
                record.is_spanned = clip.is_spanned;
                record.primary_media_checksum = registration.primary_media_checksum;
                record.package_checksum = registration.package_checksum;
                record.primary_media_bytes = registration.primary_media_bytes;
                record.package_bytes = registration.package_bytes;
                record.primary_paths = std::move(registration.primary_paths);
                record.companion_paths = std::move(registration.companion_paths);
                record.asset_primary_paths = std::move(registration.asset_primary_paths);
                record.asset_companion_paths = std::move(registration.asset_companion_paths);
                record.metadata_tags = std::move(metadata_tags);

                const AssetInfo* existing_asset = registry
                    ? registry->find_by_path(asset_info.source_path)
                    : nullptr;
                if (existing_asset == nullptr && registry != nullptr && !asset_info.checksum.empty()) {
                    existing_asset = registry->find_by_checksum(asset_info.checksum);
                }

                if (existing_asset) {
                    record.asset_id = existing_asset->id;
                    asset_info.id = record.asset_id;
                    record.asset = asset_info;
                    auto update_result = registry->update(record.asset_id, record.asset);
                    if (!update_result) {
                        auto issue = make_issue(update_result.error(),
                                                CardIngestStage::Registering,
                                                -1,
                                                registration.source_relative_path,
                                                registration.asset_path,
                                                true);
                        result.issues.push_back(issue);
                        asset_registration_complete = false;
                    }
                } else if (registry) {
                    record.asset_id = registry->register_asset(asset_info);
                    record.asset = asset_info;
                    record.asset.id = record.asset_id;
                } else {
                    record.asset_id = StableId::generate();
                    record.asset = asset_info;
                    record.asset.id = record.asset_id;
                }

                result.assets.push_back(std::move(record));
            }
        }
        result.assets_registered = asset_registration_complete;
    }

    emit_progress(progress,
                  CardIngestStage::Finished,
                  static_cast<i32>(plan.clones.size()),
                  static_cast<i32>(plan.clones.size()),
                  plan.total_files,
                  plan.total_files,
                  copy_bytes_done,
                  copy_bytes_total,
                  plan.volume.normalized_root_path,
                  {},
                  "finished");

    result.finished_utc_seconds = now_utc_seconds();
    result.manifest_sha256 = build_manifest_hash(result);
    write_default_clone_manifests(result);
    return result;
}

std::string CardIngest::manifest_json(const CardIngestResult& result) {
    return build_manifest_json(result, true);
}

Result<void> CardIngest::write_manifest(const CardIngestResult& result,
                                        std::string_view manifest_path) {
    const fs::path output_path{std::string(manifest_path)};
    auto ensure_parent = ensure_directory(output_path.parent_path());
    if (!ensure_parent) {
        return ensure_parent.error();
    }
    return io::write_text_file(manifest_path, manifest_json(result));
}

} // namespace hola::media
