// hola/automation/edit_commands.h - Concrete editing commands for timeline
#pragma once

#include "hola/automation/command.h"
#include "hola/core/types.h"
#include <string>

namespace hola::automation {

// Import media command
class ImportMediaCommand : public Command {
public:
    ImportMediaCommand(std::string file_path, std::string target_bin = "");
    std::string name() const override { return "import_media"; }
    std::string description() const override;
    Result<void> execute() override;
    Result<void> undo() override;
private:
    std::string file_path_;
    std::string target_bin_;
    std::string imported_asset_id_;  // for undo
};

// Add clip to timeline command
class AddClipCommand : public Command {
public:
    AddClipCommand(std::string asset_id, i32 track_index, i64 start_frame);
    std::string name() const override { return "add_clip"; }
    std::string description() const override;
    Result<void> execute() override;
    Result<void> undo() override;
private:
    std::string asset_id_;
    i32 track_index_;
    i64 start_frame_;
    std::string clip_id_;  // for undo
};

// Delete clip command
class DeleteClipCommand : public Command {
public:
    explicit DeleteClipCommand(std::string clip_id);
    std::string name() const override { return "delete_clip"; }
    std::string description() const override;
    Result<void> execute() override;
    Result<void> undo() override;
private:
    std::string clip_id_;
    // Store clip state for undo
    std::string asset_id_;
    i32 track_index_ = 0;
    i64 start_frame_ = 0;
    i64 duration_frames_ = 0;
};

// Move clip command
class MoveClipCommand : public Command {
public:
    MoveClipCommand(std::string clip_id, i32 new_track, i64 new_start);
    std::string name() const override { return "move_clip"; }
    std::string description() const override;
    bool can_merge(const Command& other) const override;
    void merge(const Command& other) override;
    Result<void> execute() override;
    Result<void> undo() override;
private:
    std::string clip_id_;
    i32 new_track_, old_track_;
    i64 new_start_, old_start_;
};

// Trim clip command
class TrimClipCommand : public Command {
public:
    enum class Edge { In, Out };
    TrimClipCommand(std::string clip_id, Edge edge, i64 new_value);
    std::string name() const override { return "trim_clip"; }
    std::string description() const override;
    Result<void> execute() override;
    Result<void> undo() override;
private:
    std::string clip_id_;
    Edge edge_;
    i64 new_value_, old_value_;
};

// Split clip command
class SplitClipCommand : public Command {
public:
    SplitClipCommand(std::string clip_id, i64 split_frame);
    std::string name() const override { return "split_clip"; }
    std::string description() const override;
    Result<void> execute() override;
    Result<void> undo() override;
private:
    std::string clip_id_;
    i64 split_frame_;
    std::string new_clip_id_;  // second half after split
};

// Export media command
class ExportMediaCommand : public Command {
public:
    ExportMediaCommand(std::string output_path, std::string format, i32 width, i32 height);
    std::string name() const override { return "export_media"; }
    std::string description() const override;
    Result<void> execute() override;
    Result<void> undo() override;  // can't really undo export, just delete file
private:
    std::string output_path_;
    std::string format_;
    i32 width_, height_;
};

// Register all built-in edit commands with the CommandRegistry
void register_edit_commands();

} // namespace hola::automation
