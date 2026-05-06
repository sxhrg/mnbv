//! Error helpers layered on top of the shared Phase 1 runtime contract.

use crate::ffi;
use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

/// Shared error type for the HaLa fallback boundary.
pub type HalaError = RuntimeError;

/// Shared result type for the HaLa fallback boundary.
pub type HalaResult<T> = RuntimeResult<T>;

pub fn null_pointer(operation: &'static str) -> HalaError {
    RuntimeError::new(
        ErrorCode::InvalidState,
        "null pointer returned from C function",
    )
    .with_context("operation", operation)
}

pub fn invalid_dtype(raw: u32) -> HalaError {
    RuntimeError::new(ErrorCode::InvalidArgument, "invalid dtype")
        .with_context("raw_dtype", raw.to_string())
}

pub fn shape_mismatch(expected: &[i64], got: &[i64]) -> HalaError {
    RuntimeError::new(ErrorCode::InvalidArgument, "shape mismatch")
        .with_context("expected", format!("{expected:?}"))
        .with_context("got", format!("{got:?}"))
}

pub fn dim_mismatch(expected: usize, got: usize) -> HalaError {
    RuntimeError::new(ErrorCode::InvalidArgument, "dimension mismatch")
        .with_context("expected", expected.to_string())
        .with_context("got", got.to_string())
}

pub fn singular_matrix() -> HalaError {
    RuntimeError::new(ErrorCode::RuntimeFault, "singular matrix")
}

pub fn convergence_failed(iterations: usize) -> HalaError {
    RuntimeError::new(ErrorCode::RuntimeFault, "convergence failed")
        .with_context("iterations", iterations.to_string())
}

pub fn invalid_argument(message: impl Into<String>) -> HalaError {
    RuntimeError::new(ErrorCode::InvalidArgument, message.into())
}

pub fn index_out_of_bounds(index: i64, size: i64) -> HalaError {
    RuntimeError::new(ErrorCode::InvalidArgument, "index out of bounds")
        .with_context("index", index.to_string())
        .with_context("size", size.to_string())
}

pub fn not_implemented(feature: &'static str) -> HalaError {
    RuntimeError::new(ErrorCode::UnsupportedOperation, "not implemented")
        .with_context("feature", feature)
}

pub fn check_status(status: ffi::hala_status_t, operation: &'static str) -> HalaResult<()> {
    if status == ffi::HALA_OK {
        return Ok(());
    }

    let (code, message) = match status {
        ffi::HALA_ERR_NULL_PTR => (
            ErrorCode::InvalidState,
            "native operation reported a null pointer",
        ),
        ffi::HALA_ERR_ALLOC => (
            ErrorCode::OutOfMemory,
            "native operation failed to allocate memory",
        ),
        ffi::HALA_ERR_SHAPE
        | ffi::HALA_ERR_DTYPE
        | ffi::HALA_ERR_INDEX
        | ffi::HALA_ERR_INVALID_ARG => (
            ErrorCode::InvalidArgument,
            "native operation rejected the arguments",
        ),
        ffi::HALA_ERR_SINGULAR | ffi::HALA_ERR_CONVERGENCE | ffi::HALA_ERR_DEVICE => (
            ErrorCode::RuntimeFault,
            "native operation failed during execution",
        ),
        ffi::HALA_ERR_NOT_IMPLEMENTED => (
            ErrorCode::UnsupportedOperation,
            "native operation is not implemented",
        ),
        ffi::HALA_ERR_STATE | ffi::HALA_ERR_ABI => (
            ErrorCode::InvalidState,
            "native operation reported an invalid runtime state",
        ),
        _ => (
            ErrorCode::RuntimeFault,
            "native operation returned an unknown status",
        ),
    };

    Err(RuntimeError::new(code, message)
        .with_context("operation", operation)
        .with_context("status", status.to_string()))
}
