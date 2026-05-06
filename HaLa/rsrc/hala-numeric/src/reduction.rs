//! Dense-vector reduction kernels with the same floating-point contract as the
//! native bridge.

use crate::dense_vector::{ensure_same_len, DenseVectorError};
use crate::winsimd::{simd_asum_f64, simd_dot_f64, simd_nrm2_f64, simd_sum_f64};

#[must_use]
/// Sum a dense vector with compensated accumulation and native-bridge NaN/Inf
/// semantics.
pub fn dense_vector_sum(x: &[f64]) -> f64 {
    simd_sum_f64(x)
}

#[must_use]
/// Compute the absolute-value sum with compensated accumulation.
pub fn dense_vector_asum(x: &[f64]) -> f64 {
    simd_asum_f64(x)
}

#[must_use]
/// Compute the Euclidean norm with scaling to avoid overflow/underflow.
pub fn dense_vector_nrm2(x: &[f64]) -> f64 {
    simd_nrm2_f64(x)
}

/// Compute the dense-vector dot product.
///
/// Returns an error when the slice lengths differ.
pub fn dense_vector_dot(x: &[f64], y: &[f64]) -> Result<f64, DenseVectorError> {
    ensure_same_len(x.len(), y.len())?;
    Ok(simd_dot_f64(x, y))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reductions_match_fixed_reference_values() {
        let x = [1.0, -2.0, 3.5, 4.5];
        let y = [2.0, 1.0, -1.0, 0.5];

        assert!((dense_vector_sum(&x) - 7.0).abs() < 1e-12);
        assert!((dense_vector_asum(&x) - 11.0).abs() < 1e-12);
        assert!((dense_vector_nrm2(&x) - 37.5_f64.sqrt()).abs() < 1e-12);
        assert!((dense_vector_dot(&x, &y).unwrap() + 1.25).abs() < 1e-12);
    }

    #[test]
    fn compensated_sum_and_dot_match_bridge_contract() {
        let x = [1.0e16, 1.0, -1.0e16, 3.0];
        let ones = [1.0, 1.0, 1.0, 1.0];

        assert_eq!(dense_vector_sum(&x), 4.0);
        assert_eq!(dense_vector_dot(&x, &ones).unwrap(), 4.0);
    }

    #[test]
    fn stable_nrm2_handles_large_magnitudes() {
        let data = [1.0e200, 3.0, 4.0];
        let actual = dense_vector_nrm2(&data);

        assert!(actual.is_finite());
        assert!((actual / 1.0e200 - 1.0).abs() < 1e-12);
    }

    #[test]
    fn nan_and_inf_semantics_follow_contract() {
        let nan = f64::NAN;
        let inf = f64::INFINITY;
        let neg_inf = f64::NEG_INFINITY;

        assert!(dense_vector_sum(&[1.0, nan, 2.0]).is_nan());
        assert!(dense_vector_sum(&[inf, neg_inf]).is_nan());
        assert!(dense_vector_asum(&[1.0, neg_inf]).is_infinite());
        assert!(dense_vector_nrm2(&[2.0, inf]).is_infinite());
        assert!(dense_vector_dot(&[0.0, 1.0], &[inf, 1.0]).unwrap().is_nan());
    }

    #[test]
    fn dot_rejects_length_mismatch() {
        let error = dense_vector_dot(&[1.0, 2.0], &[1.0]).unwrap_err();
        assert_eq!(
            error,
            DenseVectorError::LengthMismatch { left: 2, right: 1 }
        );
    }
}
