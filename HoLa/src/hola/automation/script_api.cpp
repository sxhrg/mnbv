// hola/automation/script_api.cpp - Script interface foundation implementation
#include "hola/automation/script_api.h"
#include "hola/core/logger.h"
#include <algorithm>
#include <sstream>
#include <set>

namespace hola::automation {

// ============================================================================
// ScriptAPI
// ============================================================================

ScriptAPI& ScriptAPI::instance() {
    static ScriptAPI api;
    return api;
}

void ScriptAPI::register_function(ScriptFunction func) {
    auto name = func.name;
    functions_[std::move(name)] = std::move(func);
}

Result<ScriptValue> ScriptAPI::call(std::string_view name, const std::vector<ScriptValue>& args) {
    auto it = functions_.find(std::string(name));
    if (it == functions_.end()) {
        return Status::not_found("Script function not found: " + std::string(name), "script_api");
    }
    if (!it->second.implementation) {
        return Status::failed_precondition("Script function has no implementation: " + std::string(name), "script_api");
    }
    return it->second.implementation(args);
}

const ScriptFunction* ScriptAPI::find(std::string_view name) const {
    auto it = functions_.find(std::string(name));
    if (it == functions_.end()) return nullptr;
    return &it->second;
}

std::vector<std::string> ScriptAPI::function_names() const {
    std::vector<std::string> names;
    names.reserve(functions_.size());
    for (auto& [k, v] : functions_) {
        names.push_back(k);
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<const ScriptFunction*> ScriptAPI::functions_in_category(std::string_view category) const {
    std::vector<const ScriptFunction*> result;
    for (auto& [k, v] : functions_) {
        if (v.category == category) {
            result.push_back(&v);
        }
    }
    return result;
}

std::vector<std::string> ScriptAPI::categories() const {
    std::set<std::string> cats;
    for (auto& [k, v] : functions_) {
        if (!v.category.empty()) {
            cats.insert(v.category);
        }
    }
    return {cats.begin(), cats.end()};
}

bool ScriptAPI::has(std::string_view name) const {
    return functions_.find(std::string(name)) != functions_.end();
}

void ScriptAPI::clear() {
    functions_.clear();
}

void ScriptAPI::register_builtins() {
    // app.version
    register_function({
        "app.version", "Get application version", "app",
        {}, {}, "string",
        [](const std::vector<ScriptValue>&) -> Result<ScriptValue> {
            HOLA_INFO("script_api: app.version called");
            return ScriptValue{std::string("1.0.0")};
        }
    });

    // app.quit
    register_function({
        "app.quit", "Quit the application", "app",
        {}, {}, "bool",
        [](const std::vector<ScriptValue>&) -> Result<ScriptValue> {
            HOLA_INFO("script_api: app.quit called");
            return ScriptValue{true};
        }
    });

    // project.new
    register_function({
        "project.new", "Create a new project", "project",
        {"name"}, {"string"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string name = args.empty() ? "Untitled" : script_to_string(args[0], "Untitled");
            HOLA_INFO("script_api: project.new called, name='%s'", name.c_str());
            return ScriptValue{true};
        }
    });

    // project.open
    register_function({
        "project.open", "Open an existing project", "project",
        {"path"}, {"string"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string path = args.empty() ? "" : script_to_string(args[0]);
            HOLA_INFO("script_api: project.open called, path='%s'", path.c_str());
            return ScriptValue{true};
        }
    });

    // project.save
    register_function({
        "project.save", "Save the current project", "project",
        {}, {}, "bool",
        [](const std::vector<ScriptValue>&) -> Result<ScriptValue> {
            HOLA_INFO("script_api: project.save called");
            return ScriptValue{true};
        }
    });

    // timeline.add_clip
    register_function({
        "timeline.add_clip", "Add a clip to the timeline", "timeline",
        {"asset_id", "track", "frame"}, {"string", "int", "int"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string asset = args.size() > 0 ? script_to_string(args[0]) : "";
            i64 track = args.size() > 1 ? script_to_int(args[1]) : 0;
            i64 frame = args.size() > 2 ? script_to_int(args[2]) : 0;
            HOLA_INFO("script_api: timeline.add_clip asset='%s' track=%lld frame=%lld",
                      asset.c_str(), static_cast<long long>(track), static_cast<long long>(frame));
            return ScriptValue{true};
        }
    });

    // timeline.remove_clip
    register_function({
        "timeline.remove_clip", "Remove a clip from the timeline", "timeline",
        {"clip_id"}, {"string"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string clip = args.empty() ? "" : script_to_string(args[0]);
            HOLA_INFO("script_api: timeline.remove_clip clip_id='%s'", clip.c_str());
            return ScriptValue{true};
        }
    });

    // timeline.set_playhead
    register_function({
        "timeline.set_playhead", "Set the playhead position", "timeline",
        {"frame"}, {"int"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            i64 frame = args.empty() ? 0 : script_to_int(args[0]);
            HOLA_INFO("script_api: timeline.set_playhead frame=%lld", static_cast<long long>(frame));
            return ScriptValue{true};
        }
    });

    // media.import
    register_function({
        "media.import", "Import a media file", "media",
        {"path"}, {"string"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string path = args.empty() ? "" : script_to_string(args[0]);
            HOLA_INFO("script_api: media.import path='%s'", path.c_str());
            return ScriptValue{true};
        }
    });

    // media.export
    register_function({
        "media.export", "Export media", "media",
        {"path", "format"}, {"string", "string"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string path = args.size() > 0 ? script_to_string(args[0]) : "";
            std::string fmt = args.size() > 1 ? script_to_string(args[1]) : "mp4";
            HOLA_INFO("script_api: media.export path='%s' format='%s'", path.c_str(), fmt.c_str());
            return ScriptValue{true};
        }
    });

    // effect.add
    register_function({
        "effect.add", "Add an effect to a clip", "effect",
        {"clip_id", "effect_name"}, {"string", "string"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string clip = args.size() > 0 ? script_to_string(args[0]) : "";
            std::string effect = args.size() > 1 ? script_to_string(args[1]) : "";
            HOLA_INFO("script_api: effect.add clip='%s' effect='%s'", clip.c_str(), effect.c_str());
            return ScriptValue{true};
        }
    });

    // effect.remove
    register_function({
        "effect.remove", "Remove an effect from a clip", "effect",
        {"clip_id", "effect_id"}, {"string", "string"}, "bool",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            std::string clip = args.size() > 0 ? script_to_string(args[0]) : "";
            std::string effect = args.size() > 1 ? script_to_string(args[1]) : "";
            HOLA_INFO("script_api: effect.remove clip='%s' effect='%s'", clip.c_str(), effect.c_str());
            return ScriptValue{true};
        }
    });

    // render.frame
    register_function({
        "render.frame", "Render the current frame", "render",
        {}, {}, "bool",
        [](const std::vector<ScriptValue>&) -> Result<ScriptValue> {
            HOLA_INFO("script_api: render.frame called");
            return ScriptValue{true};
        }
    });

    HOLA_INFO("script_api: registered %d built-in functions", static_cast<int>(functions_.size()));
}

std::string ScriptAPI::generate_docs() const {
    std::ostringstream out;
    out << "# HoLa Script API Reference\n\n";

    // Group by category
    auto cats = categories();
    for (auto& cat : cats) {
        out << "## " << cat << "\n\n";
        auto funcs = functions_in_category(cat);
        // Sort by name
        std::sort(funcs.begin(), funcs.end(),
                  [](const ScriptFunction* a, const ScriptFunction* b) { return a->name < b->name; });
        for (auto* f : funcs) {
            out << "### " << f->name << "\n";
            out << f->description << "\n";
            if (!f->param_names.empty()) {
                out << "Parameters:\n";
                for (size_t i = 0; i < f->param_names.size(); ++i) {
                    out << "  - " << f->param_names[i];
                    if (i < f->param_types.size()) {
                        out << " (" << f->param_types[i] << ")";
                    }
                    out << "\n";
                }
            }
            if (!f->return_type.empty()) {
                out << "Returns: " << f->return_type << "\n";
            }
            out << "\n";
        }
    }
    return out.str();
}

// ============================================================================
// Type conversion helpers
// ============================================================================

bool script_to_bool(const ScriptValue& v, bool default_val) {
    if (auto* b = std::get_if<bool>(&v)) return *b;
    if (auto* i = std::get_if<i64>(&v)) return *i != 0;
    if (auto* f = std::get_if<f64>(&v)) return *f != 0.0;
    if (auto* s = std::get_if<std::string>(&v)) return *s == "true" || *s == "1";
    return default_val;
}

i64 script_to_int(const ScriptValue& v, i64 default_val) {
    if (auto* i = std::get_if<i64>(&v)) return *i;
    if (auto* f = std::get_if<f64>(&v)) return static_cast<i64>(*f);
    if (auto* b = std::get_if<bool>(&v)) return *b ? 1 : 0;
    if (auto* s = std::get_if<std::string>(&v)) {
        try { return std::stoll(*s); } catch (...) {}
    }
    return default_val;
}

f64 script_to_float(const ScriptValue& v, f64 default_val) {
    if (auto* f = std::get_if<f64>(&v)) return *f;
    if (auto* i = std::get_if<i64>(&v)) return static_cast<f64>(*i);
    if (auto* b = std::get_if<bool>(&v)) return *b ? 1.0 : 0.0;
    if (auto* s = std::get_if<std::string>(&v)) {
        try { return std::stod(*s); } catch (...) {}
    }
    return default_val;
}

std::string script_to_string(const ScriptValue& v, std::string_view default_val) {
    if (auto* s = std::get_if<std::string>(&v)) return *s;
    if (auto* i = std::get_if<i64>(&v)) return std::to_string(*i);
    if (auto* f = std::get_if<f64>(&v)) return std::to_string(*f);
    if (auto* b = std::get_if<bool>(&v)) return *b ? "true" : "false";
    return std::string(default_val);
}

} // namespace hola::automation
