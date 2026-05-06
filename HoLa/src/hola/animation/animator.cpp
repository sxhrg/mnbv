#include "hola/animation/animator.h"

#include <algorithm>

namespace hola {

Animator::Animator() : root_object_id_(StableId::generate()) {
    ensure_root_object();
    model_.on_value_changed.connect([this](const expr::ParameterAddress& address,
                                           const expr::ParamValue& value) {
        const auto numeric = expr::value_to_f64(value);
        if (numeric.ok()) {
            on_value_changed.emit(address.parameter, numeric.value());
        }
    });
}

void Animator::bind(std::string_view param_name, AnimCurve curve) {
    ensure_root_object();
    const auto address = make_address(param_name);
    if (!model_.has_channel(address)) {
        (void)model_.ensure_channel(address, f64(0.0), expr::ParamType::Double, std::string(param_name));
    }
    (void)model_.set_curve(address, std::move(curve));
}

void Animator::bind_expression(std::string_view param_name, std::string_view expression_text) {
    ensure_root_object();
    const auto address = make_address(param_name);
    if (!model_.has_channel(address)) {
        (void)model_.ensure_channel(address, f64(0.0), expr::ParamType::Double, std::string(param_name));
    }
    (void)model_.set_expression(address, expression_text);
}

Result<void> Animator::apply_preset(const AnimPreset& preset, f64 start_time) {
    for (const auto& [prop_name, curve] : preset.curves) {
        AnimCurve shifted(curve.name());
        for (const auto& point : curve.points()) {
            CurvePoint shifted_point = point;
            shifted_point.time += start_time;
            shifted.add_point(shifted_point);
        }
        shifted.set_pre_extrapolation(curve.pre_extrapolation());
        shifted.set_post_extrapolation(curve.post_extrapolation());
        bind(prop_name, std::move(shifted));
    }
    return {};
}

void Animator::evaluate(f64 time) {
    current_time_ = time;
    animation::EvaluationOptions options;
    options.time = time;
    options.recover_on_error = true;
    (void)model_.evaluate(options);
}

f64 Animator::get_value(std::string_view param_name) const {
    const auto value = model_.value_of(make_address(param_name));
    if (!value.ok()) {
        return 0.0;
    }

    const auto numeric = expr::value_to_f64(value.value());
    return numeric.ok() ? numeric.value() : 0.0;
}

bool Animator::is_animated(std::string_view param_name) const {
    return model_.has_channel(make_address(param_name));
}

void Animator::remove(std::string_view param_name) {
    (void)model_.remove_channel(make_address(param_name));
}

std::vector<std::string> Animator::animated_params() const {
    std::vector<std::string> result;
    for (const auto& address : model_.all_addresses()) {
        if (address.owner_id == root_object_id_) {
            result.push_back(address.parameter);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

void Animator::clear() {
    (void)model_.clear_object(root_object_id_);
    current_time_ = 0.0;
}

expr::ParameterAddress Animator::make_address(std::string_view param_name) const {
    return expr::ParameterAddress{
        root_object_id_,
        "animator",
        std::string(param_name),
    };
}

void Animator::ensure_root_object() {
    if (!model_.contains(root_object_id_)) {
        model_.create_object("Animator", "animation.animator", root_object_id_);
    }
}

} // namespace hola
