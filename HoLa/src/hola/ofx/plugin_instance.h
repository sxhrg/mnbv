#pragma once
#include "hola/ofx/plugin_scanner.h"
#include "hola/expr/parameter.h"
#include "hola/img/image.h"
#include "hola/core/status.h"
#include <string>
#include <memory>
#include <vector>
#include <unordered_map>

namespace hola {

// Parameter definition from a plugin
struct OfxParamDef {
    std::string name;
    std::string label;
    std::string hint;
    enum class Type { Double, Int, Bool, Choice, String, Color, Double2D, Double3D } type;

    // Default values
    f64 default_double = 0;
    i32 default_int = 0;
    bool default_bool = false;
    std::string default_string;
    f64 default_color[4] = {0, 0, 0, 1};

    // Range
    f64 min_val = -1e6;
    f64 max_val = 1e6;
    f64 display_min = 0;
    f64 display_max = 1;

    // Choice options
    std::vector<std::string> choices;

    bool animatable = true;
    bool secret = false;
};

// A running instance of a plugin
class PluginInstance {
public:
    static Result<std::shared_ptr<PluginInstance>> create(const PluginInfo& info);

    const PluginInfo& info() const { return info_; }
    const std::string& identifier() const { return info_.identifier; }

    // Parameters
    const std::vector<OfxParamDef>& param_defs() const { return param_defs_; }
    expr::ParameterGroup& params() { return params_; }
    const expr::ParameterGroup& params() const { return params_; }

    // Process (render)
    Result<std::shared_ptr<img::Image>> render(
        const img::Image& input,
        f64 time = 0,
        i32 output_width = 0,
        i32 output_height = 0);

    // For transitions: two inputs
    Result<std::shared_ptr<img::Image>> render_transition(
        const img::Image& from,
        const img::Image& to,
        f64 transition_amount,
        f64 time = 0);

    // For generators: no input
    Result<std::shared_ptr<img::Image>> render_generator(
        i32 width, i32 height, f64 time = 0);

    // Instance state
    bool is_loaded() const { return loaded_; }

    // Serialize/deserialize parameter values
    std::string serialize_params() const;
    Result<void> deserialize_params(std::string_view json);

private:
    PluginInstance() = default;
    PluginInfo info_;
    std::vector<OfxParamDef> param_defs_;
    expr::ParameterGroup params_{"ofx_params"};
    bool loaded_ = false;

    void setup_default_params();
};

// Plugin instance cache (reuse instances)
class PluginCache {
public:
    static PluginCache& instance();

    std::shared_ptr<PluginInstance> get_or_create(const PluginInfo& info);
    void release(const std::string& identifier);
    void clear();
    i32 active_count() const;

private:
    PluginCache() = default;
    std::unordered_map<std::string, std::shared_ptr<PluginInstance>> instances_;
};

} // namespace hola
