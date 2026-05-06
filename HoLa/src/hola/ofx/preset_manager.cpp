// hola/ofx/preset_manager.cpp - OFX plugin preset management
#include "hola/ofx/preset_manager.h"
#include <fstream>
#include <sstream>

namespace hola {

OfxPresetManager& OfxPresetManager::instance() {
    static OfxPresetManager mgr;
    return mgr;
}

std::string OfxPresetManager::make_key(const std::string& plugin_id,
                                        const std::string& preset_name) {
    return plugin_id + "::" + preset_name;
}

Result<void> OfxPresetManager::save_preset(
    const std::string& plugin_id,
    const std::string& preset_name,
    const std::map<std::string, std::string>& params) {

    if (plugin_id.empty()) {
        return Status::invalid_argument("Plugin identifier is empty", "ofx_preset");
    }
    if (preset_name.empty()) {
        return Status::invalid_argument("Preset name is empty", "ofx_preset");
    }

    OfxPreset preset;
    preset.plugin_identifier = plugin_id;
    preset.preset_name = preset_name;
    preset.parameter_values = params;

    presets_[make_key(plugin_id, preset_name)] = std::move(preset);
    return Result<void>{};
}

Result<std::map<std::string, std::string>> OfxPresetManager::load_preset(
    const std::string& plugin_id,
    const std::string& preset_name) const {

    auto it = presets_.find(make_key(plugin_id, preset_name));
    if (it == presets_.end()) {
        return Status::not_found(
            "Preset not found: " + plugin_id + "/" + preset_name, "ofx_preset");
    }
    return it->second.parameter_values;
}

std::vector<OfxPreset> OfxPresetManager::list_presets(const std::string& plugin_id) const {
    std::vector<OfxPreset> result;
    for (auto& [key, preset] : presets_) {
        if (preset.plugin_identifier == plugin_id) {
            result.push_back(preset);
        }
    }
    return result;
}

std::map<std::string, std::vector<OfxPreset>> OfxPresetManager::list_all_presets() const {
    std::map<std::string, std::vector<OfxPreset>> grouped;
    for (auto& [key, preset] : presets_) {
        grouped[preset.plugin_identifier].push_back(preset);
    }
    return grouped;
}

Result<void> OfxPresetManager::delete_preset(const std::string& plugin_id,
                                              const std::string& preset_name) {
    auto key = make_key(plugin_id, preset_name);
    auto it = presets_.find(key);
    if (it == presets_.end()) {
        return Status::not_found(
            "Preset not found: " + plugin_id + "/" + preset_name, "ofx_preset");
    }
    presets_.erase(it);
    return Result<void>{};
}

Result<i32> OfxPresetManager::import_presets(const std::string& path) {
    std::ifstream ifs(path, std::ios::in);
    if (!ifs.is_open()) {
        return Status::io_error("Cannot open file: " + path, "ofx_preset");
    }

    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string data = ss.str();

    // Minimal JSON array parser: expects array of preset objects
    // Each object: { "plugin_identifier": "...", "preset_name": "...",
    //                "category": "...", "description": "...",
    //                "parameter_values": { "key": "val", ... } }
    i32 imported = 0;

    // Find each preset object by scanning for "plugin_identifier"
    size_t pos = 0;
    while (true) {
        auto pi_pos = data.find("\"plugin_identifier\"", pos);
        if (pi_pos == std::string::npos) break;

        // Helper lambda to extract a string value for a key near a position
        auto extract_str = [&](const std::string& key, size_t search_start, size_t search_end) -> std::string {
            auto kp = data.find("\"" + key + "\"", search_start);
            if (kp == std::string::npos || kp >= search_end) return {};
            auto colon = data.find(':', kp + key.size() + 2);
            if (colon == std::string::npos || colon >= search_end) return {};
            auto q1 = data.find('"', colon + 1);
            if (q1 == std::string::npos || q1 >= search_end) return {};
            auto q2 = data.find('"', q1 + 1);
            if (q2 == std::string::npos || q2 >= search_end) return {};
            return data.substr(q1 + 1, q2 - q1 - 1);
        };

        // Find the enclosing object boundaries (approximate)
        auto obj_start = data.rfind('{', pi_pos);
        if (obj_start == std::string::npos) { pos = pi_pos + 1; continue; }

        // Find matching closing brace (handle nested braces for parameter_values)
        i32 depth = 1;
        size_t obj_end = obj_start + 1;
        while (obj_end < data.size() && depth > 0) {
            if (data[obj_end] == '{') ++depth;
            else if (data[obj_end] == '}') --depth;
            ++obj_end;
        }

        std::string plugin_id = extract_str("plugin_identifier", obj_start, obj_end);
        std::string preset_name = extract_str("preset_name", obj_start, obj_end);

        if (!plugin_id.empty() && !preset_name.empty()) {
            OfxPreset preset;
            preset.plugin_identifier = plugin_id;
            preset.preset_name = preset_name;
            preset.category = extract_str("category", obj_start, obj_end);
            preset.description = extract_str("description", obj_start, obj_end);

            // Parse parameter_values sub-object
            auto pv_pos = data.find("\"parameter_values\"", obj_start);
            if (pv_pos != std::string::npos && pv_pos < obj_end) {
                auto pv_brace = data.find('{', pv_pos);
                if (pv_brace != std::string::npos && pv_brace < obj_end) {
                    auto pv_end = data.find('}', pv_brace);
                    if (pv_end != std::string::npos && pv_end < obj_end) {
                        // Extract key-value pairs
                        size_t scan = pv_brace + 1;
                        while (scan < pv_end) {
                            auto kq1 = data.find('"', scan);
                            if (kq1 == std::string::npos || kq1 >= pv_end) break;
                            auto kq2 = data.find('"', kq1 + 1);
                            if (kq2 == std::string::npos || kq2 >= pv_end) break;
                            std::string pkey = data.substr(kq1 + 1, kq2 - kq1 - 1);

                            auto vq1 = data.find('"', kq2 + 1);
                            if (vq1 == std::string::npos || vq1 >= pv_end) break;
                            auto vq2 = data.find('"', vq1 + 1);
                            if (vq2 == std::string::npos || vq2 >= pv_end) break;
                            std::string pval = data.substr(vq1 + 1, vq2 - vq1 - 1);

                            preset.parameter_values[pkey] = pval;
                            scan = vq2 + 1;
                        }
                    }
                }
            }

            presets_[make_key(plugin_id, preset_name)] = std::move(preset);
            ++imported;
        }

        pos = obj_end;
    }

    return imported;
}

Result<void> OfxPresetManager::export_presets(const std::string& path) const {
    std::ofstream ofs(path, std::ios::out | std::ios::trunc);
    if (!ofs.is_open()) {
        return Status::io_error("Cannot open file for writing: " + path, "ofx_preset");
    }

    ofs << "[\n";
    bool first_preset = true;
    for (auto& [key, preset] : presets_) {
        if (!first_preset) ofs << ",\n";
        first_preset = false;

        ofs << "  {\n";
        ofs << "    \"plugin_identifier\": \"" << preset.plugin_identifier << "\",\n";
        ofs << "    \"preset_name\": \"" << preset.preset_name << "\",\n";
        ofs << "    \"category\": \"" << preset.category << "\",\n";
        ofs << "    \"description\": \"" << preset.description << "\",\n";
        ofs << "    \"parameter_values\": {";

        bool first_param = true;
        for (auto& [pk, pv] : preset.parameter_values) {
            if (!first_param) ofs << ",";
            first_param = false;
            ofs << "\n      \"" << pk << "\": \"" << pv << "\"";
        }
        ofs << "\n    }\n";
        ofs << "  }";
    }
    ofs << "\n]\n";

    return Result<void>{};
}

void OfxPresetManager::register_factory_presets() {
    // Blur presets
    save_preset("com.hola.blur", "Soft Focus",
                {{"radius", "5"}, {"mix", "0.7"}});
    save_preset("com.hola.blur", "Heavy Blur",
                {{"radius", "20"}, {"mix", "1.0"}});
    save_preset("com.hola.blur", "Subtle Smooth",
                {{"radius", "2"}, {"mix", "0.5"}});

    // Brightness/Contrast presets
    save_preset("com.hola.brightness_contrast", "Bright Pop",
                {{"brightness", "0.15"}, {"contrast", "0.2"}, {"mix", "1.0"}});
    save_preset("com.hola.brightness_contrast", "Low Key",
                {{"brightness", "-0.2"}, {"contrast", "0.3"}, {"mix", "1.0"}});
    save_preset("com.hola.brightness_contrast", "Flat",
                {{"brightness", "0.0"}, {"contrast", "-0.3"}, {"mix", "1.0"}});

    // Color correction presets
    save_preset("com.hola.color", "Warm Tone",
                {{"color", "1.0,0.9,0.8,1.0"}, {"mix", "0.6"}});
    save_preset("com.hola.color", "Cool Tone",
                {{"color", "0.8,0.9,1.0,1.0"}, {"mix", "0.6"}});

    // Mark factory presets with category
    for (auto& [key, preset] : presets_) {
        if (preset.category.empty()) {
            preset.category = "Factory";
        }
    }
}

i32 OfxPresetManager::preset_count() const {
    return static_cast<i32>(presets_.size());
}

void OfxPresetManager::clear() {
    presets_.clear();
}

} // namespace hola
