use hala_numeric::error_propagation::{
    error_propagation_diagnostic_snapshot, error_propagation_warning_snapshot,
    execute_error_tracking_task, ErrorTracker, TrackedScalarOperation,
};
use hala_numeric::float_model::{
    execute_reference_compare_batch, float_model_diagnostic_snapshot, float_model_warning_snapshot,
    FloatEnvironment, FpException, ReferenceCompareRequest, RoundingMode,
};
use hala_numeric::multiprecision::{
    execute_multiprecision_batch_dispatch, multiprecision_diagnostic_snapshot,
    multiprecision_warning_snapshot, MultiprecisionDispatchRequest, Precision, PromotePolicy,
    DD_PI,
};
use hala_runtime::{CancellationToken, ErrorCode, TaskOutcome, WarningLevel};

#[test]
fn float_model_and_error_propagation_workspace_entries_remain_distinct() {
    let float_warnings = {
        let mut env = FloatEnvironment::default_f64();
        env.exceptions.raise(FpException::Overflow, f64::MAX);
        float_model_warning_snapshot(&env, 100).expect("float warnings")
    };
    let float_snapshot = float_model_diagnostic_snapshot(
        &FloatEnvironment::default_f64(),
        &float_warnings,
        100,
        0x11,
    )
    .expect("float snapshot");
    assert_eq!(float_snapshot.warning_count(WarningLevel::High), 1);

    let mut tracker = ErrorTracker::new(1.0, 0.1);
    tracker.record_sub(1_000_000.0, 999_999.0, 1.0);
    let propagation_warnings =
        error_propagation_warning_snapshot(&mut tracker, 100).expect("propagation warnings");
    let propagation_snapshot =
        error_propagation_diagnostic_snapshot(&mut tracker, &propagation_warnings, 100, 0x22)
            .expect("propagation snapshot");
    assert!(propagation_snapshot.total_warnings() >= 1);
    assert_ne!(
        float_snapshot.cpu_features(),
        propagation_snapshot.cpu_features()
    );

    let multiprecision_report = match execute_multiprecision_batch_dispatch(
        &CancellationToken::new(),
        &[MultiprecisionDispatchRequest::new(
            "bridge",
            DD_PI,
            1e-30,
            9.0,
            1.0,
            PromotePolicy::OnLoss,
            Precision::QD,
        )
        .with_verification_reference(DD_PI)
        .with_return_to_base(true)],
    ) {
        TaskOutcome::Success(report) => report,
        other => panic!("unexpected multiprecision outcome: {other:?}"),
    };
    let multiprecision_warnings =
        multiprecision_warning_snapshot(&multiprecision_report, 100).expect("mp warnings");
    let multiprecision_snapshot = multiprecision_diagnostic_snapshot(
        &multiprecision_report,
        &multiprecision_warnings,
        100,
        0x33,
    )
    .expect("mp snapshot");
    assert!(multiprecision_snapshot.total_warnings() >= 1);
    assert_ne!(
        propagation_snapshot.cpu_features(),
        multiprecision_snapshot.cpu_features()
    );
}

#[test]
fn runtime_bridge_tasks_share_cancellation_surface() {
    let token = CancellationToken::new();
    token.cancel();

    match execute_reference_compare_batch(
        &token,
        &[ReferenceCompareRequest::new("cancelled", 1.0, 1.0, 0.0)],
    ) {
        TaskOutcome::Cancelled(error) => assert_eq!(error.code(), ErrorCode::Cancelled),
        other => panic!("unexpected float_model outcome: {other:?}"),
    }

    match execute_error_tracking_task(
        &token,
        1.0,
        0.1,
        &[TrackedScalarOperation::Add { a: 1.0, b: 2.0 }],
    ) {
        TaskOutcome::Cancelled(error) => assert_eq!(error.code(), ErrorCode::Cancelled),
        other => panic!("unexpected error_propagation outcome: {other:?}"),
    }

    match execute_multiprecision_batch_dispatch(
        &token,
        &[MultiprecisionDispatchRequest::new(
            "cancelled",
            DD_PI,
            1e-30,
            9.0,
            1.0,
            PromotePolicy::OnLoss,
            Precision::QD,
        )],
    ) {
        TaskOutcome::Cancelled(error) => assert_eq!(error.code(), ErrorCode::Cancelled),
        other => panic!("unexpected multiprecision outcome: {other:?}"),
    }
}

#[test]
fn runtime_bridge_tasks_produce_success_reports_when_not_cancelled() {
    let token = CancellationToken::new();

    match execute_reference_compare_batch(
        &token,
        &[
            ReferenceCompareRequest::new("pi", std::f64::consts::PI, std::f64::consts::PI, 0.0),
            ReferenceCompareRequest::new("sqrt2", 2.0f64.sqrt(), std::f64::consts::SQRT_2, 1e-12),
        ],
    ) {
        TaskOutcome::Success(batch) => {
            assert_eq!(batch.passed_count, 2);
            assert_eq!(batch.formal_context.precision_family.name, "float64");
            assert_eq!(
                batch.formal_context.rounding_snapshot.current_mode,
                RoundingMode::NearestEven
            );
            assert!(batch
                .formal_context
                .exception_flag_record
                .active_flags
                .is_empty());
        }
        other => panic!("unexpected float_model outcome: {other:?}"),
    }

    match execute_error_tracking_task(
        &token,
        1.0,
        0.1,
        &[
            TrackedScalarOperation::Add { a: 1.0, b: 2.0 },
            TrackedScalarOperation::Sub {
                a: 1_000_000.0,
                b: 999_999.0,
            },
        ],
    ) {
        TaskOutcome::Success(report) => {
            assert_eq!(report.total_operations, 2);
            assert!(report.total_error > 0.0);
        }
        other => panic!("unexpected error_propagation outcome: {other:?}"),
    }

    match execute_multiprecision_batch_dispatch(
        &token,
        &[MultiprecisionDispatchRequest::new(
            "pi-replay",
            DD_PI,
            1e-30,
            9.0,
            1.0,
            PromotePolicy::OnLoss,
            Precision::QD,
        )
        .with_verification_reference(DD_PI)
        .with_return_to_base(true)],
    ) {
        TaskOutcome::Success(report) => {
            assert_eq!(report.request_count, 1);
            assert_eq!(report.promoted_session_count, 1);
            assert_eq!(report.verified_count, 1);
        }
        other => panic!("unexpected multiprecision outcome: {other:?}"),
    }
}
