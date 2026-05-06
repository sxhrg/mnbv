//! Windows-first SIMD-friendly numeric fallbacks.
//!
//! The Rust crate mirrors the native dense-core contract with deterministic
//! scalar kernels:
//! - reductions use compensated accumulation and explicit NaN/Inf handling
//! - norms use scaling to avoid overflow and underflow
//! - buffer transforms stay allocation-free except for the caller-owned output

use core::ptr;

#[derive(Debug, Clone, Copy)]
pub struct SimdCapabilities {
    pub has_sse2: bool,
    pub has_avx: bool,
    pub has_avx2: bool,
    pub has_avx512f: bool,
    pub has_fma: bool,
}

impl SimdCapabilities {
    #[must_use]
    pub fn detect() -> Self {
        #[cfg(any(target_arch = "x86", target_arch = "x86_64"))]
        {
            Self {
                has_sse2: cfg!(target_arch = "x86_64")
                    || std::arch::is_x86_feature_detected!("sse2"),
                has_avx: std::arch::is_x86_feature_detected!("avx"),
                has_avx2: std::arch::is_x86_feature_detected!("avx2"),
                has_avx512f: std::arch::is_x86_feature_detected!("avx512f"),
                has_fma: std::arch::is_x86_feature_detected!("fma"),
            }
        }
        #[cfg(not(any(target_arch = "x86", target_arch = "x86_64")))]
        {
            Self {
                has_sse2: false,
                has_avx: false,
                has_avx2: false,
                has_avx512f: false,
                has_fma: false,
            }
        }
    }

    #[must_use]
    pub fn best_width(&self) -> usize {
        if self.has_avx512f {
            8
        } else if self.has_avx2 || self.has_avx {
            4
        } else if self.has_sse2 {
            2
        } else {
            1
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum InfState {
    None,
    Pos,
    Neg,
    Mixed,
}

#[derive(Debug, Clone, Copy, Default)]
struct KahanAccumulator {
    sum: f64,
    compensation: f64,
}

impl KahanAccumulator {
    fn add(&mut self, value: f64) {
        let next = self.sum + value;
        if self.sum.abs() >= value.abs() {
            self.compensation += (self.sum - next) + value;
        } else {
            self.compensation += (value - next) + self.sum;
        }
        self.sum = next;
    }

    fn value(self) -> f64 {
        self.sum + self.compensation
    }
}

fn update_inf_state(value: f64, state: &mut InfState) {
    if !value.is_infinite() {
        return;
    }

    if value.is_sign_positive() {
        *state = match *state {
            InfState::Neg => InfState::Mixed,
            InfState::None => InfState::Pos,
            other => other,
        };
    } else {
        *state = match *state {
            InfState::Pos => InfState::Mixed,
            InfState::None => InfState::Neg,
            other => other,
        };
    }
}

fn finalize_inf_state(state: InfState, finite_value: f64) -> f64 {
    match state {
        InfState::Pos => f64::INFINITY,
        InfState::Neg => f64::NEG_INFINITY,
        InfState::Mixed => f64::NAN,
        InfState::None => finite_value,
    }
}

fn common_len2(left: usize, right: usize) -> usize {
    left.min(right)
}

fn common_len3(first: usize, second: usize, third: usize) -> usize {
    first.min(second).min(third)
}

#[must_use]
pub fn simd_sum_f64(data: &[f64]) -> f64 {
    if data.is_empty() {
        return 0.0;
    }

    let mut inf_state = InfState::None;
    let mut lane_accumulators = [KahanAccumulator::default(); 4];
    let mut tail_accumulator = KahanAccumulator::default();

    let mut chunks = data.chunks_exact(4);
    for chunk in &mut chunks {
        for (lane, &value) in chunk.iter().enumerate() {
            if value.is_nan() {
                return f64::NAN;
            }
            if value.is_infinite() {
                update_inf_state(value, &mut inf_state);
                continue;
            }
            lane_accumulators[lane].add(value);
        }
    }

    for &value in chunks.remainder() {
        if value.is_nan() {
            return f64::NAN;
        }
        if value.is_infinite() {
            update_inf_state(value, &mut inf_state);
            continue;
        }
        tail_accumulator.add(value);
    }

    for accumulator in lane_accumulators {
        tail_accumulator.add(accumulator.value());
    }

    finalize_inf_state(inf_state, tail_accumulator.value())
}

#[must_use]
pub fn simd_asum_f64(data: &[f64]) -> f64 {
    if data.is_empty() {
        return 0.0;
    }

    let mut lane_accumulators = [KahanAccumulator::default(); 4];
    let mut tail_accumulator = KahanAccumulator::default();

    let mut chunks = data.chunks_exact(4);
    for chunk in &mut chunks {
        for (lane, &value) in chunk.iter().enumerate() {
            if value.is_nan() {
                return f64::NAN;
            }
            if value.is_infinite() {
                return f64::INFINITY;
            }
            lane_accumulators[lane].add(value.abs());
        }
    }

    for &value in chunks.remainder() {
        if value.is_nan() {
            return f64::NAN;
        }
        if value.is_infinite() {
            return f64::INFINITY;
        }
        tail_accumulator.add(value.abs());
    }

    for accumulator in lane_accumulators {
        tail_accumulator.add(accumulator.value());
    }

    tail_accumulator.value()
}

#[must_use]
pub fn simd_dot_f64(left: &[f64], right: &[f64]) -> f64 {
    let n = common_len2(left.len(), right.len());
    if n == 0 {
        return 0.0;
    }

    let mut inf_state = InfState::None;
    let mut lane_accumulators = [KahanAccumulator::default(); 4];
    let mut tail_accumulator = KahanAccumulator::default();

    let lhs = &left[..n];
    let rhs = &right[..n];
    let mut left_chunks = lhs.chunks_exact(4);
    let mut right_chunks = rhs.chunks_exact(4);

    for (left_chunk, right_chunk) in (&mut left_chunks).zip(&mut right_chunks) {
        for lane in 0..4 {
            let product = left_chunk[lane] * right_chunk[lane];
            if product.is_nan() {
                return f64::NAN;
            }
            if product.is_infinite() {
                update_inf_state(product, &mut inf_state);
                continue;
            }
            lane_accumulators[lane].add(product);
        }
    }

    for (&left_value, &right_value) in left_chunks.remainder().iter().zip(right_chunks.remainder())
    {
        let product = left_value * right_value;
        if product.is_nan() {
            return f64::NAN;
        }
        if product.is_infinite() {
            update_inf_state(product, &mut inf_state);
            continue;
        }
        tail_accumulator.add(product);
    }

    for accumulator in lane_accumulators {
        tail_accumulator.add(accumulator.value());
    }

    finalize_inf_state(inf_state, tail_accumulator.value())
}

#[must_use]
pub fn simd_nrm2_f64(data: &[f64]) -> f64 {
    if data.is_empty() {
        return 0.0;
    }

    let mut scale = 0.0;
    let mut sumsq = 1.0;
    for &value in data {
        if value.is_nan() {
            return f64::NAN;
        }
        if value.is_infinite() {
            return f64::INFINITY;
        }

        let abs_value = value.abs();
        if abs_value == 0.0 {
            continue;
        }

        if scale < abs_value {
            let ratio = if scale == 0.0 { 0.0 } else { scale / abs_value };
            sumsq = 1.0 + (sumsq * ratio * ratio);
            scale = abs_value;
        } else {
            let ratio = abs_value / scale;
            sumsq += ratio * ratio;
        }
    }

    if scale == 0.0 {
        0.0
    } else {
        scale * sumsq.sqrt()
    }
}

pub fn simd_copy_f64(source: &[f64], target: &mut [f64]) {
    let n = common_len2(source.len(), target.len());
    if n == 0 {
        return;
    }

    // `ptr::copy` matches the C fallback's memmove-style overlap semantics.
    unsafe {
        ptr::copy(source.as_ptr(), target.as_mut_ptr(), n);
    }
}

pub fn simd_scal_f64(alpha: f64, data: &mut [f64]) {
    for value in data {
        *value *= alpha;
    }
}

pub fn simd_axpy_f64(alpha: f64, x: &[f64], y: &mut [f64]) {
    let n = common_len2(x.len(), y.len());
    for i in 0..n {
        y[i] += alpha * x[i];
    }
}

#[must_use]
pub fn simd_max_f64(data: &[f64]) -> f64 {
    if data.is_empty() {
        return -1.0e308;
    }

    let mut best = data[0];
    if best.is_nan() {
        return f64::NAN;
    }

    for &value in &data[1..] {
        if value.is_nan() {
            return f64::NAN;
        }
        if value > best {
            best = value;
        }
    }
    best
}

#[must_use]
pub fn simd_min_f64(data: &[f64]) -> f64 {
    if data.is_empty() {
        return 1.0e308;
    }

    let mut best = data[0];
    if best.is_nan() {
        return f64::NAN;
    }

    for &value in &data[1..] {
        if value.is_nan() {
            return f64::NAN;
        }
        if value < best {
            best = value;
        }
    }
    best
}

pub fn simd_vmul_f64(left: &[f64], right: &[f64], out: &mut [f64]) {
    let n = common_len3(left.len(), right.len(), out.len());
    for i in 0..n {
        out[i] = left[i] * right[i];
    }
}

pub fn simd_vadd_f64(left: &[f64], right: &[f64], out: &mut [f64]) {
    let n = common_len3(left.len(), right.len(), out.len());
    for i in 0..n {
        out[i] = left[i] + right[i];
    }
}

pub fn simd_fill_f64(value: f64, out: &mut [f64]) {
    for slot in out {
        *slot = value;
    }
}

#[must_use]
pub fn simd_kahan_sum_f64(data: &[f64]) -> f64 {
    if data.is_empty() {
        return 0.0;
    }

    let mut inf_state = InfState::None;
    let mut accumulator = KahanAccumulator::default();
    for &value in data {
        if value.is_nan() {
            return f64::NAN;
        }
        if value.is_infinite() {
            update_inf_state(value, &mut inf_state);
            continue;
        }
        accumulator.add(value);
    }

    finalize_inf_state(inf_state, accumulator.value())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reductions_match_reference_math() {
        let x = [1.0, -2.0, 3.5, 4.0, -0.5];
        let y = [2.0, 0.5, -1.0, 1.5, 4.0];

        assert!((simd_sum_f64(&x) - 6.0).abs() < 1e-12);
        assert!((simd_asum_f64(&x) - 11.0).abs() < 1e-12);
        assert!((simd_dot_f64(&x, &y) - 1.5).abs() < 1e-12);
        assert!((simd_nrm2_f64(&x) - 33.5_f64.sqrt()).abs() < 1e-12);
    }

    #[test]
    fn vector_kernels_transform_buffers_in_place() {
        let src = [1.0, -2.0, 3.5, 4.0];
        let rhs = [2.0, 3.0, -1.0, 0.5];
        let mut copied = [0.0; 4];
        let mut scaled = src;
        let mut axpy_target = [4.0, 5.0, 6.0, 7.0];
        let mut multiplied = [0.0; 4];
        let mut added = [0.0; 4];
        let mut filled = [1.0, 2.0, 3.0, 4.0];

        simd_copy_f64(&src, &mut copied);
        simd_scal_f64(-2.0, &mut scaled);
        simd_axpy_f64(0.5, &src, &mut axpy_target);
        simd_vmul_f64(&src, &rhs, &mut multiplied);
        simd_vadd_f64(&src, &rhs, &mut added);
        simd_fill_f64(-3.0, &mut filled);

        assert_eq!(copied, src);
        assert_eq!(scaled, [-2.0, 4.0, -7.0, -8.0]);
        assert_eq!(axpy_target, [4.5, 4.0, 7.75, 9.0]);
        assert_eq!(multiplied, [2.0, -6.0, -3.5, 2.0]);
        assert_eq!(added, [3.0, 1.0, 2.5, 4.5]);
        assert_eq!(filled, [-3.0, -3.0, -3.0, -3.0]);
    }

    #[test]
    fn compensated_sum_contract_handles_cancellation() {
        let cancellation = [1.0e16, 1.0, -1.0e16, 0.0, 1.0e16, 1.0, -1.0e16, 0.0];

        assert_eq!(simd_sum_f64(&cancellation), 2.0);
        assert_eq!(simd_kahan_sum_f64(&cancellation), 2.0);
        assert_eq!(simd_max_f64(&cancellation), 1.0e16);
        assert_eq!(simd_min_f64(&cancellation), -1.0e16);
    }

    #[test]
    fn non_finite_values_follow_native_contract() {
        let nan = f64::NAN;
        let inf = f64::INFINITY;
        let neg_inf = f64::NEG_INFINITY;

        assert!(simd_sum_f64(&[1.0, nan, 2.0]).is_nan());
        assert!(simd_sum_f64(&[inf, neg_inf]).is_nan());
        assert!(simd_asum_f64(&[1.0, neg_inf]).is_infinite());
        assert!(simd_dot_f64(&[0.0, 1.0], &[inf, 1.0]).is_nan());
        assert!(simd_nrm2_f64(&[2.0, inf]).is_infinite());
        assert!(simd_max_f64(&[1.0, nan]).is_nan());
        assert!(simd_min_f64(&[1.0, nan]).is_nan());
    }

    #[test]
    fn stable_nrm2_handles_large_magnitudes() {
        let data = [1.0e200, 3.0, 4.0];
        let actual = simd_nrm2_f64(&data);

        assert!(actual.is_finite());
        assert!((actual / 1.0e200 - 1.0).abs() < 1e-12);
    }

    #[test]
    fn empty_inputs_follow_fallback_conventions() {
        let empty: [f64; 0] = [];
        let mut untouched = [7.0, 8.0, 9.0];

        simd_copy_f64(&empty, &mut untouched[..0]);
        simd_scal_f64(2.0, &mut untouched[..0]);
        simd_axpy_f64(2.0, &empty, &mut untouched[..0]);
        simd_fill_f64(1.0, &mut untouched[..0]);

        assert_eq!(simd_sum_f64(&empty), 0.0);
        assert_eq!(simd_asum_f64(&empty), 0.0);
        assert_eq!(simd_dot_f64(&empty, &empty), 0.0);
        assert_eq!(simd_nrm2_f64(&empty), 0.0);
        assert_eq!(simd_max_f64(&empty), -1.0e308);
        assert_eq!(simd_min_f64(&empty), 1.0e308);
        assert_eq!(untouched, [7.0, 8.0, 9.0]);
    }

    #[test]
    fn detect_caps_reports_nonzero_width() {
        let caps = SimdCapabilities::detect();
        assert!(caps.best_width() >= 1);
    }
}
