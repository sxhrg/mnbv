#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "reduction.h"

#include "dense_vector_internal.h"
#include "simd/dispatch.h"

#include <cmath>
#include <limits>

namespace {

enum class inf_state_t {
    none,
    pos,
    neg,
    mixed,
};

class kahan_accumulator_t {
public:
    void add(double value) {
        const double next = sum_ + value;
        if (std::fabs(sum_) >= std::fabs(value)) {
            compensation_ += (sum_ - next) + value;
        } else {
            compensation_ += (value - next) + sum_;
        }
        sum_ = next;
    }

    double value() const {
        return sum_ + compensation_;
    }

private:
    double sum_ = 0.0;
    double compensation_ = 0.0;
};

void update_inf_state(double value, inf_state_t* state) {
    if (!std::isinf(value) || state == nullptr) {
        return;
    }

    if (value > 0.0) {
        if (*state == inf_state_t::neg) {
            *state = inf_state_t::mixed;
        } else if (*state == inf_state_t::none) {
            *state = inf_state_t::pos;
        }
    } else {
        if (*state == inf_state_t::pos) {
            *state = inf_state_t::mixed;
        } else if (*state == inf_state_t::none) {
            *state = inf_state_t::neg;
        }
    }
}

double finalize_inf_state(inf_state_t state, double finite_value) {
    switch (state) {
        case inf_state_t::pos:
            return std::numeric_limits<double>::infinity();
        case inf_state_t::neg:
            return -std::numeric_limits<double>::infinity();
        case inf_state_t::mixed:
            return std::numeric_limits<double>::quiet_NaN();
        case inf_state_t::none:
        default:
            return finite_value;
    }
}

}  // namespace

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_sum(
    const hala_dense_vector_view_t* x,
    double* out_value
) {
    const hala_status_t status = hala::numeric::detail::validate_const_view(x);
    if (status != HALA_OK) {
        return status;
    }
    if (out_value == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    if (x->length == 0) {
        *out_value = 0.0;
        return HALA_OK;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->sum_f64 != nullptr) {
        *out_value = dispatch->sum_f64(x->data, x->length);
        return HALA_OK;
    }

    inf_state_t inf_state = inf_state_t::none;
    kahan_accumulator_t accumulator;
    for (int64_t i = 0; i < x->length; ++i) {
        const double value = x->data[i];
        if (std::isnan(value)) {
            *out_value = std::numeric_limits<double>::quiet_NaN();
            return HALA_OK;
        }
        if (std::isinf(value)) {
            update_inf_state(value, &inf_state);
            continue;
        }
        accumulator.add(value);
    }

    *out_value = finalize_inf_state(inf_state, accumulator.value());
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_asum(
    const hala_dense_vector_view_t* x,
    double* out_value
) {
    const hala_status_t status = hala::numeric::detail::validate_const_view(x);
    if (status != HALA_OK) {
        return status;
    }
    if (out_value == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    if (x->length == 0) {
        *out_value = 0.0;
        return HALA_OK;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->asum_f64 != nullptr) {
        *out_value = dispatch->asum_f64(x->data, x->length);
        return HALA_OK;
    }

    kahan_accumulator_t accumulator;
    for (int64_t i = 0; i < x->length; ++i) {
        const double value = x->data[i];
        if (std::isnan(value)) {
            *out_value = std::numeric_limits<double>::quiet_NaN();
            return HALA_OK;
        }
        if (std::isinf(value)) {
            *out_value = std::numeric_limits<double>::infinity();
            return HALA_OK;
        }
        accumulator.add(std::fabs(value));
    }

    *out_value = accumulator.value();
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_nrm2(
    const hala_dense_vector_view_t* x,
    double* out_value
) {
    const hala_status_t status = hala::numeric::detail::validate_const_view(x);
    if (status != HALA_OK) {
        return status;
    }
    if (out_value == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    if (x->length == 0) {
        *out_value = 0.0;
        return HALA_OK;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->nrm2_f64 != nullptr) {
        *out_value = dispatch->nrm2_f64(x->data, x->length);
        return HALA_OK;
    }

    double scale = 0.0;
    double sumsq = 1.0;
    for (int64_t i = 0; i < x->length; ++i) {
        const double value = x->data[i];
        if (std::isnan(value)) {
            *out_value = std::numeric_limits<double>::quiet_NaN();
            return HALA_OK;
        }
        if (std::isinf(value)) {
            *out_value = std::numeric_limits<double>::infinity();
            return HALA_OK;
        }

        const double abs_value = std::fabs(value);
        if (abs_value == 0.0) {
            continue;
        }

        if (scale < abs_value) {
            const double ratio = (scale == 0.0) ? 0.0 : (scale / abs_value);
            sumsq = 1.0 + (sumsq * ratio * ratio);
            scale = abs_value;
        } else {
            const double ratio = abs_value / scale;
            sumsq += ratio * ratio;
        }
    }

    *out_value = (scale == 0.0) ? 0.0 : (scale * std::sqrt(sumsq));
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_dot(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    double* out_value
) {
    const hala_status_t x_status = hala::numeric::detail::validate_const_view(x);
    if (x_status != HALA_OK) {
        return x_status;
    }
    const hala_status_t y_status = hala::numeric::detail::validate_const_view(y);
    if (y_status != HALA_OK) {
        return y_status;
    }
    if (out_value == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    if (x->length != y->length) {
        return HALA_ERR_INVALID_ARG;
    }
    if (x->length == 0) {
        *out_value = 0.0;
        return HALA_OK;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->dot_f64 != nullptr) {
        *out_value = dispatch->dot_f64(x->data, y->data, x->length);
        return HALA_OK;
    }

    inf_state_t inf_state = inf_state_t::none;
    kahan_accumulator_t accumulator;
    for (int64_t i = 0; i < x->length; ++i) {
        const double product = x->data[i] * y->data[i];
        if (std::isnan(product)) {
            *out_value = std::numeric_limits<double>::quiet_NaN();
            return HALA_OK;
        }
        if (std::isinf(product)) {
            update_inf_state(product, &inf_state);
            continue;
        }
        accumulator.add(product);
    }

    *out_value = finalize_inf_state(inf_state, accumulator.value());
    return HALA_OK;
}
