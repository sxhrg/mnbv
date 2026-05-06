// hola/notebook/notebook_session_bridge.h - lifecycle bridge for notebook sessions
#pragma once

#include "hola/core/lifecycle_bridge.h"
#include "hola/notebook/notebook_session.h"

#include <string>
#include <string_view>

namespace hola::notebook {

struct NotebookWorkspaceEntryView {
    StableId entry_id;
    std::string binding_key;
    std::string surface;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    std::string kernel_name;
    std::string language;
    u32 cell_count = 0;
    u64 execution_count = 0;
    u32 snapshot_count = 0;
    u32 recovery_count = 0;
    std::string metadata_json;
};

std::string notebook_workspace_restore_fact_prefix(std::string_view binding_key,
                                                   const StableId& entry_id);

class NotebookSessionBridge {
public:
    explicit NotebookSessionBridge(NotebookSession* session = nullptr,
                                   core::LifecycleKernel* lifecycle = nullptr);

    void attach_session(NotebookSession* session);
    void attach_lifecycle(core::LifecycleKernel* lifecycle);

    NotebookSession* session() const { return session_; }
    core::LifecycleKernel* lifecycle() const { return bridge_.lifecycle(); }

    NotebookWorkspaceEntryView describe_workspace_entry(
        std::string_view binding_key = {},
        std::string_view surface = "hola.notebook") const;

    Result<void> sync_workspace_entry(std::string_view binding_key = {},
                                      std::string_view surface = "hola.notebook") const;
    Result<void> remove_workspace_entry(std::string_view binding_key = {}) const;
    Result<void> sync_session_facts(std::string_view fact_prefix = "notebook.session",
                                    std::string_view binding_key = {},
                                    std::string_view surface = "hola.notebook") const;

private:
    NotebookSession* session_ = nullptr;
    core::LifecycleBridge bridge_;
};

} // namespace hola::notebook
