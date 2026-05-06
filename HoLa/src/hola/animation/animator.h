#pragma once
#include "hola/animation/object_model.h"
#include "hola/animation/curve_editor.h"
#include "hola/animation/preset.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>

namespace hola {

// Binds animation curves to parameters
class Animator {
public:
    Animator();

    // Bind a curve to a parameter
    void bind(std::string_view param_name, AnimCurve curve);

    // Bind an expression to a parameter
    void bind_expression(std::string_view param_name, std::string_view expression_text);

    // Apply a preset to a set of parameters
    Result<void> apply_preset(const AnimPreset& preset, f64 start_time = 0);

    // Evaluate all bindings at a given time
    void evaluate(f64 time);

    // Get the current value of a parameter
    f64 get_value(std::string_view param_name) const;

    // Check if a parameter is animated
    bool is_animated(std::string_view param_name) const;

    // Remove animation from a parameter
    void remove(std::string_view param_name);

    // Get all animated parameter names
    std::vector<std::string> animated_params() const;

    // Clear all animations
    void clear();

    // Signal when values change
    Signal<std::string_view, f64> on_value_changed; // param_name, new_value

private:
    expr::ParameterAddress make_address(std::string_view param_name) const;
    void ensure_root_object();

    animation::ObjectModel model_;
    StableId root_object_id_;
    f64 current_time_ = 0;
};

} // namespace hola
