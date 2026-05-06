use hala_numeric::error_propagation::{
    error_propagation_acceptance_report_json, error_propagation_diagnostic_snapshot,
    error_propagation_foundation_contract_json, error_propagation_result_object_pack_json,
    error_propagation_warning_snapshot, error_propagation_workspace_entry_json, eval_condition,
    DistortionPack, ErrorBudget, ErrorTracker, StabilityCard,
};

#[test]
fn error_propagation_frozen_objects_stay_aligned_with_assets() {
    let mut budget = ErrorBudget::new(1.0e-15, 1.0e-12);
    let condition = eval_condition(1.0, 1.0 + 4.0e-8, 1.0, 1.0 + 2.0e-8, "scaled_square", 1.0e8);
    let mut stability = StabilityCard::new();
    let mut distortion = DistortionPack::new();
    let mut tracker = ErrorTracker::new(1.0e-15, 1.0e-12);

    budget.add_roundoff(2.0e-13);
    budget.add_truncation(3.0e-13);
    budget.add_cancellation(6.0e-13);
    assert!(budget.is_exceeded());

    assert!(condition.condition_number > 1.5);
    assert_eq!(condition.operation_name, "scaled_square");

    stability.record_operation(1.0e-6, 1.0e-8, 1.0e4);
    stability.finalize();
    assert!(stability.growth_factor >= 1.0);

    distortion.record(1.0, -1.0, "sign_flip");
    assert_eq!(distortion.items.len(), 1);
    assert_eq!(distortion.items[0].cause, "sign_flip");

    tracker.record_sub(1_000_000.0, 999_999.0, 1.0);
    tracker.record_div(1.0, 1.0e-15, 1.0e15);
    assert!(tracker.evidence.items.len() >= 1);
    assert!(tracker.worst_condition.is_some());

    assert!(error_propagation_foundation_contract_json()
        .contains("\"version_tag\": \"hala.numeric.error_propagation.foundation.v1\""));
    assert!(error_propagation_foundation_contract_json().contains("\"error_budget_table\""));
    assert!(
        error_propagation_foundation_contract_json().contains("\"condition_amplification_record\"")
    );
    assert!(error_propagation_foundation_contract_json().contains("\"stability_diagnostic_card\""));
    assert!(error_propagation_foundation_contract_json().contains("\"distortion_evidence_pack\""));
    assert!(error_propagation_foundation_contract_json().contains("\"error_propagation_tracker\""));

    assert!(error_propagation_result_object_pack_json()
        .contains("\"pack_id\": \"error_propagation_result_object_pack\""));
    assert!(error_propagation_result_object_pack_json()
        .contains("error_propagation/error_budget_table"));
    assert!(error_propagation_result_object_pack_json()
        .contains("error_propagation/stability_diagnostic_card"));

    assert!(error_propagation_workspace_entry_json()
        .contains("\"entry_id\": \"workspace_entry.numeric_error_propagation\""));
    assert!(error_propagation_workspace_entry_json().contains("\"result_object_pack_route\""));
    assert!(error_propagation_workspace_entry_json().contains("\"diagnostic_cache_pack_route\""));
    assert!(error_propagation_acceptance_report_json().contains("\"passed\": true"));
}

#[test]
fn error_propagation_runtime_snapshots_match_workspace_contract() {
    let mut tracker = ErrorTracker::new(1.0, 0.1);
    tracker.record_add(1.0, 2.0, 3.0);
    tracker.record_sub(1_000_000.0, 999_999.0, 1.0);
    tracker.record_div(1.0, 1.0e-15, 1.0e15);

    let warnings = error_propagation_warning_snapshot(&mut tracker, 100).expect("warning snapshot");
    let snapshot = error_propagation_diagnostic_snapshot(&mut tracker, &warnings, 100, 0x22)
        .expect("diagnostic snapshot");

    assert!(snapshot.total_warnings() >= 1);
    assert!(error_propagation_workspace_entry_json().contains("error_budget_table"));
    assert!(error_propagation_workspace_entry_json().contains("condition_amplification_record"));
    assert!(error_propagation_workspace_entry_json().contains("stability_diagnostic_card"));
    assert!(error_propagation_workspace_entry_json().contains("distortion_evidence_pack"));
    assert!(error_propagation_workspace_entry_json().contains("error_propagation_tracker"));
}
