// hola/ofx/ofx_host.cpp
#include "hola/ofx/ofx_host.h"
#include "hola/core/logger.h"
#include <filesystem>
#include <cstring>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

namespace hola {

// ---- OFX C ABI types ----

typedef struct OfxPlugin {
    const char*  pluginApi;
    int          apiVersion;
    const char*  pluginIdentifier;
    unsigned int pluginVersionMajor;
    unsigned int pluginVersionMinor;
    void  (*setHost)(void* host);
    int   (*mainEntry)(const char* action, const void* handle,
                       void* inArgs, void* outArgs);
} OfxPlugin;

using OfxGetNumberOfPluginsFn = int (*)();
using OfxGetPluginFn          = OfxPlugin* (*)(int index);

// OFX status codes
static constexpr int kOfxStatOK    = 0;
static constexpr int kOfxStatFailed = 1;

// OFX action strings
static constexpr const char* kOfxActionLoad                          = "OfxActionLoad";
static constexpr const char* kOfxActionUnload                        = "OfxActionUnload";
static constexpr const char* kOfxActionDescribe                      = "OfxActionDescribe";
static constexpr const char* kOfxActionCreateInstance                = "OfxActionCreateInstance";
static constexpr const char* kOfxActionDestroyInstance               = "OfxActionDestroyInstance";
static constexpr const char* kOfxImageEffectActionDescribeInContext  = "OfxImageEffectActionDescribeInContext";
static constexpr const char* kOfxImageEffectActionRender             = "OfxImageEffectActionRender";
static constexpr const char* kOfxImageEffectActionGetRegionOfDefinition = "OfxImageEffectActionGetRegionOfDefinition";

// ---- OfxPropertySet ----

void OfxPropertySet::set_string(const std::string& key, const std::string& value, i32 index) {
    auto& vec = props_[key];
    if (index >= static_cast<i32>(vec.size())) vec.resize(index + 1);
    vec[index] = {Value::String, value, 0, 0.0, nullptr};
}

void OfxPropertySet::set_int(const std::string& key, i32 value, i32 index) {
    auto& vec = props_[key];
    if (index >= static_cast<i32>(vec.size())) vec.resize(index + 1);
    vec[index] = {Value::Int, "", value, 0.0, nullptr};
}

void OfxPropertySet::set_double(const std::string& key, f64 value, i32 index) {
    auto& vec = props_[key];
    if (index >= static_cast<i32>(vec.size())) vec.resize(index + 1);
    vec[index] = {Value::Double, "", 0, value, nullptr};
}

void OfxPropertySet::set_pointer(const std::string& key, void* value, i32 index) {
    auto& vec = props_[key];
    if (index >= static_cast<i32>(vec.size())) vec.resize(index + 1);
    vec[index] = {Value::Pointer, "", 0, 0.0, value};
}

std::string OfxPropertySet::get_string(const std::string& key, i32 index) const {
    auto it = props_.find(key);
    if (it == props_.end() || index >= static_cast<i32>(it->second.size())) return "";
    return it->second[index].str_val;
}

i32 OfxPropertySet::get_int(const std::string& key, i32 index) const {
    auto it = props_.find(key);
    if (it == props_.end() || index >= static_cast<i32>(it->second.size())) return 0;
    return it->second[index].int_val;
}

f64 OfxPropertySet::get_double(const std::string& key, i32 index) const {
    auto it = props_.find(key);
    if (it == props_.end() || index >= static_cast<i32>(it->second.size())) return 0.0;
    return it->second[index].dbl_val;
}

void* OfxPropertySet::get_pointer(const std::string& key, i32 index) const {
    auto it = props_.find(key);
    if (it == props_.end() || index >= static_cast<i32>(it->second.size())) return nullptr;
    return it->second[index].ptr_val;
}

i32 OfxPropertySet::dimension(const std::string& key) const {
    auto it = props_.find(key);
    return it != props_.end() ? static_cast<i32>(it->second.size()) : 0;
}

bool OfxPropertySet::has(const std::string& key) const {
    return props_.count(key) > 0;
}

// ---- Platform dynamic library helpers ----

namespace {

void* lib_open(const std::string& path) {
#ifdef _WIN32
    // Convert UTF-8 path to wide string for LoadLibraryW
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return nullptr;
    std::vector<wchar_t> wpath(wlen);
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen);
    return static_cast<void*>(LoadLibraryW(wpath.data()));
#else
    return dlopen(path.c_str(), RTLD_LAZY | RTLD_LOCAL);
#endif
}

void* lib_sym(void* handle, const char* symbol) {
#ifdef _WIN32
    return reinterpret_cast<void*>(
        GetProcAddress(static_cast<HMODULE>(handle), symbol));
#else
    return dlsym(handle, symbol);
#endif
}

void lib_close(void* handle) {
    if (!handle) return;
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(handle));
#else
    dlclose(handle);
#endif
}

std::string lib_error() {
#ifdef _WIN32
    DWORD err = GetLastError();
    if (err == 0) return {};
    LPSTR buf = nullptr;
    FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                   FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                   reinterpret_cast<LPSTR>(&buf), 0, nullptr);
    std::string msg = buf ? buf : "Unknown error";
    LocalFree(buf);
    return msg;
#else
    const char* e = dlerror();
    return e ? e : "";
#endif
}

} // anonymous namespace

// ---- OfxPluginInstanceImpl ----

class OfxPluginInstanceImpl : public OfxPluginInstance {
public:
    OfxPluginInstanceImpl(OfxPlugin* plugin, const OfxPluginDesc& desc)
        : plugin_(plugin), desc_(desc) {
        // Initialize default parameter values from the description
        for (auto& pd : desc_.params) {
            switch (pd.type) {
            case OfxParamDef::Type::Double:
            case OfxParamDef::Type::Double2D:
            case OfxParamDef::Type::Double3D:
                double_params_[pd.name] = pd.properties.get_double("OfxParamPropDefault");
                break;
            case OfxParamDef::Type::Integer:
                int_params_[pd.name] = pd.properties.get_int("OfxParamPropDefault");
                break;
            case OfxParamDef::Type::Boolean:
                bool_params_[pd.name] = (pd.properties.get_int("OfxParamPropDefault") != 0);
                break;
            case OfxParamDef::Type::String:
            case OfxParamDef::Type::Choice:
                string_params_[pd.name] = pd.properties.get_string("OfxParamPropDefault");
                break;
            default:
                break;
            }
        }
    }

    ~OfxPluginInstanceImpl() override {
        if (instance_created_) {
            destroy_instance();
        }
    }

    const OfxPluginDesc& desc() const override { return desc_; }

    // ---- Parameter access ----

    void set_param_double(const std::string& name, f64 value) override {
        double_params_[name] = value;
    }

    void set_param_int(const std::string& name, i32 value) override {
        int_params_[name] = value;
    }

    void set_param_bool(const std::string& name, bool value) override {
        bool_params_[name] = value;
    }

    void set_param_string(const std::string& name, const std::string& value) override {
        string_params_[name] = value;
    }

    f64 get_param_double(const std::string& name) const override {
        auto it = double_params_.find(name);
        return it != double_params_.end() ? it->second : 0.0;
    }

    i32 get_param_int(const std::string& name) const override {
        auto it = int_params_.find(name);
        return it != int_params_.end() ? it->second : 0;
    }

    bool get_param_bool(const std::string& name) const override {
        auto it = bool_params_.find(name);
        return it != bool_params_.end() ? it->second : false;
    }

    std::string get_param_string(const std::string& name) const override {
        auto it = string_params_.find(name);
        return it != string_params_.end() ? it->second : "";
    }

    // ---- Render ----

    bool render(const RenderArgs& args) override {
        if (!plugin_ || !plugin_->mainEntry) return false;

        // Pack render arguments into a property set that the plugin can query
        OfxPropertySet render_props;
        render_props.set_double("OfxPropTime", args.time);
        render_props.set_int("OfxImageEffectPropRenderWindow", args.render_x1, 0);
        render_props.set_int("OfxImageEffectPropRenderWindow", args.render_y1, 1);
        render_props.set_int("OfxImageEffectPropRenderWindow", args.render_x2, 2);
        render_props.set_int("OfxImageEffectPropRenderWindow", args.render_y2, 3);
        render_props.set_double("OfxImageEffectPropRenderScale", args.render_scale_x, 0);
        render_props.set_double("OfxImageEffectPropRenderScale", args.render_scale_y, 1);
        render_props.set_int("OfxImageEffectPropSequentialRenderStatus",
                             args.is_sequential ? 1 : 0);
        render_props.set_int("OfxImageEffectPropOpenGLEnabled",
                             args.use_gpu ? 1 : 0);

        int status = plugin_->mainEntry(
            kOfxImageEffectActionRender,
            static_cast<const void*>(this),
            static_cast<void*>(&render_props),
            nullptr);

        return status == kOfxStatOK;
    }

    // ---- Region of definition ----

    RegionOfDefinition get_region_of_definition(f64 time) override {
        RegionOfDefinition rod;
        if (!plugin_ || !plugin_->mainEntry) return rod;

        OfxPropertySet in_props;
        in_props.set_double("OfxPropTime", time);

        OfxPropertySet out_props;

        int status = plugin_->mainEntry(
            kOfxImageEffectActionGetRegionOfDefinition,
            static_cast<const void*>(this),
            static_cast<void*>(&in_props),
            static_cast<void*>(&out_props));

        if (status == kOfxStatOK) {
            rod.x1 = out_props.get_double("OfxImageEffectPropRegionOfDefinition", 0);
            rod.y1 = out_props.get_double("OfxImageEffectPropRegionOfDefinition", 1);
            rod.x2 = out_props.get_double("OfxImageEffectPropRegionOfDefinition", 2);
            rod.y2 = out_props.get_double("OfxImageEffectPropRegionOfDefinition", 3);
        }

        return rod;
    }

    // ---- Lifecycle ----

    bool create_instance() override {
        if (!plugin_ || !plugin_->mainEntry) return false;

        int status = plugin_->mainEntry(
            kOfxActionCreateInstance,
            static_cast<const void*>(this),
            nullptr, nullptr);

        instance_created_ = (status == kOfxStatOK);
        return instance_created_;
    }

    void destroy_instance() override {
        if (!plugin_ || !plugin_->mainEntry || !instance_created_) return;

        plugin_->mainEntry(
            kOfxActionDestroyInstance,
            static_cast<const void*>(this),
            nullptr, nullptr);

        instance_created_ = false;
    }

private:
    OfxPlugin*      plugin_ = nullptr;
    OfxPluginDesc   desc_;
    bool            instance_created_ = false;

    // Parameter storage
    std::map<std::string, f64>         double_params_;
    std::map<std::string, i32>         int_params_;
    std::map<std::string, bool>        bool_params_;
    std::map<std::string, std::string> string_params_;
};

// ---- OfxHost ----

OfxHost::OfxHost() {
    setup_host_properties();
}

OfxHost::~OfxHost() {
    // Unload all plugins in reverse order
    for (auto it = loaded_.rbegin(); it != loaded_.rend(); ++it) {
        auto& lp = *it;
        if (lp.handle) {
            // Retrieve the plugin entry points to call OfxActionUnload
            auto get_count = reinterpret_cast<OfxGetNumberOfPluginsFn>(
                lib_sym(lp.handle, "OfxGetNumberOfPlugins"));
            auto get_plugin = reinterpret_cast<OfxGetPluginFn>(
                lib_sym(lp.handle, "OfxGetPlugin"));

            if (get_count && get_plugin) {
                int count = get_count();
                for (int i = 0; i < count; ++i) {
                    OfxPlugin* plugin = get_plugin(i);
                    if (plugin && plugin->mainEntry) {
                        plugin->mainEntry(kOfxActionUnload, nullptr, nullptr, nullptr);
                    }
                }
            }

            HOLA_DEBUG("Unloading OFX plugin: %s", lp.path.c_str());
            lib_close(lp.handle);
            lp.handle = nullptr;
        }
    }
    loaded_.clear();
    plugins_.clear();
}

void OfxHost::setup_host_properties() {
    host_props_.set_string("OfxPropName", "Hola");
    host_props_.set_string("OfxPropLabel", "Hola Video Editor");
    host_props_.set_int("OfxImageEffectHostPropIsBackground", 0);
    host_props_.set_int("OfxImageEffectPropSupportsOverlays", 1);
    host_props_.set_int("OfxImageEffectPropSupportsMultiResolution", 1);
    host_props_.set_int("OfxImageEffectPropSupportsTiles", 1);
    host_props_.set_int("OfxImageEffectPropTemporalClipAccess", 1);
    host_props_.set_int("OfxImageEffectPropSupportsMultipleClipDepths", 1);
    host_props_.set_int("OfxImageEffectPropSupportsMultipleClipPARs", 0);
    host_props_.set_int("OfxImageEffectPropSetableFrameRate", 0);
    host_props_.set_int("OfxImageEffectPropSetableFielding", 0);
    host_props_.set_int("OfxParamHostPropSupportsCustomInteract", 0);
    host_props_.set_int("OfxParamHostPropSupportsStringAnimation", 0);
    host_props_.set_int("OfxParamHostPropSupportsChoiceAnimation", 0);
    host_props_.set_int("OfxParamHostPropSupportsBooleanAnimation", 0);
    host_props_.set_int("OfxParamHostPropSupportsCustomAnimation", 0);
    host_props_.set_int("OfxParamHostPropMaxParameters", -1);
    host_props_.set_int("OfxParamHostPropMaxPages", 0);
    host_props_.set_int("OfxParamHostPropPageRowColumnCount", 0);

    // GPU support
    host_props_.set_string("OfxImageEffectPropOpenGLRenderSupported", "true");
    host_props_.set_string("OfxImageEffectPropCudaRenderSupported", "false");
    host_props_.set_string("OfxImageEffectPropMetalRenderSupported", "false");
}

void OfxHost::scan_plugins(const std::string& directory) {
    HOLA_INFO("Scanning OFX plugins in: %s", directory.c_str());

    try {
        if (!std::filesystem::exists(directory)) {
            HOLA_WARN("OFX plugin directory does not exist: %s", directory.c_str());
            return;
        }

        for (auto& entry : std::filesystem::recursive_directory_iterator(directory)) {
            if (entry.is_regular_file()) {
                auto ext = entry.path().extension().string();
                // OFX plugins are .ofx files (actually dynamic libraries)
                if (ext == ".ofx" || ext == ".dll" || ext == ".so" || ext == ".dylib") {
                    load_plugin_binary(entry.path().string());
                }
            }
        }
    } catch (const std::exception& e) {
        HOLA_ERROR("Error scanning OFX plugins: %s", e.what());
    }
}

void OfxHost::scan_default_paths() {
    // OFX standard paths
#ifdef HOLA_PLATFORM_WINDOWS
    scan_plugins("C:/Program Files/Common Files/OFX/Plugins");
    scan_plugins("C:/Program Files (x86)/Common Files/OFX/Plugins");
#elif defined(HOLA_PLATFORM_MACOS)
    scan_plugins("/Library/OFX/Plugins");
    scan_plugins(std::string(std::getenv("HOME") ? std::getenv("HOME") : "") + "/Library/OFX/Plugins");
#else
    scan_plugins("/usr/OFX/Plugins");
    scan_plugins("/usr/local/OFX/Plugins");
#endif
}

const OfxPluginDesc* OfxHost::find_plugin(const std::string& identifier) const {
    for (auto& p : plugins_) {
        if (p.identifier == identifier) return &p;
    }
    return nullptr;
}

OfxPluginInstancePtr OfxHost::create_instance(const std::string& identifier,
                                                const std::string& context) {
    // Find the plugin description
    const OfxPluginDesc* desc = find_plugin(identifier);
    if (!desc) {
        HOLA_WARN("OFX plugin not found: %s", identifier.c_str());
        return nullptr;
    }

    // Find the corresponding LoadedPlugin to get the OfxPlugin pointer
    OfxPlugin* ofx_plugin = nullptr;
    for (auto& lp : loaded_) {
        if (!lp.handle) continue;

        auto get_count = reinterpret_cast<OfxGetNumberOfPluginsFn>(
            lib_sym(lp.handle, "OfxGetNumberOfPlugins"));
        auto get_plugin_fn = reinterpret_cast<OfxGetPluginFn>(
            lib_sym(lp.handle, "OfxGetPlugin"));

        if (!get_count || !get_plugin_fn) continue;

        int count = get_count();
        for (int i = 0; i < count; ++i) {
            OfxPlugin* p = get_plugin_fn(i);
            if (p && p->pluginIdentifier && identifier == p->pluginIdentifier) {
                ofx_plugin = p;
                break;
            }
        }
        if (ofx_plugin) break;
    }

    if (!ofx_plugin) {
        HOLA_WARN("OFX plugin binary entry not found for: %s", identifier.c_str());
        return nullptr;
    }

    HOLA_INFO("Creating OFX instance: %s (context: %s)", identifier.c_str(), context.c_str());

    auto instance = std::make_shared<OfxPluginInstanceImpl>(ofx_plugin, *desc);

    // Call OfxActionCreateInstance on the plugin
    if (!instance->create_instance()) {
        HOLA_ERROR("OFX plugin failed to create instance: %s", identifier.c_str());
        plugin_error.emit(identifier);
        return nullptr;
    }

    return instance;
}

bool OfxHost::load_plugin_binary(const std::string& path) {
    HOLA_DEBUG("Loading OFX binary: %s", path.c_str());

    // 1. Open the dynamic library
    void* handle = lib_open(path);
    if (!handle) {
        std::string err = lib_error();
        HOLA_ERROR("Failed to load OFX binary '%s': %s", path.c_str(), err.c_str());
        plugin_error.emit(path);
        return false;
    }

    // 2. Resolve the two required OFX entry points
    auto get_count = reinterpret_cast<OfxGetNumberOfPluginsFn>(
        lib_sym(handle, "OfxGetNumberOfPlugins"));
    auto get_plugin = reinterpret_cast<OfxGetPluginFn>(
        lib_sym(handle, "OfxGetPlugin"));

    if (!get_count || !get_plugin) {
        HOLA_ERROR("OFX binary '%s' missing required exports "
                   "(OfxGetNumberOfPlugins / OfxGetPlugin)", path.c_str());
        lib_close(handle);
        plugin_error.emit(path);
        return false;
    }

    int num_plugins = get_count();
    if (num_plugins <= 0) {
        HOLA_WARN("OFX binary '%s' reports 0 plugins", path.c_str());
        lib_close(handle);
        return false;
    }

    HOLA_INFO("OFX binary '%s' contains %d plugin(s)", path.c_str(), num_plugins);

    bool any_loaded = false;

    for (int i = 0; i < num_plugins; ++i) {
        OfxPlugin* plugin = get_plugin(i);
        if (!plugin) {
            HOLA_WARN("OFX binary '%s': OfxGetPlugin(%d) returned null", path.c_str(), i);
            continue;
        }

        // Validate the plugin API string
        if (!plugin->pluginApi ||
            std::strcmp(plugin->pluginApi, "OfxImageEffectPluginAPI") != 0) {
            HOLA_WARN("OFX plugin '%s' index %d: unsupported API '%s'",
                      path.c_str(), i,
                      plugin->pluginApi ? plugin->pluginApi : "(null)");
            continue;
        }

        // 3. Call setHost() to pass our host struct to the plugin
        if (plugin->setHost) {
            // Pass a pointer to our host properties as the host handle.
            // A full OFX host would pass an OfxHost struct with suite pointers;
            // here we pass the property set which plugins can query.
            plugin->setHost(static_cast<void*>(&host_props_));
        }

        // 4. Call OfxActionLoad
        if (plugin->mainEntry) {
            int status = plugin->mainEntry(kOfxActionLoad, nullptr, nullptr, nullptr);
            if (status != kOfxStatOK) {
                HOLA_WARN("OFX plugin '%s' (index %d): OfxActionLoad failed (status %d)",
                          path.c_str(), i, status);
                continue;
            }
        }

        // 5. Call OfxActionDescribe to get the plugin description
        OfxPropertySet describe_props;
        if (plugin->mainEntry) {
            int status = plugin->mainEntry(
                kOfxActionDescribe, nullptr,
                static_cast<void*>(&describe_props), nullptr);
            if (status != kOfxStatOK) {
                HOLA_WARN("OFX plugin '%s' (index %d): OfxActionDescribe failed (status %d)",
                          path.c_str(), i, status);
                // Unload since describe failed
                plugin->mainEntry(kOfxActionUnload, nullptr, nullptr, nullptr);
                continue;
            }
        }

        // 6. Call OfxImageEffectActionDescribeInContext for the filter context
        OfxPropertySet context_props;
        context_props.set_string("OfxImageEffectPropContext",
                                 "OfxImageEffectContextFilter");
        if (plugin->mainEntry) {
            // This call is optional -- some plugins may not implement it
            plugin->mainEntry(
                kOfxImageEffectActionDescribeInContext, nullptr,
                static_cast<void*>(&context_props), nullptr);
        }

        // 7. Populate OfxPluginDesc from the description
        OfxPluginDesc desc;
        desc.identifier = plugin->pluginIdentifier ? plugin->pluginIdentifier : "";
        desc.version_major = static_cast<i32>(plugin->pluginVersionMajor);
        desc.version_minor = static_cast<i32>(plugin->pluginVersionMinor);

        // Try to read label/group from the describe properties
        desc.label = describe_props.get_string("OfxPropLabel");
        if (desc.label.empty()) {
            desc.label = describe_props.get_string("OfxPropShortLabel");
        }
        if (desc.label.empty()) {
            // Fallback: derive from identifier
            desc.label = desc.identifier;
            auto dot = desc.label.rfind('.');
            if (dot != std::string::npos) {
                desc.label = desc.label.substr(dot + 1);
            }
        }

        desc.group = describe_props.get_string("OfxImageEffectPluginPropGrouping");

        // Read supported contexts
        i32 ctx_count = describe_props.dimension("OfxImageEffectPropSupportedContexts");
        for (i32 ci = 0; ci < ctx_count; ++ci) {
            std::string ctx = describe_props.get_string("OfxImageEffectPropSupportedContexts", ci);
            if (!ctx.empty()) desc.contexts.push_back(ctx);
        }

        // Read clip definitions from context describe
        i32 clip_count = context_props.dimension("OfxImageEffectPropClipName");
        for (i32 ci = 0; ci < clip_count; ++ci) {
            OfxPluginDesc::ClipDef clip;
            clip.name = context_props.get_string("OfxImageEffectPropClipName", ci);
            clip.optional = (context_props.get_int("OfxImageEffectPropClipOptional", ci) != 0);
            desc.clips.push_back(clip);
        }

        // If no clips were reported, add standard Source/Output
        if (desc.clips.empty()) {
            desc.clips.push_back({"Source", false, true});
            desc.clips.push_back({"Output", false, true});
        }

        // GPU support flags
        desc.supports_opengl =
            (describe_props.get_string("OfxImageEffectPropOpenGLRenderSupported") == "true");
        desc.supports_cuda =
            (describe_props.get_string("OfxImageEffectPropCudaRenderSupported") == "true");
        desc.supports_metal =
            (describe_props.get_string("OfxImageEffectPropMetalRenderSupported") == "true");
        desc.supports_opencl =
            (describe_props.get_string("OfxImageEffectPropOpenCLRenderSupported") == "true");

        // Store the loaded plugin
        LoadedPlugin lp;
        lp.path = path;
        lp.handle = handle;
        lp.desc = desc;

        loaded_.push_back(std::move(lp));
        plugins_.push_back(loaded_.back().desc);

        HOLA_INFO("Loaded OFX plugin: %s v%d.%d (%s)",
                  desc.identifier.c_str(), desc.version_major, desc.version_minor,
                  desc.label.c_str());

        plugin_loaded.emit(desc.identifier);
        any_loaded = true;
    }

    // If no plugins were successfully loaded from this binary, close the handle
    if (!any_loaded) {
        lib_close(handle);
        return false;
    }

    return true;
}

} // namespace hola
