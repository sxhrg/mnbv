#include "hola/expr/parameter.h"
#include <cmath>
#include <algorithm>
#include <optional>
#include <sstream>

namespace hola::expr {

// Helper: extract f64 from a ParamValue, returns nullopt if non-numeric
static std::optional<f64> param_to_f64(const ParamValue& v) {
    if (auto* p = std::get_if<f64>(&v)) return *p;
    if (auto* p = std::get_if<f32>(&v)) return static_cast<f64>(*p);
    if (auto* p = std::get_if<i32>(&v)) return static_cast<f64>(*p);
    if (auto* p = std::get_if<i64>(&v)) return static_cast<f64>(*p);
    if (auto* p = std::get_if<bool>(&v)) return *p ? 1.0 : 0.0;
    return std::nullopt;
}

// Helper: create ParamValue from f64, matching the target type
static ParamValue f64_to_param(f64 val, ParamType target) {
    switch (target) {
        case ParamType::Float:  return static_cast<f32>(val);
        case ParamType::Double: return val;
        case ParamType::Int:    return static_cast<i32>(std::round(val));
        case ParamType::Int64:  return static_cast<i64>(std::round(val));
        case ParamType::Bool:   return val != 0.0;
        default:                return val;
    }
}

// Cubic bezier evaluation: given control points P0(0,0), P1(ox,oy), P2(1+ix,1+iy), P3(1,1)
// solve for y at parameter that maps to normalized time t_norm
static f64 cubic_bezier_interp(f64 t_norm, f64 out_tx, f64 out_ty, f64 in_tx, f64 in_ty) {
    // Control points for the bezier curve in normalized [0,1] space
    // P0 = (0, 0), P1 = (out_tx, out_ty), P2 = (1.0 + in_tx, 1.0 + in_ty), P3 = (1, 1)
    f64 p1x = std::fmax(0.0, std::fmin(1.0, out_tx));
    f64 p1y = out_ty;
    f64 p2x = std::fmax(0.0, std::fmin(1.0, 1.0 + in_tx));
    f64 p2y = 1.0 + in_ty;

    // Newton's method to find parameter u where bezier_x(u) = t_norm
    f64 u = t_norm; // initial guess
    for (i32 i = 0; i < 8; ++i) {
        f64 u2 = u * u;
        f64 u3 = u2 * u;
        f64 inv = 1.0 - u;
        f64 inv2 = inv * inv;
        f64 inv3 = inv2 * inv;

        f64 x = inv3 * 0.0 + 3.0 * inv2 * u * p1x + 3.0 * inv * u2 * p2x + u3 * 1.0;
        f64 dx = 3.0 * inv2 * p1x + 6.0 * inv * u * (p2x - p1x) + 3.0 * u2 * (1.0 - p2x);

        if (std::abs(dx) < 1e-12) break;
        u -= (x - t_norm) / dx;
        u = std::fmax(0.0, std::fmin(1.0, u));
    }

    // Evaluate y at parameter u
    f64 inv = 1.0 - u;
    f64 inv2 = inv * inv;
    f64 inv3 = inv2 * inv;
    f64 u2 = u * u;
    f64 u3 = u2 * u;
    return inv3 * 0.0 + 3.0 * inv2 * u * p1y + 3.0 * inv * u2 * p2y + u3 * 1.0;
}

ParamType value_type(const ParamValue& v) {
    return static_cast<ParamType>(v.index());
}

std::string type_name(ParamType t) {
    switch (t) {
        case ParamType::None:        return "None";
        case ParamType::Bool:        return "Bool";
        case ParamType::Int:         return "Int";
        case ParamType::Int64:       return "Int64";
        case ParamType::Float:       return "Float";
        case ParamType::Double:      return "Double";
        case ParamType::String:      return "String";
        case ParamType::FloatArray:  return "FloatArray";
        case ParamType::DoubleArray: return "DoubleArray";
    }
    return "Unknown";
}

bool is_numeric_value(const ParamValue& v) {
    return std::holds_alternative<bool>(v) ||
           std::holds_alternative<i32>(v) ||
           std::holds_alternative<i64>(v) ||
           std::holds_alternative<f32>(v) ||
           std::holds_alternative<f64>(v);
}

Result<f64> value_to_f64(const ParamValue& v) {
    if (auto numeric = param_to_f64(v)) {
        return numeric.value();
    }
    return Status::invalid_argument(
        "ParamValue is not numeric: " + type_name(value_type(v)),
        "expr");
}

ParamValue cast_numeric_value(f64 value, ParamType target) {
    return f64_to_param(value, target == ParamType::None ? ParamType::Double : target);
}

std::string value_to_string(const ParamValue& v) {
    std::ostringstream oss;

    if (std::holds_alternative<std::monostate>(v)) {
        return "null";
    }
    if (auto* value = std::get_if<bool>(&v)) {
        return *value ? "true" : "false";
    }
    if (auto* value = std::get_if<i32>(&v)) {
        oss << *value;
        return oss.str();
    }
    if (auto* value = std::get_if<i64>(&v)) {
        oss << *value;
        return oss.str();
    }
    if (auto* value = std::get_if<f32>(&v)) {
        oss << *value;
        return oss.str();
    }
    if (auto* value = std::get_if<f64>(&v)) {
        oss << *value;
        return oss.str();
    }
    if (auto* value = std::get_if<std::string>(&v)) {
        return *value;
    }
    if (auto* values = std::get_if<std::vector<f32>>(&v)) {
        oss << "[";
        for (size_t i = 0; i < values->size(); ++i) {
            if (i != 0) {
                oss << ",";
            }
            oss << (*values)[i];
        }
        oss << "]";
        return oss.str();
    }
    if (auto* values = std::get_if<std::vector<f64>>(&v)) {
        oss << "[";
        for (size_t i = 0; i < values->size(); ++i) {
            if (i != 0) {
                oss << ",";
            }
            oss << (*values)[i];
        }
        oss << "]";
        return oss.str();
    }

    return {};
}

bool values_equal(const ParamValue& lhs, const ParamValue& rhs, f64 epsilon) {
    if (lhs.index() == rhs.index()) {
        if (std::holds_alternative<std::monostate>(lhs)) {
            return true;
        }
        if (auto* value = std::get_if<bool>(&lhs)) {
            return *value == std::get<bool>(rhs);
        }
        if (auto* value = std::get_if<i32>(&lhs)) {
            return *value == std::get<i32>(rhs);
        }
        if (auto* value = std::get_if<i64>(&lhs)) {
            return *value == std::get<i64>(rhs);
        }
        if (auto* value = std::get_if<f32>(&lhs)) {
            return std::abs(static_cast<f64>(*value) - static_cast<f64>(std::get<f32>(rhs))) <= epsilon;
        }
        if (auto* value = std::get_if<f64>(&lhs)) {
            return std::abs(*value - std::get<f64>(rhs)) <= epsilon;
        }
        if (auto* value = std::get_if<std::string>(&lhs)) {
            return *value == std::get<std::string>(rhs);
        }
        if (auto* values = std::get_if<std::vector<f32>>(&lhs)) {
            const auto& other = std::get<std::vector<f32>>(rhs);
            if (values->size() != other.size()) {
                return false;
            }
            for (size_t i = 0; i < values->size(); ++i) {
                if (std::abs(static_cast<f64>((*values)[i]) - static_cast<f64>(other[i])) > epsilon) {
                    return false;
                }
            }
            return true;
        }
        if (auto* values = std::get_if<std::vector<f64>>(&lhs)) {
            const auto& other = std::get<std::vector<f64>>(rhs);
            if (values->size() != other.size()) {
                return false;
            }
            for (size_t i = 0; i < values->size(); ++i) {
                if (std::abs((*values)[i] - other[i]) > epsilon) {
                    return false;
                }
            }
            return true;
        }
    }

    if (is_numeric_value(lhs) && is_numeric_value(rhs)) {
        const auto left = value_to_f64(lhs);
        const auto right = value_to_f64(rhs);
        return left.ok() && right.ok() &&
               std::abs(left.value() - right.value()) <= epsilon;
    }

    return false;
}

Parameter::Parameter(std::string name, ParamValue default_value)
    : name_(std::move(name))
    , type_(value_type(default_value))
    , current_(default_value)
    , default_(std::move(default_value))
{}

void Parameter::set_value(ParamValue v) {
    current_ = std::move(v);
    on_changed.emit(current_);
}

void Parameter::reset_to_default() {
    current_ = default_;
    on_changed.emit(current_);
}

void Parameter::set_range(f64 min_val, f64 max_val) {
    range_min_ = min_val;
    range_max_ = max_val;
    has_range_ = true;
}

bool Parameter::get_bool(bool def) const {
    if (auto* p = std::get_if<bool>(&current_)) return *p;
    return def;
}

i32 Parameter::get_i32(i32 def) const {
    if (auto* p = std::get_if<i32>(&current_)) return *p;
    if (auto* p = std::get_if<i64>(&current_)) return static_cast<i32>(*p);
    return def;
}

f64 Parameter::get_f64(f64 def) const {
    if (auto* p = std::get_if<f64>(&current_)) return *p;
    if (auto* p = std::get_if<f32>(&current_)) return static_cast<f64>(*p);
    if (auto* p = std::get_if<i32>(&current_)) return static_cast<f64>(*p);
    if (auto* p = std::get_if<i64>(&current_)) return static_cast<f64>(*p);
    return def;
}

f32 Parameter::get_f32(f32 def) const {
    if (auto* p = std::get_if<f32>(&current_)) return *p;
    if (auto* p = std::get_if<f64>(&current_)) return static_cast<f32>(*p);
    if (auto* p = std::get_if<i32>(&current_)) return static_cast<f32>(*p);
    return def;
}

std::string Parameter::get_string(std::string_view def) const {
    if (auto* p = std::get_if<std::string>(&current_)) return *p;
    return std::string(def);
}

// ---- Keyframe methods ----

void Parameter::add_keyframe(Keyframe kf) {
    // Remove existing keyframe at same time
    keyframes_.erase(
        std::remove_if(keyframes_.begin(), keyframes_.end(),
            [&](const Keyframe& k) { return std::abs(k.time - kf.time) < 1e-12; }),
        keyframes_.end());
    keyframes_.push_back(std::move(kf));
    std::sort(keyframes_.begin(), keyframes_.end(),
        [](const Keyframe& a, const Keyframe& b) { return a.time < b.time; });
}

void Parameter::remove_keyframe(f64 time) {
    keyframes_.erase(
        std::remove_if(keyframes_.begin(), keyframes_.end(),
            [&](const Keyframe& k) { return std::abs(k.time - time) < 1e-12; }),
        keyframes_.end());
}

void Parameter::clear_keyframes() {
    keyframes_.clear();
}

bool Parameter::has_keyframes() const {
    return !keyframes_.empty();
}

i32 Parameter::keyframe_count() const {
    return static_cast<i32>(keyframes_.size());
}

const std::vector<Keyframe>& Parameter::keyframes() const {
    return keyframes_;
}

ParamValue Parameter::evaluate_at(f64 time) const {
    if (keyframes_.empty()) return current_;
    if (keyframes_.size() == 1) return keyframes_[0].value;

    // Before first keyframe
    if (time <= keyframes_.front().time) return keyframes_.front().value;
    // After last keyframe
    if (time >= keyframes_.back().time) return keyframes_.back().value;

    // Find surrounding keyframes
    size_t idx = 0;
    for (size_t i = 0; i + 1 < keyframes_.size(); ++i) {
        if (time >= keyframes_[i].time && time <= keyframes_[i + 1].time) {
            idx = i;
            break;
        }
    }

    const Keyframe& kf0 = keyframes_[idx];
    const Keyframe& kf1 = keyframes_[idx + 1];

    // For non-numeric types, always use Constant interpolation
    auto v0 = param_to_f64(kf0.value);
    auto v1 = param_to_f64(kf1.value);
    if (!v0 || !v1) return kf0.value;

    f64 a = v0.value();
    f64 b = v1.value();

    switch (kf0.interpolation) {
        case Keyframe::Interp::Constant:
            return f64_to_param(a, type_);

        case Keyframe::Interp::Linear: {
            f64 dt = kf1.time - kf0.time;
            if (dt < 1e-12) return f64_to_param(a, type_);
            f64 t = (time - kf0.time) / dt;
            return f64_to_param(a + (b - a) * t, type_);
        }

        case Keyframe::Interp::Bezier: {
            f64 dt = kf1.time - kf0.time;
            if (dt < 1e-12) return f64_to_param(a, type_);
            f64 t_norm = (time - kf0.time) / dt;
            f64 blend = cubic_bezier_interp(t_norm,
                kf0.out_tangent_x, kf0.out_tangent_y,
                kf1.in_tangent_x, kf1.in_tangent_y);
            return f64_to_param(a + (b - a) * blend, type_);
        }
    }

    return f64_to_param(a, type_);
}

// ---- ParameterGroup ----

ParameterGroup::ParameterGroup(std::string name)
    : name_(std::move(name))
{}

Parameter& ParameterGroup::add(std::string name, ParamValue default_value) {
    params_.push_back(std::make_unique<Parameter>(std::move(name), std::move(default_value)));
    return *params_.back();
}

Parameter* ParameterGroup::find(std::string_view name) {
    for (auto& p : params_) {
        if (p->name() == name) return p.get();
    }
    return nullptr;
}

const Parameter* ParameterGroup::find(std::string_view name) const {
    for (auto& p : params_) {
        if (p->name() == name) return p.get();
    }
    return nullptr;
}

} // namespace hola::expr
