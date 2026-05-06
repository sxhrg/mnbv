//! HaLa Statistics — Descriptive stats, distributions, hypothesis tests, regression

use std::f64::consts::PI;

pub const HALA_STATS_FOUNDATION_PACKET_ID: &str = "P1-STATS-DIRECTION07-FOUNDATION-001";
pub const HALA_STATS_FORMAL_OBJECT_PACKET_ID: &str = "P1-STATS-FORMAL-OBJECTS-001";

// ── RNG (Xoshiro256**) ──

pub const HALA_STATS_FOUNDATION_FREEZE_MANIFEST: &str =
    include_str!("../assets/stats_foundation_freeze.json");
pub const HALA_STATS_FOUNDATION_FREEZE_INTERNAL_SEED: &str =
    include_str!("../assets/stats_foundation_freeze_internal_seed.json");
pub const HALA_STATS_ACCEPTANCE_REPORT: &str =
    include_str!("../acceptance_reports/stats_foundation_freeze_regression.json");
pub const HALA_STATS_RESULT_OBJECT_PACKAGE_CONTRACT: &str =
    include_str!("../documentation/stats_result_object_package_contract.json");
pub const HALA_STATS_STATISTICAL_SUMMARY_OBJECT_ASSET: &str =
    include_str!("../stats_result_object_package/statistical_summary_object.json");
pub const HALA_STATS_ROBUST_METRICS_TABLE_ASSET: &str =
    include_str!("../stats_result_object_package/robust_metrics_table.json");
pub const HALA_STATS_DISTRIBUTION_COMPARE_CARD_ASSET: &str =
    include_str!("../stats_result_object_package/distribution_compare_card.json");
pub const HALA_STATS_OUTLIER_SAMPLE_RECORD_ASSET: &str =
    include_str!("../stats_result_object_package/outlier_sample_record.json");
pub const HALA_STATS_ESTIMATION_TEST_CACHE_PACKAGE_ASSET: &str =
    include_str!("../estimation_and_test_cache_package/cache_package.json");
pub const HALA_STATS_RESULT_INTERPRETATION_ASSET: &str =
    include_str!("../stats_result_object_package/result_interpretation.json");
pub const HALA_STATS_RESULT_OBJECT_PACKAGE_ASSET: &str =
    include_str!("../stats_result_object_package/result_object_package.json");
pub const HALA_STATS_CAPABILITY_COMMITMENT_CONTRACT: &str =
    include_str!("../documentation/stats_capability_commitment_contract.json");
pub const HALA_STATS_FOUNDATION_BACKFLOW_CONTRACT: &str =
    include_str!("../documentation/stats_foundation_backflow_contract.json");
pub const HALA_STATS_FOUNDATION_STAGE_CHECKLIST: &str =
    include_str!("../documentation/stats_foundation_stage_checklist.json");
pub const HALA_STATS_DESCRIPTIVE_ROBUST_TEACHING_TEMPLATE: &str =
    include_str!("../templates/descriptive_robust_teaching_template.json");
pub const HALA_STATS_DISTRIBUTION_REPLICATION_TEMPLATE: &str =
    include_str!("../templates/distribution_family_replication_template.json");
pub const HALA_STATS_RESULT_OBJECT_PACKAGE_BASELINE_PROFILE: &str =
    include_str!("../performance_profiles/stats_result_object_package_baseline.json");
pub const HALA_STATS_HARDWARE_PROMOTION_EVALUATION_PROFILE: &str =
    include_str!("../performance_profiles/hardware_promotion_evaluation.json");
pub const HALA_STATS_EXTERNAL_REFERENCE_EXIT_PLAN: &str =
    include_str!("../bridge_plans/external_reference_exit.json");
pub const HALA_STATS_WORKSPACE_ENTRY: &str =
    include_str!("../workspace_entry/stats_workspace_entry.json");
pub const HALA_STATS_OBJECT_MODELING_WORKFLOW_ENTRY: &str = include_str!(
    "../workspace_entry/statistical_object_modeling_and_experiment_boundary_confirmation_workflow_entry.json"
);
pub const HALA_STATS_DATA_INGESTION_WORKFLOW_ENTRY: &str =
    include_str!("../workspace_entry/data_ingestion_and_cleaning_normalization_workflow_entry.json");
pub const HALA_STATS_MODEL_SELECTION_WORKFLOW_ENTRY: &str =
    include_str!("../workspace_entry/model_selection_and_inference_configuration_workflow_entry.json");
pub const HALA_STATS_DESCRIPTIVE_TEACHING_CASE: &str =
    include_str!("../public_samples/descriptive_teaching_case_v1.json");
pub const HALA_STATS_DISTRIBUTION_REPLICATION_CASE: &str =
    include_str!("../public_samples/distribution_family_replication_case_v1.json");
pub const HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_CASE: &str =
    include_str!("../public_samples/internal_weighted_summary_benchmark_v1.json");
pub const HALA_STATS_DESCRIPTIVE_TEACHING_CASE_PACKAGE: &str =
    include_str!("../public_samples/descriptive_teaching_case_package_v1.json");
pub const HALA_STATS_DISTRIBUTION_REPLICATION_CASE_PACKAGE: &str =
    include_str!("../public_samples/distribution_family_replication_case_package_v1.json");
pub const HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_PACKAGE: &str =
    include_str!("../public_samples/internal_weighted_summary_benchmark_package_v1.json");
pub static HALA_STATS_FROZEN_ASSET_REGISTRY: [(&str, &str); 25] = [
    (
        "assets/stats_foundation_freeze.json",
        HALA_STATS_FOUNDATION_FREEZE_MANIFEST,
    ),
    (
        "acceptance_reports/stats_foundation_freeze_regression.json",
        HALA_STATS_ACCEPTANCE_REPORT,
    ),
    (
        "documentation/stats_result_object_package_contract.json",
        HALA_STATS_RESULT_OBJECT_PACKAGE_CONTRACT,
    ),
    (
        "stats_result_object_package/statistical_summary_object.json",
        HALA_STATS_STATISTICAL_SUMMARY_OBJECT_ASSET,
    ),
    (
        "stats_result_object_package/robust_metrics_table.json",
        HALA_STATS_ROBUST_METRICS_TABLE_ASSET,
    ),
    (
        "stats_result_object_package/distribution_compare_card.json",
        HALA_STATS_DISTRIBUTION_COMPARE_CARD_ASSET,
    ),
    (
        "stats_result_object_package/outlier_sample_record.json",
        HALA_STATS_OUTLIER_SAMPLE_RECORD_ASSET,
    ),
    (
        "estimation_and_test_cache_package/cache_package.json",
        HALA_STATS_ESTIMATION_TEST_CACHE_PACKAGE_ASSET,
    ),
    (
        "stats_result_object_package/result_interpretation.json",
        HALA_STATS_RESULT_INTERPRETATION_ASSET,
    ),
    (
        "stats_result_object_package/result_object_package.json",
        HALA_STATS_RESULT_OBJECT_PACKAGE_ASSET,
    ),
    (
        "documentation/stats_capability_commitment_contract.json",
        HALA_STATS_CAPABILITY_COMMITMENT_CONTRACT,
    ),
    (
        "documentation/stats_foundation_backflow_contract.json",
        HALA_STATS_FOUNDATION_BACKFLOW_CONTRACT,
    ),
    (
        "documentation/stats_foundation_stage_checklist.json",
        HALA_STATS_FOUNDATION_STAGE_CHECKLIST,
    ),
    (
        "templates/descriptive_robust_teaching_template.json",
        HALA_STATS_DESCRIPTIVE_ROBUST_TEACHING_TEMPLATE,
    ),
    (
        "templates/distribution_family_replication_template.json",
        HALA_STATS_DISTRIBUTION_REPLICATION_TEMPLATE,
    ),
    (
        "performance_profiles/stats_result_object_package_baseline.json",
        HALA_STATS_RESULT_OBJECT_PACKAGE_BASELINE_PROFILE,
    ),
    (
        "bridge_plans/external_reference_exit.json",
        HALA_STATS_EXTERNAL_REFERENCE_EXIT_PLAN,
    ),
    (
        "workspace_entry/stats_workspace_entry.json",
        HALA_STATS_WORKSPACE_ENTRY,
    ),
    (
        "workspace_entry/statistical_object_modeling_and_experiment_boundary_confirmation_workflow_entry.json",
        HALA_STATS_OBJECT_MODELING_WORKFLOW_ENTRY,
    ),
    (
        "workspace_entry/data_ingestion_and_cleaning_normalization_workflow_entry.json",
        HALA_STATS_DATA_INGESTION_WORKFLOW_ENTRY,
    ),
    (
        "workspace_entry/model_selection_and_inference_configuration_workflow_entry.json",
        HALA_STATS_MODEL_SELECTION_WORKFLOW_ENTRY,
    ),
    (
        "public_samples/descriptive_teaching_case_v1.json",
        HALA_STATS_DESCRIPTIVE_TEACHING_CASE,
    ),
    (
        "public_samples/distribution_family_replication_case_v1.json",
        HALA_STATS_DISTRIBUTION_REPLICATION_CASE,
    ),
    (
        "public_samples/descriptive_teaching_case_package_v1.json",
        HALA_STATS_DESCRIPTIVE_TEACHING_CASE_PACKAGE,
    ),
    (
        "public_samples/distribution_family_replication_case_package_v1.json",
        HALA_STATS_DISTRIBUTION_REPLICATION_CASE_PACKAGE,
    ),
];
pub static HALA_STATS_INTERNAL_FROZEN_ASSET_REGISTRY: [(&str, &str); 4] = [
    (
        "assets/stats_foundation_freeze_internal_seed.json",
        HALA_STATS_FOUNDATION_FREEZE_INTERNAL_SEED,
    ),
    (
        "performance_profiles/hardware_promotion_evaluation.json",
        HALA_STATS_HARDWARE_PROMOTION_EVALUATION_PROFILE,
    ),
    (
        "public_samples/internal_weighted_summary_benchmark_v1.json",
        HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_CASE,
    ),
    (
        "public_samples/internal_weighted_summary_benchmark_package_v1.json",
        HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_PACKAGE,
    ),
];
pub static HALA_STATS_FOUNDATION_FORMAL_OBJECT_DELIVERABLE_BUNDLE: [(&str, &str); 7] = [
    (
        "stats_result_object_package/statistical_summary_object.json",
        HALA_STATS_STATISTICAL_SUMMARY_OBJECT_ASSET,
    ),
    (
        "stats_result_object_package/robust_metrics_table.json",
        HALA_STATS_ROBUST_METRICS_TABLE_ASSET,
    ),
    (
        "stats_result_object_package/distribution_compare_card.json",
        HALA_STATS_DISTRIBUTION_COMPARE_CARD_ASSET,
    ),
    (
        "stats_result_object_package/outlier_sample_record.json",
        HALA_STATS_OUTLIER_SAMPLE_RECORD_ASSET,
    ),
    (
        "estimation_and_test_cache_package/cache_package.json",
        HALA_STATS_ESTIMATION_TEST_CACHE_PACKAGE_ASSET,
    ),
    (
        "stats_result_object_package/result_interpretation.json",
        HALA_STATS_RESULT_INTERPRETATION_ASSET,
    ),
    (
        "stats_result_object_package/result_object_package.json",
        HALA_STATS_RESULT_OBJECT_PACKAGE_ASSET,
    ),
];
pub static HALA_STATS_FOUNDATION_ACCEPTANCE_REPORT_DELIVERABLE_BUNDLE: [(&str, &str); 1] = [(
    "acceptance_reports/stats_foundation_freeze_regression.json",
    HALA_STATS_ACCEPTANCE_REPORT,
)];
pub static HALA_STATS_RESULT_OBJECT_PACKAGE_CONTRACT_DELIVERABLE_BUNDLE: [(&str, &str); 1] = [(
    "documentation/stats_result_object_package_contract.json",
    HALA_STATS_RESULT_OBJECT_PACKAGE_CONTRACT,
)];
pub static HALA_STATS_TEACHING_AND_REPLICATION_TEMPLATE_DELIVERABLE_BUNDLE: [(&str, &str); 2] = [
    (
        "templates/descriptive_robust_teaching_template.json",
        HALA_STATS_DESCRIPTIVE_ROBUST_TEACHING_TEMPLATE,
    ),
    (
        "templates/distribution_family_replication_template.json",
        HALA_STATS_DISTRIBUTION_REPLICATION_TEMPLATE,
    ),
];
pub static HALA_STATS_PUBLIC_SAMPLE_PACKAGE_DELIVERABLE_BUNDLE: [(&str, &str); 4] = [
    (
        "public_samples/descriptive_teaching_case_v1.json",
        HALA_STATS_DESCRIPTIVE_TEACHING_CASE,
    ),
    (
        "public_samples/distribution_family_replication_case_v1.json",
        HALA_STATS_DISTRIBUTION_REPLICATION_CASE,
    ),
    (
        "public_samples/descriptive_teaching_case_package_v1.json",
        HALA_STATS_DESCRIPTIVE_TEACHING_CASE_PACKAGE,
    ),
    (
        "public_samples/distribution_family_replication_case_package_v1.json",
        HALA_STATS_DISTRIBUTION_REPLICATION_CASE_PACKAGE,
    ),
];
pub static HALA_STATS_WORKSPACE_ENTRY_DELIVERABLE_BUNDLE: [(&str, &str); 4] = [
    (
        "workspace_entry/stats_workspace_entry.json",
        HALA_STATS_WORKSPACE_ENTRY,
    ),
    (
        "workspace_entry/statistical_object_modeling_and_experiment_boundary_confirmation_workflow_entry.json",
        HALA_STATS_OBJECT_MODELING_WORKFLOW_ENTRY,
    ),
    (
        "workspace_entry/data_ingestion_and_cleaning_normalization_workflow_entry.json",
        HALA_STATS_DATA_INGESTION_WORKFLOW_ENTRY,
    ),
    (
        "workspace_entry/model_selection_and_inference_configuration_workflow_entry.json",
        HALA_STATS_MODEL_SELECTION_WORKFLOW_ENTRY,
    ),
];
pub static HALA_STATS_CAPABILITY_COMMITMENT_DELIVERABLE_BUNDLE: [(&str, &str); 1] = [(
    "documentation/stats_capability_commitment_contract.json",
    HALA_STATS_CAPABILITY_COMMITMENT_CONTRACT,
)];
pub static HALA_STATS_FOUNDATION_BACKFLOW_DELIVERABLE_BUNDLE: [(&str, &str); 1] = [(
    "documentation/stats_foundation_backflow_contract.json",
    HALA_STATS_FOUNDATION_BACKFLOW_CONTRACT,
)];
pub static HALA_STATS_FOUNDATION_STAGE_CHECKLIST_DELIVERABLE_BUNDLE: [(&str, &str); 1] = [(
    "documentation/stats_foundation_stage_checklist.json",
    HALA_STATS_FOUNDATION_STAGE_CHECKLIST,
)];
pub static HALA_STATS_BASELINE_PROFILE_DELIVERABLE_BUNDLE: [(&str, &str); 1] = [(
    "performance_profiles/stats_result_object_package_baseline.json",
    HALA_STATS_RESULT_OBJECT_PACKAGE_BASELINE_PROFILE,
)];

pub fn hala_stats_foundation_freeze_manifest() -> &'static str {
    HALA_STATS_FOUNDATION_FREEZE_MANIFEST
}

pub fn hala_stats_internal_foundation_freeze_manifest() -> &'static str {
    HALA_STATS_FOUNDATION_FREEZE_INTERNAL_SEED
}

pub fn hala_stats_foundation_packet_id() -> &'static str {
    HALA_STATS_FOUNDATION_PACKET_ID
}

pub fn hala_stats_formal_object_packet_id() -> &'static str {
    HALA_STATS_FORMAL_OBJECT_PACKET_ID
}

pub fn hala_stats_acceptance_report() -> &'static str {
    HALA_STATS_ACCEPTANCE_REPORT
}

pub fn hala_stats_result_object_package_contract() -> &'static str {
    HALA_STATS_RESULT_OBJECT_PACKAGE_CONTRACT
}

pub fn hala_stats_statistical_summary_object_asset() -> &'static str {
    HALA_STATS_STATISTICAL_SUMMARY_OBJECT_ASSET
}

pub fn hala_stats_robust_metrics_table_asset() -> &'static str {
    HALA_STATS_ROBUST_METRICS_TABLE_ASSET
}

pub fn hala_stats_distribution_compare_card_asset() -> &'static str {
    HALA_STATS_DISTRIBUTION_COMPARE_CARD_ASSET
}

pub fn hala_stats_outlier_sample_record_asset() -> &'static str {
    HALA_STATS_OUTLIER_SAMPLE_RECORD_ASSET
}

pub fn hala_stats_estimation_test_cache_package_asset() -> &'static str {
    HALA_STATS_ESTIMATION_TEST_CACHE_PACKAGE_ASSET
}

pub fn hala_stats_result_interpretation_asset() -> &'static str {
    HALA_STATS_RESULT_INTERPRETATION_ASSET
}

pub fn hala_stats_result_object_package_asset() -> &'static str {
    HALA_STATS_RESULT_OBJECT_PACKAGE_ASSET
}

pub fn hala_stats_capability_commitment_contract() -> &'static str {
    HALA_STATS_CAPABILITY_COMMITMENT_CONTRACT
}

pub fn hala_stats_foundation_backflow_contract() -> &'static str {
    HALA_STATS_FOUNDATION_BACKFLOW_CONTRACT
}

pub fn hala_stats_foundation_stage_checklist() -> &'static str {
    HALA_STATS_FOUNDATION_STAGE_CHECKLIST
}

pub fn hala_stats_descriptive_robust_teaching_template() -> &'static str {
    HALA_STATS_DESCRIPTIVE_ROBUST_TEACHING_TEMPLATE
}

pub fn hala_stats_distribution_replication_template() -> &'static str {
    HALA_STATS_DISTRIBUTION_REPLICATION_TEMPLATE
}

pub fn hala_stats_result_object_package_baseline_profile() -> &'static str {
    HALA_STATS_RESULT_OBJECT_PACKAGE_BASELINE_PROFILE
}

pub fn hala_stats_hardware_promotion_evaluation_profile() -> &'static str {
    HALA_STATS_HARDWARE_PROMOTION_EVALUATION_PROFILE
}

pub fn hala_stats_internal_hardware_promotion_evaluation_profile() -> &'static str {
    HALA_STATS_HARDWARE_PROMOTION_EVALUATION_PROFILE
}

pub fn hala_stats_external_reference_exit_plan() -> &'static str {
    HALA_STATS_EXTERNAL_REFERENCE_EXIT_PLAN
}

pub fn hala_stats_workspace_entry() -> &'static str {
    HALA_STATS_WORKSPACE_ENTRY
}

pub fn hala_stats_statistical_object_modeling_and_experiment_boundary_workflow_entry() -> &'static str {
    HALA_STATS_OBJECT_MODELING_WORKFLOW_ENTRY
}

pub fn hala_stats_data_ingestion_and_cleaning_normalization_workflow_entry() -> &'static str {
    HALA_STATS_DATA_INGESTION_WORKFLOW_ENTRY
}

pub fn hala_stats_model_selection_and_inference_configuration_workflow_entry() -> &'static str {
    HALA_STATS_MODEL_SELECTION_WORKFLOW_ENTRY
}

pub fn hala_stats_workflow_entry_asset_path(workflow_id: &str) -> Option<&'static str> {
    match workflow_id {
        "statistical_object_modeling_and_experiment_boundary_confirmation" => {
            Some(
                "workspace_entry/statistical_object_modeling_and_experiment_boundary_confirmation_workflow_entry.json",
            )
        }
        "data_ingestion_and_cleaning_normalization" => {
            Some("workspace_entry/data_ingestion_and_cleaning_normalization_workflow_entry.json")
        }
        "model_selection_and_inference_configuration" => {
            Some("workspace_entry/model_selection_and_inference_configuration_workflow_entry.json")
        }
        _ => None,
    }
}

pub fn hala_stats_workflow_entry_asset(workflow_id: &str) -> Option<&'static str> {
    hala_stats_workflow_entry_asset_path(workflow_id).and_then(hala_stats_frozen_asset)
}

pub fn hala_stats_formal_object_asset_path(formal_object_id: &str) -> Option<&'static str> {
    match formal_object_id {
        "statistical_summary_object" => {
            Some("stats_result_object_package/statistical_summary_object.json")
        }
        "robust_metrics_table" => Some("stats_result_object_package/robust_metrics_table.json"),
        "distribution_compare_card" => {
            Some("stats_result_object_package/distribution_compare_card.json")
        }
        "outlier_sample_record" => Some("stats_result_object_package/outlier_sample_record.json"),
        _ => None,
    }
}

pub fn hala_stats_formal_object_asset(formal_object_id: &str) -> Option<&'static str> {
    hala_stats_formal_object_asset_path(formal_object_id).and_then(hala_stats_frozen_asset)
}

pub fn hala_stats_template_asset_path(template_id: &str) -> Option<&'static str> {
    match template_id {
        "stats_result_object_package_contract" => {
            Some("documentation/stats_result_object_package_contract.json")
        }
        "descriptive_robust_teaching_template" => {
            Some("templates/descriptive_robust_teaching_template.json")
        }
        "distribution_family_replication_template" => {
            Some("templates/distribution_family_replication_template.json")
        }
        _ => None,
    }
}

pub fn hala_stats_template_asset(template_id: &str) -> Option<&'static str> {
    hala_stats_template_asset_path(template_id).and_then(hala_stats_frozen_asset)
}

pub fn hala_stats_stage_deliverable_asset_path(deliverable_id: &str) -> Option<&'static str> {
    match deliverable_id {
        "foundation_formal_objects" => Some("stats_result_object_package"),
        "foundation_acceptance_report" => {
            Some("acceptance_reports/stats_foundation_freeze_regression")
        }
        "result_object_package_contract" => {
            Some("documentation/stats_result_object_package_contract.json")
        }
        "teaching_and_replication_templates" => Some("templates"),
        "public_sample_packages" => Some("public_samples"),
        "workspace_entry_bundle" => Some("desktop_shell.workspace/stats_descriptive_robust_workspace_entry"),
        "capability_commitment_contract" => {
            Some("documentation/stats_capability_commitment_contract.json")
        }
        "shared_foundation_backflow_contract" => {
            Some("documentation/stats_foundation_backflow_contract.json")
        }
        "foundation_stage_checklist" => {
            Some("documentation/stats_foundation_stage_checklist.json")
        }
        "stats_result_object_package_baseline_profile" => {
            Some("performance_profiles/stats_result_object_package_baseline.json")
        }
        _ => None,
    }
}

pub fn hala_stats_stage_deliverable_asset(deliverable_id: &str) -> Option<&'static str> {
    match deliverable_id {
        "foundation_acceptance_report" => Some(hala_stats_acceptance_report()),
        "result_object_package_contract" => Some(hala_stats_result_object_package_contract()),
        "capability_commitment_contract" => Some(hala_stats_capability_commitment_contract()),
        "shared_foundation_backflow_contract" => Some(hala_stats_foundation_backflow_contract()),
        "foundation_stage_checklist" => Some(hala_stats_foundation_stage_checklist()),
        "stats_result_object_package_baseline_profile" => {
            Some(hala_stats_result_object_package_baseline_profile())
        }
        _ => None,
    }
}

pub fn hala_stats_stage_deliverable_asset_bundle(
    deliverable_id: &str,
) -> Option<&'static [(&'static str, &'static str)]> {
    match deliverable_id {
        "foundation_formal_objects" => {
            Some(&HALA_STATS_FOUNDATION_FORMAL_OBJECT_DELIVERABLE_BUNDLE)
        }
        "foundation_acceptance_report" => {
            Some(&HALA_STATS_FOUNDATION_ACCEPTANCE_REPORT_DELIVERABLE_BUNDLE)
        }
        "result_object_package_contract" => {
            Some(&HALA_STATS_RESULT_OBJECT_PACKAGE_CONTRACT_DELIVERABLE_BUNDLE)
        }
        "teaching_and_replication_templates" => {
            Some(&HALA_STATS_TEACHING_AND_REPLICATION_TEMPLATE_DELIVERABLE_BUNDLE)
        }
        "public_sample_packages" => Some(&HALA_STATS_PUBLIC_SAMPLE_PACKAGE_DELIVERABLE_BUNDLE),
        "workspace_entry_bundle" => Some(&HALA_STATS_WORKSPACE_ENTRY_DELIVERABLE_BUNDLE),
        "capability_commitment_contract" => {
            Some(&HALA_STATS_CAPABILITY_COMMITMENT_DELIVERABLE_BUNDLE)
        }
        "shared_foundation_backflow_contract" => {
            Some(&HALA_STATS_FOUNDATION_BACKFLOW_DELIVERABLE_BUNDLE)
        }
        "foundation_stage_checklist" => {
            Some(&HALA_STATS_FOUNDATION_STAGE_CHECKLIST_DELIVERABLE_BUNDLE)
        }
        "stats_result_object_package_baseline_profile" => {
            Some(&HALA_STATS_BASELINE_PROFILE_DELIVERABLE_BUNDLE)
        }
        _ => None,
    }
}

pub fn hala_stats_descriptive_teaching_case() -> &'static str {
    HALA_STATS_DESCRIPTIVE_TEACHING_CASE
}

pub fn hala_stats_distribution_replication_case() -> &'static str {
    HALA_STATS_DISTRIBUTION_REPLICATION_CASE
}

pub fn hala_stats_internal_weighted_benchmark_case() -> &'static str {
    HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_CASE
}

pub fn hala_stats_descriptive_teaching_case_package() -> &'static str {
    HALA_STATS_DESCRIPTIVE_TEACHING_CASE_PACKAGE
}

pub fn hala_stats_distribution_replication_case_package() -> &'static str {
    HALA_STATS_DISTRIBUTION_REPLICATION_CASE_PACKAGE
}

pub fn hala_stats_internal_weighted_benchmark_package() -> &'static str {
    HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_PACKAGE
}

pub fn hala_stats_public_sample_case_asset_path(sample_id: &str) -> Option<&'static str> {
    match sample_id {
        "descriptive_teaching_case_v1" => Some("public_samples/descriptive_teaching_case_v1.json"),
        "distribution_family_replication_case_v1" => {
            Some("public_samples/distribution_family_replication_case_v1.json")
        }
        _ => None,
    }
}

pub fn hala_stats_public_sample_case_asset(sample_id: &str) -> Option<&'static str> {
    hala_stats_public_sample_case_asset_path(sample_id).and_then(hala_stats_frozen_asset)
}

pub fn hala_stats_public_sample_package_asset_path(sample_id: &str) -> Option<&'static str> {
    match sample_id {
        "descriptive_teaching_case_v1" => {
            Some("public_samples/descriptive_teaching_case_package_v1.json")
        }
        "distribution_family_replication_case_v1" => {
            Some("public_samples/distribution_family_replication_case_package_v1.json")
        }
        _ => None,
    }
}

pub fn hala_stats_public_sample_package_asset(sample_id: &str) -> Option<&'static str> {
    hala_stats_public_sample_package_asset_path(sample_id).and_then(hala_stats_frozen_asset)
}

pub fn hala_stats_internal_validation_sample_case_asset_path(
    sample_id: &str,
) -> Option<&'static str> {
    match sample_id {
        "internal_weighted_summary_benchmark_v1" => {
            Some("public_samples/internal_weighted_summary_benchmark_v1.json")
        }
        _ => None,
    }
}

pub fn hala_stats_internal_validation_sample_case_asset(
    sample_id: &str,
) -> Option<&'static str> {
    hala_stats_internal_validation_sample_case_asset_path(sample_id)
        .and_then(hala_stats_internal_frozen_asset)
}

pub fn hala_stats_internal_validation_sample_package_asset_path(
    sample_id: &str,
) -> Option<&'static str> {
    match sample_id {
        "internal_weighted_summary_benchmark_v1" => {
            Some("public_samples/internal_weighted_summary_benchmark_package_v1.json")
        }
        _ => None,
    }
}

pub fn hala_stats_internal_validation_sample_package_asset(
    sample_id: &str,
) -> Option<&'static str> {
    hala_stats_internal_validation_sample_package_asset_path(sample_id)
        .and_then(hala_stats_internal_frozen_asset)
}

pub fn hala_stats_frozen_asset_registry() -> &'static [(&'static str, &'static str)] {
    &HALA_STATS_FROZEN_ASSET_REGISTRY
}

pub fn hala_stats_internal_frozen_asset_registry() -> &'static [(&'static str, &'static str)] {
    &HALA_STATS_INTERNAL_FROZEN_ASSET_REGISTRY
}

pub fn hala_stats_frozen_asset(asset_path: &str) -> Option<&'static str> {
    HALA_STATS_FROZEN_ASSET_REGISTRY
        .iter()
        .find_map(|(path, payload)| (*path == asset_path).then_some(*payload))
}

pub fn hala_stats_internal_frozen_asset(asset_path: &str) -> Option<&'static str> {
    HALA_STATS_INTERNAL_FROZEN_ASSET_REGISTRY
        .iter()
        .find_map(|(path, payload)| (*path == asset_path).then_some(*payload))
}

pub struct Xoshiro256 {
    state: [u64; 4],
}
impl Xoshiro256 {
    pub fn new(seed: u64) -> Self {
        let mut s = [
            seed,
            seed.wrapping_mul(6364136223846793005).wrapping_add(1),
            seed.wrapping_mul(1442695040888963407).wrapping_add(3),
            seed.wrapping_mul(3935559000370003845).wrapping_add(7),
        ];
        if s.iter().all(|&x| x == 0) {
            s[0] = 1;
        }
        Xoshiro256 { state: s }
    }
    pub fn next_u64(&mut self) -> u64 {
        let result = self.state[1].wrapping_mul(5).rotate_left(7).wrapping_mul(9);
        let t = self.state[1] << 17;
        self.state[2] ^= self.state[0];
        self.state[3] ^= self.state[1];
        self.state[1] ^= self.state[2];
        self.state[0] ^= self.state[3];
        self.state[2] ^= t;
        self.state[3] = self.state[3].rotate_left(45);
        result
    }
    pub fn next_f64(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 / (1u64 << 53) as f64
    }
    pub fn normal(&mut self) -> f64 {
        let u1 = self.next_f64().max(1e-15);
        let u2 = self.next_f64();
        (-2.0 * u1.ln()).sqrt() * (2.0 * PI * u2).cos()
    }
}

// ── Descriptive statistics ──

pub fn mean(data: &[f64]) -> f64 {
    data.iter().sum::<f64>() / data.len() as f64
}

pub fn variance(data: &[f64], ddof: usize) -> f64 {
    let m = mean(data);
    data.iter().map(|x| (x - m).powi(2)).sum::<f64>() / (data.len() - ddof) as f64
}

pub fn std_dev(data: &[f64], ddof: usize) -> f64 {
    variance(data, ddof).sqrt()
}

pub fn median(data: &[f64]) -> f64 {
    let mut s = data.to_vec();
    s.sort_by(|a, b| a.partial_cmp(b).unwrap());
    let n = s.len();
    if n % 2 == 0 {
        (s[n / 2 - 1] + s[n / 2]) / 2.0
    } else {
        s[n / 2]
    }
}

pub fn percentile(data: &[f64], q: f64) -> f64 {
    let mut s = data.to_vec();
    s.sort_by(|a, b| a.partial_cmp(b).unwrap());
    let idx = q * (s.len() - 1) as f64;
    let lo = idx.floor() as usize;
    let hi = idx.ceil() as usize;
    if lo == hi {
        s[lo]
    } else {
        s[lo] + (idx - lo as f64) * (s[hi] - s[lo])
    }
}

pub fn skewness(data: &[f64]) -> f64 {
    let m = mean(data);
    let s = std_dev(data, 0);
    let n = data.len() as f64;
    if s < 1e-15 {
        return 0.0;
    }
    data.iter().map(|x| ((x - m) / s).powi(3)).sum::<f64>() / n
}

pub fn kurtosis(data: &[f64]) -> f64 {
    let m = mean(data);
    let s = std_dev(data, 0);
    let n = data.len() as f64;
    if s < 1e-15 {
        return 0.0;
    }
    data.iter().map(|x| ((x - m) / s).powi(4)).sum::<f64>() / n - 3.0
}

pub fn covariance(x: &[f64], y: &[f64]) -> f64 {
    let mx = mean(x);
    let my = mean(y);
    let n = x.len() as f64;
    x.iter()
        .zip(y.iter())
        .map(|(a, b)| (a - mx) * (b - my))
        .sum::<f64>()
        / (n - 1.0)
}

pub fn correlation(x: &[f64], y: &[f64]) -> f64 {
    let cov = covariance(x, y);
    let sx = std_dev(x, 1);
    let sy = std_dev(y, 1);
    if sx < 1e-15 || sy < 1e-15 {
        return 0.0;
    }
    cov / (sx * sy)
}

// ── Error function approximation ──

pub fn erf(x: f64) -> f64 {
    let a1 = 0.254829592;
    let a2 = -0.284496736;
    let a3 = 1.421413741;
    let a4 = -1.453152027;
    let a5 = 1.061405429;
    let p = 0.3275911;
    let sign = if x < 0.0 { -1.0 } else { 1.0 };
    let x = x.abs();
    let t = 1.0 / (1.0 + p * x);
    sign * (1.0 - (((((a5 * t + a4) * t) + a3) * t + a2) * t + a1) * t * (-x * x).exp())
}

pub fn norm_cdf(x: f64) -> f64 {
    0.5 * (1.0 + erf(x / 2.0f64.sqrt()))
}
pub fn norm_pdf(x: f64) -> f64 {
    (-0.5 * x * x).exp() / (2.0 * PI).sqrt()
}

// ── Normal distribution ──

pub struct NormalDist {
    pub mu: f64,
    pub sigma: f64,
}
impl NormalDist {
    pub fn standard() -> Self {
        NormalDist {
            mu: 0.0,
            sigma: 1.0,
        }
    }
    pub fn pdf(&self, x: f64) -> f64 {
        norm_pdf((x - self.mu) / self.sigma) / self.sigma
    }
    pub fn cdf(&self, x: f64) -> f64 {
        norm_cdf((x - self.mu) / self.sigma)
    }
    pub fn ppf(&self, p: f64) -> f64 {
        // Rational approximation for inverse normal CDF
        let t = if p < 0.5 {
            (-2.0 * p.ln()).sqrt()
        } else {
            (-2.0 * (1.0 - p).ln()).sqrt()
        };
        let c0 = 2.515517;
        let c1 = 0.802853;
        let c2 = 0.010328;
        let d1 = 1.432788;
        let d2 = 0.189269;
        let d3 = 0.001308;
        let z = t - (c0 + c1 * t + c2 * t * t) / (1.0 + d1 * t + d2 * t * t + d3 * t * t * t);
        let z = if p < 0.5 { -z } else { z };
        self.mu + self.sigma * z
    }
    pub fn sample(&self, n: usize, seed: u64) -> Vec<f64> {
        let mut rng = Xoshiro256::new(seed);
        (0..n)
            .map(|_| self.mu + self.sigma * rng.normal())
            .collect()
    }
}

// ── Hypothesis tests ──

pub struct TestResult {
    pub statistic: f64,
    pub p_value: f64,
    pub reject: bool,
}

pub fn t_test_one_sample(data: &[f64], mu0: f64, alpha: f64) -> TestResult {
    let n = data.len() as f64;
    let m = mean(data);
    let s = std_dev(data, 1);
    let t = (m - mu0) / (s / n.sqrt());
    // Approximate p-value using normal for large n
    let p = 2.0 * (1.0 - norm_cdf(t.abs()));
    TestResult {
        statistic: t,
        p_value: p,
        reject: p < alpha,
    }
}

pub fn t_test_two_sample(x: &[f64], y: &[f64], alpha: f64) -> TestResult {
    let nx = x.len() as f64;
    let ny = y.len() as f64;
    let mx = mean(x);
    let my = mean(y);
    let sx = variance(x, 1);
    let sy = variance(y, 1);
    let se = (sx / nx + sy / ny).sqrt();
    let t = (mx - my) / se;
    let p = 2.0 * (1.0 - norm_cdf(t.abs()));
    TestResult {
        statistic: t,
        p_value: p,
        reject: p < alpha,
    }
}

pub fn chi_squared_test(observed: &[f64], expected: &[f64], alpha: f64) -> TestResult {
    let chi2: f64 = observed
        .iter()
        .zip(expected.iter())
        .map(|(o, e)| (o - e).powi(2) / e)
        .sum();
    let df = observed.len() - 1;
    // Approximate p-value using Wilson-Hilferty
    let z = ((chi2 / df as f64).powf(1.0 / 3.0) - (1.0 - 2.0 / (9.0 * df as f64)))
        / (2.0 / (9.0 * df as f64)).sqrt();
    let p = 1.0 - norm_cdf(z);
    TestResult {
        statistic: chi2,
        p_value: p,
        reject: p < alpha,
    }
}

pub fn anova_oneway(groups: &[&[f64]], alpha: f64) -> TestResult {
    let k = groups.len() as f64;
    let n_total: usize = groups.iter().map(|g| g.len()).sum();
    let grand_mean = groups.iter().flat_map(|g| g.iter()).sum::<f64>() / n_total as f64;
    let ss_between: f64 = groups
        .iter()
        .map(|g| g.len() as f64 * (mean(g) - grand_mean).powi(2))
        .sum();
    let ss_within: f64 = groups
        .iter()
        .map(|g| g.iter().map(|x| (x - mean(g)).powi(2)).sum::<f64>())
        .sum();
    let df1 = k - 1.0;
    let df2 = n_total as f64 - k;
    let f_stat = (ss_between / df1) / (ss_within / df2);
    // Approximate p-value
    let z = ((f_stat.powf(1.0 / 3.0) * (1.0 - 2.0 / (9.0 * df2))) - (1.0 - 2.0 / (9.0 * df1)))
        / ((2.0 / (9.0 * df1)) + f_stat.powf(2.0 / 3.0) * 2.0 / (9.0 * df2)).sqrt();
    let p = 1.0 - norm_cdf(z);
    TestResult {
        statistic: f_stat,
        p_value: p,
        reject: p < alpha,
    }
}

// ── Linear regression ──

pub struct RegressionResult {
    pub coefficients: Vec<f64>,
    pub intercept: f64,
    pub r_squared: f64,
    pub residuals: Vec<f64>,
}

pub fn linear_regression(x: &[Vec<f64>], y: &[f64]) -> Result<RegressionResult, &'static str> {
    let n = y.len();
    let p = x[0].len();
    // Build augmented matrix [X^T X | X^T y]
    let mut xtx = vec![vec![0.0; p + 1]; p + 1];
    let mut xty = vec![0.0; p + 1];
    for i in 0..n {
        let xi_aug: Vec<f64> = std::iter::once(1.0).chain(x[i].iter().copied()).collect();
        for j in 0..=p {
            for k in 0..=p {
                xtx[j][k] += xi_aug[j] * xi_aug[k];
            }
            xty[j] += xi_aug[j] * y[i];
        }
    }
    // Solve via Gaussian elimination
    let sz = p + 1;
    let mut aug: Vec<Vec<f64>> = (0..sz)
        .map(|i| {
            let mut r = xtx[i].clone();
            r.push(xty[i]);
            r
        })
        .collect();
    for col in 0..sz {
        let max_row = (col..sz)
            .max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap())
            .unwrap();
        aug.swap(col, max_row);
        if aug[col][col].abs() < 1e-14 {
            return Err("Singular");
        }
        for row in (col + 1)..sz {
            let f = aug[row][col] / aug[col][col];
            for j in col..=sz {
                aug[row][j] -= f * aug[col][j];
            }
        }
    }
    let mut beta = vec![0.0; sz];
    for i in (0..sz).rev() {
        beta[i] = aug[i][sz];
        for j in (i + 1)..sz {
            beta[i] -= aug[i][j] * beta[j];
        }
        beta[i] /= aug[i][i];
    }
    let intercept = beta[0];
    let coefficients = beta[1..].to_vec();
    let y_mean = mean(y);
    let mut ss_res = 0.0;
    let mut ss_tot = 0.0;
    let mut residuals = Vec::with_capacity(n);
    for i in 0..n {
        let y_pred = intercept
            + x[i]
                .iter()
                .zip(coefficients.iter())
                .map(|(a, b)| a * b)
                .sum::<f64>();
        let r = y[i] - y_pred;
        residuals.push(r);
        ss_res += r * r;
        ss_tot += (y[i] - y_mean).powi(2);
    }
    let r_squared = 1.0 - ss_res / ss_tot;
    Ok(RegressionResult {
        coefficients,
        intercept,
        r_squared,
        residuals,
    })
}

pub fn polynomial_regression(
    x: &[f64],
    y: &[f64],
    degree: usize,
) -> Result<RegressionResult, &'static str> {
    let x_poly: Vec<Vec<f64>> = x
        .iter()
        .map(|&xi| (1..=degree).map(|d| xi.powi(d as i32)).collect())
        .collect();
    linear_regression(&x_poly, y)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_mean() {
        assert!((mean(&[1.0, 2.0, 3.0]) - 2.0).abs() < 1e-10);
    }
    #[test]
    fn test_median() {
        assert!((median(&[3.0, 1.0, 2.0]) - 2.0).abs() < 1e-10);
    }
    #[test]
    fn test_norm_cdf() {
        assert!((norm_cdf(0.0) - 0.5).abs() < 1e-6);
    }
    #[test]
    fn test_correlation() {
        let x = vec![1.0, 2.0, 3.0, 4.0, 5.0];
        let y = vec![2.0, 4.0, 6.0, 8.0, 10.0];
        assert!((correlation(&x, &y) - 1.0).abs() < 1e-10);
    }
    #[test]
    fn test_frozen_asset_lookup_by_path() {
        let payload = hala_stats_frozen_asset("workspace_entry/stats_workspace_entry.json")
            .expect("workspace entry asset should resolve");
        assert!(payload.contains("\"entry_id\": \"workspace_entry.stats_descriptive_robust\""));
    }
    #[test]
    fn test_frozen_asset_registry_contains_acceptance_report() {
        assert!(hala_stats_frozen_asset_registry()
            .iter()
            .any(|(path, payload)| {
                *path == "acceptance_reports/stats_foundation_freeze_regression.json"
                    && payload.contains("\"performance_pass\": true")
            }));
    }
    #[test]
    fn test_result_object_package_asset_is_shipped_and_matches_workspace_entry() {
        let workspace = hala_stats_workspace_entry();
        assert!(
            workspace.contains(
                "\"written_asset\": \"stats_result_object_package/result_object_package.json\""
            )
        );
        assert!(
            workspace.contains(
                "\"interpretation_asset\": \"stats_result_object_package/result_interpretation.json\""
            )
        );
        let payload = hala_stats_frozen_asset("stats_result_object_package/result_object_package.json")
            .expect("standalone result package asset should resolve");
        assert!(payload.contains("\"topic\": \"descriptive_and_robust_statistics\""));
        assert_eq!(payload, hala_stats_result_object_package_asset());
        let interpretation =
            hala_stats_frozen_asset("stats_result_object_package/result_interpretation.json")
                .expect("result interpretation asset should resolve");
        assert!(interpretation.contains("\"packet_id\": \"P1-STATS-RESULT-INTERPRETATION-001\""));
        assert_eq!(interpretation, hala_stats_result_interpretation_asset());
    }
    #[test]
    fn test_public_workflow_entry_assets_are_shipped_and_resolvable() {
        let workspace = hala_stats_workspace_entry();
        let workflow_assets = [
            (
                "statistical_object_modeling_and_experiment_boundary_confirmation",
                "workspace_entry/statistical_object_modeling_and_experiment_boundary_confirmation_workflow_entry.json",
                hala_stats_statistical_object_modeling_and_experiment_boundary_workflow_entry(),
            ),
            (
                "data_ingestion_and_cleaning_normalization",
                "workspace_entry/data_ingestion_and_cleaning_normalization_workflow_entry.json",
                hala_stats_data_ingestion_and_cleaning_normalization_workflow_entry(),
            ),
            (
                "model_selection_and_inference_configuration",
                "workspace_entry/model_selection_and_inference_configuration_workflow_entry.json",
                hala_stats_model_selection_and_inference_configuration_workflow_entry(),
            ),
        ];

        for (workflow_id, asset_path, payload) in workflow_assets {
            let resolved = hala_stats_frozen_asset(asset_path)
                .unwrap_or_else(|| panic!("workflow entry asset should resolve: {}", asset_path));
            assert_eq!(resolved, payload);
            assert_eq!(hala_stats_workflow_entry_asset_path(workflow_id), Some(asset_path));
            assert_eq!(hala_stats_workflow_entry_asset(workflow_id), Some(payload));
            assert!(payload.contains(&format!("\"workflow_id\": \"{}\"", workflow_id)));
            assert!(payload.contains(&format!("\"asset_path\": \"{}\"", asset_path.trim_end_matches(".json"))));
            assert!(workspace.contains(asset_path));
        }

        assert!(hala_stats_workflow_entry_asset_path("missing_workflow").is_none());
        assert!(hala_stats_workflow_entry_asset("missing_workflow").is_none());
    }
    #[test]
    fn test_formal_object_assets_are_shipped_and_resolvable_by_object_id() {
        let workspace = hala_stats_workspace_entry();
        let formal_objects = [
            (
                "statistical_summary_object",
                "stats_result_object_package/statistical_summary_object.json",
                hala_stats_statistical_summary_object_asset(),
            ),
            (
                "robust_metrics_table",
                "stats_result_object_package/robust_metrics_table.json",
                hala_stats_robust_metrics_table_asset(),
            ),
            (
                "distribution_compare_card",
                "stats_result_object_package/distribution_compare_card.json",
                hala_stats_distribution_compare_card_asset(),
            ),
            (
                "outlier_sample_record",
                "stats_result_object_package/outlier_sample_record.json",
                hala_stats_outlier_sample_record_asset(),
            ),
        ];

        for (formal_object_id, asset_path, payload) in formal_objects {
            assert_eq!(
                hala_stats_formal_object_asset_path(formal_object_id),
                Some(asset_path)
            );
            assert_eq!(hala_stats_formal_object_asset(formal_object_id), Some(payload));
            assert_eq!(hala_stats_frozen_asset(asset_path), Some(payload));
            assert!(payload.contains("\"workflow_stage\": \"foundation_freeze\""));
            assert!(workspace.contains(&format!("\"object_id\": \"{}\"", formal_object_id)));
            assert!(workspace.contains(asset_path));
        }

        assert!(hala_stats_formal_object_asset_path("missing_formal_object").is_none());
        assert!(hala_stats_formal_object_asset("missing_formal_object").is_none());
    }
    #[test]
    fn test_public_template_asset_paths_are_shipped_and_resolvable() {
        let workspace = hala_stats_workspace_entry();
        let template_assets = [
            (
                "stats_result_object_package_contract",
                "documentation/stats_result_object_package_contract.json",
                hala_stats_result_object_package_contract(),
            ),
            (
                "descriptive_robust_teaching_template",
                "templates/descriptive_robust_teaching_template.json",
                hala_stats_descriptive_robust_teaching_template(),
            ),
            (
                "distribution_family_replication_template",
                "templates/distribution_family_replication_template.json",
                hala_stats_distribution_replication_template(),
            ),
        ];

        for (template_id, asset_path, payload) in template_assets {
            assert_eq!(hala_stats_template_asset_path(template_id), Some(asset_path));
            assert_eq!(hala_stats_template_asset(template_id), Some(payload));
            assert_eq!(hala_stats_frozen_asset(asset_path), Some(payload));
            assert!(workspace.contains(&format!("\"template_id\": \"{}\"", template_id)));
            assert!(workspace.contains(&format!("\"asset_path\": \"{}\"", asset_path)));
        }

        assert!(hala_stats_template_asset_path("missing_template").is_none());
        assert!(hala_stats_template_asset("missing_template").is_none());
    }
    #[test]
    fn test_public_stage_deliverable_asset_paths_match_workspace_contract() {
        let workspace = hala_stats_workspace_entry();
        let deliverables = [
            (
                "foundation_formal_objects",
                "stats_result_object_package",
                None,
            ),
            (
                "foundation_acceptance_report",
                "acceptance_reports/stats_foundation_freeze_regression",
                Some((
                    "acceptance_reports/stats_foundation_freeze_regression.json",
                    hala_stats_acceptance_report(),
                )),
            ),
            (
                "result_object_package_contract",
                "documentation/stats_result_object_package_contract.json",
                Some((
                    "documentation/stats_result_object_package_contract.json",
                    hala_stats_result_object_package_contract(),
                )),
            ),
            (
                "teaching_and_replication_templates",
                "templates",
                None,
            ),
            (
                "public_sample_packages",
                "public_samples",
                None,
            ),
            (
                "workspace_entry_bundle",
                "desktop_shell.workspace/stats_descriptive_robust_workspace_entry",
                None,
            ),
            (
                "capability_commitment_contract",
                "documentation/stats_capability_commitment_contract.json",
                Some((
                    "documentation/stats_capability_commitment_contract.json",
                    hala_stats_capability_commitment_contract(),
                )),
            ),
            (
                "shared_foundation_backflow_contract",
                "documentation/stats_foundation_backflow_contract.json",
                Some((
                    "documentation/stats_foundation_backflow_contract.json",
                    hala_stats_foundation_backflow_contract(),
                )),
            ),
            (
                "foundation_stage_checklist",
                "documentation/stats_foundation_stage_checklist.json",
                Some((
                    "documentation/stats_foundation_stage_checklist.json",
                    hala_stats_foundation_stage_checklist(),
                )),
            ),
            (
                "stats_result_object_package_baseline_profile",
                "performance_profiles/stats_result_object_package_baseline.json",
                Some((
                    "performance_profiles/stats_result_object_package_baseline.json",
                    hala_stats_result_object_package_baseline_profile(),
                )),
            ),
        ];

        for (deliverable_id, asset_path, registry_binding) in deliverables {
            assert_eq!(
                hala_stats_stage_deliverable_asset_path(deliverable_id),
                Some(asset_path)
            );
            assert!(workspace.contains(&format!("\"deliverable_id\": \"{}\"", deliverable_id)));
            assert!(workspace.contains(&format!("\"asset_path\": \"{}\"", asset_path)));
            if let Some((registry_path, payload)) = registry_binding {
                assert_eq!(hala_stats_stage_deliverable_asset(deliverable_id), Some(payload));
                assert_eq!(hala_stats_frozen_asset(registry_path), Some(payload));
            } else {
                assert!(hala_stats_stage_deliverable_asset(deliverable_id).is_none());
            }
        }

        assert!(hala_stats_stage_deliverable_asset_path("missing_deliverable").is_none());
        assert!(hala_stats_stage_deliverable_asset("missing_deliverable").is_none());
    }
    #[test]
    fn test_public_sample_case_assets_are_shipped_and_resolvable() {
        let workspace = hala_stats_workspace_entry();
        let sample_cases = [
            (
                "descriptive_teaching_case_v1",
                "public_samples/descriptive_teaching_case_v1.json",
                hala_stats_descriptive_teaching_case(),
            ),
            (
                "distribution_family_replication_case_v1",
                "public_samples/distribution_family_replication_case_v1.json",
                hala_stats_distribution_replication_case(),
            ),
        ];

        for (sample_id, asset_path, payload) in sample_cases {
            assert_eq!(
                hala_stats_public_sample_case_asset_path(sample_id),
                Some(asset_path)
            );
            assert_eq!(hala_stats_public_sample_case_asset(sample_id), Some(payload));
            assert_eq!(hala_stats_frozen_asset(asset_path), Some(payload));
            assert!(payload.contains(&format!("\"sample_id\": \"{}\"", sample_id)));
            assert!(workspace.contains(asset_path));
        }

        assert!(
            hala_stats_public_sample_case_asset_path("internal_weighted_summary_benchmark_v1")
                .is_none()
        );
        assert!(hala_stats_public_sample_case_asset("missing_sample").is_none());
    }
    #[test]
    fn test_public_sample_package_asset_paths_are_shipped_and_resolvable() {
        let workspace = hala_stats_workspace_entry();
        let sample_packages = [
            (
                "descriptive_teaching_case_v1",
                "public_samples/descriptive_teaching_case_package_v1.json",
                hala_stats_descriptive_teaching_case_package(),
            ),
            (
                "distribution_family_replication_case_v1",
                "public_samples/distribution_family_replication_case_package_v1.json",
                hala_stats_distribution_replication_case_package(),
            ),
        ];

        for (sample_id, asset_path, payload) in sample_packages {
            assert_eq!(
                hala_stats_public_sample_package_asset_path(sample_id),
                Some(asset_path)
            );
            assert_eq!(hala_stats_public_sample_package_asset(sample_id), Some(payload));
            assert_eq!(hala_stats_frozen_asset(asset_path), Some(payload));
            assert!(payload.contains(&format!("\"sample_id\": \"{}\"", sample_id)));
            assert!(workspace.contains(asset_path));
        }

        assert!(
            hala_stats_public_sample_package_asset_path("internal_weighted_summary_benchmark_v1")
                .is_none()
        );
        assert!(hala_stats_public_sample_package_asset_path("missing_sample").is_none());
        assert!(hala_stats_public_sample_package_asset("missing_sample").is_none());
    }
    #[test]
    fn test_internal_validation_sample_assets_are_shipped_in_internal_registry() {
        let sample_id = "internal_weighted_summary_benchmark_v1";
        let sample_case_path = "public_samples/internal_weighted_summary_benchmark_v1.json";
        let sample_package_path = "public_samples/internal_weighted_summary_benchmark_package_v1.json";

        assert_eq!(
            hala_stats_internal_validation_sample_case_asset_path(sample_id),
            Some(sample_case_path)
        );
        assert_eq!(
            hala_stats_internal_validation_sample_package_asset_path(sample_id),
            Some(sample_package_path)
        );
        assert_eq!(
            hala_stats_internal_validation_sample_case_asset(sample_id),
            Some(hala_stats_internal_weighted_benchmark_case())
        );
        assert_eq!(
            hala_stats_internal_validation_sample_package_asset(sample_id),
            Some(hala_stats_internal_weighted_benchmark_package())
        );
        assert_eq!(
            hala_stats_internal_frozen_asset(sample_case_path),
            Some(hala_stats_internal_weighted_benchmark_case())
        );
        assert_eq!(
            hala_stats_internal_frozen_asset(sample_package_path),
            Some(hala_stats_internal_weighted_benchmark_package())
        );

        assert!(
            hala_stats_internal_validation_sample_case_asset_path("descriptive_teaching_case_v1")
                .is_none()
        );
        assert!(
            hala_stats_internal_validation_sample_package_asset("missing_sample").is_none()
        );
    }
    #[test]
    fn test_formal_result_object_and_cache_assets_are_shipped_in_public_registry() {
        let shipped_assets = [
            (
                "stats_result_object_package/statistical_summary_object.json",
                hala_stats_statistical_summary_object_asset(),
            ),
            (
                "stats_result_object_package/robust_metrics_table.json",
                hala_stats_robust_metrics_table_asset(),
            ),
            (
                "stats_result_object_package/distribution_compare_card.json",
                hala_stats_distribution_compare_card_asset(),
            ),
            (
                "stats_result_object_package/outlier_sample_record.json",
                hala_stats_outlier_sample_record_asset(),
            ),
            (
                "estimation_and_test_cache_package/cache_package.json",
                hala_stats_estimation_test_cache_package_asset(),
            ),
            (
                "stats_result_object_package/result_interpretation.json",
                hala_stats_result_interpretation_asset(),
            ),
        ];
        for (path, payload) in shipped_assets {
            let resolved = hala_stats_frozen_asset(path)
                .unwrap_or_else(|| panic!("asset should resolve through public registry: {}", path));
            assert_eq!(resolved, payload);
            assert!(payload.contains("\"workflow_stage\": \"foundation_freeze\""));
        }
    }
    #[test]
    fn test_public_frozen_asset_registry_excludes_internal_assets() {
        assert!(hala_stats_frozen_asset(
            "public_samples/internal_weighted_summary_benchmark_v1.json"
        )
        .is_none());
        assert!(hala_stats_frozen_asset_registry().iter().all(|(path, _)| {
            *path != "public_samples/internal_weighted_summary_benchmark_v1.json"
                && *path != "public_samples/internal_weighted_summary_benchmark_package_v1.json"
                && *path != "performance_profiles/hardware_promotion_evaluation.json"
        }));
    }
    #[test]
    fn test_internal_frozen_asset_registry_keeps_internal_benchmark() {
        let payload = hala_stats_internal_frozen_asset(
            "public_samples/internal_weighted_summary_benchmark_v1.json",
        )
        .expect("internal benchmark asset should resolve through the internal registry");
        assert!(payload.contains("\"case_id\": \"internal_weighted_summary_benchmark_v1\""));
        assert!(hala_stats_internal_frozen_asset_registry()
            .iter()
            .any(|(path, _)| *path == "performance_profiles/hardware_promotion_evaluation.json"));
    }
    #[test]
    fn test_internal_foundation_seed_is_internal_only() {
        assert!(hala_stats_frozen_asset("assets/stats_foundation_freeze_internal_seed.json").is_none());
        let payload = hala_stats_internal_frozen_asset(
            "assets/stats_foundation_freeze_internal_seed.json",
        )
        .expect("internal foundation seed should resolve through the internal registry");
        assert!(payload.contains("\"packet\": \"P1-STATS-DIRECTION07-FOUNDATION-001\""));
        assert_eq!(payload, hala_stats_internal_foundation_freeze_manifest());
    }
    #[test]
    fn test_frozen_asset_lookup_rejects_unknown_path() {
        assert!(hala_stats_frozen_asset("workspace_entry/missing.json").is_none());
    }
}
