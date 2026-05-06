use hala_numeric::float_model::{
    execute_reference_compare_batch, float_model_acceptance_cases, float_model_acceptance_gates,
    float_model_acceptance_report_json, float_model_algorithm_error_budgeting_entry_json,
    float_model_asset_status, float_model_asset_status_at, float_model_asset_sync_report,
    float_model_asset_sync_report_at, float_model_bridge_plan_json, float_model_bridge_plans,
    float_model_capability_boundaries, float_model_delivery_checklist,
    float_model_formal_object_semantics, float_model_formal_objects,
    float_model_foundation_asset_document, float_model_foundation_contract_json,
    float_model_foundation_freeze_json, float_model_input_unit_normalization_entry_json,
    float_model_precision_policy_confirmation_entry_json, float_model_public_samples_json,
    float_model_relationship_matrix, float_model_result_object_pack_json,
    float_model_stage_commitments, float_model_workspace_entry_json,
    float_model_write_foundation_asset_document, float_model_write_foundation_assets,
    precision_family_declaration, FloatEnvironment, FloatModelCapabilityBoundary,
    FloatModelFormalObjectSemantic, FloatModelFormalObjectSemanticPackCarrierRoute,
    FloatModelFormalObjectSemanticParameterContractEntry,
    FloatModelFormalObjectSemanticWorkspaceEntryRoute, FloatModelRelationshipContract, FpException,
    ReferenceCompareRequest, RoundingMode,
};
use hala_runtime::{CancellationToken, TaskOutcome};
use serde_json::{json, Map, Value};
use std::collections::HashSet;
use std::fs;
use std::time::{SystemTime, UNIX_EPOCH};

#[test]
fn float_model_frozen_objects_stay_aligned_with_assets() {
    let family = precision_family_declaration("float64").expect("float64 family");
    let mut env = FloatEnvironment::default_f64();
    env.set_rounding_mode(hala_numeric::float_model::RoundingMode::TowardZero);
    env.exceptions
        .overflow
        .raise_with_context(f64::MAX, "float_model.test.overflow", 99);
    let rounding = env.save_rounding_snapshot();
    let exception_archive = env.exception_flag_record_archive();

    assert_eq!(family.name, "float64");
    assert_eq!(
        rounding.current_mode,
        hala_numeric::float_model::RoundingMode::TowardZero
    );
    assert!(rounding.thread_local);
    assert!(rounding.timestamp_ns > 0);
    assert!(rounding.switch_count >= 1);
    assert_eq!(exception_archive.object_id, "exception_flag_record");
    assert!(exception_archive
        .active_flags
        .contains(&FpException::Overflow));
    assert_eq!(
        exception_archive.overflow.first_trigger_location,
        Some("float_model.test.overflow")
    );

    assert!(float_model_foundation_contract_json()
        .contains("\"version_tag\": \"hala.numeric.float_model.foundation.v1\""));
    assert!(float_model_foundation_contract_json().contains("\"precision_family_declaration\""));
    assert!(float_model_foundation_contract_json().contains("\"rounding_mode_snapshot\""));
    assert!(float_model_foundation_contract_json().contains("\"exception_flag_record\""));
    assert!(float_model_foundation_contract_json().contains("\"reference_comparison_archive\""));
    assert!(float_model_precision_policy_confirmation_entry_json()
        .contains("\"workflow_id\": \"precision_policy_confirmation\""));
    assert!(float_model_input_unit_normalization_entry_json()
        .contains("\"workflow_id\": \"input_unit_normalization\""));
    assert!(float_model_algorithm_error_budgeting_entry_json()
        .contains("\"workflow_id\": \"algorithm_error_budgeting\""));

    assert!(float_model_result_object_pack_json()
        .contains("\"pack_id\": \"float_model_result_object_pack\""));
    assert!(float_model_result_object_pack_json()
        .contains("数值内核结果对象包/precision_family_declaration"));
    assert!(float_model_result_object_pack_json()
        .contains("数值内核结果对象包/reference_comparison_archive"));

    assert!(float_model_workspace_entry_json().contains("workspace_entry.numeric_float_model"));
    assert!(float_model_workspace_entry_json()
        .contains("hala://project/numeric/float-model-assets/precision_family_declaration"));
    assert!(float_model_workspace_entry_json()
        .contains("hala://project/numeric/float-model-assets/reference_comparison_archive"));
    assert!(float_model_acceptance_report_json().contains("\"passed\": true"));
}

#[test]
fn float_model_reference_archives_match_workspace_contract() {
    let token = CancellationToken::new();
    let requests = [
        ReferenceCompareRequest::new(
            "sqrt2",
            std::f64::consts::SQRT_2,
            std::f64::consts::SQRT_2,
            0.0,
        ),
        ReferenceCompareRequest::new("pi", std::f64::consts::PI, std::f64::consts::PI, 0.0),
    ];

    match execute_reference_compare_batch(&token, &requests) {
        TaskOutcome::Success(batch) => {
            assert_eq!(batch.archives.len(), 2);
            assert_eq!(batch.archives[0].object_id, "reference_comparison_archive");
            assert_eq!(
                batch.archives[0].asset_path,
                "数值内核结果对象包/reference_comparison_archive"
            );
            assert_eq!(batch.formal_context.precision_family.name, "float64");
            assert_eq!(
                batch.formal_context.rounding_snapshot.current_mode,
                RoundingMode::NearestEven
            );
            assert!(batch.formal_context.rounding_snapshot.thread_local);
            assert_eq!(
                batch.formal_context.exception_flag_record.object_id,
                "exception_flag_record"
            );
            assert!(batch
                .formal_context
                .exception_flag_record
                .active_flags
                .is_empty());
            assert!(batch.archives[0]
                .diagnostic_tags
                .contains(&"runtime.diagnostic_tags"));
            assert!(batch
                .formal_context
                .exception_flag_record
                .diagnostic_tags
                .contains(&"runtime.diagnostic_tags"));
            assert!(batch.archives[0].comparison.passed);
            assert!(float_model_workspace_entry_json().contains(
                "hala://desktop/numeric/float-model/result-object/reference_comparison_archive"
            ));
            assert!(float_model_workspace_entry_json().contains(
                "hala://scheduler/numeric/float-model/diagnostic-batch/reference_comparison_archive"
            ));
        }
        other => panic!("unexpected float_model outcome: {other:?}"),
    }
}

#[test]
fn float_model_public_samples_use_formal_sample_routes() {
    let cases = float_model_acceptance_cases();
    let teaching = cases
        .iter()
        .find(|case| case.sample_name == "float_model_teaching_sample")
        .expect("teaching sample case");
    let normalization = cases
        .iter()
        .find(|case| case.sample_name == "input_unit_normalization_sample")
        .expect("input-unit normalization sample case");
    let repro = cases
        .iter()
        .find(|case| case.sample_name == "error_stability_repro_sample")
        .expect("repro sample case");
    let exception_replay = cases
        .iter()
        .find(|case| case.sample_name == "exception_flag_record_batch_replay")
        .expect("exception replay case");

    assert_eq!(
        teaching.asset_path,
        "高精度与可信计算样例包/float_model_teaching_sample"
    );
    assert_eq!(
        normalization.display_name,
        "输入数据与单位量纲规范化 正式样例"
    );
    assert_eq!(
        normalization.asset_path,
        "高精度与可信计算样例包/input_unit_normalization_sample"
    );
    assert_eq!(
        repro.asset_path,
        "高精度与可信计算样例包/error_stability_repro_sample"
    );
    assert!(float_model_public_samples_json()
        .contains("\"asset_route\": \"高精度与可信计算样例包/float_model_teaching_sample\""));
    assert!(float_model_public_samples_json()
        .contains("\"asset_route\": \"高精度与可信计算样例包/input_unit_normalization_sample\""));
    assert!(float_model_public_samples_json()
        .contains("\"asset_route\": \"高精度与可信计算样例包/error_stability_repro_sample\""));
    assert!(!float_model_public_samples_json()
        .contains("\"asset_route\": \"误差与诊断缓存包/error_stability_repro_sample\""));
    assert_eq!(exception_replay.display_name, "异常标志记录批量回放验证");
    assert_eq!(
        exception_replay.asset_path,
        "误差与诊断缓存包/exception_flag_record_batch_replay"
    );
    assert_eq!(exception_replay.commitment_level, "internal_validation");
    assert_eq!(
        exception_replay.gate_ids,
        &[
            "formal_object_batch_validation_gate",
            "workflow_binding_count_gate",
        ]
    );
}

fn acceptance_cases_from_asset(asset_json: &str) -> Value {
    let cases = serde_json::from_str::<Value>(asset_json)
        .expect("float model frozen asset JSON should remain valid")
        .get("acceptance_cases")
        .cloned()
        .expect("float model frozen asset should carry acceptance_cases");

    Value::Array(
        cases
            .as_array()
            .expect("float model frozen asset acceptance_cases should be an array")
            .iter()
            .map(|item| {
                json!({
                    "case_id": item.get("case_id").and_then(Value::as_str).expect("acceptance case id"),
                    "display_name": item.get("display_name").and_then(Value::as_str).expect("acceptance case display name"),
                    "workflow_id": item.get("workflow_id").and_then(Value::as_str).expect("acceptance case workflow id"),
                    "sample_name": item.get("sample_name").and_then(Value::as_str).expect("acceptance case sample name"),
                    "asset_path": item.get("asset_path").and_then(Value::as_str).expect("acceptance case asset path"),
                    "gate_ids": item.get("gate_ids").cloned().expect("acceptance case gate ids"),
                    "commitment_level": item.get("commitment_level").and_then(Value::as_str).expect("acceptance case commitment level"),
                })
            })
            .collect(),
    )
}

fn typed_acceptance_cases_json() -> Value {
    Value::Array(
        float_model_acceptance_cases()
            .iter()
            .map(|item| {
                json!({
                    "case_id": item.case_id,
                    "display_name": item.display_name,
                    "workflow_id": item.workflow_id,
                    "sample_name": item.sample_name,
                    "asset_path": item.asset_path,
                    "gate_ids": item.gate_ids,
                    "commitment_level": item.commitment_level,
                })
            })
            .collect(),
    )
}

#[test]
fn float_model_acceptance_cases_match_frozen_asset_contract() {
    let typed_cases = float_model_acceptance_cases();
    let typed_json = typed_acceptance_cases_json();
    let freeze_json = acceptance_cases_from_asset(float_model_foundation_freeze_json());

    assert_eq!(typed_cases.len(), 5);
    assert_eq!(typed_json, freeze_json);
    assert_eq!(
        typed_cases
            .iter()
            .map(|case| case.display_name)
            .collect::<Vec<_>>(),
        vec![
            "浮点模型与舍入行为 教学样例",
            "输入数据与单位量纲规范化 正式样例",
            "误差传播与稳定性诊断 科研复现实验",
            "参考比较批量验证入口",
            "异常标志记录批量回放验证",
        ]
    );
}

#[test]
fn float_model_bridge_plans_formalize_foundation_exit_paths() {
    let bridge_plans = float_model_bridge_plans();

    assert_eq!(bridge_plans.len(), 2);
    assert_eq!(bridge_plans[0].bridge_id, "wide_precision_proxy_bridge");
    assert_eq!(bridge_plans[0].target_stage, "first_usable_capability");
    assert!(bridge_plans[0].scope.contains("float80 and float128"));
    assert!(bridge_plans[0]
        .replacement_plan
        .contains("multiprecision CPU extension lane"));
    assert!(bridge_plans[0].exit_condition.contains("reference archive"));

    assert_eq!(bridge_plans[1].bridge_id, "python_surface_backend_bridge");
    assert_eq!(bridge_plans[1].target_stage, "cross_module_coordination");
    assert!(bridge_plans[1].scope.contains("workspace and scheduler"));
    assert!(bridge_plans[1]
        .replacement_plan
        .contains("desktop shell, scheduler, and project space"));
    assert!(bridge_plans[1]
        .exit_condition
        .contains("shared runtime diagnostic tags"));

    assert!(float_model_bridge_plan_json()
        .contains("\"bridge_catalog\": \"float_model_external_bridge_plan\""));
    assert!(float_model_bridge_plan_json().contains("\"wide_precision_proxy_bridge\""));
    assert!(float_model_bridge_plan_json().contains("\"python_surface_backend_bridge\""));
}

fn stage_commitments_from_asset(asset_json: &str) -> Value {
    serde_json::from_str::<Value>(asset_json)
        .expect("float model frozen asset JSON should remain valid")
        .get("stage_commitments")
        .cloned()
        .expect("float model frozen asset should carry stage commitments")
}

fn formal_object_semantics_from_asset(asset_json: &str) -> Value {
    serde_json::from_str::<Value>(asset_json)
        .expect("float model frozen asset JSON should remain valid")
        .get("formal_object_semantics")
        .cloned()
        .expect("float model frozen asset should carry formal_object_semantics")
}

fn semantic_parameter_contract_json(
    entries: &[FloatModelFormalObjectSemanticParameterContractEntry],
) -> Value {
    let mut contract = Map::new();
    for entry in entries {
        contract.insert(
            entry.parameter_key.to_string(),
            Value::String(entry.contract_text.to_string()),
        );
    }
    Value::Object(contract)
}

fn semantic_pack_carrier_routes_json(
    routes: &[FloatModelFormalObjectSemanticPackCarrierRoute],
) -> Value {
    let mut pack_routes = Map::new();
    for route in routes {
        pack_routes.insert(
            route.pack_id.to_string(),
            Value::String(route.route.to_string()),
        );
    }
    Value::Object(pack_routes)
}

fn semantic_workspace_entry_routes_json(
    routes: &[FloatModelFormalObjectSemanticWorkspaceEntryRoute],
) -> Value {
    let mut workspace_routes = Map::new();
    for route in routes {
        workspace_routes.insert(
            route.entry_target.to_string(),
            Value::String(route.route.to_string()),
        );
    }
    Value::Object(workspace_routes)
}

fn typed_formal_object_semantics_json() -> Value {
    Value::Array(
        float_model_formal_object_semantics()
            .iter()
            .map(|semantic| formal_object_semantic_json(semantic))
            .collect(),
    )
}

fn formal_object_semantic_json(semantic: &FloatModelFormalObjectSemantic) -> Value {
    json!({
        "object_id": semantic.object_id,
        "display_name": semantic.display_name,
        "version_tag": semantic.version_tag,
        "version_semantics": semantic.version_semantics,
        "parameter_contract": semantic_parameter_contract_json(semantic.parameter_contract),
        "interpretation_contract": semantic.interpretation_contract,
        "shared_foundation_alignment": semantic.shared_foundation_alignment,
        "pack_carrier_routes": semantic_pack_carrier_routes_json(semantic.pack_carrier_routes),
        "workspace_entry_routes": semantic_workspace_entry_routes_json(semantic.workspace_entry_routes),
    })
}

fn capability_boundaries_from_asset(asset_json: &str) -> Value {
    serde_json::from_str::<Value>(asset_json)
        .expect("float model frozen asset JSON should remain valid")
        .get("capability_boundaries")
        .cloned()
        .expect("float model frozen asset should carry capability_boundaries")
}

fn typed_capability_boundaries_json() -> Value {
    Value::Array(
        float_model_capability_boundaries()
            .iter()
            .map(|boundary| capability_boundary_json(boundary))
            .collect(),
    )
}

fn capability_boundary_json(boundary: &FloatModelCapabilityBoundary) -> Value {
    json!({
        "boundary_id": boundary.boundary_id,
        "display_name": boundary.display_name,
        "commitment_level": boundary.commitment_level,
        "current_stage": boundary.current_stage,
        "capabilities": boundary.capabilities,
        "served_roles": boundary.served_roles,
        "promotion_rules": boundary.promotion_rules,
    })
}

fn relationship_matrix_from_asset(asset_json: &str) -> Value {
    serde_json::from_str::<Value>(asset_json)
        .expect("float model frozen asset JSON should remain valid")
        .get("relationship_matrix")
        .cloned()
        .expect("float model frozen asset should carry relationship_matrix")
}

fn typed_relationship_matrix_json() -> Value {
    Value::Array(
        float_model_relationship_matrix()
            .iter()
            .map(|relation| relationship_contract_json(relation))
            .collect(),
    )
}

fn relationship_contract_json(relation: &FloatModelRelationshipContract) -> Value {
    json!({
        "relation_id": relation.relation_id,
        "target": relation.target,
        "relation_kind": relation.relation_kind,
        "served_workflows": relation.served_workflows,
        "required_objects": relation.required_objects,
        "enforcement_assets": relation.enforcement_assets,
        "summary": relation.summary,
        "stage_rule": relation.stage_rule,
    })
}

fn typed_stage_commitments_json() -> Value {
    Value::Array(
        float_model_stage_commitments()
            .iter()
            .map(|commitment| {
                json!({
                    "commitment_id": commitment.commitment_id,
                    "display_name": commitment.display_name,
                    "commitment_level": commitment.commitment_level,
                    "current_stage": commitment.current_stage,
                    "promotion_stage": commitment.promotion_stage,
                    "status": commitment.status,
                    "served_workflows": commitment.served_workflows,
                    "formal_objects": commitment.formal_objects,
                    "integration_targets": commitment.integration_targets,
                    "summary": commitment.summary,
                    "promotion_condition": commitment.promotion_condition,
                })
            })
            .collect(),
    )
}

fn delivery_checklist_from_asset(asset_json: &str) -> Value {
    serde_json::from_str::<Value>(asset_json)
        .expect("float model frozen asset JSON should remain valid")
        .get("delivery_checklist")
        .cloned()
        .expect("float model frozen asset should carry delivery_checklist")
}

fn typed_delivery_checklist_json() -> Value {
    Value::Array(
        float_model_delivery_checklist()
            .iter()
            .map(|item| {
                json!({
                    "category": item.category,
                    "required_assets": item.required_assets,
                    "acceptance_gates": item.acceptance_gates,
                    "verification_entrypoint": item.verification_entrypoint,
                    "summary": item.summary,
                })
            })
            .collect(),
    )
}

#[test]
fn float_model_capability_boundaries_match_frozen_contract_and_asset_split() {
    let typed_boundaries = float_model_capability_boundaries();
    let typed_json = typed_capability_boundaries_json();
    let contract_json = capability_boundaries_from_asset(float_model_foundation_contract_json());
    let freeze_json = capability_boundaries_from_asset(float_model_foundation_freeze_json());

    assert_eq!(typed_boundaries.len(), 2);
    assert_eq!(typed_json, contract_json);
    assert_eq!(typed_json, freeze_json);
    assert_eq!(contract_json, freeze_json);
    assert_eq!(
        typed_boundaries
            .iter()
            .map(|boundary| boundary.boundary_id)
            .collect::<Vec<_>>(),
        vec![
            "float_model_public_mainline_boundary",
            "float_model_internal_validation_boundary",
        ]
    );
    assert_eq!(
        typed_boundaries[0].capabilities.len(),
        11,
        "public boundary should freeze the expected public capability count"
    );
    assert_eq!(
        typed_boundaries[1].capabilities.len(),
        6,
        "internal boundary should freeze the expected validation capability count"
    );
    assert_eq!(typed_boundaries[0].served_roles.len(), 2);
    assert_eq!(typed_boundaries[1].served_roles.len(), 1);
    assert!(typed_boundaries
        .iter()
        .all(|boundary| boundary.promotion_rules.len() == 2));
}

#[test]
fn float_model_relationship_matrix_matches_frozen_contract_and_asset_split() {
    let typed_relationships = float_model_relationship_matrix();
    let typed_json = typed_relationship_matrix_json();
    let contract_json = relationship_matrix_from_asset(float_model_foundation_contract_json());
    let freeze_json = relationship_matrix_from_asset(float_model_foundation_freeze_json());

    assert_eq!(typed_relationships.len(), 10);
    assert_eq!(typed_json, contract_json);
    assert_eq!(typed_json, freeze_json);
    assert_eq!(contract_json, freeze_json);
    assert_eq!(
        typed_relationships[0].relation_id,
        "workflow_precision_policy_confirmation"
    );
    assert_eq!(
        typed_relationships[3].relation_id,
        "runtime_error_model_alignment"
    );
    assert_eq!(
        typed_relationships[9].relation_id,
        "scipy_explanation_reference"
    );
    assert!(typed_relationships
        .iter()
        .all(|relation| !relation.served_workflows.is_empty()));
    assert!(typed_relationships
        .iter()
        .all(|relation| !relation.required_objects.is_empty()));
    assert!(typed_relationships
        .iter()
        .all(|relation| !relation.enforcement_assets.is_empty()));
}

#[test]
fn float_model_stage_commitments_match_frozen_contract_and_asset_split() {
    let typed_commitments = float_model_stage_commitments();
    let typed_json = typed_stage_commitments_json();
    let contract_json = stage_commitments_from_asset(float_model_foundation_contract_json());
    let freeze_json = stage_commitments_from_asset(float_model_foundation_freeze_json());

    assert_eq!(typed_commitments.len(), 5);
    assert_eq!(typed_json, contract_json);
    assert_eq!(typed_json, freeze_json);
    assert_eq!(contract_json, freeze_json);

    let public_ids: Vec<&str> = typed_commitments
        .iter()
        .filter(|commitment| commitment.commitment_level == "public_mainline")
        .map(|commitment| commitment.commitment_id)
        .collect();
    let internal_ids: Vec<&str> = typed_commitments
        .iter()
        .filter(|commitment| commitment.commitment_level == "internal_validation")
        .map(|commitment| commitment.commitment_id)
        .collect();

    assert_eq!(
        public_ids,
        vec![
            "frozen_formal_objects_public_commitment",
            "public_workflow_samples_commitment",
        ]
    );
    assert_eq!(
        internal_ids,
        vec![
            "wide_precision_proxy_internal_commitment",
            "python_surface_bridge_internal_commitment",
            "hardware_lane_internal_commitment",
        ]
    );
    assert!(typed_commitments
        .iter()
        .filter(|commitment| commitment.commitment_level == "public_mainline")
        .all(|commitment| commitment.status == "committed_now"));
    assert!(typed_commitments
        .iter()
        .filter(|commitment| commitment.commitment_level == "internal_validation")
        .all(|commitment| commitment.status == "validation_only"));
}

#[test]
fn float_model_delivery_checklist_matches_frozen_contract_and_asset_split() {
    let typed_checklist = float_model_delivery_checklist();
    let typed_json = typed_delivery_checklist_json();
    let contract_json = delivery_checklist_from_asset(float_model_foundation_contract_json());
    let freeze_json = delivery_checklist_from_asset(float_model_foundation_freeze_json());
    let valid_gate_ids: HashSet<&str> = float_model_acceptance_gates()
        .iter()
        .map(|gate| gate.gate_id)
        .collect();
    let valid_entrypoints: HashSet<&str> = HashSet::from([
        "hala.numeric.float_model_foundation_packet",
        "hala.numeric.float_model_acceptance_report",
        "hala.numeric.float_model_asset_sync_report",
    ]);

    assert_eq!(typed_checklist.len(), 6);
    assert_eq!(typed_json, contract_json);
    assert_eq!(typed_json, freeze_json);
    assert_eq!(contract_json, freeze_json);
    assert_eq!(
        typed_checklist
            .iter()
            .map(|item| item.category)
            .collect::<Vec<_>>(),
        vec![
            "functionality",
            "performance",
            "diagnostics",
            "documentation",
            "templates",
            "public_samples",
        ]
    );
    assert!(typed_checklist.iter().all(|item| item
        .acceptance_gates
        .iter()
        .all(|gate_id| valid_gate_ids.contains(*gate_id))));
    assert!(typed_checklist
        .iter()
        .all(|item| valid_entrypoints.contains(item.verification_entrypoint)));
}

#[test]
fn float_model_asset_sync_report_confirms_workspace_assets_are_in_sync() {
    let report = float_model_asset_sync_report();
    let writeback = float_model_write_foundation_assets();

    assert!(report.in_sync);
    assert_eq!(report.checked_assets, writeback.assets.len());
    assert!(report.missing_assets.is_empty());
    assert!(report.drifted_assets.is_empty());
    assert_eq!(report.asset_statuses.len(), writeback.assets.len());
    assert!(report
        .asset_statuses
        .iter()
        .all(|status| status.exists && status.in_sync));
    assert!(report.asset_statuses.iter().any(|status| status
        .resolved_path
        .ends_with("rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json")));
    assert!(report.asset_statuses.iter().any(|status| status
        .resolved_path
        .ends_with("rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json")));
    assert!(report
        .asset_statuses
        .iter()
        .any(|status| status.resolved_path.ends_with(
            "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json"
        )));
    assert!(report
        .asset_statuses
        .iter()
        .any(|status| status.resolved_path.ends_with(
            "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json"
        )));
    assert!(report
        .asset_statuses
        .iter()
        .any(|status| status.resolved_path.ends_with(
            "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json"
        )));
}

#[test]
fn float_model_asset_sync_report_flags_drift_and_missing_assets() {
    let writeback = float_model_write_foundation_assets();
    let correct_asset = writeback
        .assets
        .iter()
        .find(|asset| asset.path == "rsrc/hala-numeric/assets/float_model_foundation_freeze.json")
        .expect("foundation freeze asset");
    let drifted_asset = writeback
        .assets
        .iter()
        .find(|asset| {
            asset.path == "rsrc/hala-numeric/documentation/float_model_foundation_contract.json"
        })
        .expect("foundation contract asset");
    let temp_root = std::env::temp_dir().join(format!(
        "hala_float_model_asset_sync_test_{}_{}",
        std::process::id(),
        SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("wall clock after unix epoch")
            .as_nanos()
    ));

    fs::create_dir_all(&temp_root).expect("create temp root");

    let correct_path = temp_root.join(correct_asset.path);
    fs::create_dir_all(
        correct_path
            .parent()
            .expect("foundation asset path should have a parent"),
    )
    .expect("create correct asset parent");
    fs::write(&correct_path, correct_asset.contents).expect("write correct asset");

    let drifted_path = temp_root.join(drifted_asset.path);
    fs::create_dir_all(
        drifted_path
            .parent()
            .expect("foundation asset path should have a parent"),
    )
    .expect("create drifted asset parent");
    fs::write(&drifted_path, "{\"drifted\":true}\n").expect("write drifted asset");

    let report = float_model_asset_sync_report_at(&temp_root);

    assert!(!report.in_sync);
    assert_eq!(report.checked_assets, writeback.assets.len());
    assert!(report
        .drifted_assets
        .contains(&"rsrc/hala-numeric/documentation/float_model_foundation_contract.json"));
    assert!(report
        .missing_assets
        .contains(&"rsrc/hala-numeric/packages/float_model_result_object_pack.json"));
    assert!(report
        .asset_statuses
        .iter()
        .any(|status| status.asset_path == correct_asset.path && status.exists && status.in_sync));
    assert!(report
        .asset_statuses
        .iter()
        .any(|status| status.asset_path == drifted_asset.path && status.exists && !status.in_sync));

    fs::remove_dir_all(&temp_root).expect("remove temp root");
}

#[test]
fn float_model_single_asset_helpers_match_writeback_and_sync_surface() {
    let sync_report = float_model_asset_sync_report();
    let writeback = float_model_write_foundation_assets();
    let foundation_asset_path = "rsrc/hala-numeric/assets/float_model_foundation_freeze.json";
    let workspace_asset_path = "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json";

    let foundation_asset =
        float_model_foundation_asset_document(foundation_asset_path).expect("foundation asset");
    let workspace_asset =
        float_model_foundation_asset_document(workspace_asset_path).expect("workspace asset");
    let foundation_status =
        float_model_asset_status(foundation_asset_path).expect("foundation status");
    let workspace_status =
        float_model_asset_status(workspace_asset_path).expect("workspace status");

    assert_eq!(foundation_asset.path, foundation_asset_path);
    assert_eq!(
        foundation_asset.contents,
        float_model_foundation_freeze_json()
    );
    assert!(writeback.assets.contains(foundation_asset));
    assert_eq!(workspace_asset.path, workspace_asset_path);
    assert_eq!(workspace_asset.contents, float_model_workspace_entry_json());
    assert!(writeback.assets.contains(workspace_asset));

    assert!(foundation_status.exists);
    assert!(foundation_status.in_sync);
    assert_eq!(foundation_status.asset_path, foundation_asset_path);
    assert!(workspace_status.exists);
    assert!(workspace_status.in_sync);
    assert_eq!(workspace_status.asset_path, workspace_asset_path);
    assert_eq!(
        sync_report
            .asset_statuses
            .iter()
            .find(|status| status.asset_path == foundation_asset_path),
        Some(&foundation_status)
    );
    assert_eq!(
        sync_report
            .asset_statuses
            .iter()
            .find(|status| status.asset_path == workspace_asset_path),
        Some(&workspace_status)
    );

    assert!(float_model_foundation_asset_document("missing_asset").is_none());
    assert!(float_model_asset_status("missing_asset").is_none());
}

#[test]
fn float_model_single_asset_write_helper_preserves_targeted_document() {
    let foundation_asset_path = "rsrc/hala-numeric/assets/float_model_foundation_freeze.json";
    let workspace_asset_path = "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json";
    let foundation_asset =
        float_model_foundation_asset_document(foundation_asset_path).expect("foundation asset");
    let temp_root = std::env::temp_dir().join(format!(
        "hala_float_model_single_asset_write_{}_{}",
        std::process::id(),
        SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("wall clock after unix epoch")
            .as_nanos()
    ));

    fs::create_dir_all(&temp_root).expect("create temp root");

    let written_path =
        float_model_write_foundation_asset_document(foundation_asset_path, &temp_root)
            .expect("write foundation asset");
    assert_eq!(written_path, temp_root.join(foundation_asset_path));
    assert_eq!(
        fs::read_to_string(&written_path).expect("read written foundation asset"),
        foundation_asset.contents
    );
    assert!(!temp_root.join(workspace_asset_path).exists());

    let foundation_status =
        float_model_asset_status_at(foundation_asset_path, &temp_root).expect("foundation status");
    let workspace_status =
        float_model_asset_status_at(workspace_asset_path, &temp_root).expect("workspace status");
    assert!(foundation_status.exists);
    assert!(foundation_status.in_sync);
    assert!(!workspace_status.exists);
    assert!(!workspace_status.in_sync);

    let missing_error =
        float_model_write_foundation_asset_document("missing_asset", &temp_root).unwrap_err();
    assert_eq!(missing_error.kind(), std::io::ErrorKind::NotFound);

    fs::remove_dir_all(&temp_root).expect("remove temp root");
}

#[test]
fn float_model_formal_object_semantics_match_frozen_contract_and_asset_split() {
    let typed_semantics = float_model_formal_object_semantics();
    let formal_objects = float_model_formal_objects();
    let typed_json = typed_formal_object_semantics_json();
    let contract_json = formal_object_semantics_from_asset(float_model_foundation_contract_json());
    let freeze_json = formal_object_semantics_from_asset(float_model_foundation_freeze_json());
    let valid_pack_routes: HashSet<&str> = HashSet::from([
        "float_model_result_object_pack",
        "float_model_diagnostic_cache_pack",
    ]);
    let valid_workspace_targets: HashSet<&str> =
        HashSet::from(["desktop_shell.workspace", "task_scheduler", "project_space"]);

    assert_eq!(typed_semantics.len(), 4);
    assert_eq!(formal_objects.len(), 4);
    assert_eq!(typed_json, contract_json);
    assert_eq!(typed_json, freeze_json);
    assert_eq!(contract_json, freeze_json);
    assert_eq!(
        typed_semantics
            .iter()
            .map(|semantic| semantic.object_id)
            .collect::<Vec<_>>(),
        formal_objects
            .iter()
            .map(|object| object.object_id)
            .collect::<Vec<_>>()
    );

    for (semantic, formal_object) in typed_semantics.iter().zip(formal_objects.iter()) {
        let expected_suffix = formal_object
            .asset_path
            .rsplit('/')
            .next()
            .expect("formal object asset path should carry an object suffix");

        assert_eq!(semantic.object_id, formal_object.object_id);
        assert_eq!(expected_suffix, formal_object.object_id);
        assert_eq!(semantic.pack_carrier_routes.len(), 2);
        assert_eq!(semantic.workspace_entry_routes.len(), 3);
        assert!(semantic
            .pack_carrier_routes
            .iter()
            .all(|route| valid_pack_routes.contains(route.pack_id)));
        assert!(semantic
            .workspace_entry_routes
            .iter()
            .all(|route| valid_workspace_targets.contains(route.entry_target)));
        assert_eq!(
            semantic
                .pack_carrier_routes
                .iter()
                .map(|route| route.pack_id)
                .collect::<HashSet<_>>(),
            valid_pack_routes
        );
        assert_eq!(
            semantic
                .workspace_entry_routes
                .iter()
                .map(|route| route.entry_target)
                .collect::<HashSet<_>>(),
            valid_workspace_targets
        );
        assert_eq!(
            semantic.pack_carrier_routes[0].route, formal_object.asset_path,
            "result pack route should stay aligned with the typed formal object asset path"
        );
        assert!(semantic
            .pack_carrier_routes
            .iter()
            .all(|route| route.route.ends_with(expected_suffix)));
        assert!(semantic
            .workspace_entry_routes
            .iter()
            .all(|route| route.route.ends_with(expected_suffix)));
    }
}
