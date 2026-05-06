#include "hola/app/application.h"
#include "hola/app/forwarded_launch_contract.h"
#include "hola/app/plugin_catalog.h"
#include "hola/app/session_runtime.h"

#include "hola/core/lifecycle_bridge.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/path_utils.h"
#include "hola/diag/crash_report.h"
#include "hola/animation/production_session.h"
#include "hola/ide/command_palette.h"
#include "hola/ide/editor_session_bridge.h"
#include "hola/notebook/notebook_session_bridge.h"
#include "hola/security/runtime_policy.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <thread>

using namespace hola;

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
        ("hola_app_launch_smoke_" + StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

void write_text_file(const std::filesystem::path& path, std::string_view content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::out | std::ios::trunc | std::ios::binary);
    require(file.is_open(), "failed to open smoke helper output file");
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    require(file.good(), "failed to write smoke helper output file");
}

void seed_plugin_manifest(const std::filesystem::path& manifest_path,
                          std::string_view plugin_id,
                          std::string_view library_name,
                          std::vector<app::PluginDependency> dependencies = {}) {
    app::PluginManifest manifest;
    manifest.plugin_id = std::string(plugin_id);
    manifest.name = std::string(plugin_id);
    manifest.library_path = std::string(library_name);
    manifest.capabilities = {"boot"};
    manifest.dependencies = std::move(dependencies);
    require_ok(app::PluginCatalog::save_manifest(manifest_path.string(), manifest),
               "save plugin manifest for application launch smoke");
}

std::string snapshot_fact(const core::SessionSnapshot& snapshot, std::string_view key) {
    const auto it = std::find_if(snapshot.facts.begin(),
                                 snapshot.facts.end(),
                                 [&](const core::SessionFact& fact) {
                                     return fact.key == key;
                                 });
    return it == snapshot.facts.end() ? std::string{} : it->value;
}

std::optional<core::ModuleAssemblyRecord> snapshot_module_record(
    const core::SessionSnapshot& snapshot,
    std::string_view key) {
    const auto it = std::find_if(snapshot.module_records.begin(),
                                 snapshot.module_records.end(),
                                 [&](const core::ModuleAssemblyRecord& record) {
                                     return record.key == key;
                                 });
    if (it == snapshot.module_records.end()) {
        return std::nullopt;
    }
    return *it;
}

std::optional<core::ServiceRecord> snapshot_service_record(
    const core::SessionSnapshot& snapshot,
    std::string_view name) {
    const auto it = std::find_if(snapshot.services.begin(),
                                 snapshot.services.end(),
                                 [&](const core::ServiceRecord& record) {
                                     return record.name == name;
                                 });
    if (it == snapshot.services.end()) {
        return std::nullopt;
    }
    return *it;
}

core::SessionSnapshot load_session_snapshot(const std::filesystem::path& runtime_root) {
    const auto session_path = runtime_root / "state" / "session_state.json";
    std::ifstream in(session_path, std::ios::binary);
    require(in.is_open(), "session snapshot file should exist");

    std::ostringstream buffer;
    buffer << in.rdbuf();
    auto snapshot = core::deserialize_session_snapshot(buffer.str());
    require(snapshot.ok(), "session snapshot should deserialize");
    return std::move(snapshot).value();
}

std::vector<ServiceRegistration> load_service_registry_registrations(
    const std::filesystem::path& runtime_root) {
    const auto snapshot_path = runtime_root / "state" / "service_registry.json";
    std::ifstream in(snapshot_path, std::ios::binary);
    require(in.is_open(), "service registry snapshot file should exist");

    std::ostringstream buffer;
    buffer << in.rdbuf();

    ServiceRegistry registry;
    require_ok(registry.load_snapshot(buffer.str()),
               "service registry snapshot should deserialize");
    return registry.enumerate();
}

std::string join_capabilities_csv(const std::vector<std::string>& capabilities) {
    std::string joined;
    for (size_t index = 0; index < capabilities.size(); ++index) {
        if (index > 0) {
            joined += ',';
        }
        joined += capabilities[index];
    }
    return joined;
}

size_t count_available_registrations(const std::vector<ServiceRegistration>& registrations) {
    return static_cast<size_t>(std::count_if(
        registrations.begin(),
        registrations.end(),
        [](const ServiceRegistration& registration) {
            return registration.available;
        }));
}

const ServiceRegistration* find_service_registration(
    const std::vector<ServiceRegistration>& registrations,
    std::string_view name) {
    const auto it = std::find_if(
        registrations.begin(),
        registrations.end(),
        [&](const ServiceRegistration& registration) {
            return registration.name == name;
        });
    return it == registrations.end() ? nullptr : &(*it);
}

const core::BootRecord* find_boot_record(const core::SessionSnapshot& session,
                                         core::BootStage stage) {
    for (const auto& record : session.boot_records) {
        if (record.stage == stage) {
            return &record;
        }
    }
    return nullptr;
}

bool is_graphics_state_expected(core::ModuleAssemblyState state) {
    return state == core::ModuleAssemblyState::Ready ||
           state == core::ModuleAssemblyState::Degraded;
}

bool is_runtime_service_active(core::ServiceState state) {
    return state == core::ServiceState::Running ||
           state == core::ServiceState::Degraded;
}

std::size_t count_forwarded_launch_requests(const std::filesystem::path& runtime_root) {
    const auto launch_requests_dir = runtime_root / "launch_requests";
    std::error_code ec;
    std::size_t request_count = 0;
    if (std::filesystem::exists(launch_requests_dir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(launch_requests_dir, ec)) {
            if (ec) {
                break;
            }
            if (entry.is_regular_file()) {
                ++request_count;
            }
        }
    }
    return request_count;
}

void wait_for_forwarded_launch_requests(const std::filesystem::path& runtime_root,
                                        std::size_t expected_count) {
    for (int attempt = 0; attempt < 200; ++attempt) {
        if (count_forwarded_launch_requests(runtime_root) >= expected_count) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    fail("forwarded launch requests should arrive");
}

void seed_pending_forwarded_activation_request(core::LifecycleKernel& lifecycle,
                                               const core::LaunchActivationRequest& request,
                                               std::string_view reason) {
    constexpr std::string_view kPendingActivationFactPrefix =
        "launch.forwarded.pending_activation";

    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".request_id",
                               request.request_id.to_string());
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".created_at",
                               std::to_string(request.created_at));
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".sender_process_id",
                               std::to_string(request.sender_process_id));
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".application_name",
                               request.application_name);
    lifecycle.set_session_fact(
        std::string(kPendingActivationFactPrefix) + ".requested_project_path",
        path::normalize(request.requested_project_path));
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".working_dir",
                               request.working_dir);
    lifecycle.set_session_fact(
        std::string(kPendingActivationFactPrefix) + ".restore_previous_session",
        request.restore_previous_session ? "true" : "false");
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".suppress_recovery",
                               request.suppress_recovery ? "true" : "false");
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".safe_mode",
                               request.safe_mode ? "true" : "false");
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".headless",
                               request.headless ? "true" : "false");
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".command_line_count",
                               std::to_string(request.command_line.size()));
    for (size_t index = 0; index < request.command_line.size(); ++index) {
        lifecycle.set_session_fact(
            std::string(kPendingActivationFactPrefix) + ".command_line." + std::to_string(index),
            request.command_line[index]);
    }
    lifecycle.set_session_fact(std::string(kPendingActivationFactPrefix) + ".reason", reason);
}

void seed_restorable_editor(ide::Editor& editor, const std::filesystem::path& primary_path) {
    editor.document().set_language("lua");
    require_ok(editor.insert_text("print('primary editor')\nreturn 1"),
               "seed primary editor text");
    require_ok(editor.save(primary_path.string(), ide::SaveTrigger::Manual),
               "save primary editor file");
    require_ok(editor.set_cursor(1, 0), "position editor cursor for recovery");
    require_ok(editor.insert_text("-- restored branch\n"),
               "insert recovery editor text");
    require_ok(editor.select_range(0, 0, 0, 5),
               "select recovery editor range");
}

void seed_primary_animation_document(animation::AnimationDocument& document) {
    animation::AnimationObject* object = require_ok(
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
    require_ok(document.object_model().evaluate({}), "evaluate primary animation document");
}

void seed_recovery_animation_document(animation::AnimationDocument& document) {
    animation::AnimationObject* object = require_ok(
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
    require_ok(document.object_model().evaluate({}), "evaluate recovery animation document");
    require(document.object_model().last_recovery_count() > 0,
            "recovery animation document should expose non-zero last_recovery_count");
    require_ok(
        document.create_recovery_point("restore.baseline", "codex", "baseline"),
        "create animation recovery baseline");
    require_ok(
        document.create_recovery_point("restore.autosave", "codex", "autosave"),
        "create animation recovery autosave");
}

void seed_primary_notebook(notebook::NotebookSession& session,
                           const std::filesystem::path& primary_path) {
    session.set_title("Application Notebook Restore Primary");
    require_ok(
        session.add_cell(notebook::CellType::Code, "value = 21\nvalue * 2"),
        "add primary notebook code cell");
    require_ok(
        session.add_cell(notebook::CellType::Markdown, "# Primary Notes"),
        "add primary notebook markdown cell");
    require_ok(session.save_to_file(primary_path.string()), "save primary notebook");
}

void seed_restorable_notebook(notebook::NotebookSession& session) {
    session.set_title("Application Notebook Restore Recovery");
    require_ok(
        session.add_cell(notebook::CellType::Query, "select * from restored_state"),
        "add recovery notebook query cell");
    require_ok(
        session.create_recovery(notebook::RecoveryReason::AutoSave),
        "create notebook recovery record");
}

struct ApplicationWorkspaceRestoreFixture {
    std::string animation_binding_key;
    std::string notebook_binding_key;
    std::string editor_binding_key;
};

void remove_workspace_restore_sources(core::LifecycleKernel& lifecycle,
                                      const ApplicationWorkspaceRestoreFixture& fixture) {
    auto remove_entry_sources = [&](std::string_view binding_key) {
        const auto entry = lifecycle.workspace_entry(binding_key);
        require(entry.has_value(),
                "workspace restore stale-source smoke should preserve the seeded workspace entry");

        auto remove_path = [](const std::string& path) {
            if (path.empty()) {
                return;
            }

            std::error_code ec;
            std::filesystem::remove_all(path, ec);
            require(!std::filesystem::exists(path),
                    "workspace restore stale-source smoke should remove the seeded restore source");
        };

        remove_path(entry->primary_path);
        remove_path(entry->recovery_path);
    };

    remove_entry_sources(fixture.animation_binding_key);
    remove_entry_sources(fixture.notebook_binding_key);
    remove_entry_sources(fixture.editor_binding_key);
}

ApplicationWorkspaceRestoreFixture seed_application_workspace_restore_fixture(
    core::LifecycleKernel& lifecycle,
    const std::filesystem::path& runtime_root,
    std::string_view scope) {
    const std::string scope_key(scope);
    const auto workspace_root = runtime_root / "workspace";
    const auto autosave_root = workspace_root / "autosave";
    std::filesystem::create_directories(autosave_root);

    const auto animation_primary_path = workspace_root / (scope_key + "_animation.anim.json");
    const auto animation_recovery_path =
        autosave_root / (scope_key + "_animation.autosave.anim.json");
    const auto notebook_primary_path = workspace_root / (scope_key + "_notes.hnb.json");
    const auto editor_primary_path = workspace_root / (scope_key + "_script.lua");

    animation::AnimationDocument primary_document("Application Restore Primary");
    seed_primary_animation_document(primary_document);
    require_ok(primary_document.save_to_json(animation_primary_path.string()),
               "save application restore primary animation document");

    animation::AnimationDocument recovery_document("Application Restore Recovery");
    seed_recovery_animation_document(recovery_document);
    require_ok(recovery_document.save_to_json(animation_recovery_path.string()),
               "save application restore recovery animation document");

    const std::string animation_binding_key = "animation.document." + scope_key;
    animation::AnimationProductionSession animation_session(&recovery_document, &lifecycle);
    animation::AnimationWorkspaceBindingContext animation_context;
    animation_context.binding_key = animation_binding_key;
    animation_context.surface = "hola.animation";
    animation_context.kind = "animation_document";
    animation_context.primary_path = animation_primary_path.string();
    animation_context.recovery_path = animation_recovery_path.string();
    animation_context.display_name = "Application Restore Animation " + scope_key;
    animation_context.modified = true;
    animation_context.restore_on_launch = true;
    require_ok(animation_session.sync_workspace_entry(animation_context),
               "persist application restore animation workspace");

    notebook::KernelInfo kernel;
    kernel.type = notebook::KernelType::Python;
    kernel.name = scope_key + ".kernel";
    kernel.version = "1.0";
    kernel.display_name = "Application Restore Kernel";
    kernel.language = "python";

    notebook::NotebookSession notebook_session(kernel, notebook_primary_path.string());
    seed_primary_notebook(notebook_session, notebook_primary_path);
    seed_restorable_notebook(notebook_session);

    const std::string notebook_binding_key = "notebook.session." + scope_key;
    notebook::NotebookSessionBridge notebook_bridge(&notebook_session, &lifecycle);
    require_ok(notebook_bridge.sync_workspace_entry(notebook_binding_key, "hola.notebook"),
               "persist application restore notebook workspace");

    ide::Editor editor(ide::DocumentType::Script, editor_primary_path.string());
    seed_restorable_editor(editor, editor_primary_path);

    const std::string editor_binding_key = "ide.editor." + scope_key;
    ide::EditorSessionBridge bridge(&editor, &lifecycle);
    require_ok(bridge.sync_workspace_entry(editor_binding_key, "hola.ide"),
               "persist application restore editor workspace");

    ApplicationWorkspaceRestoreFixture fixture;
    fixture.animation_binding_key = animation_binding_key;
    fixture.notebook_binding_key = notebook_binding_key;
    fixture.editor_binding_key = editor_binding_key;
    return fixture;
}

const app::WorkspaceRestoreIssue* find_restore_issue(
    const app::WorkspaceRestoreCatalog& catalog,
    std::string_view binding_key) {
    const auto it = std::find_if(catalog.issues().begin(),
                                 catalog.issues().end(),
                                  [&](const app::WorkspaceRestoreIssue& issue) {
                                      return issue.binding_key == binding_key;
                                  });
    return it == catalog.issues().end() ? nullptr : &(*it);
}

void require_startup_restore_contexts_cleared(const Application& application,
                                              const core::LifecycleKernel& lifecycle,
                                              const ApplicationWorkspaceRestoreFixture& fixture,
                                              std::string_view scope) {
    const std::string scope_key(scope);
    const auto& catalog = application.workspace_restore();
    require(catalog.notebooks().empty(),
            scope_key + " should clear restored notebooks after the project switch");
    require(catalog.editors().empty(),
            scope_key + " should clear restored editors after the project switch");
    require(catalog.animations().empty(),
            scope_key + " should clear restored animations after the project switch");
    require(catalog.issues().empty(),
            scope_key + " should clear restored issues after the project switch");
    require(catalog.preferred_surface().empty(),
            scope_key + " should clear the preferred restore surface after the project switch");
    require(catalog.preferred_notebook_binding_key().empty(),
            scope_key + " should clear the preferred notebook binding after the project switch");
    require(catalog.preferred_editor_binding_key().empty(),
            scope_key + " should clear the preferred editor binding after the project switch");
    require(catalog.preferred_animation_binding_key().empty(),
            scope_key + " should clear the preferred animation binding after the project switch");

    require(application.notebook_context_host().current_notebook_context().empty(),
            scope_key + " should clear the active notebook context after the project switch");
    require(application.notebook_context_host().active_panel_host().empty(),
            scope_key + " should clear the notebook panel host after the project switch");
    require(application.editor_command_context_host().current_command_context().empty(),
            scope_key + " should clear the active editor context after the project switch");
    require(application.editor_command_context_host().active_panel_host().empty(),
            scope_key + " should clear the editor panel host after the project switch");
    require(application.animation_workspace_context_host().current_animation_context().empty(),
            scope_key + " should clear the active animation context after the project switch");
    require(application.animation_workspace_context_host().active_panel_host().empty(),
            scope_key + " should clear the animation panel host after the project switch");

    require(!lifecycle.workspace_entry(fixture.notebook_binding_key).has_value(),
            scope_key + " should remove the restored notebook workspace entry");
    require(!lifecycle.workspace_entry(fixture.editor_binding_key).has_value(),
            scope_key + " should remove the restored editor workspace entry");
    require(!lifecycle.workspace_entry(fixture.animation_binding_key).has_value(),
            scope_key + " should remove the restored animation workspace entry");
    require(lifecycle.workspace_entries_for_module("notebook").empty(),
            scope_key + " should leave no restored notebook workspace entries behind");
    require(lifecycle.workspace_entries_for_module("ide").empty(),
            scope_key + " should leave no restored editor workspace entries behind");
    require(lifecycle.workspace_entries_for_module("animation").empty(),
            scope_key + " should leave no restored animation workspace entries behind");

    require(lifecycle.session_fact("workspace.restore.preferred.surface").empty(),
            scope_key + " should clear the preferred restore surface fact");
    require(lifecycle.session_fact("workspace.restore.policy.restore_previous_session").empty(),
            scope_key + " should clear restore policy facts after the project switch");
    require(lifecycle.session_fact("workspace.restore.plan.surface").empty(),
            scope_key + " should clear restore plan facts after the project switch");
    require(lifecycle.session_fact("workspace.context.active.notebook_binding_key").empty(),
            scope_key + " should clear the notebook context fact after the project switch");
    require(lifecycle.session_fact("workspace.context.active.notebook_panel_host").empty(),
            scope_key + " should clear the notebook panel fact after the project switch");
    require(lifecycle.session_fact("workspace.context.active.notebook_activation_source").empty(),
            scope_key + " should clear the notebook activation-source fact after the project "
                        "switch");
    require(lifecycle.session_fact("workspace.context.active.editor_binding_key").empty(),
            scope_key + " should clear the editor context fact after the project switch");
    require(lifecycle.session_fact("workspace.context.active.editor_panel_host").empty(),
            scope_key + " should clear the editor panel fact after the project switch");
    require(lifecycle.session_fact("workspace.context.active.editor_activation_source").empty(),
            scope_key + " should clear the editor activation-source fact after the project "
                        "switch");
    require(lifecycle.session_fact("workspace.context.active.animation_binding_key").empty(),
            scope_key + " should clear the animation context fact after the project switch");
    require(lifecycle.session_fact("workspace.context.active.animation_panel_host").empty(),
            scope_key + " should clear the animation panel fact after the project switch");
    require(lifecycle.session_fact("workspace.context.active.animation_activation_source").empty(),
            scope_key + " should clear the animation activation-source fact after the project "
                        "switch");
}

void wait_for_forwarded_launch_request(const std::filesystem::path& runtime_root) {
    wait_for_forwarded_launch_requests(runtime_root, 1);
}

void assert_application_launch_smoke() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationLaunchSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.command_line = {"--headless", "--safe-mode"};

    require(application.init(config), "application init should succeed");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr, "application lifecycle should be available after init");
    const auto& paths = lifecycle->paths();
    const auto& environment = lifecycle->environment();
    require(lifecycle->session_fact("environment.launch_timestamp") ==
                std::to_string(environment.launch_timestamp),
            "application launch smoke should publish the environment launch timestamp");
    require(lifecycle->session_fact("environment.process_id") ==
                std::to_string(environment.process_id),
            "application launch smoke should publish the environment process id");
    require(lifecycle->session_fact("environment.os_name") == environment.os_name,
            "application launch smoke should publish the environment os name");
    require(lifecycle->session_fact("environment.user_name") == environment.user_name,
            "application launch smoke should publish the environment user name");
    require(lifecycle->session_fact("environment.host_name") == environment.host_name,
            "application launch smoke should publish the environment host name");
    require(lifecycle->session_fact("environment.cpu_count") ==
                std::to_string(environment.cpu_count),
            "application launch smoke should publish the environment cpu count");
    require(lifecycle->session_fact("environment.executable_path") ==
                environment.executable_path,
            "application launch smoke should publish the environment executable path");
    require(lifecycle->session_fact("environment.working_dir") ==
                environment.working_dir,
            "application launch smoke should publish the environment working dir");
    require(lifecycle->session_fact("environment.portable_mode") ==
                std::string(environment.portable_mode ? "true" : "false"),
            "application launch smoke should publish the environment portable-mode flag");
    require(lifecycle->session_fact("environment.debugger_attached") ==
                std::string(environment.debugger_attached ? "true" : "false"),
            "application launch smoke should publish the environment debugger-attached flag");
    require(lifecycle->session_fact("environment.command_line_count") ==
                std::to_string(config.command_line.size()),
            "application launch smoke should publish command-line cardinality without raw args");
    require(lifecycle->session_fact("environment.command_line.0").empty(),
            "application launch smoke should not persist raw command-line arguments");
    require(lifecycle->session_fact("runtime.paths.executable_path") == paths.executable_path,
            "application launch smoke should publish the resolved runtime executable path");
    require(lifecycle->session_fact("runtime.paths.executable_dir") == paths.executable_dir,
            "application launch smoke should publish the resolved runtime executable dir");
    require(lifecycle->session_fact("runtime.paths.working_dir") == paths.working_dir,
            "application launch smoke should publish the resolved runtime working dir");
    require(lifecycle->session_fact("runtime.paths.runtime_root") == paths.runtime_root,
            "application launch smoke should publish the runtime root");
    require(lifecycle->session_fact("runtime.paths.config_dir") == paths.config_dir,
            "application launch smoke should publish the runtime config dir");
    require(lifecycle->session_fact("runtime.paths.state_dir") == paths.state_dir,
            "application launch smoke should publish the runtime state dir");
    require(lifecycle->session_fact("runtime.paths.cache_dir") == paths.cache_dir,
            "application launch smoke should publish the runtime cache dir");
    require(lifecycle->session_fact("runtime.paths.recovery_dir") == paths.recovery_dir,
            "application launch smoke should publish the runtime recovery dir");
    require(lifecycle->session_fact("runtime.paths.crash_dir") == paths.crash_dir,
            "application launch smoke should publish the runtime crash dir");

    const auto application_record = lifecycle->module_record("app.application");
    require(application_record.has_value(),
            "application launch smoke should expose the application module record");
    require(application_record->state == core::ModuleAssemblyState::Ready,
            "application module should be ready after startup");
    require(application_record->detail == "application ready",
            "application module detail should come from the launch pipeline");

    const auto color_record = lifecycle->module_record("app.color");
    require(color_record.has_value(),
            "application launch smoke should expose the color management module record");
    require(color_record->component == "color_management",
            "color module record should preserve the color management component name");
    require(color_record->state == core::ModuleAssemblyState::Ready ||
                color_record->state == core::ModuleAssemblyState::Degraded,
            "color module state should reflect color configuration startup");
    require(!color_record->detail.empty(),
            "color module detail should come from the launch pipeline");

    const auto render_record = lifecycle->module_record("render.device");
    require(render_record.has_value(), "render.device module record should exist");
    require(is_graphics_state_expected(render_record->state),
            "render.device module state should be ready or degraded");
    const auto render_service = lifecycle->services().find_service("render");
    require(render_service.has_value(), "render service record should exist");
    require(render_service->state == core::ServiceState::Running ||
                render_service->state == core::ServiceState::Degraded,
            "render service should reflect the resolved graphics startup state");

    const auto window_record = lifecycle->module_record("ui.window_system");
    require(window_record.has_value(), "ui.window_system module record should exist");
    require(window_record->state == core::ModuleAssemblyState::Disabled,
            "ui.window_system should be disabled in headless mode");

    const auto session_restore_record = lifecycle->module_record("app.session_restore");
    require(session_restore_record.has_value(),
            "app.session_restore module record should exist");
    require(session_restore_record->state == core::ModuleAssemblyState::Ready,
            "app.session_restore should complete ready for a fresh session");

    const auto health_record = lifecycle->module_record("diag.health");
    require(health_record.has_value(),
            "diag.health module record should exist");
    require(health_record->state == core::ModuleAssemblyState::Ready ||
                health_record->state == core::ModuleAssemblyState::Degraded,
            "diag.health module state should reflect the published startup health snapshot");
    require(lifecycle->session_fact("diag.health.check_count") == "5",
            "application launch smoke should publish health check cardinality");
    require(lifecycle->session_fact("diag.health.check_names") ==
                "memory_usage,cpu_count,runtime_root_disk,cache_disk,recovery_disk",
            "application launch smoke should publish health check names in execution order");
    require(lifecycle->session_fact("diag.health.check.memory_usage.name") == "memory_usage",
            "application launch smoke should publish the memory check name");
    require(lifecycle->session_fact("diag.health.check.memory_usage.category") == "memory",
            "application launch smoke should publish the memory check category");
    require(!lifecycle->session_fact("diag.health.check.memory_usage.status").empty(),
            "application launch smoke should publish the memory check status");
    require(!lifecycle->session_fact("diag.health.check.memory_usage.message").empty(),
            "application launch smoke should publish the memory check message");
    require(lifecycle->session_fact("diag.health.check.memory_usage.unit") == "MB",
            "application launch smoke should publish the memory check unit");
    require(lifecycle->session_fact("diag.health.check.cpu_count.name") == "cpu_count",
            "application launch smoke should publish the cpu check name");
    require(lifecycle->session_fact("diag.health.check.cpu_count.category") == "cpu",
            "application launch smoke should publish the cpu check category");
    require(lifecycle->session_fact("diag.health.check.cpu_count.status") == "ok",
            "application launch smoke should publish the cpu check status");
    require(lifecycle->session_fact("diag.health.check.runtime_root_disk.category") == "disk",
            "application launch smoke should publish the runtime-root disk check category");
    require(lifecycle->session_fact("diag.health.check.cache_disk.category") == "disk",
            "application launch smoke should publish the cache disk check category");
    require(lifecycle->session_fact("diag.health.check.recovery_disk.category") == "disk",
            "application launch smoke should publish the recovery disk check category");
    require(lifecycle->session_fact("diag.health.checks.2.name") == "runtime_root_disk",
            "application launch smoke should publish indexed disk health checks");
    require(lifecycle->session_fact("diag.health.checks.2.category") == "disk",
            "application launch smoke should publish indexed disk health categories");
    require(lifecycle->session_fact("diag.health.checks.2.unit") == "MB",
            "application launch smoke should publish indexed disk health units");
    require(!lifecycle->session_fact("diag.health.report_path").empty(),
            "application launch smoke should publish the health report path");

    const auto session_runtime_service =
        lifecycle->services().find_service("app.session_runtime");
    require(session_runtime_service.has_value(),
            "session runtime service record should exist");
    require(session_runtime_service->state == core::ServiceState::Running,
            "session runtime service should be running after startup");

    const auto crash_handlers_service =
        lifecycle->services().find_service("diag.crash_handlers");
    require(crash_handlers_service.has_value(),
            "crash handler service record should exist");
    require(crash_handlers_service->state == core::ServiceState::Running,
            "crash handler service should be running after startup");

    const auto runtime_policy_service =
        lifecycle->services().find_service("security.runtime_policy");
    require(runtime_policy_service.has_value(),
            "runtime policy service record should exist");
    require(runtime_policy_service->state == core::ServiceState::Running,
            "runtime policy service should be running after startup");

    const auto health_service = lifecycle->services().find_service("diag.health");
    require(health_service.has_value(),
            "health reporter service record should exist");
    require(is_runtime_service_active(health_service->state),
            "health reporter service should mirror the health module state");

    const auto plugin_catalog_record = lifecycle->module_record("app.plugin_catalog");
    require(plugin_catalog_record.has_value(),
            "app.plugin_catalog module record should exist");
    require(plugin_catalog_record->state == core::ModuleAssemblyState::Ready,
            "app.plugin_catalog should complete ready when the scan succeeds");
    require(lifecycle->session_fact("plugin_catalog.total_entries") == "0",
            "plugin_catalog total_entries fact should reflect an empty fresh runtime");
    require(lifecycle->session_fact("plugin_catalog.ready_entries") == "0",
            "plugin_catalog ready_entries fact should reflect an empty fresh runtime");
    require(!lifecycle->session_fact("plugin_catalog.summary").empty(),
            "plugin_catalog summary fact should be published");
    require(!lifecycle->session_fact("plugin_catalog.endpoint").empty(),
            "plugin_catalog endpoint fact should be published");

    const auto plugin_catalog_service = lifecycle->services().find_service("app.plugin_catalog");
    require(plugin_catalog_service.has_value(),
            "plugin catalog service record should exist");
    require(plugin_catalog_service->state == core::ServiceState::Running,
            "plugin catalog service should be marked running after a successful scan");

    const auto resolved_plugin_catalog_service = lifecycle->resolve_service("app.plugin_catalog");
    require(resolved_plugin_catalog_service.has_value(),
            "plugin catalog service should be discoverable through the lifecycle registry");
    require(resolved_plugin_catalog_service->contract == "hola.app.plugin_catalog",
            "plugin catalog service contract should match the lifecycle registration");
    require(resolved_plugin_catalog_service->available,
            "plugin catalog service should be available after startup");

    const core::SessionSnapshot& session = lifecycle->session();
    require(find_boot_record(session, core::BootStage::Idle) == nullptr,
            "component-only launch pipeline steps should not publish idle boot stages");

    const core::BootRecord* graphics_boot = find_boot_record(session, core::BootStage::Graphics);
    require(graphics_boot != nullptr, "graphics boot stage should be recorded");
    require(graphics_boot->success, "graphics boot stage should complete successfully");
    require(!graphics_boot->detail.empty(), "graphics boot stage should carry detail");

    const core::BootRecord* window_boot = find_boot_record(session, core::BootStage::WindowSystem);
    require(window_boot != nullptr, "window system boot stage should be recorded");
    require(window_boot->success, "window system boot stage should complete successfully");
    require(window_boot->detail == "disabled by headless mode",
            "window system boot stage detail should reflect headless mode");

    const core::BootRecord* session_restore_boot =
        find_boot_record(session, core::BootStage::SessionRestore);
    require(session_restore_boot != nullptr, "session restore boot stage should be recorded");
    require(session_restore_boot->success,
            "session restore boot stage should complete successfully");
    require(session_restore_boot->detail == "launch mode new_session, started new session, 0 workspace contexts restored",
            "session restore boot stage detail should reflect a fresh-session launch");

    application.shutdown();

    const auto shutdown_snapshot = load_session_snapshot(runtime_root);
    const auto shutdown_application_record =
        snapshot_module_record(shutdown_snapshot, "app.application");
    require(shutdown_application_record.has_value(),
            "shutdown snapshot should preserve the application component record");
    require(shutdown_application_record->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark the application component stopped");

    const auto shutdown_render_record =
        snapshot_module_record(shutdown_snapshot, "render.device");
    require(shutdown_render_record.has_value(),
            "shutdown snapshot should preserve the render component record");
    require(shutdown_render_record->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark the render component stopped");

    const auto shutdown_runtime_policy =
        snapshot_module_record(shutdown_snapshot, "security.runtime_policy");
    require(shutdown_runtime_policy.has_value(),
            "shutdown snapshot should preserve the runtime policy component record");
    require(shutdown_runtime_policy->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark the runtime policy component stopped");

    const auto shutdown_session_runtime =
        snapshot_module_record(shutdown_snapshot, "app.session_runtime");
    require(shutdown_session_runtime.has_value(),
            "shutdown snapshot should preserve the session runtime component record");
    require(shutdown_session_runtime->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark the session runtime component stopped");

    const auto shutdown_plugin_catalog =
        snapshot_module_record(shutdown_snapshot, "app.plugin_catalog");
    require(shutdown_plugin_catalog.has_value(),
            "shutdown snapshot should preserve the plugin catalog component record");
    require(shutdown_plugin_catalog->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark the plugin catalog component stopped");

    const auto shutdown_session_restore =
        snapshot_module_record(shutdown_snapshot, "app.session_restore");
    require(shutdown_session_restore.has_value(),
            "shutdown snapshot should preserve the session restore component record");
    require(shutdown_session_restore->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark the session restore component stopped");

    const auto shutdown_health_record =
        snapshot_module_record(shutdown_snapshot, "diag.health");
    require(shutdown_health_record.has_value(),
            "shutdown snapshot should preserve the health reporter component record");
    require(shutdown_health_record->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark the health reporter component stopped");

    const auto shutdown_render_service =
        snapshot_service_record(shutdown_snapshot, "render");
    require(shutdown_render_service.has_value(),
            "shutdown snapshot should preserve the render service record");
    require(shutdown_render_service->state == core::ServiceState::Stopped,
            "shutdown snapshot should mark the render service stopped");

    const auto shutdown_main_service =
        snapshot_service_record(shutdown_snapshot, "main");
    require(shutdown_main_service.has_value(),
            "shutdown snapshot should preserve the main service record");
    require(shutdown_main_service->state == core::ServiceState::Stopped,
            "shutdown snapshot should mark the main service stopped");

    const auto shutdown_session_runtime_service =
        snapshot_service_record(shutdown_snapshot, "app.session_runtime");
    require(shutdown_session_runtime_service.has_value(),
            "shutdown snapshot should preserve the session runtime service record");
    require(shutdown_session_runtime_service->state == core::ServiceState::Stopped,
            "shutdown snapshot should mark the session runtime service stopped");

    const auto shutdown_crash_handlers_service =
        snapshot_service_record(shutdown_snapshot, "diag.crash_handlers");
    require(shutdown_crash_handlers_service.has_value(),
            "shutdown snapshot should preserve the crash handler service record");
    require(shutdown_crash_handlers_service->state == core::ServiceState::Stopped,
            "shutdown snapshot should mark the crash handler service stopped");

    const auto shutdown_runtime_policy_service =
        snapshot_service_record(shutdown_snapshot, "security.runtime_policy");
    require(shutdown_runtime_policy_service.has_value(),
            "shutdown snapshot should preserve the runtime policy service record");
    require(shutdown_runtime_policy_service->state == core::ServiceState::Stopped,
            "shutdown snapshot should mark the runtime policy service stopped");

    const auto shutdown_health_supervised_service =
        snapshot_service_record(shutdown_snapshot, "diag.health");
    require(shutdown_health_supervised_service.has_value(),
            "shutdown snapshot should preserve the health reporter service record");
    require(shutdown_health_supervised_service->state == core::ServiceState::Stopped,
            "shutdown snapshot should mark the health reporter service stopped");

    const auto shutdown_registrations = load_service_registry_registrations(runtime_root);
    const ServiceRegistration* shutdown_health_service =
        find_service_registration(shutdown_registrations, "diag.health");
    require(shutdown_health_service != nullptr,
            "shutdown service registry snapshot should preserve the health reporter registration");
    require(!shutdown_health_service->available,
            "shutdown service registry snapshot should mark the health reporter unavailable");

    const auto shutdown_plugin_catalog_service =
        snapshot_service_record(shutdown_snapshot, "app.plugin_catalog");
    require(shutdown_plugin_catalog_service.has_value(),
            "shutdown snapshot should preserve the plugin catalog service record");
    require(shutdown_plugin_catalog_service->state == core::ServiceState::Stopped,
            "shutdown snapshot should mark the plugin catalog service stopped");

    const auto shutdown_audio_service =
        snapshot_service_record(shutdown_snapshot, "audio");
    require(shutdown_audio_service.has_value(),
            "shutdown snapshot should preserve the audio service record");
    require(shutdown_audio_service->state == core::ServiceState::Disabled,
            "shutdown snapshot should preserve disabled audio service state in headless mode");

    std::filesystem::remove_all(runtime_root);
}

void assert_application_plugin_catalog_surfaces_scanned_entries() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto plugin_root = runtime_root / "plugins";
    const auto ofx_root = runtime_root / "ofx";
    const auto alpha_manifest = plugin_root / "01_alpha" / "plugin.json";
    const auto beta_manifest = plugin_root / "02_beta" / "plugin.json";
    const auto broken_manifest = plugin_root / "03_broken" / "plugin.json";
    const auto alpha_library = plugin_root / "01_alpha" / "alpha.base.dll";
    const auto beta_library = plugin_root / "02_beta" / "beta.fx.dll";
    std::filesystem::create_directories(ofx_root);
    write_text_file(alpha_library, "alpha-base-plugin");
    write_text_file(beta_library, "beta-fx-plugin");
    seed_plugin_manifest(alpha_manifest, "alpha.base", alpha_library.filename().string());

    app::PluginDependency alpha_dependency;
    alpha_dependency.plugin_id = "alpha.base";
    alpha_dependency.minimum_version = SemanticVersion{1, 0, 0};
    seed_plugin_manifest(beta_manifest,
                         "beta.fx",
                         beta_library.filename().string(),
                         {alpha_dependency});
    write_text_file(broken_manifest, "{ invalid json");

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationPluginCatalogEntriesSmoke";
    config.headless = true;
    config.safe_mode = false;
    config.ofx_plugin_path = ofx_root.string();

    require(application.init(config),
            "application init should succeed for plugin catalog entries smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for plugin catalog entries smoke");

    const auto plugin_catalog_record = lifecycle->module_record("app.plugin_catalog");
    require(plugin_catalog_record.has_value(),
            "plugin catalog entries smoke should expose a plugin catalog module record");
    require(plugin_catalog_record->state == core::ModuleAssemblyState::Degraded,
            "plugin catalog entries smoke should mark plugin catalog degraded when scan warnings "
            "or invalid manifests are present");

    const auto plugin_catalog_service = lifecycle->services().find_service("app.plugin_catalog");
    require(plugin_catalog_service.has_value(),
            "plugin catalog entries smoke should expose a plugin catalog service record");
    require(plugin_catalog_service->state == core::ServiceState::Degraded,
            "plugin catalog entries smoke should keep the plugin catalog service discoverable "
            "while degraded");

    require(lifecycle->session_fact("plugin_catalog.total_entries") == "3",
            "plugin catalog entries smoke should report three scanned entries");
    require(lifecycle->session_fact("plugin_catalog.ready_entries") == "2",
            "plugin catalog entries smoke should report two ready plugin entries");
    require(lifecycle->session_fact("plugin_catalog.invalid_entries") == "1",
            "plugin catalog entries smoke should report one invalid plugin entry");
    require(lifecycle->session_fact("plugin_catalog.warning_count") == "2",
            "plugin catalog entries smoke should report validation warnings for unsigned ready "
            "plugins");
    require(lifecycle->session_fact("plugin_catalog.scan_issue_count") == "0",
            "plugin catalog entries smoke should not fabricate root scan issues");
    require(lifecycle->session_fact("plugin_catalog.load_order") == "alpha.base,beta.fx",
            "plugin catalog entries smoke should publish dependency-resolved load order");

    const std::string normalized_alpha_manifest = path::normalize(alpha_manifest.string());
    const std::string normalized_beta_manifest = path::normalize(beta_manifest.string());
    const std::string normalized_broken_manifest = path::normalize(broken_manifest.string());
    const std::string normalized_alpha_library = path::normalize(alpha_library.string());
    const std::string normalized_beta_library = path::normalize(beta_library.string());

    require(lifecycle->session_fact("plugin_catalog.entries.0.plugin_id") == "alpha.base",
            "plugin catalog entries smoke should expose the first plugin id");
    require(lifecycle->session_fact("plugin_catalog.entries.0.state") == "ready",
            "plugin catalog entries smoke should expose the ready alpha plugin state");
    require(lifecycle->session_fact("plugin_catalog.entries.0.loadable") == "true",
            "plugin catalog entries smoke should mark the alpha plugin loadable");
    require(lifecycle->session_fact("plugin_catalog.entries.0.manifest_path") ==
                normalized_alpha_manifest,
            "plugin catalog entries smoke should expose the normalized alpha manifest path");
    require(lifecycle->session_fact("plugin_catalog.entries.0.resolved_library_path") ==
                normalized_alpha_library,
            "plugin catalog entries smoke should expose the normalized alpha library path");
    require(lifecycle->session_fact("plugin_catalog.entries.0.warning_count") == "1",
            "plugin catalog entries smoke should count the alpha signature warning");
    require(lifecycle->session_fact("plugin_catalog.entries.0.error_count") == "0",
            "plugin catalog entries smoke should keep alpha free of hard errors");
    require(lifecycle->session_fact("plugin_catalog.entries.0.permissions_ok") == "true",
            "plugin catalog entries smoke should validate alpha against plugin-load permissions");
    require(lifecycle->session_fact("plugin_catalog.entries.0.api_version") == "1.0.0",
            "plugin catalog entries smoke should expose the alpha api version");
    require(lifecycle->session_fact("plugin_catalog.entries.0.capability_count") == "1",
            "plugin catalog entries smoke should expose alpha capability count");
    require(lifecycle->session_fact("plugin_catalog.entries.0.capabilities_csv") == "boot",
            "plugin catalog entries smoke should expose alpha capability csv");
    require(lifecycle->session_fact("plugin_catalog.entries.0.capabilities.0") == "boot",
            "plugin catalog entries smoke should expose alpha capability detail");
    require(lifecycle->session_fact("plugin_catalog.entries.0.issues.0.severity") == "warning",
            "plugin catalog entries smoke should expose alpha issue severity");
    require(lifecycle->session_fact("plugin_catalog.entries.0.issues.0.code") ==
                "plugin_validation_warning",
            "plugin catalog entries smoke should expose alpha issue code");
    require(lifecycle->session_fact("plugin_catalog.entries.0.issues.0.message")
                .find("Plugin signature sidecar not found") != std::string::npos,
            "plugin catalog entries smoke should expose alpha issue detail");

    require(lifecycle->session_fact("plugin_catalog.entries.1.plugin_id") == "beta.fx",
            "plugin catalog entries smoke should expose the dependent beta plugin id");
    require(lifecycle->session_fact("plugin_catalog.entries.1.state") == "ready",
            "plugin catalog entries smoke should expose the ready beta plugin state");
    require(lifecycle->session_fact("plugin_catalog.entries.1.loadable") == "true",
            "plugin catalog entries smoke should mark the beta plugin loadable");
    require(lifecycle->session_fact("plugin_catalog.entries.1.manifest_path") ==
                normalized_beta_manifest,
            "plugin catalog entries smoke should expose the normalized beta manifest path");
    require(lifecycle->session_fact("plugin_catalog.entries.1.resolved_library_path") ==
                normalized_beta_library,
            "plugin catalog entries smoke should expose the normalized beta library path");
    require(lifecycle->session_fact("plugin_catalog.entries.1.dependency_count") == "1",
            "plugin catalog entries smoke should expose beta's dependency count");
    require(lifecycle->session_fact("plugin_catalog.entries.1.warning_count") == "1",
            "plugin catalog entries smoke should count the beta signature warning");
    require(lifecycle->session_fact("plugin_catalog.entries.1.error_count") == "0",
            "plugin catalog entries smoke should keep beta free of hard errors");
    require(lifecycle->session_fact("plugin_catalog.entries.1.capabilities_csv") == "boot",
            "plugin catalog entries smoke should expose beta capability csv");
    require(lifecycle->session_fact("plugin_catalog.entries.1.dependencies_csv") == "alpha.base",
            "plugin catalog entries smoke should expose beta dependency ids");
    require(lifecycle->session_fact("plugin_catalog.entries.1.dependencies.0.plugin_id") ==
                "alpha.base",
            "plugin catalog entries smoke should expose beta dependency id detail");
    require(lifecycle->session_fact("plugin_catalog.entries.1.dependencies.0.min_version") ==
                "1.0.0",
            "plugin catalog entries smoke should expose beta dependency minimum version");
    require(lifecycle->session_fact("plugin_catalog.entries.1.dependencies.0.optional") ==
                "false",
            "plugin catalog entries smoke should expose beta dependency optional flag");
    require(lifecycle->session_fact("plugin_catalog.entries.1.issues.0.code") ==
                "plugin_validation_warning",
            "plugin catalog entries smoke should expose beta issue code");

    require(lifecycle->session_fact("plugin_catalog.entries.2.plugin_id").empty(),
            "plugin catalog entries smoke should leave invalid-manifest plugin id empty");
    require(lifecycle->session_fact("plugin_catalog.entries.2.state") == "invalid_manifest",
            "plugin catalog entries smoke should expose the invalid manifest state");
    require(lifecycle->session_fact("plugin_catalog.entries.2.loadable") == "false",
            "plugin catalog entries smoke should keep invalid manifests non-loadable");
    require(lifecycle->session_fact("plugin_catalog.entries.2.manifest_path") ==
                normalized_broken_manifest,
            "plugin catalog entries smoke should expose the normalized broken manifest path");
    require(lifecycle->session_fact("plugin_catalog.entries.2.resolved_library_path").empty(),
            "plugin catalog entries smoke should not resolve a library for invalid manifests");
    require(lifecycle->session_fact("plugin_catalog.entries.2.issue_count") == "1",
            "plugin catalog entries smoke should surface one parse issue for the broken "
            "manifest");
    require(lifecycle->session_fact("plugin_catalog.entries.2.error_count") == "1",
            "plugin catalog entries smoke should count the broken manifest as a hard error");
    require(lifecycle->session_fact("plugin_catalog.entries.2.capability_count") == "0",
            "plugin catalog entries smoke should keep invalid manifests free of capabilities");
    require(lifecycle->session_fact("plugin_catalog.entries.2.dependencies_csv").empty(),
            "plugin catalog entries smoke should keep invalid manifests free of dependencies");
    require(lifecycle->session_fact("plugin_catalog.entries.2.issues.0.severity") == "error",
            "plugin catalog entries smoke should expose invalid manifest issue severity");
    require(lifecycle->session_fact("plugin_catalog.entries.2.issues.0.code") ==
                "manifest_parse_error",
            "plugin catalog entries smoke should expose invalid manifest issue code");
    require(!lifecycle->session_fact("plugin_catalog.entries.2.issues.0.message").empty(),
            "plugin catalog entries smoke should expose invalid manifest issue detail");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_failed_init_shutdowns_runtime_services() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationInitFailureShutdownSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = (runtime_root / "projects" / "missing_project.hola").string();

    require(!application.init(config),
            "application init should fail when the explicit startup project is missing");
    require(application.lifecycle() == nullptr,
            "application lifecycle should be cleared after failed init shutdown");

    const auto shutdown_snapshot = load_session_snapshot(runtime_root);
    require(shutdown_snapshot.last_exit == core::ExitKind::Forced,
            "failed init shutdown smoke should persist a forced exit");
    require(!shutdown_snapshot.last_action.empty(),
            "failed init shutdown smoke should preserve the launch failure detail");
    require(snapshot_fact(shutdown_snapshot, "launch.completed") == "false",
            "failed init shutdown smoke should keep launch.completed false");
    require(snapshot_fact(shutdown_snapshot, "launch.failed") == "true",
            "failed init shutdown smoke should publish the failed launch fact");
    require(snapshot_fact(shutdown_snapshot, "launch.failure_detail") ==
                shutdown_snapshot.last_action,
            "failed init shutdown smoke should preserve the launch failure detail fact");
    require(snapshot_fact(shutdown_snapshot, "launch.startup_path").empty(),
            "failed init shutdown smoke should clear final launch startup_path facts");
    require(snapshot_fact(shutdown_snapshot, "launch.use_recovery") == "false",
            "failed init shutdown smoke should not report a successful recovery launch");
    require(snapshot_fact(shutdown_snapshot, "launch.opened_existing_project") == "false",
            "failed init shutdown smoke should not report a completed project open");
    require(snapshot_fact(shutdown_snapshot, "launch.used_recovery_autosave") == "false",
            "failed init shutdown smoke should not report a recovery autosave success");
    require(snapshot_fact(shutdown_snapshot, "recovery.restore_mode") == "failed",
            "failed init shutdown smoke should publish the failed restore_mode");

    const auto failed_launch = snapshot_module_record(shutdown_snapshot, "app.launch");
    require(failed_launch.has_value(),
            "failed init shutdown smoke should preserve the failed app.launch record");
    require(failed_launch->state == core::ModuleAssemblyState::Failed,
            "failed init shutdown smoke should keep app.launch in the failed state");

    const auto failed_application = snapshot_module_record(shutdown_snapshot, "app.application");
    require(failed_application.has_value(),
            "failed init shutdown smoke should preserve the failed application record");
    require(failed_application->state == core::ModuleAssemblyState::Failed,
            "failed init shutdown smoke should keep the application component failed");

    const auto failed_session_restore = snapshot_module_record(shutdown_snapshot, "app.session_restore");
    require(failed_session_restore.has_value(),
            "failed init shutdown smoke should preserve the failed session restore record");
    require(failed_session_restore->state == core::ModuleAssemblyState::Failed,
            "failed init shutdown smoke should keep session restore failed when startup open fails");

    const auto shutdown_main_service = snapshot_service_record(shutdown_snapshot, "main");
    require(shutdown_main_service.has_value(),
            "failed init shutdown smoke should persist the main service record");
    require(shutdown_main_service->state == core::ServiceState::Stopped,
            "failed init shutdown smoke should stop the main service before snapshot");

    const auto shutdown_render_service = snapshot_service_record(shutdown_snapshot, "render");
    require(shutdown_render_service.has_value(),
            "failed init shutdown smoke should persist the render service record");
    require(shutdown_render_service->state == core::ServiceState::Stopped,
            "failed init shutdown smoke should stop the render service before snapshot");

    const auto shutdown_plugin_catalog_service =
        snapshot_service_record(shutdown_snapshot, "app.plugin_catalog");
    require(shutdown_plugin_catalog_service.has_value(),
            "failed init shutdown smoke should persist the plugin catalog service record");
    require(shutdown_plugin_catalog_service->state == core::ServiceState::Stopped,
            "failed init shutdown smoke should stop the plugin catalog service before snapshot");

    const auto shutdown_session_runtime_service =
        snapshot_service_record(shutdown_snapshot, "app.session_runtime");
    require(shutdown_session_runtime_service.has_value(),
            "failed init shutdown smoke should persist the session runtime service record");
    require(shutdown_session_runtime_service->state == core::ServiceState::Stopped,
            "failed init shutdown smoke should stop the session runtime service before snapshot");
    require(shutdown_session_runtime_service->detail.find("shutdown after launch failure") !=
                std::string::npos,
            "failed init shutdown smoke should preserve launch-failure shutdown detail on the "
            "session runtime service");

    const auto shutdown_crash_handlers_service =
        snapshot_service_record(shutdown_snapshot, "diag.crash_handlers");
    require(shutdown_crash_handlers_service.has_value(),
            "failed init shutdown smoke should persist the crash handler service record");
    require(shutdown_crash_handlers_service->state == core::ServiceState::Stopped,
            "failed init shutdown smoke should stop crash handlers before snapshot");

    const auto shutdown_runtime_policy_service =
        snapshot_service_record(shutdown_snapshot, "security.runtime_policy");
    require(shutdown_runtime_policy_service.has_value(),
            "failed init shutdown smoke should persist the runtime policy service record");
    require(shutdown_runtime_policy_service->state == core::ServiceState::Stopped,
            "failed init shutdown smoke should stop the runtime policy service before snapshot");

    const auto shutdown_health_service = snapshot_service_record(shutdown_snapshot, "diag.health");
    require(shutdown_health_service.has_value(),
            "failed init shutdown smoke should persist the health reporter service record");
    require(shutdown_health_service->state == core::ServiceState::Stopped,
            "failed init shutdown smoke should stop the health reporter service before snapshot");

    const auto shutdown_registrations = load_service_registry_registrations(runtime_root);
    const ServiceRegistration* shutdown_main_registration =
        find_service_registration(shutdown_registrations, "main");
    require(shutdown_main_registration != nullptr,
            "failed init shutdown smoke should persist the main registry entry");
    require(!shutdown_main_registration->available,
            "failed init shutdown smoke should withdraw the main registry entry");

    const ServiceRegistration* shutdown_render_registration =
        find_service_registration(shutdown_registrations, "render");
    require(shutdown_render_registration != nullptr,
            "failed init shutdown smoke should persist the render registry entry");
    require(!shutdown_render_registration->available,
            "failed init shutdown smoke should withdraw the render registry entry");

    const ServiceRegistration* shutdown_plugin_catalog_registration =
        find_service_registration(shutdown_registrations, "app.plugin_catalog");
    require(shutdown_plugin_catalog_registration != nullptr,
            "failed init shutdown smoke should persist the plugin catalog registry entry");
    require(!shutdown_plugin_catalog_registration->available,
            "failed init shutdown smoke should withdraw the plugin catalog registry entry");

    const ServiceRegistration* shutdown_session_runtime_registration =
        find_service_registration(shutdown_registrations, "app.session_runtime");
    require(shutdown_session_runtime_registration != nullptr,
            "failed init shutdown smoke should persist the session runtime registry entry");
    require(!shutdown_session_runtime_registration->available,
            "failed init shutdown smoke should withdraw the session runtime registry entry");

    const ServiceRegistration* shutdown_crash_handlers_registration =
        find_service_registration(shutdown_registrations, "diag.crash_handlers");
    require(shutdown_crash_handlers_registration != nullptr,
            "failed init shutdown smoke should persist the crash handler registry entry");
    require(!shutdown_crash_handlers_registration->available,
            "failed init shutdown smoke should withdraw the crash handler registry entry");

    const ServiceRegistration* shutdown_runtime_policy_registration =
        find_service_registration(shutdown_registrations, "security.runtime_policy");
    require(shutdown_runtime_policy_registration != nullptr,
            "failed init shutdown smoke should persist the runtime policy registry entry");
    require(!shutdown_runtime_policy_registration->available,
            "failed init shutdown smoke should withdraw the runtime policy registry entry");

    const ServiceRegistration* shutdown_health_registration =
        find_service_registration(shutdown_registrations, "diag.health");
    require(shutdown_health_registration != nullptr,
            "failed init shutdown smoke should persist the health registry entry");
    require(!shutdown_health_registration->available,
            "failed init shutdown smoke should withdraw the health registry entry");

    std::filesystem::remove_all(runtime_root);
}

void assert_session_runtime_resolves_final_launch_facts() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "planned_restore.hola";
    const auto autosave_path = runtime_root / "recovery" / "planned_restore.autosave.hola";
    const std::string normalized_project_path = project_path.lexically_normal().string();
    const std::string normalized_autosave_path = autosave_path.lexically_normal().string();
    std::filesystem::create_directories(project_path.parent_path());
    std::filesystem::create_directories(autosave_path.parent_path());
    std::ofstream(project_path) << "{}";
    std::ofstream(autosave_path) << "{}";

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "SessionRuntimeLaunchFactsSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed");
        previous_lifecycle.set_active_surface("hola.restore.surface");
        previous_lifecycle.bind_project(StableId::generate(),
                                        "Planned Restore Project",
                                        project_path.string(),
                                        true);
        previous_lifecycle.note_autosave(autosave_path.string());
    }

    app::SessionRuntime runtime;
    AppConfig config;
    config.title = "SessionRuntimeLaunchFactsSmoke";
    config.headless = true;
    config.safe_mode = true;

    auto start_result = runtime.begin(config);
    require(start_result.ok(), "session runtime begin should succeed");
    require(start_result.value().restore_plan.use_recovery,
            "session runtime should detect the recovery autosave plan");
    require(start_result.value().restore_plan.startup_path == normalized_autosave_path,
            "session runtime should prefer the recovery autosave path");
    require(start_result.value().restore_plan.fallback_path == normalized_project_path,
            "session runtime should keep the primary project path as fallback");

    app::SessionRuntimeLaunchOutcome outcome;
    outcome.active_surface = "hola.workbench";
    outcome.restore_mode = "new_session";
    require(runtime.complete_launch(outcome).ok(),
            "session runtime complete_launch should succeed");

    const core::LifecycleKernel* lifecycle = runtime.lifecycle();
    require(lifecycle != nullptr, "session runtime lifecycle should remain available");
    require(lifecycle->session_fact("launch.planned_use_recovery") == "true",
            "planned launch should preserve the original recovery decision");
    require(lifecycle->session_fact("launch.planned_startup_path") == normalized_autosave_path,
            "planned launch startup path should keep the autosave candidate");
    require(lifecycle->session_fact("launch.planned_fallback_path") == normalized_project_path,
            "planned launch fallback path should keep the primary project candidate");
    require(lifecycle->session_fact("launch.use_recovery") == "false",
            "final launch use_recovery fact should reflect the actual outcome");
    require(lifecycle->session_fact("launch.startup_path").empty(),
            "final launch startup path should be empty for a fresh session");
    require(lifecycle->session_fact("launch.fallback_path").empty(),
            "final launch fallback path should clear once launch is resolved");
    require(lifecycle->session_fact("launch.opened_existing_project") == "false",
            "final launch should record that no project was opened");
    require(lifecycle->session_fact("launch.used_recovery_autosave") == "false",
            "final launch should record that no recovery autosave was used");
    require(lifecycle->session_fact("launch.completed") == "true",
            "final launch should mark completion");
    require(lifecycle->session_fact("launch.failed") == "false",
            "final launch should clear any failed-launch fact");
    require(lifecycle->session_fact("launch.failure_detail").empty(),
            "final launch should clear any failed-launch detail");
    require(lifecycle->session_fact("recovery.restore_mode") == "new_session",
            "recovery restore_mode fact should follow the completed launch");

    require(runtime.begin_shutdown(core::ExitKind::Clean,
                                   "application_launch_smoke.session_runtime_shutdown").ok(),
            "session runtime begin_shutdown should succeed");
    require(runtime.finish_shutdown().ok(),
            "session runtime finish_shutdown should succeed");
    std::filesystem::remove_all(runtime_root);
}

void assert_session_runtime_skips_missing_recovery_after_clean_shutdown() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "clean_restore.hola";
    const std::string normalized_project_path = project_path.lexically_normal().string();
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "SessionRuntimeCleanRestoreSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for clean restore smoke");
        previous_lifecycle.set_active_surface("hola.restore.surface");

        const StableId project_id = StableId::generate();
        previous_lifecycle.bind_project(project_id,
                                        "Clean Restore Project",
                                        project_path.string(),
                                        false);

        core::LifecycleBridge bridge(&previous_lifecycle);
        core::LifecycleWorkspaceEntryDescriptor descriptor;
        descriptor.entry_id = project_id;
        descriptor.binding_key = "app.project";
        descriptor.module = "app";
        descriptor.surface = "hola.restore.surface";
        descriptor.kind = "project";
        descriptor.display_name = "Clean Restore Project";
        descriptor.primary_path = project_path.string();
        descriptor.recovery_path = previous_lifecycle.session().project.autosave_path;
        descriptor.modified = false;
        descriptor.restore_on_launch = true;
        descriptor.metadata_json = "{\"schema\":\"hola.project\"}";
        require_ok(bridge.sync_workspace_entry(descriptor),
                   "previous lifecycle should persist the clean project workspace entry");

        require(previous_lifecycle.begin_shutdown(
                    core::ExitKind::Clean,
                    "application_launch_smoke.clean_restore_previous_shutdown").ok(),
                "previous lifecycle clean shutdown should begin");
        require(previous_lifecycle.finish_shutdown().ok(),
                "previous lifecycle clean shutdown should finish");
    }

    app::SessionRuntime runtime;
    AppConfig config;
    config.title = "SessionRuntimeCleanRestoreSmoke";
    config.headless = true;
    config.safe_mode = true;

    auto start_result = runtime.begin(config);
    require(start_result.ok(),
            "session runtime begin should succeed for clean restore smoke");
    require(!start_result.value().restore_plan.use_recovery,
            "clean shutdown should not use a missing recovery autosave candidate");
    require(start_result.value().restore_plan.startup_path == normalized_project_path,
            "clean shutdown should restore the primary project path directly");
    require(start_result.value().restore_plan.fallback_path.empty(),
            "clean shutdown without a recovery file should not plan a fallback path");

    app::SessionRuntimeLaunchOutcome outcome;
    outcome.active_surface = "hola.restore.surface";
    outcome.startup_path = normalized_project_path;
    outcome.restore_mode = "restore";
    outcome.opened_existing_project = true;
    require(runtime.complete_launch(outcome).ok(),
            "session runtime complete_launch should succeed for clean restore smoke");

    const core::LifecycleKernel* lifecycle = runtime.lifecycle();
    require(lifecycle != nullptr,
            "session runtime lifecycle should remain available for clean restore smoke");
    require(lifecycle->session_fact("launch.planned_use_recovery") == "false",
            "planned launch should not record recovery usage for a missing autosave candidate");
    require(lifecycle->session_fact("launch.planned_startup_path") == normalized_project_path,
            "planned launch should point at the primary project path after a clean shutdown");
    require(lifecycle->session_fact("launch.planned_fallback_path").empty(),
            "planned launch should not publish a fallback path after a clean shutdown");
    require(lifecycle->session_fact("launch.use_recovery") == "false",
            "final launch should not report recovery usage after a clean shutdown");
    require(lifecycle->session_fact("launch.startup_path") == normalized_project_path,
            "final launch should preserve the restored primary project path");
    require(lifecycle->session_fact("launch.opened_existing_project") == "true",
            "final launch should record that the previous project reopened");
    require(lifecycle->session_fact("launch.used_recovery_autosave") == "false",
            "final launch should record that no recovery autosave was used");
    require(lifecycle->session_fact("recovery.restore_mode") == "restore",
            "restore mode should remain a normal previous-project restore");
    require(lifecycle->session_fact("launch.completed") == "true",
            "clean restore launch should mark completion");
    require(lifecycle->session_fact("launch.failed") == "false",
            "clean restore launch should clear any failed-launch fact");
    require(lifecycle->session_fact("launch.failure_detail").empty(),
            "clean restore launch should clear any failed-launch detail");

    require(runtime.begin_shutdown(
                core::ExitKind::Clean,
                "application_launch_smoke.clean_restore_shutdown").ok(),
            "clean restore shutdown should begin");
    require(runtime.finish_shutdown().ok(),
            "clean restore shutdown should finish");
    std::filesystem::remove_all(runtime_root);
}

void assert_session_runtime_surfaces_pending_crash_reports() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    diag::CrashReport report = diag::generate_crash_report("AccessViolation", "RenderGraph::submit");
    report.timestamp = 1700000000;
    report.last_action = "transport.play";
    report.project_name = "Crash Recovery Smoke";

    const auto expected_crash_report_path =
        (runtime_root / "crash" / ("crash_" + std::to_string(report.timestamp) + ".json"))
            .lexically_normal()
            .string();
    require(diag::save_crash_report(report, (runtime_root / "crash").string()).ok(),
            "crash report save should succeed");

    app::SessionRuntime runtime;
    AppConfig config;
    config.title = "SessionRuntimeCrashReportSmoke";
    config.headless = true;
    config.safe_mode = true;

    auto start_result = runtime.begin(config);
    require(start_result.ok(), "session runtime begin should succeed with pending crash reports");
    require(start_result.value().restore_plan.crash_reports.size() == 1,
            "session runtime should surface the pending crash report in the restore plan");

    const core::LifecycleKernel* lifecycle = runtime.lifecycle();
    require(lifecycle != nullptr, "session runtime lifecycle should remain available");

    const auto crash_handlers = lifecycle->module_record("diag.crash_handlers");
    require(crash_handlers.has_value(), "crash handler component should be registered");
    require(crash_handlers->state == core::ModuleAssemblyState::Degraded,
            "pending crash reports should degrade the crash handler component state");
    require(crash_handlers->detail.find("pending crash report") != std::string::npos,
            "crash handler detail should mention pending crash reports");
    require(crash_handlers->detail.find(report.crash_reason) != std::string::npos,
            "crash handler detail should include the latest crash reason");

    require(lifecycle->session_fact("launch.planned_crash_report_count") == "1",
            "planned crash report count fact mismatch");
    require(lifecycle->session_fact("recovery.crash_report.latest.path") ==
                expected_crash_report_path,
            "latest crash report path fact mismatch");
    require(lifecycle->session_fact("recovery.crash_report.latest.reason") ==
                report.crash_reason,
            "latest crash report reason fact mismatch");
    require(lifecycle->session_fact("recovery.crash_report.latest.location") ==
                report.crash_location,
            "latest crash report location fact mismatch");
    require(lifecycle->session_fact("recovery.crash_report.latest.last_action") ==
                report.last_action,
            "latest crash report last_action fact mismatch");
    require(lifecycle->session_fact("recovery.crash_report.latest.project_name") ==
                report.project_name,
            "latest crash report project_name fact mismatch");
    require(lifecycle->session_fact("recovery.crash_report.latest.timestamp") ==
                std::to_string(report.timestamp),
            "latest crash report timestamp fact mismatch");
    require(lifecycle->session_fact("recovery.crash_report.load_error").empty(),
            "successful crash report load should not leave a load_error fact");

    require(runtime.begin_shutdown(core::ExitKind::Clean,
                                   "application_launch_smoke.session_runtime_crash_shutdown").ok(),
            "session runtime begin_shutdown should succeed after crash report smoke");
    require(runtime.finish_shutdown().ok(),
            "session runtime finish_shutdown should succeed after crash report smoke");

    require(!std::filesystem::exists(expected_crash_report_path),
            "clean shutdown should clear the surfaced crash report file");

    const auto shutdown_snapshot = load_session_snapshot(runtime_root);
    require(snapshot_fact(shutdown_snapshot, "launch.planned_crash_report_count") == "1",
            "shutdown snapshot should preserve the launch-time planned crash report count");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report_count") == "0",
            "shutdown snapshot should clear pending crash report count after cleanup");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.cleared_count") == "1",
            "shutdown snapshot should record the number of cleared crash reports");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.latest.path").empty(),
            "shutdown snapshot should clear latest crash report path after cleanup");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.latest.reason").empty(),
            "shutdown snapshot should clear latest crash report reason after cleanup");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.latest.location").empty(),
            "shutdown snapshot should clear latest crash report location after cleanup");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.latest.last_action").empty(),
            "shutdown snapshot should clear latest crash report last_action after cleanup");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.latest.project_name").empty(),
            "shutdown snapshot should clear latest crash report project_name after cleanup");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.latest.timestamp").empty(),
            "shutdown snapshot should clear latest crash report timestamp after cleanup");
    require(snapshot_fact(shutdown_snapshot, "recovery.crash_report.load_error").empty(),
            "shutdown snapshot should clear crash report load_error after cleanup");

    const auto shutdown_crash_handlers =
        snapshot_module_record(shutdown_snapshot, "diag.crash_handlers");
    require(shutdown_crash_handlers.has_value(),
            "shutdown snapshot should keep the crash handler component record");
    require(shutdown_crash_handlers->state == core::ModuleAssemblyState::Stopped,
            "shutdown snapshot should mark crash handlers stopped after cleanup");
    require(shutdown_crash_handlers->detail == "pending crash reports cleared before shutdown",
            "shutdown snapshot should describe crash report cleanup before shutdown");

    app::SessionRuntime next_runtime;
    auto next_start_result = next_runtime.begin(config);
    require(next_start_result.ok(),
            "next session runtime begin should succeed after crash report cleanup");
    require(next_start_result.value().restore_plan.crash_reports.empty(),
            "next launch should not keep the previously surfaced crash report pending");

    const core::LifecycleKernel* next_lifecycle = next_runtime.lifecycle();
    require(next_lifecycle != nullptr,
            "next session runtime lifecycle should remain available after crash cleanup");
    require(next_lifecycle->session_fact("launch.planned_crash_report_count") == "0",
            "next launch should publish zero planned crash reports");
    require(next_lifecycle->session_fact("recovery.crash_report.latest.path").empty(),
            "next launch should clear the previous latest crash report path fact");
    require(next_lifecycle->session_fact("recovery.crash_report.latest.reason").empty(),
            "next launch should clear the previous latest crash report reason fact");
    require(next_lifecycle->session_fact("recovery.crash_report.latest.location").empty(),
            "next launch should clear the previous latest crash report location fact");
    require(next_lifecycle->session_fact("recovery.crash_report.latest.last_action").empty(),
            "next launch should clear the previous latest crash report last_action fact");
    require(next_lifecycle->session_fact("recovery.crash_report.latest.project_name").empty(),
            "next launch should clear the previous latest crash report project_name fact");
    require(next_lifecycle->session_fact("recovery.crash_report.latest.timestamp").empty(),
            "next launch should clear the previous latest crash report timestamp fact");
    require(next_lifecycle->session_fact("recovery.crash_report.load_error").empty(),
            "next launch should not keep a stale crash report load_error fact");

    const auto next_crash_handlers = next_lifecycle->module_record("diag.crash_handlers");
    require(next_crash_handlers.has_value(),
            "crash handler component should still be registered after cleanup");
    require(next_crash_handlers->state == core::ModuleAssemblyState::Ready,
            "crash handler component should recover to ready once pending reports are cleared");

    require(next_runtime.begin_shutdown(core::ExitKind::Clean,
                                        "application_launch_smoke.session_runtime_post_cleanup_shutdown").ok(),
            "next session runtime begin_shutdown should succeed after crash cleanup");
    require(next_runtime.finish_shutdown().ok(),
            "next session runtime finish_shutdown should succeed after crash cleanup");
    std::filesystem::remove_all(runtime_root);
}

void assert_session_runtime_recovers_service_registry_snapshot_metadata() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    AppConfig config;
    config.title = "SessionRuntimeServiceRegistryRecoverySmoke";
    config.headless = true;
    config.safe_mode = true;

    auto& application = Application::instance();
    require(application.init(config),
            "application init should succeed for service registry recovery smoke");
    const core::LifecycleKernel* application_lifecycle = application.lifecycle();
    require(application_lifecycle != nullptr,
            "application lifecycle should be available for service registry recovery smoke");
    application.shutdown();

    const std::string expected_snapshot_path =
        path::normalize((runtime_root / "state" / "service_registry.json").string());
    const auto persisted_registrations = load_service_registry_registrations(runtime_root);
    require(!persisted_registrations.empty(),
            "service registry recovery smoke should persist registrations");
    const ServiceRegistration* persisted_plugin_catalog =
        find_service_registration(persisted_registrations, "app.plugin_catalog");
    require(persisted_plugin_catalog != nullptr,
            "service registry recovery smoke should persist plugin catalog registration");

    app::SessionRuntime runtime;
    auto start_result = runtime.begin(config);
    require(start_result.ok(),
            "session runtime begin should succeed for service registry recovery smoke");
    const auto& restore_plan = start_result.value().restore_plan;

    const core::LifecycleKernel* lifecycle = runtime.lifecycle();
    require(lifecycle != nullptr,
            "session runtime lifecycle should remain available for service registry recovery smoke");

    const auto& recovery = lifecycle->recovery();
    require(recovery.service_registry_load_error.empty(),
            "service registry recovery smoke should not record a snapshot load error");
    require(recovery.service_registry_snapshot_path == expected_snapshot_path,
            "service registry recovery smoke should normalize the snapshot path");
    require(recovery.service_registrations.size() == persisted_registrations.size(),
            "service registry recovery smoke should recover every persisted registration");
    require(restore_plan.service_registry_load_error.empty(),
            "service registry recovery smoke should carry a clean registry load result into the restore plan");
    require(restore_plan.service_registry_snapshot_path == expected_snapshot_path,
            "service registry recovery smoke should copy the normalized snapshot path into the restore plan");
    require(restore_plan.service_registrations.size() == persisted_registrations.size(),
            "service registry recovery smoke should copy recovered registrations into the restore plan");

    const ServiceRegistration* recovered_plugin_catalog =
        find_service_registration(recovery.service_registrations, "app.plugin_catalog");
    require(recovered_plugin_catalog != nullptr,
            "service registry recovery smoke should recover plugin catalog registration");
    const ServiceRegistration* planned_plugin_catalog =
        find_service_registration(restore_plan.service_registrations, "app.plugin_catalog");
    require(planned_plugin_catalog != nullptr,
            "service registry recovery smoke should keep plugin catalog registration on the restore plan");
    require(recovered_plugin_catalog->contract == persisted_plugin_catalog->contract,
            "service registry recovery smoke should preserve plugin catalog contract");
    require(recovered_plugin_catalog->endpoint == persisted_plugin_catalog->endpoint,
            "service registry recovery smoke should preserve plugin catalog endpoint");
    require(recovered_plugin_catalog->available == persisted_plugin_catalog->available,
            "service registry recovery smoke should preserve plugin catalog availability");
    require(recovered_plugin_catalog->capabilities == persisted_plugin_catalog->capabilities,
            "service registry recovery smoke should preserve plugin catalog capabilities");
    require(planned_plugin_catalog->contract == persisted_plugin_catalog->contract,
            "service registry recovery smoke should preserve plugin catalog contract on the restore plan");
    require(planned_plugin_catalog->endpoint == persisted_plugin_catalog->endpoint,
            "service registry recovery smoke should preserve plugin catalog endpoint on the restore plan");
    require(planned_plugin_catalog->available == persisted_plugin_catalog->available,
            "service registry recovery smoke should preserve plugin catalog availability on the restore plan");
    require(planned_plugin_catalog->capabilities == persisted_plugin_catalog->capabilities,
            "service registry recovery smoke should preserve plugin catalog capabilities on the restore plan");

    require(lifecycle->session_fact("recovery.service_registry.snapshot_path") ==
                expected_snapshot_path,
            "service registry recovery smoke should publish snapshot path fact");
    require(lifecycle->session_fact("recovery.service_registry.entry_count") ==
                std::to_string(recovery.service_registrations.size()),
            "service registry recovery smoke should publish recovered entry count");
    require(lifecycle->session_fact("recovery.service_registry.available_count") ==
                std::to_string(count_available_registrations(recovery.service_registrations)),
            "service registry recovery smoke should publish recovered available count");
    require(lifecycle->session_fact("recovery.service_registry.load_error").empty(),
            "service registry recovery smoke should keep load_error fact empty");

    const auto recovered_index = static_cast<size_t>(
        std::distance(
            recovery.service_registrations.begin(),
            std::find_if(recovery.service_registrations.begin(),
                         recovery.service_registrations.end(),
                         [&](const ServiceRegistration& registration) {
                             return registration.name == "app.plugin_catalog";
                         })));
    require(recovered_index < recovery.service_registrations.size(),
            "service registry recovery smoke should locate plugin catalog fact index");

    const std::string fact_prefix =
        "recovery.service_registry.entries." + std::to_string(recovered_index);
    require(lifecycle->session_fact(fact_prefix + ".name") == recovered_plugin_catalog->name,
            "service registry recovery smoke should publish plugin catalog name fact");
    require(lifecycle->session_fact(fact_prefix + ".contract") ==
                recovered_plugin_catalog->contract,
            "service registry recovery smoke should publish plugin catalog contract fact");
    require(lifecycle->session_fact(fact_prefix + ".endpoint") ==
                recovered_plugin_catalog->endpoint,
            "service registry recovery smoke should publish plugin catalog endpoint fact");
    require(lifecycle->session_fact(fact_prefix + ".available") ==
                (recovered_plugin_catalog->available ? "true" : "false"),
            "service registry recovery smoke should publish plugin catalog availability fact");
    require(lifecycle->session_fact(fact_prefix + ".capability_count") ==
                std::to_string(recovered_plugin_catalog->capabilities.size()),
            "service registry recovery smoke should publish plugin catalog capability count");
    require(lifecycle->session_fact(fact_prefix + ".capabilities_csv") ==
                join_capabilities_csv(recovered_plugin_catalog->capabilities),
            "service registry recovery smoke should publish plugin catalog capabilities csv");

    require(runtime.begin_shutdown(
                core::ExitKind::Clean,
                "application_launch_smoke.service_registry_recovery_shutdown").ok(),
            "service registry recovery smoke shutdown should begin");
    require(runtime.finish_shutdown().ok(),
            "service registry recovery smoke shutdown should finish");
    std::filesystem::remove_all(runtime_root);
}

void assert_session_runtime_rehydrates_service_registry_entries() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ServiceRegistration restored;
    restored.name = "app.recovered_media_gateway";
    restored.version = SemanticVersion(2, 1, 0);
    restored.contract = "hola.app.recovered_media_gateway";
    restored.endpoint = "ipc://hola/recovered-media-gateway";
    restored.capabilities = {"ingest", "probe"};
    restored.available = true;

    ServiceRegistry seeded_registry;
    const auto seed_status = seeded_registry.register_service(restored);
    require(seed_status.ok(),
            "service registry rehydrate smoke should seed a valid registry entry");
    const auto snapshot = seeded_registry.save_snapshot();
    require(snapshot.ok(),
            "service registry rehydrate smoke should serialize the seed registry");
    write_text_file(runtime_root / "state" / "service_registry.json", snapshot.value());

    app::SessionRuntime runtime;
    AppConfig config;
    config.title = "SessionRuntimeServiceRegistryRehydrateSmoke";
    config.headless = true;
    config.safe_mode = true;

    auto start_result = runtime.begin(config);
    require(start_result.ok(),
            "session runtime begin should succeed for service registry rehydrate smoke");
    core::LifecycleKernel* lifecycle = runtime.lifecycle();
    require(lifecycle != nullptr,
            "service registry rehydrate smoke should keep a lifecycle kernel");

    const auto dormant_resolved =
        lifecycle->resolve_service(restored.name, std::optional<SemanticVersion>(restored.version));
    require(!dormant_resolved.has_value(),
            "service registry rehydrate smoke should not resolve a recovered service before "
            "runtime availability is confirmed");
    require(lifecycle->set_service_availability(restored.name, restored.version, true).ok(),
            "service registry rehydrate smoke should allow recovered entries to become available");
    const auto resolved =
        lifecycle->resolve_service(restored.name, std::optional<SemanticVersion>(restored.version));
    require(resolved.has_value(),
            "service registry rehydrate smoke should resolve the recovered service after "
            "availability is confirmed");
    require(resolved->contract == restored.contract,
            "service registry rehydrate smoke should preserve the recovered contract");
    require(resolved->endpoint == restored.endpoint,
            "service registry rehydrate smoke should preserve the recovered endpoint");
    require(resolved->capabilities == restored.capabilities,
            "service registry rehydrate smoke should preserve recovered capabilities");

    const auto discovered =
        lifecycle->discover_services_by_capability("probe");
    require(find_service_registration(discovered, restored.name) != nullptr,
            "service registry rehydrate smoke should discover recovered capabilities");
    require(lifecycle->session_fact("recovery.service_registry.rehydrated_count") == "1",
            "service registry rehydrate smoke should publish the rehydrated count");
    require(lifecycle->session_fact("recovery.service_registry.replaced_existing_count") == "0",
            "service registry rehydrate smoke should not replace any pre-registered services");
    require(lifecycle->session_fact("recovery.service_registry.skipped_existing_count") == "0",
            "service registry rehydrate smoke should not skip the custom recovered service");
    require(lifecycle->session_fact("recovery.service_registry.rehydrate_failed_count") == "0",
            "service registry rehydrate smoke should publish zero rehydrate failures");
    require(lifecycle->session_fact("recovery.service_registry.rehydrate_error").empty(),
            "service registry rehydrate smoke should not publish a rehydrate error");

    require(runtime.begin_shutdown(
                core::ExitKind::Clean,
                "application_launch_smoke.service_registry_rehydrate_shutdown").ok(),
            "service registry rehydrate smoke shutdown should begin");
    require(runtime.finish_shutdown().ok(),
            "service registry rehydrate smoke shutdown should finish");
    std::filesystem::remove_all(runtime_root);
}

void assert_application_recovered_default_service_metadata_survives_live_launch() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ServiceRegistration restored;
    restored.name = "main";
    restored.version = SemanticVersion(1, 0, 0);
    restored.contract = "hola.app.recovered_main";
    restored.endpoint = "ipc://hola/recovered-main";
    restored.capabilities = {"launch", "recover", "shell"};
    restored.available = true;

    ServiceRegistry seeded_registry;
    require(seeded_registry.register_service(restored).ok(),
            "recovered default-service smoke should seed a valid main service registration");
    const auto snapshot = seeded_registry.save_snapshot();
    require(snapshot.ok(),
            "recovered default-service smoke should serialize the seed registry");
    write_text_file(runtime_root / "state" / "service_registry.json", snapshot.value());

    auto& application = Application::instance();
    AppConfig config;
    config.title = "ApplicationRecoveredDefaultServiceMetadataSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for recovered default-service metadata smoke");
    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should remain available for recovered default-service metadata smoke");

    require(lifecycle->session_fact("recovery.service_registry.rehydrated_count") == "0",
            "recovered default-service metadata smoke should not count exact-match default services as newly rehydrated");
    require(lifecycle->session_fact("recovery.service_registry.replaced_existing_count") == "1",
            "recovered default-service metadata smoke should replace the dormant default service registration");
    require(lifecycle->session_fact("recovery.service_registry.skipped_existing_count") == "0",
            "recovered default-service metadata smoke should not skip the dormant default service registration");
    require(lifecycle->session_fact("recovery.service_registry.rehydrate_failed_count") == "0",
            "recovered default-service metadata smoke should not record a rehydrate failure");
    require(lifecycle->session_fact("recovery.service_registry.entries.0.contract") == restored.contract,
            "recovered default-service metadata smoke should publish the restored contract fact");
    require(lifecycle->session_fact("recovery.service_registry.entries.0.endpoint") == restored.endpoint,
            "recovered default-service metadata smoke should publish the restored endpoint fact");
    require(lifecycle->session_fact("recovery.service_registry.entries.0.capabilities_csv") ==
                join_capabilities_csv(restored.capabilities),
            "recovered default-service metadata smoke should publish the restored capabilities fact");

    const auto resolved =
        lifecycle->resolve_service(restored.name, std::optional<SemanticVersion>(restored.version));
    require(resolved.has_value(),
            "recovered default-service metadata smoke should rediscover the main service after live launch");
    require(resolved->contract == restored.contract,
            "recovered default-service metadata smoke should preserve the restored contract after the main service becomes live");
    require(resolved->endpoint == restored.endpoint,
            "recovered default-service metadata smoke should preserve the restored endpoint after the main service becomes live");
    require(resolved->capabilities == restored.capabilities,
            "recovered default-service metadata smoke should preserve restored capabilities after the main service becomes live");
    require(resolved->available,
            "recovered default-service metadata smoke should mark the restored main service available after launch");

    const auto discovered = lifecycle->discover_services_by_capability("recover");
    require(find_service_registration(discovered, restored.name) != nullptr,
            "recovered default-service metadata smoke should rediscover the main service by restored capability");

    application.shutdown();

    const auto persisted_registrations = load_service_registry_registrations(runtime_root);
    const ServiceRegistration* persisted_main =
        find_service_registration(persisted_registrations, restored.name);
    require(persisted_main != nullptr,
            "recovered default-service metadata smoke should persist the restored main service registration");
    require(persisted_main->contract == restored.contract,
            "recovered default-service metadata smoke should preserve the restored contract on shutdown snapshot");
    require(persisted_main->endpoint == restored.endpoint,
            "recovered default-service metadata smoke should preserve the restored endpoint on shutdown snapshot");
    require(persisted_main->capabilities == restored.capabilities,
            "recovered default-service metadata smoke should preserve restored capabilities on shutdown snapshot");
    require(!persisted_main->available,
            "recovered default-service metadata smoke should mark the restored main service unavailable on shutdown snapshot");

    std::filesystem::remove_all(runtime_root);
}

void assert_session_runtime_tolerates_invalid_service_registry_snapshot() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto snapshot_path = runtime_root / "state" / "service_registry.json";
    write_text_file(snapshot_path, "{ invalid json");

    app::SessionRuntime runtime;
    AppConfig config;
    config.title = "SessionRuntimeInvalidServiceRegistrySmoke";
    config.headless = true;
    config.safe_mode = true;

    auto start_result = runtime.begin(config);
    require(start_result.ok(),
            "session runtime begin should succeed with an invalid service registry snapshot");
    const auto& restore_plan = start_result.value().restore_plan;

    const core::LifecycleKernel* lifecycle = runtime.lifecycle();
    require(lifecycle != nullptr,
            "session runtime lifecycle should remain available with an invalid service registry snapshot");

    const auto& recovery = lifecycle->recovery();
    require(recovery.service_registry_snapshot_path == path::normalize(snapshot_path.string()),
            "invalid service registry smoke should keep the normalized snapshot path");
    require(recovery.service_registrations.empty(),
            "invalid service registry smoke should drop malformed registrations");
    require(!recovery.service_registry_load_error.empty(),
            "invalid service registry smoke should record a load error");
    require(restore_plan.service_registry_snapshot_path == path::normalize(snapshot_path.string()),
            "invalid service registry smoke should copy the normalized snapshot path into the restore plan");
    require(restore_plan.service_registrations.empty(),
            "invalid service registry smoke should keep malformed registrations out of the restore plan");
    require(!restore_plan.service_registry_load_error.empty(),
            "invalid service registry smoke should carry the registry load error into the restore plan");

    require(lifecycle->session_fact("recovery.service_registry.snapshot_path") ==
                path::normalize(snapshot_path.string()),
            "invalid service registry smoke should publish snapshot path fact");
    require(lifecycle->session_fact("recovery.service_registry.entry_count") == "0",
            "invalid service registry smoke should publish zero recovered entries");
    require(lifecycle->session_fact("recovery.service_registry.available_count") == "0",
            "invalid service registry smoke should publish zero available recovered entries");
    require(!lifecycle->session_fact("recovery.service_registry.load_error").empty(),
            "invalid service registry smoke should publish a load error fact");
    require(lifecycle->session_fact("recovery.service_registry.entries.0.name").empty(),
            "invalid service registry smoke should not publish stale entry facts");

    require(runtime.begin_shutdown(
                core::ExitKind::Clean,
                "application_launch_smoke.invalid_service_registry_shutdown").ok(),
            "invalid service registry smoke shutdown should begin");
    require(runtime.finish_shutdown().ok(),
            "invalid service registry smoke shutdown should finish");
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_facts_follow_final_observed_outcome() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";
    constexpr std::string_view kFinalForwardedDetail =
        "app.application: parse_error: project file must be a JSON object";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto invalid_project_path = runtime_root / "projects" / "forwarded_invalid.hola";
    std::filesystem::create_directories(invalid_project_path.parent_path());
    std::ofstream(invalid_project_path) << "[]";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchFactsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config), "application init should succeed for forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr, "application lifecycle should be available for forwarded launch smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch smoke should keep the application as the primary instance");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchFactsSmokeSecondary";
    forwarded_request.requested_project_path = invalid_project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the forwarded launch during the smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "forwarded launch should resolve after the application processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(!forwarded_begin.ok(),
            "secondary forwarded launch should report the primary open failure");
    require(forwarded_begin.error().code() == StatusCode::FailedPrecondition,
            "forwarded launch failure should surface as failed_precondition");
    require(forwarded_begin.error().message() == kFinalForwardedDetail,
            "forwarded launch failure detail should match the final project-open failure");

    require(lifecycle->session_fact("launch.forwarded.last_status") == "rejected",
            "forwarded launch status fact should reflect the final rejected outcome");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kFinalForwardedDetail,
            "forwarded launch detail fact should reflect the final project-open failure");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "forwarded launch detail fact should not keep the optimistic intermediate detail");
    require(lifecycle->session().last_action == "launch.forwarded.rejected_project_open_failed",
            "forwarded launch open failure should record the terminal open-failed action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_facts_follow_final_successful_open() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";
    constexpr std::string_view kFinalForwardedDetail =
        "project opened in primary instance";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto valid_project_path = runtime_root / "projects" / "forwarded_valid.hola";
    const std::string normalized_project_path = path::normalize(valid_project_path.string());
    std::filesystem::create_directories(valid_project_path.parent_path());
    std::ofstream(valid_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchAcceptedFactsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for accepted forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for accepted forwarded launch smoke");
    require(lifecycle->is_primary_instance(),
            "accepted forwarded launch smoke should keep the application as the primary instance");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchAcceptedFactsSmokeSecondary";
    forwarded_request.requested_project_path = valid_project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the accepted forwarded launch during the smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "accepted forwarded launch should resolve after the application processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "secondary forwarded launch should succeed when the primary opens the project");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "secondary forwarded launch should report that it forwarded to the primary");

    require(application.project()->path() == normalized_project_path,
            "primary instance should open the forwarded project path");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch status fact should reflect the final accepted outcome");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kFinalForwardedDetail,
            "forwarded launch detail fact should reflect the final project-open success");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "forwarded launch detail fact should not keep the optimistic intermediate success detail");
    require(lifecycle->session().last_action == "launch.forwarded.opened_project",
            "forwarded launch success should record the terminal opened-project action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_incompatible_semantics_records_terminal_rejection() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchIncompatibleSemanticsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for incompatible forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for incompatible forwarded launch smoke");
    require(lifecycle->is_primary_instance(),
            "incompatible forwarded launch smoke should keep the application as the primary instance");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchIncompatibleSemanticsSmokeSecondary";
    forwarded_request.safe_mode = false;
    forwarded_request.headless = config.headless;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(forwarded_request.safe_mode,
                                                forwarded_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "incompatible forwarded launch smoke should exercise an incompatible contract");

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the incompatible forwarded launch during the smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "incompatible forwarded launch should resolve after the application processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(!forwarded_begin.ok(),
            "secondary incompatible forwarded launch should be rejected");
    require(forwarded_begin.error().code() == StatusCode::FailedPrecondition,
            "incompatible forwarded launch rejection should surface as failed_precondition");
    require(forwarded_begin.error().message() == expected_contract.incompatible_detail,
            "incompatible forwarded launch rejection detail should match the compatibility gate");

    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "incompatible forwarded launch should keep the empty requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "false",
            "incompatible forwarded launch should record the requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "incompatible forwarded launch should record the primary safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "incompatible forwarded launch should record the compatibility mismatch");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "incompatible forwarded launch status fact should reflect the terminal rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "incompatible forwarded launch detail fact should reflect the compatibility rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "incompatible forwarded launch detail fact should not keep the optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "incompatible forwarded launch should record the compatibility rejection action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_incompatible_headless_semantics_records_terminal_rejection() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchIncompatibleHeadlessSemanticsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for incompatible headless forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for incompatible headless forwarded launch "
            "smoke");
    require(lifecycle->is_primary_instance(),
            "incompatible headless forwarded launch smoke should keep the application as the "
            "primary instance");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchIncompatibleHeadlessSemanticsSmokeSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(forwarded_request.safe_mode,
                                                forwarded_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "incompatible headless forwarded launch smoke should exercise an incompatible "
            "contract");
    require(expected_contract.compatibility == "incompatible:headless_mismatch",
            "incompatible headless forwarded launch smoke should isolate the headless mismatch");

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the incompatible headless forwarded launch during the "
            "smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "incompatible headless forwarded launch should resolve after the application "
            "processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(!forwarded_begin.ok(),
            "secondary incompatible headless forwarded launch should be rejected");
    require(forwarded_begin.error().code() == StatusCode::FailedPrecondition,
            "incompatible headless forwarded launch rejection should surface as "
            "failed_precondition");
    require(forwarded_begin.error().message() == expected_contract.incompatible_detail,
            "incompatible headless forwarded launch rejection detail should match the "
            "compatibility gate");

    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "incompatible headless forwarded launch should record the requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "false",
            "incompatible headless forwarded launch should record the requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "incompatible headless forwarded launch should record the primary safe_mode");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "incompatible headless forwarded launch should record the primary headless flag");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                "incompatible:headless_mismatch",
            "incompatible headless forwarded launch should record the headless mismatch");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "incompatible headless forwarded launch status fact should reflect the terminal "
            "rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "incompatible headless forwarded launch detail fact should reflect the compatibility "
            "rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "incompatible headless forwarded launch detail fact should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "incompatible headless forwarded launch should record the compatibility rejection "
            "action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_same_project_records_noop_acceptance() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";
    constexpr std::string_view kFinalForwardedDetail =
        "project already active in primary instance";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "forwarded_same_project.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchSameProjectSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = project_path.string();

    require(application.init(config),
            "application init should succeed for same-project forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for same-project forwarded launch smoke");
    require(lifecycle->is_primary_instance(),
            "same-project forwarded launch smoke should keep the application as the primary instance");
    require(application.project()->path() == normalized_project_path,
            "same-project forwarded launch smoke should start with the requested project already open");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchSameProjectSmokeSecondary";
    forwarded_request.requested_project_path = project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the same-project forwarded launch during the smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "same-project forwarded launch should resolve after the application processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "secondary same-project forwarded launch should be accepted");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "secondary same-project forwarded launch should report that it forwarded to the primary");

    require(application.project()->path() == normalized_project_path,
            "same-project forwarded launch should keep the original project path active");
    require(!lifecycle->session_fact("launch.forwarded.last_request_id").empty(),
            "same-project forwarded launch should record the forwarded request id");
    require(!lifecycle->session_fact("launch.forwarded.last_sender_process_id").empty(),
            "same-project forwarded launch should record the sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_project_path,
            "same-project forwarded launch should record the requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "same-project forwarded launch should record the requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "same-project forwarded launch should record the requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "same-project forwarded launch should record the primary safe_mode");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "same-project forwarded launch should record the primary headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "same-project forwarded launch should record foreground activation as unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "same-project forwarded launch should record compatible launch semantics");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "same-project forwarded launch status fact should reflect accepted noop reuse");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kFinalForwardedDetail,
            "same-project forwarded launch detail fact should reflect noop reuse");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "same-project forwarded launch detail fact should not keep the optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.project_already_open",
            "same-project forwarded launch should record the already-open action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_same_dirty_project_still_records_noop_acceptance() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";
    constexpr std::string_view kFinalForwardedDetail =
        "project already active in primary instance";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "forwarded_same_dirty_project.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchSameDirtyProjectSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = project_path.string();

    require(application.init(config),
            "application init should succeed for same-dirty-project forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for same-dirty-project forwarded launch smoke");
    require(lifecycle->is_primary_instance(),
            "same-dirty-project forwarded launch smoke should keep the application as the primary instance");
    require(application.project()->path() == normalized_project_path,
            "same-dirty-project forwarded launch smoke should start with the requested "
            "project already open");

    application.project()->set_name("Same Dirty Forwarded Launch Project");
    application.project()->set_modified(true);
    const std::string rejected_dirty_detail =
        "primary instance has unsaved changes in 'Same Dirty Forwarded Launch Project'; "
        "save or close the current project before opening another project";

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchSameDirtyProjectSmokeSecondary";
    forwarded_request.requested_project_path = project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the same-dirty-project forwarded launch during the smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "same-dirty-project forwarded launch should resolve after the application processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "secondary same-dirty-project forwarded launch should still be accepted");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "secondary same-dirty-project forwarded launch should report that it forwarded "
            "to the primary");

    require(application.project()->path() == normalized_project_path,
            "same-dirty-project forwarded launch should keep the original project path active");
    require(!lifecycle->session_fact("launch.forwarded.last_request_id").empty(),
            "same-dirty-project forwarded launch should record the forwarded request id");
    require(!lifecycle->session_fact("launch.forwarded.last_sender_process_id").empty(),
            "same-dirty-project forwarded launch should record the sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_project_path,
            "same-dirty-project forwarded launch should record the requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "same-dirty-project forwarded launch should record the requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "same-dirty-project forwarded launch should record the requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "same-dirty-project forwarded launch should record the primary safe_mode");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "same-dirty-project forwarded launch should record the primary headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "same-dirty-project forwarded launch should record foreground activation as unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "same-dirty-project forwarded launch should record compatible launch semantics");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "same-dirty-project forwarded launch status fact should reflect accepted noop reuse");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kFinalForwardedDetail,
            "same-dirty-project forwarded launch detail fact should reflect noop reuse");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "same-dirty-project forwarded launch detail fact should not keep the optimistic detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != rejected_dirty_detail,
            "same-dirty-project forwarded launch detail fact should not drift to the dirty-project "
            "rejection detail");
    require(lifecycle->session().last_action == "launch.forwarded.project_already_open",
            "same-dirty-project forwarded launch should record the already-open action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_same_project_queues_foreground_activation_when_available() {
    constexpr std::string_view kQueuedForwardedDetail =
        "project already active in primary instance";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path =
        runtime_root / "projects" / "forwarded_same_project_activation_queue.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchSameProjectActivationQueueSmoke";
    config.headless = false;
    config.safe_mode = true;
    config.project_path = project_path.string();

    require(application.init(config),
            "application init should succeed for same-project activation queue smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for same-project activation queue smoke");
    require(lifecycle->is_primary_instance(),
            "same-project activation queue smoke should keep the application as the primary "
            "instance");
    require(application.project()->path() == normalized_project_path,
            "same-project activation queue smoke should start with the requested project already "
            "open");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchSameProjectActivationQueueSecondary";
    forwarded_request.requested_project_path = project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the same-project activation queue smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "same-project activation queue smoke should resolve the secondary launch after "
            "application processing");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "same-project activation queue smoke should accept the secondary same-project launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "same-project activation queue smoke should report forwarding to the primary");

    require(application.project()->path() == normalized_project_path,
            "same-project activation queue smoke should keep the original project path active");
    require(application.has_pending_forwarded_activation_request(),
            "same-project activation queue smoke should queue a pending activation request");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id") ==
                lifecycle->session_fact("launch.forwarded.last_request_id"),
            "same-project activation queue smoke should publish the queued request id");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.requested_project_path") ==
                normalized_project_path,
            "same-project activation queue smoke should publish the queued project path");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason") ==
                "project_already_open",
            "same-project activation queue smoke should publish the queued activation reason");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "true",
            "same-project activation queue smoke should publish foreground activation "
            "availability");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "same-project activation queue smoke should publish the queued accepted status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kQueuedForwardedDetail,
            "same-project activation queue smoke should publish the queued noop detail");
    require(lifecycle->session().last_action == "launch.forwarded.project_already_open",
            "same-project activation queue smoke should record the already-open action");

    const auto pending_request = application.consume_pending_forwarded_activation_request();
    require(pending_request.has_value(),
            "same-project activation queue smoke should expose the queued activation request");
    require(pending_request->application_name == forwarded_request.application_name,
            "same-project activation queue smoke should preserve the queued application name");
    require(pending_request->requested_project_path == normalized_project_path,
            "same-project activation queue smoke should preserve the queued project path");
    require(pending_request->reason == "project_already_open",
            "same-project activation queue smoke should preserve the queued activation reason");
    require(!pending_request->request_id.is_nil(),
            "same-project activation queue smoke should preserve the forwarded request id");
    require(!application.has_pending_forwarded_activation_request(),
            "consuming the same-project activation request should clear the application queue");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "consuming the same-project activation request should clear the lifecycle request id "
            "fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason").empty(),
            "consuming the same-project activation request should clear the lifecycle activation "
            "reason fact");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id") ==
                pending_request->request_id.to_string(),
            "consuming the same-project activation request should publish the processed request "
            "id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.requested_project_path") ==
                normalized_project_path,
            "consuming the same-project activation request should publish the processed project "
            "path");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "project_already_open",
            "consuming the same-project activation request should preserve the processed "
            "activation reason");
    require(!lifecycle->session_fact("launch.forwarded.processed_activation.processed_at").empty(),
            "consuming the same-project activation request should timestamp the processed "
            "activation");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_rejects_dirty_primary_project() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path = runtime_root / "projects" / "dirty_primary_current.hola";
    const auto requested_project_path = runtime_root / "projects" / "dirty_primary_requested.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_requested_project_path =
        path::normalize(requested_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(requested_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchDirtyPrimarySmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for dirty-primary forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for dirty-primary forwarded launch smoke");
    require(lifecycle->is_primary_instance(),
            "dirty-primary forwarded launch smoke should keep the application as the primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "dirty-primary forwarded launch smoke should start with the current project active");

    application.project()->set_name("Dirty Forwarded Launch Project");
    application.project()->set_modified(true);
    const std::string expected_detail =
        "primary instance has unsaved changes in 'Dirty Forwarded Launch Project'; "
        "save or close the current project before opening another project";

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchDirtyPrimarySmokeSecondary";
    forwarded_request.requested_project_path = requested_project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the dirty-primary forwarded launch during the smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "dirty-primary forwarded launch should resolve after the application processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(!forwarded_begin.ok(),
            "secondary dirty-primary forwarded launch should be rejected");
    require(forwarded_begin.error().code() == StatusCode::FailedPrecondition,
            "dirty-primary forwarded launch rejection should surface as failed_precondition");
    require(forwarded_begin.error().message() == expected_detail,
            "dirty-primary forwarded launch rejection detail should match the unsaved-changes guard");

    require(application.project()->path() == normalized_current_project_path,
            "dirty-primary forwarded launch should keep the current project path active");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_requested_project_path,
            "dirty-primary forwarded launch should record the requested target project path");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "dirty-primary forwarded launch should still record compatible launch semantics");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "rejected",
            "dirty-primary forwarded launch status fact should reflect the terminal rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == expected_detail,
            "dirty-primary forwarded launch detail fact should reflect the unsaved-changes rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "dirty-primary forwarded launch detail fact should not keep the optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.rejected_dirty_project",
            "dirty-primary forwarded launch should record the unsaved-changes rejection action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_without_project_path_records_terminal_rejection() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";
    constexpr std::string_view kFinalForwardedDetail =
        "forwarded launch rejected because no project path was requested and foreground "
        "activation is unavailable in the current application shell";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchNoProjectPathSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for no-project-path forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for no-project-path forwarded launch smoke");
    require(lifecycle->is_primary_instance(),
            "no-project-path forwarded launch smoke should keep the application as the primary instance");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchNoProjectPathSmokeSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the no-project-path forwarded launch during the smoke");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "no-project-path forwarded launch should resolve after the application processes it");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(!forwarded_begin.ok(),
            "secondary forwarded launch without a project path should be rejected");
    require(forwarded_begin.error().code() == StatusCode::FailedPrecondition,
            "no-project-path forwarded launch rejection should surface as failed_precondition");
    require(forwarded_begin.error().message() == kFinalForwardedDetail,
            "no-project-path forwarded launch rejection detail should match the final rejection");

    require(!lifecycle->session_fact("launch.forwarded.last_request_id").empty(),
            "no-project-path forwarded launch should record the forwarded request id");
    require(!lifecycle->session_fact("launch.forwarded.last_sender_process_id").empty(),
            "no-project-path forwarded launch should record the sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "no-project-path forwarded launch should record an empty requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "no-project-path forwarded launch should record the requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "no-project-path forwarded launch should still record compatible launch semantics");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "no-project-path forwarded launch should record the primary headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "no-project-path forwarded launch should record foreground activation as unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:no_project_path_activation_unavailable",
            "no-project-path forwarded launch status fact should reflect the terminal rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kFinalForwardedDetail,
            "no-project-path forwarded launch detail fact should reflect the terminal rejection");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kOptimisticForwardedDetail,
            "no-project-path forwarded launch detail fact should not keep the optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_no_project_path_activation_unavailable",
            "no-project-path forwarded launch should record the rejection action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_without_project_path_queues_foreground_activation_when_available() {
    const auto queued_decision =
        app::accept_forwarded_launch_foreground_activation_requested();

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchNoProjectPathActivationQueueSmoke";
    config.headless = false;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for non-headless no-project-path forwarded launch smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for non-headless no-project-path smoke");
    require(lifecycle->is_primary_instance(),
            "non-headless no-project-path smoke should keep the application as the primary instance");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedLaunchNoProjectPathActivationQueueSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);
    require(application.run() == 0,
            "application run should process the non-headless no-project-path forwarded launch");

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "non-headless no-project-path forwarded launch should resolve after application processing");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "secondary non-headless forwarded launch without a project path should be accepted");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "non-headless no-project-path forwarded launch should report forwarding to the primary");

    require(application.has_pending_forwarded_activation_request(),
            "non-headless no-project-path forwarded launch should queue a pending activation request");
    require(!lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "non-headless no-project-path forwarded launch should publish the pending request id");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.requested_project_path").empty(),
            "non-headless no-project-path forwarded launch should keep the pending project path empty");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason") == "no_project_path",
            "non-headless no-project-path forwarded launch should publish the activation reason");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "true",
            "non-headless no-project-path forwarded launch should publish foreground activation availability");
    require(lifecycle->session_fact("launch.forwarded.last_status") == queued_decision.status,
            "non-headless no-project-path forwarded launch should publish the queued status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == queued_decision.detail,
            "non-headless no-project-path forwarded launch should publish the queued detail");
    require(lifecycle->session().last_action == queued_decision.action,
            "non-headless no-project-path forwarded launch should record the queued activation action");

    const auto pending_request = application.consume_pending_forwarded_activation_request();
    require(pending_request.has_value(),
            "non-headless no-project-path forwarded launch should expose the queued activation request");
    require(pending_request->reason == "no_project_path",
            "consumed activation request should preserve the no-project-path reason");
    require(pending_request->requested_project_path.empty(),
            "consumed activation request should keep the requested project path empty");
    require(!pending_request->request_id.is_nil(),
            "consumed activation request should keep the forwarded request id");
    require(!application.has_pending_forwarded_activation_request(),
            "consuming the pending activation request should clear the application queue");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "consuming the pending activation request should clear the lifecycle request id fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason").empty(),
            "consuming the pending activation request should clear the lifecycle activation reason fact");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id") ==
                pending_request->request_id.to_string(),
            "consuming the pending activation request should publish the processed request id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.application_name") ==
                forwarded_request.application_name,
            "consuming the pending activation request should publish the processed application "
            "name");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line_count") ==
                "0",
            "consuming the pending activation request should publish an empty processed command "
            "line");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "no_project_path",
            "consuming the pending activation request should preserve the processed activation "
            "reason");
    require(!lifecycle->session_fact("launch.forwarded.processed_activation.processed_at").empty(),
            "consuming the pending activation request should timestamp the processed activation");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_recovers_pending_forwarded_activation_request_after_unclean_restart() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    core::LaunchActivationRequest seeded_request;
    seeded_request.request_id = StableId::generate();
    seeded_request.created_at = 424242;
    seeded_request.sender_process_id = 8801;
    seeded_request.application_name = "RecoveredPendingForwardedActivationSecondary";
    seeded_request.requested_project_path =
        (runtime_root / "projects" / "pending_recovered.hola").string();
    seeded_request.working_dir = (runtime_root / "working").string();
    seeded_request.command_line = {"hola", "--focus", "timeline"};
    seeded_request.restore_previous_session = false;
    seeded_request.suppress_recovery = true;
    seeded_request.safe_mode = true;
    seeded_request.headless = false;

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "RecoveredPendingForwardedActivationPrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for pending activation recovery smoke");
        seed_pending_forwarded_activation_request(previous_lifecycle,
                                                 seeded_request,
                                                 "project_opened");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "RecoveredPendingForwardedActivationSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should recover the pending activation request after an unclean restart");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for pending activation recovery smoke");
    require(application.has_pending_forwarded_activation_request(),
            "pending activation recovery smoke should restore the pending request into the application");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id") ==
                seeded_request.request_id.to_string(),
            "pending activation recovery smoke should republish the restored request id");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.application_name") ==
                seeded_request.application_name,
            "pending activation recovery smoke should republish the restored application name");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line_count") ==
                std::to_string(seeded_request.command_line.size()),
            "pending activation recovery smoke should republish the restored command-line count");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line.1") ==
                seeded_request.command_line[1],
            "pending activation recovery smoke should republish indexed command-line arguments");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason") ==
                "project_opened",
            "pending activation recovery smoke should republish the restored activation reason");

    const auto restored_request = application.consume_pending_forwarded_activation_request();
    require(restored_request.has_value(),
            "pending activation recovery smoke should expose the restored request for consumption");
    require(restored_request->request_id == seeded_request.request_id,
            "pending activation recovery smoke should preserve the restored request id");
    require(restored_request->created_at == seeded_request.created_at,
            "pending activation recovery smoke should preserve the restored creation time");
    require(restored_request->sender_process_id == seeded_request.sender_process_id,
            "pending activation recovery smoke should preserve the restored sender process");
    require(restored_request->application_name == seeded_request.application_name,
            "pending activation recovery smoke should preserve the restored application name");
    require(restored_request->requested_project_path ==
                path::normalize(seeded_request.requested_project_path),
            "pending activation recovery smoke should normalize and preserve the requested project path");
    require(restored_request->working_dir == seeded_request.working_dir,
            "pending activation recovery smoke should preserve the restored working directory");
    require(restored_request->command_line == seeded_request.command_line,
            "pending activation recovery smoke should preserve the restored command line");
    require(restored_request->restore_previous_session == seeded_request.restore_previous_session,
            "pending activation recovery smoke should preserve restore_previous_session");
    require(restored_request->suppress_recovery == seeded_request.suppress_recovery,
            "pending activation recovery smoke should preserve suppress_recovery");
    require(restored_request->safe_mode == seeded_request.safe_mode,
            "pending activation recovery smoke should preserve safe_mode");
    require(restored_request->headless == seeded_request.headless,
            "pending activation recovery smoke should preserve headless");
    require(restored_request->reason == "project_opened",
            "pending activation recovery smoke should preserve the restored activation reason");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "consuming the restored pending activation request should clear the request id fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line_count").empty(),
            "consuming the restored pending activation request should clear the command-line count fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason").empty(),
            "consuming the restored pending activation request should clear the activation reason fact");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id") ==
                seeded_request.request_id.to_string(),
            "consuming the restored pending activation request should publish the processed "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.application_name") ==
                seeded_request.application_name,
            "consuming the restored pending activation request should publish the processed "
            "application name");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line_count") ==
                std::to_string(seeded_request.command_line.size()),
            "consuming the restored pending activation request should publish the processed "
            "command-line count");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line.1") ==
                seeded_request.command_line[1],
            "consuming the restored pending activation request should preserve processed "
            "command-line arguments");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "project_opened",
            "consuming the restored pending activation request should preserve the processed "
            "activation reason");
    require(!lifecycle->session_fact("launch.forwarded.processed_activation.processed_at").empty(),
            "consuming the restored pending activation request should timestamp the processed "
            "activation");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_processes_queued_foreground_activation() {
    const auto queued_decision =
        app::accept_forwarded_launch_foreground_activation_requested();

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "QueuedForegroundActivationRunUntilIdleSmoke";
    config.headless = false;
    config.safe_mode = true;
    config.run_until_idle_ms = 600;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for queued foreground activation run-until-idle smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for queued foreground activation "
            "run-until-idle smoke");

    auto run_future = std::async(std::launch::async, [&application]() {
        return application.run();
    });

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "QueuedForegroundActivationRunUntilIdleSmokeSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "queued foreground activation run-until-idle smoke should resolve the secondary "
            "launch while the host loop is running");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "queued foreground activation run-until-idle smoke should accept the secondary launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "queued foreground activation run-until-idle smoke should report forwarding to the "
            "primary");

    require(run_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "queued foreground activation run-until-idle smoke should finish after the idle "
            "window elapses");
    require(run_future.get() == 0,
            "queued foreground activation run-until-idle smoke should return success");

    require(!application.has_pending_forwarded_activation_request(),
            "queued foreground activation run-until-idle smoke should auto-process the queued "
            "activation request");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "queued foreground activation run-until-idle smoke should clear the pending "
            "activation request id fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason").empty(),
            "queued foreground activation run-until-idle smoke should clear the pending "
            "activation reason fact");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id") ==
                lifecycle->session_fact("launch.forwarded.last_request_id"),
            "queued foreground activation run-until-idle smoke should record the processed "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.application_name") ==
                forwarded_request.application_name,
            "queued foreground activation run-until-idle smoke should record the processed "
            "application name");
    require(!lifecycle->session_fact("launch.forwarded.processed_activation.created_at").empty(),
            "queued foreground activation run-until-idle smoke should record the processed "
            "creation time");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.sender_process_id") ==
                lifecycle->session_fact("launch.forwarded.last_sender_process_id"),
            "queued foreground activation run-until-idle smoke should record the processed "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.requested_project_path")
                .empty(),
            "queued foreground activation run-until-idle smoke should keep the processed project "
            "path empty");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.working_dir") ==
                path::normalize(std::filesystem::current_path().string()),
            "queued foreground activation run-until-idle smoke should record the processed "
            "working directory");
    require(lifecycle->session_fact(
                "launch.forwarded.processed_activation.restore_previous_session") == "true",
            "queued foreground activation run-until-idle smoke should preserve the processed "
            "restore_previous_session flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.suppress_recovery") ==
                "false",
            "queued foreground activation run-until-idle smoke should preserve the processed "
            "suppress_recovery flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.safe_mode") == "true",
            "queued foreground activation run-until-idle smoke should preserve the processed "
            "safe_mode flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.headless") == "false",
            "queued foreground activation run-until-idle smoke should preserve the processed "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line_count") ==
                "0",
            "queued foreground activation run-until-idle smoke should record an empty processed "
            "command line");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "no_project_path",
            "queued foreground activation run-until-idle smoke should preserve the queued "
            "activation reason");
    require(!lifecycle->session_fact("launch.forwarded.processed_activation.processed_at").empty(),
            "queued foreground activation run-until-idle smoke should timestamp the processed "
            "activation");
    require(lifecycle->session_fact("launch.forwarded.last_status") == queued_decision.status,
            "queued foreground activation run-until-idle smoke should keep the queued forwarded "
            "status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == queued_decision.detail,
            "queued foreground activation run-until-idle smoke should keep the queued forwarded "
            "detail");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_processes_recovered_pending_foreground_activation() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    core::LaunchActivationRequest seeded_request;
    seeded_request.request_id = StableId::generate();
    seeded_request.created_at = 515151;
    seeded_request.sender_process_id = 9901;
    seeded_request.application_name = "RecoveredPendingForegroundActivationRunUntilIdleSecondary";
    seeded_request.requested_project_path =
        (runtime_root / "projects" / "recovered_pending_activation.hola").string();
    seeded_request.working_dir = (runtime_root / "working").string();
    seeded_request.command_line = {"hola", "--focus", "media"};
    seeded_request.restore_previous_session = true;
    seeded_request.suppress_recovery = false;
    seeded_request.safe_mode = true;
    seeded_request.headless = false;

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "RecoveredPendingForegroundActivationRunUntilIdlePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for recovered pending foreground "
                "activation run-until-idle smoke");
        seed_pending_forwarded_activation_request(previous_lifecycle,
                                                 seeded_request,
                                                 "project_opened");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "RecoveredPendingForegroundActivationRunUntilIdleSmoke";
    config.headless = false;
    config.safe_mode = true;
    config.run_until_idle_ms = 250;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for recovered pending foreground activation "
            "run-until-idle smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for recovered pending foreground "
            "activation run-until-idle smoke");
    require(application.has_pending_forwarded_activation_request(),
            "recovered pending foreground activation run-until-idle smoke should start with a "
            "restored pending request");

    require(application.run() == 0,
            "recovered pending foreground activation run-until-idle smoke should process the "
            "restored request during the host loop");

    require(!application.has_pending_forwarded_activation_request(),
            "recovered pending foreground activation run-until-idle smoke should clear the "
            "restored request after processing");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "recovered pending foreground activation run-until-idle smoke should clear the "
            "pending request id fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line_count").empty(),
            "recovered pending foreground activation run-until-idle smoke should clear the "
            "pending command-line count fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason").empty(),
            "recovered pending foreground activation run-until-idle smoke should clear the "
            "pending reason fact");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id") ==
                seeded_request.request_id.to_string(),
            "recovered pending foreground activation run-until-idle smoke should record the "
            "processed request id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.application_name") ==
                seeded_request.application_name,
            "recovered pending foreground activation run-until-idle smoke should record the "
            "processed application name");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.created_at") ==
                std::to_string(seeded_request.created_at),
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed creation time");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.sender_process_id") ==
                std::to_string(seeded_request.sender_process_id),
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed sender process id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.requested_project_path") ==
                path::normalize(seeded_request.requested_project_path),
            "recovered pending foreground activation run-until-idle smoke should normalize and "
            "record the processed project path");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.working_dir") ==
                seeded_request.working_dir,
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed working directory");
    require(lifecycle->session_fact(
                "launch.forwarded.processed_activation.restore_previous_session") == "true",
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed restore_previous_session flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.suppress_recovery") ==
                "false",
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed suppress_recovery flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.safe_mode") == "true",
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed safe_mode flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.headless") == "false",
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed headless flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line_count") ==
                std::to_string(seeded_request.command_line.size()),
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed command-line count");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line.0") ==
                seeded_request.command_line[0],
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "first processed command-line argument");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line.1") ==
                seeded_request.command_line[1],
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "second processed command-line argument");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.command_line.2") ==
                seeded_request.command_line[2],
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "third processed command-line argument");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "project_opened",
            "recovered pending foreground activation run-until-idle smoke should preserve the "
            "processed activation reason");
    require(!lifecycle->session_fact("launch.forwarded.processed_activation.processed_at").empty(),
            "recovered pending foreground activation run-until-idle smoke should timestamp the "
            "processed recovered request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_clean_shutdown_preserves_pending_foreground_activation() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "CleanShutdownPendingForegroundActivationSmoke";
    config.headless = false;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for clean-shutdown pending activation smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for clean-shutdown pending activation "
            "smoke");

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "CleanShutdownPendingForegroundActivationSmokeSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);

    require(application.run() == 0,
            "application run should queue the pending foreground activation before clean "
            "shutdown");
    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "clean-shutdown pending activation smoke should resolve the secondary launch");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "clean-shutdown pending activation smoke should accept the secondary launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "clean-shutdown pending activation smoke should forward to the primary instance");

    require(application.has_pending_forwarded_activation_request(),
            "clean-shutdown pending activation smoke should keep the queued activation pending "
            "after a single host tick");
    require(!lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "clean-shutdown pending activation smoke should publish the pending request id before "
            "shutdown");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id").empty(),
            "clean-shutdown pending activation smoke should not process the queued request before "
            "shutdown");

    application.shutdown();

    const auto shutdown_snapshot = load_session_snapshot(runtime_root);
    const std::string pending_request_id =
        snapshot_fact(shutdown_snapshot, "launch.forwarded.pending_activation.request_id");
    require(!pending_request_id.empty(),
            "clean-shutdown pending activation smoke should persist the pending request id in the "
            "final session snapshot");
    require(snapshot_fact(shutdown_snapshot, "launch.forwarded.pending_activation.reason") ==
                "no_project_path",
            "clean-shutdown pending activation smoke should persist the pending activation "
            "reason");
    require(snapshot_fact(shutdown_snapshot, "launch.forwarded.processed_activation.request_id")
                .empty(),
            "clean-shutdown pending activation smoke should not mark the request processed before "
            "restart");

    require(application.init(config),
            "application re-init should succeed for clean-shutdown pending activation smoke");

    lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available after restart for clean-shutdown pending "
            "activation smoke");
    require(application.has_pending_forwarded_activation_request(),
            "clean-shutdown pending activation smoke should restore the queued activation on the "
            "next launch");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id") ==
                pending_request_id,
            "clean-shutdown pending activation smoke should restore the persisted pending request "
            "id");

    require(application.run() == 0,
            "application run should process the restored pending activation after restart");
    require(!application.has_pending_forwarded_activation_request(),
            "clean-shutdown pending activation smoke should clear the restored pending activation "
            "after processing");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "clean-shutdown pending activation smoke should clear the pending request id after "
            "processing");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id") ==
                pending_request_id,
            "clean-shutdown pending activation smoke should process the restored request after "
            "restart");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.application_name") ==
                forwarded_request.application_name,
            "clean-shutdown pending activation smoke should preserve the restored application "
            "name when processing");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "no_project_path",
            "clean-shutdown pending activation smoke should preserve the restored activation "
            "reason when processing");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_processes_same_project_foreground_activation() {
    constexpr std::string_view kQueuedForwardedDetail =
        "project already active in primary instance";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path =
        runtime_root / "projects" / "same_project_foreground_activation_runtime.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "SameProjectForegroundActivationRunUntilIdleSmoke";
    config.project_path = project_path.string();
    config.headless = false;
    config.safe_mode = true;
    config.run_until_idle_ms = 250;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for same-project foreground activation run-until-idle "
            "smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for same-project foreground activation "
            "run-until-idle smoke");
    require(application.project()->path() == normalized_project_path,
            "same-project foreground activation run-until-idle smoke should start with the "
            "requested project already open");

    notebook::KernelInfo kernel;
    kernel.type = notebook::KernelType::Python;
    kernel.name = "same_project_foreground_activation.kernel";
    kernel.version = "1.0";
    kernel.display_name = "Same Project Foreground Activation Kernel";
    kernel.language = "python";

    const auto notebook_path =
        runtime_root / "workspace" / "same_project_foreground_activation_notes.hnb.json";
    notebook::NotebookSession notebook_session(kernel, notebook_path.string());
    seed_primary_notebook(notebook_session, notebook_path);

    const std::string notebook_binding_key =
        "notebook.session.same_project_foreground_activation";
    constexpr std::string_view kNotebookPanelHost =
        "hola.workbench.panel.same_project_foreground_activation.notebook";

    require_ok(application.notebook_context_host().attach_notebook(notebook_binding_key,
                                                                   &notebook_session),
               "same-project foreground activation run-until-idle smoke should attach the "
               "notebook context");
    require_ok(application.activate_notebook_context(notebook_binding_key, kNotebookPanelHost),
               "same-project foreground activation run-until-idle smoke should activate the "
               "notebook context before forwarding");
    require(lifecycle->session().active_surface == "hola.notebook",
            "same-project foreground activation run-until-idle smoke should start from the "
            "notebook surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                notebook_binding_key,
            "same-project foreground activation run-until-idle smoke should publish the active "
            "notebook binding before forwarding");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "interactive",
            "same-project foreground activation run-until-idle smoke should mark the initial "
            "notebook activation as interactive");

    auto run_future = std::async(std::launch::async, [&application]() {
        return application.run();
    });

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name =
        "SameProjectForegroundActivationRunUntilIdleSmokeSecondary";
    forwarded_request.requested_project_path = project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "same-project foreground activation run-until-idle smoke should resolve the "
            "secondary launch while the host loop is running");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "same-project foreground activation run-until-idle smoke should accept the "
            "secondary launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "same-project foreground activation run-until-idle smoke should report forwarding to "
            "the primary");

    require(run_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "same-project foreground activation run-until-idle smoke should finish after the "
            "idle window");
    require(run_future.get() == 0,
            "same-project foreground activation run-until-idle smoke should return success");

    require(!application.has_pending_forwarded_activation_request(),
            "same-project foreground activation run-until-idle smoke should auto-process the "
            "queued activation request");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "same-project foreground activation run-until-idle smoke should clear the pending "
            "activation request id fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason").empty(),
            "same-project foreground activation run-until-idle smoke should clear the pending "
            "activation reason fact");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id") ==
                lifecycle->session_fact("launch.forwarded.last_request_id"),
            "same-project foreground activation run-until-idle smoke should record the "
            "processed request id");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.application_name") ==
                forwarded_request.application_name,
            "same-project foreground activation run-until-idle smoke should record the "
            "processed application name");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.requested_project_path") ==
                normalized_project_path,
            "same-project foreground activation run-until-idle smoke should preserve the "
            "processed project path");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.safe_mode") == "true",
            "same-project foreground activation run-until-idle smoke should preserve the "
            "processed safe_mode flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.headless") == "false",
            "same-project foreground activation run-until-idle smoke should preserve the "
            "processed headless flag");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "project_already_open",
            "same-project foreground activation run-until-idle smoke should preserve the queued "
            "activation reason");
    require(!lifecycle->session_fact("launch.forwarded.processed_activation.processed_at").empty(),
            "same-project foreground activation run-until-idle smoke should timestamp the "
            "processed activation");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_project_path,
            "same-project foreground activation run-until-idle smoke should keep the latest "
            "requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "same-project foreground activation run-until-idle smoke should keep the queued "
            "accepted status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kQueuedForwardedDetail,
            "same-project foreground activation run-until-idle smoke should keep the queued noop "
            "detail");
    require(lifecycle->session().active_surface == "hola.notebook",
            "same-project foreground activation run-until-idle smoke should preserve the active "
            "notebook surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "same-project foreground activation run-until-idle smoke should preserve the "
            "notebook active-surface fact");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                notebook_binding_key,
            "same-project foreground activation run-until-idle smoke should preserve the active "
            "notebook binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                kNotebookPanelHost,
            "same-project foreground activation run-until-idle smoke should preserve the active "
            "notebook panel host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "forwarded",
            "same-project foreground activation run-until-idle smoke should promote notebook "
            "activation to forwarded");
    require(lifecycle->session_fact("crash_context.active_surface") == "hola.notebook",
            "same-project foreground activation run-until-idle smoke should keep crash context "
            "on the notebook surface");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "same-project foreground activation run-until-idle smoke should keep the project "
            "workspace on the notebook surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_replays_active_workspace_context_for_forwarded_activation() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ForwardedActivationContextReplayPrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for forwarded activation context "
                "replay smoke");
        previous_lifecycle.set_active_surface("hola.notebook");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "forwarded_activation_context_replay_smoke");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedActivationContextReplaySmoke";
    config.headless = false;
    config.safe_mode = true;
    config.run_until_idle_ms = 250;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for forwarded activation context replay smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded activation context replay "
            "smoke");
    require(lifecycle->session().active_surface == "hola.notebook",
            "forwarded activation context replay smoke should start on the restored notebook "
            "surface");
    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "forwarded activation context replay smoke should restore the notebook binding");
    require(application.notebook_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.notebook",
            "forwarded activation context replay smoke should restore the notebook panel host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "preferred",
            "forwarded activation context replay smoke should start with preferred notebook "
            "activation");

    auto run_future = std::async(std::launch::async, [&application]() {
        return application.run();
    });

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedActivationContextReplaySecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "forwarded activation context replay smoke should resolve the secondary launch");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "forwarded activation context replay smoke should accept the secondary launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "forwarded activation context replay smoke should report forwarding to the primary");

    require(run_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "forwarded activation context replay smoke should finish after the idle window");
    require(run_future.get() == 0,
            "forwarded activation context replay smoke should return success");

    require(!application.has_pending_forwarded_activation_request(),
            "forwarded activation context replay smoke should auto-process the queued request");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "no_project_path",
            "forwarded activation context replay smoke should preserve the processed activation "
            "reason");
    require(lifecycle->session().active_surface == "hola.notebook",
            "forwarded activation context replay smoke should keep the notebook as the active "
            "surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "forwarded activation context replay smoke should keep the notebook surface fact "
            "active");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "forwarded activation context replay smoke should preserve the active notebook "
            "binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                "hola.workbench.panel.startup_restore.notebook",
            "forwarded activation context replay smoke should preserve the notebook panel host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "forwarded",
            "forwarded activation context replay smoke should mark notebook activation as "
            "forwarded");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "preferred",
            "forwarded activation context replay smoke should preserve inactive editor "
            "activation source");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "preferred",
            "forwarded activation context replay smoke should preserve inactive animation "
            "activation source");
    require(lifecycle->session_fact("crash_context.active_surface") == "hola.notebook",
            "forwarded activation context replay smoke should keep crash context on the notebook "
            "surface");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "forwarded activation context replay smoke should keep the project workspace on the "
            "notebook surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_resolves_forwarded_activation_restore_target_from_generic_surface() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    constexpr std::string_view kPersistedNotebookPanelHost =
        "hola.workbench.panel.forwarded_activation.generic_shell.notebook";

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ForwardedActivationRestoreTargetFallbackPrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for forwarded activation restore-target "
                "fallback smoke");
        previous_lifecycle.set_active_surface("hola.app");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "forwarded_activation_restore_target_fallback_smoke");
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_binding_key",
                                            fixture.notebook_binding_key);
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_panel_host",
                                            kPersistedNotebookPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_activation_source",
                                            "persisted");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedActivationRestoreTargetFallbackSmoke";
    config.headless = false;
    config.safe_mode = true;
    config.run_until_idle_ms = 250;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for forwarded activation restore-target fallback "
            "smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded activation restore-target "
            "fallback smoke");
    require(lifecycle->session().active_surface == "hola.workbench",
            "forwarded activation restore-target fallback smoke should start on the generic shell "
            "surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "forwarded activation restore-target fallback smoke should publish the generic shell "
            "surface before replay");
    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "forwarded activation restore-target fallback smoke should keep the resolved notebook "
            "binding ready");
    require(application.notebook_context_host().active_panel_host() == kPersistedNotebookPanelHost,
            "forwarded activation restore-target fallback smoke should keep the resolved notebook "
            "panel host ready");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "persisted",
            "forwarded activation restore-target fallback smoke should preserve the notebook "
            "activation source before replay");

    auto run_future = std::async(std::launch::async, [&application]() {
        return application.run();
    });

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedActivationRestoreTargetFallbackSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "forwarded activation restore-target fallback smoke should resolve the secondary "
            "launch");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "forwarded activation restore-target fallback smoke should accept the secondary "
            "launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "forwarded activation restore-target fallback smoke should report forwarding to the "
            "primary");

    require(run_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "forwarded activation restore-target fallback smoke should finish after the idle "
            "window");
    require(run_future.get() == 0,
            "forwarded activation restore-target fallback smoke should return success");

    require(!application.has_pending_forwarded_activation_request(),
            "forwarded activation restore-target fallback smoke should auto-process the queued "
            "request");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "no_project_path",
            "forwarded activation restore-target fallback smoke should preserve the processed "
            "activation reason");
    require(lifecycle->session().active_surface == "hola.notebook",
            "forwarded activation restore-target fallback smoke should promote the active "
            "surface to the resolved notebook");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "forwarded activation restore-target fallback smoke should publish the promoted "
            "notebook surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "forwarded activation restore-target fallback smoke should keep the notebook "
            "binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                kPersistedNotebookPanelHost,
            "forwarded activation restore-target fallback smoke should keep the notebook panel "
            "host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "forwarded",
            "forwarded activation restore-target fallback smoke should mark the promoted "
            "notebook activation as forwarded");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.app",
            "forwarded activation restore-target fallback smoke should preserve the original "
            "generic restore-plan surface");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "forwarded activation restore-target fallback smoke should sync the project "
            "workspace to the promoted notebook surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_resolves_forwarded_editor_activation_restore_target_from_generic_surface() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    constexpr std::string_view kPersistedEditorPanelHost =
        "hola.workbench.panel.forwarded_activation.generic_shell.editor";

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ForwardedEditorActivationRestoreTargetFallbackPrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for forwarded editor activation "
                "restore-target fallback smoke");
        previous_lifecycle.set_active_surface("hola.app");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "forwarded_editor_activation_restore_target_fallback_smoke");
        previous_lifecycle.set_session_fact("workspace.context.active.editor_binding_key",
                                            fixture.editor_binding_key);
        previous_lifecycle.set_session_fact("workspace.context.active.editor_panel_host",
                                            kPersistedEditorPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.editor_activation_source",
                                            "persisted");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedEditorActivationRestoreTargetFallbackSmoke";
    config.headless = false;
    config.safe_mode = true;
    config.run_until_idle_ms = 250;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for forwarded editor activation restore-target "
            "fallback smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded editor activation "
            "restore-target fallback smoke");
    require(lifecycle->session().active_surface == "hola.workbench",
            "forwarded editor activation restore-target fallback smoke should start on the "
            "generic shell surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "forwarded editor activation restore-target fallback smoke should publish the "
            "generic shell surface before replay");
    require(application.editor_command_context_host().current_command_context() ==
                fixture.editor_binding_key,
            "forwarded editor activation restore-target fallback smoke should keep the resolved "
            "editor binding ready");
    require(application.editor_command_context_host().active_panel_host() == kPersistedEditorPanelHost,
            "forwarded editor activation restore-target fallback smoke should keep the resolved "
            "editor panel host ready");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "persisted",
            "forwarded editor activation restore-target fallback smoke should preserve the "
            "editor activation source before replay");

    auto run_future = std::async(std::launch::async, [&application]() {
        return application.run();
    });

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name = "ForwardedEditorActivationRestoreTargetFallbackSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "forwarded editor activation restore-target fallback smoke should resolve the "
            "secondary launch");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "forwarded editor activation restore-target fallback smoke should accept the "
            "secondary launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "forwarded editor activation restore-target fallback smoke should report forwarding "
            "to the primary");

    require(run_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "forwarded editor activation restore-target fallback smoke should finish after the "
            "idle window");
    require(run_future.get() == 0,
            "forwarded editor activation restore-target fallback smoke should return success");

    require(!application.has_pending_forwarded_activation_request(),
            "forwarded editor activation restore-target fallback smoke should auto-process the "
            "queued request");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "no_project_path",
            "forwarded editor activation restore-target fallback smoke should preserve the "
            "processed activation reason");
    require(lifecycle->session().active_surface == "hola.ide",
            "forwarded editor activation restore-target fallback smoke should promote the active "
            "surface to the resolved editor");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.ide",
            "forwarded editor activation restore-target fallback smoke should publish the "
            "promoted editor surface");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key") ==
                fixture.editor_binding_key,
            "forwarded editor activation restore-target fallback smoke should keep the editor "
            "binding");
    require(lifecycle->session_fact("workspace.context.active.editor_panel_host") ==
                kPersistedEditorPanelHost,
            "forwarded editor activation restore-target fallback smoke should keep the editor "
            "panel host");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "forwarded",
            "forwarded editor activation restore-target fallback smoke should mark the promoted "
            "editor activation as forwarded");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "preferred",
            "forwarded editor activation restore-target fallback smoke should preserve inactive "
            "notebook activation source");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "preferred",
            "forwarded editor activation restore-target fallback smoke should preserve inactive "
            "animation activation source");
    require(lifecycle->session_fact("crash_context.active_surface") == "hola.ide",
            "forwarded editor activation restore-target fallback smoke should update crash "
            "context to the editor surface");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.app",
            "forwarded editor activation restore-target fallback smoke should preserve the "
            "original generic restore-plan surface");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.ide",
            "forwarded editor activation restore-target fallback smoke should sync the project "
            "workspace to the promoted editor surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_resolves_forwarded_animation_activation_restore_target_from_generic_surface() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    constexpr std::string_view kPersistedAnimationPanelHost =
        "hola.workbench.panel.forwarded_activation.generic_shell.animation";

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ForwardedAnimationActivationRestoreTargetFallbackPrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for forwarded animation activation "
                "restore-target fallback smoke");
        previous_lifecycle.set_active_surface("hola.app");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "forwarded_animation_activation_restore_target_fallback_smoke");
        previous_lifecycle.set_session_fact("workspace.context.active.animation_binding_key",
                                            fixture.animation_binding_key);
        previous_lifecycle.set_session_fact("workspace.context.active.animation_panel_host",
                                            kPersistedAnimationPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.animation_activation_source",
                                            "persisted");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedAnimationActivationRestoreTargetFallbackSmoke";
    config.headless = false;
    config.safe_mode = true;
    config.run_until_idle_ms = 250;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for forwarded animation activation restore-target "
            "fallback smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded animation activation "
            "restore-target fallback smoke");
    require(lifecycle->session().active_surface == "hola.workbench",
            "forwarded animation activation restore-target fallback smoke should start on the "
            "generic shell surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "forwarded animation activation restore-target fallback smoke should publish the "
            "generic shell surface before replay");
    require(application.animation_workspace_context_host().current_animation_context() ==
                fixture.animation_binding_key,
            "forwarded animation activation restore-target fallback smoke should keep the "
            "resolved animation binding ready");
    require(application.animation_workspace_context_host().active_panel_host() ==
                kPersistedAnimationPanelHost,
            "forwarded animation activation restore-target fallback smoke should keep the "
            "resolved animation panel host ready");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "persisted",
            "forwarded animation activation restore-target fallback smoke should preserve the "
            "animation activation source before replay");

    auto run_future = std::async(std::launch::async, [&application]() {
        return application.run();
    });

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name =
        "ForwardedAnimationActivationRestoreTargetFallbackSecondary";
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "forwarded animation activation restore-target fallback smoke should resolve the "
            "secondary launch");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "forwarded animation activation restore-target fallback smoke should accept the "
            "secondary launch");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "forwarded animation activation restore-target fallback smoke should report "
            "forwarding to the primary");

    require(run_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "forwarded animation activation restore-target fallback smoke should finish after "
            "the idle window");
    require(run_future.get() == 0,
            "forwarded animation activation restore-target fallback smoke should return success");

    require(!application.has_pending_forwarded_activation_request(),
            "forwarded animation activation restore-target fallback smoke should auto-process "
            "the queued request");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.reason") ==
                "no_project_path",
            "forwarded animation activation restore-target fallback smoke should preserve the "
            "processed activation reason");
    require(lifecycle->session().active_surface == "hola.animation",
            "forwarded animation activation restore-target fallback smoke should promote the "
            "active surface to the resolved animation");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.animation",
            "forwarded animation activation restore-target fallback smoke should publish the "
            "promoted animation surface");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key") ==
                fixture.animation_binding_key,
            "forwarded animation activation restore-target fallback smoke should keep the "
            "animation binding");
    require(lifecycle->session_fact("workspace.context.active.animation_panel_host") ==
                kPersistedAnimationPanelHost,
            "forwarded animation activation restore-target fallback smoke should keep the "
            "animation panel host");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "forwarded",
            "forwarded animation activation restore-target fallback smoke should mark the "
            "promoted animation activation as forwarded");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "preferred",
            "forwarded animation activation restore-target fallback smoke should preserve "
            "inactive notebook activation source");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "preferred",
            "forwarded animation activation restore-target fallback smoke should preserve "
            "inactive editor activation source");
    require(lifecycle->session_fact("crash_context.active_surface") == "hola.animation",
            "forwarded animation activation restore-target fallback smoke should update crash "
            "context to the animation surface");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.app",
            "forwarded animation activation restore-target fallback smoke should preserve the "
            "original generic restore-plan surface");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.animation",
            "forwarded animation activation restore-target fallback smoke should sync the "
            "project workspace to the promoted animation surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_uses_latest_terminal_facts() {
    constexpr std::string_view kRejectedForwardedDetail =
        "app.application: parse_error: project file must be a JSON object";
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto invalid_project_path = runtime_root / "projects" / "forwarded_batch_invalid.hola";
    const auto valid_project_path = runtime_root / "projects" / "forwarded_batch_valid.hola";
    const std::string normalized_valid_project_path = path::normalize(valid_project_path.string());
    std::filesystem::create_directories(invalid_project_path.parent_path());
    std::ofstream(invalid_project_path) << "[]";
    std::ofstream(valid_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchFactsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch batch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch batch smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch batch smoke should keep the application as the primary instance");

    core::LaunchRequest rejected_request;
    rejected_request.application_name = "ForwardedLaunchBatchFactsSmokeRejectedSecondary";
    rejected_request.requested_project_path = invalid_project_path.string();
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = config.headless;

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest accepted_request;
    accepted_request.application_name = "ForwardedLaunchBatchFactsSmokeAcceptedSecondary";
    accepted_request.requested_project_path = valid_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    require(application.run() == 0,
            "application run should process the forwarded launch batch during the smoke");

    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in batch should resolve after application processing");
    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in batch should resolve after application processing");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "first forwarded launch in batch should preserve its open failure");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in batch should surface failed_precondition");
    require(rejected_begin.error().message() == kRejectedForwardedDetail,
            "first forwarded launch in batch should keep the rejected final detail");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "second forwarded launch in batch should succeed once the primary opens the project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in batch should report forwarding to the primary");

    require(application.project()->path() == normalized_valid_project_path,
            "forwarded launch batch should leave the primary on the latest accepted project");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_valid_project_path,
            "forwarded launch batch should publish the latest requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch batch should publish the latest accepted terminal status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kAcceptedForwardedDetail,
            "forwarded launch batch should publish the latest accepted terminal detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != kRejectedForwardedDetail,
            "forwarded launch batch should not leave the earlier rejected detail in final facts");
    require(lifecycle->session().last_action == "launch.forwarded.opened_project",
            "forwarded launch batch should record the terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_pending_foreground_activation_wins() {
    const auto queued_decision =
        app::accept_forwarded_launch_foreground_activation_requested();

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchPendingActivationLatestSmoke";
    config.headless = false;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch batch pending activation smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch batch pending "
            "activation smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch batch pending activation smoke should keep the application as the "
            "primary instance");

    core::LaunchRequest first_request;
    first_request.application_name = "ForwardedLaunchBatchPendingActivationFirstSecondary";
    first_request.command_line = {"hola", "--focus", "notebook"};
    first_request.safe_mode = config.safe_mode;
    first_request.headless = config.headless;

    auto first_begin_future = std::async(std::launch::async, [first_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(first_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest latest_request;
    latest_request.application_name = "ForwardedLaunchBatchPendingActivationLatestSecondary";
    latest_request.command_line = {"hola", "--focus", "timeline", "--latest"};
    latest_request.restore_previous_session = false;
    latest_request.suppress_recovery = true;
    latest_request.safe_mode = config.safe_mode;
    latest_request.headless = config.headless;

    auto latest_begin_future = std::async(std::launch::async, [latest_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(latest_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    require(application.run() == 0,
            "application run should process the forwarded launch batch pending activation smoke");

    require(first_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in pending activation batch should resolve after application "
            "processing");
    require(latest_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "latest forwarded launch in pending activation batch should resolve after application "
            "processing");

    const auto first_begin = first_begin_future.get();
    require(first_begin.ok(),
            "first forwarded launch in pending activation batch should be accepted");
    require(first_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in pending activation batch should report forwarding to the "
            "primary");

    const auto latest_begin = latest_begin_future.get();
    require(latest_begin.ok(),
            "latest forwarded launch in pending activation batch should be accepted");
    require(latest_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "latest forwarded launch in pending activation batch should report forwarding to the "
            "primary");

    require(application.has_pending_forwarded_activation_request(),
            "pending activation batch smoke should keep the latest queued activation request");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id") ==
                lifecycle->session_fact("launch.forwarded.last_request_id"),
            "pending activation batch smoke should publish the latest queued request id");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.application_name") ==
                latest_request.application_name,
            "pending activation batch smoke should publish the latest queued application name");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line_count") ==
                std::to_string(latest_request.command_line.size()),
            "pending activation batch smoke should publish the latest queued command-line count");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line.0") ==
                latest_request.command_line[0],
            "pending activation batch smoke should publish the latest first command-line argument");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line.1") ==
                latest_request.command_line[1],
            "pending activation batch smoke should publish the latest second command-line "
            "argument");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line.2") ==
                latest_request.command_line[2],
            "pending activation batch smoke should publish the latest third command-line "
            "argument");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line.3") ==
                latest_request.command_line[3],
            "pending activation batch smoke should publish the latest fourth command-line "
            "argument");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.restore_previous_session") ==
                "false",
            "pending activation batch smoke should publish the latest restore_previous_session "
            "flag");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.suppress_recovery") ==
                "true",
            "pending activation batch smoke should publish the latest suppress_recovery flag");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason") ==
                "no_project_path",
            "pending activation batch smoke should preserve the latest queued activation reason");
    require(lifecycle->session_fact("launch.forwarded.last_status") == queued_decision.status,
            "pending activation batch smoke should keep the latest accepted terminal status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == queued_decision.detail,
            "pending activation batch smoke should keep the latest accepted terminal detail");

    const auto pending_request = application.consume_pending_forwarded_activation_request();
    require(pending_request.has_value(),
            "pending activation batch smoke should expose the latest queued activation request");
    require(pending_request->application_name == latest_request.application_name,
            "pending activation batch smoke should preserve the latest queued application name");
    require(pending_request->command_line == latest_request.command_line,
            "pending activation batch smoke should preserve the latest queued command line");
    require(!pending_request->restore_previous_session,
            "pending activation batch smoke should preserve the latest queued "
            "restore_previous_session flag");
    require(pending_request->suppress_recovery,
            "pending activation batch smoke should preserve the latest queued "
            "suppress_recovery flag");
    require(pending_request->reason == "no_project_path",
            "pending activation batch smoke should preserve the latest queued activation reason");
    require(!application.has_pending_forwarded_activation_request(),
            "consuming the latest queued activation request should clear the application queue");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "consuming the latest queued activation request should clear the lifecycle request id "
            "fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line_count")
                .empty(),
            "consuming the latest queued activation request should clear the lifecycle "
            "command-line count fact");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_rejection_clears_earlier_pending_foreground_activation() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchPendingActivationLatestRejectionSmoke";
    config.headless = false;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch batch pending rejection smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch batch pending "
            "rejection smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch batch pending rejection smoke should keep the application as the "
            "primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchPendingActivationAcceptedSecondary";
    accepted_request.command_line = {"hola", "--focus", "notebook"};
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchPendingActivationRejectedSecondary";
    rejected_request.safe_mode = false;
    rejected_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(rejected_request.safe_mode,
                                                rejected_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "pending rejection batch smoke should start with an incompatible latest request");

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    require(application.run() == 0,
            "application run should process the forwarded launch batch pending rejection smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "accepted forwarded launch in pending rejection batch should resolve after "
            "application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "rejected forwarded launch in pending rejection batch should resolve after "
            "application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "accepted forwarded launch in pending rejection batch should still be accepted");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "accepted forwarded launch in pending rejection batch should report forwarding to the "
            "primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "latest forwarded launch in pending rejection batch should be rejected");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "latest forwarded launch in pending rejection batch should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == expected_contract.incompatible_detail,
            "latest forwarded launch in pending rejection batch should keep the incompatible "
            "detail");

    require(!application.has_pending_forwarded_activation_request(),
            "pending rejection batch smoke should clear the earlier queued activation request");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.request_id").empty(),
            "pending rejection batch smoke should clear the pending activation request id fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.command_line_count")
                .empty(),
            "pending rejection batch smoke should clear the pending command-line count fact");
    require(lifecycle->session_fact("launch.forwarded.pending_activation.reason").empty(),
            "pending rejection batch smoke should clear the pending activation reason fact");
    require(lifecycle->session_fact("launch.forwarded.processed_activation.request_id").empty(),
            "pending rejection batch smoke should not fabricate processed activation facts");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "rejected",
            "pending rejection batch smoke should publish the latest rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "pending rejection batch smoke should publish the latest rejected detail");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_refreshes_latest_request_metadata() {
    constexpr std::string_view kFirstOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto valid_project_path = runtime_root / "projects" / "forwarded_batch_metadata_valid.hola";
    const std::string normalized_valid_project_path = path::normalize(valid_project_path.string());
    std::filesystem::create_directories(valid_project_path.parent_path());
    std::ofstream(valid_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchMetadataSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch batch metadata smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch batch metadata smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch batch metadata smoke should keep the application as the primary "
            "instance");

    core::LaunchRequest incompatible_request;
    incompatible_request.application_name =
        "ForwardedLaunchBatchMetadataSmokeIncompatibleSecondary";
    incompatible_request.safe_mode = false;
    incompatible_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(incompatible_request.safe_mode,
                                                incompatible_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch batch metadata smoke should start with an incompatible request");

    auto incompatible_begin_future = std::async(std::launch::async, [incompatible_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(incompatible_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest accepted_request;
    accepted_request.application_name = "ForwardedLaunchBatchMetadataSmokeAcceptedSecondary";
    accepted_request.requested_project_path = valid_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch batch metadata smoke should inspect the queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch batch metadata smoke should observe both queued requests before "
            "processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch batch metadata smoke should queue distinct request ids");
    require(first_pending_request.safe_mode == incompatible_request.safe_mode,
            "forwarded launch batch metadata smoke should keep the incompatible request first");
    require(first_pending_request.headless == incompatible_request.headless,
            "forwarded launch batch metadata smoke should keep the incompatible headless request "
            "first");
    require(first_pending_request.requested_project_path.empty(),
            "forwarded launch batch metadata smoke should keep the first request path empty");
    require(latest_pending_request.requested_project_path == normalized_valid_project_path,
            "forwarded launch batch metadata smoke should expose the latest queued project path");
    require(latest_pending_request.safe_mode == accepted_request.safe_mode,
            "forwarded launch batch metadata smoke should expose the latest queued safe_mode");
    require(latest_pending_request.headless == accepted_request.headless,
            "forwarded launch batch metadata smoke should expose the latest queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch batch metadata smoke");

    require(incompatible_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in metadata batch should resolve after application processing");
    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in metadata batch should resolve after application processing");

    const auto incompatible_begin = incompatible_begin_future.get();
    require(!incompatible_begin.ok(),
            "first forwarded launch in metadata batch should preserve its compatibility rejection");
    require(incompatible_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in metadata batch should surface failed_precondition");
    require(incompatible_begin.error().message() == expected_contract.incompatible_detail,
            "first forwarded launch in metadata batch should keep the compatibility rejection "
            "detail");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "second forwarded launch in metadata batch should succeed once the primary opens the "
            "project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in metadata batch should report forwarding to the primary");

    require(application.project()->path() == normalized_valid_project_path,
            "forwarded launch batch metadata smoke should leave the primary on the latest accepted "
            "project");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch batch metadata smoke should publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch batch metadata smoke should not keep the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_valid_project_path,
            "forwarded launch batch metadata smoke should publish the latest requested project "
            "path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch batch metadata smoke should publish the latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch batch metadata smoke should publish the latest requested headless "
            "flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch batch metadata smoke should keep the primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch batch metadata smoke should keep the primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch batch metadata smoke should keep foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch batch metadata smoke should publish the latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch batch metadata smoke should publish the latest accepted status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kAcceptedForwardedDetail,
            "forwarded launch batch metadata smoke should publish the latest accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                expected_contract.incompatible_detail,
            "forwarded launch batch metadata smoke should not keep the earlier incompatible "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                kFirstOptimisticForwardedDetail,
            "forwarded launch batch metadata smoke should not keep the optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.opened_project",
            "forwarded launch batch metadata smoke should record the terminal action from the "
            "latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_clears_stale_request_metadata_on_empty_latest_path() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto valid_project_path =
        runtime_root / "projects" / "forwarded_batch_empty_latest_valid.hola";
    const std::string normalized_valid_project_path = path::normalize(valid_project_path.string());
    std::filesystem::create_directories(valid_project_path.parent_path());
    std::ofstream(valid_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchEmptyLatestMetadataSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch batch empty-latest metadata "
            "smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch batch empty-latest "
            "metadata smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch batch empty-latest metadata smoke should keep the application as "
            "the primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchEmptyLatestMetadataSmokeAcceptedSecondary";
    accepted_request.requested_project_path = valid_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest empty_latest_request;
    empty_latest_request.application_name =
        "ForwardedLaunchBatchEmptyLatestMetadataSmokeNoProjectSecondary";
    empty_latest_request.safe_mode = config.safe_mode;
    empty_latest_request.headless = config.headless;

    auto empty_latest_begin_future =
        std::async(std::launch::async, [empty_latest_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(empty_latest_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch batch empty-latest metadata smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch batch empty-latest metadata smoke should observe both queued "
            "requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch batch empty-latest metadata smoke should queue distinct request "
            "ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch batch empty-latest metadata smoke should queue distinct sender "
            "process ids");
    require(first_pending_request.requested_project_path == normalized_valid_project_path,
            "forwarded launch batch empty-latest metadata smoke should keep the accepted project "
            "path on the first request");
    require(latest_pending_request.requested_project_path.empty(),
            "forwarded launch batch empty-latest metadata smoke should leave the latest request "
            "path empty");
    require(latest_pending_request.safe_mode == empty_latest_request.safe_mode,
            "forwarded launch batch empty-latest metadata smoke should expose the latest queued "
            "safe_mode");
    require(latest_pending_request.headless == empty_latest_request.headless,
            "forwarded launch batch empty-latest metadata smoke should expose the latest queued "
            "headless flag");

    const auto no_project_decision =
        app::reject_forwarded_launch_no_project_activation_unavailable();

    require(application.run() == 0,
            "application run should process the forwarded launch batch empty-latest metadata "
            "smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in empty-latest metadata batch should resolve after "
            "application processing");
    require(empty_latest_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in empty-latest metadata batch should resolve after "
            "application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in empty-latest metadata batch should open the requested "
            "project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in empty-latest metadata batch should report forwarding to "
            "the primary");

    const auto empty_latest_begin = empty_latest_begin_future.get();
    require(!empty_latest_begin.ok(),
            "latest forwarded launch in empty-latest metadata batch should reject without a "
            "project path");
    require(empty_latest_begin.error().code() == StatusCode::FailedPrecondition,
            "latest forwarded launch in empty-latest metadata batch should surface "
            "failed_precondition");
    require(empty_latest_begin.error().message() == no_project_decision.detail,
            "latest forwarded launch in empty-latest metadata batch should keep the no-project "
            "rejection detail");

    require(application.project()->path() == normalized_valid_project_path,
            "forwarded launch batch empty-latest metadata smoke should keep the project opened "
            "by the first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch batch empty-latest metadata smoke should publish the latest "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch batch empty-latest metadata smoke should not keep the earlier "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch batch empty-latest metadata smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch batch empty-latest metadata smoke should not keep the earlier "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "forwarded launch batch empty-latest metadata smoke should clear the requested "
            "project path instead of leaving the earlier one");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_valid_project_path,
            "forwarded launch batch empty-latest metadata smoke should not keep the earlier "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch batch empty-latest metadata smoke should publish the latest "
            "requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch batch empty-latest metadata smoke should publish the latest "
            "requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch batch empty-latest metadata smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch batch empty-latest metadata smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch batch empty-latest metadata smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch batch empty-latest metadata smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == no_project_decision.status,
            "forwarded launch batch empty-latest metadata smoke should publish the latest "
            "terminal rejection status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == no_project_decision.detail,
            "forwarded launch batch empty-latest metadata smoke should publish the latest "
            "terminal rejection detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch batch empty-latest metadata smoke should not keep the earlier "
            "accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch batch empty-latest metadata smoke should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action == no_project_decision.action,
            "forwarded launch batch empty-latest metadata smoke should record the terminal "
            "action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_open_after_no_project_rejection_records_terminal_acceptance() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto valid_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_after_no_project.hola";
    const std::string normalized_valid_project_path = path::normalize(valid_project_path.string());
    std::filesystem::create_directories(valid_project_path.parent_path());
    std::ofstream(valid_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestOpenAfterNoProjectSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest "
            "open-after-no-project smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "open-after-no-project smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest open-after-no-project smoke should keep the application as "
            "the primary instance");

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestOpenAfterNoProjectRejectedSecondary";
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = config.headless;

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchLatestOpenAfterNoProjectAcceptedSecondary";
    accepted_request.requested_project_path = valid_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest open-after-no-project smoke should inspect the queued "
            "launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest open-after-no-project smoke should observe both queued "
            "requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest open-after-no-project smoke should queue distinct request "
            "ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest open-after-no-project smoke should queue distinct sender "
            "process ids");
    require(first_pending_request.requested_project_path.empty(),
            "forwarded launch latest open-after-no-project smoke should keep the first request "
            "path empty");
    require(latest_pending_request.requested_project_path == normalized_valid_project_path,
            "forwarded launch latest open-after-no-project smoke should expose the latest "
            "accepted project path");
    require(latest_pending_request.safe_mode == accepted_request.safe_mode,
            "forwarded launch latest open-after-no-project smoke should expose the latest "
            "queued safe_mode");
    require(latest_pending_request.headless == accepted_request.headless,
            "forwarded launch latest open-after-no-project smoke should expose the latest "
            "queued headless flag");

    const auto no_project_decision =
        app::reject_forwarded_launch_no_project_activation_unavailable();

    require(application.run() == 0,
            "application run should process the forwarded launch latest open-after-no-project "
            "smoke");

    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest open-after-no-project smoke should resolve after "
            "application processing");
    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest open-after-no-project smoke should resolve after "
            "application processing");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "first forwarded launch in latest open-after-no-project smoke should preserve the "
            "no-project rejection");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest open-after-no-project smoke should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == no_project_decision.detail,
            "first forwarded launch in latest open-after-no-project smoke should keep the "
            "no-project rejection detail");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "second forwarded launch in latest open-after-no-project smoke should open the "
            "requested project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in latest open-after-no-project smoke should report "
            "forwarding to the primary");

    require(application.project()->path() == normalized_valid_project_path,
            "forwarded launch latest open-after-no-project smoke should leave the primary on the "
            "latest accepted project");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-no-project smoke should not keep the earlier "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest open-after-no-project smoke should not keep the earlier "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_valid_project_path,
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty() ==
                false,
            "forwarded launch latest open-after-no-project smoke should not leave the earlier "
            "empty requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest open-after-no-project smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest open-after-no-project smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest open-after-no-project smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "accepted status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kAcceptedForwardedDetail,
            "forwarded launch latest open-after-no-project smoke should publish the latest "
            "accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != no_project_decision.detail,
            "forwarded launch latest open-after-no-project smoke should not keep the earlier "
            "no-project rejection detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest open-after-no-project smoke should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action == "launch.forwarded.opened_project",
            "forwarded launch latest open-after-no-project smoke should record the opened "
            "terminal action from the latest request");
    require(lifecycle->session().last_action != no_project_decision.action,
            "forwarded launch latest open-after-no-project smoke should not keep the earlier "
            "no-project rejection action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_open_after_open_records_terminal_acceptance() {
    constexpr std::string_view kOpenedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto first_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_after_open_first.hola";
    const auto latest_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_after_open_latest.hola";
    const std::string normalized_first_project_path = path::normalize(first_project_path.string());
    const std::string normalized_latest_project_path = path::normalize(latest_project_path.string());
    std::filesystem::create_directories(first_project_path.parent_path());
    std::ofstream(first_project_path) << "{}";
    std::ofstream(latest_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestOpenAfterOpenSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest open-after-open smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "open-after-open smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest open-after-open smoke should keep the application as the "
            "primary instance");

    core::LaunchRequest first_open_request;
    first_open_request.application_name = "ForwardedLaunchBatchLatestOpenAfterOpenFirstSecondary";
    first_open_request.requested_project_path = first_project_path.string();
    first_open_request.safe_mode = config.safe_mode;
    first_open_request.headless = config.headless;

    auto first_open_begin_future = std::async(std::launch::async, [first_open_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(first_open_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest latest_open_request;
    latest_open_request.application_name =
        "ForwardedLaunchBatchLatestOpenAfterOpenLatestSecondary";
    latest_open_request.requested_project_path = latest_project_path.string();
    latest_open_request.safe_mode = config.safe_mode;
    latest_open_request.headless = config.headless;

    auto latest_open_begin_future =
        std::async(std::launch::async, [latest_open_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(latest_open_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest open-after-open smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest open-after-open smoke should observe both queued requests "
            "before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest open-after-open smoke should queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest open-after-open smoke should queue distinct sender process "
            "ids");
    require(first_pending_request.requested_project_path == normalized_first_project_path,
            "forwarded launch latest open-after-open smoke should keep the first queued project "
            "path");
    require(latest_pending_request.requested_project_path == normalized_latest_project_path,
            "forwarded launch latest open-after-open smoke should expose the latest queued "
            "project path");
    require(latest_pending_request.safe_mode == latest_open_request.safe_mode,
            "forwarded launch latest open-after-open smoke should expose the latest queued "
            "safe_mode");
    require(latest_pending_request.headless == latest_open_request.headless,
            "forwarded launch latest open-after-open smoke should expose the latest queued "
            "headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest open-after-open smoke");

    require(first_open_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest open-after-open smoke should resolve after "
            "application processing");
    require(latest_open_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in latest open-after-open smoke should resolve after "
            "application processing");

    const auto first_open_begin = first_open_begin_future.get();
    require(first_open_begin.ok(),
            "first forwarded launch in latest open-after-open smoke should open the first "
            "requested project");
    require(first_open_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest open-after-open smoke should report forwarding to "
            "the primary");

    const auto latest_open_begin = latest_open_begin_future.get();
    require(latest_open_begin.ok(),
            "second forwarded launch in latest open-after-open smoke should open the later "
            "project");
    require(latest_open_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in latest open-after-open smoke should report forwarding "
            "to the primary");

    require(application.project()->path() == normalized_latest_project_path,
            "forwarded launch latest open-after-open smoke should leave the primary on the "
            "latest opened project");
    require(application.project()->path() != normalized_first_project_path,
            "forwarded launch latest open-after-open smoke should not leave the primary on the "
            "earlier opened project");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-open smoke should publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-open smoke should not keep the earlier request "
            "id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest open-after-open smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest open-after-open smoke should not keep the earlier sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_latest_project_path,
            "forwarded launch latest open-after-open smoke should publish the latest requested "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_first_project_path,
            "forwarded launch latest open-after-open smoke should not keep the earlier opened "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest open-after-open smoke should publish the latest requested "
            "safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest open-after-open smoke should publish the latest requested "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest open-after-open smoke should keep the primary safe_mode "
            "facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest open-after-open smoke should keep the primary headless "
            "facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest open-after-open smoke should keep foreground activation "
            "unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest open-after-open smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch latest open-after-open smoke should publish the latest accepted "
            "status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                std::string(kOpenedForwardedDetail),
            "forwarded launch latest open-after-open smoke should publish the latest opened "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest open-after-open smoke should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action == "launch.forwarded.opened_project",
            "forwarded launch latest open-after-open smoke should record the opened terminal "
            "action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_same_project_records_noop_acceptance() {
    constexpr std::string_view kOpenedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path =
        runtime_root / "projects" / "forwarded_batch_latest_same_project.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestSameProjectSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest same-project smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest same-project "
            "smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest same-project smoke should keep the application as the "
            "primary instance");

    core::LaunchRequest opened_request;
    opened_request.application_name = "ForwardedLaunchBatchLatestSameProjectOpenedSecondary";
    opened_request.requested_project_path = project_path.string();
    opened_request.safe_mode = config.safe_mode;
    opened_request.headless = config.headless;

    auto opened_begin_future = std::async(std::launch::async, [opened_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(opened_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest noop_request;
    noop_request.application_name = "ForwardedLaunchBatchLatestSameProjectNoopSecondary";
    noop_request.requested_project_path = project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest same-project smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest same-project smoke should observe both queued requests "
            "before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest same-project smoke should queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest same-project smoke should queue distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_project_path,
            "forwarded launch latest same-project smoke should keep the first queued project "
            "path");
    require(latest_pending_request.requested_project_path == normalized_project_path,
            "forwarded launch latest same-project smoke should keep the latest queued project "
            "path");

    require(application.run() == 0,
            "application run should process the forwarded launch latest same-project smoke");

    require(opened_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest same-project smoke should resolve after "
            "application processing");
    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest same-project smoke should resolve after "
            "application processing");

    const auto opened_begin = opened_begin_future.get();
    require(opened_begin.ok(),
            "first forwarded launch in latest same-project smoke should open the requested "
            "project");
    require(opened_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest same-project smoke should report forwarding to the "
            "primary");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "second forwarded launch in latest same-project smoke should accept the already-open "
            "project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in latest same-project smoke should report forwarding to the "
            "primary");

    require(application.project()->path() == normalized_project_path,
            "forwarded launch latest same-project smoke should leave the primary on the queued "
            "project");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest same-project smoke should publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest same-project smoke should not keep the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest same-project smoke should publish the latest sender process "
            "id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest same-project smoke should not keep the earlier sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_project_path,
            "forwarded launch latest same-project smoke should publish the shared project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest same-project smoke should publish the latest requested "
            "safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest same-project smoke should publish the latest requested "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest same-project smoke should keep the primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest same-project smoke should keep the primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest same-project smoke should keep foreground activation "
            "unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest same-project smoke should publish the latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch latest same-project smoke should publish the latest accepted "
            "status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kNoopForwardedDetail,
            "forwarded launch latest same-project smoke should publish the latest noop detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOpenedForwardedDetail),
            "forwarded launch latest same-project smoke should not keep the earlier opened "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest same-project smoke should not keep the optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.project_already_open",
            "forwarded launch latest same-project smoke should record the noop terminal action "
            "from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_empty_path_after_same_project_noop_records_terminal_rejection() {
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path =
        runtime_root / "projects" / "forwarded_batch_latest_empty_after_noop.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestEmptyAfterNoopSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest empty-after-noop smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "empty-after-noop smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest empty-after-noop smoke should keep the application as the "
            "primary instance");
    require(application.open_project_result(project_path.string()).ok(),
            "forwarded launch latest empty-after-noop smoke should seed the primary with the "
            "shared project");
    require(application.project()->path() == normalized_project_path,
            "forwarded launch latest empty-after-noop smoke should keep the seeded project open");

    core::LaunchRequest noop_request;
    noop_request.application_name = "ForwardedLaunchBatchLatestEmptyAfterNoopNoopSecondary";
    noop_request.requested_project_path = project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest empty_latest_request;
    empty_latest_request.application_name =
        "ForwardedLaunchBatchLatestEmptyAfterNoopNoProjectSecondary";
    empty_latest_request.safe_mode = config.safe_mode;
    empty_latest_request.headless = config.headless;

    auto empty_latest_begin_future =
        std::async(std::launch::async, [empty_latest_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(empty_latest_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest empty-after-noop smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest empty-after-noop smoke should observe both queued requests "
            "before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest empty-after-noop smoke should queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest empty-after-noop smoke should queue distinct sender "
            "process ids");
    require(first_pending_request.requested_project_path == normalized_project_path,
            "forwarded launch latest empty-after-noop smoke should keep the first queued shared "
            "project path");
    require(latest_pending_request.requested_project_path.empty(),
            "forwarded launch latest empty-after-noop smoke should leave the latest request "
            "path empty");
    require(latest_pending_request.safe_mode == empty_latest_request.safe_mode,
            "forwarded launch latest empty-after-noop smoke should expose the latest queued "
            "safe_mode");
    require(latest_pending_request.headless == empty_latest_request.headless,
            "forwarded launch latest empty-after-noop smoke should expose the latest queued "
            "headless flag");

    const auto no_project_decision =
        app::reject_forwarded_launch_no_project_activation_unavailable();

    require(application.run() == 0,
            "application run should process the forwarded launch latest empty-after-noop smoke");

    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest empty-after-noop smoke should resolve after "
            "application processing");
    require(empty_latest_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in latest empty-after-noop smoke should resolve after "
            "application processing");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "first forwarded launch in latest empty-after-noop smoke should accept the "
            "already-open project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest empty-after-noop smoke should report forwarding "
            "to the primary");

    const auto empty_latest_begin = empty_latest_begin_future.get();
    require(!empty_latest_begin.ok(),
            "latest forwarded launch in latest empty-after-noop smoke should reject without a "
            "project path");
    require(empty_latest_begin.error().code() == StatusCode::FailedPrecondition,
            "latest forwarded launch in latest empty-after-noop smoke should surface "
            "failed_precondition");
    require(empty_latest_begin.error().message() == no_project_decision.detail,
            "latest forwarded launch in latest empty-after-noop smoke should keep the "
            "no-project rejection detail");

    require(application.project()->path() == normalized_project_path,
            "forwarded launch latest empty-after-noop smoke should keep the seeded shared "
            "project active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest empty-after-noop smoke should publish the latest request "
            "id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest empty-after-noop smoke should not keep the earlier request "
            "id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest empty-after-noop smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest empty-after-noop smoke should not keep the earlier sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "forwarded launch latest empty-after-noop smoke should clear the requested project "
            "path instead of leaving the earlier one");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_project_path,
            "forwarded launch latest empty-after-noop smoke should not keep the earlier shared "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest empty-after-noop smoke should publish the latest requested "
            "safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest empty-after-noop smoke should publish the latest requested "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest empty-after-noop smoke should keep the primary safe_mode "
            "facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest empty-after-noop smoke should keep the primary headless "
            "facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest empty-after-noop smoke should keep foreground activation "
            "unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest empty-after-noop smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == no_project_decision.status,
            "forwarded launch latest empty-after-noop smoke should publish the latest terminal "
            "rejection status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == no_project_decision.detail,
            "forwarded launch latest empty-after-noop smoke should publish the latest terminal "
            "rejection detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kNoopForwardedDetail),
            "forwarded launch latest empty-after-noop smoke should not keep the earlier noop "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest empty-after-noop smoke should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action == no_project_decision.action,
            "forwarded launch latest empty-after-noop smoke should record the terminal action "
            "from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_open_after_same_project_noop_records_terminal_acceptance() {
    constexpr std::string_view kOpenedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root / "projects" / "forwarded_batch_noop_then_open_current.hola";
    const auto opened_project_path =
        runtime_root / "projects" / "forwarded_batch_noop_then_open_target.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_opened_project_path =
        path::normalize(opened_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(opened_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchNoopThenOpenSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest open-after-noop smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "open-after-noop smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest open-after-noop smoke should keep the application as the "
            "primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest open-after-noop smoke should start with the current "
            "project active");
    require(!application.project()->is_modified(),
            "forwarded launch latest open-after-noop smoke should keep the current project "
            "clean so the later request can open");

    core::LaunchRequest noop_request;
    noop_request.application_name = "ForwardedLaunchBatchNoopThenOpenNoopSecondary";
    noop_request.requested_project_path = current_project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest opened_request;
    opened_request.application_name = "ForwardedLaunchBatchNoopThenOpenOpenedSecondary";
    opened_request.requested_project_path = opened_project_path.string();
    opened_request.safe_mode = config.safe_mode;
    opened_request.headless = config.headless;

    auto opened_begin_future = std::async(std::launch::async, [opened_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(opened_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest open-after-noop smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest open-after-noop smoke should observe both queued requests "
            "before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest open-after-noop smoke should queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest open-after-noop smoke should queue distinct sender process "
            "ids");
    require(first_pending_request.requested_project_path == normalized_current_project_path,
            "forwarded launch latest open-after-noop smoke should keep the noop request on the "
            "current project");
    require(latest_pending_request.requested_project_path == normalized_opened_project_path,
            "forwarded launch latest open-after-noop smoke should expose the latest queued "
            "project path");
    require(latest_pending_request.safe_mode == opened_request.safe_mode,
            "forwarded launch latest open-after-noop smoke should expose the latest queued "
            "safe_mode");
    require(latest_pending_request.headless == opened_request.headless,
            "forwarded launch latest open-after-noop smoke should expose the latest queued "
            "headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest open-after-noop smoke");

    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest open-after-noop smoke should resolve after "
            "application processing");
    require(opened_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest open-after-noop smoke should resolve after "
            "application processing");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "first forwarded launch in latest open-after-noop smoke should accept the "
            "already-open project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest open-after-noop smoke should report forwarding to "
            "the primary");

    const auto opened_begin = opened_begin_future.get();
    require(opened_begin.ok(),
            "second forwarded launch in latest open-after-noop smoke should open the later "
            "project");
    require(opened_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in latest open-after-noop smoke should report forwarding "
            "to the primary");

    require(application.project()->path() == normalized_opened_project_path,
            "forwarded launch latest open-after-noop smoke should leave the primary on the "
            "later project");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-noop smoke should publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-noop smoke should not keep the earlier request "
            "id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest open-after-noop smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest open-after-noop smoke should not keep the earlier sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_opened_project_path,
            "forwarded launch latest open-after-noop smoke should publish the latest requested "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_current_project_path,
            "forwarded launch latest open-after-noop smoke should not keep the earlier noop "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest open-after-noop smoke should publish the latest requested "
            "safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest open-after-noop smoke should publish the latest requested "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest open-after-noop smoke should keep the primary safe_mode "
            "facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest open-after-noop smoke should keep the primary headless "
            "facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest open-after-noop smoke should keep foreground activation "
            "unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest open-after-noop smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch latest open-after-noop smoke should publish the latest accepted "
            "status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                std::string(kOpenedForwardedDetail),
            "forwarded launch latest open-after-noop smoke should publish the latest opened "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kNoopForwardedDetail),
            "forwarded launch latest open-after-noop smoke should not keep the earlier noop "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest open-after-noop smoke should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action == "launch.forwarded.opened_project",
            "forwarded launch latest open-after-noop smoke should record the latest opened "
            "action");
    require(lifecycle->session().last_action != "launch.forwarded.project_already_open",
            "forwarded launch latest open-after-noop smoke should not keep the earlier noop "
            "action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_same_dirty_project_records_noop_acceptance() {
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_same_dirty_current.hola";
    const auto rejected_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_same_dirty_rejected.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_rejected_project_path =
        path::normalize(rejected_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(rejected_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestSameDirtyProjectSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest same-dirty-project "
            "smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "same-dirty-project smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest same-dirty-project smoke should keep the application as "
            "the primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest same-dirty-project smoke should start with the current "
            "project already open");

    application.project()->set_name("Forwarded Batch Latest Same Dirty Project");
    application.project()->set_modified(true);
    const std::string rejected_dirty_detail =
        "primary instance has unsaved changes in 'Forwarded Batch Latest Same Dirty Project'; "
        "save or close the current project before opening another project";

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestSameDirtyProjectRejectedSecondary";
    rejected_request.requested_project_path = rejected_project_path.string();
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = config.headless;

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest noop_request;
    noop_request.application_name = "ForwardedLaunchBatchLatestSameDirtyProjectNoopSecondary";
    noop_request.requested_project_path = current_project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest same-dirty-project smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest same-dirty-project smoke should observe both queued "
            "requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest same-dirty-project smoke should queue distinct request "
            "ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest same-dirty-project smoke should queue distinct sender "
            "process ids");
    require(first_pending_request.requested_project_path == normalized_rejected_project_path,
            "forwarded launch latest same-dirty-project smoke should keep the earlier rejected "
            "project path");
    require(latest_pending_request.requested_project_path == normalized_current_project_path,
            "forwarded launch latest same-dirty-project smoke should keep the latest queued "
            "current project path");
    require(latest_pending_request.safe_mode == noop_request.safe_mode,
            "forwarded launch latest same-dirty-project smoke should expose the latest queued "
            "safe_mode");
    require(latest_pending_request.headless == noop_request.headless,
            "forwarded launch latest same-dirty-project smoke should expose the latest queued "
            "headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest same-dirty-project "
            "smoke");

    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest same-dirty-project smoke should resolve after "
            "application processing");
    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest same-dirty-project smoke should resolve after "
            "application processing");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "first forwarded launch in latest same-dirty-project smoke should reject the dirty "
            "project");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest same-dirty-project smoke should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == rejected_dirty_detail,
            "first forwarded launch in latest same-dirty-project smoke should keep the "
            "dirty-project rejection detail");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "second forwarded launch in latest same-dirty-project smoke should still accept the "
            "already-open dirty project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in latest same-dirty-project smoke should report "
            "forwarding to the primary");

    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest same-dirty-project smoke should keep the current project "
            "active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest same-dirty-project smoke should publish the latest "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest same-dirty-project smoke should not keep the earlier "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest same-dirty-project smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest same-dirty-project smoke should not keep the earlier "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_current_project_path,
            "forwarded launch latest same-dirty-project smoke should publish the latest "
            "requested current project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_rejected_project_path,
            "forwarded launch latest same-dirty-project smoke should not keep the earlier "
            "rejected project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest same-dirty-project smoke should publish the latest "
            "requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest same-dirty-project smoke should publish the latest "
            "requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest same-dirty-project smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest same-dirty-project smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest same-dirty-project smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest same-dirty-project smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch latest same-dirty-project smoke should publish the latest "
            "accepted status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kNoopForwardedDetail,
            "forwarded launch latest same-dirty-project smoke should publish the latest noop "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != rejected_dirty_detail,
            "forwarded launch latest same-dirty-project smoke should not keep the earlier "
            "dirty-project detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest same-dirty-project smoke should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action == "launch.forwarded.project_already_open",
            "forwarded launch latest same-dirty-project smoke should record the noop terminal "
            "action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_empty_path_after_same_dirty_project_noop_records_terminal_rejection() {
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_empty_after_same_dirty_current.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestEmptyAfterSameDirtyProjectNoopSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest empty-after-same-dirty "
            "noop smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "empty-after-same-dirty noop smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest empty-after-same-dirty noop smoke should keep the "
            "application as the primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest empty-after-same-dirty noop smoke should start with the "
            "current project already open");

    application.project()->set_name("Forwarded Batch Empty After Same Dirty Project");
    application.project()->set_modified(true);

    core::LaunchRequest noop_request;
    noop_request.application_name =
        "ForwardedLaunchBatchLatestEmptyAfterSameDirtyProjectNoopSecondary";
    noop_request.requested_project_path = current_project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest empty_latest_request;
    empty_latest_request.application_name =
        "ForwardedLaunchBatchLatestEmptyAfterSameDirtyProjectNoProjectSecondary";
    empty_latest_request.safe_mode = config.safe_mode;
    empty_latest_request.headless = config.headless;

    auto empty_latest_begin_future =
        std::async(std::launch::async, [empty_latest_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(empty_latest_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest empty-after-same-dirty noop smoke should inspect the "
            "queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest empty-after-same-dirty noop smoke should observe both "
            "queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest empty-after-same-dirty noop smoke should queue distinct "
            "request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest empty-after-same-dirty noop smoke should queue distinct "
            "sender process ids");
    require(first_pending_request.requested_project_path == normalized_current_project_path,
            "forwarded launch latest empty-after-same-dirty noop smoke should keep the first "
            "queued current project path");
    require(latest_pending_request.requested_project_path.empty(),
            "forwarded launch latest empty-after-same-dirty noop smoke should leave the latest "
            "request path empty");
    require(latest_pending_request.safe_mode == empty_latest_request.safe_mode,
            "forwarded launch latest empty-after-same-dirty noop smoke should expose the "
            "latest queued safe_mode");
    require(latest_pending_request.headless == empty_latest_request.headless,
            "forwarded launch latest empty-after-same-dirty noop smoke should expose the "
            "latest queued headless flag");

    const auto no_project_decision =
        app::reject_forwarded_launch_no_project_activation_unavailable();

    require(application.run() == 0,
            "application run should process the forwarded launch latest empty-after-same-dirty "
            "noop smoke");

    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest empty-after-same-dirty noop smoke should resolve "
            "after application processing");
    require(empty_latest_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in latest empty-after-same-dirty noop smoke should "
            "resolve after application processing");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "first forwarded launch in latest empty-after-same-dirty noop smoke should accept "
            "the already-open dirty project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest empty-after-same-dirty noop smoke should report "
            "forwarding to the primary");

    const auto empty_latest_begin = empty_latest_begin_future.get();
    require(!empty_latest_begin.ok(),
            "latest forwarded launch in latest empty-after-same-dirty noop smoke should reject "
            "without a project path");
    require(empty_latest_begin.error().code() == StatusCode::FailedPrecondition,
            "latest forwarded launch in latest empty-after-same-dirty noop smoke should "
            "surface failed_precondition");
    require(empty_latest_begin.error().message() == no_project_decision.detail,
            "latest forwarded launch in latest empty-after-same-dirty noop smoke should keep "
            "the no-project rejection detail");

    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest empty-after-same-dirty noop smoke should keep the current "
            "project active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest empty-after-same-dirty noop smoke should publish the "
            "latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest empty-after-same-dirty noop smoke should not keep the "
            "earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest empty-after-same-dirty noop smoke should publish the "
            "latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest empty-after-same-dirty noop smoke should not keep the "
            "earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "forwarded launch latest empty-after-same-dirty noop smoke should clear the "
            "requested project path instead of leaving the earlier one");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_current_project_path,
            "forwarded launch latest empty-after-same-dirty noop smoke should not keep the "
            "earlier current project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest empty-after-same-dirty noop smoke should publish the "
            "latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest empty-after-same-dirty noop smoke should publish the "
            "latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest empty-after-same-dirty noop smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest empty-after-same-dirty noop smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest empty-after-same-dirty noop smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest empty-after-same-dirty noop smoke should publish the "
            "latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == no_project_decision.status,
            "forwarded launch latest empty-after-same-dirty noop smoke should publish the "
            "latest terminal rejection status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == no_project_decision.detail,
            "forwarded launch latest empty-after-same-dirty noop smoke should publish the "
            "latest terminal rejection detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kNoopForwardedDetail),
            "forwarded launch latest empty-after-same-dirty noop smoke should not keep the "
            "earlier noop detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest empty-after-same-dirty noop smoke should not keep the "
            "optimistic detail");
    require(lifecycle->session().last_action == no_project_decision.action,
            "forwarded launch latest empty-after-same-dirty noop smoke should record the "
            "terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_dirty_project_records_terminal_rejection() {
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_dirty_current.hola";
    const auto requested_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_dirty_requested.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_requested_project_path =
        path::normalize(requested_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(requested_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestDirtyProjectSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest dirty-project smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest dirty-project "
            "smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest dirty-project smoke should keep the application as the "
            "primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest dirty-project smoke should start with the current project "
            "active");

    application.project()->set_name("Dirty Forwarded Launch Batch Project");
    application.project()->set_modified(true);
    const std::string expected_detail =
        "primary instance has unsaved changes in 'Dirty Forwarded Launch Batch Project'; "
        "save or close the current project before opening another project";

    core::LaunchRequest noop_request;
    noop_request.application_name = "ForwardedLaunchBatchLatestDirtyProjectNoopSecondary";
    noop_request.requested_project_path = current_project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest dirty_request;
    dirty_request.application_name = "ForwardedLaunchBatchLatestDirtyProjectRejectedSecondary";
    dirty_request.requested_project_path = requested_project_path.string();
    dirty_request.safe_mode = config.safe_mode;
    dirty_request.headless = config.headless;

    auto dirty_begin_future = std::async(std::launch::async, [dirty_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(dirty_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest dirty-project smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest dirty-project smoke should observe both queued requests "
            "before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest dirty-project smoke should queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest dirty-project smoke should queue distinct sender process "
            "ids");
    require(first_pending_request.requested_project_path == normalized_current_project_path,
            "forwarded launch latest dirty-project smoke should keep the first queued current "
            "project path");
    require(latest_pending_request.requested_project_path == normalized_requested_project_path,
            "forwarded launch latest dirty-project smoke should keep the latest queued requested "
            "project path");

    require(application.run() == 0,
            "application run should process the forwarded launch latest dirty-project smoke");

    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest dirty-project smoke should resolve after "
            "application processing");
    require(dirty_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest dirty-project smoke should resolve after "
            "application processing");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "first forwarded launch in latest dirty-project smoke should accept the already-open "
            "project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest dirty-project smoke should report forwarding to "
            "the primary");

    const auto dirty_begin = dirty_begin_future.get();
    require(!dirty_begin.ok(),
            "second forwarded launch in latest dirty-project smoke should reject the dirty "
            "primary project");
    require(dirty_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest dirty-project smoke should surface "
            "failed_precondition");
    require(dirty_begin.error().message() == expected_detail,
            "second forwarded launch in latest dirty-project smoke should keep the dirty-project "
            "rejection detail");

    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest dirty-project smoke should keep the current project path "
            "active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest dirty-project smoke should publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest dirty-project smoke should not keep the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest dirty-project smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest dirty-project smoke should not keep the earlier sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_requested_project_path,
            "forwarded launch latest dirty-project smoke should publish the latest requested "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_current_project_path,
            "forwarded launch latest dirty-project smoke should not keep the earlier noop "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest dirty-project smoke should publish the latest requested "
            "safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest dirty-project smoke should publish the latest requested "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest dirty-project smoke should keep the primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest dirty-project smoke should keep the primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest dirty-project smoke should keep foreground activation "
            "unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest dirty-project smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "rejected",
            "forwarded launch latest dirty-project smoke should publish the latest rejected "
            "status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == expected_detail,
            "forwarded launch latest dirty-project smoke should publish the latest dirty-project "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kNoopForwardedDetail),
            "forwarded launch latest dirty-project smoke should not keep the earlier noop "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest dirty-project smoke should not keep the optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.rejected_dirty_project",
            "forwarded launch latest dirty-project smoke should record the dirty-project "
            "terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_open_after_dirty_project_rejection_records_terminal_rejection() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_after_dirty_current.hola";
    const auto first_rejected_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_after_dirty_first_rejected.hola";
    const auto latest_rejected_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_after_dirty_latest_rejected.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_first_rejected_project_path =
        path::normalize(first_rejected_project_path.string());
    const std::string normalized_latest_rejected_project_path =
        path::normalize(latest_rejected_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(first_rejected_project_path) << "{}";
    std::ofstream(latest_rejected_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestOpenAfterDirtyProjectRejectedSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest "
            "open-after-dirty-project rejection smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "open-after-dirty-project rejection smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest open-after-dirty-project rejection smoke should keep the "
            "application as the primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest open-after-dirty-project rejection smoke should start "
            "with the current project active");

    application.project()->set_name("Forwarded Batch Open After Dirty Project");
    application.project()->set_modified(true);
    const std::string rejected_dirty_detail =
        "primary instance has unsaved changes in 'Forwarded Batch Open After Dirty Project'; "
        "save or close the current project before opening another project";

    core::LaunchRequest first_rejected_request;
    first_rejected_request.application_name =
        "ForwardedLaunchBatchLatestOpenAfterDirtyFirstRejectedSecondary";
    first_rejected_request.requested_project_path = first_rejected_project_path.string();
    first_rejected_request.safe_mode = config.safe_mode;
    first_rejected_request.headless = config.headless;

    auto first_rejected_begin_future =
        std::async(std::launch::async, [first_rejected_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(first_rejected_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest latest_rejected_request;
    latest_rejected_request.application_name =
        "ForwardedLaunchBatchLatestOpenAfterDirtyLatestRejectedSecondary";
    latest_rejected_request.requested_project_path = latest_rejected_project_path.string();
    latest_rejected_request.safe_mode = config.safe_mode;
    latest_rejected_request.headless = config.headless;

    auto latest_rejected_begin_future =
        std::async(std::launch::async, [latest_rejected_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(latest_rejected_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest open-after-dirty-project rejection smoke should inspect "
            "the queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest open-after-dirty-project rejection smoke should observe "
            "both queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest open-after-dirty-project rejection smoke should queue "
            "distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest open-after-dirty-project rejection smoke should queue "
            "distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_first_rejected_project_path,
            "forwarded launch latest open-after-dirty-project rejection smoke should keep the "
            "first queued rejected project path");
    require(latest_pending_request.requested_project_path ==
                normalized_latest_rejected_project_path,
            "forwarded launch latest open-after-dirty-project rejection smoke should expose "
            "the latest rejected project path");
    require(latest_pending_request.safe_mode == latest_rejected_request.safe_mode,
            "forwarded launch latest open-after-dirty-project rejection smoke should expose "
            "the latest queued safe_mode");
    require(latest_pending_request.headless == latest_rejected_request.headless,
            "forwarded launch latest open-after-dirty-project rejection smoke should expose "
            "the latest queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest "
            "open-after-dirty-project rejection smoke");

    require(first_rejected_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "first forwarded launch in latest open-after-dirty-project rejection smoke should "
            "resolve after application processing");
    require(latest_rejected_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in latest open-after-dirty-project rejection smoke should "
            "resolve after application processing");

    const auto first_rejected_begin = first_rejected_begin_future.get();
    require(!first_rejected_begin.ok(),
            "first forwarded launch in latest open-after-dirty-project rejection smoke should "
            "reject the dirty primary project");
    require(first_rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest open-after-dirty-project rejection smoke should "
            "surface failed_precondition");
    require(first_rejected_begin.error().message() == rejected_dirty_detail,
            "first forwarded launch in latest open-after-dirty-project rejection smoke should "
            "keep the dirty-project rejection detail");

    const auto latest_rejected_begin = latest_rejected_begin_future.get();
    require(!latest_rejected_begin.ok(),
            "second forwarded launch in latest open-after-dirty-project rejection smoke should "
            "also reject the dirty primary project");
    require(latest_rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest open-after-dirty-project rejection smoke should "
            "surface failed_precondition");
    require(latest_rejected_begin.error().message() == rejected_dirty_detail,
            "second forwarded launch in latest open-after-dirty-project rejection smoke should "
            "keep the dirty-project rejection detail");

    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest open-after-dirty-project rejection smoke should keep the "
            "current project active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest open-after-dirty-project rejection smoke should not keep "
            "the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest open-after-dirty-project rejection smoke should not keep "
            "the earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_latest_rejected_project_path,
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_first_rejected_project_path,
            "forwarded launch latest open-after-dirty-project rejection smoke should not keep "
            "the earlier rejected project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest open-after-dirty-project rejection smoke should keep the "
            "primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest open-after-dirty-project rejection smoke should keep the "
            "primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest open-after-dirty-project rejection smoke should keep "
            "foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "rejected",
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == rejected_dirty_detail,
            "forwarded launch latest open-after-dirty-project rejection smoke should publish "
            "the latest dirty-project detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest open-after-dirty-project rejection smoke should not keep "
            "the optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.rejected_dirty_project",
            "forwarded launch latest open-after-dirty-project rejection smoke should record "
            "the dirty-project terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_empty_path_after_dirty_project_rejection_records_terminal_rejection() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_empty_after_dirty_current.hola";
    const auto rejected_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_empty_after_dirty_rejected.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_rejected_project_path =
        path::normalize(rejected_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(rejected_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestEmptyAfterDirtyProjectRejectedSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest "
            "empty-after-dirty-project rejection smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "empty-after-dirty-project rejection smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest empty-after-dirty-project rejection smoke should keep the "
            "application as the primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest empty-after-dirty-project rejection smoke should start "
            "with the current project active");

    application.project()->set_name("Forwarded Batch Empty After Dirty Project");
    application.project()->set_modified(true);
    const std::string rejected_dirty_detail =
        "primary instance has unsaved changes in 'Forwarded Batch Empty After Dirty Project'; "
        "save or close the current project before opening another project";

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestEmptyAfterDirtyProjectRejectedSecondary";
    rejected_request.requested_project_path = rejected_project_path.string();
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = config.headless;

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest empty_latest_request;
    empty_latest_request.application_name =
        "ForwardedLaunchBatchLatestEmptyAfterDirtyProjectNoProjectSecondary";
    empty_latest_request.safe_mode = config.safe_mode;
    empty_latest_request.headless = config.headless;

    auto empty_latest_begin_future =
        std::async(std::launch::async, [empty_latest_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(empty_latest_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest empty-after-dirty-project rejection smoke should inspect "
            "the queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest empty-after-dirty-project rejection smoke should observe "
            "both queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest empty-after-dirty-project rejection smoke should queue "
            "distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest empty-after-dirty-project rejection smoke should queue "
            "distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_rejected_project_path,
            "forwarded launch latest empty-after-dirty-project rejection smoke should keep the "
            "first queued rejected project path");
    require(latest_pending_request.requested_project_path.empty(),
            "forwarded launch latest empty-after-dirty-project rejection smoke should leave "
            "the latest request path empty");
    require(latest_pending_request.safe_mode == empty_latest_request.safe_mode,
            "forwarded launch latest empty-after-dirty-project rejection smoke should expose "
            "the latest queued safe_mode");
    require(latest_pending_request.headless == empty_latest_request.headless,
            "forwarded launch latest empty-after-dirty-project rejection smoke should expose "
            "the latest queued headless flag");

    const auto no_project_decision =
        app::reject_forwarded_launch_no_project_activation_unavailable();

    require(application.run() == 0,
            "application run should process the forwarded launch latest "
            "empty-after-dirty-project rejection smoke");

    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest empty-after-dirty-project rejection smoke "
            "should resolve after application processing");
    require(empty_latest_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in latest empty-after-dirty-project rejection smoke "
            "should resolve after application processing");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "first forwarded launch in latest empty-after-dirty-project rejection smoke should "
            "reject the dirty primary project");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest empty-after-dirty-project rejection smoke should "
            "surface failed_precondition");
    require(rejected_begin.error().message() == rejected_dirty_detail,
            "first forwarded launch in latest empty-after-dirty-project rejection smoke should "
            "keep the dirty-project rejection detail");

    const auto empty_latest_begin = empty_latest_begin_future.get();
    require(!empty_latest_begin.ok(),
            "latest forwarded launch in latest empty-after-dirty-project rejection smoke "
            "should reject without a project path");
    require(empty_latest_begin.error().code() == StatusCode::FailedPrecondition,
            "latest forwarded launch in latest empty-after-dirty-project rejection smoke "
            "should surface failed_precondition");
    require(empty_latest_begin.error().message() == no_project_decision.detail,
            "latest forwarded launch in latest empty-after-dirty-project rejection smoke "
            "should keep the no-project rejection detail");

    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest empty-after-dirty-project rejection smoke should keep the "
            "current project active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest empty-after-dirty-project rejection smoke should publish "
            "the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest empty-after-dirty-project rejection smoke should not keep "
            "the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest empty-after-dirty-project rejection smoke should publish "
            "the latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest empty-after-dirty-project rejection smoke should not keep "
            "the earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "forwarded launch latest empty-after-dirty-project rejection smoke should clear the "
            "requested project path instead of leaving the earlier rejected one");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_rejected_project_path,
            "forwarded launch latest empty-after-dirty-project rejection smoke should not keep "
            "the earlier rejected project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest empty-after-dirty-project rejection smoke should publish "
            "the latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest empty-after-dirty-project rejection smoke should publish "
            "the latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest empty-after-dirty-project rejection smoke should keep the "
            "primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest empty-after-dirty-project rejection smoke should keep the "
            "primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest empty-after-dirty-project rejection smoke should keep "
            "foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest empty-after-dirty-project rejection smoke should publish "
            "the latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == no_project_decision.status,
            "forwarded launch latest empty-after-dirty-project rejection smoke should publish "
            "the latest terminal rejection status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == no_project_decision.detail,
            "forwarded launch latest empty-after-dirty-project rejection smoke should publish "
            "the latest terminal rejection detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != rejected_dirty_detail,
            "forwarded launch latest empty-after-dirty-project rejection smoke should not keep "
            "the earlier dirty-project detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest empty-after-dirty-project rejection smoke should not keep "
            "the optimistic detail");
    require(lifecycle->session().last_action == no_project_decision.action,
            "forwarded launch latest empty-after-dirty-project rejection smoke should record "
            "the terminal action from the latest request");
    require(lifecycle->session().last_action != "launch.forwarded.rejected_dirty_project",
            "forwarded launch latest empty-after-dirty-project rejection smoke should not keep "
            "the earlier dirty-project action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_semantics_after_dirty_project_rejection_records_terminal_rejection() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_after_dirty_current.hola";
    const auto dirty_rejected_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_after_dirty_rejected.hola";
    const auto incompatible_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_after_dirty_latest.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_dirty_rejected_project_path =
        path::normalize(dirty_rejected_project_path.string());
    const std::string normalized_incompatible_project_path =
        path::normalize(incompatible_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(dirty_rejected_project_path) << "{}";
    std::ofstream(incompatible_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleAfterDirtyProjectSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible-after-dirty "
            "smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest "
            "incompatible-after-dirty smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible-after-dirty smoke should keep the application "
            "as the primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest incompatible-after-dirty smoke should start with the "
            "current project active");

    application.project()->set_name("Forwarded Batch Incompatible After Dirty Project");
    application.project()->set_modified(true);
    const std::string rejected_dirty_detail =
        "primary instance has unsaved changes in 'Forwarded Batch Incompatible After Dirty "
        "Project'; save or close the current project before opening another project";

    core::LaunchRequest dirty_rejected_request;
    dirty_rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleAfterDirtyRejectedSecondary";
    dirty_rejected_request.requested_project_path = dirty_rejected_project_path.string();
    dirty_rejected_request.safe_mode = config.safe_mode;
    dirty_rejected_request.headless = config.headless;

    auto dirty_rejected_begin_future =
        std::async(std::launch::async, [dirty_rejected_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(dirty_rejected_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest incompatible_request;
    incompatible_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleAfterDirtyLatestSecondary";
    incompatible_request.requested_project_path = incompatible_project_path.string();
    incompatible_request.safe_mode = false;
    incompatible_request.headless = config.headless;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(incompatible_request.safe_mode,
                                                incompatible_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible-after-dirty smoke should exercise the "
            "compatibility gate");
    require(expected_contract.compatibility == "incompatible:safe_mode_mismatch",
            "forwarded launch latest incompatible-after-dirty smoke should isolate the safe_mode "
            "mismatch");

    auto incompatible_begin_future =
        std::async(std::launch::async, [incompatible_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(incompatible_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible-after-dirty smoke should inspect the queued "
            "launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible-after-dirty smoke should observe both queued "
            "requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible-after-dirty smoke should queue distinct "
            "request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible-after-dirty smoke should queue distinct "
            "sender process ids");
    require(first_pending_request.requested_project_path == normalized_dirty_rejected_project_path,
            "forwarded launch latest incompatible-after-dirty smoke should keep the first queued "
            "dirty-rejected project path");
    require(latest_pending_request.requested_project_path == normalized_incompatible_project_path,
            "forwarded launch latest incompatible-after-dirty smoke should expose the latest "
            "incompatible project path");
    require(latest_pending_request.safe_mode == incompatible_request.safe_mode,
            "forwarded launch latest incompatible-after-dirty smoke should expose the latest "
            "queued safe_mode");
    require(latest_pending_request.headless == incompatible_request.headless,
            "forwarded launch latest incompatible-after-dirty smoke should expose the latest "
            "queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible-after-dirty "
            "smoke");

    require(dirty_rejected_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "first forwarded launch in latest incompatible-after-dirty smoke should resolve "
            "after application processing");
    require(incompatible_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in latest incompatible-after-dirty smoke should resolve "
            "after application processing");

    const auto dirty_rejected_begin = dirty_rejected_begin_future.get();
    require(!dirty_rejected_begin.ok(),
            "first forwarded launch in latest incompatible-after-dirty smoke should reject the "
            "dirty primary project");
    require(dirty_rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest incompatible-after-dirty smoke should surface "
            "failed_precondition");
    require(dirty_rejected_begin.error().message() == rejected_dirty_detail,
            "first forwarded launch in latest incompatible-after-dirty smoke should keep the "
            "dirty-project rejection detail");

    const auto incompatible_begin = incompatible_begin_future.get();
    require(!incompatible_begin.ok(),
            "second forwarded launch in latest incompatible-after-dirty smoke should preserve "
            "the compatibility rejection");
    require(incompatible_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible-after-dirty smoke should surface "
            "failed_precondition");
    require(incompatible_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible-after-dirty smoke should keep the "
            "compatibility rejection detail");

    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest incompatible-after-dirty smoke should keep the current "
            "project active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible-after-dirty smoke should not keep the earlier "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible-after-dirty smoke should not keep the earlier "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_incompatible_project_path,
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_dirty_rejected_project_path,
            "forwarded launch latest incompatible-after-dirty smoke should not keep the earlier "
            "dirty-project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "false",
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible-after-dirty smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible-after-dirty smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible-after-dirty smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible-after-dirty smoke should publish the latest "
            "incompatible detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != rejected_dirty_detail,
            "forwarded launch latest incompatible-after-dirty smoke should not keep the earlier "
            "dirty-project detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible-after-dirty smoke should not keep the "
            "optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible-after-dirty smoke should record the "
            "incompatibility terminal action from the latest request");
    require(lifecycle->session().last_action != "launch.forwarded.rejected_dirty_project",
            "forwarded launch latest incompatible-after-dirty smoke should not keep the earlier "
            "dirty-project action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_headless_after_dirty_project_rejection_records_terminal_rejection() {
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto current_project_path =
        runtime_root /
        "projects" / "forwarded_batch_latest_incompatible_headless_after_dirty_current.hola";
    const auto dirty_rejected_project_path =
        runtime_root /
        "projects" / "forwarded_batch_latest_incompatible_headless_after_dirty_rejected.hola";
    const auto incompatible_project_path =
        runtime_root /
        "projects" / "forwarded_batch_latest_incompatible_headless_after_dirty_latest.hola";
    const std::string normalized_current_project_path =
        path::normalize(current_project_path.string());
    const std::string normalized_dirty_rejected_project_path =
        path::normalize(dirty_rejected_project_path.string());
    const std::string normalized_incompatible_project_path =
        path::normalize(incompatible_project_path.string());
    std::filesystem::create_directories(current_project_path.parent_path());
    std::ofstream(current_project_path) << "{}";
    std::ofstream(dirty_rejected_project_path) << "{}";
    std::ofstream(incompatible_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleHeadlessAfterDirtyProjectSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.project_path = current_project_path.string();

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible "
            "headless-after-dirty smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest incompatible "
            "headless-after-dirty smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible headless-after-dirty smoke should keep the "
            "application as the primary instance");
    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest incompatible headless-after-dirty smoke should start with "
            "the current project active");

    application.project()->set_name("Forwarded Batch Incompatible Headless After Dirty Project");
    application.project()->set_modified(true);
    const std::string rejected_dirty_detail =
        "primary instance has unsaved changes in 'Forwarded Batch Incompatible Headless After "
        "Dirty Project'; save or close the current project before opening another project";

    core::LaunchRequest dirty_rejected_request;
    dirty_rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessAfterDirtyRejectedSecondary";
    dirty_rejected_request.requested_project_path = dirty_rejected_project_path.string();
    dirty_rejected_request.safe_mode = config.safe_mode;
    dirty_rejected_request.headless = config.headless;

    auto dirty_rejected_begin_future =
        std::async(std::launch::async, [dirty_rejected_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(dirty_rejected_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest incompatible_request;
    incompatible_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessAfterDirtyLatestSecondary";
    incompatible_request.requested_project_path = incompatible_project_path.string();
    incompatible_request.safe_mode = config.safe_mode;
    incompatible_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(incompatible_request.safe_mode,
                                                incompatible_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible headless-after-dirty smoke should exercise "
            "the compatibility gate");
    require(expected_contract.compatibility == "incompatible:headless_mismatch",
            "forwarded launch latest incompatible headless-after-dirty smoke should isolate the "
            "headless mismatch");

    auto incompatible_begin_future =
        std::async(std::launch::async, [incompatible_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(incompatible_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible headless-after-dirty smoke should inspect "
            "the queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible headless-after-dirty smoke should observe "
            "both queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible headless-after-dirty smoke should queue "
            "distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible headless-after-dirty smoke should queue "
            "distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_dirty_rejected_project_path,
            "forwarded launch latest incompatible headless-after-dirty smoke should keep the "
            "first queued dirty-rejected project path");
    require(latest_pending_request.requested_project_path == normalized_incompatible_project_path,
            "forwarded launch latest incompatible headless-after-dirty smoke should expose the "
            "latest incompatible project path");
    require(latest_pending_request.safe_mode == incompatible_request.safe_mode,
            "forwarded launch latest incompatible headless-after-dirty smoke should expose the "
            "latest queued safe_mode");
    require(latest_pending_request.headless == incompatible_request.headless,
            "forwarded launch latest incompatible headless-after-dirty smoke should expose the "
            "latest queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible "
            "headless-after-dirty smoke");

    require(dirty_rejected_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "first forwarded launch in latest incompatible headless-after-dirty smoke should "
            "resolve after application processing");
    require(incompatible_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "second forwarded launch in latest incompatible headless-after-dirty smoke should "
            "resolve after application processing");

    const auto dirty_rejected_begin = dirty_rejected_begin_future.get();
    require(!dirty_rejected_begin.ok(),
            "first forwarded launch in latest incompatible headless-after-dirty smoke should "
            "reject the dirty primary project");
    require(dirty_rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest incompatible headless-after-dirty smoke should "
            "surface failed_precondition");
    require(dirty_rejected_begin.error().message() == rejected_dirty_detail,
            "first forwarded launch in latest incompatible headless-after-dirty smoke should "
            "keep the dirty-project rejection detail");

    const auto incompatible_begin = incompatible_begin_future.get();
    require(!incompatible_begin.ok(),
            "second forwarded launch in latest incompatible headless-after-dirty smoke should "
            "preserve the compatibility rejection");
    require(incompatible_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible headless-after-dirty smoke should "
            "surface failed_precondition");
    require(incompatible_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible headless-after-dirty smoke should "
            "keep the compatibility rejection detail");

    require(application.project()->path() == normalized_current_project_path,
            "forwarded launch latest incompatible headless-after-dirty smoke should keep the "
            "current project active");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless-after-dirty smoke should not keep "
            "the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless-after-dirty smoke should not keep "
            "the earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_incompatible_project_path,
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_dirty_rejected_project_path,
            "forwarded launch latest incompatible headless-after-dirty smoke should not keep "
            "the earlier dirty-project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "false",
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible headless-after-dirty smoke should keep the "
            "primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible headless-after-dirty smoke should keep the "
            "primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible headless-after-dirty smoke should keep "
            "foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible headless-after-dirty smoke should publish the "
            "latest incompatible detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") != rejected_dirty_detail,
            "forwarded launch latest incompatible headless-after-dirty smoke should not keep "
            "the earlier dirty-project detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible headless-after-dirty smoke should not keep "
            "the optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible headless-after-dirty smoke should record the "
            "incompatibility terminal action from the latest request");
    require(lifecycle->session().last_action != "launch.forwarded.rejected_dirty_project",
            "forwarded launch latest incompatible headless-after-dirty smoke should not keep "
            "the earlier dirty-project action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_open_failure_records_terminal_rejection() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kRejectedForwardedDetail =
        "app.application: parse_error: project file must be a JSON object";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto valid_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_failure_valid.hola";
    const auto invalid_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_open_failure_invalid.hola";
    const std::string normalized_valid_project_path = path::normalize(valid_project_path.string());
    const std::string normalized_invalid_project_path =
        path::normalize(invalid_project_path.string());
    std::filesystem::create_directories(valid_project_path.parent_path());
    std::ofstream(valid_project_path) << "{}";
    std::ofstream(invalid_project_path) << "[]";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestOpenFailureSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest open-failure smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest open-failure "
            "smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest open-failure smoke should keep the application as the "
            "primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name = "ForwardedLaunchBatchLatestOpenFailureAcceptedSecondary";
    accepted_request.requested_project_path = valid_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name = "ForwardedLaunchBatchLatestOpenFailureRejectedSecondary";
    rejected_request.requested_project_path = invalid_project_path.string();
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = config.headless;

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest open-failure smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest open-failure smoke should observe both queued requests "
            "before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest open-failure smoke should queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest open-failure smoke should queue distinct sender process "
            "ids");
    require(first_pending_request.requested_project_path == normalized_valid_project_path,
            "forwarded launch latest open-failure smoke should keep the accepted project path on "
            "the first request");
    require(latest_pending_request.requested_project_path == normalized_invalid_project_path,
            "forwarded launch latest open-failure smoke should expose the latest rejected "
            "project path");
    require(latest_pending_request.safe_mode == rejected_request.safe_mode,
            "forwarded launch latest open-failure smoke should expose the latest queued "
            "safe_mode");
    require(latest_pending_request.headless == rejected_request.headless,
            "forwarded launch latest open-failure smoke should expose the latest queued "
            "headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest open-failure smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest open-failure smoke should resolve after "
            "application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest open-failure smoke should resolve after "
            "application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in latest open-failure smoke should open the requested "
            "project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest open-failure smoke should report forwarding to the "
            "primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "second forwarded launch in latest open-failure smoke should preserve the open "
            "failure");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest open-failure smoke should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == kRejectedForwardedDetail,
            "second forwarded launch in latest open-failure smoke should keep the rejected "
            "detail");

    require(application.project()->path() == normalized_valid_project_path,
            "forwarded launch latest open-failure smoke should keep the project opened by the "
            "first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest open-failure smoke should publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest open-failure smoke should not keep the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest open-failure smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest open-failure smoke should not keep the earlier sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_invalid_project_path,
            "forwarded launch latest open-failure smoke should publish the latest requested "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_valid_project_path,
            "forwarded launch latest open-failure smoke should not keep the earlier accepted "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest open-failure smoke should publish the latest requested "
            "safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest open-failure smoke should publish the latest requested "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest open-failure smoke should keep the primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest open-failure smoke should keep the primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest open-failure smoke should keep foreground activation "
            "unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest open-failure smoke should publish the latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "rejected",
            "forwarded launch latest open-failure smoke should publish the latest rejected "
            "status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                kRejectedForwardedDetail,
            "forwarded launch latest open-failure smoke should publish the latest rejected "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch latest open-failure smoke should not keep the earlier accepted "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest open-failure smoke should not keep the optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_project_open_failed",
            "forwarded launch latest open-failure smoke should record the open-failed terminal "
            "action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_semantics_records_terminal_rejection() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto accepted_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_accepted.hola";
    const auto rejected_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_rejected.hola";
    const std::string normalized_accepted_project_path =
        path::normalize(accepted_project_path.string());
    const std::string normalized_rejected_project_path =
        path::normalize(rejected_project_path.string());
    std::filesystem::create_directories(accepted_project_path.parent_path());
    std::ofstream(accepted_project_path) << "{}";
    std::ofstream(rejected_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleSemanticsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest incompatible "
            "smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible smoke should keep the application as the "
            "primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleAcceptedSecondary";
    accepted_request.requested_project_path = accepted_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleRejectedSecondary";
    rejected_request.requested_project_path = rejected_project_path.string();
    rejected_request.safe_mode = false;
    rejected_request.headless = config.headless;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(rejected_request.safe_mode,
                                                rejected_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible smoke should exercise the compatibility gate");

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible smoke should inspect the queued launch "
            "requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible smoke should observe both queued requests "
            "before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible smoke should queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible smoke should queue distinct sender process "
            "ids");
    require(first_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible smoke should keep the accepted project path on "
            "the first request");
    require(latest_pending_request.requested_project_path == normalized_rejected_project_path,
            "forwarded launch latest incompatible smoke should expose the latest rejected "
            "project path");
    require(latest_pending_request.safe_mode == rejected_request.safe_mode,
            "forwarded launch latest incompatible smoke should expose the latest queued "
            "safe_mode");
    require(latest_pending_request.headless == rejected_request.headless,
            "forwarded launch latest incompatible smoke should expose the latest queued "
            "headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest incompatible smoke should resolve after "
            "application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest incompatible smoke should resolve after "
            "application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in latest incompatible smoke should open the requested "
            "project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest incompatible smoke should report forwarding to the "
            "primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "second forwarded launch in latest incompatible smoke should preserve the "
            "compatibility rejection");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible smoke should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible smoke should keep the compatibility "
            "rejection detail");

    require(application.project()->path() == normalized_accepted_project_path,
            "forwarded launch latest incompatible smoke should keep the project opened by the "
            "first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible smoke should publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible smoke should not keep the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible smoke should publish the latest sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible smoke should not keep the earlier sender "
            "process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_rejected_project_path,
            "forwarded launch latest incompatible smoke should publish the latest requested "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_accepted_project_path,
            "forwarded launch latest incompatible smoke should not keep the earlier accepted "
            "project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "false",
            "forwarded launch latest incompatible smoke should publish the latest requested "
            "safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest incompatible smoke should publish the latest requested "
            "headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible smoke should keep the primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible smoke should keep the primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible smoke should keep foreground activation "
            "unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible smoke should publish the latest rejected "
            "status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible smoke should publish the latest incompatible "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch latest incompatible smoke should not keep the earlier accepted "
            "detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible smoke should not keep the optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible smoke should record the incompatibility "
            "terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_semantics_same_project_records_terminal_rejection() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto accepted_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_same_project.hola";
    const std::string normalized_accepted_project_path =
        path::normalize(accepted_project_path.string());
    std::filesystem::create_directories(accepted_project_path.parent_path());
    std::ofstream(accepted_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleSameProjectSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible "
            "same-project smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest incompatible "
            "same-project smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible same-project smoke should keep the application "
            "as the primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleSameProjectAcceptedSecondary";
    accepted_request.requested_project_path = accepted_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleSameProjectRejectedSecondary";
    rejected_request.requested_project_path = accepted_project_path.string();
    rejected_request.safe_mode = false;
    rejected_request.headless = config.headless;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(rejected_request.safe_mode,
                                                rejected_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible same-project smoke should exercise the "
            "compatibility gate");
    require(expected_contract.compatibility == "incompatible:safe_mode_mismatch",
            "forwarded launch latest incompatible same-project smoke should isolate the "
            "safe_mode mismatch");

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible same-project smoke should inspect the queued "
            "launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible same-project smoke should observe both queued "
            "requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible same-project smoke should queue distinct "
            "request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible same-project smoke should queue distinct "
            "sender process ids");
    require(first_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible same-project smoke should keep the accepted "
            "project path on the first request");
    require(latest_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible same-project smoke should keep the latest "
            "queued project path on the same project");
    require(latest_pending_request.safe_mode == rejected_request.safe_mode,
            "forwarded launch latest incompatible same-project smoke should expose the latest "
            "queued safe_mode");
    require(latest_pending_request.headless == rejected_request.headless,
            "forwarded launch latest incompatible same-project smoke should expose the latest "
            "queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible "
            "same-project smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest incompatible same-project smoke should resolve "
            "after application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest incompatible same-project smoke should resolve "
            "after application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in latest incompatible same-project smoke should open the "
            "requested project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest incompatible same-project smoke should report "
            "forwarding to the primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "second forwarded launch in latest incompatible same-project smoke should preserve "
            "the compatibility rejection");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible same-project smoke should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible same-project smoke should keep the "
            "compatibility rejection detail");

    require(application.project()->path() == normalized_accepted_project_path,
            "forwarded launch latest incompatible same-project smoke should keep the project "
            "opened by the first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible same-project smoke should publish the latest "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible same-project smoke should not keep the "
            "earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible same-project smoke should publish the latest "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible same-project smoke should not keep the "
            "earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_accepted_project_path,
            "forwarded launch latest incompatible same-project smoke should keep the latest "
            "requested project path on the shared project");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "false",
            "forwarded launch latest incompatible same-project smoke should publish the latest "
            "requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest incompatible same-project smoke should publish the latest "
            "requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible same-project smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible same-project smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible same-project smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible same-project smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible same-project smoke should publish the latest "
            "rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_status") != "accepted",
            "forwarded launch latest incompatible same-project smoke should not fall through to "
            "the noop acceptance");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible same-project smoke should publish the latest "
            "incompatible detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch latest incompatible same-project smoke should not keep the "
            "earlier accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kNoopForwardedDetail),
            "forwarded launch latest incompatible same-project smoke should not fall through to "
            "the same-project noop detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible same-project smoke should not keep the "
            "optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible same-project smoke should record the "
            "incompatibility terminal action from the latest request");
    require(lifecycle->session().last_action != "launch.forwarded.project_already_open",
            "forwarded launch latest incompatible same-project smoke should not record the "
            "same-project noop action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_same_project_after_incompatible_semantics_records_terminal_acceptance() {
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path =
        runtime_root / "projects" /
        "forwarded_batch_latest_same_project_after_incompatible.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestSameProjectAfterIncompatibleSmoke";
    config.project_path = project_path.string();
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest same-project "
            "after-incompatible smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest same-project "
            "after-incompatible smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest same-project after-incompatible smoke should keep the "
            "application as the primary instance");
    require(application.project()->path() == normalized_project_path,
            "forwarded launch latest same-project after-incompatible smoke should start on the "
            "requested project");

    core::LaunchRequest incompatible_request;
    incompatible_request.application_name =
        "ForwardedLaunchBatchLatestSameProjectAfterIncompatibleRejectedSecondary";
    incompatible_request.requested_project_path = project_path.string();
    incompatible_request.safe_mode = false;
    incompatible_request.headless = config.headless;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(incompatible_request.safe_mode,
                                                incompatible_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest same-project after-incompatible smoke should exercise the "
            "compatibility gate");
    require(expected_contract.compatibility == "incompatible:safe_mode_mismatch",
            "forwarded launch latest same-project after-incompatible smoke should isolate the "
            "safe_mode mismatch");

    auto incompatible_begin_future =
        std::async(std::launch::async, [incompatible_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(incompatible_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest noop_request;
    noop_request.application_name =
        "ForwardedLaunchBatchLatestSameProjectAfterIncompatibleNoopSecondary";
    noop_request.requested_project_path = project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest same-project after-incompatible smoke should inspect the "
            "queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest same-project after-incompatible smoke should observe both "
            "queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest same-project after-incompatible smoke should queue "
            "distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest same-project after-incompatible smoke should queue "
            "distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_project_path,
            "forwarded launch latest same-project after-incompatible smoke should keep the "
            "first queued project path");
    require(first_pending_request.safe_mode == incompatible_request.safe_mode,
            "forwarded launch latest same-project after-incompatible smoke should expose the "
            "first queued safe_mode");
    require(latest_pending_request.requested_project_path == normalized_project_path,
            "forwarded launch latest same-project after-incompatible smoke should keep the "
            "latest queued project path");
    require(latest_pending_request.safe_mode == noop_request.safe_mode,
            "forwarded launch latest same-project after-incompatible smoke should expose the "
            "latest queued safe_mode");
    require(latest_pending_request.headless == noop_request.headless,
            "forwarded launch latest same-project after-incompatible smoke should expose the "
            "latest queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest same-project "
            "after-incompatible smoke");

    require(incompatible_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "first forwarded launch in latest same-project after-incompatible smoke should "
            "resolve after application processing");
    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest same-project after-incompatible smoke should "
            "resolve after application processing");

    const auto incompatible_begin = incompatible_begin_future.get();
    require(!incompatible_begin.ok(),
            "first forwarded launch in latest same-project after-incompatible smoke should "
            "preserve the compatibility rejection");
    require(incompatible_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest same-project after-incompatible smoke should "
            "surface failed_precondition");
    require(incompatible_begin.error().message() == expected_contract.incompatible_detail,
            "first forwarded launch in latest same-project after-incompatible smoke should keep "
            "the compatibility rejection detail");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "second forwarded launch in latest same-project after-incompatible smoke should "
            "accept the already-open project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in latest same-project after-incompatible smoke should "
            "report forwarding to the primary");

    require(application.project()->path() == normalized_project_path,
            "forwarded launch latest same-project after-incompatible smoke should keep the "
            "primary on the shared project");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest same-project after-incompatible smoke should not keep the "
            "earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest same-project after-incompatible smoke should not keep the "
            "earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_project_path,
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "shared project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest same-project after-incompatible smoke should keep the "
            "primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest same-project after-incompatible smoke should keep the "
            "primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest same-project after-incompatible smoke should keep "
            "foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "latest accepted status");
    require(lifecycle->session_fact("launch.forwarded.last_status") !=
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest same-project after-incompatible smoke should not keep the "
            "earlier incompatibility status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kNoopForwardedDetail,
            "forwarded launch latest same-project after-incompatible smoke should publish the "
            "latest noop detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                expected_contract.incompatible_detail,
            "forwarded launch latest same-project after-incompatible smoke should not keep the "
            "earlier incompatibility detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest same-project after-incompatible smoke should not keep the "
            "optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.project_already_open",
            "forwarded launch latest same-project after-incompatible smoke should record the "
            "noop terminal action from the latest request");
    require(lifecycle->session().last_action !=
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest same-project after-incompatible smoke should not keep the "
            "earlier incompatibility action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_headless_records_terminal_rejection() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto accepted_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_headless_accepted.hola";
    const auto rejected_project_path =
        runtime_root / "projects" / "forwarded_batch_latest_incompatible_headless_rejected.hola";
    const std::string normalized_accepted_project_path =
        path::normalize(accepted_project_path.string());
    const std::string normalized_rejected_project_path =
        path::normalize(rejected_project_path.string());
    std::filesystem::create_directories(accepted_project_path.parent_path());
    std::ofstream(accepted_project_path) << "{}";
    std::ofstream(rejected_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleHeadlessSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible headless "
            "smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest incompatible "
            "headless smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible headless smoke should keep the application as "
            "the primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessAcceptedSecondary";
    accepted_request.requested_project_path = accepted_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessRejectedSecondary";
    rejected_request.requested_project_path = rejected_project_path.string();
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(rejected_request.safe_mode,
                                                rejected_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible headless smoke should exercise the "
            "compatibility gate");
    require(expected_contract.compatibility == "incompatible:headless_mismatch",
            "forwarded launch latest incompatible headless smoke should isolate the headless "
            "mismatch");

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible headless smoke should inspect the queued "
            "launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible headless smoke should observe both queued "
            "requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible headless smoke should queue distinct request "
            "ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible headless smoke should queue distinct sender "
            "process ids");
    require(first_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible headless smoke should keep the accepted "
            "project path on the first request");
    require(latest_pending_request.requested_project_path == normalized_rejected_project_path,
            "forwarded launch latest incompatible headless smoke should expose the latest "
            "rejected project path");
    require(latest_pending_request.safe_mode == rejected_request.safe_mode,
            "forwarded launch latest incompatible headless smoke should expose the latest "
            "queued safe_mode");
    require(latest_pending_request.headless == rejected_request.headless,
            "forwarded launch latest incompatible headless smoke should expose the latest "
            "queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible headless "
            "smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest incompatible headless smoke should resolve after "
            "application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest incompatible headless smoke should resolve after "
            "application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in latest incompatible headless smoke should open the "
            "requested project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest incompatible headless smoke should report "
            "forwarding to the primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "second forwarded launch in latest incompatible headless smoke should preserve the "
            "compatibility rejection");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible headless smoke should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible headless smoke should keep the "
            "compatibility rejection detail");

    require(application.project()->path() == normalized_accepted_project_path,
            "forwarded launch latest incompatible headless smoke should keep the project opened "
            "by the first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless smoke should not keep the earlier "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless smoke should not keep the earlier "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_rejected_project_path,
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "requested project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_accepted_project_path,
            "forwarded launch latest incompatible headless smoke should not keep the earlier "
            "accepted project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "false",
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible headless smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible headless smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible headless smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible headless smoke should publish the latest "
            "incompatible detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch latest incompatible headless smoke should not keep the earlier "
            "accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible headless smoke should not keep the optimistic "
            "detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible headless smoke should record the "
            "incompatibility terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_headless_same_project_records_terminal_rejection() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto accepted_project_path =
        runtime_root /
        "projects" / "forwarded_batch_latest_incompatible_headless_same_project.hola";
    const std::string normalized_accepted_project_path =
        path::normalize(accepted_project_path.string());
    std::filesystem::create_directories(accepted_project_path.parent_path());
    std::ofstream(accepted_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleHeadlessSameProjectSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible "
            "headless same-project smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest incompatible "
            "headless same-project smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible headless same-project smoke should keep the "
            "application as the primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessSameProjectAcceptedSecondary";
    accepted_request.requested_project_path = accepted_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessSameProjectRejectedSecondary";
    rejected_request.requested_project_path = accepted_project_path.string();
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(rejected_request.safe_mode,
                                                rejected_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible headless same-project smoke should exercise "
            "the compatibility gate");
    require(expected_contract.compatibility == "incompatible:headless_mismatch",
            "forwarded launch latest incompatible headless same-project smoke should isolate "
            "the headless mismatch");

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible headless same-project smoke should inspect "
            "the queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible headless same-project smoke should observe "
            "both queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible headless same-project smoke should queue "
            "distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible headless same-project smoke should queue "
            "distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible headless same-project smoke should keep the "
            "accepted project path on the first request");
    require(latest_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible headless same-project smoke should keep the "
            "latest queued project path on the same project");
    require(latest_pending_request.safe_mode == rejected_request.safe_mode,
            "forwarded launch latest incompatible headless same-project smoke should expose "
            "the latest queued safe_mode");
    require(latest_pending_request.headless == rejected_request.headless,
            "forwarded launch latest incompatible headless same-project smoke should expose "
            "the latest queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible headless "
            "same-project smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest incompatible headless same-project smoke should "
            "resolve after application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest incompatible headless same-project smoke "
            "should resolve after application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in latest incompatible headless same-project smoke should "
            "open the requested project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest incompatible headless same-project smoke should "
            "report forwarding to the primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "second forwarded launch in latest incompatible headless same-project smoke "
            "should preserve the compatibility rejection");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible headless same-project smoke "
            "should surface failed_precondition");
    require(rejected_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible headless same-project smoke "
            "should keep the compatibility rejection detail");

    require(application.project()->path() == normalized_accepted_project_path,
            "forwarded launch latest incompatible headless same-project smoke should keep the "
            "project opened by the first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless same-project smoke should publish "
            "the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless same-project smoke should not keep "
            "the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless same-project smoke should publish "
            "the latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless same-project smoke should not keep "
            "the earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_accepted_project_path,
            "forwarded launch latest incompatible headless same-project smoke should keep the "
            "latest requested project path on the shared project");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest incompatible headless same-project smoke should publish "
            "the latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "false",
            "forwarded launch latest incompatible headless same-project smoke should publish "
            "the latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible headless same-project smoke should keep the "
            "primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible headless same-project smoke should keep the "
            "primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible headless same-project smoke should keep "
            "foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible headless same-project smoke should publish "
            "the latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible headless same-project smoke should publish "
            "the latest rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_status") != "accepted",
            "forwarded launch latest incompatible headless same-project smoke should not fall "
            "through to the noop acceptance");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible headless same-project smoke should publish "
            "the latest incompatible detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch latest incompatible headless same-project smoke should not keep "
            "the earlier accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kNoopForwardedDetail),
            "forwarded launch latest incompatible headless same-project smoke should not fall "
            "through to the same-project noop detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible headless same-project smoke should not keep "
            "the optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible headless same-project smoke should record "
            "the incompatibility terminal action from the latest request");
    require(lifecycle->session().last_action != "launch.forwarded.project_already_open",
            "forwarded launch latest incompatible headless same-project smoke should not "
            "record the same-project noop action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_same_project_after_incompatible_headless_records_terminal_acceptance() {
    constexpr std::string_view kNoopForwardedDetail =
        "project already active in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path =
        runtime_root / "projects" /
        "forwarded_batch_latest_same_project_after_incompatible_headless.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestSameProjectAfterIncompatibleHeadlessSmoke";
    config.project_path = project_path.string();
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest same-project "
            "after-incompatible headless smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest same-project "
            "after-incompatible headless smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest same-project after-incompatible headless smoke should keep "
            "the application as the primary instance");
    require(application.project()->path() == normalized_project_path,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "start on the requested project");

    core::LaunchRequest incompatible_request;
    incompatible_request.application_name =
        "ForwardedLaunchBatchLatestSameProjectAfterIncompatibleHeadlessRejectedSecondary";
    incompatible_request.requested_project_path = project_path.string();
    incompatible_request.safe_mode = config.safe_mode;
    incompatible_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(incompatible_request.safe_mode,
                                                incompatible_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "exercise the compatibility gate");
    require(expected_contract.compatibility == "incompatible:headless_mismatch",
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "isolate the headless mismatch");

    auto incompatible_begin_future =
        std::async(std::launch::async, [incompatible_request]() mutable {
            core::LifecycleKernel secondary;
            return secondary.begin_launch(incompatible_request);
        });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest noop_request;
    noop_request.application_name =
        "ForwardedLaunchBatchLatestSameProjectAfterIncompatibleHeadlessNoopSecondary";
    noop_request.requested_project_path = project_path.string();
    noop_request.safe_mode = config.safe_mode;
    noop_request.headless = config.headless;

    auto noop_begin_future = std::async(std::launch::async, [noop_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(noop_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "inspect the queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "observe both queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "queue distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "queue distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_project_path,
            "forwarded launch latest same-project after-incompatible headless smoke should keep "
            "the first queued project path");
    require(first_pending_request.headless == incompatible_request.headless,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "expose the first queued headless flag");
    require(latest_pending_request.requested_project_path == normalized_project_path,
            "forwarded launch latest same-project after-incompatible headless smoke should keep "
            "the latest queued project path");
    require(latest_pending_request.safe_mode == noop_request.safe_mode,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "expose the latest queued safe_mode");
    require(latest_pending_request.headless == noop_request.headless,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "expose the latest queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest same-project "
            "after-incompatible headless smoke");

    require(incompatible_begin_future.wait_for(std::chrono::seconds(3)) ==
                std::future_status::ready,
            "first forwarded launch in latest same-project after-incompatible headless smoke "
            "should resolve after application processing");
    require(noop_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest same-project after-incompatible headless smoke "
            "should resolve after application processing");

    const auto incompatible_begin = incompatible_begin_future.get();
    require(!incompatible_begin.ok(),
            "first forwarded launch in latest same-project after-incompatible headless smoke "
            "should preserve the compatibility rejection");
    require(incompatible_begin.error().code() == StatusCode::FailedPrecondition,
            "first forwarded launch in latest same-project after-incompatible headless smoke "
            "should surface failed_precondition");
    require(incompatible_begin.error().message() == expected_contract.incompatible_detail,
            "first forwarded launch in latest same-project after-incompatible headless smoke "
            "should keep the compatibility rejection detail");

    const auto noop_begin = noop_begin_future.get();
    require(noop_begin.ok(),
            "second forwarded launch in latest same-project after-incompatible headless smoke "
            "should accept the already-open project");
    require(noop_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "second forwarded launch in latest same-project after-incompatible headless smoke "
            "should report forwarding to the primary");

    require(application.project()->path() == normalized_project_path,
            "forwarded launch latest same-project after-incompatible headless smoke should keep "
            "the primary on the shared project");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest same-project after-incompatible headless smoke should not "
            "keep the earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest same-project after-incompatible headless smoke should not "
            "keep the earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") ==
                normalized_project_path,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the shared project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest same-project after-incompatible headless smoke should keep "
            "the primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest same-project after-incompatible headless smoke should keep "
            "the primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest same-project after-incompatible headless smoke should keep "
            "foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") == "compatible",
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the latest accepted status");
    require(lifecycle->session_fact("launch.forwarded.last_status") !=
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest same-project after-incompatible headless smoke should not "
            "keep the earlier incompatibility status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") == kNoopForwardedDetail,
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "publish the latest noop detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                expected_contract.incompatible_detail,
            "forwarded launch latest same-project after-incompatible headless smoke should not "
            "keep the earlier incompatibility detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest same-project after-incompatible headless smoke should not "
            "keep the optimistic detail");
    require(lifecycle->session().last_action == "launch.forwarded.project_already_open",
            "forwarded launch latest same-project after-incompatible headless smoke should "
            "record the noop terminal action from the latest request");
    require(lifecycle->session().last_action !=
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest same-project after-incompatible headless smoke should not "
            "keep the earlier incompatibility action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_semantics_clears_stale_project_path() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto accepted_project_path =
        runtime_root /
        "projects" / "forwarded_batch_latest_incompatible_empty_path_accepted.hola";
    const std::string normalized_accepted_project_path =
        path::normalize(accepted_project_path.string());
    std::filesystem::create_directories(accepted_project_path.parent_path());
    std::ofstream(accepted_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleEmptyPathSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible empty-path "
            "smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest incompatible "
            "empty-path smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible empty-path smoke should keep the application "
            "as the primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleEmptyPathAcceptedSecondary";
    accepted_request.requested_project_path = accepted_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleEmptyPathRejectedSecondary";
    rejected_request.safe_mode = false;
    rejected_request.headless = config.headless;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(rejected_request.safe_mode,
                                                rejected_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible empty-path smoke should exercise the "
            "compatibility gate");
    require(expected_contract.compatibility == "incompatible:safe_mode_mismatch",
            "forwarded launch latest incompatible empty-path smoke should isolate the "
            "safe_mode mismatch");

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible empty-path smoke should inspect the queued "
            "launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible empty-path smoke should observe both queued "
            "requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible empty-path smoke should queue distinct "
            "request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible empty-path smoke should queue distinct sender "
            "process ids");
    require(first_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible empty-path smoke should keep the accepted "
            "project path on the first request");
    require(latest_pending_request.requested_project_path.empty(),
            "forwarded launch latest incompatible empty-path smoke should leave the latest "
            "request path empty");
    require(latest_pending_request.safe_mode == rejected_request.safe_mode,
            "forwarded launch latest incompatible empty-path smoke should expose the latest "
            "queued safe_mode");
    require(latest_pending_request.headless == rejected_request.headless,
            "forwarded launch latest incompatible empty-path smoke should expose the latest "
            "queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible empty-path "
            "smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest incompatible empty-path smoke should resolve "
            "after application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest incompatible empty-path smoke should resolve "
            "after application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in latest incompatible empty-path smoke should open the "
            "requested project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest incompatible empty-path smoke should report "
            "forwarding to the primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "second forwarded launch in latest incompatible empty-path smoke should preserve "
            "the compatibility rejection");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible empty-path smoke should surface "
            "failed_precondition");
    require(rejected_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible empty-path smoke should keep the "
            "compatibility rejection detail");

    require(application.project()->path() == normalized_accepted_project_path,
            "forwarded launch latest incompatible empty-path smoke should keep the project "
            "opened by the first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible empty-path smoke should publish the latest "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible empty-path smoke should not keep the earlier "
            "request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible empty-path smoke should publish the latest "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible empty-path smoke should not keep the earlier "
            "sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "forwarded launch latest incompatible empty-path smoke should clear the requested "
            "project path instead of leaving the earlier one");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_accepted_project_path,
            "forwarded launch latest incompatible empty-path smoke should not keep the earlier "
            "accepted project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "false",
            "forwarded launch latest incompatible empty-path smoke should publish the latest "
            "requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "true",
            "forwarded launch latest incompatible empty-path smoke should publish the latest "
            "requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible empty-path smoke should keep the primary "
            "safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible empty-path smoke should keep the primary "
            "headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible empty-path smoke should keep foreground "
            "activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible empty-path smoke should publish the latest "
            "compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible empty-path smoke should publish the latest "
            "rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible empty-path smoke should publish the latest "
            "incompatible detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch latest incompatible empty-path smoke should not keep the earlier "
            "accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible empty-path smoke should not keep the "
            "optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible empty-path smoke should record the "
            "incompatibility terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_forwarded_launch_batch_latest_incompatible_headless_clears_stale_project_path() {
    constexpr std::string_view kAcceptedForwardedDetail =
        "project opened in primary instance";
    constexpr std::string_view kOptimisticForwardedDetail =
        "primary instance acknowledged forwarded launch";

    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto accepted_project_path =
        runtime_root /
        "projects" / "forwarded_batch_latest_incompatible_headless_empty_path_accepted.hola";
    const std::string normalized_accepted_project_path =
        path::normalize(accepted_project_path.string());
    std::filesystem::create_directories(accepted_project_path.parent_path());
    std::ofstream(accepted_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ForwardedLaunchBatchLatestIncompatibleHeadlessEmptyPathSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for forwarded launch latest incompatible "
            "headless empty-path smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for forwarded launch latest incompatible "
            "headless empty-path smoke");
    require(lifecycle->is_primary_instance(),
            "forwarded launch latest incompatible headless empty-path smoke should keep the "
            "application as the primary instance");

    core::LaunchRequest accepted_request;
    accepted_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessEmptyPathAcceptedSecondary";
    accepted_request.requested_project_path = accepted_project_path.string();
    accepted_request.safe_mode = config.safe_mode;
    accepted_request.headless = config.headless;

    auto accepted_begin_future = std::async(std::launch::async, [accepted_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(accepted_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    core::LaunchRequest rejected_request;
    rejected_request.application_name =
        "ForwardedLaunchBatchLatestIncompatibleHeadlessEmptyPathRejectedSecondary";
    rejected_request.safe_mode = config.safe_mode;
    rejected_request.headless = false;

    const auto expected_contract =
        app::evaluate_forwarded_launch_contract(rejected_request.safe_mode,
                                                rejected_request.headless,
                                                config.safe_mode,
                                                config.headless);
    require(!expected_contract.compatible,
            "forwarded launch latest incompatible headless empty-path smoke should exercise the "
            "compatibility gate");
    require(expected_contract.compatibility == "incompatible:headless_mismatch",
            "forwarded launch latest incompatible headless empty-path smoke should isolate the "
            "headless mismatch");

    auto rejected_begin_future = std::async(std::launch::async, [rejected_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(rejected_request);
    });

    wait_for_forwarded_launch_requests(runtime_root, 2);
    const auto pending_requests = lifecycle->poll_launch_requests();
    require(pending_requests.ok(),
            "forwarded launch latest incompatible headless empty-path smoke should inspect the "
            "queued launch requests");
    require(pending_requests.value().size() == 2,
            "forwarded launch latest incompatible headless empty-path smoke should observe both "
            "queued requests before processing");

    const auto& first_pending_request = pending_requests.value().front();
    const auto& latest_pending_request = pending_requests.value().back();
    require(first_pending_request.request_id != latest_pending_request.request_id,
            "forwarded launch latest incompatible headless empty-path smoke should queue "
            "distinct request ids");
    require(first_pending_request.sender_process_id != latest_pending_request.sender_process_id,
            "forwarded launch latest incompatible headless empty-path smoke should queue "
            "distinct sender process ids");
    require(first_pending_request.requested_project_path == normalized_accepted_project_path,
            "forwarded launch latest incompatible headless empty-path smoke should keep the "
            "accepted project path on the first request");
    require(latest_pending_request.requested_project_path.empty(),
            "forwarded launch latest incompatible headless empty-path smoke should leave the "
            "latest request path empty");
    require(latest_pending_request.safe_mode == rejected_request.safe_mode,
            "forwarded launch latest incompatible headless empty-path smoke should expose the "
            "latest queued safe_mode");
    require(latest_pending_request.headless == rejected_request.headless,
            "forwarded launch latest incompatible headless empty-path smoke should expose the "
            "latest queued headless flag");

    require(application.run() == 0,
            "application run should process the forwarded launch latest incompatible headless "
            "empty-path smoke");

    require(accepted_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "first forwarded launch in latest incompatible headless empty-path smoke should "
            "resolve after application processing");
    require(rejected_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "second forwarded launch in latest incompatible headless empty-path smoke should "
            "resolve after application processing");

    const auto accepted_begin = accepted_begin_future.get();
    require(accepted_begin.ok(),
            "first forwarded launch in latest incompatible headless empty-path smoke should open "
            "the requested project");
    require(accepted_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "first forwarded launch in latest incompatible headless empty-path smoke should "
            "report forwarding to the primary");

    const auto rejected_begin = rejected_begin_future.get();
    require(!rejected_begin.ok(),
            "second forwarded launch in latest incompatible headless empty-path smoke should "
            "preserve the compatibility rejection");
    require(rejected_begin.error().code() == StatusCode::FailedPrecondition,
            "second forwarded launch in latest incompatible headless empty-path smoke should "
            "surface failed_precondition");
    require(rejected_begin.error().message() == expected_contract.incompatible_detail,
            "second forwarded launch in latest incompatible headless empty-path smoke should "
            "keep the compatibility rejection detail");

    require(application.project()->path() == normalized_accepted_project_path,
            "forwarded launch latest incompatible headless empty-path smoke should keep the "
            "project opened by the first request");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") ==
                latest_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless empty-path smoke should publish the "
            "latest request id");
    require(lifecycle->session_fact("launch.forwarded.last_request_id") !=
                first_pending_request.request_id.to_string(),
            "forwarded launch latest incompatible headless empty-path smoke should not keep the "
            "earlier request id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") ==
                std::to_string(latest_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless empty-path smoke should publish the "
            "latest sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_sender_process_id") !=
                std::to_string(first_pending_request.sender_process_id),
            "forwarded launch latest incompatible headless empty-path smoke should not keep the "
            "earlier sender process id");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path").empty(),
            "forwarded launch latest incompatible headless empty-path smoke should clear the "
            "requested project path instead of leaving the earlier one");
    require(lifecycle->session_fact("launch.forwarded.last_requested_project_path") !=
                normalized_accepted_project_path,
            "forwarded launch latest incompatible headless empty-path smoke should not keep the "
            "earlier accepted project path");
    require(lifecycle->session_fact("launch.forwarded.last_requested_safe_mode") == "true",
            "forwarded launch latest incompatible headless empty-path smoke should publish the "
            "latest requested safe_mode");
    require(lifecycle->session_fact("launch.forwarded.last_requested_headless") == "false",
            "forwarded launch latest incompatible headless empty-path smoke should publish the "
            "latest requested headless flag");
    require(lifecycle->session_fact("launch.forwarded.primary_safe_mode") == "true",
            "forwarded launch latest incompatible headless empty-path smoke should keep the "
            "primary safe_mode facts");
    require(lifecycle->session_fact("launch.forwarded.primary_headless") == "true",
            "forwarded launch latest incompatible headless empty-path smoke should keep the "
            "primary headless facts");
    require(lifecycle->session_fact("launch.forwarded.primary_foreground_activation_available") ==
                "false",
            "forwarded launch latest incompatible headless empty-path smoke should keep "
            "foreground activation unavailable");
    require(lifecycle->session_fact("launch.forwarded.last_compatibility") ==
                expected_contract.compatibility,
            "forwarded launch latest incompatible headless empty-path smoke should publish the "
            "latest compatibility");
    require(lifecycle->session_fact("launch.forwarded.last_status") ==
                "rejected:incompatible_launch_semantics",
            "forwarded launch latest incompatible headless empty-path smoke should publish the "
            "latest rejected status");
    require(lifecycle->session_fact("launch.forwarded.last_detail") ==
                expected_contract.incompatible_detail,
            "forwarded launch latest incompatible headless empty-path smoke should publish the "
            "latest incompatible detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kAcceptedForwardedDetail),
            "forwarded launch latest incompatible headless empty-path smoke should not keep the "
            "earlier accepted detail");
    require(lifecycle->session_fact("launch.forwarded.last_detail") !=
                std::string(kOptimisticForwardedDetail),
            "forwarded launch latest incompatible headless empty-path smoke should not keep the "
            "optimistic detail");
    require(lifecycle->session().last_action ==
                "launch.forwarded.rejected_incompatible_semantics",
            "forwarded launch latest incompatible headless empty-path smoke should record the "
            "incompatibility terminal action from the latest request");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_launch_fallback_project_clears_recovery_facts() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "restore_fallback.hola";
    const auto autosave_path = runtime_root / "recovery" / "restore_fallback.autosave.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    const std::string normalized_autosave_path = path::normalize(autosave_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::filesystem::create_directories(autosave_path.parent_path());
    std::ofstream(project_path) << "{}";
    std::ofstream(autosave_path) << "[]";

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationLaunchFallbackRecoveryFactsSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for fallback recovery smoke");
        previous_lifecycle.set_active_surface("hola.restore.surface");
        previous_lifecycle.bind_project(StableId::generate(),
                                        "Fallback Recovery Project",
                                        project_path.string(),
                                        true);
        previous_lifecycle.note_autosave(autosave_path.string());
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationLaunchFallbackRecoveryFactsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed when fallback project opens after autosave failure");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for fallback recovery smoke");
    require(application.project()->path() == normalized_project_path,
            "application should open the fallback project path after recovery autosave failure");
    require(lifecycle->session_fact("launch.planned_use_recovery") == "true",
            "planned launch should preserve the original recovery intent");
    require(lifecycle->session_fact("launch.planned_startup_path") == normalized_autosave_path,
            "planned launch startup path should keep the recovery autosave candidate");
    require(lifecycle->session_fact("launch.planned_fallback_path") == normalized_project_path,
            "planned launch fallback path should keep the project candidate");
    require(lifecycle->session_fact("launch.startup_path") == normalized_project_path,
            "final launch startup path should reflect the fallback project that actually opened");
    require(lifecycle->session_fact("launch.use_recovery") == "false",
            "final launch should not report recovery autosave usage after falling back to project");
    require(lifecycle->session_fact("launch.used_recovery_autosave") == "false",
            "final launch should record that the autosave was not ultimately used");
    require(lifecycle->session_fact("launch.opened_existing_project") == "true",
            "final launch should report that an existing project was opened");
    require(lifecycle->session_fact("recovery.restore_mode") == "restore",
            "restore mode should reflect fallback project restore rather than autosave");
    require(lifecycle->session_fact("launch.completed") == "true",
            "fallback recovery launch should mark completion");
    require(lifecycle->session_fact("launch.failed") == "false",
            "fallback recovery launch should clear any failed-launch fact");
    require(lifecycle->session_fact("launch.failure_detail").empty(),
            "fallback recovery launch should clear any failed-launch detail");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_launch_recovery_autosave_commits_final_launch_facts() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "recovery_autosave_success.hola";
    const auto autosave_path = runtime_root / "recovery" / "recovery_autosave_success.autosave.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    const std::string normalized_autosave_path = path::normalize(autosave_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::filesystem::create_directories(autosave_path.parent_path());
    std::ofstream(project_path) << "{}";
    std::ofstream(autosave_path) << "{}";

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationLaunchRecoveryAutosaveFactsSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for autosave recovery smoke");
        previous_lifecycle.set_active_surface("hola.restore.surface");
        previous_lifecycle.bind_project(StableId::generate(),
                                        "Recovery Autosave Project",
                                        project_path.string(),
                                        true);
        previous_lifecycle.note_autosave(autosave_path.string());
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationLaunchRecoveryAutosaveFactsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed when the recovery autosave opens successfully");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for autosave recovery smoke");
    require(application.project()->path() == normalized_autosave_path,
            "application should open the recovery autosave path");
    require(lifecycle->session_fact("launch.planned_use_recovery") == "true",
            "planned launch should preserve the recovery autosave intent");
    require(lifecycle->session_fact("launch.planned_startup_path") == normalized_autosave_path,
            "planned launch startup path should keep the recovery autosave candidate");
    require(lifecycle->session_fact("launch.planned_fallback_path") == normalized_project_path,
            "planned launch fallback path should keep the primary project candidate");
    require(lifecycle->session_fact("launch.startup_path") == normalized_autosave_path,
            "final launch startup path should reflect the autosave that actually opened");
    require(lifecycle->session_fact("launch.fallback_path").empty(),
            "final launch should clear the fallback path once autosave recovery succeeds");
    require(lifecycle->session_fact("launch.use_recovery") == "true",
            "final launch should report that recovery was used");
    require(lifecycle->session_fact("launch.used_recovery_autosave") == "true",
            "final launch should report that the recovery autosave opened");
    require(lifecycle->session_fact("launch.opened_existing_project") == "true",
            "final launch should report that a project opened from recovery");
    require(lifecycle->session_fact("recovery.restore_mode") == "autosave",
            "restore mode should report autosave after a successful recovery launch");
    require(lifecycle->session_fact("launch.completed") == "true",
            "autosave recovery launch should mark completion");
    require(lifecycle->session_fact("launch.failed") == "false",
            "autosave recovery launch should clear any failed-launch fact");
    require(lifecycle->session_fact("launch.failure_detail").empty(),
            "autosave recovery launch should clear any failed-launch detail");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_exposes_restored_workspace_catalog() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto animation_primary_path = runtime_root / "workspace" / "animation_restore.anim.json";
    const auto animation_recovery_path =
        runtime_root / "workspace" / "autosave" / "animation_restore.autosave.anim.json";
    const auto notebook_primary_path = runtime_root / "workspace" / "notes_restore.hnb.json";
    const auto editor_primary_path = runtime_root / "workspace" / "script_restore.lua";
    std::filesystem::create_directories(editor_primary_path.parent_path());
    std::filesystem::create_directories(animation_recovery_path.parent_path());

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceRestoreExposureSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for workspace exposure smoke");
        previous_lifecycle.set_active_surface("hola.app");

        animation::AnimationDocument primary_document("Application Restore Primary");
        seed_primary_animation_document(primary_document);
        require_ok(primary_document.save_to_json(animation_primary_path.string()),
                   "save primary animation document");

        animation::AnimationDocument recovery_document("Application Restore Recovery");
        seed_recovery_animation_document(recovery_document);
        require_ok(recovery_document.save_to_json(animation_recovery_path.string()),
                   "save recovery animation document");

        animation::AnimationProductionSession animation_session(&recovery_document, &previous_lifecycle);
        animation::AnimationWorkspaceBindingContext animation_context;
        animation_context.binding_key = "animation.document.application_restore_smoke";
        animation_context.surface = "hola.animation";
        animation_context.kind = "animation_document";
        animation_context.primary_path = animation_primary_path.string();
        animation_context.recovery_path = animation_recovery_path.string();
        animation_context.display_name = "Application Animation Restore Smoke";
        animation_context.modified = true;
        animation_context.restore_on_launch = true;
        require_ok(animation_session.sync_workspace_entry(animation_context),
                   "previous lifecycle should persist the restorable animation workspace");

        notebook::KernelInfo kernel;
        kernel.type = notebook::KernelType::Python;
        kernel.name = "RecoveryKernel";
        kernel.version = "1.0";
        kernel.display_name = "Recovery Kernel";
        kernel.language = "python";

        notebook::NotebookSession notebook_session(kernel, notebook_primary_path.string());
        seed_primary_notebook(notebook_session, notebook_primary_path);
        seed_restorable_notebook(notebook_session);

        notebook::NotebookSessionBridge notebook_bridge(&notebook_session, &previous_lifecycle);
        require_ok(
            notebook_bridge.sync_workspace_entry("notebook.session.application_restore_smoke",
                                                 "hola.notebook"),
            "previous lifecycle should persist the restorable notebook workspace");

        ide::Editor editor(ide::DocumentType::Script, editor_primary_path.string());
        seed_restorable_editor(editor, editor_primary_path);

        ide::EditorSessionBridge bridge(&editor, &previous_lifecycle);
        require_ok(bridge.sync_workspace_entry("ide.editor.application_restore_smoke", "hola.ide"),
                   "previous lifecycle should persist the restorable editor workspace");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestoreExposureSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for workspace exposure smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for workspace exposure smoke");

    auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.preferred_surface() == "hola.app",
            "workspace exposure smoke should keep the generic preferred restore surface when "
            "multiple business surfaces are restored");
    require(restored_catalog.animations().size() == 1,
            "application should expose exactly one restored animation workspace");
    require(restored_catalog.notebooks().size() == 1,
            "application should expose exactly one restored notebook workspace");
    require(restored_catalog.editors().size() == 1,
            "application should expose exactly one restored editor workspace");
    require(lifecycle->session().active_surface == "hola.workbench",
            "workspace exposure smoke should resolve the final lifecycle surface to the default "
            "shell for generic multi-surface restore");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.app",
            "workspace exposure smoke should preserve the generic restore-plan surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.app",
            "workspace exposure smoke should preserve the generic preferred restore surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "workspace exposure smoke should publish the default shell as the final active "
            "surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                "notebook.session.application_restore_smoke",
            "workspace exposure smoke should publish the restored notebook binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "preferred",
            "workspace exposure smoke should mark notebook activation as preferred");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key") ==
                "ide.editor.application_restore_smoke",
            "workspace exposure smoke should publish the restored editor binding");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "preferred",
            "workspace exposure smoke should mark editor activation as preferred");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key") ==
                "animation.document.application_restore_smoke",
            "workspace exposure smoke should publish the restored animation binding");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "preferred",
            "workspace exposure smoke should mark animation activation as preferred");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.workbench",
            "workspace exposure smoke should keep the project workspace on the resolved shell "
            "surface");

    auto& restored_animation = restored_catalog.animations().front();
    require(restored_animation.restored_from_recovery,
            "application should prefer the recovery animation snapshot");
    require(restored_animation.binding_key == "animation.document.application_restore_smoke",
            "restored animation binding key should remain available for host import");
    require(restored_animation.surface == "hola.animation",
            "restored animation surface should remain available for host import");
    require(restored_animation.source_entry.binding_key ==
                "animation.document.application_restore_smoke",
            "restored animation binding key should remain stable through application init");
    require(restored_animation.source_entry.surface == "hola.animation",
            "restored animation surface should remain available through application init");
    require(restored_animation.document != nullptr,
            "restored animation document should remain available through application init");
    require(restored_animation.session != nullptr,
            "restored animation session should remain available through application init");
    require(restored_animation.session->snapshot().last_recovered > 0,
            "restored animation recovery metadata should survive application init");
    require(application.animation_workspace_context_host().current_animation_context() ==
                restored_animation.binding_key,
            "application should auto-import the restored animation into its runtime host");
    require(application.animation_workspace_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.animation",
            "application should keep the startup animation panel host");
    require(application.animation_workspace_context_host().current_document() ==
                restored_catalog.animations().front().document.get(),
            "application animation host should point at the application-owned document");
    require(application.animation_workspace_context_host().current_session() ==
                restored_catalog.animations().front().session.get(),
            "application animation host should point at the application-owned session");

    app::AnimationWorkspaceContextHost animation_host;
    require_ok(restored_catalog.import_restored_animations(
                   animation_host,
                   restored_animation.binding_key,
                   "hola.workbench.panel.animation_restore_smoke"),
               "application should let hosts import restored animations");
    require(animation_host.current_animation_context() == restored_animation.binding_key,
            "restored animation import should activate the requested binding");
    require(animation_host.active_panel_host() == "hola.workbench.panel.animation_restore_smoke",
            "restored animation import should preserve the requested panel host");
    require(animation_host.current_document() == restored_catalog.animations().front().document.get(),
            "restored animation import should expose the recovered animation document");
    require(animation_host.current_session() == restored_catalog.animations().front().session.get(),
            "restored animation import should expose the recovered animation session");
    require(animation_host.current_session()->snapshot().last_recovered > 0,
            "restored animation host should operate on the application-owned animation session");

    auto& restored_notebook = restored_catalog.notebooks().front();
    require(restored_notebook.binding_key == "notebook.session.application_restore_smoke",
            "restored notebook binding key should remain stable through application init");
    require(restored_notebook.surface == "hola.notebook",
            "restored notebook surface should remain available through application init");
    require(restored_notebook.restored_from_recovery,
            "application should prefer the recovery notebook snapshot");
    require(restored_notebook.session.title() == "Application Notebook Restore Recovery",
            "restored notebook should come from the recovery snapshot");
    require(restored_notebook.session.cell_count() == 3,
            "restored notebook should keep recovery cell count");
    require(restored_notebook.session.recovery_records().size() == 1,
            "restored notebook should keep recovery records");
    require(application.notebook_context_host().current_notebook_context() ==
                restored_notebook.binding_key,
            "application should auto-import the restored notebook into its runtime host");
    require(application.notebook_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.notebook",
            "application should keep the startup notebook panel host");
    require(application.notebook_context_host().current_notebook_target() ==
                &restored_catalog.notebooks().front().session,
            "application notebook host should point at the application-owned session");

    notebook::NotebookSessionContextHost notebook_host;
    require_ok(restored_catalog.import_restored_notebooks(
                   notebook_host,
                   restored_notebook.binding_key,
                   "hola.workbench.panel.notebook_restore_smoke"),
               "application should let hosts import restored notebooks");
    require(notebook_host.current_notebook_context() == restored_notebook.binding_key,
            "restored notebook import should activate the requested binding");
    require(notebook_host.active_panel_host() == "hola.workbench.panel.notebook_restore_smoke",
            "restored notebook import should preserve the requested panel host");
    require(notebook_host.current_notebook_target() == &restored_catalog.notebooks().front().session,
            "restored notebook import should expose the recovered notebook instance");
    notebook_host.current_notebook_target()->set_metadata("host", "application_launch_smoke");
    const auto notebook_host_metadata =
        restored_catalog.notebooks().front().session.metadata().find("host");
    require(notebook_host_metadata != restored_catalog.notebooks().front().session.metadata().end() &&
                notebook_host_metadata->second == "application_launch_smoke",
            "restored notebook host should operate on the application-owned notebook");

    auto& restored_editor = restored_catalog.editors().front();
    require(restored_editor.binding_key == "ide.editor.application_restore_smoke",
            "restored editor binding key should remain stable through application init");
    require(restored_editor.surface == "hola.ide",
            "restored editor surface should remain available through application init");
    require(restored_editor.restored_from_recovery,
            "application should prefer the recovery editor snapshot");
    require(restored_editor.editor.is_dirty(),
            "restored editor should remain dirty after recovery import");
    require(restored_editor.editor.document().language() == "lua",
            "restored editor language metadata should survive application init");
    require(restored_editor.editor.document().line_count() == 3,
            "restored editor content should survive application init");
    require(restored_editor.editor.selection_count() == 1,
            "restored editor selections should survive application init");
    require(application.editor_command_context_host().current_command_context() ==
                restored_editor.binding_key,
            "application should auto-import the restored editor into its runtime host");
    require(application.editor_command_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.editor",
            "application should keep the startup editor panel host");
    require(application.editor_command_context_host().current_command_target() ==
                &restored_catalog.editors().front().editor,
            "application editor host should point at the application-owned editor");

    ide::EditorCommandContextHost command_host;
    require_ok(restored_catalog.import_restored_editors(command_host,
                                                        restored_editor.binding_key,
                                                        "hola.workbench.panel.restore_smoke"),
               "application should let hosts import restored editors");
    require(command_host.current_command_context() == restored_editor.binding_key,
            "restored editor import should activate the requested binding");
    require(command_host.current_command_target() == &restored_catalog.editors().front().editor,
            "restored editor import should expose the recovered editor instance");
    require_ok(command_host.execute_command("edit.deselect_all"),
               "restored editor host command should execute after application init");
    require(restored_catalog.editors().front().editor.selection_count() == 0,
            "restored editor host commands should operate on the application-owned editor");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_main_loop_writes_periodic_session_checkpoint() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationSessionCheckpointSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for session checkpoint smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for session checkpoint smoke");

    constexpr i64 kCheckpointIntervalMs = 200;
    lifecycle->config().set("runtime.session_checkpoint_interval_ms",
                            kCheckpointIntervalMs,
                            Config::Layer::User);

    const auto session_path = runtime_root / "state" / "session_state.json";
    require(!std::filesystem::exists(session_path),
            "session checkpoint smoke should start without a durable session snapshot");

    require(application.run() == 0,
            "application run should succeed before the checkpoint interval elapses");
    require(!std::filesystem::exists(session_path),
            "application run should not write a session checkpoint before the configured interval "
            "elapses");

    std::this_thread::sleep_for(std::chrono::milliseconds(kCheckpointIntervalMs + 50));

    require(application.run() == 0,
            "application run should succeed after the checkpoint interval elapses");
    require(std::filesystem::exists(session_path),
            "application run should write a durable session snapshot after the interval elapses");

    const auto snapshot = load_session_snapshot(runtime_root);
    require(snapshot.session_id == lifecycle->session().session_id,
            "session checkpoint smoke should preserve the active session id");
    require(snapshot.active_surface == lifecycle->session().active_surface,
            "session checkpoint smoke should preserve the active surface");
    require(snapshot.last_activity_at >= lifecycle->session().launch_started_at,
            "session checkpoint smoke should refresh the durable checkpoint activity timestamp");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_main_loop_refreshes_runtime_service_heartbeats() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationServiceHeartbeatSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for runtime service heartbeat smoke");

    core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for runtime service heartbeat smoke");

    const auto main_before = lifecycle->services().find_service("main");
    require(main_before.has_value(),
            "runtime service heartbeat smoke should register the main service");
    const auto render_before = lifecycle->services().find_service("render");
    require(render_before.has_value(),
            "runtime service heartbeat smoke should register the render service");
    const auto plugin_catalog_before = lifecycle->services().find_service("app.plugin_catalog");
    require(plugin_catalog_before.has_value(),
            "runtime service heartbeat smoke should register the plugin catalog service");
    const auto session_runtime_before = lifecycle->services().find_service("app.session_runtime");
    require(session_runtime_before.has_value(),
            "runtime service heartbeat smoke should register the session runtime service");
    const auto crash_handlers_before = lifecycle->services().find_service("diag.crash_handlers");
    require(crash_handlers_before.has_value(),
            "runtime service heartbeat smoke should register the crash handler service");
    const auto runtime_policy_before =
        lifecycle->services().find_service("security.runtime_policy");
    require(runtime_policy_before.has_value(),
            "runtime service heartbeat smoke should register the runtime policy service");
    const auto health_before = lifecycle->services().find_service("diag.health");
    require(health_before.has_value(),
            "runtime service heartbeat smoke should register the health reporter service");
    const auto health_record_before = lifecycle->module_record("diag.health");
    require(health_record_before.has_value(),
            "runtime health report smoke should register the health reporter module");
    const std::string health_report_timestamp_before =
        lifecycle->session_fact("diag.health.last_runtime_publish_at");
    lifecycle->config().set("runtime.health_report_interval_ms", i64(1), Config::Layer::User);

    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    require(application.run() == 0,
            "application run should succeed for runtime service heartbeat smoke");

    const auto main_after = lifecycle->services().find_service("main");
    require(main_after.has_value(),
            "runtime service heartbeat smoke should keep the main service registered");
    require(main_after->last_heartbeat_at > main_before->last_heartbeat_at,
            "application run should refresh the main service heartbeat");

    const auto render_after = lifecycle->services().find_service("render");
    require(render_after.has_value(),
            "runtime service heartbeat smoke should keep the render service registered");
    require(render_after->last_heartbeat_at > render_before->last_heartbeat_at,
            "application run should refresh the render service heartbeat");

    const auto plugin_catalog_after = lifecycle->services().find_service("app.plugin_catalog");
    require(plugin_catalog_after.has_value(),
            "runtime service heartbeat smoke should keep the plugin catalog service registered");
    require(plugin_catalog_after->last_heartbeat_at >
                plugin_catalog_before->last_heartbeat_at,
            "application run should refresh the plugin catalog service heartbeat");

    const auto session_runtime_after = lifecycle->services().find_service("app.session_runtime");
    require(session_runtime_after.has_value(),
            "runtime service heartbeat smoke should keep the session runtime service registered");
    require(session_runtime_after->last_heartbeat_at >
                session_runtime_before->last_heartbeat_at,
            "application run should refresh the session runtime service heartbeat");

    const auto crash_handlers_after = lifecycle->services().find_service("diag.crash_handlers");
    require(crash_handlers_after.has_value(),
            "runtime service heartbeat smoke should keep the crash handler service registered");
    require(crash_handlers_after->last_heartbeat_at >
                crash_handlers_before->last_heartbeat_at,
            "application run should refresh the crash handler service heartbeat");

    const auto runtime_policy_after =
        lifecycle->services().find_service("security.runtime_policy");
    require(runtime_policy_after.has_value(),
            "runtime service heartbeat smoke should keep the runtime policy service registered");
    require(runtime_policy_after->last_heartbeat_at >
                runtime_policy_before->last_heartbeat_at,
            "application run should refresh the runtime policy service heartbeat");

    const auto health_after = lifecycle->services().find_service("diag.health");
    require(health_after.has_value(),
            "runtime service heartbeat smoke should keep the health reporter service registered");
    require(health_after->last_heartbeat_at > health_before->last_heartbeat_at,
            "application run should refresh the health reporter service heartbeat");
    const auto health_record_after = lifecycle->module_record("diag.health");
    require(health_record_after.has_value(),
            "runtime health report smoke should keep the health reporter module registered");
    require(health_record_after->updated_at > health_record_before->updated_at,
            "application run should republish the runtime health module state");
    require(lifecycle->session_fact("diag.health.last_runtime_publish_at") !=
                health_report_timestamp_before,
            "application run should publish a runtime health report timestamp");
    require(lifecycle->session_fact("diag.health.check_count") == "5",
            "runtime health report smoke should keep the default health checks published");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_run_until_idle_processes_forwarded_launches_without_manual_reentry() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto valid_project_path = runtime_root / "projects" / "run_until_idle_forwarded.hola";
    const std::string normalized_project_path = path::normalize(valid_project_path.string());
    std::filesystem::create_directories(valid_project_path.parent_path());
    std::ofstream(valid_project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationRunUntilIdleForwardedLaunchSmoke";
    config.headless = true;
    config.safe_mode = true;
    config.run_until_idle_ms = 600;
    config.run_loop_sleep_ms = 10;

    require(application.init(config),
            "application init should succeed for run-until-idle forwarded launch smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for run-until-idle forwarded launch smoke");
    require(lifecycle->session_fact("runtime.host_run_until_idle_ms") == "600",
            "run-until-idle forwarded launch smoke should publish the configured idle window");
    require(lifecycle->session_fact("runtime.host_run_loop_sleep_ms") == "10",
            "run-until-idle forwarded launch smoke should publish the configured loop sleep");

    auto run_future = std::async(std::launch::async, [&application]() {
        return application.run();
    });

    core::LaunchRequest forwarded_request;
    forwarded_request.application_name =
        "ApplicationRunUntilIdleForwardedLaunchSmokeSecondary";
    forwarded_request.requested_project_path = valid_project_path.string();
    forwarded_request.safe_mode = config.safe_mode;
    forwarded_request.headless = config.headless;

    auto forwarded_begin_future = std::async(std::launch::async, [forwarded_request]() mutable {
        core::LifecycleKernel secondary;
        return secondary.begin_launch(forwarded_request);
    });

    wait_for_forwarded_launch_request(runtime_root);

    require(forwarded_begin_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "run-until-idle forwarded launch should resolve while the host loop is still running");
    const auto forwarded_begin = forwarded_begin_future.get();
    require(forwarded_begin.ok(),
            "run-until-idle forwarded launch secondary instance should forward successfully");
    require(forwarded_begin.value() == core::LaunchDisposition::ForwardedToPrimary,
            "run-until-idle forwarded launch should report forwarding to the primary");

    require(run_future.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
            "run-until-idle host loop should exit after the idle window elapses");
    require(run_future.get() == 0,
            "run-until-idle host loop should return success");

    require(application.project()->path() == normalized_project_path,
            "run-until-idle host loop should open the forwarded project");
    require(lifecycle->session_fact("launch.forwarded.last_status") == "accepted",
            "run-until-idle host loop should publish the accepted forwarded launch status");
    require(lifecycle->session().last_action == "application.run.idle_exit",
            "run-until-idle host loop should record the idle exit action");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_exposes_preferred_activation_targets() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceRestorePreferredActivationSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for preferred activation smoke");
        previous_lifecycle.set_active_surface("hola.notebook");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_preferred_activation_smoke");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestorePreferredActivationSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for preferred activation smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for preferred activation smoke");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.notebook",
            "preferred activation smoke should publish the preferred restore surface");
    require(lifecycle->session_fact("workspace.restore.preferred.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "preferred activation smoke should publish the preferred notebook binding");
    require(lifecycle->session_fact("workspace.restore.preferred.editor_binding_key") ==
                fixture.editor_binding_key,
            "preferred activation smoke should publish the preferred editor binding");
    require(lifecycle->session_fact("workspace.restore.preferred.animation_binding_key") ==
                fixture.animation_binding_key,
            "preferred activation smoke should publish the preferred animation binding");

    auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.preferred_surface() == "hola.notebook",
            "preferred activation smoke should preserve the preferred surface in the catalog");
    require(restored_catalog.preferred_notebook_binding_key() == fixture.notebook_binding_key,
            "preferred activation smoke should preserve the preferred notebook binding");
    require(restored_catalog.preferred_editor_binding_key() == fixture.editor_binding_key,
            "preferred activation smoke should preserve the preferred editor binding");
    require(restored_catalog.preferred_animation_binding_key() == fixture.animation_binding_key,
            "preferred activation smoke should preserve the preferred animation binding");
    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "preferred activation smoke should auto-activate the preferred notebook in application");
    require(application.notebook_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.notebook",
            "preferred activation smoke should preserve the application notebook startup panel");
    require(application.editor_command_context_host().current_command_context() ==
                fixture.editor_binding_key,
            "preferred activation smoke should auto-activate the preferred editor in application");
    require(application.editor_command_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.editor",
            "preferred activation smoke should preserve the application editor startup panel");
    require(application.animation_workspace_context_host().current_animation_context() ==
                fixture.animation_binding_key,
            "preferred activation smoke should auto-activate the preferred animation in application");
    require(application.animation_workspace_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.animation",
            "preferred activation smoke should preserve the application animation startup panel");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "preferred activation smoke should publish the active workspace surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "preferred activation smoke should publish the active notebook binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                "hola.workbench.panel.startup_restore.notebook",
            "preferred activation smoke should publish the notebook startup panel host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "preferred",
            "preferred activation smoke should publish the notebook preferred activation source");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key") ==
                fixture.editor_binding_key,
            "preferred activation smoke should publish the active editor binding");
    require(lifecycle->session_fact("workspace.context.active.editor_panel_host") ==
                "hola.workbench.panel.startup_restore.editor",
            "preferred activation smoke should publish the editor startup panel host");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "preferred",
            "preferred activation smoke should publish the editor preferred activation source");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key") ==
                fixture.animation_binding_key,
            "preferred activation smoke should publish the active animation binding");
    require(lifecycle->session_fact("workspace.context.active.animation_panel_host") ==
                "hola.workbench.panel.startup_restore.animation",
            "preferred activation smoke should publish the animation startup panel host");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "preferred",
            "preferred activation smoke should publish the animation preferred activation source");

    notebook::NotebookSessionContextHost notebook_host;
    require_ok(restored_catalog.import_restored_notebooks(
                   notebook_host,
                   {},
                   "hola.workbench.panel.application_default_notebook_restore_smoke"),
               "preferred activation smoke should auto-activate the preferred notebook");
    require(notebook_host.current_notebook_context() == fixture.notebook_binding_key,
            "preferred activation smoke should route notebook activation to the preferred binding");
    require(notebook_host.active_panel_host() ==
                "hola.workbench.panel.application_default_notebook_restore_smoke",
            "preferred activation smoke should preserve the notebook panel host");

    ide::EditorCommandContextHost command_host;
    require_ok(restored_catalog.import_restored_editors(
                   command_host,
                   {},
                   "hola.workbench.panel.application_default_editor_restore_smoke"),
               "preferred activation smoke should auto-activate the preferred editor");
    require(command_host.current_command_context() == fixture.editor_binding_key,
            "preferred activation smoke should route editor activation to the preferred binding");
    require(command_host.active_panel_host() ==
                "hola.workbench.panel.application_default_editor_restore_smoke",
            "preferred activation smoke should preserve the editor panel host");

    app::AnimationWorkspaceContextHost animation_host;
    require_ok(restored_catalog.import_restored_animations(
                   animation_host,
                   {},
                   "hola.workbench.panel.application_default_animation_restore_smoke"),
               "preferred activation smoke should auto-activate the preferred animation");
    require(animation_host.current_animation_context() == fixture.animation_binding_key,
            "preferred activation smoke should route animation activation to the preferred binding");
    require(animation_host.active_panel_host() ==
                "hola.workbench.panel.application_default_animation_restore_smoke",
            "preferred activation smoke should preserve the animation panel host");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_prefers_persisted_active_context_targets() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    constexpr std::string_view kPersistedNotebookPanelHost =
        "hola.workbench.panel.persisted_restore.notebook";
    constexpr std::string_view kPersistedEditorPanelHost =
        "hola.workbench.panel.persisted_restore.editor.stale";

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceRestorePersistedActiveContextSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for persisted active-context smoke");
        previous_lifecycle.set_active_surface("hola.animation");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_persisted_active_context_smoke");

        previous_lifecycle.set_session_fact("workspace.context.active.notebook_binding_key",
                                            fixture.notebook_binding_key);
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_panel_host",
                                            kPersistedNotebookPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.editor_binding_key",
                                            "ide.editor.stale_binding");
        previous_lifecycle.set_session_fact("workspace.context.active.editor_panel_host",
                                            kPersistedEditorPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.animation_binding_key",
                                            fixture.animation_binding_key);
        previous_lifecycle.clear_session_fact("workspace.context.active.animation_panel_host");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestorePersistedActiveContextSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for persisted active-context smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for persisted active-context smoke");

    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "persisted active-context smoke should restore the persisted notebook binding");
    require(application.notebook_context_host().active_panel_host() == kPersistedNotebookPanelHost,
            "persisted active-context smoke should restore the persisted notebook panel host");

    require(application.editor_command_context_host().current_command_context() ==
                fixture.editor_binding_key,
            "persisted active-context smoke should fall back to the restored editor binding when "
            "the persisted binding is stale");
    require(application.editor_command_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.editor",
            "persisted active-context smoke should fall back to the startup editor panel host "
            "when the persisted binding is stale");

    require(application.animation_workspace_context_host().current_animation_context() ==
                fixture.animation_binding_key,
            "persisted active-context smoke should restore the persisted animation binding");
    require(application.animation_workspace_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.animation",
            "persisted active-context smoke should fall back to the startup animation panel host "
            "when the persisted panel host is missing");

    require(lifecycle->session().active_surface == "hola.animation",
            "persisted active-context smoke should preserve the restored active surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.animation",
            "persisted active-context smoke should publish the restored active surface fact");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "persisted active-context smoke should keep the notebook binding fact on the restored "
            "binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                kPersistedNotebookPanelHost,
            "persisted active-context smoke should keep the notebook panel fact on the persisted "
            "panel host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "persisted",
            "persisted active-context smoke should publish notebook activation as persisted");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key") ==
                fixture.editor_binding_key,
            "persisted active-context smoke should overwrite the stale editor binding fact with "
            "the restored editor binding");
    require(lifecycle->session_fact("workspace.context.active.editor_panel_host") ==
                "hola.workbench.panel.startup_restore.editor",
            "persisted active-context smoke should overwrite the stale editor panel fact with the "
            "startup restore panel");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "preferred",
            "persisted active-context smoke should publish editor activation as preferred "
            "fallback");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key") ==
                fixture.animation_binding_key,
            "persisted active-context smoke should keep the animation binding fact on the "
            "persisted binding");
    require(lifecycle->session_fact("workspace.context.active.animation_panel_host") ==
                "hola.workbench.panel.startup_restore.animation",
            "persisted active-context smoke should populate the missing animation panel fact with "
            "the startup restore panel");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "persisted",
            "persisted active-context smoke should publish animation activation as persisted");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_ignores_persisted_surface_fact_on_startup() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    constexpr std::string_view kConflictingPersistedSurface = "hola.notebook";
    constexpr std::string_view kPersistedNotebookPanelHost =
        "hola.workbench.panel.persisted_surface_fact.notebook";

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name =
            "ApplicationWorkspaceRestorePersistedSurfaceFactConflictSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for persisted surface-fact conflict "
                "smoke");
        previous_lifecycle.set_active_surface("hola.animation");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_persisted_surface_fact_conflict_smoke");

        previous_lifecycle.set_session_fact("workspace.context.active.surface",
                                            kConflictingPersistedSurface);
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_binding_key",
                                            fixture.notebook_binding_key);
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_panel_host",
                                            kPersistedNotebookPanelHost);
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestorePersistedSurfaceFactConflictSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for persisted surface-fact conflict smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for persisted surface-fact conflict smoke");

    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.animation",
            "persisted surface-fact conflict smoke should keep the restore plan surface on the "
            "session snapshot active surface");
    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "persisted surface-fact conflict smoke should still restore the persisted notebook "
            "binding");
    require(application.notebook_context_host().active_panel_host() == kPersistedNotebookPanelHost,
            "persisted surface-fact conflict smoke should still restore the persisted notebook "
            "panel host");
    require(lifecycle->session().active_surface == "hola.animation",
            "persisted surface-fact conflict smoke should ignore the conflicting active surface "
            "fact during startup");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.animation",
            "persisted surface-fact conflict smoke should overwrite the conflicting active "
            "surface fact with the resolved startup surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_falls_back_from_missing_requested_surface() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceRestoreSurfaceFallbackSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for surface fallback smoke");
        previous_lifecycle.set_active_surface("hola.animation");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_surface_fallback_smoke");
        require(previous_lifecycle.remove_workspace_entry(fixture.animation_binding_key).ok(),
                "surface fallback smoke should remove the animation restore entry");
        require(previous_lifecycle.remove_workspace_entry(fixture.editor_binding_key).ok(),
                "surface fallback smoke should remove the editor restore entry");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestoreSurfaceFallbackSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for surface fallback smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for surface fallback smoke");

    const auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.preferred_surface() == "hola.notebook",
            "surface fallback smoke should retarget the catalog preferred surface to notebook");
    require(restored_catalog.preferred_notebook_binding_key() == fixture.notebook_binding_key,
            "surface fallback smoke should keep notebook as the preferred binding");
    require(restored_catalog.preferred_editor_binding_key().empty(),
            "surface fallback smoke should clear the missing editor preference");
    require(restored_catalog.preferred_animation_binding_key().empty(),
            "surface fallback smoke should clear the missing animation preference");

    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "surface fallback smoke should import the remaining notebook context");
    require(application.editor_command_context_host().current_command_context().empty(),
            "surface fallback smoke should not fabricate an editor activation");
    require(application.animation_workspace_context_host().current_animation_context().empty(),
            "surface fallback smoke should not fabricate an animation activation");

    require(lifecycle->session().active_surface == "hola.notebook",
            "surface fallback smoke should retarget the lifecycle active surface");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.animation",
            "surface fallback smoke should keep the original requested restore-plan surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.notebook",
            "surface fallback smoke should publish the fallback preferred restore surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "surface fallback smoke should publish the fallback active surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "surface fallback smoke should publish the notebook activation binding");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key").empty(),
            "surface fallback smoke should clear stale editor activation facts");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key").empty(),
            "surface fallback smoke should clear stale animation activation facts");

    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "surface fallback smoke should sync the project workspace to the fallback surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_surface_fallback_preserves_persisted_targets() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    constexpr std::string_view kPersistedNotebookPanelHost =
        "hola.workbench.panel.persisted_surface_fallback.notebook";
    constexpr std::string_view kPersistedEditorPanelHost =
        "hola.workbench.panel.persisted_surface_fallback.editor";
    constexpr std::string_view kPersistedAnimationPanelHost =
        "hola.workbench.panel.persisted_surface_fallback.animation";

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name =
            "ApplicationWorkspaceRestoreSurfaceFallbackPersistedTargetsSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for persisted-target surface fallback "
                "smoke");
        previous_lifecycle.set_active_surface("hola.animation");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_surface_fallback_persisted_targets_smoke");
        require(previous_lifecycle.remove_workspace_entry(fixture.animation_binding_key).ok(),
                "persisted-target surface fallback smoke should remove the animation restore "
                "entry");
        require(previous_lifecycle.remove_workspace_entry(fixture.editor_binding_key).ok(),
                "persisted-target surface fallback smoke should remove the editor restore entry");
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_binding_key",
                                            fixture.notebook_binding_key);
        previous_lifecycle.set_session_fact("workspace.context.active.notebook_panel_host",
                                            kPersistedNotebookPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.editor_binding_key",
                                            "ide.editor.persisted_surface_fallback.stale");
        previous_lifecycle.set_session_fact("workspace.context.active.editor_panel_host",
                                            kPersistedEditorPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.editor_activation_source",
                                            "persisted");
        previous_lifecycle.set_session_fact("workspace.context.active.animation_binding_key",
                                            fixture.animation_binding_key);
        previous_lifecycle.set_session_fact("workspace.context.active.animation_panel_host",
                                            kPersistedAnimationPanelHost);
        previous_lifecycle.set_session_fact("workspace.context.active.animation_activation_source",
                                            "persisted");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestoreSurfaceFallbackPersistedTargetsSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for persisted-target surface fallback smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for persisted-target surface fallback "
            "smoke");

    const auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.preferred_surface() == "hola.notebook",
            "persisted-target surface fallback smoke should retarget the catalog preferred "
            "surface to notebook");
    require(restored_catalog.preferred_notebook_binding_key() == fixture.notebook_binding_key,
            "persisted-target surface fallback smoke should keep notebook as the preferred "
            "binding");
    require(restored_catalog.preferred_editor_binding_key().empty(),
            "persisted-target surface fallback smoke should clear the missing editor "
            "preference");
    require(restored_catalog.preferred_animation_binding_key().empty(),
            "persisted-target surface fallback smoke should clear the missing animation "
            "preference");

    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "persisted-target surface fallback smoke should keep the persisted notebook binding");
    require(application.notebook_context_host().active_panel_host() == kPersistedNotebookPanelHost,
            "persisted-target surface fallback smoke should keep the persisted notebook panel "
            "host");
    require(application.editor_command_context_host().current_command_context().empty(),
            "persisted-target surface fallback smoke should clear the stale editor activation");
    require(application.animation_workspace_context_host().current_animation_context().empty(),
            "persisted-target surface fallback smoke should clear the stale animation "
            "activation");

    require(lifecycle->session().active_surface == "hola.notebook",
            "persisted-target surface fallback smoke should retarget the lifecycle active "
            "surface");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.animation",
            "persisted-target surface fallback smoke should keep the original requested "
            "restore-plan surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.notebook",
            "persisted-target surface fallback smoke should publish the fallback preferred "
            "restore surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "persisted-target surface fallback smoke should publish the fallback active surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "persisted-target surface fallback smoke should publish the persisted notebook "
            "binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                kPersistedNotebookPanelHost,
            "persisted-target surface fallback smoke should publish the persisted notebook panel "
            "host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "persisted",
            "persisted-target surface fallback smoke should keep notebook activation as "
            "persisted");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key").empty(),
            "persisted-target surface fallback smoke should clear stale editor activation facts");
    require(lifecycle->session_fact("workspace.context.active.editor_panel_host").empty(),
            "persisted-target surface fallback smoke should clear stale editor panel facts");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source").empty(),
            "persisted-target surface fallback smoke should clear stale editor activation-source "
            "facts");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key").empty(),
            "persisted-target surface fallback smoke should clear stale animation activation "
            "facts");
    require(lifecycle->session_fact("workspace.context.active.animation_panel_host").empty(),
            "persisted-target surface fallback smoke should clear stale animation panel facts");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source").empty(),
            "persisted-target surface fallback smoke should clear stale animation "
            "activation-source facts");

    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "persisted-target surface fallback smoke should sync the project workspace to the "
            "fallback surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_promotes_single_restored_surface_from_generic_shell() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceRestoreSingleSurfacePromotionSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for single-surface promotion smoke");
        previous_lifecycle.set_active_surface("hola.app");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_single_surface_promotion_smoke");
        require(previous_lifecycle.remove_workspace_entry(fixture.animation_binding_key).ok(),
                "single-surface promotion smoke should remove the animation restore entry");
        require(previous_lifecycle.remove_workspace_entry(fixture.editor_binding_key).ok(),
                "single-surface promotion smoke should remove the editor restore entry");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestoreSingleSurfacePromotionSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for single-surface promotion smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for single-surface promotion smoke");

    const auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.preferred_surface() == "hola.notebook",
            "single-surface promotion smoke should retarget the catalog preferred surface to "
            "notebook");
    require(restored_catalog.preferred_notebook_binding_key() == fixture.notebook_binding_key,
            "single-surface promotion smoke should keep notebook as the preferred binding");
    require(restored_catalog.preferred_editor_binding_key().empty(),
            "single-surface promotion smoke should clear the missing editor preference");
    require(restored_catalog.preferred_animation_binding_key().empty(),
            "single-surface promotion smoke should clear the missing animation preference");

    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "single-surface promotion smoke should import the remaining notebook context");
    require(application.notebook_context_host().active_panel_host() ==
                "hola.workbench.panel.startup_restore.notebook",
            "single-surface promotion smoke should keep the startup notebook panel host");
    require(application.editor_command_context_host().current_command_context().empty(),
            "single-surface promotion smoke should not fabricate an editor activation");
    require(application.animation_workspace_context_host().current_animation_context().empty(),
            "single-surface promotion smoke should not fabricate an animation activation");

    require(lifecycle->session().active_surface == "hola.notebook",
            "single-surface promotion smoke should promote the lifecycle active surface to the "
            "only restored business surface");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.app",
            "single-surface promotion smoke should keep the original generic restore-plan "
            "surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.notebook",
            "single-surface promotion smoke should publish the promoted notebook surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "single-surface promotion smoke should publish the promoted active surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "single-surface promotion smoke should publish the notebook activation binding");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key").empty(),
            "single-surface promotion smoke should clear stale editor activation facts");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key").empty(),
            "single-surface promotion smoke should clear stale animation activation facts");

    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "single-surface promotion smoke should sync the project workspace to the promoted "
            "surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_context_activation_updates_lifecycle_surface() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceContextActivationSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for workspace context activation smoke");
        previous_lifecycle.set_active_surface("hola.notebook");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_context_activation_smoke");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceContextActivationSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for workspace context activation smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for workspace context activation smoke");
    require(lifecycle->session().active_surface == "hola.notebook",
            "workspace context activation smoke should start from the restored notebook surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "workspace context activation smoke should publish the restored startup surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "workspace context activation smoke should publish the restored notebook binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                "hola.workbench.panel.startup_restore.notebook",
            "workspace context activation smoke should publish the restored notebook panel host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "preferred",
            "workspace context activation smoke should start with notebook preferred activation "
            "source");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key") ==
                fixture.editor_binding_key,
            "workspace context activation smoke should preserve the restored editor binding");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "preferred",
            "workspace context activation smoke should start with editor preferred activation "
            "source");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key") ==
                fixture.animation_binding_key,
            "workspace context activation smoke should preserve the restored animation binding");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "preferred",
            "workspace context activation smoke should start with animation preferred activation "
            "source");

    const auto initial_project_workspace = lifecycle->workspace_entry("app.project");
    require(initial_project_workspace.has_value() &&
                initial_project_workspace->surface == "hola.notebook",
            "workspace context activation smoke should sync the project workspace to the restored "
            "startup surface");

    require_ok(application.activate_editor_context(
                   fixture.editor_binding_key,
                   "hola.workbench.panel.workspace_context_activation.editor"),
               "workspace context activation smoke should hand editor focus to the runtime panel");
    require(application.editor_command_context_host().current_command_context() ==
                fixture.editor_binding_key,
            "workspace context activation smoke should preserve the active editor binding");
    require(application.editor_command_context_host().active_panel_host() ==
                "hola.workbench.panel.workspace_context_activation.editor",
            "workspace context activation smoke should update the editor panel host");
    require(lifecycle->session().active_surface == "hola.ide",
            "workspace context activation smoke should switch the lifecycle active surface to the "
            "editor");
    require(lifecycle->session().last_action == "workspace.context.activate_editor",
            "workspace context activation smoke should record the editor activation action");
    require(lifecycle->session_fact("crash_context.active_surface") == "hola.ide",
            "workspace context activation smoke should update the crash context for editor focus");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.ide",
            "workspace context activation smoke should publish the editor-focused surface");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key") ==
                fixture.editor_binding_key,
            "workspace context activation smoke should publish the active editor binding");
    require(lifecycle->session_fact("workspace.context.active.editor_panel_host") ==
                "hola.workbench.panel.workspace_context_activation.editor",
            "workspace context activation smoke should publish the active editor panel host");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source") ==
                "interactive",
            "workspace context activation smoke should mark editor activation as interactive");
    const auto editor_project_workspace = lifecycle->workspace_entry("app.project");
    require(editor_project_workspace.has_value() &&
                editor_project_workspace->surface == "hola.ide",
            "workspace context activation smoke should resync the project workspace surface for "
            "editor focus");

    require_ok(application.activate_animation_context(
                   fixture.animation_binding_key,
                   "hola.workbench.panel.workspace_context_activation.animation"),
               "workspace context activation smoke should hand animation focus to the runtime "
               "panel");
    require(application.animation_workspace_context_host().current_animation_context() ==
                fixture.animation_binding_key,
            "workspace context activation smoke should preserve the active animation binding");
    require(application.animation_workspace_context_host().active_panel_host() ==
                "hola.workbench.panel.workspace_context_activation.animation",
            "workspace context activation smoke should update the animation panel host");
    require(lifecycle->session().active_surface == "hola.animation",
            "workspace context activation smoke should switch the lifecycle active surface to the "
            "animation workspace");
    require(lifecycle->session().last_action == "workspace.context.activate_animation",
            "workspace context activation smoke should record the animation activation action");
    require(lifecycle->session_fact("crash_context.active_surface") == "hola.animation",
            "workspace context activation smoke should update the crash context for animation "
            "focus");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.animation",
            "workspace context activation smoke should publish the animation-focused surface");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key") ==
                fixture.animation_binding_key,
            "workspace context activation smoke should publish the active animation binding");
    require(lifecycle->session_fact("workspace.context.active.animation_panel_host") ==
                "hola.workbench.panel.workspace_context_activation.animation",
            "workspace context activation smoke should publish the active animation panel host");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source") ==
                "interactive",
            "workspace context activation smoke should mark animation activation as interactive");
    const auto animation_project_workspace = lifecycle->workspace_entry("app.project");
    require(animation_project_workspace.has_value() &&
                animation_project_workspace->surface == "hola.animation",
            "workspace context activation smoke should resync the project workspace surface for "
            "animation focus");

    require_ok(application.activate_notebook_context(
                   fixture.notebook_binding_key,
                   "hola.workbench.panel.workspace_context_activation.notebook"),
               "workspace context activation smoke should hand notebook focus to the runtime "
               "panel");
    require(application.notebook_context_host().current_notebook_context() ==
                fixture.notebook_binding_key,
            "workspace context activation smoke should preserve the active notebook binding");
    require(application.notebook_context_host().active_panel_host() ==
                "hola.workbench.panel.workspace_context_activation.notebook",
            "workspace context activation smoke should update the notebook panel host");
    require(lifecycle->session().active_surface == "hola.notebook",
            "workspace context activation smoke should switch the lifecycle active surface back "
            "to the notebook");
    require(lifecycle->session().last_action == "workspace.context.activate_notebook",
            "workspace context activation smoke should record the notebook activation action");
    require(lifecycle->session_fact("crash_context.active_surface") == "hola.notebook",
            "workspace context activation smoke should update the crash context for notebook "
            "focus");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "workspace context activation smoke should publish the notebook-focused surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key") ==
                fixture.notebook_binding_key,
            "workspace context activation smoke should publish the active notebook binding");
    require(lifecycle->session_fact("workspace.context.active.notebook_panel_host") ==
                "hola.workbench.panel.workspace_context_activation.notebook",
            "workspace context activation smoke should publish the active notebook panel host");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source") ==
                "interactive",
            "workspace context activation smoke should mark notebook activation as interactive");
    const auto notebook_project_workspace = lifecycle->workspace_entry("app.project");
    require(notebook_project_workspace.has_value() &&
                notebook_project_workspace->surface == "hola.notebook",
            "workspace context activation smoke should resync the project workspace surface for "
            "notebook focus");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_open_project_discards_startup_restore_contexts() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationOpenProjectDiscardRestoreSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for open-project discard smoke");
        previous_lifecycle.set_active_surface("hola.notebook");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_open_project_discard_restore_smoke");
    }

    const auto project_path = runtime_root / "workspace" / "project_switch_open.hola.json";
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationOpenProjectDiscardRestoreSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for open-project discard smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for open-project discard smoke");
    require(application.open_project_result(project_path.string()).ok(),
            "open-project discard smoke should open the replacement project");
    require(application.project()->path() == path::normalize(project_path.string()),
            "open-project discard smoke should switch the application project path");
    require_startup_restore_contexts_cleared(application,
                                            *lifecycle,
                                            fixture,
                                            "open-project discard smoke");
    require(lifecycle->session().active_surface == "hola.notebook",
            "open-project discard smoke should preserve the last active surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "open-project discard smoke should preserve the active surface fact");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "open-project discard smoke should resync the project workspace on the preserved "
            "surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_new_project_discards_startup_restore_contexts() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationNewProjectDiscardRestoreSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for new-project discard smoke");
        previous_lifecycle.set_active_surface("hola.notebook");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_new_project_discard_restore_smoke");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationNewProjectDiscardRestoreSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for new-project discard smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for new-project discard smoke");
    require(application.new_project(),
            "new-project discard smoke should create a replacement project");
    require(application.project()->path().empty(),
            "new-project discard smoke should keep the new project unsaved");
    require_startup_restore_contexts_cleared(application,
                                            *lifecycle,
                                            fixture,
                                            "new-project discard smoke");
    require(lifecycle->session().active_surface == "hola.notebook",
            "new-project discard smoke should preserve the last active surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.notebook",
            "new-project discard smoke should preserve the active surface fact");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.notebook",
            "new-project discard smoke should resync the project workspace on the preserved "
            "surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_suppresses_recovery_snapshots() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto animation_primary_path =
        runtime_root / "workspace" / "animation_suppress_recovery.anim.json";
    const auto animation_recovery_path =
        runtime_root / "workspace" / "autosave" / "animation_suppress_recovery.autosave.anim.json";
    const auto notebook_primary_path =
        runtime_root / "workspace" / "notes_suppress_recovery.hnb.json";
    const auto editor_primary_path =
        runtime_root / "workspace" / "script_suppress_recovery.lua";
    std::filesystem::create_directories(editor_primary_path.parent_path());
    std::filesystem::create_directories(animation_recovery_path.parent_path());

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceSuppressRecoverySmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for suppress recovery workspace smoke");
        previous_lifecycle.set_active_surface("hola.app");

        animation::AnimationDocument primary_document("Application Suppress Recovery Primary");
        seed_primary_animation_document(primary_document);
        require_ok(primary_document.save_to_json(animation_primary_path.string()),
                   "save suppress recovery primary animation document");

        animation::AnimationDocument recovery_document("Application Suppress Recovery Recovery");
        seed_recovery_animation_document(recovery_document);
        require_ok(recovery_document.save_to_json(animation_recovery_path.string()),
                   "save suppress recovery animation recovery document");

        animation::AnimationProductionSession animation_session(&recovery_document, &previous_lifecycle);
        animation::AnimationWorkspaceBindingContext animation_context;
        animation_context.binding_key = "animation.document.application_suppress_recovery_smoke";
        animation_context.surface = "hola.animation";
        animation_context.kind = "animation_document";
        animation_context.primary_path = animation_primary_path.string();
        animation_context.recovery_path = animation_recovery_path.string();
        animation_context.display_name = "Application Suppress Recovery Animation Smoke";
        animation_context.modified = true;
        animation_context.restore_on_launch = true;
        require_ok(animation_session.sync_workspace_entry(animation_context),
                   "previous lifecycle should persist the suppress recovery animation workspace");

        notebook::KernelInfo kernel;
        kernel.type = notebook::KernelType::Python;
        kernel.name = "SuppressRecoveryKernel";
        kernel.version = "1.0";
        kernel.display_name = "Suppress Recovery Kernel";
        kernel.language = "python";

        notebook::NotebookSession notebook_session(kernel, notebook_primary_path.string());
        seed_primary_notebook(notebook_session, notebook_primary_path);
        seed_restorable_notebook(notebook_session);

        notebook::NotebookSessionBridge notebook_bridge(&notebook_session, &previous_lifecycle);
        require_ok(
            notebook_bridge.sync_workspace_entry("notebook.session.application_suppress_recovery_smoke",
                                                 "hola.notebook"),
            "previous lifecycle should persist the suppress recovery notebook workspace");

        ide::Editor editor(ide::DocumentType::Script, editor_primary_path.string());
        seed_restorable_editor(editor, editor_primary_path);

        ide::EditorSessionBridge bridge(&editor, &previous_lifecycle);
        require_ok(
            bridge.sync_workspace_entry("ide.editor.application_suppress_recovery_smoke",
                                        "hola.ide"),
            "previous lifecycle should persist the suppress recovery editor workspace");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceSuppressRecoverySmoke";
    config.headless = true;
    config.safe_mode = true;
    config.suppress_recovery = true;

    require(application.init(config),
            "application init should succeed for suppress recovery workspace smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for suppress recovery workspace smoke");
    require(lifecycle->session_fact("launch.suppress_recovery") == "true",
            "application launch should preserve suppress_recovery in lifecycle facts");
    require(lifecycle->session_fact("workspace.restore.policy.allow_recovery") == "false",
            "workspace restore policy should disable recovery candidates when suppress_recovery is set");

    auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.animations().size() == 1,
            "application should still restore one animation workspace when suppressing recovery");
    require(restored_catalog.notebooks().size() == 1,
            "application should still restore one notebook workspace when suppressing recovery");
    require(restored_catalog.editors().size() == 1,
            "application should still restore one editor workspace when suppressing recovery");

    auto& restored_animation = restored_catalog.animations().front();
    require(!restored_animation.restored_from_recovery,
            "application should restore the primary animation snapshot when recovery is suppressed");
    require(restored_animation.session != nullptr,
            "suppressed recovery animation restore should keep a live production session");
    require(restored_animation.session->snapshot().last_recovered == 0,
            "suppressed recovery animation restore should not carry recovery bindings");
    require(restored_animation.document != nullptr,
            "suppressed recovery animation restore should keep a live animation document");
    require(restored_animation.document->governance_report().last_recovered_binding_count == 0,
            "suppressed recovery animation restore should expose the primary animation governance");

    auto& restored_notebook = restored_catalog.notebooks().front();
    require(!restored_notebook.restored_from_recovery,
            "application should restore the primary notebook snapshot when recovery is suppressed");
    require(restored_notebook.session.title() == "Application Notebook Restore Primary",
            "suppressed recovery notebook restore should keep the primary notebook title");
    require(restored_notebook.session.cell_count() == 2,
            "suppressed recovery notebook restore should keep the primary notebook cells");
    require(restored_notebook.session.recovery_records().empty(),
            "suppressed recovery notebook restore should not keep recovery records");

    auto& restored_editor = restored_catalog.editors().front();
    require(!restored_editor.restored_from_recovery,
            "application should restore the primary editor snapshot when recovery is suppressed");
    require(restored_editor.editor.document().language() == "lua",
            "suppressed recovery editor restore should preserve the primary editor language");
    require(restored_editor.editor.document().line_count() == 2,
            "suppressed recovery editor restore should keep the primary editor content");
    require(restored_editor.editor.selection_count() == 0,
            "suppressed recovery editor restore should not keep recovery selections");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_restores_transport_state_from_previous_session() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "transport_restore.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    const Rational expected_playhead(37, 1);
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationTransportRestoreSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for transport restore smoke");
        previous_lifecycle.bind_project(StableId::generate(),
                                        "Transport Restore Project",
                                        project_path.string(),
                                        false);
        previous_lifecycle.note_project_saved(project_path.string());
        previous_lifecycle.set_active_surface("hola.workbench");
        previous_lifecycle.set_playback_state(expected_playhead, true);
        require(previous_lifecycle.begin_shutdown(
                    core::ExitKind::Clean,
                    "application_transport_restore_smoke.shutdown").ok(),
                "previous lifecycle shutdown should begin for transport restore smoke");
        require(previous_lifecycle.finish_shutdown().ok(),
                "previous lifecycle shutdown should finish for transport restore smoke");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationTransportRestoreSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for transport restore smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for transport restore smoke");
    require(application.project()->path() == normalized_project_path,
            "transport restore smoke should reopen the previous project");
    require(application.playhead() == expected_playhead,
            "transport restore smoke should restore the previous playhead");
    require(application.is_playing(),
            "transport restore smoke should restore the previous playback state");
    require(lifecycle->session().playhead == expected_playhead,
            "transport restore smoke should keep the lifecycle playhead in sync");
    require(lifecycle->session().was_playing,
            "transport restore smoke should keep the lifecycle playback flag in sync");
    require(lifecycle->session_fact("crash_context.playing") == "true",
            "transport restore smoke should publish the restored playback state to crash facts");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_explicit_project_defers_workspace_restore() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    const auto project_path = runtime_root / "projects" / "explicit_startup_project.hola";
    const std::string normalized_project_path = path::normalize(project_path.string());
    std::filesystem::create_directories(project_path.parent_path());
    std::ofstream(project_path) << "{}";

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationExplicitProjectWorkspaceRestoreSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for explicit project restore smoke");
        previous_lifecycle.set_active_surface("hola.notebook");
        previous_lifecycle.set_playback_state(Rational(19, 1), true);
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_explicit_project_workspace_restore_smoke");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationExplicitProjectWorkspaceRestoreSmoke";
    config.project_path = project_path.string();
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for explicit project restore smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for explicit project restore smoke");
    require(application.project()->path() == normalized_project_path,
            "application should open the explicit startup project path");
    require(lifecycle->session_fact("launch.startup_path") == normalized_project_path,
            "explicit startup project should publish the opened startup path");
    require(lifecycle->session_fact("launch.use_recovery") == "false",
            "explicit startup project should not report recovery usage");
    require(lifecycle->session_fact("launch.opened_existing_project") == "true",
            "explicit startup project should report that the requested project opened");
    require(lifecycle->session_fact("launch.used_recovery_autosave") == "false",
            "explicit startup project should not report a recovery autosave success");
    require(lifecycle->session_fact("recovery.restore_mode") == "project",
            "explicit startup project should publish project restore_mode");
    require(lifecycle->session_fact("launch.completed") == "true",
            "explicit startup project should mark launch completion");
    require(lifecycle->session_fact("launch.failed") == "false",
            "explicit startup project should clear any failed-launch fact");
    require(lifecycle->session_fact("launch.failure_detail").empty(),
            "explicit startup project should clear any failed-launch detail");
    require(application.playhead() == Rational(0),
            "explicit startup project should reset the playhead instead of reusing the previous "
            "session transport state");
    require(!application.is_playing(),
            "explicit startup project should reset playback instead of reusing the previous "
            "session transport state");
    require(lifecycle->session().playhead == Rational(0),
            "explicit startup project should clear the lifecycle playhead");
    require(!lifecycle->session().was_playing,
            "explicit startup project should clear the lifecycle playback flag");
    require(lifecycle->session_fact("workspace.restore.policy.restore_previous_session") == "false",
            "explicit startup project should disable automatic workspace restore");
    require(lifecycle->session_fact("workspace.restore.policy.explicit_project_requested") == "true",
            "explicit startup project should mark the workspace restore policy");
    require(lifecycle->session_fact("workspace.restore.skipped_count") == "3",
            "explicit startup project should defer all restored workspace entries");
    require(lifecycle->session_fact("workspace.restore.issue_count") == "3",
            "explicit startup project should publish deferred workspace issues");
    require(lifecycle->session_fact("workspace.restore.entries." + fixture.animation_binding_key +
                                        ".last_recovered")
                .empty(),
            "explicit startup project should not publish restored animation entry facts");
    require(lifecycle->session_fact("workspace.restore.entries." + fixture.notebook_binding_key +
                                        ".title")
                .empty(),
            "explicit startup project should not publish restored notebook entry facts");
    require(lifecycle->session_fact("workspace.restore.entries." + fixture.editor_binding_key +
                                        ".document_type")
                .empty(),
            "explicit startup project should not publish restored editor entry facts");

    const auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.animations().empty(),
            "explicit startup project should not import restored animations");
    require(restored_catalog.notebooks().empty(),
            "explicit startup project should not import restored notebooks");
    require(restored_catalog.editors().empty(),
            "explicit startup project should not import restored editors");
    require(restored_catalog.issues().size() == 3,
            "explicit startup project should expose one deferred issue per workspace entry");

    const auto* animation_issue = find_restore_issue(restored_catalog, fixture.animation_binding_key);
    require(animation_issue != nullptr &&
                animation_issue->reason == "workspace restore deferred for explicit startup project" &&
                animation_issue->skipped,
            "explicit startup project should expose the deferred animation restore issue");
    const auto* notebook_issue = find_restore_issue(restored_catalog, fixture.notebook_binding_key);
    require(notebook_issue != nullptr &&
                notebook_issue->reason == "workspace restore deferred for explicit startup project" &&
                notebook_issue->skipped,
            "explicit startup project should expose the deferred notebook restore issue");
    const auto* editor_issue = find_restore_issue(restored_catalog, fixture.editor_binding_key);
    require(editor_issue != nullptr &&
                editor_issue->reason == "workspace restore deferred for explicit startup project" &&
                editor_issue->skipped,
            "explicit startup project should expose the deferred editor restore issue");

    require(lifecycle->workspace_entry(fixture.animation_binding_key).has_value(),
            "explicit startup project should keep deferred animation workspace entries");
    require(lifecycle->workspace_entry(fixture.notebook_binding_key).has_value(),
            "explicit startup project should keep deferred notebook workspace entries");
    require(lifecycle->workspace_entry(fixture.editor_binding_key).has_value(),
            "explicit startup project should keep deferred editor workspace entries");
    require(application.notebook_context_host().current_notebook_context().empty(),
            "explicit startup project should not keep a stale notebook activation");
    require(application.editor_command_context_host().current_command_context().empty(),
            "explicit startup project should not keep a stale editor activation");
    require(application.animation_workspace_context_host().current_animation_context().empty(),
            "explicit startup project should not keep a stale animation activation");
    require(lifecycle->session().active_surface == "hola.workbench",
            "explicit startup project should fall back to the default shell surface when no "
            "workspace contexts are restored");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.notebook",
            "explicit startup project should keep the original restore-plan surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.workbench",
            "explicit startup project should publish the default shell preferred surface when no "
            "workspace contexts are restored");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "explicit startup project should publish the default shell active surface when no "
            "workspace contexts are restored");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key").empty(),
            "explicit startup project should clear stale notebook activation facts");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key").empty(),
            "explicit startup project should clear stale editor activation facts");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key").empty(),
            "explicit startup project should clear stale animation activation facts");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.workbench",
            "explicit startup project should sync the project workspace to the default shell "
            "surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_disabled_previous_session_clears_workspace_restore_entries() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationRestorePreviousSessionDisabledSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for disabled previous-session smoke");
        previous_lifecycle.set_active_surface("hola.animation");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_restore_previous_session_disabled_smoke");
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationRestorePreviousSessionDisabledSmoke";
    config.restore_previous_session = false;
    config.restore_previous_session_overridden = true;
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed when previous-session restore is disabled");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available when previous-session restore is disabled");
    require(lifecycle->session_fact("launch.restore_previous_session") == "false",
            "disabled previous-session restore should propagate into launch facts");
    require(lifecycle->session_fact("workspace.restore.policy.restore_previous_session") == "false",
            "disabled previous-session restore should disable workspace restore");
    require(lifecycle->session_fact("workspace.restore.policy.explicit_project_requested") == "false",
            "disabled previous-session restore should not behave like an explicit startup project");
    require(lifecycle->session_fact("workspace.restore.skipped_count") == "3",
            "disabled previous-session restore should skip each restorable workspace entry");
    require(lifecycle->session_fact("workspace.restore.issue_count") == "3",
            "disabled previous-session restore should publish one issue per skipped entry");
    require(lifecycle->session_fact("recovery.restore_mode") == "new_session",
            "disabled previous-session restore should fall back to a new session launch");

    const auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.animations().empty(),
            "disabled previous-session restore should not import restored animations");
    require(restored_catalog.notebooks().empty(),
            "disabled previous-session restore should not import restored notebooks");
    require(restored_catalog.editors().empty(),
            "disabled previous-session restore should not import restored editors");
    require(restored_catalog.issues().size() == 3,
            "disabled previous-session restore should expose one skipped issue per workspace entry");

    const auto* animation_issue = find_restore_issue(restored_catalog, fixture.animation_binding_key);
    require(animation_issue != nullptr &&
                animation_issue->reason == "workspace restore disabled by policy" &&
                animation_issue->skipped,
            "disabled previous-session restore should expose the skipped animation issue");
    const auto* notebook_issue = find_restore_issue(restored_catalog, fixture.notebook_binding_key);
    require(notebook_issue != nullptr &&
                notebook_issue->reason == "workspace restore disabled by policy" &&
                notebook_issue->skipped,
            "disabled previous-session restore should expose the skipped notebook issue");
    const auto* editor_issue = find_restore_issue(restored_catalog, fixture.editor_binding_key);
    require(editor_issue != nullptr &&
                editor_issue->reason == "workspace restore disabled by policy" &&
                editor_issue->skipped,
            "disabled previous-session restore should expose the skipped editor issue");

    require(!lifecycle->workspace_entry(fixture.animation_binding_key).has_value(),
            "disabled previous-session restore should remove deferred animation entries");
    require(!lifecycle->workspace_entry(fixture.notebook_binding_key).has_value(),
            "disabled previous-session restore should remove deferred notebook entries");
    require(!lifecycle->workspace_entry(fixture.editor_binding_key).has_value(),
            "disabled previous-session restore should remove deferred editor entries");
    require(lifecycle->workspace_entries_for_module("animation").empty(),
            "disabled previous-session restore should leave no animation workspace entries");
    require(lifecycle->workspace_entries_for_module("notebook").empty(),
            "disabled previous-session restore should leave no notebook workspace entries");
    require(lifecycle->workspace_entries_for_module("ide").empty(),
            "disabled previous-session restore should leave no editor workspace entries");
    require(application.notebook_context_host().current_notebook_context().empty(),
            "disabled previous-session restore should not keep a stale notebook activation");
    require(application.editor_command_context_host().current_command_context().empty(),
            "disabled previous-session restore should not keep a stale editor activation");
    require(application.animation_workspace_context_host().current_animation_context().empty(),
            "disabled previous-session restore should not keep a stale animation activation");
    require(lifecycle->session().active_surface == "hola.workbench",
            "disabled previous-session restore should fall back to the default shell surface "
            "when no workspace contexts are restored");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.animation",
            "disabled previous-session restore should keep the original restore-plan surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.workbench",
            "disabled previous-session restore should publish the default shell preferred "
            "surface when no workspace contexts are restored");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "disabled previous-session restore should publish the default shell active surface "
            "when no workspace contexts are restored");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key").empty(),
            "disabled previous-session restore should clear stale notebook activation facts");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key").empty(),
            "disabled previous-session restore should clear stale editor activation facts");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key").empty(),
            "disabled previous-session restore should clear stale animation activation facts");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.workbench",
            "disabled previous-session restore should sync the project workspace to the default "
            "shell surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_missing_sources_fall_back_to_default_shell() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name = "ApplicationWorkspaceRestoreMissingSourcesSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for missing-source workspace restore smoke");
        previous_lifecycle.set_active_surface("hola.animation");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_missing_sources_smoke");
        remove_workspace_restore_sources(previous_lifecycle, fixture);
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestoreMissingSourcesSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for missing-source workspace restore smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for missing-source workspace restore smoke");
    require(lifecycle->session_fact("workspace.restore.skipped_count") == "0",
            "missing-source workspace restore smoke should not skip enabled restore entries");
    require(lifecycle->session_fact("workspace.restore.failed_count") == "3",
            "missing-source workspace restore smoke should fail all three stale restore entries");
    require(lifecycle->session_fact("workspace.restore.removed_stale_count") == "3",
            "missing-source workspace restore smoke should prune all stale restore entries");
    require(lifecycle->session_fact("workspace.restore.issue_count") == "3",
            "missing-source workspace restore smoke should publish one issue per stale entry");

    const auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.animations().empty(),
            "missing-source workspace restore smoke should not import stale animations");
    require(restored_catalog.notebooks().empty(),
            "missing-source workspace restore smoke should not import stale notebooks");
    require(restored_catalog.editors().empty(),
            "missing-source workspace restore smoke should not import stale editors");
    require(restored_catalog.issues().size() == 3,
            "missing-source workspace restore smoke should expose one issue per stale entry");
    require(restored_catalog.preferred_surface() == "hola.workbench",
            "missing-source workspace restore smoke should fall back to the default shell surface");
    require(restored_catalog.preferred_notebook_binding_key().empty(),
            "missing-source workspace restore smoke should clear stale notebook preference");
    require(restored_catalog.preferred_editor_binding_key().empty(),
            "missing-source workspace restore smoke should clear stale editor preference");
    require(restored_catalog.preferred_animation_binding_key().empty(),
            "missing-source workspace restore smoke should clear stale animation preference");

    const auto* animation_issue = find_restore_issue(restored_catalog, fixture.animation_binding_key);
    require(animation_issue != nullptr &&
                animation_issue->reason == "no restore source exists on disk" &&
                !animation_issue->skipped,
            "missing-source workspace restore smoke should expose the stale animation issue");
    const auto* notebook_issue = find_restore_issue(restored_catalog, fixture.notebook_binding_key);
    require(notebook_issue != nullptr &&
                notebook_issue->reason == "no restore source exists on disk" &&
                !notebook_issue->skipped,
            "missing-source workspace restore smoke should expose the stale notebook issue");
    const auto* editor_issue = find_restore_issue(restored_catalog, fixture.editor_binding_key);
    require(editor_issue != nullptr &&
                editor_issue->reason == "no restore source exists on disk" &&
                !editor_issue->skipped,
            "missing-source workspace restore smoke should expose the stale editor issue");

    require(!lifecycle->workspace_entry(fixture.animation_binding_key).has_value(),
            "missing-source workspace restore smoke should prune the stale animation entry");
    require(!lifecycle->workspace_entry(fixture.notebook_binding_key).has_value(),
            "missing-source workspace restore smoke should prune the stale notebook entry");
    require(!lifecycle->workspace_entry(fixture.editor_binding_key).has_value(),
            "missing-source workspace restore smoke should prune the stale editor entry");
    require(lifecycle->session().active_surface == "hola.workbench",
            "missing-source workspace restore smoke should fall back to the default shell surface");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.animation",
            "missing-source workspace restore smoke should keep the original restore-plan surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.workbench",
            "missing-source workspace restore smoke should publish the default shell preferred "
            "surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "missing-source workspace restore smoke should publish the default shell active "
            "surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key").empty(),
            "missing-source workspace restore smoke should clear stale notebook activation facts");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source").empty(),
            "missing-source workspace restore smoke should clear stale notebook activation-source "
            "facts");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key").empty(),
            "missing-source workspace restore smoke should clear stale editor activation facts");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source").empty(),
            "missing-source workspace restore smoke should clear stale editor activation-source "
            "facts");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key").empty(),
            "missing-source workspace restore smoke should clear stale animation activation facts");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source").empty(),
            "missing-source workspace restore smoke should clear stale animation "
            "activation-source facts");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.workbench",
            "missing-source workspace restore smoke should sync the project workspace to the "
            "default shell surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

void assert_application_workspace_restore_missing_sources_from_generic_shell_preserves_plan_surface() {
    const auto runtime_root = make_runtime_root();
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    ApplicationWorkspaceRestoreFixture fixture;
    {
        core::LifecycleKernel previous_lifecycle;
        core::LaunchRequest request;
        request.application_name =
            "ApplicationWorkspaceRestoreMissingSourcesGenericShellSmokePrevious";

        require(previous_lifecycle.begin_launch(request).ok(),
                "previous lifecycle launch should succeed for generic-shell stale-source smoke");
        previous_lifecycle.set_active_surface("hola.app");
        fixture = seed_application_workspace_restore_fixture(
            previous_lifecycle,
            runtime_root,
            "application_workspace_restore_missing_sources_generic_shell_smoke");
        remove_workspace_restore_sources(previous_lifecycle, fixture);
    }

    auto& application = Application::instance();

    AppConfig config;
    config.title = "ApplicationWorkspaceRestoreMissingSourcesGenericShellSmoke";
    config.headless = true;
    config.safe_mode = true;

    require(application.init(config),
            "application init should succeed for generic-shell stale-source smoke");

    const core::LifecycleKernel* lifecycle = application.lifecycle();
    require(lifecycle != nullptr,
            "application lifecycle should be available for generic-shell stale-source smoke");

    const auto& restored_catalog = application.workspace_restore();
    require(restored_catalog.preferred_surface() == "hola.workbench",
            "generic-shell stale-source smoke should fall back to the default shell surface");
    require(restored_catalog.notebooks().empty(),
            "generic-shell stale-source smoke should not import stale notebooks");
    require(restored_catalog.editors().empty(),
            "generic-shell stale-source smoke should not import stale editors");
    require(restored_catalog.animations().empty(),
            "generic-shell stale-source smoke should not import stale animations");
    require(restored_catalog.issues().size() == 3,
            "generic-shell stale-source smoke should expose one issue per stale entry");

    require(lifecycle->session().active_surface == "hola.workbench",
            "generic-shell stale-source smoke should fall back to the default shell surface");
    require(lifecycle->session_fact("workspace.restore.plan.surface") == "hola.app",
            "generic-shell stale-source smoke should keep the original generic restore-plan "
            "surface");
    require(lifecycle->session_fact("workspace.restore.preferred.surface") == "hola.workbench",
            "generic-shell stale-source smoke should publish the default shell preferred surface");
    require(lifecycle->session_fact("workspace.context.active.surface") == "hola.workbench",
            "generic-shell stale-source smoke should publish the default shell active surface");
    require(lifecycle->session_fact("workspace.context.active.notebook_binding_key").empty(),
            "generic-shell stale-source smoke should clear stale notebook activation facts");
    require(lifecycle->session_fact("workspace.context.active.notebook_activation_source").empty(),
            "generic-shell stale-source smoke should clear stale notebook activation-source "
            "facts");
    require(lifecycle->session_fact("workspace.context.active.editor_binding_key").empty(),
            "generic-shell stale-source smoke should clear stale editor activation facts");
    require(lifecycle->session_fact("workspace.context.active.editor_activation_source").empty(),
            "generic-shell stale-source smoke should clear stale editor activation-source facts");
    require(lifecycle->session_fact("workspace.context.active.animation_binding_key").empty(),
            "generic-shell stale-source smoke should clear stale animation activation facts");
    require(lifecycle->session_fact("workspace.context.active.animation_activation_source").empty(),
            "generic-shell stale-source smoke should clear stale animation activation-source "
            "facts");
    const auto project_workspace = lifecycle->workspace_entry("app.project");
    require(project_workspace.has_value() && project_workspace->surface == "hola.workbench",
            "generic-shell stale-source smoke should sync the project workspace to the default "
            "shell surface");

    application.shutdown();
    std::filesystem::remove_all(runtime_root);
}

} // namespace

int main() {
    assert_application_launch_smoke();
    assert_application_plugin_catalog_surfaces_scanned_entries();
    assert_application_failed_init_shutdowns_runtime_services();
    assert_session_runtime_resolves_final_launch_facts();
    assert_session_runtime_skips_missing_recovery_after_clean_shutdown();
    assert_session_runtime_surfaces_pending_crash_reports();
    assert_session_runtime_recovers_service_registry_snapshot_metadata();
    assert_session_runtime_rehydrates_service_registry_entries();
    assert_application_recovered_default_service_metadata_survives_live_launch();
    assert_session_runtime_tolerates_invalid_service_registry_snapshot();
    assert_forwarded_launch_facts_follow_final_observed_outcome();
    assert_forwarded_launch_facts_follow_final_successful_open();
    assert_forwarded_launch_incompatible_semantics_records_terminal_rejection();
    assert_forwarded_launch_incompatible_headless_semantics_records_terminal_rejection();
    assert_forwarded_launch_same_project_records_noop_acceptance();
    assert_forwarded_launch_same_dirty_project_still_records_noop_acceptance();
    assert_forwarded_launch_same_project_queues_foreground_activation_when_available();
    assert_forwarded_launch_rejects_dirty_primary_project();
    assert_forwarded_launch_without_project_path_records_terminal_rejection();
    assert_forwarded_launch_without_project_path_queues_foreground_activation_when_available();
    assert_application_recovers_pending_forwarded_activation_request_after_unclean_restart();
    assert_application_run_until_idle_processes_queued_foreground_activation();
    assert_application_run_until_idle_processes_recovered_pending_foreground_activation();
    assert_application_clean_shutdown_preserves_pending_foreground_activation();
    assert_application_run_until_idle_processes_same_project_foreground_activation();
    assert_application_run_until_idle_replays_active_workspace_context_for_forwarded_activation();
    assert_application_run_until_idle_resolves_forwarded_activation_restore_target_from_generic_surface();
    assert_application_run_until_idle_resolves_forwarded_editor_activation_restore_target_from_generic_surface();
    assert_application_run_until_idle_resolves_forwarded_animation_activation_restore_target_from_generic_surface();
    assert_forwarded_launch_batch_uses_latest_terminal_facts();
    assert_forwarded_launch_batch_latest_pending_foreground_activation_wins();
    assert_forwarded_launch_batch_latest_rejection_clears_earlier_pending_foreground_activation();
    assert_forwarded_launch_batch_refreshes_latest_request_metadata();
    assert_forwarded_launch_batch_clears_stale_request_metadata_on_empty_latest_path();
    assert_forwarded_launch_batch_latest_open_after_no_project_rejection_records_terminal_acceptance();
    assert_forwarded_launch_batch_latest_open_after_open_records_terminal_acceptance();
    assert_forwarded_launch_batch_latest_same_project_records_noop_acceptance();
    assert_forwarded_launch_batch_latest_empty_path_after_same_project_noop_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_open_after_same_project_noop_records_terminal_acceptance();
    assert_forwarded_launch_batch_latest_same_dirty_project_records_noop_acceptance();
    assert_forwarded_launch_batch_latest_empty_path_after_same_dirty_project_noop_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_dirty_project_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_open_after_dirty_project_rejection_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_empty_path_after_dirty_project_rejection_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_incompatible_semantics_after_dirty_project_rejection_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_incompatible_headless_after_dirty_project_rejection_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_open_failure_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_incompatible_semantics_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_incompatible_semantics_same_project_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_same_project_after_incompatible_semantics_records_terminal_acceptance();
    assert_forwarded_launch_batch_latest_incompatible_headless_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_incompatible_headless_same_project_records_terminal_rejection();
    assert_forwarded_launch_batch_latest_same_project_after_incompatible_headless_records_terminal_acceptance();
    assert_forwarded_launch_batch_latest_incompatible_semantics_clears_stale_project_path();
    assert_forwarded_launch_batch_latest_incompatible_headless_clears_stale_project_path();
    assert_application_launch_fallback_project_clears_recovery_facts();
    assert_application_launch_recovery_autosave_commits_final_launch_facts();
    assert_application_exposes_restored_workspace_catalog();
    assert_application_main_loop_writes_periodic_session_checkpoint();
    assert_application_main_loop_refreshes_runtime_service_heartbeats();
    assert_application_run_until_idle_processes_forwarded_launches_without_manual_reentry();
    assert_application_workspace_restore_exposes_preferred_activation_targets();
    assert_application_workspace_restore_prefers_persisted_active_context_targets();
    assert_application_workspace_restore_ignores_persisted_surface_fact_on_startup();
    assert_application_workspace_restore_falls_back_from_missing_requested_surface();
    assert_application_workspace_restore_surface_fallback_preserves_persisted_targets();
    assert_application_workspace_restore_promotes_single_restored_surface_from_generic_shell();
    assert_application_workspace_context_activation_updates_lifecycle_surface();
    assert_application_open_project_discards_startup_restore_contexts();
    assert_application_new_project_discards_startup_restore_contexts();
    assert_application_workspace_restore_suppresses_recovery_snapshots();
    assert_application_restores_transport_state_from_previous_session();
    assert_application_explicit_project_defers_workspace_restore();
    assert_application_disabled_previous_session_clears_workspace_restore_entries();
    assert_application_workspace_restore_missing_sources_fall_back_to_default_shell();
    assert_application_workspace_restore_missing_sources_from_generic_shell_preserves_plan_surface();
    return 0;
}
