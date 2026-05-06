#pragma once

#include "hola/animation/production_session.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/status.h"
#include "hola/ide/editor.h"
#include "hola/notebook/notebook_session.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace hola::ide {
class EditorCommandContextHost;
}

namespace hola::notebook {
class NotebookSessionContextHost;
}

namespace hola::app {

enum class RestoredWorkspaceKind : i32 {
    Unknown = 0,
    Project,
    Notebook,
    Editor,
    Animation,
};

struct WorkspaceRestorePolicy {
    bool restore_previous_session = true;
    bool explicit_project_requested = false;
    bool prefer_recovery = false;
    bool allow_recovery = true;
};

struct WorkspaceRestoreIssue {
    RestoredWorkspaceKind kind = RestoredWorkspaceKind::Unknown;
    std::string binding_key;
    std::string module;
    std::string surface;
    std::string primary_path;
    std::string recovery_path;
    std::string attempted_path;
    std::string reason;
    bool skipped = false;
};

struct RestoredNotebookWorkspace {
    core::SessionWorkspaceEntry source_entry;
    std::string binding_key;
    std::string surface;
    notebook::NotebookSession session;
    bool restored_from_recovery = false;
};

struct RestoredEditorWorkspace {
    core::SessionWorkspaceEntry source_entry;
    std::string binding_key;
    std::string surface;
    ide::Editor editor;
    bool restored_from_recovery = false;
};

struct RestoredAnimationWorkspace {
    core::SessionWorkspaceEntry source_entry;
    std::string binding_key;
    std::string surface;
    std::unique_ptr<animation::AnimationDocument> document;
    std::unique_ptr<animation::AnimationProductionSession> session;
    bool restored_from_recovery = false;
};

struct DeferredWorkspaceRestore {
    RestoredWorkspaceKind kind = RestoredWorkspaceKind::Unknown;
    core::SessionWorkspaceEntry source_entry;
    std::string surface;
};

struct WorkspaceRestoreSummary {
    i32 restored_notebook_count = 0;
    i32 restored_editor_count = 0;
    i32 restored_animation_count = 0;
    i32 deferred_count = 0;
    i32 skipped_count = 0;
    i32 failed_count = 0;
    i32 removed_stale_count = 0;
};

struct WorkspaceRestoreActivationTarget {
    std::string binding_key;
    std::string panel_host;
    bool from_persisted_context = false;
};

class AnimationWorkspaceContextHost {
public:
    Result<void> attach_animation(std::string_view binding_key,
                                  animation::AnimationDocument* document,
                                  animation::AnimationProductionSession* session);
    Result<void> take_over_panel(std::string_view binding_key, std::string_view panel_host);
    Result<void> remove_animation(std::string_view binding_key);

    animation::AnimationDocument* current_document();
    const animation::AnimationDocument* current_document() const;
    animation::AnimationProductionSession* current_session();
    const animation::AnimationProductionSession* current_session() const;
    std::string_view current_animation_context() const { return active_binding_key_; }
    std::string_view active_panel_host() const { return active_panel_host_; }

private:
    struct TargetEntry {
        std::string binding_key;
        animation::AnimationDocument* document = nullptr;
        animation::AnimationProductionSession* session = nullptr;
    };

    TargetEntry* find_animation(std::string_view binding_key);
    const TargetEntry* find_animation(std::string_view binding_key) const;
    void clear_active_context();

    std::vector<TargetEntry> targets_;
    std::string active_binding_key_;
    std::string active_panel_host_;
};

class WorkspaceRestoreCatalog {
public:
    Result<WorkspaceRestoreSummary> restore(const core::SessionRestorePlan& plan,
                                            const WorkspaceRestorePolicy& policy,
                                            core::LifecycleKernel& lifecycle);
    Result<void> sync_restored_runtime(core::LifecycleKernel& lifecycle);
    Result<void> import_restored_animations(AnimationWorkspaceContextHost& host,
                                            std::string_view active_binding_key = {},
                                            std::string_view panel_host = {});
    Result<void> import_restored_notebooks(notebook::NotebookSessionContextHost& host,
                                           std::string_view active_binding_key = {},
                                           std::string_view panel_host = {});
    Result<void> import_restored_editors(ide::EditorCommandContextHost& host,
                                         std::string_view active_binding_key = {},
                                         std::string_view panel_host = {});
    Result<void> discard_restored_runtime(core::LifecycleKernel& lifecycle);
    WorkspaceRestoreActivationTarget resolve_notebook_activation_target(
        const core::LifecycleKernel* lifecycle,
        std::string_view fallback_panel_host) const;
    WorkspaceRestoreActivationTarget resolve_editor_activation_target(
        const core::LifecycleKernel* lifecycle,
        std::string_view fallback_panel_host) const;
    WorkspaceRestoreActivationTarget resolve_animation_activation_target(
        const core::LifecycleKernel* lifecycle,
        std::string_view fallback_panel_host) const;

    void clear();

    std::string_view preferred_surface() const { return preferred_surface_; }
    std::string_view preferred_notebook_binding_key() const {
        return preferred_notebook_binding_key_;
    }
    std::string_view preferred_editor_binding_key() const {
        return preferred_editor_binding_key_;
    }
    std::string_view preferred_animation_binding_key() const {
        return preferred_animation_binding_key_;
    }
    const std::vector<RestoredNotebookWorkspace>& notebooks() const { return notebooks_; }
    const std::vector<RestoredEditorWorkspace>& editors() const { return editors_; }
    const std::vector<RestoredAnimationWorkspace>& animations() const { return animations_; }
    const std::vector<DeferredWorkspaceRestore>& deferred_entries() const {
        return deferred_entries_;
    }
    const std::vector<WorkspaceRestoreIssue>& issues() const { return issues_; }

private:
    std::string preferred_surface_;
    std::string preferred_notebook_binding_key_;
    std::string preferred_editor_binding_key_;
    std::string preferred_animation_binding_key_;
    std::vector<RestoredNotebookWorkspace> notebooks_;
    std::vector<RestoredEditorWorkspace> editors_;
    std::vector<RestoredAnimationWorkspace> animations_;
    std::vector<DeferredWorkspaceRestore> deferred_entries_;
    std::vector<WorkspaceRestoreIssue> issues_;
};

} // namespace hola::app
