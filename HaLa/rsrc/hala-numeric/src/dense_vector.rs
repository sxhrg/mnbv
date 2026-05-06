use core::fmt;
use core::mem::size_of;

/// Shared error contract for dense-vector BLAS1 and reduction routines.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DenseVectorError {
    LengthMismatch { left: usize, right: usize },
    PartialOverlap,
}

impl fmt::Display for DenseVectorError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::LengthMismatch { left, right } => {
                write!(
                    f,
                    "dense vector length mismatch: left={}, right={}",
                    left, right
                )
            }
            Self::PartialOverlap => f.write_str("dense vector operation rejects partial overlap"),
        }
    }
}

impl std::error::Error for DenseVectorError {}

pub(crate) fn ensure_same_len(left: usize, right: usize) -> Result<(), DenseVectorError> {
    if left == right {
        Ok(())
    } else {
        Err(DenseVectorError::LengthMismatch { left, right })
    }
}

pub(crate) fn has_partial_overlap(left: &[f64], right: &[f64]) -> bool {
    if left.is_empty() || right.is_empty() {
        return false;
    }

    let left_start = left.as_ptr() as usize;
    let right_start = right.as_ptr() as usize;
    let left_bytes = left.len().saturating_mul(size_of::<f64>());
    let right_bytes = right.len().saturating_mul(size_of::<f64>());

    if left_start == right_start && left_bytes == right_bytes {
        return false;
    }

    let left_end = left_start.saturating_add(left_bytes);
    let right_end = right_start.saturating_add(right_bytes);
    left_start < right_end && right_start < left_end
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn overlap_helper_allows_exact_alias() {
        let data = [1.0, 2.0, 3.0, 4.0];
        assert!(!has_partial_overlap(&data, &data));
    }

    #[test]
    fn overlap_helper_detects_partial_overlap() {
        let data = [1.0, 2.0, 3.0, 4.0];
        assert!(has_partial_overlap(&data[..3], &data[1..4]));
    }

    #[test]
    fn overlap_helper_accepts_disjoint_ranges() {
        let data = [1.0, 2.0, 3.0, 4.0];
        assert!(!has_partial_overlap(&data[..2], &data[2..]));
    }

    #[test]
    fn ensure_same_len_reports_mismatch() {
        let error = ensure_same_len(3, 4).unwrap_err();
        assert_eq!(
            error,
            DenseVectorError::LengthMismatch { left: 3, right: 4 }
        );
    }
}
