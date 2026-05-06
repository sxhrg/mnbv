#include "hola/expr/presets.h"
#include <algorithm>
#include <unordered_set>

namespace hola::expr {

ExprPresetLibrary& ExprPresetLibrary::instance() {
    static ExprPresetLibrary lib;
    return lib;
}

void ExprPresetLibrary::add(ExprPreset preset) {
    presets_.push_back(std::move(preset));
}

const ExprPreset* ExprPresetLibrary::find(std::string_view name) const {
    for (auto& p : presets_) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

std::vector<const ExprPreset*> ExprPresetLibrary::in_category(std::string_view category) const {
    std::vector<const ExprPreset*> result;
    for (auto& p : presets_) {
        if (p.category == category) result.push_back(&p);
    }
    return result;
}

std::vector<std::string> ExprPresetLibrary::categories() const {
    std::vector<std::string> result;
    std::unordered_set<std::string> seen;
    for (auto& p : presets_) {
        if (seen.insert(p.category).second) {
            result.push_back(p.category);
        }
    }
    return result;
}

std::vector<const ExprPreset*> ExprPresetLibrary::all() const {
    std::vector<const ExprPreset*> result;
    result.reserve(presets_.size());
    for (auto& p : presets_) {
        result.push_back(&p);
    }
    return result;
}

i32 ExprPresetLibrary::count() const {
    return static_cast<i32>(presets_.size());
}

void ExprPresetLibrary::clear() {
    presets_.clear();
}

void ExprPresetLibrary::register_builtins() {
    // Motion presets
    add({"wiggle", "Motion", "Wiggle/vibrate effect using sine wave",
         "value + sin(time * frequency * 2 * 3.14159) * amplitude",
         {"frequency", "amplitude"}});

    add({"bounce", "Motion", "Bouncing motion using absolute sine",
         "abs(sin(time * speed * 3.14159)) * height",
         {"speed", "height"}});

    add({"loop_cycle", "Motion", "Looping cycle over a duration",
         "value + fract(time / duration) * range",
         {"duration", "range"}});

    add({"spring_back", "Motion", "Spring-back easing with damping",
         "value * (1 - exp(-time * damping) * cos(time * frequency * 6.28))",
         {"damping", "frequency"}});

    // Oscillation presets
    add({"sine_wave", "Oscillation", "Sine wave oscillation",
         "sin(time * frequency * 6.28318) * amplitude + offset",
         {"frequency", "amplitude", "offset"}});

    add({"sawtooth", "Oscillation", "Sawtooth wave",
         "fract(time * frequency) * amplitude",
         {"frequency", "amplitude"}});

    add({"square_wave", "Oscillation", "Square wave using step function",
         "step(0.5, fract(time * frequency)) * amplitude",
         {"frequency", "amplitude"}});

    add({"triangle_wave", "Oscillation", "Triangle wave oscillation",
         "abs(fract(time * frequency) * 2 - 1) * amplitude",
         {"frequency", "amplitude"}});

    // Random presets
    add({"random_hold", "Random", "Random value held per frequency step",
         "random(floor(time * frequency)) * amplitude",
         {"frequency", "amplitude"}});

    add({"noise_smooth", "Random", "Smooth noise based on time",
         "noise(time * frequency) * amplitude",
         {"frequency", "amplitude"}});

    // Utility presets
    add({"clamp_range", "Utility", "Clamp value to a range",
         "clamp(value, min_val, max_val)",
         {"min_val", "max_val"}});

    add({"remap_range", "Utility", "Remap value from one range to another",
         "lerp(out_min, out_max, (value - in_min) / (in_max - in_min))",
         {"in_min", "in_max", "out_min", "out_max"}});

    add({"step_function", "Utility", "Step function with threshold",
         "value > threshold ? on_value : off_value",
         {"threshold", "on_value", "off_value"}});

    add({"smooth_step", "Utility", "Smooth step transition between edges",
         "smoothstep(edge0, edge1, time)",
         {"edge0", "edge1"}});
}

} // namespace hola::expr
