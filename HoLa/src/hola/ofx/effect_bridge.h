#pragma once
#include "hola/ofx/plugin_instance.h"
#include "hola/effects/effect_impl.h"
#include <memory>
#include <string>

namespace hola {

// Adapts an OFX PluginInstance to the EffectProcessor interface,
// allowing OFX plugins to participate in the same effect chains
// as built-in effects.
class OfxEffectBridge : public EffectProcessor {
public:
    explicit OfxEffectBridge(std::shared_ptr<PluginInstance> plugin);

    std::string type_id() const override;
    std::string display_name() const override;
    std::string category() const override;

    expr::ParameterGroup& params() override;
    const expr::ParameterGroup& params() const override;

    Result<std::shared_ptr<img::Image>> process(
        const img::Image& input, f64 time) override;

    Result<std::shared_ptr<img::Image>> process_transition(
        const img::Image& from, const img::Image& to,
        f64 mix, f64 time) override;

    // Access the underlying plugin instance
    PluginInstance* plugin_instance() { return plugin_.get(); }
    const PluginInstance* plugin_instance() const { return plugin_.get(); }

    // Sync parameters from EffectProcessor params to PluginInstance params
    void sync_params_to_plugin();

    // Sync parameters from PluginInstance params to EffectProcessor params
    void sync_params_from_plugin();

    // Factory: create a bridge from a plugin identifier
    static Result<std::shared_ptr<OfxEffectBridge>> create(const std::string& plugin_id);

private:
    std::shared_ptr<PluginInstance> plugin_;
    expr::ParameterGroup bridge_params_;

    void build_bridge_params();
};

} // namespace hola
