#pragma once

#include "hola/algo/types.h"

namespace hola::algo {

[[nodiscard]] f64 gamma_fn(f64 x) noexcept;
[[nodiscard]] f64 log_gamma(f64 x) noexcept;
[[nodiscard]] f64 beta_fn(f64 a, f64 b) noexcept;
[[nodiscard]] f64 erf(f64 x) noexcept;
[[nodiscard]] f64 erfc(f64 x) noexcept;
[[nodiscard]] f64 sigmoid(f64 x) noexcept;
[[nodiscard]] f64 sinc(f64 x) noexcept;

// Modified Bessel function of the first kind, order zero.
[[nodiscard]] f64 bessel_i0(f64 x) noexcept;
[[nodiscard]] f64 lanczos_kernel(f64 x, i32 lobes) noexcept;
[[nodiscard]] f64 mitchell_netravali(f64 x,
                                     f64 b = 1.0 / 3.0,
                                     f64 c = 1.0 / 3.0) noexcept;
[[nodiscard]] f64 kaiser_window_ratio(f64 ratio, f64 beta) noexcept;
[[nodiscard]] f64 kaiser_window_sample(i32 index, i32 size, f64 beta) noexcept;

} // namespace hola::algo
