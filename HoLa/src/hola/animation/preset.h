#pragma once
#include "hola/animation/curve_editor.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

namespace hola {

// An animation preset (collection of named curves)
struct AnimPreset {
    std::string name;
    std::string category;       // "In", "Out", "Emphasis", "Motion", etc.
    std::string description;
    f64 duration = 1.0;         // default duration in seconds
    std::unordered_map<std::string, AnimCurve> curves; // property_name -> curve
};

// Built-in easing presets
namespace easing {
    AnimCurve linear(f64 duration = 1.0);
    AnimCurve ease_in(f64 duration = 1.0);
    AnimCurve ease_out(f64 duration = 1.0);
    AnimCurve ease_in_out(f64 duration = 1.0);
    AnimCurve bounce_out(f64 duration = 1.0);
    AnimCurve elastic_out(f64 duration = 1.0);
    AnimCurve overshoot(f64 duration = 1.0);
}

// Preset library
class PresetLibrary {
public:
    static PresetLibrary& instance();

    void add_preset(AnimPreset preset);
    const AnimPreset* find(std::string_view name) const;
    std::vector<const AnimPreset*> presets_in_category(std::string_view category) const;
    std::vector<std::string> categories() const;
    std::vector<const AnimPreset*> all_presets() const;

    // Register built-in presets
    void register_builtins();

    // Save/load custom presets
    Result<void> save_preset(const AnimPreset& preset, std::string_view path) const;
    Result<AnimPreset> load_preset(std::string_view path) const;

    i32 preset_count() const;
    void clear();

private:
    PresetLibrary() = default;
    std::vector<AnimPreset> presets_;
};

// Motion presets (common animation patterns)
namespace motion_presets {
    AnimPreset fade_in(f64 duration = 0.5);
    AnimPreset fade_out(f64 duration = 0.5);
    AnimPreset slide_in_left(f64 duration = 0.5);
    AnimPreset slide_in_right(f64 duration = 0.5);
    AnimPreset slide_in_up(f64 duration = 0.5);
    AnimPreset slide_in_down(f64 duration = 0.5);
    AnimPreset scale_up(f64 duration = 0.5);
    AnimPreset scale_down(f64 duration = 0.5);
    AnimPreset spin_in(f64 duration = 0.5);
    AnimPreset pop_in(f64 duration = 0.3);      // scale with overshoot
    AnimPreset typewriter(f64 char_delay = 0.05);
}

} // namespace hola
