#include "hola/security/runtime_policy.h"

#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <sstream>

namespace hola::security {

namespace {

std::vector<std::string> default_allowed_paths(const core::RuntimePaths& paths) {
    std::vector<std::string> allowed_paths;
    allowed_paths.reserve(7);
    allowed_paths.push_back(path::normalize(paths.runtime_root));
    allowed_paths.push_back(path::normalize(paths.config_dir));
    allowed_paths.push_back(path::normalize(paths.state_dir));
    allowed_paths.push_back(path::normalize(paths.cache_dir));
    allowed_paths.push_back(path::normalize(paths.recovery_dir));
    allowed_paths.push_back(path::normalize(paths.executable_dir));
    allowed_paths.push_back(path::normalize(paths.working_dir));
    return allowed_paths;
}

std::string join_csv(const std::vector<std::string>& values) {
    std::ostringstream stream;
    for (size_t index = 0; index < values.size(); ++index) {
        if (index > 0) {
            stream << ",";
        }
        stream << values[index];
    }
    return stream.str();
}

} // namespace

Result<void> RuntimePolicy::initialize(const core::RuntimePaths& paths, bool safe_mode, bool headless) {
    shutdown();

    safe_mode_ = safe_mode;
    headless_ = headless;

    const auto base_paths = default_allowed_paths(paths);

    RuntimeSecurityContext main_context;
    main_context.name = "hola.runtime.main";
    main_context.permissions = Permission::FileRead |
                               Permission::FileWrite |
                               Permission::SystemInfo |
                               Permission::GPUAccess |
                               Permission::PluginLoad;
    if (!headless) {
        main_context.permissions |= Permission::ClipboardAccess;
    }
    main_context.allowed_paths = base_paths;
    contexts_.push_back(main_context);

    RuntimeSecurityContext render_context;
    render_context.name = "hola.runtime.render";
    render_context.permissions = Permission::FileRead |
                                 Permission::SystemInfo |
                                 Permission::GPUAccess;
    render_context.allowed_paths = base_paths;
    contexts_.push_back(render_context);

    RuntimeSecurityContext media_context;
    media_context.name = "hola.runtime.media";
    media_context.permissions = Permission::FileRead |
                                Permission::FileWrite |
                                Permission::SystemInfo;
    media_context.allowed_paths = base_paths;
    contexts_.push_back(media_context);

    RuntimeSecurityContext plugin_context;
    plugin_context.name = "hola.runtime.plugins";
    plugin_context.permissions = Permission::FileRead |
                                 Permission::SystemInfo;
    if (!safe_mode) {
        plugin_context.permissions |= Permission::PluginLoad;
    }
    plugin_context.allowed_paths = base_paths;
    contexts_.push_back(plugin_context);

    for (const auto& context : contexts_) {
        register_context(context);
    }

    initialized_ = true;
    return {};
}

void RuntimePolicy::shutdown() {
    auto& security = SecurityManager::instance();
    for (const auto& context : contexts_) {
        security.remove_context(context.name);
    }
    contexts_.clear();
    initialized_ = false;
    safe_mode_ = false;
    headless_ = false;
}

std::string RuntimePolicy::summary() const {
    std::ostringstream stream;
    stream << "contexts=" << contexts_.size()
           << ", safe_mode=" << (safe_mode_ ? "true" : "false")
           << ", headless=" << (headless_ ? "true" : "false");
    return stream.str();
}

RuntimePolicySnapshot RuntimePolicy::snapshot() const {
    RuntimePolicySnapshot snapshot;
    snapshot.initialized = initialized_;
    snapshot.safe_mode = safe_mode_;
    snapshot.headless = headless_;
    snapshot.context_count = static_cast<i32>(contexts_.size());
    snapshot.summary = summary();
    snapshot.context_names.reserve(contexts_.size());
    for (const auto& context : contexts_) {
        snapshot.context_names.push_back(context.name);
        snapshot.allowed_paths.insert(snapshot.allowed_paths.end(),
                                      context.allowed_paths.begin(),
                                      context.allowed_paths.end());
    }
    std::sort(snapshot.allowed_paths.begin(), snapshot.allowed_paths.end());
    snapshot.allowed_paths.erase(
        std::unique(snapshot.allowed_paths.begin(), snapshot.allowed_paths.end()),
        snapshot.allowed_paths.end());
    return snapshot;
}

std::string RuntimePolicySnapshot::context_names_csv() const {
    return join_csv(context_names);
}

std::string RuntimePolicySnapshot::to_json() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("initialized", initialized);
    writer.write("safe_mode", safe_mode);
    writer.write("headless", headless);
    writer.write("context_count", static_cast<i64>(context_count));
    writer.write("summary", summary);
    writer.key("context_names");
    writer.begin_array();
    for (const auto& name : context_names) {
        writer.value_string(name);
    }
    writer.end_array();
    writer.key("allowed_paths");
    writer.begin_array();
    for (const auto& allowed_path : allowed_paths) {
        writer.value_string(allowed_path);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

void RuntimePolicy::register_context(const RuntimeSecurityContext& context) {
    auto& security = SecurityManager::instance();
    auto& created = security.create_context(context.name, context.permissions);
    for (const auto& allowed_path : context.allowed_paths) {
        created.add_allowed_path(allowed_path);
    }
}

} // namespace hola::security
