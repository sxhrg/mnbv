// hola/ide/editor.h - minimal text editor session model
#pragma once

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/ide/document_model.h"
#include "hola/ide/dirty_tracker.h"
#include "hola/ide/save_audit.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::core {
class LifecycleKernel;
}

namespace hola::ide {

class EditorSessionBridge;

struct EditorIdTag {};
using EditorId = hola::TypedId<EditorIdTag>;

enum class EditorMode : i32 {
    Normal = 0,
    Insert,
    Visual,
    Command,
    ReadOnly,
};

struct EditorCursor {
    u32 line = 0;
    u32 col = 0;
};

struct EditorSelection {
    u32 start_line = 0;
    u32 start_col = 0;
    u32 end_line = 0;
    u32 end_col = 0;
};

class Editor {
public:
    Editor();
    explicit Editor(DocumentType type, std::string path = {});

    EditorId id() const { return id_; }
    EditorMode mode() const { return mode_; }
    const EditorCursor& cursor() const { return cursor_; }
    u32 selection_count() const { return static_cast<u32>(selections_.size()); }
    bool is_dirty() const { return dirty_tracker_.is_dirty(); }

    DocumentModel& document() { return document_; }
    const DocumentModel& document() const { return document_; }
    DirtyTracker& dirty_tracker() { return dirty_tracker_; }
    const DirtyTracker& dirty_tracker() const { return dirty_tracker_; }
    SaveAuditLog& audit_log() { return audit_log_; }
    const SaveAuditLog& audit_log() const { return audit_log_; }
    std::unordered_map<std::string, std::string>& metadata() { return metadata_; }
    const std::unordered_map<std::string, std::string>& metadata() const { return metadata_; }

    Result<void> set_cursor(u32 line, u32 col);
    Result<void> select_range(u32 start_line, u32 start_col, u32 end_line, u32 end_col);
    Result<void> select_all();
    void clear_selection();

    Result<EditRecord> insert_text(std::string text);
    Result<EditRecord> delete_selection();
    Result<EditRecord> undo();
    Result<EditRecord> redo();

    Result<void> load(std::string_view path);
    Result<void> save(std::string_view path, SaveTrigger trigger = SaveTrigger::Manual);

    Status serialize(hola::JsonWriter& writer) const;
    static Result<Editor> deserialize(hola::JsonReader& reader);

private:
    friend class EditorSessionBridge;

    struct RuntimeLifecycleSyncContext {
        core::LifecycleKernel* lifecycle = nullptr;
        std::string binding_key;
        std::string surface = "hola.ide";
        std::string fact_prefix;
    };

    Result<void> apply_forward(const EditRecord& record);
    Result<void> apply_inverse(const EditRecord& record);
    std::string text_in_selection(const EditorSelection& selection) const;
    static EditorCursor advance_cursor(const EditorCursor& start, std::string_view text);
    static void normalize_selection(EditorSelection& selection);
    void clear_selection_internal(bool sync_runtime);
    void bind_runtime_lifecycle_sync(RuntimeLifecycleSyncContext context);
    void clear_runtime_lifecycle_sync();
    void sync_runtime_lifecycle_state_if_configured();

    EditorId id_;
    DocumentModel document_;
    DirtyTracker dirty_tracker_;
    SaveAuditLog audit_log_;
    std::unordered_map<std::string, std::string> metadata_;
    EditorMode mode_ = EditorMode::Normal;
    EditorCursor cursor_;
    std::vector<EditorSelection> selections_;
    RuntimeLifecycleSyncContext runtime_lifecycle_sync_;
};

} // namespace hola::ide
