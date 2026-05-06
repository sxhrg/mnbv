#include "hola/app/workspace_restore.h"

#include "hola/core/file_io.h"
#include "hola/core/path_utils.h"
#include "hola/ide/command_palette.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::animation;
using namespace hola::app;
using namespace hola::core;
using namespace hola::ide;
using namespace hola::notebook;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

class ScopedEnvVar {
public:
    ScopedEnvVar(const char* name, std::string value) : name_(name) {
#ifdef HOLA_PLATFORM_WINDOWS
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        _putenv_s(name, value.c_str());
#else
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        setenv(name, value.c_str(), 1);
#endif
    }

    ~ScopedEnvVar() {
#ifdef HOLA_PLATFORM_WINDOWS
        _putenv_s(name_.c_str(), had_previous_ ? previous_value_.c_str() : "");
#else
        if (had_previous_) {
            setenv(name_.c_str(), previous_value_.c_str(), 1);
        } else {
            unsetenv(name_.c_str());
        }
#endif
    }

private:
    std::string name_;
    std::string previous_value_;
    bool had_previous_ = false;
};

std::filesystem::path make_runtime_root() {
    auto root = std::filesystem::temp_directory_path() /
        ("hola_app_workspace_restore_smoke_" + StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

void seed_primary_document(AnimationDocument& document) {
    AnimationObject* object = require_ok(
        document.create_object("PrimaryObject", "animation.restore.primary"),
        "create primary animation object");

    const expr::ParameterAddress driver{
        object->object_id,
        "style",
        "driver",
    };
    const expr::ParameterAddress opacity{
        object->object_id,
        "style",
        "opacity",
    };
    require_ok(
        document.object_model().ensure_channel(driver, f64(0.75), expr::ParamType::Double, "driver"),
        "ensure primary driver channel");
    require_ok(
        document.object_model().ensure_channel(opacity, f64(1.0), expr::ParamType::Double, "opacity"),
        "ensure primary opacity channel");
    require_ok(
        document.object_model().set_expression(opacity, "driver * 0.5 + 0.25"),
        "set primary opacity expression");
    require_ok(
        document.object_model().evaluate({}),
        "evaluate primary document");
}

void seed_recovery_document(AnimationDocument& document) {
    AnimationObject* object = require_ok(
        document.create_object("RecoveryObject", "animation.restore.recovery"),
        "create recovery animation object");

    const expr::ParameterAddress driver{
        object->object_id,
        "style",
        "driver",
    };
    const expr::ParameterAddress broken{
        object->object_id,
        "style",
        "broken",
    };
    require_ok(
        document.object_model().ensure_channel(driver, f64(0.5), expr::ParamType::Double, "driver"),
        "ensure recovery driver channel");
    require_ok(
        document.object_model().ensure_channel(broken, f64(1.0), expr::ParamType::Double, "broken"),
        "ensure recovery broken channel");
    require_ok(
        document.object_model().set_expression(broken, "missing_value + driver"),
        "set broken recovery expression");
    require_ok(
        document.object_model().evaluate({}),
        "evaluate recovery document");
    require(document.object_model().last_recovery_count() > 0,
            "recovery document should expose non-zero last_recovery_count");
    require_ok(
        document.create_recovery_point("restore.baseline", "codex", "baseline"),
        "create recovery baseline");
    require_ok(
        document.create_recovery_point("restore.autosave", "codex", "autosave"),
        "create recovery autosave");

    const auto governance = document.governance_report();
    require(governance.last_recovered_binding_count > 0,
            "governance last_recovered_binding_count should be non-zero");
    require(governance.recovery_point_count > governance.last_recovered_binding_count,
            "governance recovery_point_count should remain distinct from last_recovered");
}

void seed_primary_notebook(NotebookSession& session) {
    session.set_title("Notebook Restore Primary");
    const auto code_cell = require_ok(
        session.add_cell(CellType::Code, "value = 21\nvalue * 2"),
        "add primary notebook code cell");
    Cell* cell = session.get_cell(code_cell);
    require(cell != nullptr, "primary notebook code cell missing");
    cell->set_metadata("role", "primary");
    require_ok(
        session.add_cell(CellType::Markdown, "# Primary Notes"),
        "add primary notebook markdown cell");
}

void seed_recovery_notebook(NotebookSession& session) {
    session.set_title("Notebook Restore Recovery");
    const auto code_cell = require_ok(
        session.add_cell(CellType::Code, "restored = 42"),
        "add recovery notebook code cell");
    Cell* cell = session.get_cell(code_cell);
    require(cell != nullptr, "recovery notebook code cell missing");
    cell->set_metadata("role", "recovery");
    require_ok(
        session.add_cell(CellType::Query, "select * from restored_state"),
        "add recovery notebook query cell");
    require_ok(
        session.create_recovery(RecoveryReason::AutoSave),
        "create notebook recovery record");
}

void write_notebook_snapshot(const NotebookSession& session, const std::filesystem::path& path) {
    JsonWriter writer;
    const auto status = session.serialize(writer);
    if (!status.ok()) {
        fail("serialize notebook snapshot: " + status.to_string());
    }
    require_ok(io::write_text_file(path.string(), writer.to_string()),
               "write notebook snapshot");
}

void write_editor_snapshot(const Editor& editor, const std::filesystem::path& path) {
    JsonWriter writer;
    const auto status = editor.serialize(writer);
    if (!status.ok()) {
        fail("serialize editor snapshot: " + status.to_string());
    }
    require_ok(io::write_text_file(path.string(), writer.to_string()),
               "write editor snapshot");
}

void seed_primary_editor(Editor& editor, const std::filesystem::path& primary_path) {
    editor.document().set_language("lua");
    require_ok(editor.insert_text("print('primary editor')\nreturn 1"),
               "seed primary editor text");
    require_ok(editor.save(primary_path.string(), SaveTrigger::Manual),
               "save primary editor file");
}

void seed_recovery_editor(Editor& editor,
                          const std::filesystem::path& primary_path,
                          const std::filesystem::path& recovery_path) {
    require_ok(editor.load(primary_path.string()), "load primary editor file");
    editor.document().set_language("lua");
    require_ok(editor.set_cursor(1, 0), "position editor cursor for recovery snapshot");
    require_ok(editor.insert_text("-- restored branch\n"),
               "insert recovery editor text");
    require_ok(editor.select_range(0, 0, 0, 5),
               "select recovery editor range");
    write_editor_snapshot(editor, recovery_path);
}

void assert_workspace_restore_smoke() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch");

    const auto workspace_root = runtime_root / "workspace";
    std::filesystem::create_directories(workspace_root / "autosave");
    const auto primary_path = workspace_root / "animation_primary.anim.json";
    const auto recovery_path = workspace_root / "autosave" / "animation_recovery.anim.json";
    const auto notebook_primary_path = workspace_root / "notes_primary.hnb.json";
    const auto notebook_recovery_path = workspace_root / "autosave" / "notes_recovery.hnb.json";
    const auto editor_primary_path = workspace_root / "script_primary.lua";
    const auto editor_recovery_path = workspace_root / "autosave" / "script_recovery.editor.json";

    AnimationDocument primary_document("Animation Restore Primary");
    seed_primary_document(primary_document);
    require_ok(primary_document.save_to_json(primary_path.string()), "save primary animation document");

    AnimationDocument recovery_document("Animation Restore Recovery");
    seed_recovery_document(recovery_document);
    require_ok(recovery_document.save_to_json(recovery_path.string()), "save recovery animation document");

    const auto recovery_governance = recovery_document.governance_report();
    require(recovery_governance.last_recovered_binding_count > 0,
            "recovery document last_recovered should be non-zero before restore");

    KernelInfo kernel;
    kernel.type = KernelType::Python;
    kernel.name = "RecoveryKernel";
    kernel.version = "1.0";
    kernel.display_name = "Recovery Kernel";
    kernel.language = "python";

    NotebookSession primary_notebook(kernel, notebook_primary_path.string());
    seed_primary_notebook(primary_notebook);
    require_ok(primary_notebook.save_to_file(notebook_primary_path.string()),
               "save primary notebook");

    NotebookSession recovery_notebook(kernel, notebook_primary_path.string());
    seed_recovery_notebook(recovery_notebook);
    write_notebook_snapshot(recovery_notebook, notebook_recovery_path);

    Editor primary_editor(DocumentType::Script, editor_primary_path.string());
    seed_primary_editor(primary_editor, editor_primary_path);

    Editor recovery_editor(DocumentType::Script, editor_primary_path.string());
    seed_recovery_editor(recovery_editor, editor_primary_path, editor_recovery_path);

    SessionWorkspaceEntry entry;
    entry.binding_key = "animation.document.restore_smoke";
    entry.module = "animation";
    entry.surface = "hola.animation";
    entry.kind = "animation_document";
    entry.display_name = "Animation Restore Smoke";
    entry.primary_path = primary_path.string();
    entry.recovery_path = recovery_path.string();
    entry.modified = true;
    entry.restore_on_launch = true;
    entry.last_recovered = 0;

    SessionWorkspaceEntry notebook_entry;
    notebook_entry.binding_key = "notebook.session.restore_smoke";
    notebook_entry.module = "notebook";
    notebook_entry.surface = "hola.notebook";
    notebook_entry.kind = "notebook";
    notebook_entry.display_name = "Notebook Restore Smoke";
    notebook_entry.primary_path = notebook_primary_path.string();
    notebook_entry.recovery_path = notebook_recovery_path.string();
    notebook_entry.modified = true;
    notebook_entry.restore_on_launch = true;

    SessionWorkspaceEntry editor_entry;
    editor_entry.binding_key = "ide.editor.restore_smoke";
    editor_entry.module = "ide";
    editor_entry.surface = "hola.ide";
    editor_entry.kind = "editor";
    editor_entry.display_name = "Editor Restore Smoke";
    editor_entry.primary_path = editor_primary_path.string();
    editor_entry.recovery_path = editor_recovery_path.string();
    editor_entry.modified = true;
    editor_entry.restore_on_launch = true;

    SessionRestorePlan plan;
    plan.surface = "hola.app";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(entry);
    plan.workspace_entries.push_back(notebook_entry);
    plan.workspace_entries.push_back(editor_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    lifecycle.set_session_fact("workspace.restore.issues.0.reason", "stale issue");
    lifecycle.set_session_fact("workspace.restore.preferred.surface", "stale.surface");
    lifecycle.set_session_fact("workspace.restore.preferred.notebook_binding_key",
                               "stale.notebook");
    lifecycle.set_session_fact("workspace.restore.preferred.editor_binding_key",
                               "stale.editor");
    lifecycle.set_session_fact("workspace.restore.preferred.animation_binding_key",
                               "stale.animation");
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog");

    require(summary.restored_animation_count == 1,
            "restored_animation_count should increase");
    require(summary.restored_editor_count == 1,
            "restored_editor_count should increase");
    require(summary.restored_notebook_count == 1,
            "restored_notebook_count should increase");
    require(summary.failed_count == 0,
            "workspace restore should not report failures");
    require(summary.skipped_count == 0,
            "workspace restore should not report skipped entries");
    require(catalog.animations().size() == 1,
            "catalog should hold exactly one restored animation workspace");
    require(catalog.notebooks().size() == 1,
            "catalog should hold exactly one restored notebook workspace");
    require(catalog.editors().size() == 1,
            "catalog should hold exactly one restored editor workspace");
    require(catalog.issues().empty(),
            "workspace restore smoke should not produce issues");

    const auto& restored = catalog.animations().front();
    require(restored.restored_from_recovery,
            "animation restore should prefer recovery candidate when previous session was unclean");
    require(restored.document != nullptr,
            "restored animation document should be present");
    require(restored.session != nullptr,
            "restored animation production session should be present");

    const auto snapshot = restored.session->snapshot();
    require(snapshot.last_recovered == recovery_governance.last_recovered_binding_count,
            "restored session last_recovered should match recovery document contract");
    require(snapshot.governance.recovery_point_count > snapshot.last_recovered,
            "restored recovery_point_count should remain distinct from last_recovered");

    const auto workspace_entry = lifecycle.workspace_entry(entry.binding_key);
    require(workspace_entry.has_value(),
            "restored workspace entry missing from lifecycle kernel");
    require(workspace_entry->surface == "hola.animation",
            "restored workspace entry surface mismatch");
    require(workspace_entry->kind == "animation_document",
            "restored workspace entry kind mismatch");
    require(workspace_entry->primary_path == path::normalize(primary_path.string()),
            "restored primary path mismatch");
    require(workspace_entry->recovery_path == path::normalize(recovery_path.string()),
            "restored recovery path mismatch");
    require(workspace_entry->last_recovered == snapshot.last_recovered,
            "workspace entry last_recovered should follow animation typed contract");

    const auto& restored_notebook = catalog.notebooks().front();
    require(restored_notebook.binding_key == notebook_entry.binding_key,
            "restored notebook should preserve the resolved binding key for host import");
    require(restored_notebook.surface == "hola.notebook",
            "restored notebook should preserve the resolved surface for host import");
    require(restored_notebook.restored_from_recovery,
            "notebook restore should prefer recovery candidate");
    require(restored_notebook.session.title() == "Notebook Restore Recovery",
            "restored notebook should come from recovery snapshot");
    require(restored_notebook.session.notebook_path() == path::normalize(notebook_primary_path.string()),
            "restored notebook should preserve the primary notebook path");
    require(restored_notebook.session.cell_count() == 2,
            "restored notebook should keep recovery cell count");
    require(restored_notebook.session.recovery_records().size() == 1,
            "restored notebook should keep recovery records");

    const auto notebook_workspace = lifecycle.workspace_entry(notebook_entry.binding_key);
    require(notebook_workspace.has_value(),
            "restored notebook workspace entry missing from lifecycle kernel");
    require(notebook_workspace->surface == "hola.notebook",
            "restored notebook surface mismatch");
    require(notebook_workspace->primary_path == path::normalize(notebook_primary_path.string()),
            "restored notebook primary path mismatch");
    require(!notebook_workspace->recovery_path.empty(),
            "restored notebook recovery path should be rehydrated");
    require(path::is_file(notebook_workspace->recovery_path),
            "restored notebook recovery snapshot should exist on disk");

    NotebookSessionContextHost notebook_host;
    require_ok(
        catalog.import_restored_notebooks(notebook_host,
                                          restored_notebook.binding_key,
                                          "hola.workbench.panel.notebook_restore_smoke"),
        "import restored notebooks into notebook host");
    require(notebook_host.current_notebook_context() == restored_notebook.binding_key,
            "restored notebook import should activate the requested binding");
    require(notebook_host.active_panel_host() == "hola.workbench.panel.notebook_restore_smoke",
            "restored notebook import should preserve the requested panel host");
    require(notebook_host.current_notebook_target() == &catalog.notebooks().front().session,
            "restored notebook import should target the restored notebook session");
    notebook_host.current_notebook_target()->set_metadata("host", "workspace_restore_smoke");
    const auto host_metadata = catalog.notebooks().front().session.metadata().find("host");
    require(host_metadata != catalog.notebooks().front().session.metadata().end() &&
                host_metadata->second == "workspace_restore_smoke",
            "restored notebook host should operate on the restored notebook session");

    const auto& restored_editor = catalog.editors().front();
    require(restored_editor.restored_from_recovery,
            "editor restore should prefer recovery candidate");
    require(restored_editor.binding_key == editor_entry.binding_key,
            "restored editor should preserve the resolved binding key for host import");
    require(restored_editor.surface == "hola.ide",
            "restored editor should preserve the resolved surface for host import");
    require(restored_editor.editor.is_dirty(),
            "restored editor should stay dirty when loaded from recovery snapshot");
    require(restored_editor.editor.document().line_count() == 3,
            "restored editor should keep recovery line count");
    require(restored_editor.editor.document().language() == "lua",
            "restored editor should keep language metadata");
    require(restored_editor.editor.selection_count() == 1,
            "restored editor should keep recovery selection");

    const auto editor_workspace = lifecycle.workspace_entry(editor_entry.binding_key);
    require(editor_workspace.has_value(),
            "restored editor workspace entry missing from lifecycle kernel");
    require(editor_workspace->surface == "hola.ide",
            "restored editor surface mismatch");
    require(editor_workspace->primary_path == path::normalize(editor_primary_path.string()),
            "restored editor primary path mismatch");
    require(!editor_workspace->recovery_path.empty(),
            "restored editor recovery path should be rehydrated");
    require(path::is_file(editor_workspace->recovery_path),
            "restored editor recovery snapshot should exist on disk");

    const std::string fact_prefix = "workspace.restore.entries." + entry.binding_key;
    const std::string notebook_fact_prefix =
        "workspace.restore.entries." + notebook_entry.binding_key;
    const std::string editor_fact_prefix =
        "workspace.restore.entries." + editor_entry.binding_key;
    require(lifecycle.session_fact("workspace.restore.restored_animation_count") == "1",
            "workspace restore animation summary fact mismatch");
    require(lifecycle.session_fact("workspace.restore.restored_notebook_count") == "1",
            "workspace restore notebook summary fact mismatch");
    require(lifecycle.session_fact("workspace.restore.restored_editor_count") == "1",
            "workspace restore editor summary fact mismatch");
    require(lifecycle.session_fact("workspace.restore.preferred.surface") == "hola.app",
            "workspace restore preferred surface fact mismatch");
    require(lifecycle.session_fact("workspace.restore.preferred.notebook_binding_key") ==
                notebook_entry.binding_key,
            "workspace restore preferred notebook binding fact mismatch");
    require(lifecycle.session_fact("workspace.restore.preferred.editor_binding_key") ==
                editor_entry.binding_key,
            "workspace restore preferred editor binding fact mismatch");
    require(lifecycle.session_fact("workspace.restore.preferred.animation_binding_key") ==
                entry.binding_key,
            "workspace restore preferred animation binding fact mismatch");
    require(lifecycle.session_fact(fact_prefix + ".last_recovered") ==
                std::to_string(workspace_entry->last_recovered),
            "workspace restore last_recovered fact mismatch");
    require(lifecycle.session_fact(fact_prefix + ".recovery_point_count") ==
                std::to_string(snapshot.governance.recovery_point_count),
            "workspace restore recovery_point_count fact mismatch");
    require(lifecycle.session_fact(notebook_fact_prefix + ".title") ==
                "Notebook Restore Recovery",
            "workspace restore notebook title fact mismatch");
    require(lifecycle.session_fact(notebook_fact_prefix + ".modified") == "true",
            "workspace restore notebook modified fact mismatch");
    require(lifecycle.session_fact(notebook_fact_prefix + ".cell_count") == "2",
            "workspace restore notebook cell_count fact mismatch");
    require(lifecycle.session_fact(notebook_fact_prefix + ".recovery_count") == "1",
            "workspace restore notebook recovery_count fact mismatch");
    require(lifecycle.session_fact(notebook_fact_prefix + ".recovery_path") ==
                notebook_workspace->recovery_path,
            "workspace restore notebook recovery_path fact mismatch");
    require(lifecycle.session_fact(editor_fact_prefix + ".document_type") == "script",
            "workspace restore editor document_type fact mismatch");
    require(lifecycle.session_fact(editor_fact_prefix + ".line_count") == "3",
            "workspace restore editor line_count fact mismatch");
    require(lifecycle.session_fact(editor_fact_prefix + ".selection_count") == "1",
            "workspace restore editor selection_count fact mismatch");
    require(lifecycle.session_fact(editor_fact_prefix + ".dirty") == "true",
            "workspace restore editor dirty fact mismatch");
    require(lifecycle.session_fact(editor_fact_prefix + ".recovery_path") ==
                editor_workspace->recovery_path,
            "workspace restore editor recovery_path fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.reason").empty(),
            "successful restore should clear stale issue facts");
    require(snapshot.governance.recovery_point_count > workspace_entry->last_recovered,
            "recovery_point_count should remain greater than last_recovered after restore");

    EditorCommandContextHost command_host;
    require_ok(
        catalog.import_restored_editors(command_host,
                                        restored_editor.binding_key,
                                        "hola.workbench.panel.restore_smoke"),
        "import restored editors into command host");
    require(command_host.current_command_context() == restored_editor.binding_key,
            "restored editor import should activate the requested binding");
    require(command_host.active_panel_host() == "hola.workbench.panel.restore_smoke",
            "restored editor import should preserve the requested panel host");
    require(command_host.current_command_target() == &catalog.editors().front().editor,
            "restored editor import should target the restored editor instance");
    require_ok(command_host.execute_command("edit.deselect_all"),
               "execute command through restored editor host");
    require(catalog.editors().front().editor.selection_count() == 0,
            "restored editor host command should operate on the restored editor");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean, "hola_app_workspace_restore_smoke.shutdown"),
        "begin lifecycle shutdown");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_issue_fact_sync() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreIssueFactSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for issue fact sync");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for issue fact sync");

    SessionWorkspaceEntry notebook_entry;
    notebook_entry.binding_key = "notebook.session.issue_fact_smoke";
    notebook_entry.module = "notebook";
    notebook_entry.surface = "hola.notebook";
    notebook_entry.kind = "notebook";
    notebook_entry.display_name = "Notebook Issue Fact Smoke";
    notebook_entry.primary_path = "F:/missing/notebook.hnb.json";
    notebook_entry.recovery_path = "F:/missing/notebook.autosave.hnb.json";
    notebook_entry.restore_on_launch = true;

    SessionRestorePlan plan;
    plan.surface = "hola.app";
    plan.workspace_entries.push_back(notebook_entry);

    WorkspaceRestorePolicy policy;
    policy.restore_previous_session = false;
    policy.explicit_project_requested = true;

    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for issue fact sync");

    require(summary.skipped_count == 1,
            "issue fact sync scenario should skip exactly one entry");
    require(summary.failed_count == 0,
            "issue fact sync scenario should not report failures");
    require(catalog.issues().size() == 1,
            "issue fact sync scenario should surface exactly one issue");
    require(lifecycle.session_fact("workspace.restore.issue_count") == "1",
            "workspace restore issue count fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.kind") == "notebook",
            "workspace restore issue kind fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.binding_key") ==
                notebook_entry.binding_key,
            "workspace restore issue binding_key fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.module") == "notebook",
            "workspace restore issue module fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.surface") == "hola.notebook",
            "workspace restore issue surface fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.primary_path") ==
                notebook_entry.primary_path,
            "workspace restore issue primary_path fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.recovery_path") ==
                notebook_entry.recovery_path,
            "workspace restore issue recovery_path fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.attempted_path").empty(),
            "workspace restore issue attempted_path should stay empty for skipped entries");
    require(lifecycle.session_fact("workspace.restore.issues.0.skipped") == "true",
            "workspace restore issue skipped fact mismatch");
    require(lifecycle.session_fact("workspace.restore.issues.0.reason") ==
                "workspace restore deferred for explicit startup project",
            "workspace restore issue reason fact mismatch");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean,
                                 "hola_app_workspace_restore_issue_fact_smoke.shutdown"),
        "begin lifecycle shutdown for issue fact sync");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown for issue fact sync");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_preserves_failed_entries_with_existing_sources() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreFailedSourceSmoke";
    require_ok(lifecycle.begin_launch(request),
               "begin lifecycle launch for failed-source smoke");
    require_ok(lifecycle.finish_launch(),
               "finish lifecycle launch for failed-source smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto notebook_primary_path = workspace_root / "missing_failed_source.hnb.json";
    const auto notebook_recovery_path =
        autosave_root / "broken_failed_source.hnb.json";
    require_ok(io::write_text_file(notebook_recovery_path.string(), "{broken"),
               "write broken notebook recovery snapshot");

    SessionWorkspaceEntry notebook_entry;
    notebook_entry.binding_key = "notebook.session.failed_source";
    notebook_entry.module = "notebook";
    notebook_entry.surface = "hola.notebook";
    notebook_entry.kind = "notebook";
    notebook_entry.display_name = "Failed Source Notebook";
    notebook_entry.primary_path = notebook_primary_path.string();
    notebook_entry.recovery_path = notebook_recovery_path.string();
    notebook_entry.restore_on_launch = true;
    notebook_entry.modified = true;

    require_ok(lifecycle.upsert_workspace_entry(notebook_entry),
               "seed lifecycle workspace entry for failed-source smoke");

    SessionRestorePlan plan;
    plan.surface = "hola.notebook";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(notebook_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for failed-source smoke");

    require(summary.restored_notebook_count == 0,
            "failed-source smoke should not restore the broken notebook entry");
    require(summary.failed_count == 1,
            "failed-source smoke should record one failed restore");
    require(summary.removed_stale_count == 0,
            "failed-source smoke should not prune entries whose restore source still exists");
    require(catalog.notebooks().empty(),
            "failed-source smoke should leave the notebook catalog empty");
    require(catalog.issues().size() == 1,
            "failed-source smoke should surface a single restore issue");
    require(!catalog.issues().front().reason.empty(),
            "failed-source smoke should record a restore failure reason");
    require(!catalog.issues().front().skipped,
            "failed-source smoke should report a failed restore instead of a skipped restore");
    require(catalog.issues().front().attempted_path ==
                path::normalize(notebook_recovery_path.string()),
            "failed-source smoke should record the attempted recovery path");

    const auto preserved_entry = lifecycle.workspace_entry(notebook_entry.binding_key);
    require(preserved_entry.has_value(),
            "failed-source smoke should preserve the lifecycle workspace entry for retry");
    require(preserved_entry->recovery_path == path::normalize(notebook_recovery_path.string()),
            "failed-source smoke should preserve the lifecycle recovery path");
    require(lifecycle.session_fact("workspace.restore.failed_count") == "1",
            "failed-source smoke should publish the failed restore count");
    require(lifecycle.session_fact("workspace.restore.removed_stale_count") == "0",
            "failed-source smoke should keep removed_stale_count at zero");

    require_ok(lifecycle.begin_shutdown(
                   ExitKind::Clean,
                   "hola_app_workspace_restore_failed_source_smoke.shutdown"),
               "begin lifecycle shutdown for failed-source smoke");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for failed-source smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_defaults_surface_when_no_targets_survive() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreZeroTargetsSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for zero-target smoke");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for zero-target smoke");

    SessionWorkspaceEntry notebook_entry;
    notebook_entry.binding_key = "notebook.session.zero_targets";
    notebook_entry.module = "notebook";
    notebook_entry.surface = "hola.notebook";
    notebook_entry.kind = "notebook";
    notebook_entry.display_name = "Zero Target Notebook";
    notebook_entry.primary_path = "F:/missing/zero_targets_notebook.hnb.json";
    notebook_entry.recovery_path = "F:/missing/zero_targets_notebook.autosave.hnb.json";
    notebook_entry.restore_on_launch = true;
    notebook_entry.modified = true;

    SessionWorkspaceEntry editor_entry;
    editor_entry.binding_key = "ide.editor.zero_targets";
    editor_entry.module = "ide";
    editor_entry.surface = "hola.ide";
    editor_entry.kind = "editor";
    editor_entry.display_name = "Zero Target Editor";
    editor_entry.primary_path = "F:/missing/zero_targets_editor.lua";
    editor_entry.recovery_path = "F:/missing/zero_targets_editor.autosave.json";
    editor_entry.restore_on_launch = true;
    editor_entry.modified = true;

    SessionRestorePlan plan;
    plan.surface = "hola.animation";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(notebook_entry);
    plan.workspace_entries.push_back(editor_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    lifecycle.set_session_fact("workspace.restore.preferred.surface", "stale.surface");
    lifecycle.set_session_fact("workspace.restore.preferred.notebook_binding_key",
                               "stale.notebook");
    lifecycle.set_session_fact("workspace.restore.preferred.editor_binding_key",
                               "stale.editor");
    lifecycle.set_session_fact("workspace.restore.preferred.animation_binding_key",
                               "stale.animation");
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for zero-target smoke");

    require(summary.restored_notebook_count == 0,
            "zero-target smoke should not restore any notebook entries");
    require(summary.restored_editor_count == 0,
            "zero-target smoke should not restore any editor entries");
    require(summary.restored_animation_count == 0,
            "zero-target smoke should not restore any animation entries");
    require(summary.failed_count == 2,
            "zero-target smoke should record one failed restore per missing entry");
    require(summary.removed_stale_count == 2,
            "zero-target smoke should prune both missing workspace entries");
    require(catalog.notebooks().empty(),
            "zero-target smoke should leave the notebook catalog empty");
    require(catalog.editors().empty(),
            "zero-target smoke should leave the editor catalog empty");
    require(catalog.animations().empty(),
            "zero-target smoke should leave the animation catalog empty");
    require(catalog.preferred_surface() == "hola.workbench",
            "zero-target smoke should fall back to the default shell surface");
    require(catalog.preferred_notebook_binding_key().empty(),
            "zero-target smoke should clear stale preferred notebook bindings");
    require(catalog.preferred_editor_binding_key().empty(),
            "zero-target smoke should clear stale preferred editor bindings");
    require(catalog.preferred_animation_binding_key().empty(),
            "zero-target smoke should clear stale preferred animation bindings");
    require(lifecycle.session_fact("workspace.restore.plan.surface") == "hola.animation",
            "zero-target smoke should preserve the original restore-plan surface");
    require(lifecycle.session_fact("workspace.restore.preferred.surface") == "hola.workbench",
            "zero-target smoke should publish the default shell preferred surface");
    require(lifecycle.session_fact("workspace.restore.preferred.notebook_binding_key").empty(),
            "zero-target smoke should clear stale preferred notebook facts");
    require(lifecycle.session_fact("workspace.restore.preferred.editor_binding_key").empty(),
            "zero-target smoke should clear stale preferred editor facts");
    require(lifecycle.session_fact("workspace.restore.preferred.animation_binding_key").empty(),
            "zero-target smoke should clear stale preferred animation facts");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean,
                                 "hola_app_workspace_restore_zero_targets_smoke.shutdown"),
        "begin lifecycle shutdown for zero-target smoke");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown for zero-target smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_prefers_recent_entries() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreRecentOrderSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for recent order smoke");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for recent order smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto older_primary_path = workspace_root / "older.lua";
    const auto older_recovery_path = autosave_root / "older.editor.json";
    const auto recent_primary_path = workspace_root / "recent.lua";
    const auto recent_recovery_path = autosave_root / "recent.editor.json";

    Editor older_editor(DocumentType::Script, older_primary_path.string());
    seed_primary_editor(older_editor, older_primary_path);
    seed_recovery_editor(older_editor, older_primary_path, older_recovery_path);

    Editor recent_editor(DocumentType::Script, recent_primary_path.string());
    seed_primary_editor(recent_editor, recent_primary_path);
    seed_recovery_editor(recent_editor, recent_primary_path, recent_recovery_path);

    SessionWorkspaceEntry older_entry;
    older_entry.binding_key = "ide.editor.restore_order.older";
    older_entry.module = "ide";
    older_entry.surface = "hola.ide";
    older_entry.kind = "editor";
    older_entry.display_name = "Older Editor";
    older_entry.primary_path = older_primary_path.string();
    older_entry.recovery_path = older_recovery_path.string();
    older_entry.modified = true;
    older_entry.restore_on_launch = true;
    older_entry.last_touched_at = 100;

    SessionWorkspaceEntry recent_entry;
    recent_entry.binding_key = "ide.editor.restore_order.recent";
    recent_entry.module = "ide";
    recent_entry.surface = "hola.ide";
    recent_entry.kind = "editor";
    recent_entry.display_name = "Recent Editor";
    recent_entry.primary_path = recent_primary_path.string();
    recent_entry.recovery_path = recent_recovery_path.string();
    recent_entry.modified = true;
    recent_entry.restore_on_launch = true;
    recent_entry.last_touched_at = 200;

    SessionRestorePlan plan;
    plan.surface = "hola.app";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(older_entry);
    plan.workspace_entries.push_back(recent_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for recent order smoke");

    require(summary.restored_editor_count == 2,
            "recent order smoke should restore both editor entries");
    require(catalog.editors().size() == 2,
            "recent order smoke should expose two restored editors");
    require(catalog.editors().front().binding_key == recent_entry.binding_key,
            "restore should prefer the most recently touched editor first");
    require(catalog.editors().back().binding_key == older_entry.binding_key,
            "restore should keep the older editor after the more recent entry");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean,
                                 "hola_app_workspace_restore_recent_order_smoke.shutdown"),
        "begin lifecycle shutdown for recent order smoke");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown for recent order smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_preserves_input_order_for_equal_recent_entries() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreEqualOrderSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for equal order smoke");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for equal order smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto first_primary_path = workspace_root / "first.lua";
    const auto first_recovery_path = autosave_root / "first.editor.json";
    const auto second_primary_path = workspace_root / "second.lua";
    const auto second_recovery_path = autosave_root / "second.editor.json";

    Editor first_editor(DocumentType::Script, first_primary_path.string());
    seed_primary_editor(first_editor, first_primary_path);
    seed_recovery_editor(first_editor, first_primary_path, first_recovery_path);

    Editor second_editor(DocumentType::Script, second_primary_path.string());
    seed_primary_editor(second_editor, second_primary_path);
    seed_recovery_editor(second_editor, second_primary_path, second_recovery_path);

    SessionWorkspaceEntry first_entry;
    first_entry.binding_key = "ide.editor.restore_order.first";
    first_entry.module = "ide";
    first_entry.surface = "hola.ide";
    first_entry.kind = "editor";
    first_entry.display_name = "First Editor";
    first_entry.primary_path = first_primary_path.string();
    first_entry.recovery_path = first_recovery_path.string();
    first_entry.modified = true;
    first_entry.restore_on_launch = true;
    first_entry.last_touched_at = 200;

    SessionWorkspaceEntry second_entry;
    second_entry.binding_key = "ide.editor.restore_order.second";
    second_entry.module = "ide";
    second_entry.surface = "hola.ide";
    second_entry.kind = "editor";
    second_entry.display_name = "Second Editor";
    second_entry.primary_path = second_primary_path.string();
    second_entry.recovery_path = second_recovery_path.string();
    second_entry.modified = true;
    second_entry.restore_on_launch = true;
    second_entry.last_touched_at = 200;

    SessionRestorePlan plan;
    plan.surface = "hola.app";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(first_entry);
    plan.workspace_entries.push_back(second_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for equal order smoke");

    require(summary.restored_editor_count == 2,
            "equal order smoke should restore both editor entries");
    require(catalog.editors().size() == 2,
            "equal order smoke should expose two restored editors");
    require(catalog.editors().front().binding_key == first_entry.binding_key,
            "restore should keep the original entry order when last_touched_at matches");
    require(catalog.editors().back().binding_key == second_entry.binding_key,
            "restore should keep the later input entry after the earlier one when timestamps match");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean,
                                 "hola_app_workspace_restore_equal_order_smoke.shutdown"),
        "begin lifecycle shutdown for equal order smoke");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown for equal order smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_default_activation_uses_preferred_bindings() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreDefaultActivationSmoke";
    require_ok(lifecycle.begin_launch(request),
               "begin lifecycle launch for default activation smoke");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for default activation smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    KernelInfo kernel;
    kernel.type = KernelType::Python;
    kernel.name = "DefaultActivationKernel";
    kernel.version = "1.0";
    kernel.display_name = "Default Activation Kernel";
    kernel.language = "python";

    const auto matching_notebook_primary_path = workspace_root / "matching_surface.hnb.json";
    const auto matching_notebook_recovery_path =
        autosave_root / "matching_surface.autosave.hnb.json";
    NotebookSession matching_primary_notebook(kernel, matching_notebook_primary_path.string());
    seed_primary_notebook(matching_primary_notebook);
    require_ok(matching_primary_notebook.save_to_file(matching_notebook_primary_path.string()),
               "save matching-surface primary notebook");
    NotebookSession matching_recovery_notebook(kernel, matching_notebook_primary_path.string());
    seed_recovery_notebook(matching_recovery_notebook);
    matching_recovery_notebook.set_title("Notebook Surface Match");
    write_notebook_snapshot(matching_recovery_notebook, matching_notebook_recovery_path);

    const auto secondary_notebook_primary_path = workspace_root / "secondary_surface.hnb.json";
    const auto secondary_notebook_recovery_path =
        autosave_root / "secondary_surface.autosave.hnb.json";
    NotebookSession secondary_primary_notebook(kernel, secondary_notebook_primary_path.string());
    seed_primary_notebook(secondary_primary_notebook);
    require_ok(secondary_primary_notebook.save_to_file(secondary_notebook_primary_path.string()),
               "save secondary-surface primary notebook");
    NotebookSession secondary_recovery_notebook(kernel, secondary_notebook_primary_path.string());
    seed_recovery_notebook(secondary_recovery_notebook);
    secondary_recovery_notebook.set_title("Notebook Surface Secondary");
    write_notebook_snapshot(secondary_recovery_notebook, secondary_notebook_recovery_path);

    const auto older_editor_primary_path = workspace_root / "older_default.lua";
    const auto older_editor_recovery_path = autosave_root / "older_default.editor.json";
    Editor older_editor(DocumentType::Script, older_editor_primary_path.string());
    seed_primary_editor(older_editor, older_editor_primary_path);
    seed_recovery_editor(older_editor, older_editor_primary_path, older_editor_recovery_path);

    const auto recent_editor_primary_path = workspace_root / "recent_default.lua";
    const auto recent_editor_recovery_path = autosave_root / "recent_default.editor.json";
    Editor recent_editor(DocumentType::Script, recent_editor_primary_path.string());
    seed_primary_editor(recent_editor, recent_editor_primary_path);
    seed_recovery_editor(recent_editor, recent_editor_primary_path, recent_editor_recovery_path);

    SessionWorkspaceEntry secondary_notebook_entry;
    secondary_notebook_entry.binding_key = "notebook.session.default_activation.secondary";
    secondary_notebook_entry.module = "notebook";
    secondary_notebook_entry.surface = "hola.notebook.secondary";
    secondary_notebook_entry.kind = "notebook";
    secondary_notebook_entry.display_name = "Secondary Notebook";
    secondary_notebook_entry.primary_path = secondary_notebook_primary_path.string();
    secondary_notebook_entry.recovery_path = secondary_notebook_recovery_path.string();
    secondary_notebook_entry.modified = true;
    secondary_notebook_entry.restore_on_launch = true;
    secondary_notebook_entry.last_touched_at = 400;

    SessionWorkspaceEntry matching_notebook_entry;
    matching_notebook_entry.binding_key = "notebook.session.default_activation.matching";
    matching_notebook_entry.module = "notebook";
    matching_notebook_entry.surface = "hola.notebook";
    matching_notebook_entry.kind = "notebook";
    matching_notebook_entry.display_name = "Matching Notebook";
    matching_notebook_entry.primary_path = matching_notebook_primary_path.string();
    matching_notebook_entry.recovery_path = matching_notebook_recovery_path.string();
    matching_notebook_entry.modified = true;
    matching_notebook_entry.restore_on_launch = true;
    matching_notebook_entry.last_touched_at = 300;

    SessionWorkspaceEntry older_editor_entry;
    older_editor_entry.binding_key = "ide.editor.default_activation.older";
    older_editor_entry.module = "ide";
    older_editor_entry.surface = "hola.ide";
    older_editor_entry.kind = "editor";
    older_editor_entry.display_name = "Older Default Editor";
    older_editor_entry.primary_path = older_editor_primary_path.string();
    older_editor_entry.recovery_path = older_editor_recovery_path.string();
    older_editor_entry.modified = true;
    older_editor_entry.restore_on_launch = true;
    older_editor_entry.last_touched_at = 100;

    SessionWorkspaceEntry recent_editor_entry;
    recent_editor_entry.binding_key = "ide.editor.default_activation.recent";
    recent_editor_entry.module = "ide";
    recent_editor_entry.surface = "hola.ide";
    recent_editor_entry.kind = "editor";
    recent_editor_entry.display_name = "Recent Default Editor";
    recent_editor_entry.primary_path = recent_editor_primary_path.string();
    recent_editor_entry.recovery_path = recent_editor_recovery_path.string();
    recent_editor_entry.modified = true;
    recent_editor_entry.restore_on_launch = true;
    recent_editor_entry.last_touched_at = 500;

    SessionRestorePlan plan;
    plan.surface = "hola.notebook";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(secondary_notebook_entry);
    plan.workspace_entries.push_back(matching_notebook_entry);
    plan.workspace_entries.push_back(older_editor_entry);
    plan.workspace_entries.push_back(recent_editor_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for default activation smoke");

    require(summary.restored_notebook_count == 2,
            "default activation smoke should restore both notebooks");
    require(summary.restored_editor_count == 2,
            "default activation smoke should restore both editors");
    require(catalog.preferred_surface() == "hola.notebook",
            "default activation smoke should keep the restore plan surface");
    require(catalog.notebooks().front().binding_key == secondary_notebook_entry.binding_key,
            "default activation smoke should still order notebooks by last_touched_at");
    require(catalog.preferred_notebook_binding_key() == matching_notebook_entry.binding_key,
            "default activation smoke should prefer the notebook whose surface matches the restore "
            "surface");
    require(catalog.preferred_editor_binding_key() == recent_editor_entry.binding_key,
            "default activation smoke should fall back to the first restored editor");
    require(catalog.preferred_animation_binding_key().empty(),
            "default activation smoke should leave animation preference empty");

    const NotebookSession* matching_notebook_session = nullptr;
    for (const auto& restored : catalog.notebooks()) {
        if (restored.binding_key == matching_notebook_entry.binding_key) {
            matching_notebook_session = &restored.session;
            break;
        }
    }
    require(matching_notebook_session != nullptr,
            "default activation smoke should expose the preferred notebook session");

    NotebookSessionContextHost notebook_host;
    require_ok(catalog.import_restored_notebooks(
                   notebook_host,
                   {},
                   "hola.workbench.panel.default_notebook_activation_smoke"),
               "default activation smoke should auto-activate the preferred notebook");
    require(notebook_host.current_notebook_context() == matching_notebook_entry.binding_key,
            "default activation smoke should activate the surface-matching notebook by default");
    require(notebook_host.current_notebook_target() == matching_notebook_session,
            "default activation smoke should route notebook host commands to the preferred "
            "notebook");

    const Editor* recent_editor_target = nullptr;
    for (const auto& restored : catalog.editors()) {
        if (restored.binding_key == recent_editor_entry.binding_key) {
            recent_editor_target = &restored.editor;
            break;
        }
    }
    require(recent_editor_target != nullptr,
            "default activation smoke should expose the preferred editor instance");

    EditorCommandContextHost command_host;
    require_ok(catalog.import_restored_editors(
                   command_host,
                   {},
                   "hola.workbench.panel.default_editor_activation_smoke"),
               "default activation smoke should auto-activate the preferred editor");
    require(command_host.current_command_context() == recent_editor_entry.binding_key,
            "default activation smoke should activate the first restored editor by default");
    require(command_host.current_command_target() == recent_editor_target,
            "default activation smoke should route editor commands to the preferred editor");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean,
                                 "hola_app_workspace_restore_default_activation_smoke.shutdown"),
        "begin lifecycle shutdown for default activation smoke");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown for default activation smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_resolves_persisted_activation_targets() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    constexpr std::string_view kPersistedNotebookPanelHost =
        "hola.workbench.panel.persisted_restore.notebook";
    constexpr std::string_view kPersistedEditorPanelHost =
        "hola.workbench.panel.persisted_restore.editor.stale";

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestorePersistedActivationSmoke";
    require_ok(lifecycle.begin_launch(request),
               "begin lifecycle launch for persisted activation smoke");
    require_ok(lifecycle.finish_launch(),
               "finish lifecycle launch for persisted activation smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto animation_primary_path = workspace_root / "persisted_activation.anim.json";
    const auto animation_recovery_path =
        autosave_root / "persisted_activation.autosave.anim.json";
    const auto notebook_primary_path = workspace_root / "persisted_activation.hnb.json";
    const auto notebook_recovery_path =
        autosave_root / "persisted_activation.autosave.hnb.json";
    const auto editor_primary_path = workspace_root / "persisted_activation.lua";
    const auto editor_recovery_path =
        autosave_root / "persisted_activation.autosave.editor.json";

    AnimationDocument primary_document("Persisted Activation Primary");
    seed_primary_document(primary_document);
    require_ok(primary_document.save_to_json(animation_primary_path.string()),
               "save persisted activation primary animation document");

    AnimationDocument recovery_document("Persisted Activation Recovery");
    seed_recovery_document(recovery_document);
    require_ok(recovery_document.save_to_json(animation_recovery_path.string()),
               "save persisted activation recovery animation document");

    KernelInfo kernel;
    kernel.type = KernelType::Python;
    kernel.name = "persisted_activation.kernel";
    kernel.version = "1.0";
    kernel.display_name = "Persisted Activation Kernel";
    kernel.language = "python";

    NotebookSession notebook(kernel, notebook_primary_path.string());
    seed_primary_notebook(notebook);
    seed_recovery_notebook(notebook);
    write_notebook_snapshot(notebook, notebook_recovery_path);

    Editor editor(DocumentType::Script, editor_primary_path.string());
    seed_primary_editor(editor, editor_primary_path);
    seed_recovery_editor(editor, editor_primary_path, editor_recovery_path);

    SessionWorkspaceEntry animation_entry;
    animation_entry.binding_key = "animation.document.persisted_activation";
    animation_entry.module = "animation";
    animation_entry.surface = "hola.animation";
    animation_entry.kind = "animation_document";
    animation_entry.display_name = "Persisted Activation Animation";
    animation_entry.primary_path = animation_primary_path.string();
    animation_entry.recovery_path = animation_recovery_path.string();
    animation_entry.modified = true;
    animation_entry.restore_on_launch = true;
    animation_entry.last_touched_at = 300;

    SessionWorkspaceEntry notebook_entry;
    notebook_entry.binding_key = "notebook.session.persisted_activation";
    notebook_entry.module = "notebook";
    notebook_entry.surface = "hola.notebook";
    notebook_entry.kind = "notebook";
    notebook_entry.display_name = "Persisted Activation Notebook";
    notebook_entry.primary_path = notebook_primary_path.string();
    notebook_entry.recovery_path = notebook_recovery_path.string();
    notebook_entry.modified = true;
    notebook_entry.restore_on_launch = true;
    notebook_entry.last_touched_at = 200;

    SessionWorkspaceEntry editor_entry;
    editor_entry.binding_key = "ide.editor.persisted_activation";
    editor_entry.module = "ide";
    editor_entry.surface = "hola.ide";
    editor_entry.kind = "editor";
    editor_entry.display_name = "Persisted Activation Editor";
    editor_entry.primary_path = editor_primary_path.string();
    editor_entry.recovery_path = editor_recovery_path.string();
    editor_entry.modified = true;
    editor_entry.restore_on_launch = true;
    editor_entry.last_touched_at = 100;

    SessionRestorePlan plan;
    plan.surface = "hola.animation";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(animation_entry);
    plan.workspace_entries.push_back(notebook_entry);
    plan.workspace_entries.push_back(editor_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for persisted activation smoke");

    require(summary.restored_animation_count == 1,
            "persisted activation smoke should restore one animation entry");
    require(summary.restored_notebook_count == 1,
            "persisted activation smoke should restore one notebook entry");
    require(summary.restored_editor_count == 1,
            "persisted activation smoke should restore one editor entry");

    lifecycle.set_session_fact("workspace.context.active.notebook_binding_key",
                               notebook_entry.binding_key);
    lifecycle.set_session_fact("workspace.context.active.notebook_panel_host",
                               std::string(kPersistedNotebookPanelHost));
    lifecycle.set_session_fact("workspace.context.active.editor_binding_key",
                               "ide.editor.persisted_activation.stale");
    lifecycle.set_session_fact("workspace.context.active.editor_panel_host",
                               std::string(kPersistedEditorPanelHost));
    lifecycle.set_session_fact("workspace.context.active.animation_binding_key",
                               animation_entry.binding_key);
    lifecycle.clear_session_fact("workspace.context.active.animation_panel_host");

    const auto notebook_target = catalog.resolve_notebook_activation_target(
        &lifecycle,
        "hola.workbench.panel.startup_restore.notebook");
    require(notebook_target.binding_key == notebook_entry.binding_key,
            "persisted activation smoke should keep the persisted notebook binding");
    require(notebook_target.panel_host == kPersistedNotebookPanelHost,
            "persisted activation smoke should keep the persisted notebook panel host");
    require(notebook_target.from_persisted_context,
            "persisted activation smoke should mark notebook activation as persisted");

    const auto editor_target = catalog.resolve_editor_activation_target(
        &lifecycle,
        "hola.workbench.panel.startup_restore.editor");
    require(editor_target.binding_key == editor_entry.binding_key,
            "persisted activation smoke should fall back to the restored editor binding when "
            "the persisted binding is stale");
    require(editor_target.panel_host == "hola.workbench.panel.startup_restore.editor",
            "persisted activation smoke should fall back to the startup editor panel host when "
            "the persisted binding is stale");
    require(!editor_target.from_persisted_context,
            "persisted activation smoke should mark stale editor activation as fallback");

    const auto animation_target = catalog.resolve_animation_activation_target(
        &lifecycle,
        "hola.workbench.panel.startup_restore.animation");
    require(animation_target.binding_key == animation_entry.binding_key,
            "persisted activation smoke should keep the persisted animation binding");
    require(animation_target.panel_host == "hola.workbench.panel.startup_restore.animation",
            "persisted activation smoke should fill the missing animation panel host from the "
            "startup default");
    require(animation_target.from_persisted_context,
            "persisted activation smoke should mark animation activation as persisted");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean,
                                 "hola_app_workspace_restore_persisted_activation_smoke.shutdown"),
        "begin lifecycle shutdown for persisted activation smoke");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for persisted activation smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_falls_back_from_missing_requested_surface() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreSurfaceFallbackSmoke";
    require_ok(lifecycle.begin_launch(request), "begin lifecycle launch for surface fallback smoke");
    require_ok(lifecycle.finish_launch(), "finish lifecycle launch for surface fallback smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto notebook_primary_path = workspace_root / "surface_fallback_notes.hnb.json";
    const auto notebook_recovery_path = autosave_root / "surface_fallback_notes.autosave.hnb.json";
    const auto editor_primary_path = workspace_root / "surface_fallback_script.lua";
    const auto editor_recovery_path = autosave_root / "surface_fallback_script.autosave.editor.json";

    KernelInfo kernel;
    kernel.type = KernelType::Python;
    kernel.name = "surface_fallback.kernel";
    kernel.version = "1.0";
    kernel.display_name = "Surface Fallback Kernel";
    kernel.language = "python";

    NotebookSession notebook(kernel, notebook_primary_path.string());
    seed_primary_notebook(notebook);
    seed_recovery_notebook(notebook);
    write_notebook_snapshot(notebook, notebook_recovery_path);

    Editor editor(DocumentType::Script, editor_primary_path.string());
    seed_primary_editor(editor, editor_primary_path);
    seed_recovery_editor(editor, editor_primary_path, editor_recovery_path);

    SessionWorkspaceEntry notebook_entry;
    notebook_entry.binding_key = "notebook.session.surface_fallback";
    notebook_entry.module = "notebook";
    notebook_entry.surface = "hola.notebook";
    notebook_entry.kind = "notebook";
    notebook_entry.display_name = "Surface Fallback Notebook";
    notebook_entry.primary_path = notebook_primary_path.string();
    notebook_entry.recovery_path = notebook_recovery_path.string();
    notebook_entry.modified = true;
    notebook_entry.restore_on_launch = true;
    notebook_entry.last_touched_at = 500;

    SessionWorkspaceEntry editor_entry;
    editor_entry.binding_key = "ide.editor.surface_fallback";
    editor_entry.module = "ide";
    editor_entry.surface = "hola.ide";
    editor_entry.kind = "editor";
    editor_entry.display_name = "Surface Fallback Editor";
    editor_entry.primary_path = editor_primary_path.string();
    editor_entry.recovery_path = editor_recovery_path.string();
    editor_entry.modified = true;
    editor_entry.restore_on_launch = true;
    editor_entry.last_touched_at = 400;

    SessionRestorePlan plan;
    plan.surface = "hola.animation";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(notebook_entry);
    plan.workspace_entries.push_back(editor_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for surface fallback smoke");

    require(summary.restored_notebook_count == 1,
            "surface fallback smoke should restore the notebook entry");
    require(summary.restored_editor_count == 1,
            "surface fallback smoke should restore the editor entry");
    require(summary.restored_animation_count == 0,
            "surface fallback smoke should not fabricate an animation restore");
    require(catalog.preferred_surface() == "hola.notebook",
            "surface fallback smoke should fall back to the first restored workspace surface");
    require(catalog.preferred_notebook_binding_key() == notebook_entry.binding_key,
            "surface fallback smoke should keep the restored notebook as the preferred notebook");
    require(catalog.preferred_editor_binding_key() == editor_entry.binding_key,
            "surface fallback smoke should keep the restored editor as the preferred editor");
    require(catalog.preferred_animation_binding_key().empty(),
            "surface fallback smoke should leave animation preference empty");
    require(lifecycle.session_fact("workspace.restore.preferred.surface") == "hola.notebook",
            "surface fallback smoke should publish the fallback preferred surface");
    require(lifecycle.session_fact("workspace.restore.preferred.notebook_binding_key") ==
                notebook_entry.binding_key,
            "surface fallback smoke should publish the fallback notebook binding");
    require(lifecycle.session_fact("workspace.restore.preferred.editor_binding_key") ==
                editor_entry.binding_key,
            "surface fallback smoke should publish the restored editor binding");
    require(lifecycle.session_fact("workspace.restore.preferred.animation_binding_key").empty(),
            "surface fallback smoke should clear stale animation preference facts");

    require_ok(
        lifecycle.begin_shutdown(ExitKind::Clean,
                                 "hola_app_workspace_restore_surface_fallback_smoke.shutdown"),
        "begin lifecycle shutdown for surface fallback smoke");
    require_ok(lifecycle.finish_shutdown(), "finish lifecycle shutdown for surface fallback smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_promotes_single_restored_surface_from_generic_shell() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "AppWorkspaceRestoreSingleSurfacePromotionSmoke";
    require_ok(lifecycle.begin_launch(request),
               "begin lifecycle launch for single-surface promotion smoke");
    require_ok(lifecycle.finish_launch(),
               "finish lifecycle launch for single-surface promotion smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto notebook_primary_path = workspace_root / "single_surface_notes.hnb.json";
    const auto notebook_recovery_path =
        autosave_root / "single_surface_notes.autosave.hnb.json";

    KernelInfo kernel;
    kernel.type = KernelType::Python;
    kernel.name = "single_surface.kernel";
    kernel.version = "1.0";
    kernel.display_name = "Single Surface Kernel";
    kernel.language = "python";

    NotebookSession notebook(kernel, notebook_primary_path.string());
    seed_primary_notebook(notebook);
    seed_recovery_notebook(notebook);
    write_notebook_snapshot(notebook, notebook_recovery_path);

    SessionWorkspaceEntry notebook_entry;
    notebook_entry.binding_key = "notebook.session.single_surface";
    notebook_entry.module = "notebook";
    notebook_entry.surface = "hola.notebook";
    notebook_entry.kind = "notebook";
    notebook_entry.display_name = "Single Surface Notebook";
    notebook_entry.primary_path = notebook_primary_path.string();
    notebook_entry.recovery_path = notebook_recovery_path.string();
    notebook_entry.modified = true;
    notebook_entry.restore_on_launch = true;
    notebook_entry.last_touched_at = 500;

    SessionRestorePlan plan;
    plan.surface = "hola.app";
    plan.previous_session_unclean = true;
    plan.workspace_entries.push_back(notebook_entry);

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(
        catalog.restore(plan, policy, lifecycle),
        "restore workspace catalog for single-surface promotion smoke");

    require(summary.restored_notebook_count == 1,
            "single-surface promotion smoke should restore the notebook entry");
    require(summary.restored_editor_count == 0,
            "single-surface promotion smoke should not restore any editor entries");
    require(summary.restored_animation_count == 0,
            "single-surface promotion smoke should not restore any animation entries");
    require(catalog.preferred_surface() == "hola.notebook",
            "single-surface promotion smoke should promote the only restored business surface");
    require(catalog.preferred_notebook_binding_key() == notebook_entry.binding_key,
            "single-surface promotion smoke should keep the notebook as the preferred binding");
    require(lifecycle.session_fact("workspace.restore.preferred.surface") == "hola.notebook",
            "single-surface promotion smoke should publish the promoted notebook surface");
    require(lifecycle.session_fact("workspace.restore.preferred.notebook_binding_key") ==
                notebook_entry.binding_key,
            "single-surface promotion smoke should publish the notebook binding");

    require_ok(lifecycle.begin_shutdown(
                   ExitKind::Clean,
                   "hola_app_workspace_restore_single_surface_promotion_smoke.shutdown"),
               "begin lifecycle shutdown for single-surface promotion smoke");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for single-surface promotion smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_sync_refreshes_recovered_animation_runtime() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_home("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "WorkspaceRestoreRuntimeSyncSmoke";
    require_ok(lifecycle.begin_launch(request),
               "begin lifecycle launch for runtime sync smoke");
    require_ok(lifecycle.finish_launch(),
               "finish lifecycle launch for runtime sync smoke");

    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto primary_path = workspace_root / "runtime_sync_primary.anim.json";
    const auto recovery_path = autosave_root / "runtime_sync_recovery.anim.json";
    const std::string normalized_recovery_path = path::normalize(recovery_path.string());

    AnimationDocument primary_document("Runtime Sync Primary");
    seed_primary_document(primary_document);
    require_ok(primary_document.save_to_json(primary_path.string()),
               "save runtime sync primary animation document");

    AnimationDocument recovery_document("Runtime Sync Recovery");
    seed_recovery_document(recovery_document);
    require_ok(recovery_document.save_to_json(recovery_path.string()),
               "save runtime sync recovery animation document");

    SessionWorkspaceEntry entry;
    entry.binding_key = "animation.document.runtime_sync_smoke";
    entry.module = "animation";
    entry.surface = "hola.animation";
    entry.kind = "animation_document";
    entry.display_name = "Runtime Sync Animation";
    entry.primary_path = primary_path.string();
    entry.recovery_path = recovery_path.string();
    entry.modified = true;
    entry.restore_on_launch = true;
    entry.last_touched_at = 1;

    SessionRestorePlan plan;
    plan.surface = "hola.animation";
    plan.workspace_entries.push_back(entry);

    WorkspaceRestorePolicy policy;
    policy.restore_previous_session = true;
    policy.allow_recovery = true;
    policy.prefer_recovery = true;

    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(catalog.restore(plan, policy, lifecycle),
                                    "restore runtime sync smoke workspace");
    require(summary.restored_animation_count == 1,
            "runtime sync smoke should restore one animation workspace");
    require(catalog.animations().size() == 1,
            "runtime sync smoke should expose one restored animation");

    const auto initial_workspace = lifecycle.workspace_entry(entry.binding_key);
    require(initial_workspace.has_value(),
            "runtime sync smoke should persist the restored animation entry");
    require(initial_workspace->recovery_path == normalized_recovery_path,
            "runtime sync smoke should begin with the seeded recovery container path");

    const auto& restored = catalog.animations().front();
    require(restored.restored_from_recovery,
            "runtime sync smoke should restore the animation from recovery");

    require_ok(restored.document->create_recovery_point("runtime.sync", "codex", "live"),
               "runtime sync smoke should create a post-restore recovery point");

    AnimationWorkspaceBindingContext expected_context;
    expected_context.binding_key = restored.binding_key;
    expected_context.surface = restored.surface;
    expected_context.kind = restored.source_entry.kind.empty()
        ? "animation_document"
        : restored.source_entry.kind;
    expected_context.primary_path = restored.source_entry.primary_path;
    expected_context.display_name = restored.source_entry.display_name;
    expected_context.modified = restored.source_entry.modified;
    expected_context.restore_on_launch = restored.source_entry.restore_on_launch;

    const auto expected_view = restored.session->describe_workspace_entry(expected_context);
    require(!expected_view.recovery_path.empty(),
            "runtime sync smoke should derive a live recovery path from the restored document");
    require(expected_view.recovery_path != normalized_recovery_path,
            "runtime sync smoke should distinguish the live recovery path from the restore "
            "container path");

    require_ok(catalog.sync_restored_runtime(lifecycle),
               "runtime sync smoke should refresh restored runtime state");

    const auto synced_workspace = lifecycle.workspace_entry(entry.binding_key);
    require(synced_workspace.has_value(),
            "runtime sync smoke should keep the restored animation workspace entry");
    require(synced_workspace->recovery_path == expected_view.recovery_path,
            "runtime sync smoke should publish the live recovery path after runtime sync");
    require(synced_workspace->recovery_path != normalized_recovery_path,
            "runtime sync smoke should stop persisting the stale restore container path");
    require(restored.source_entry.recovery_path == expected_view.recovery_path,
            "runtime sync smoke should refresh the restored source entry recovery path");

    const std::string fact_prefix = "workspace.restore.entries." + entry.binding_key;
    require(lifecycle.session_fact(fact_prefix + ".recovery_path") == expected_view.recovery_path,
            "runtime sync smoke should refresh the restored animation recovery fact");

    require_ok(lifecycle.begin_shutdown(
                   ExitKind::Clean,
                   "hola_app_workspace_restore_runtime_sync_smoke.shutdown"),
               "begin lifecycle shutdown for runtime sync smoke");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for runtime sync smoke");

    std::filesystem::remove_all(runtime_root);
}

void assert_workspace_restore_defers_unknown_workspace_entries() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_home("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "WorkspaceRestoreDeferredUnknownSmoke";
    require_ok(lifecycle.begin_launch(request),
               "begin lifecycle launch for deferred unknown workspace smoke");
    require_ok(lifecycle.finish_launch(),
               "finish lifecycle launch for deferred unknown workspace smoke");

    SessionRestorePlan plan;
    plan.surface = "hola.workflow";

    SessionWorkspaceEntry entry;
    entry.entry_id = StableId::generate();
    entry.binding_key = "workflow.session.deferred_restore";
    entry.module = "workflow";
    entry.surface = "hola.workflow";
    entry.kind = "workflow_document";
    entry.display_name = "Deferred Workflow Session";
    entry.primary_path = path::normalize((runtime_root / "workspace" / "workflow.hwf").string());
    entry.recovery_path =
        path::normalize((runtime_root / "workspace" / "autosave" / "workflow.autosave.hwf").string());
    entry.modified = true;
    entry.restore_on_launch = true;
    plan.workspace_entries.push_back(entry);
    require_ok(lifecycle.upsert_workspace_entry(entry),
               "seed lifecycle workspace entry for deferred unknown workspace smoke");

    WorkspaceRestorePolicy policy;
    WorkspaceRestoreCatalog catalog;
    const auto summary = require_ok(catalog.restore(plan, policy, lifecycle),
                                    "restore workspace catalog for deferred unknown workspace smoke");

    require(summary.deferred_count == 1,
            "deferred unknown workspace smoke should defer the unknown workspace entry");
    require(summary.restored_notebook_count == 0,
            "deferred unknown workspace smoke should not fabricate notebook restores");
    require(summary.restored_editor_count == 0,
            "deferred unknown workspace smoke should not fabricate editor restores");
    require(summary.restored_animation_count == 0,
            "deferred unknown workspace smoke should not fabricate animation restores");
    require(summary.failed_count == 0,
            "deferred unknown workspace smoke should not fail the unknown workspace entry");
    require(summary.skipped_count == 0,
            "deferred unknown workspace smoke should not mark the unknown workspace entry skipped");
    require(catalog.deferred_entries().size() == 1,
            "deferred unknown workspace smoke should expose one deferred entry");
    require(catalog.issues().empty(),
            "deferred unknown workspace smoke should not publish an unsupported-module issue");
    require(catalog.preferred_surface() == "hola.workbench",
            "deferred unknown workspace smoke should fall back to the default shell surface");

    const auto& deferred = catalog.deferred_entries().front();
    require(deferred.kind == RestoredWorkspaceKind::Unknown,
            "deferred unknown workspace smoke should preserve the unknown workspace kind");
    require(deferred.source_entry.binding_key == entry.binding_key,
            "deferred unknown workspace smoke should preserve the deferred binding key");
    require(deferred.surface == "hola.workflow",
            "deferred unknown workspace smoke should preserve the deferred surface");

    const std::string fact_prefix = "workspace.restore.entries." + entry.binding_key;
    require(lifecycle.session_fact("workspace.restore.deferred_count") == "1",
            "deferred unknown workspace smoke should publish the deferred count fact");
    require(lifecycle.session_fact("workspace.restore.issue_count") == "0",
            "deferred unknown workspace smoke should keep the issue count at zero");
    require(lifecycle.session_fact("workspace.restore.preferred.surface") == "hola.workbench",
            "deferred unknown workspace smoke should publish the default shell preferred surface");
    require(lifecycle.session_fact(fact_prefix + ".state") == "deferred",
            "deferred unknown workspace smoke should publish the deferred entry state");
    require(lifecycle.session_fact(fact_prefix + ".module") == "workflow",
            "deferred unknown workspace smoke should publish the deferred entry module");
    require(lifecycle.session_fact(fact_prefix + ".surface") == "hola.workflow",
            "deferred unknown workspace smoke should publish the deferred entry surface");
    require(lifecycle.session_fact(fact_prefix + ".kind") == "workflow_document",
            "deferred unknown workspace smoke should publish the deferred entry kind");

    require_ok(catalog.discard_restored_runtime(lifecycle),
               "discard deferred unknown workspace runtime");
    require(!lifecycle.workspace_entry(entry.binding_key).has_value(),
            "discarding deferred unknown workspace runtime should remove the lifecycle entry");
    require(catalog.deferred_entries().empty(),
            "discarding deferred unknown workspace runtime should clear deferred entries");
    require(lifecycle.session_fact("workspace.restore.deferred_count").empty(),
            "discarding deferred unknown workspace runtime should clear deferred count facts");
    require(lifecycle.session_fact(fact_prefix + ".state").empty(),
            "discarding deferred unknown workspace runtime should clear deferred entry facts");

    require_ok(lifecycle.begin_shutdown(
                   ExitKind::Clean,
                   "hola_app_workspace_restore_deferred_unknown_smoke.shutdown"),
               "begin lifecycle shutdown for deferred unknown workspace smoke");
    require_ok(lifecycle.finish_shutdown(),
               "finish lifecycle shutdown for deferred unknown workspace smoke");

    std::filesystem::remove_all(runtime_root);
}

} // namespace

int main() {
    assert_workspace_restore_smoke();
    assert_workspace_restore_issue_fact_sync();
    assert_workspace_restore_preserves_failed_entries_with_existing_sources();
    assert_workspace_restore_defaults_surface_when_no_targets_survive();
    assert_workspace_restore_prefers_recent_entries();
    assert_workspace_restore_preserves_input_order_for_equal_recent_entries();
    assert_workspace_restore_default_activation_uses_preferred_bindings();
    assert_workspace_restore_resolves_persisted_activation_targets();
    assert_workspace_restore_falls_back_from_missing_requested_surface();
    assert_workspace_restore_promotes_single_restored_surface_from_generic_shell();
    assert_workspace_restore_sync_refreshes_recovered_animation_runtime();
    assert_workspace_restore_defers_unknown_workspace_entries();
    return 0;
}
