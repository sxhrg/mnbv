use hala_numeric::formatbridge::{IntervalFoundationPack, MultiprecisionFoundationPack};
use hala_numeric::interval::{Assertion, BoundEvidence, ContractionLog, Interval};
use hala_numeric::multiprecision::{
    multiprecision_foundation_contract_json, multiprecision_project_engineering_package_json,
    multiprecision_result_object_pack_json, multiprecision_workspace_entry_json, PromotePolicy,
    Session, TrustedResult, DD_PI,
};

const INTERVAL_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/interval_foundation_contract.json");
const INTERVAL_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/interval_result_object_pack.json");
const INTERVAL_PROJECT_ENGINEERING_PACKAGE_JSON: &str =
    include_str!("../packages/interval_project_engineering_package.json");
const INTERVAL_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/interval_workflow_templates.json");
const INTERVAL_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/interval_workspace_entry.json");
const INTERVAL_REPORT_ARCHIVE_JSON: &str = include_str!("../reports/interval_report_archive.json");

#[test]
fn interval_foundation_pack_stays_aligned_with_documented_assets() {
    let before = Interval::from_bounds(1.0, 2.0);
    let contracted = Interval::from_bounds(1.25, 1.5);
    let evidence = BoundEvidence::new(contracted, "interval_newton");
    let mut log = ContractionLog::new();
    let assertion = Assertion::bounded(contracted, 0.5, "width under threshold");
    let pack = IntervalFoundationPack::foundation_freeze(
        "interval-demo",
        contracted,
        evidence,
        {
            log.record(before, contracted, "newton", 1);
            log
        },
        assertion,
    )
    .expect("interval foundation pack");
    let text = pack.to_text().expect("interval pack text");

    assert!(INTERVAL_FOUNDATION_CONTRACT_JSON
        .contains("\"version_tag\": \"hala.numeric.interval.foundation.v1\""));
    assert!(INTERVAL_FOUNDATION_CONTRACT_JSON
        .contains("\"asset_bundle\": \"project_package.interval_foundation\""));
    assert!(INTERVAL_FOUNDATION_CONTRACT_JSON.contains("\"interval_object\""));
    assert!(INTERVAL_FOUNDATION_CONTRACT_JSON.contains("\"bounding_error_evidence\""));
    assert!(INTERVAL_FOUNDATION_CONTRACT_JSON.contains("\"range_contraction_record\""));
    assert!(INTERVAL_FOUNDATION_CONTRACT_JSON.contains("\"trusted_assertion_card\""));

    assert!(
        INTERVAL_RESULT_OBJECT_PACK_JSON.contains("\"pack_id\": \"interval_result_object_pack\"")
    );
    assert!(INTERVAL_PROJECT_ENGINEERING_PACKAGE_JSON
        .contains("\"package_id\": \"project_package.interval_foundation\""));
    assert!(
        INTERVAL_PROJECT_ENGINEERING_PACKAGE_JSON.contains("\"performance_diagnostics_tuning\"")
    );
    assert!(INTERVAL_PROJECT_ENGINEERING_PACKAGE_JSON
        .contains("\"hala://diagnostics/numeric/interval/project-package\""));
    assert!(INTERVAL_RESULT_OBJECT_PACK_JSON
        .contains("\"hala://data/numeric/interval/result-pack/interval_object\""));
    assert!(INTERVAL_RESULT_OBJECT_PACK_JSON
        .contains("\"hala://data/numeric/interval/result-pack/bounding_error_evidence\""));
    assert!(INTERVAL_RESULT_OBJECT_PACK_JSON
        .contains("\"hala://data/numeric/interval/result-pack/range_contraction_record\""));
    assert!(INTERVAL_RESULT_OBJECT_PACK_JSON
        .contains("\"hala://data/numeric/interval/result-pack/trusted_assertion_card\""));

    assert!(INTERVAL_WORKSPACE_ENTRY_JSON.contains("\"project_package.interval_foundation\""));
    assert!(INTERVAL_WORKSPACE_ENTRY_JSON.contains("\"report_archive.interval_foundation\""));
    assert!(INTERVAL_REPORT_ARCHIVE_JSON
        .contains("\"archive_id\": \"report_archive.interval_foundation\""));
    assert!(INTERVAL_REPORT_ARCHIVE_JSON.contains("\"interval_memory_envelope_gate\""));
    assert!(INTERVAL_TEMPLATE_BUNDLE_JSON
        .contains("\"template_bundle\": \"interval_workflow_templates\""));
    assert!(INTERVAL_TEMPLATE_BUNDLE_JSON.contains("\"interval_batch_dispatch_template\""));
    assert!(INTERVAL_TEMPLATE_BUNDLE_JSON.contains("\"interval_interactive_review_template\""));

    assert!(text.contains("pack_id: interval_result_object_pack"));
    assert!(text.contains("version_tag: hala.numeric.interval.foundation.v1"));
    assert!(text.contains("asset_bundle: project_package.interval_foundation"));
    assert!(text.contains("encoding: utf-8"));
    assert!(text.contains("label: interval-demo"));
    assert!(text.contains("contraction.count: 1"));
    assert!(text.contains("contraction.0.method: newton"));
    assert!(text.contains("assert.description: width under threshold"));
}

#[test]
fn multiprecision_assets_keep_foundation_routes_and_formal_objects() {
    let contract = multiprecision_foundation_contract_json();
    let result_pack = multiprecision_result_object_pack_json();
    let project_package = multiprecision_project_engineering_package_json();
    let workspace_entry = multiprecision_workspace_entry_json();

    assert!(contract.contains("\"version_tag\": \"hala.numeric.multiprecision.foundation.v1\""));
    assert!(contract.contains("\"multiprecision_session_summary\""));
    assert!(contract.contains("\"precision_switch_trace_archive\""));
    assert!(contract.contains("\"promotion_strategy_card_record\""));
    assert!(contract.contains("\"trusted_result_archive\""));
    assert!(contract.contains("\"project_package.multiprecision_foundation\""));

    assert!(result_pack.contains("\"pack_id\": \"multiprecision_result_object_pack\""));
    assert!(result_pack.contains("\"multiprecision_session_summary\""));
    assert!(result_pack.contains("\"precision_switch_trace_archive\""));
    assert!(result_pack.contains("\"promotion_strategy_card_record\""));
    assert!(result_pack.contains("\"trusted_result_archive\""));
    assert!(result_pack.contains(
        "\"hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary\""
    ));

    assert!(project_package.contains("\"algorithm_error_budgeting\""));
    assert!(project_package.contains("\"numeric_execution_batch_dispatch\""));
    assert!(project_package.contains("\"result_interpretation_error_review\""));

    assert!(workspace_entry
        .contains("\"hala://data/numeric/multiprecision/precision_switch_trace_archive\""));
    assert!(
        workspace_entry.contains("\"hala://report/numeric/multiprecision/trusted_result_archive\"")
    );
}

#[test]
fn multiprecision_foundation_pack_text_stays_aligned_with_assets() {
    let mut session = Session::new(
        hala_numeric::multiprecision::Precision::F64,
        PromotePolicy::Always,
    );
    assert_eq!(
        session.promote("loss_of_digits"),
        hala_numeric::multiprecision::Precision::DD
    );
    assert_eq!(
        session.promote("ill_conditioned"),
        hala_numeric::multiprecision::Precision::QD
    );
    assert_eq!(
        session.demote("stabilized"),
        hala_numeric::multiprecision::Precision::DD
    );

    let mut trusted = TrustedResult::from_dd(DD_PI, 1.0e-20);
    trusted.verify(DD_PI);

    let pack = MultiprecisionFoundationPack::foundation_freeze(
        "enterprise_batch_precision_promotion",
        session,
        trusted,
    )
    .expect("multiprecision foundation pack");
    let text = pack.to_text().expect("multiprecision pack text");

    assert!(text.contains("pack_id: multiprecision_result_object_pack"));
    assert!(text.contains("version_tag: hala.numeric.multiprecision.foundation.v1"));
    assert!(text.contains("asset_bundle: project_package.multiprecision_foundation"));
    assert!(text.contains("project_route: hala://project/numeric/multiprecision"));
    assert!(text.contains("data_route: hala://data/numeric/multiprecision"));
    assert!(text.contains("report_route: hala://report/numeric/multiprecision"));
    assert!(text.contains("trace.count: 3"));
    assert!(text.contains("trace.0.reason: loss_of_digits"));
    assert!(text.contains("trace.1.reason: ill_conditioned"));
    assert!(text.contains("trace.2.reason: stabilized"));

    assert!(multiprecision_foundation_contract_json()
        .contains("\"version_tag\": \"hala.numeric.multiprecision.foundation.v1\""));
    assert!(multiprecision_result_object_pack_json()
        .contains("\"pack_id\": \"multiprecision_result_object_pack\""));
    assert!(multiprecision_project_engineering_package_json()
        .contains("\"project_package.multiprecision_foundation\""));
    assert!(multiprecision_workspace_entry_json()
        .contains("\"hala://project/numeric/multiprecision/multiprecision_session_summary\""));
}
