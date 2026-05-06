#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <variant>
#include <vector>
#include <memory>
#include <functional>
#include <algorithm>

namespace hola::expr {

// Parameter value types
using ParamValue = std::variant<
    std::monostate,  // null/unset
    bool,
    i32,
    i64,
    f32,
    f64,
    std::string,
    std::vector<f32>,  // float array (e.g., color RGBA)
    std::vector<f64>   // double array
>;

enum class ParamType : u8 {
    None, Bool, Int, Int64, Float, Double, String, FloatArray, DoubleArray
};

ParamType value_type(const ParamValue& v);
std::string type_name(ParamType t);
bool is_numeric_value(const ParamValue& v);
Result<f64> value_to_f64(const ParamValue& v);
ParamValue cast_numeric_value(f64 value, ParamType target);
std::string value_to_string(const ParamValue& v);
bool values_equal(const ParamValue& lhs, const ParamValue& rhs, f64 epsilon = 1e-9);

// Keyframe for animation
struct Keyframe {
    f64 time = 0.0;
    ParamValue value;
    enum class Interp { Constant, Linear, Bezier } interpolation = Interp::Linear;
    f64 in_tangent_x = -0.1, in_tangent_y = 0.0;
    f64 out_tangent_x = 0.1, out_tangent_y = 0.0;
};

// A single animatable parameter
class Parameter {
public:
    Parameter(std::string name, ParamValue default_value);

    const std::string& name() const { return name_; }
    ParamType type() const { return type_; }

    // Get/set current value
    const ParamValue& value() const { return current_; }
    void set_value(ParamValue v);

    // Default value
    const ParamValue& default_value() const { return default_; }
    void reset_to_default();

    // Range constraints (for numeric types)
    void set_range(f64 min_val, f64 max_val);
    f64 range_min() const { return range_min_; }
    f64 range_max() const { return range_max_; }
    bool has_range() const { return has_range_; }

    // Display hints
    void set_display_name(std::string name) { display_name_ = std::move(name); }
    const std::string& display_name() const { return display_name_.empty() ? name_ : display_name_; }

    // Change notification
    Signal<const ParamValue&> on_changed;

    // Typed getters with defaults
    bool get_bool(bool def = false) const;
    i32 get_i32(i32 def = 0) const;
    f64 get_f64(f64 def = 0.0) const;
    f32 get_f32(f32 def = 0.0f) const;
    std::string get_string(std::string_view def = "") const;

    // Keyframe animation
    void add_keyframe(Keyframe kf);
    void remove_keyframe(f64 time);
    void clear_keyframes();
    bool has_keyframes() const;
    i32 keyframe_count() const;
    const std::vector<Keyframe>& keyframes() const;
    ParamValue evaluate_at(f64 time) const;

private:
    std::string name_;
    std::string display_name_;
    ParamType type_;
    ParamValue current_;
    ParamValue default_;
    f64 range_min_ = 0.0;
    f64 range_max_ = 1.0;
    bool has_range_ = false;
    std::vector<Keyframe> keyframes_;
};

// Parameter group (collection of parameters for a node/effect)
class ParameterGroup {
public:
    explicit ParameterGroup(std::string name);

    Parameter& add(std::string name, ParamValue default_value);
    Parameter* find(std::string_view name);
    const Parameter* find(std::string_view name) const;

    const std::string& name() const { return name_; }
    const std::vector<std::unique_ptr<Parameter>>& params() const { return params_; }
    i32 count() const { return static_cast<i32>(params_.size()); }

private:
    std::string name_;
    std::vector<std::unique_ptr<Parameter>> params_;
};

} // namespace hola::expr
