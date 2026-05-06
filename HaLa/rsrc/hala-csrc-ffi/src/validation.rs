use hala_containers::{ArrayView, Shape, StridedLayout};
use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};
use libc::c_int;

pub(crate) fn checked_c_int(value: usize, name: &'static str) -> RuntimeResult<c_int> {
    if value > c_int::MAX as usize {
        return Err(
            RuntimeError::new(ErrorCode::InvalidArgument, "value does not fit into c_int")
                .with_context("parameter", name)
                .with_context("value", value.to_string()),
        );
    }
    Ok(value as c_int)
}

pub(crate) fn checked_output_count(
    value: c_int,
    upper_bound: usize,
    name: &'static str,
) -> RuntimeResult<usize> {
    if value < 0 {
        return Err(
            RuntimeError::new(
                ErrorCode::RuntimeFault,
                "native function returned a negative element count",
            )
            .with_context("parameter", name)
            .with_context("value", value.to_string()),
        );
    }

    let count = value as usize;
    if count > upper_bound {
        return Err(
            RuntimeError::new(
                ErrorCode::RuntimeFault,
                "native function returned an out-of-range element count",
            )
            .with_context("parameter", name)
            .with_context("value", count.to_string())
            .with_context("upper_bound", upper_bound.to_string()),
        );
    }

    Ok(count)
}

pub(crate) fn ensure_non_empty(name: &'static str, len: usize) -> RuntimeResult<()> {
    if len == 0 {
        return Err(
            RuntimeError::new(ErrorCode::InvalidArgument, "slice must not be empty")
                .with_context("parameter", name),
        );
    }
    Ok(())
}

pub(crate) fn ensure_at_least(name: &'static str, value: usize, minimum: usize) -> RuntimeResult<()> {
    if value < minimum {
        return Err(
            RuntimeError::new(ErrorCode::InvalidArgument, "value is below the required minimum")
                .with_context("parameter", name)
                .with_context("value", value.to_string())
                .with_context("minimum", minimum.to_string()),
        );
    }
    Ok(())
}

pub(crate) fn ensure_equal_lengths(
    left_name: &'static str,
    left: usize,
    right_name: &'static str,
    right: usize,
) -> RuntimeResult<()> {
    if left != right {
        return Err(
            RuntimeError::new(ErrorCode::InvalidArgument, "slice lengths must match")
                .with_context(left_name, left.to_string())
                .with_context(right_name, right.to_string()),
        );
    }
    Ok(())
}

pub(crate) fn row_major_len(extents: &[usize], subject: &'static str) -> RuntimeResult<usize> {
    let shape = Shape::from_slice(extents).map_err(|error| error.with_context("subject", subject))?;
    let layout =
        StridedLayout::row_major(shape).map_err(|error| error.with_context("subject", subject))?;
    layout
        .required_len()
        .map_err(|error| error.with_context("subject", subject))
}

pub(crate) fn validate_row_major_view<'a, T>(
    data: &'a [T],
    extents: &[usize],
    subject: &'static str,
) -> RuntimeResult<ArrayView<'a, T>> {
    let shape = Shape::from_slice(extents).map_err(|error| error.with_context("subject", subject))?;
    ArrayView::row_major(data, shape).map_err(|error| error.with_context("subject", subject))
}

#[cfg(test)]
mod tests {
    use super::{checked_output_count, row_major_len, validate_row_major_view};
    use hala_runtime::ErrorCode;

    #[test]
    fn checked_output_count_accepts_in_range_value() {
        assert_eq!(checked_output_count(3, 5, "count").unwrap(), 3);
    }

    #[test]
    fn checked_output_count_rejects_negative_value() {
        let error = checked_output_count(-1, 5, "count").unwrap_err();
        assert_eq!(error.code(), ErrorCode::RuntimeFault);
    }

    #[test]
    fn checked_output_count_rejects_value_past_upper_bound() {
        let error = checked_output_count(6, 5, "count").unwrap_err();
        assert_eq!(error.code(), ErrorCode::RuntimeFault);
    }

    #[test]
    fn row_major_len_matches_container_layout_reach() {
        assert_eq!(row_major_len(&[2, 3, 4], "tensor").unwrap(), 24);
    }

    #[test]
    fn validate_row_major_view_rejects_shape_mismatch() {
        let error = validate_row_major_view(&[1.0, 2.0, 3.0], &[2, 2], "matrix").unwrap_err();
        assert_eq!(error.code(), ErrorCode::InvalidArgument);
    }

    #[test]
    fn validate_row_major_view_exposes_container_strides() {
        let data = [0_i32, 1, 2, 3, 4, 5];
        let view = validate_row_major_view(&data, &[2, 3], "matrix").unwrap();
        assert_eq!(view.layout().strides(), &[3, 1]);
        assert_eq!(*view.get(&[1, 2]).unwrap(), 5);
    }
}
