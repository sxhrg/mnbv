//! Dense-vector BLAS1 primitives that mirror the overlap contract exposed by
//! the native bridge.

use crate::dense_vector::{ensure_same_len, has_partial_overlap, DenseVectorError};
use crate::winsimd::{
    simd_axpy_f64, simd_copy_f64, simd_fill_f64, simd_scal_f64, simd_vadd_f64, simd_vmul_f64,
};

/// Copy one dense vector into another.
///
/// Returns an error for length mismatch or partial overlap.
pub fn dense_vector_copy(x: &[f64], y: &mut [f64]) -> Result<(), DenseVectorError> {
    ensure_same_len(x.len(), y.len())?;
    if has_partial_overlap(x, y) {
        return Err(DenseVectorError::PartialOverlap);
    }

    simd_copy_f64(x, y);
    Ok(())
}

/// Fill a dense vector with a scalar value.
pub fn dense_vector_fill(value: f64, x: &mut [f64]) {
    simd_fill_f64(value, x);
}

/// Scale a dense vector in place using IEEE arithmetic.
pub fn dense_vector_scal(alpha: f64, x: &mut [f64]) {
    simd_scal_f64(alpha, x);
}

/// Compute `y <- y + alpha * x`.
///
/// Returns an error for length mismatch or partial overlap.
pub fn dense_vector_axpy(alpha: f64, x: &[f64], y: &mut [f64]) -> Result<(), DenseVectorError> {
    ensure_same_len(x.len(), y.len())?;
    if has_partial_overlap(x, y) {
        return Err(DenseVectorError::PartialOverlap);
    }

    simd_axpy_f64(alpha, x, y);
    Ok(())
}

/// Compute `out <- x + y`.
///
/// Returns an error for length mismatch or partial overlap involving `out`.
pub fn dense_vector_vadd(x: &[f64], y: &[f64], out: &mut [f64]) -> Result<(), DenseVectorError> {
    ensure_same_len(x.len(), y.len())?;
    ensure_same_len(x.len(), out.len())?;
    if has_partial_overlap(x, out) || has_partial_overlap(y, out) {
        return Err(DenseVectorError::PartialOverlap);
    }

    simd_vadd_f64(x, y, out);
    Ok(())
}

/// Compute `out <- x * y`.
///
/// Returns an error for length mismatch or partial overlap involving `out`.
pub fn dense_vector_vmul(x: &[f64], y: &[f64], out: &mut [f64]) -> Result<(), DenseVectorError> {
    ensure_same_len(x.len(), y.len())?;
    ensure_same_len(x.len(), out.len())?;
    if has_partial_overlap(x, out) || has_partial_overlap(y, out) {
        return Err(DenseVectorError::PartialOverlap);
    }

    simd_vmul_f64(x, y, out);
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn copy_fill_scal_axpy_vadd_and_vmul_match_reference_math() {
        let x = [1.0, -2.0, 3.5];
        let y = [2.0, 0.5, -1.0];
        let mut copied = [0.0; 3];
        let mut filled = [9.0; 3];
        let mut scaled = x;
        let mut axpy = [4.0, 5.0, 6.0];
        let mut added = [0.0; 3];
        let mut multiplied = [0.0; 3];

        dense_vector_copy(&x, &mut copied).unwrap();
        dense_vector_fill(-3.0, &mut filled);
        dense_vector_scal(-2.0, &mut scaled);
        dense_vector_axpy(0.5, &x, &mut axpy).unwrap();
        dense_vector_vadd(&x, &y, &mut added).unwrap();
        dense_vector_vmul(&x, &y, &mut multiplied).unwrap();

        assert_eq!(copied, x);
        assert_eq!(filled, [-3.0, -3.0, -3.0]);
        assert_eq!(scaled, [-2.0, 4.0, -7.0]);
        assert_eq!(axpy, [4.5, 4.0, 7.75]);
        assert_eq!(added, [3.0, -1.5, 2.5]);
        assert_eq!(multiplied, [2.0, -1.0, -3.5]);
    }

    #[test]
    fn empty_vectors_are_noops() {
        let empty: [f64; 0] = [];
        let mut empty_mut: [f64; 0] = [];

        dense_vector_copy(&empty, &mut empty_mut).unwrap();
        dense_vector_fill(3.0, &mut empty_mut);
        dense_vector_scal(3.0, &mut empty_mut);
        dense_vector_axpy(2.0, &empty, &mut empty_mut).unwrap();
        dense_vector_vadd(&empty, &empty, &mut empty_mut).unwrap();
        dense_vector_vmul(&empty, &empty, &mut empty_mut).unwrap();
    }

    #[test]
    fn fill_scal_axpy_and_elementwise_ops_follow_ieee_arithmetic() {
        let mut filled = [0.0; 2];
        dense_vector_fill(f64::NAN, &mut filled);
        assert!(filled.iter().all(|value| value.is_nan()));

        let mut scaled = [f64::INFINITY, -2.0];
        dense_vector_scal(0.0, &mut scaled);
        assert!(scaled[0].is_nan());
        assert_eq!(scaled[1], 0.0);

        let x = [0.0, 1.0];
        let mut y = [1.0, 1.0];
        dense_vector_axpy(f64::INFINITY, &x, &mut y).unwrap();
        assert!(y[0].is_nan());
        assert!(y[1].is_infinite() && y[1].is_sign_positive());

        let mut added = [0.0; 2];
        dense_vector_vadd(&[f64::NEG_INFINITY, 1.0], &[1.0, f64::INFINITY], &mut added).unwrap();
        assert!(added[0].is_infinite() && added[0].is_sign_negative());
        assert!(added[1].is_infinite() && added[1].is_sign_positive());

        let mut multiplied = [0.0; 2];
        dense_vector_vmul(
            &[0.0, -2.0],
            &[f64::INFINITY, f64::NEG_INFINITY],
            &mut multiplied,
        )
        .unwrap();
        assert!(multiplied[0].is_nan());
        assert!(multiplied[1].is_infinite() && multiplied[1].is_sign_positive());
    }

    #[test]
    fn copy_axpy_vadd_and_vmul_reject_length_mismatch() {
        let mut target = [0.0; 3];
        let copy_error = dense_vector_copy(&[1.0, 2.0], &mut target).unwrap_err();
        assert_eq!(
            copy_error,
            DenseVectorError::LengthMismatch { left: 2, right: 3 }
        );

        let mut axpy_target = [0.0, 0.0];
        let axpy_error = dense_vector_axpy(1.0, &[1.0], &mut axpy_target).unwrap_err();
        assert_eq!(
            axpy_error,
            DenseVectorError::LengthMismatch { left: 1, right: 2 }
        );

        let mut add_target = [0.0, 0.0];
        let add_error = dense_vector_vadd(&[1.0], &[1.0], &mut add_target).unwrap_err();
        assert_eq!(
            add_error,
            DenseVectorError::LengthMismatch { left: 1, right: 2 }
        );

        let mut mul_target = [0.0, 0.0];
        let mul_error = dense_vector_vmul(&[1.0], &[1.0], &mut mul_target).unwrap_err();
        assert_eq!(
            mul_error,
            DenseVectorError::LengthMismatch { left: 1, right: 2 }
        );
    }
}
