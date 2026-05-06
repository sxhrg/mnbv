// hola/ofx/effect_bridge.cpp - Bridge between OFX PluginInstance and EffectProcessor
#include "hola/ofx/effect_bridge.h"

namespace hola {

OfxEffectBridge::OfxEffectBridge(std::shared_ptr<PluginInstance> plugin)
    : plugin_(std::move(plugin))
    , bridge_params_("ofx_bridge") {
    if (plugin_) {
        build_bridge_params();
    }
}

std::string OfxEffectBridge::type_id() const {
    if (!plugin_) return "ofx.unknown";
    return "ofx." + plugin_->identifier();
}

std::string OfxEffectBridge::display_name() const {
    if (!plugin_) return "Unknown OFX Plugin";
    return plugin_->info().name;
}

std::string OfxEffectBridge::category() const {
    return "OFX";
}

expr::ParameterGroup& OfxEffectBridge::params() {
    return bridge_params_;
}

const expr::ParameterGroup& OfxEffectBridge::params() const {
    return bridge_params_;
}

void OfxEffectBridge::build_bridge_params() {
    // Mirror each OfxParamDef from the plugin into our ParameterGroup
    for (auto& def : plugin_->param_defs()) {
        switch (def.type) {
        case OfxParamDef::Type::Double:
        case OfxParamDef::Type::Double2D:
        case OfxParamDef::Type::Double3D: {
            auto& p = bridge_params_.add(def.name, def.default_double);
            p.set_display_name(def.label);
            if (def.min_val < def.max_val) {
                p.set_range(def.min_val, def.max_val);
            }
            break;
        }
        case OfxParamDef::Type::Int: {
            auto& p = bridge_params_.add(def.name, static_cast<i32>(def.default_int));
            p.set_display_name(def.label);
            break;
        }
        case OfxParamDef::Type::Bool: {
            auto& p = bridge_params_.add(def.name, def.default_bool);
            p.set_display_name(def.label);
            break;
        }
        case OfxParamDef::Type::String:
        case OfxParamDef::Type::Choice: {
            auto& p = bridge_params_.add(def.name, def.default_string);
            p.set_display_name(def.label);
            break;
        }
        case OfxParamDef::Type::Color: {
            std::vector<f64> color_vec = {
                def.default_color[0], def.default_color[1],
                def.default_color[2], def.default_color[3]
            };
            auto& p = bridge_params_.add(def.name, color_vec);
            p.set_display_name(def.label);
            break;
        }
        }
    }
}

void OfxEffectBridge::sync_params_to_plugin() {
    if (!plugin_) return;

    auto& plugin_params = plugin_->params();
    for (auto& up : bridge_params_.params()) {
        auto& bp = *up;
        auto* pp = plugin_params.find(bp.name());
        if (!pp) continue;
        pp->set_value(bp.value());
    }
}

void OfxEffectBridge::sync_params_from_plugin() {
    if (!plugin_) return;

    auto& plugin_params = plugin_->params();
    for (auto& up : plugin_params.params()) {
        auto& pp = *up;
        auto* bp = bridge_params_.find(pp.name());
        if (!bp) continue;
        bp->set_value(pp.value());
    }
}

Result<std::shared_ptr<img::Image>> OfxEffectBridge::process(
    const img::Image& input, f64 time) {
    if (!plugin_) {
        return Status::failed_precondition("No plugin instance attached", "ofx_bridge");
    }

    // Push bridge parameters into the plugin before rendering
    sync_params_to_plugin();

    return plugin_->render(input, time);
}

Result<std::shared_ptr<img::Image>> OfxEffectBridge::process_transition(
    const img::Image& from, const img::Image& to, f64 mix, f64 time) {
    if (!plugin_) {
        return Status::failed_precondition("No plugin instance attached", "ofx_bridge");
    }

    if (plugin_->info().is_transition) {
        sync_params_to_plugin();
        return plugin_->render_transition(from, to, mix, time);
    }

    // Fallback: default blend
    return EffectProcessor::process_transition(from, to, mix, time);
}

Result<std::shared_ptr<OfxEffectBridge>> OfxEffectBridge::create(
    const std::string& plugin_id) {

    PluginInfo info;
    info.identifier = plugin_id;
    info.name = plugin_id;

    auto inst_result = PluginInstance::create(info);
    if (!inst_result.ok()) {
        return inst_result.error();
    }

    auto bridge = std::make_shared<OfxEffectBridge>(std::move(inst_result.value()));
    return bridge;
}

} // namespace hola
