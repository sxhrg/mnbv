use std::error::Error as _;
use std::io;

use hala_runtime::{normalize_panic, ErrorCategory, ErrorCode, RuntimeError};

#[test]
fn stable_code_category_mapping() {
    assert_eq!(ErrorCode::InvalidArgument as u16, 1000);
    assert_eq!(ErrorCode::OutOfMemory as u16, 2000);
    assert_eq!(ErrorCode::Cancelled as u16, 3000);
    assert_eq!(ErrorCode::RuntimeFault as u16, 3001);
    assert_eq!(ErrorCode::InvalidState.category(), ErrorCategory::InvalidInput);
    assert_eq!(ErrorCode::UnsupportedAlignment.category(), ErrorCategory::Resource);
    assert_eq!(ErrorCode::Cancelled.category(), ErrorCategory::Execution);
}

#[test]
fn formatting_includes_code_and_context() {
    let error = RuntimeError::new(ErrorCode::InvalidArgument, "shape mismatch")
        .with_context("rank", "2")
        .with_context("axis", "1");
    let rendered = format!("{error}");

    assert!(rendered.contains("1000"));
    assert!(rendered.contains("shape mismatch"));
    assert!(rendered.contains("rank=2"));
    assert!(rendered.contains("axis=1"));
}

#[test]
fn source_chaining_is_preserved() {
    let error = RuntimeError::new(ErrorCode::Internal, "failed to load runtime state")
        .with_cause(io::Error::new(io::ErrorKind::Other, "disk offline"));

    let source = error.source().expect("source error should exist");
    assert!(source.to_string().contains("disk offline"));
}

#[test]
fn panic_payload_is_normalized_to_runtime_fault() {
    let error = normalize_panic(Box::new(String::from("boom")));

    assert_eq!(error.code(), ErrorCode::RuntimeFault);
    assert_eq!(error.category(), ErrorCategory::Execution);
    assert!(error.message().contains("boom"));
    assert_eq!(error.context().get("boundary").map(String::as_str), Some("execution"));
}
