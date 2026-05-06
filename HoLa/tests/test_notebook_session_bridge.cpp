#include "test_framework.h"

#include "hola/app/workspace_restore.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/notebook/notebook_session.h"
#include "hola/notebook/notebook_session_bridge.h"

#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

class ScopedEnvVar {
public:
    ScopedEnvVar(const char* name, std::string value) : name_(name) {
#ifdef HOLA_PLATFORM_WINDOWS
        char* previous = nullptr;
        size_t previous_size = 0;
        _dupenv_s(&previous, &previous_size, name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
            std::free(previous);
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

std::filesystem::path make_runtime_root(const char* prefix) {
    auto root = std::filesystem::temp_directory_path() /
        (std::string(prefix) + "_" + hola::StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

} // namespace

using namespace hola;
using namespace hola::core;

TEST(notebook_session_bridge_syncs_workspace_and_recovery_state) {
    const auto runtime_root = make_runtime_root("hola_notebook_bridge");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "NotebookSessionBridgeTest";
    ASSERT_TRUE(lifecycle.begin_launch(request).ok());

    notebook::KernelInfo kernel_info;
    kernel_info.type = notebook::KernelType::Python;
    kernel_info.name = "python3";
    kernel_info.version = "3.12";
    kernel_info.display_name = "Python 3";
    kernel_info.language = "python";

    const auto notebook_path = runtime_root / "analysis.notebook.json";
    notebook::NotebookSession session(kernel_info, notebook_path.string());
    auto cell_id = session.add_cell(notebook::CellType::Code, "print('hola')");
    ASSERT_TRUE(cell_id.ok());
    ASSERT_TRUE(session.execute_cell(cell_id.value()).ok());
    ASSERT_TRUE(session.capture_snapshot().ok());
    ASSERT_TRUE(session.create_recovery(notebook::RecoveryReason::AutoSave).ok());
    ASSERT_TRUE(session.modified());

    notebook::NotebookSessionBridge bridge(&session, &lifecycle);
    ASSERT_TRUE(bridge.sync_workspace_entry().ok());
    ASSERT_TRUE(bridge.sync_session_facts().ok());

    const std::string binding_key = "notebook.session." + session.id().to_string();
    const auto workspace_entry = lifecycle.workspace_entry(binding_key);
    ASSERT_TRUE(workspace_entry.has_value());
    ASSERT_EQ(workspace_entry->module, "notebook");
    ASSERT_EQ(workspace_entry->kind, "notebook");
    ASSERT_TRUE(workspace_entry->modified);
    ASSERT_TRUE(!workspace_entry->recovery_path.empty());
    ASSERT_TRUE(std::filesystem::exists(workspace_entry->recovery_path));
    ASSERT_EQ(lifecycle.session_fact("notebook.session.modified"), "true");
    ASSERT_EQ(lifecycle.session_fact("notebook.session.cell_count"),
              std::to_string(session.cell_count()));

    const std::string recovery_path = workspace_entry->recovery_path;
    auto recovery_session = notebook::NotebookSession::load_from_file(recovery_path);
    ASSERT_TRUE(recovery_session.ok());
    ASSERT_EQ(recovery_session.value().cell_count(), session.cell_count());
    ASSERT_EQ(recovery_session.value().execution_count(), session.execution_count());

    ASSERT_TRUE(session.save_to_file(notebook_path.string()).ok());
    ASSERT_TRUE(!session.modified());
    ASSERT_TRUE(bridge.sync_workspace_entry().ok());
    ASSERT_TRUE(bridge.sync_session_facts().ok());

    const auto saved_entry = lifecycle.workspace_entry(binding_key);
    ASSERT_TRUE(saved_entry.has_value());
    ASSERT_TRUE(!saved_entry->modified);
    ASSERT_TRUE(saved_entry->recovery_path.empty());
    ASSERT_TRUE(!std::filesystem::exists(recovery_path));
    ASSERT_EQ(lifecycle.session_fact("notebook.session.modified"), "false");
    ASSERT_EQ(lifecycle.session_fact("notebook.session.path"), notebook_path.generic_string());

    ASSERT_TRUE(bridge.remove_workspace_entry().ok());
    ASSERT_TRUE(!lifecycle.workspace_entry(binding_key).has_value());

    ASSERT_TRUE(lifecycle.finish_launch().ok());
    ASSERT_TRUE(lifecycle.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(lifecycle.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(workspace_restore_notebook_runtime_facts_stay_in_sync) {
    const auto runtime_root = make_runtime_root("hola_notebook_restore_runtime");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "NotebookRestoreRuntimeFactsTest";
    ASSERT_TRUE(lifecycle.begin_launch(request).ok());

    notebook::KernelInfo kernel_info;
    kernel_info.type = notebook::KernelType::Python;
    kernel_info.name = "python3";
    kernel_info.version = "3.12";
    kernel_info.display_name = "Python 3";
    kernel_info.language = "python";

    const auto notebook_path = runtime_root / "restored.notebook.json";
    notebook::NotebookSession source(kernel_info, notebook_path.string());
    auto cell_id = source.add_cell(notebook::CellType::Code, "print('restored')");
    ASSERT_TRUE(cell_id.ok());
    source.set_title("Recovered Notebook");
    ASSERT_TRUE(source.save_to_file(notebook_path.string()).ok());

    core::SessionWorkspaceEntry entry;
    entry.entry_id = source.id().raw();
    entry.binding_key = "notebook.restore.primary";
    entry.module = "notebook";
    entry.surface = "hola.notebook";
    entry.kind = "notebook";
    entry.display_name = "Recovered Notebook";
    entry.primary_path = notebook_path.string();
    entry.restore_on_launch = true;

    core::SessionRestorePlan plan;
    plan.workspace_entries.push_back(entry);

    app::WorkspaceRestoreCatalog catalog;
    app::WorkspaceRestorePolicy policy;
    const auto restore = catalog.restore(plan, policy, lifecycle);
    ASSERT_TRUE(restore.ok());
    ASSERT_EQ(restore.value().restored_notebook_count, 1);
    ASSERT_EQ(static_cast<i32>(catalog.notebooks().size()), 1);

    auto& restored =
        const_cast<app::RestoredNotebookWorkspace&>(catalog.notebooks().front());
    const std::string original_prefix =
        "workspace.restore.entries." + entry.binding_key;
    ASSERT_EQ(lifecycle.session_fact(original_prefix + ".title"), "Recovered Notebook");
    ASSERT_EQ(lifecycle.session_fact(original_prefix + ".modified"), "false");

    restored.session.set_title("Runtime Retitled");
    ASSERT_EQ(lifecycle.session_fact(original_prefix + ".title"), "Runtime Retitled");
    ASSERT_EQ(lifecycle.session_fact(original_prefix + ".modified"), "true");

    const auto retitled_entry = lifecycle.workspace_entry(entry.binding_key);
    ASSERT_TRUE(retitled_entry.has_value());
    ASSERT_EQ(retitled_entry->display_name, "Runtime Retitled");
    ASSERT_TRUE(retitled_entry->modified);

    ASSERT_TRUE(restored.session.save_to_file(notebook_path.string()).ok());
    ASSERT_EQ(lifecycle.session_fact(original_prefix + ".modified"), "false");
    ASSERT_TRUE(lifecycle.session_fact(original_prefix + ".recovery_path").empty());

    const auto saved_entry = lifecycle.workspace_entry(entry.binding_key);
    ASSERT_TRUE(saved_entry.has_value());
    ASSERT_TRUE(!saved_entry->modified);
    ASSERT_TRUE(saved_entry->recovery_path.empty());

    restored.session.set_state(notebook::SessionState::Closed);
    ASSERT_EQ(lifecycle.session_fact(original_prefix + ".state"), "closed");

    notebook::NotebookSessionBridge bridge(&restored.session, &lifecycle);
    const std::string rebound_key = "notebook.restore.rebound";
    ASSERT_TRUE(bridge.sync_workspace_entry(rebound_key, "hola.notebook").ok());

    const std::string rebound_prefix =
        "workspace.restore.entries." + rebound_key;
    ASSERT_TRUE(lifecycle.session_fact(original_prefix + ".title").empty());
    ASSERT_EQ(lifecycle.session_fact(rebound_prefix + ".title"), "Runtime Retitled");
    ASSERT_EQ(lifecycle.session_fact(rebound_prefix + ".state"), "closed");

    const auto rebound_entry = lifecycle.workspace_entry(rebound_key);
    ASSERT_TRUE(rebound_entry.has_value());
    ASSERT_EQ(rebound_entry->display_name, "Runtime Retitled");
    ASSERT_TRUE(!lifecycle.workspace_entry(entry.binding_key).has_value());

    ASSERT_TRUE(bridge.remove_workspace_entry(rebound_key).ok());
    ASSERT_TRUE(!lifecycle.workspace_entry(rebound_key).has_value());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".title").empty());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".state").empty());

    ASSERT_TRUE(lifecycle.finish_launch().ok());
    ASSERT_TRUE(lifecycle.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(lifecycle.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}
