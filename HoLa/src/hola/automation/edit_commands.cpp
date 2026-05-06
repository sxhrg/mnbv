// hola/automation/edit_commands.cpp - Concrete editing commands implementation
#include "hola/automation/edit_commands.h"
#include "hola/core/logger.h"

#include <atomic>

namespace hola::automation {

// Unique ID generator for simulated assets/clips
static std::atomic<i64> s_next_id{1000};
static std::string generate_id(const char* prefix) {
    return std::string(prefix) + "_" + std::to_string(s_next_id.fetch_add(1));
}

// ============================================================================
// ImportMediaCommand
// ============================================================================

ImportMediaCommand::ImportMediaCommand(std::string file_path, std::string target_bin)
    : file_path_(std::move(file_path))
    , target_bin_(std::move(target_bin)) {}

std::string ImportMediaCommand::description() const {
    return "Import media: " + file_path_;
}

Result<void> ImportMediaCommand::execute() {
    imported_asset_id_ = generate_id("asset");
    HOLA_INFO("edit_cmd: import_media execute - file='%s' bin='%s' -> asset_id='%s'",
              file_path_.c_str(), target_bin_.c_str(), imported_asset_id_.c_str());
    return {};
}

Result<void> ImportMediaCommand::undo() {
    HOLA_INFO("edit_cmd: import_media undo - removing asset_id='%s'",
              imported_asset_id_.c_str());
    imported_asset_id_.clear();
    return {};
}

// ============================================================================
// AddClipCommand
// ============================================================================

AddClipCommand::AddClipCommand(std::string asset_id, i32 track_index, i64 start_frame)
    : asset_id_(std::move(asset_id))
    , track_index_(track_index)
    , start_frame_(start_frame) {}

std::string AddClipCommand::description() const {
    return "Add clip from " + asset_id_ + " at track " +
           std::to_string(track_index_) + " frame " + std::to_string(start_frame_);
}

Result<void> AddClipCommand::execute() {
    clip_id_ = generate_id("clip");
    HOLA_INFO("edit_cmd: add_clip execute - asset='%s' track=%d frame=%lld -> clip_id='%s'",
              asset_id_.c_str(), track_index_, static_cast<long long>(start_frame_),
              clip_id_.c_str());
    return {};
}

Result<void> AddClipCommand::undo() {
    HOLA_INFO("edit_cmd: add_clip undo - removing clip_id='%s'", clip_id_.c_str());
    clip_id_.clear();
    return {};
}

// ============================================================================
// DeleteClipCommand
// ============================================================================

DeleteClipCommand::DeleteClipCommand(std::string clip_id)
    : clip_id_(std::move(clip_id)) {}

std::string DeleteClipCommand::description() const {
    return "Delete clip " + clip_id_;
}

Result<void> DeleteClipCommand::execute() {
    // In a real implementation, we'd snapshot the clip state before deleting
    asset_id_ = "saved_asset";
    track_index_ = 0;
    start_frame_ = 0;
    duration_frames_ = 100;
    HOLA_INFO("edit_cmd: delete_clip execute - clip_id='%s'", clip_id_.c_str());
    return {};
}

Result<void> DeleteClipCommand::undo() {
    HOLA_INFO("edit_cmd: delete_clip undo - restoring clip_id='%s' asset='%s' track=%d frame=%lld",
              clip_id_.c_str(), asset_id_.c_str(), track_index_,
              static_cast<long long>(start_frame_));
    return {};
}

// ============================================================================
// MoveClipCommand
// ============================================================================

MoveClipCommand::MoveClipCommand(std::string clip_id, i32 new_track, i64 new_start)
    : clip_id_(std::move(clip_id))
    , new_track_(new_track)
    , old_track_(0)
    , new_start_(new_start)
    , old_start_(0) {}

std::string MoveClipCommand::description() const {
    return "Move clip " + clip_id_ + " to track " +
           std::to_string(new_track_) + " frame " + std::to_string(new_start_);
}

bool MoveClipCommand::can_merge(const Command& other) const {
    if (other.name() != "move_clip") return false;
    const auto& move_cmd = static_cast<const MoveClipCommand&>(other);
    return move_cmd.clip_id_ == clip_id_;
}

void MoveClipCommand::merge(const Command& other) {
    const auto& move_cmd = static_cast<const MoveClipCommand&>(other);
    // Keep our old position, take the new position from the merged command
    new_track_ = move_cmd.new_track_;
    new_start_ = move_cmd.new_start_;
}

Result<void> MoveClipCommand::execute() {
    // Save old position (in real impl, read from timeline model)
    // old_track_ and old_start_ are already set from construction or previous state
    HOLA_INFO("edit_cmd: move_clip execute - clip='%s' from track=%d frame=%lld to track=%d frame=%lld",
              clip_id_.c_str(), old_track_, static_cast<long long>(old_start_),
              new_track_, static_cast<long long>(new_start_));
    return {};
}

Result<void> MoveClipCommand::undo() {
    HOLA_INFO("edit_cmd: move_clip undo - clip='%s' back to track=%d frame=%lld",
              clip_id_.c_str(), old_track_, static_cast<long long>(old_start_));
    return {};
}

// ============================================================================
// TrimClipCommand
// ============================================================================

TrimClipCommand::TrimClipCommand(std::string clip_id, Edge edge, i64 new_value)
    : clip_id_(std::move(clip_id))
    , edge_(edge)
    , new_value_(new_value)
    , old_value_(0) {}

std::string TrimClipCommand::description() const {
    const char* edge_str = (edge_ == Edge::In) ? "in" : "out";
    return "Trim clip " + clip_id_ + " " + edge_str + " to " + std::to_string(new_value_);
}

Result<void> TrimClipCommand::execute() {
    // In real impl, read old value from clip model
    const char* edge_str = (edge_ == Edge::In) ? "in" : "out";
    HOLA_INFO("edit_cmd: trim_clip execute - clip='%s' edge=%s old=%lld new=%lld",
              clip_id_.c_str(), edge_str,
              static_cast<long long>(old_value_), static_cast<long long>(new_value_));
    return {};
}

Result<void> TrimClipCommand::undo() {
    const char* edge_str = (edge_ == Edge::In) ? "in" : "out";
    HOLA_INFO("edit_cmd: trim_clip undo - clip='%s' edge=%s restoring to %lld",
              clip_id_.c_str(), edge_str, static_cast<long long>(old_value_));
    return {};
}

// ============================================================================
// SplitClipCommand
// ============================================================================

SplitClipCommand::SplitClipCommand(std::string clip_id, i64 split_frame)
    : clip_id_(std::move(clip_id))
    , split_frame_(split_frame) {}

std::string SplitClipCommand::description() const {
    return "Split clip " + clip_id_ + " at frame " + std::to_string(split_frame_);
}

Result<void> SplitClipCommand::execute() {
    new_clip_id_ = generate_id("clip");
    HOLA_INFO("edit_cmd: split_clip execute - clip='%s' at frame=%lld -> new_clip='%s'",
              clip_id_.c_str(), static_cast<long long>(split_frame_), new_clip_id_.c_str());
    return {};
}

Result<void> SplitClipCommand::undo() {
    HOLA_INFO("edit_cmd: split_clip undo - merging clip='%s' and new_clip='%s'",
              clip_id_.c_str(), new_clip_id_.c_str());
    new_clip_id_.clear();
    return {};
}

// ============================================================================
// ExportMediaCommand
// ============================================================================

ExportMediaCommand::ExportMediaCommand(std::string output_path, std::string format,
                                       i32 width, i32 height)
    : output_path_(std::move(output_path))
    , format_(std::move(format))
    , width_(width)
    , height_(height) {}

std::string ExportMediaCommand::description() const {
    return "Export " + format_ + " " + std::to_string(width_) + "x" +
           std::to_string(height_) + " to " + output_path_;
}

Result<void> ExportMediaCommand::execute() {
    HOLA_INFO("edit_cmd: export_media execute - path='%s' format='%s' %dx%d",
              output_path_.c_str(), format_.c_str(), width_, height_);
    return {};
}

Result<void> ExportMediaCommand::undo() {
    // Export can't truly be undone, but we log the intent
    HOLA_INFO("edit_cmd: export_media undo - (no-op, export file at '%s' remains)",
              output_path_.c_str());
    return {};
}

// ============================================================================
// register_edit_commands
// ============================================================================

void register_edit_commands() {
    auto& reg = CommandRegistry::instance();

    reg.register_command("import_media", []() -> CommandPtr {
        return std::make_unique<ImportMediaCommand>("", "");
    });

    reg.register_command("add_clip", []() -> CommandPtr {
        return std::make_unique<AddClipCommand>("", 0, 0);
    });

    reg.register_command("delete_clip", []() -> CommandPtr {
        return std::make_unique<DeleteClipCommand>("");
    });

    reg.register_command("move_clip", []() -> CommandPtr {
        return std::make_unique<MoveClipCommand>("", 0, 0);
    });

    reg.register_command("trim_clip", []() -> CommandPtr {
        return std::make_unique<TrimClipCommand>("", TrimClipCommand::Edge::In, 0);
    });

    reg.register_command("split_clip", []() -> CommandPtr {
        return std::make_unique<SplitClipCommand>("", 0);
    });

    reg.register_command("export_media", []() -> CommandPtr {
        return std::make_unique<ExportMediaCommand>("", "", 0, 0);
    });

    HOLA_INFO("edit_commands: registered %d built-in edit commands",
              static_cast<int>(reg.registered_commands().size()));
}

} // namespace hola::automation
