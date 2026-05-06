// hola/ide/dirty_tracker.h - dirty state record (frozen object)
#pragma once

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/types.h"
#include "hola/ide/document_model.h"

#include <string>
#include <vector>

namespace hola::ide {

struct DirtyRecordIdTag {};
using DirtyRecordId = hola::TypedId<DirtyRecordIdTag>;

enum class EditOperation : i32 {
    Insert = 0,
    Delete,
    Replace,
    Paste,
    Cut,
    Undo,
    Redo,
    ExternalChange
};

struct EditRecord {
    EditOperation op = EditOperation::Insert;
    u32 line = 0;
    u32 col = 0;
    u32 end_line = 0;
    u32 end_col = 0;
    std::string old_text;
    std::string new_text;
    i64 timestamp_us = 0;

    Status serialize(hola::JsonWriter& w) const;
    static Result<EditRecord> deserialize(hola::JsonReader& r);
};

class DirtyTracker {
public:
    DirtyTracker();
    explicit DirtyTracker(DocumentId doc_id);

    DirtyRecordId id() const { return id_; }
    DocumentId document_id() const { return document_id_; }
    bool is_dirty() const { return is_dirty_; }
    u64 current_version() const { return current_version_; }
    u64 save_version() const { return save_version_; }
    i64 last_save_us() const { return last_save_us_; }
    bool can_undo() const { return !undo_stack_.empty(); }
    bool can_redo() const { return !redo_stack_.empty(); }
    u32 undo_count() const { return static_cast<u32>(undo_stack_.size()); }
    u32 redo_count() const { return static_cast<u32>(redo_stack_.size()); }
    u32 max_undo_depth() const { return max_undo_depth_; }
    const EditRecord* peek_undo() const { return can_undo() ? &undo_stack_.back() : nullptr; }
    const EditRecord* peek_redo() const { return can_redo() ? &redo_stack_.back() : nullptr; }

    void set_max_undo_depth(u32 depth) { max_undo_depth_ = depth; }

    void record_edit(EditRecord rec);
    Result<EditRecord> undo();
    Result<EditRecord> redo();
    void mark_saved();
    void clear_history();

    Status serialize(hola::JsonWriter& w) const;
    static Result<DirtyTracker> deserialize(hola::JsonReader& r);

private:
    DirtyRecordId id_;
    DocumentId document_id_;
    bool is_dirty_ = false;
    u64 save_version_ = 0;
    u64 current_version_ = 0;
    std::vector<EditRecord> undo_stack_;
    std::vector<EditRecord> redo_stack_;
    i64 last_save_us_ = 0;
    u32 max_undo_depth_ = 1000;
};

} // namespace hola::ide
