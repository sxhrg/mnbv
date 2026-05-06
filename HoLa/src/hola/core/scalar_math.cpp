// hola/core/scalar_math.cpp - special function implementations
#include "hola/algo/special_functions.h"
#include "hola/core/scalar_math.h"

namespace hola::math {

double gamma_fn(double x) noexcept {
    return algo::gamma_fn(x);
}

double log_gamma(double x) noexcept {
    return algo::log_gamma(x);
}

double beta_fn(double a, double b) noexcept {
    return algo::beta_fn(a, b);
}

double erf(double x) noexcept {
    return algo::erf(x);
}

double erfc(double x) noexcept {
    return algo::erfc(x);
}

double sinc(double x) noexcept {
    return algo::sinc(x);
}

double sigmoid(double x) noexcept {
    return algo::sigmoid(x);
}

} // namespace hola::math
