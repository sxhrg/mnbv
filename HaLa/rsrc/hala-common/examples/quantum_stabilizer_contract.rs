use hala_common::quantum_assets::hala_quantum_state_asset_text_is_valid;
use hala_common::{
    hala_quantum_acceptance_case_asset, hala_quantum_acceptance_case_names,
    hala_quantum_archive_records, hala_quantum_archive_records_json, hala_quantum_asset,
    hala_quantum_asset_manifest_json, hala_quantum_circuit_engineering_package_template,
    hala_quantum_cross_module_readiness_report, hala_quantum_cross_module_readiness_report_json,
    hala_quantum_first_usable_readiness_report, hala_quantum_first_usable_readiness_report_json,
    hala_quantum_foundation_manifest_json, hala_quantum_foundation_packet,
    hala_quantum_foundation_packet_json, hala_quantum_freeze_readiness_report,
    hala_quantum_freeze_readiness_report_json, hala_quantum_hardware_lanes,
    hala_quantum_integration_target_artifact_compare_reports_json,
    hala_quantum_integration_target_artifacts, hala_quantum_integration_target_artifacts_json,
    hala_quantum_integration_target_assets, hala_quantum_integration_targets,
    hala_quantum_noise_template_asset, hala_quantum_noise_template_assets,
    hala_quantum_public_capabilities, hala_quantum_public_example_asset,
    hala_quantum_public_example_catalog, hala_quantum_public_example_catalog_json,
    hala_quantum_workflow_artifact_compare_reports_json, hala_quantum_workflow_artifacts,
    hala_quantum_workflow_artifacts_json, hala_quantum_workspace_artifact,
    hala_quantum_workspace_artifact_compare, hala_quantum_workspace_artifact_compare_report_json,
    hala_quantum_workspace_artifact_compare_reports,
    hala_quantum_workspace_artifact_compare_reports_json, hala_quantum_workspace_artifacts_json,
    hala_quantum_workspace_bundle_artifact_compare_reports_json,
    hala_quantum_workspace_bundle_artifacts_json, hala_quantum_workspace_bundle_json,
    hala_quantum_workspace_entry, hala_quantum_workspace_entry_json, QuantumAcceptanceCaseAsset,
};

fn ghz_like_stabilizer_state_text(first_generator: &str) -> String {
    format!(
        r#"{{
  "asset_id": "state.ghz_stabilizer.v1",
  "display_name": "ghz_stabilizer",
  "workspace_path": "workspace/quantum/acceptance/ghz_stabilizer.json",
  "producer": "hala_quantum",
  "scenario_tag": "circuit_modeling_validation",
  "workflow_tag": "circuit_modeling_validation",
  "diagnostic_tag": "quantum.state",
  "source_format": "none",
  "target_format": "none",
  "unit_kind": "dimensionless",
  "version_trace": {{
    "schema_version": {{
      "major": 1,
      "minor": 0,
      "patch": 0,
      "revision": 0
    }},
    "payload_version": {{
      "major": 1,
      "minor": 0,
      "patch": 0,
      "revision": 0
    }},
    "created_at_us": 1763500044000000,
    "updated_at_us": 1763500045000000,
    "parent_asset_id": "",
    "version_note": "acceptance_sample"
  }},
  "encoding": "stabilizer_binary",
  "scalar_type": "uint8",
  "qubit_count": 3,
  "generators": [
    "{first_generator}",
    "ZZI",
    "IZZ"
  ]
}}"#
    )
}

fn assert_invalid_stabilizer_generator(generator: &str) {
    assert!(
        !hala_quantum_state_asset_text_is_valid(
            &ghz_like_stabilizer_state_text(generator),
            Some("stabilizer")
        ),
        "stabilizer generator {generator:?} should be rejected"
    );
}

fn assert_noise_template_contract() {
    let templates = hala_quantum_noise_template_assets();

    assert_eq!(templates.len(), 3);
    let readout = hala_quantum_noise_template_asset("noise.readout.2q.v1")
        .expect("readout noise template should parse through shared parser");
    assert_eq!(readout.channel, "readout");
    assert_eq!(readout.qubit_arity, 2);
    assert_eq!(readout.bridge_policy.exit_condition, "completed");
    assert_eq!(readout.diagnostic_log.len(), 1);
}

fn assert_public_example_contract() {
    let vqe = hala_quantum_public_example_asset("example.vqe.h2")
        .expect("public example lookup should parse through shared parser")
        .expect("vqe public example should exist");

    assert_eq!(
        vqe.circuit_package.noise_template_id,
        "noise.amplitude_damping.1q.v1"
    );
    assert_eq!(
        vqe.noise_template.metadata.asset_id,
        "noise.amplitude_damping.1q.v1"
    );
    assert_eq!(vqe.state.storage_kind, "sparse_state");
    assert_eq!(vqe.variational_record.initial_parameters.len(), 3);
    assert!(vqe
        .state
        .metadata
        .workflow_lanes
        .iter()
        .any(|item| item == "variational_algorithm_experiment"));
    assert!(vqe
        .state
        .metadata
        .workflow_lanes
        .iter()
        .any(|item| item == "gate_noise_simulation"));
    assert!(vqe
        .measurement_archive
        .metadata
        .workflow_lanes
        .iter()
        .any(|item| item == "measurement_sampling"));
    assert!(vqe
        .noise_template
        .metadata
        .workflow_lanes
        .iter()
        .any(|item| item == "variational_algorithm_experiment"));
}

fn assert_json_field(text: &str, field: &str, value: &str) {
    let expected = format!("\"{field}\": \"{value}\"");
    assert!(
        text.contains(&expected),
        "expected JSON asset to contain {expected}"
    );
}

fn assert_circuit_template_json_contract() {
    let typed_template = hala_quantum_circuit_engineering_package_template();
    let template = hala_quantum_asset("quantum_circuit_engineering_package_template")
        .expect("circuit package template asset should be exported");

    assert_eq!(
        typed_template.metadata.asset_id,
        "package.template.quantum_circuit_engineering.v1"
    );
    assert_eq!(
        typed_template.rewrite_chain_id,
        "rewrite.foundation.freeze.v1"
    );
    assert_eq!(typed_template.qasm_entry, "assets/main.qasm");
    assert_eq!(typed_template.qir_entry, "assets/main.bc");
    assert_eq!(
        typed_template.interop_formats,
        vec![
            "openqasm3".to_string(),
            "qir".to_string(),
            "reference_qiskit_import".to_string()
        ]
    );
    assert_json_field(
        template,
        "asset_id",
        "package.template.quantum_circuit_engineering.v1",
    );
    assert_json_field(template, "rewrite_chain_id", "rewrite.foundation.freeze.v1");
    assert_json_field(template, "openqasm3", "assets/main.qasm");
    assert_json_field(template, "qir", "assets/main.bc");
}

fn assert_manifest_inventory_contract() {
    let manifest = hala_quantum_asset("quantum_foundation_freeze_manifest")
        .expect("foundation freeze manifest asset should be exported");
    let foundation_manifest_json = hala_quantum_foundation_manifest_json();
    let asset_manifest_json = hala_quantum_asset_manifest_json();
    let archive_records = hala_quantum_archive_records();
    let archive_records_json = hala_quantum_archive_records_json();
    let catalog = hala_quantum_public_example_catalog();
    let catalog_json = hala_quantum_public_example_catalog_json();
    let workspace = hala_quantum_workspace_entry();
    let workspace_json = hala_quantum_workspace_entry_json();
    let public_capabilities = hala_quantum_public_capabilities();
    let integration_targets = hala_quantum_integration_targets();
    let hardware_lanes = hala_quantum_hardware_lanes();

    assert_eq!(foundation_manifest_json, manifest);
    assert!(manifest.contains("\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    assert!(manifest.contains("\"quantum_public_examples\""));
    assert!(manifest.contains("\"quantum_acceptance_samples\""));
    assert!(asset_manifest_json.contains("\"asset_name\": \"quantum_foundation_freeze_manifest\""));
    assert!(asset_manifest_json.contains("\"asset_name\": \"quantum_public_examples\""));
    assert!(archive_records
        .iter()
        .any(|item| item.object_id == "measurement_archive_asset"));
    assert!(archive_records_json.contains("\"object_id\": \"measurement_archive_asset\""));
    assert!(archive_records_json.contains("\"integration_targets\": ["));
    assert!(archive_records_json.contains("\"archive_scope\": ["));
    assert_eq!(catalog.len(), 2);
    assert!(catalog_json.contains("\"example_id\": \"example.teaching.bell\""));
    assert!(catalog_json.contains("\"example_id\": \"example.vqe.h2\""));
    assert!(catalog
        .iter()
        .any(|item| item.example_id == "example.teaching.bell"));
    assert!(catalog
        .iter()
        .any(|item| item.example_id == "example.vqe.h2"));
    assert_eq!(workspace.packet_id, "P1-QUANTUM-STATE-FOUNDATION-001");
    assert!(workspace_json
        .contains("\"entry_id\": \"workspace.quantum.state_representation.foundation\""));
    assert!(workspace
        .public_example_ids
        .iter()
        .any(|item| *item == "example.teaching.bell"));
    assert!(workspace
        .acceptance_case_ids
        .iter()
        .any(|item| *item == "bell_state_vector"));
    assert!(public_capabilities
        .iter()
        .any(|item| *item == "stabilizer_state_object"));
    assert!(integration_targets
        .iter()
        .any(|item| *item == "desktop_shell_workspace"));
    assert!(hardware_lanes
        .iter()
        .any(|item| *item == "low_end_cpu_fallback"));
}

fn assert_foundation_packet_contract() {
    let packet = hala_quantum_foundation_packet()
        .expect("typed foundation packet should be derivable from frozen quantum assets");
    let json = hala_quantum_foundation_packet_json();

    assert_eq!(packet.packet_id, "P1-QUANTUM-STATE-FOUNDATION-001");
    assert_eq!(packet.stage, "foundation_freeze");
    assert_eq!(packet.freeze_readiness_report.status, "ready");
    assert_eq!(
        packet.first_usable_readiness_report.target_stage,
        "first_usable"
    );
    assert_eq!(
        packet.cross_module_readiness_report.target_stage,
        "cross_module"
    );
    assert_eq!(packet.public_examples.len(), 2);
    assert!(packet
        .external_bridge_policy
        .allowed_reference_projects
        .iter()
        .any(|item| item == "qiskit"));
    assert!(json.starts_with("{\n  \"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    assert!(json.contains("\"stage\": \"foundation_freeze\""));
    assert!(json.contains("\"freeze_readiness_report\": {"));
    assert!(json.contains("\"public_examples\": ["));
    assert!(!json.contains("\"packet_id\""));
}

fn assert_freeze_readiness_contract() {
    let report = hala_quantum_freeze_readiness_report()
        .expect("foundation-freeze readiness report should be derivable");
    let json = hala_quantum_freeze_readiness_report_json(&report);

    assert_eq!(report.status, "ready");
    assert_eq!(report.public_example_count, 2);
    assert!(report.blocking_reasons.is_empty());
    assert!(report.missing_workspace_entry_public_examples.is_empty());
    assert!(json.contains("\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    assert!(json.contains("\"status\": \"ready\""));
}

fn assert_public_acceptance_inventory_contract() {
    let case_names = hala_quantum_acceptance_case_names();
    let bell = hala_quantum_acceptance_case_asset("bell_state_vector")
        .expect("bell state-vector acceptance case should parse through shared parser");
    let noisy_bell = hala_quantum_acceptance_case_asset("bell_density_with_noise")
        .expect("bell density acceptance case should parse through shared parser");
    let sparse = hala_quantum_acceptance_case_asset("vqe_sparse_ansatz")
        .expect("vqe sparse acceptance case should parse through shared parser");
    let teaching = hala_quantum_public_example_asset("example.teaching.bell")
        .expect("teaching public example lookup should parse through shared parser")
        .expect("teaching public example should exist");

    assert!(case_names.iter().any(|item| item == "bell_state_vector"));
    assert!(case_names
        .iter()
        .any(|item| item == "bell_density_with_noise"));
    assert!(case_names.iter().any(|item| item == "vqe_sparse_ansatz"));
    assert_eq!(bell.storage_kind, "state_vector");
    assert_eq!(noisy_bell.storage_kind, "density_matrix");
    assert_eq!(sparse.storage_kind, "sparse_state");
    assert_eq!(
        teaching.circuit_package.metadata.asset_id,
        "package.teaching.bell.v1"
    );
    assert_eq!(
        teaching.noise_template.metadata.asset_id,
        "noise.readout.2q.v1"
    );
}

fn assert_workspace_bundle_contract() {
    let json = hala_quantum_workspace_bundle_json("example.teaching.bell")
        .expect("workspace bundle generation should succeed")
        .expect("teaching bundle should exist");

    assert!(json
        .contains("\"foundation_packet\": {\n  \"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
    assert!(json.contains("\"workspace_bundle\": {\n    \"artifact_family\": \"quantum\""));
    assert!(json.contains("\"noise_template_asset\": {"));
    assert!(json.contains("\"workspace_artifact_compare_reports\": ["));
}

fn assert_first_usable_readiness_contract() {
    let report = hala_quantum_first_usable_readiness_report()
        .expect("first-usable readiness report should be derivable");
    let json = hala_quantum_first_usable_readiness_report_json(&report);

    assert_eq!(report.current_stage, "first_usable");
    assert_eq!(report.target_stage, "first_usable");
    assert_eq!(report.status, "ready");
    assert!(report.pending_promotion_capability_ids.is_empty());
    assert!(report.blocking_bridge_ids.is_empty());
    assert!(json.contains("\"target_stage\": \"first_usable\""));
    assert!(json.contains("\"status\": \"ready\""));
}

fn assert_cross_module_readiness_contract() {
    let report = hala_quantum_cross_module_readiness_report()
        .expect("cross-module readiness report should be derivable");
    let json = hala_quantum_cross_module_readiness_report_json(&report);

    assert_eq!(report.current_stage, "first_usable");
    assert_eq!(report.target_stage, "cross_module");
    assert_eq!(report.status, "blocked");
    assert!(report.first_usable_ready);
    assert_eq!(
        report.pending_promotion_capability_ids,
        vec!["density_matrix_noise_propagation_preflight".to_string()]
    );
    assert_eq!(
        report.blocking_reasons,
        vec!["promotion_candidates".to_string()]
    );
    assert!(json.contains("\"target_stage\": \"cross_module\""));
    assert!(json.contains("\"status\": \"blocked\""));
}

fn assert_workspace_compare_contract() {
    let report = hala_quantum_workspace_artifact_compare(
        "measurement.teaching.bell.v1",
        "measurement.vqe.h2.iter12.v1",
    )
    .expect("workspace artifact comparison should succeed");
    let report_json = hala_quantum_workspace_artifact_compare_report_json(&report);
    let reports = hala_quantum_workspace_artifact_compare_reports()
        .expect("workspace artifact compare report inventory should build");
    let reports_json = hala_quantum_workspace_artifact_compare_reports_json(&reports);

    assert!(report.comparable);
    assert!(report.same_asset_kind);
    assert!(!report.same_storage_kind);
    assert_eq!(report.shared_workflow_count, 1);
    assert_eq!(reports.len(), 20);
    assert!(report_json.contains("\"same_storage_kind\": false"));
    assert!(reports_json.contains("\"left_asset_id\": \"measurement.teaching.bell.v1\""));
    assert!(reports_json.contains("\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
}

fn assert_scoped_workspace_artifact_contracts() {
    let workflow_artifacts = hala_quantum_workflow_artifacts("measurement_sampling")
        .expect("measurement workflow artifact view should build");
    let workflow_json = hala_quantum_workflow_artifacts_json("measurement_sampling")
        .expect("measurement workflow artifact json should build");
    let visualization_artifacts =
        hala_quantum_integration_target_artifacts("unified_visualization")
            .expect("visualization integration-target artifact view should build");
    let visualization_json =
        hala_quantum_integration_target_artifacts_json("unified_visualization")
            .expect("visualization integration-target artifact json should build");
    let reporting_assets = hala_quantum_integration_target_assets("unified_reporting")
        .expect("reporting integration-target assets should build");
    let bundle_json = hala_quantum_workspace_bundle_artifacts_json("example.teaching.bell")
        .expect("bundle artifact json should build")
        .expect("teaching bundle artifact json should exist");
    let workflow_reports_json =
        hala_quantum_workflow_artifact_compare_reports_json("measurement_sampling")
            .expect("measurement workflow compare-report json should build");
    let target_reports_json =
        hala_quantum_integration_target_artifact_compare_reports_json("unified_visualization")
            .expect("visualization compare-report json should build");
    let bundle_reports_json =
        hala_quantum_workspace_bundle_artifact_compare_reports_json("example.teaching.bell")
            .expect("bundle compare-report json should build")
            .expect("teaching bundle compare-report json should exist");

    assert_eq!(
        workflow_artifacts
            .iter()
            .map(|artifact| artifact.asset_id.as_str())
            .collect::<Vec<_>>(),
        vec![
            "measurement.teaching.bell.v1",
            "measurement.vqe.h2.iter12.v1"
        ]
    );
    assert_eq!(
        workflow_json,
        hala_quantum_workspace_artifacts_json(&workflow_artifacts)
    );
    assert_eq!(
        visualization_artifacts
            .iter()
            .map(|artifact| artifact.asset_id.as_str())
            .collect::<Vec<_>>(),
        vec!["package.teaching.bell.v1", "package.vqe.h2.v1"]
    );
    assert_eq!(
        visualization_json,
        hala_quantum_workspace_artifacts_json(&visualization_artifacts)
    );
    assert!(hala_quantum_workflow_artifacts("")
        .expect_err("empty workflow ids should be rejected")
        .to_string()
        .contains("non-empty workflow id"));
    assert_eq!(
        hala_quantum_workflow_artifacts("workflow.missing")
            .expect_err("unknown workflows should be rejected")
            .to_string(),
        "unknown quantum workflow: workflow.missing"
    );
    assert_eq!(
        hala_quantum_workflow_artifacts_json("workflow.missing")
            .expect_err("unknown workflow json helpers should be rejected")
            .to_string(),
        "unknown quantum workflow: workflow.missing"
    );
    assert_eq!(
        hala_quantum_workflow_artifact_compare_reports_json("workflow.missing")
            .expect_err("unknown workflow compare-report json helpers should be rejected")
            .to_string(),
        "unknown quantum workflow: workflow.missing"
    );
    assert!(reporting_assets
        .iter()
        .any(|asset| asset.object_id == "measurement_archive_asset"));
    assert!(bundle_json.contains("\"integration_targets\": ["));
    assert!(workflow_reports_json.contains("\"left_asset_id\": \"measurement.teaching.bell.v1\""));
    assert!(target_reports_json.contains("\"right_asset_id\": \"package.vqe.h2.v1\""));
    assert!(bundle_reports_json.contains("\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
}

fn main() {
    let ghz_case: QuantumAcceptanceCaseAsset = hala_quantum_acceptance_case_asset("ghz_stabilizer")
        .expect("formal ghz acceptance case should parse through shared parser");
    assert_eq!(ghz_case.state.metadata.asset_id, "state.ghz_stabilizer.v1");
    assert_eq!(ghz_case.state.generators, ["XXX", "ZZI", "IZZ"]);
    assert!(ghz_case
        .state
        .metadata
        .workflow_lanes
        .iter()
        .any(|item| item == "circuit_modeling_validation"));
    assert!(ghz_case
        .state
        .metadata
        .workflow_lanes
        .iter()
        .any(|item| item == "gate_noise_simulation"));

    let ghz_workspace_asset = hala_quantum_workspace_artifact("state.ghz_stabilizer.v1")
        .expect("workspace artifact inventory should build")
        .expect("formal ghz workspace artifact should exist");
    assert_eq!(ghz_workspace_asset.asset_id, "state.ghz_stabilizer.v1");
    assert!(ghz_workspace_asset
        .trace_anchor
        .iter()
        .any(|item| item == "ghz_stabilizer"));

    assert_invalid_stabilizer_generator("XX");
    assert_invalid_stabilizer_generator("ZQZ");
    assert_invalid_stabilizer_generator("+IYZW");

    assert_noise_template_contract();
    assert_public_example_contract();
    assert_circuit_template_json_contract();
    assert_manifest_inventory_contract();
    assert_foundation_packet_contract();
    assert_freeze_readiness_contract();
    assert_public_acceptance_inventory_contract();
    assert_workspace_bundle_contract();
    assert_first_usable_readiness_contract();
    assert_cross_module_readiness_contract();
    assert_workspace_compare_contract();
    assert_scoped_workspace_artifact_contracts();
}
