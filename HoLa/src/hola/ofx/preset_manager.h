#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <map>
#include <string>
#include <vector>

namespace hola {

struct OfxPreset {
    std::string plugin_identifier;
    std::string preset_name;
    std::map<std::string, std::string> parameter_values;
    std::string category;
    std::string description;
};

class OfxPresetManager {
public:
    static OfxPresetManager& instance();

    // Save a preset for a plugin
    Result<void> save_preset(const std::string& plugin_id,
                             const std::string& preset_name,
                             const std::map<std::string, std::string>& params);

    // Load a preset and return its parameter values
    Result<std::map<std::string, std::string>> load_preset(
        const std::string& plugin_id,
        const std::string& preset_name) const;

    // List all presets for a specific plugin
    std::vector<OfxPreset> list_presets(const std::string& plugin_id) const;

    // List all presets grouped by plugin identifier
    std::map<std::string, std::vector<OfxPreset>> list_all_presets() const;

    // Delete a preset
    Result<void> delete_preset(const std::string& plugin_id,
                               const std::string& preset_name);

    // Import presets from a JSON file
    Result<i32> import_presets(const std::string& path);

    // Export all presets to a JSON file
    Result<void> export_presets(const std::string& path) const;

    // Register factory (default) presets for common effects
    void register_factory_presets();

    // Utility
    i32 preset_count() const;
    void clear();

private:
    OfxPresetManager() = default;

    // Key: "plugin_id::preset_name"
    static std::string make_key(const std::string& plugin_id, const std::string& preset_name);

    std::map<std::string, OfxPreset> presets_;
};

} // namespace hola
