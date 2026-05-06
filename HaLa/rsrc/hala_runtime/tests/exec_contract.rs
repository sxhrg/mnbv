use hala_runtime::{execute_task, CancellationToken, ErrorCode, RuntimeError, TaskOutcome};

#[test]
fn success_error_and_cancelled_outcomes_are_distinct() {
    let token = CancellationToken::new();
    let success = execute_task(&token, |_| Ok::<_, RuntimeError>(7_u32));
    assert!(matches!(success, TaskOutcome::Success(7)));

    let failure: TaskOutcome<u32> = execute_task(&token, |_| {
        Err(RuntimeError::new(
            ErrorCode::InvalidState,
            "scheduler invariant violated",
        ))
    });
    assert!(matches!(failure, TaskOutcome::Error(_)));
    assert_eq!(failure.error_code(), Some(ErrorCode::InvalidState));

    token.cancel();
    let cancelled = execute_task(&token, |inner| inner.check().map(|_| ()));
    assert!(matches!(cancelled, TaskOutcome::Cancelled(_)));
    assert!(cancelled.is_cancelled());
    match cancelled {
        TaskOutcome::Cancelled(error) => {
            assert_eq!(error.code(), ErrorCode::Cancelled);
            assert_eq!(error.context().get("boundary").map(String::as_str), Some("execute_task.preflight"));
        }
        _ => unreachable!("cancelled outcome should carry an error payload"),
    }
}

#[test]
fn cooperative_cancellation_check_maps_to_cancelled_outcome() {
    let token = CancellationToken::new();
    token.cancel();

    let outcome = execute_task(&token, |inner| {
        inner.check_cancelled()?;
        Ok::<_, RuntimeError>(())
    });

    assert!(matches!(outcome, TaskOutcome::Cancelled(_)));
    assert_eq!(outcome.error_code(), Some(ErrorCode::Cancelled));
    match outcome {
        TaskOutcome::Cancelled(error) => {
            assert_eq!(error.context().get("boundary").map(String::as_str), Some("execute_task.preflight"));
        }
        _ => unreachable!("cancelled outcome should carry an error payload"),
    }
}

#[test]
fn panic_is_normalized_to_runtime_fault() {
    let token = CancellationToken::new();
    let outcome = execute_task(&token, |_| -> Result<(), RuntimeError> {
        panic!("runtime panic");
    });

    match outcome {
        TaskOutcome::Fault(error) => {
            assert_eq!(error.code(), ErrorCode::RuntimeFault);
            assert!(error.message().contains("runtime panic"));
        }
        _ => panic!("panic should be normalized into a fault outcome"),
    }
}
