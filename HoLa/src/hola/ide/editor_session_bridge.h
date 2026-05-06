#pragma once

#include "hola/core/lifecycle_bridge.h"
#include "hola/ide/editor.h"

#include <string>
#include <string_view>

namespace hola::ide {

struct EditorWorkspaceEntryView {
    StableId entry_id;
    std::string binding_key;
    std::string surface;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    DocumentType document_type = DocumentType::PlainText;
    std::string language;
    u32 line_count = 0;
    u64 size_bytes = 0;
    u32 selection_count = 0;
    u32 undo_count = 0;
    u32 redo_count = 0;
    std::string metadata_json;
};

class EditorSessionBridge {
public:
    explicit EditorSessionBridge(Editor* editor = nullptr,
                                 core::LifecycleKernel* lifecycle = nullptr);

    void attach_editor(Editor* editor);
    void attach_lifecycle(core::LifecycleKernel* lifecycle);

    Editor* editor() const { return editor_; }
    core::LifecycleKernel* lifecycle() const { return bridge_.lifecycle(); }

    EditorWorkspaceEntryView describe_workspace_entry(
        std::string_view binding_key = {},
        std::string_view surface = "hola.ide") const;

    Result<void> sync_workspace_entry(std::string_view binding_key = {},
                                      std::string_view surface = "hola.ide");
    Result<void> remove_workspace_entry(std::string_view binding_key = {});
    Result<void> sync_session_facts(std::string_view fact_prefix = "ide.editor");

private:
    Editor* editor_ = nullptr;
    core::LifecycleBridge bridge_;
};

} // namespace hola::ide
