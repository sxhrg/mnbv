#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum hala_finance_market_data_stage {
    HALA_FINANCE_MARKET_DATA_STAGE_FOUNDATION_FROZEN = 0,
    HALA_FINANCE_MARKET_DATA_STAGE_FIRST_USABLE = 1,
    HALA_FINANCE_MARKET_DATA_STAGE_CROSS_MODULE = 2,
    HALA_FINANCE_MARKET_DATA_STAGE_PERFORMANCE_CLOSURE = 3
} hala_finance_market_data_stage;

typedef enum hala_finance_market_data_commitment_level {
    HALA_FINANCE_MARKET_DATA_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_FINANCE_MARKET_DATA_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_finance_market_data_commitment_level;

typedef enum hala_finance_market_data_gate_dimension {
    HALA_FINANCE_MARKET_DATA_GATE_FUNCTIONAL_COVERAGE = 0,
    HALA_FINANCE_MARKET_DATA_GATE_PRICING_CORRECTNESS_AND_NUMERICAL_STABILITY = 1,
    HALA_FINANCE_MARKET_DATA_GATE_RISK_CONSISTENCY = 2,
    HALA_FINANCE_MARKET_DATA_GATE_THROUGHPUT_AND_MEMORY_EFFICIENCY = 3
} hala_finance_market_data_gate_dimension;

enum {
    HALA_FINANCE_MARKET_DATA_CATALOG_COMPARE_TEXT_CAPACITY = 128,
    HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_TEXT_CAPACITY = 256,
    HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_DATE_CAPACITY = 32,
    HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ENTRY_CAPACITY = 8,
    HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_DIAGNOSTIC_CAPACITY = 8
};

typedef struct hala_finance_market_data_formal_object {
    const char *object_id;
    const char *display_name;
    const char *asset_path;
    const char *object_type;
    const char *commitment;
    const char *primary_workflow;
    const char *workspace_target;
    const char *version_tag;
} hala_finance_market_data_formal_object;

typedef struct hala_finance_market_data_workflow_contract {
    const char *workflow_id;
    const char *display_name;
    const char *required_objects_csv;
    const char *outputs_csv;
    const char *commitment;
} hala_finance_market_data_workflow_contract;

typedef struct hala_finance_market_data_acceptance_gate {
    const char *gate_id;
    const char *dimension;
    const char *metric_id;
    const char *comparator;
    double threshold;
    const char *unit;
    const char *evidence_asset;
} hala_finance_market_data_acceptance_gate;

typedef struct hala_finance_market_data_template_asset {
    const char *template_id;
    const char *scenario;
    const char *workflow_id;
    const char *asset_path;
    const char *commitment;
    const char *reference_profile;
} hala_finance_market_data_template_asset;

typedef struct hala_finance_market_data_bridge_plan {
    const char *bridge_id;
    const char *reference_project;
    const char *temporary_scope;
    const char *self_owned_target;
    const char *exit_condition;
    const char *stage_target;
} hala_finance_market_data_bridge_plan;

typedef struct hala_finance_market_data_foundation_reclaim_point {
    const char *reclaim_id;
    const char *shared_layer;
    const char *reuse_scope;
    const char *owned_assets_csv;
    const char *escalation_target;
    const char *diagnostic_code;
} hala_finance_market_data_foundation_reclaim_point;

typedef struct hala_finance_market_data_stage_deliverable {
    const char *deliverable_id;
    const char *deliverable_kind;
    const char *asset_path;
    const char *owner_workflow;
    const char *commitment;
    int public_sample;
    const char *diagnostic_code;
} hala_finance_market_data_stage_deliverable;

typedef struct hala_finance_market_data_workflow_binding {
    const char *binding_id;
    const char *workflow_id;
    const char *calendar_id;
    const char *directory_asset_id;
    const char *access_registry_id;
    const char *required_permission_scopes_csv;
    const char *served_assets_csv;
    const char *diagnostic_code;
} hala_finance_market_data_workflow_binding;

typedef struct hala_finance_market_data_delivery_coverage {
    const char *function_csv;
    const char *performance_csv;
    const char *diagnostic_csv;
    const char *documentation_csv;
    const char *template_csv;
    const char *public_sample_csv;
} hala_finance_market_data_delivery_coverage;

typedef struct hala_finance_market_data_format_contract {
    const char *format_id;
    const char *display_name;
    const char *commitment;
    const char *formal_path_kind;
    const char *supported_data_kinds_csv;
    const char *metadata_requirements_csv;
    const char *workspace_consumers_csv;
    const char *diagnostic_code;
} hala_finance_market_data_format_contract;

typedef struct hala_finance_market_data_performance_profile {
    const char *profile_id;
    const char *display_name;
    const char *workflow_id;
    const char *accelerator_path;
    const char *fallback_path;
    const char *metric_id;
    const char *comparator;
    double threshold;
    const char *unit;
    const char *evidence_asset;
    const char *diagnostic_code;
} hala_finance_market_data_performance_profile;

typedef struct hala_finance_market_data_capability_commitment {
    const char *capability_id;
    const char *display_name;
    const char *commitment;
    const char *stage;
    const char *workflow_lanes_csv;
    const char *formal_objects_csv;
    const char *acceptance_gate_ids_csv;
    const char *diagnostic_tags_csv;
    const char *promotion_target;
} hala_finance_market_data_capability_commitment;

typedef struct hala_finance_market_data_coordination_contract {
    const char *contract_id;
    const char *counterpart;
    const char *relation_kind;
    const char *scope;
    const char *frozen_decision;
    const char *shared_assets_csv;
    const char *frozen_stage;
    const char *diagnostic_code;
} hala_finance_market_data_coordination_contract;

typedef struct hala_finance_market_data_formal_asset_return_path {
    const char *asset_id;
    const char *return_target;
    const char *source_workflows_csv;
    const char *required_stage;
    const char *archived_formats_csv;
    const char *diagnostic_code;
} hala_finance_market_data_formal_asset_return_path;

typedef struct hala_finance_market_data_catalog_asset {
    const char *asset_id;
    const char *display_name;
    const char *asset_path;
    const char *comparison_keys_csv;
    const char *archive_formats_csv;
    const char *workspace_targets_csv;
    size_t entry_count;
    const char *diagnostic_code;
} hala_finance_market_data_catalog_asset;

typedef struct hala_finance_market_data_catalog_entry {
    const char *entry_id;
    const char *data_kind;
    const char *provider;
    const char *permission_scope;
    const char *formats_csv;
    const char *asset_path;
    const char *latest_version_tag;
    const char *diagnostic_asset;
    const char *lineage_asset;
} hala_finance_market_data_catalog_entry;

typedef struct hala_finance_market_data_catalog_comparison {
    const char *left_entry_id;
    const char *right_entry_id;
    int same_data_kind;
    char shared_formats_csv[HALA_FINANCE_MARKET_DATA_CATALOG_COMPARE_TEXT_CAPACITY];
    char left_only_formats_csv[HALA_FINANCE_MARKET_DATA_CATALOG_COMPARE_TEXT_CAPACITY];
    char right_only_formats_csv[HALA_FINANCE_MARKET_DATA_CATALOG_COMPARE_TEXT_CAPACITY];
    const char *left_permission_scope;
    const char *right_permission_scope;
    const char *left_latest_version_tag;
    const char *right_latest_version_tag;
    const char *diagnostic_code;
} hala_finance_market_data_catalog_comparison;

typedef struct hala_finance_market_data_directory_archive_manifest {
    const char *asset_id;
    const char *asset_path;
    const char *catalog_asset_path;
    const char *comparison_keys_csv;
    const char *archive_formats_csv;
    const char *workspace_targets_csv;
    size_t entry_count;
    const char *diagnostic_code;
} hala_finance_market_data_directory_archive_manifest;

typedef struct hala_finance_market_data_dataset_access_registry {
    const char *asset_id;
    const char *asset_path;
    const char *workflow_bindings_csv;
    const char *covered_entry_ids_csv;
    const char *uncovered_entry_ids_csv;
    const char *role_ids_csv;
    const char *permission_scopes_csv;
    const char *audit_asset;
    size_t grant_count;
    size_t covered_entry_count;
    size_t role_count;
    size_t permission_scope_count;
    double catalog_entry_coverage_ratio;
    const char *diagnostic_code;
} hala_finance_market_data_dataset_access_registry;

typedef struct hala_finance_market_data_directory_refresh_bundle {
    const char *asset_id;
    const char *asset_path;
    const hala_finance_market_data_formal_asset_return_path *return_path;
    const hala_finance_market_data_catalog_asset *market_data_catalog;
    const hala_finance_market_data_directory_archive_manifest *directory_archive_manifest;
    const hala_finance_market_data_dataset_access_registry *dataset_access_registry;
    const char *refreshed_entry_ids_csv;
    const char *covered_workflows_csv;
    const char *workspace_targets_csv;
    size_t refreshed_entry_count;
    size_t covered_workflow_count;
    size_t workspace_target_count;
    int schema_version;
    const char *version_tag;
    const char *diagnostic_code;
} hala_finance_market_data_directory_refresh_bundle;

typedef struct hala_finance_market_data_dataset_access_grant {
    const char *grant_id;
    const char *entry_id;
    const char *role_id;
    const char *purpose;
    const char *permission_scope;
    const char *workflow_id;
    const char *valid_from;
    const char *valid_until;
    const char *workspace_target;
    const char *diagnostic_asset;
    const char *lineage_asset;
} hala_finance_market_data_dataset_access_grant;

typedef struct hala_finance_market_data_access_decision {
    int authorized;
    const char *requested_entry_id;
    const char *role_id;
    const char *purpose;
    const char *session_date;
    const char *matched_grant_id;
    const char *permission_scope;
    const char *workflow_id;
    const char *requested_format;
    const char *format_contract_id;
    const char *diagnostic_code;
} hala_finance_market_data_access_decision;

typedef struct hala_finance_market_data_workflow_access_request {
    const char *entry_id;
    const char *purpose;
    const char *requested_format;
} hala_finance_market_data_workflow_access_request;

typedef struct hala_finance_market_data_workflow_access_profile {
    const char *profile_id;
    const char *workflow_id;
    const char *role_id;
    const hala_finance_market_data_workflow_access_request *requests;
    size_t request_count;
    const char *diagnostic_code;
} hala_finance_market_data_workflow_access_profile;

typedef struct hala_finance_market_data_access_strategy_contract {
    const char *strategy_id;
    const char *workflow_id;
    const char *role_id;
    const char *workflow_binding_id;
    const char *access_profile_id;
    const char *calendar_id;
    const char *directory_asset_id;
    const char *access_registry_id;
    const char *required_objects_csv;
    const char *workflow_outputs_csv;
    const char *required_permission_scopes_csv;
    const char *requested_entry_ids_csv;
    const char *requested_purposes_csv;
    const char *served_assets_csv;
    const char *workspace_target;
    const char *diagnostic_code;
} hala_finance_market_data_access_strategy_contract;

typedef struct hala_finance_market_data_access_strategy_registry {
    const char *asset_id;
    const char *asset_path;
    const hala_finance_market_data_access_strategy_contract *strategies;
    size_t strategy_count;
    const char *workflow_ids_csv;
    const char *role_ids_csv;
    const char *calendar_ids_csv;
    const char *access_registry_id;
    double workflow_coverage_ratio;
    const char *audit_asset;
    const char *diagnostic_code;
} hala_finance_market_data_access_strategy_registry;

typedef struct hala_finance_market_data_trading_calendar_service {
    const char *calendar_id;
    const char *exchange;
    const char *timezone;
    const char *asset_path;
    const char *workflow_bindings_csv;
    size_t session_count;
    const char *diagnostic_code;
} hala_finance_market_data_trading_calendar_service;

typedef struct hala_finance_market_data_calendar_session {
    const char *session_date;
    const char *open_time;
    const char *close_time;
    const char *session_kind;
    const char *settlement_cutoff;
    const char *timezone;
} hala_finance_market_data_calendar_session;

typedef struct hala_finance_market_data_calendar_roll_window {
    const char *anchor_date;
    const char *effective_session_date;
    const char *previous_session_date;
    const char *next_session_date;
    const char *settlement_cutoff;
    const char *workflow_bindings_csv;
    const char *diagnostic_code;
} hala_finance_market_data_calendar_roll_window;

typedef struct hala_finance_market_data_trading_calendar_workflow_schedule {
    const char *workflow_id;
    const char *anchor_date;
    const char *effective_session_date;
    const char *previous_session_date;
    const char *next_session_date;
    const char *settlement_cutoff;
    const char *workspace_target;
    const char *required_objects_csv;
    const char *outputs_csv;
    const char *diagnostic_code;
} hala_finance_market_data_trading_calendar_workflow_schedule;

typedef struct hala_finance_market_data_trading_calendar_service_coverage {
    const char *calendar_id;
    const char *public_workflows_csv;
    const char *covered_workflows_csv;
    const char *uncovered_workflows_csv;
    double coverage_ratio;
    const char *evidence_bindings_csv;
    const char *diagnostic_code;
} hala_finance_market_data_trading_calendar_service_coverage;

typedef enum hala_finance_market_data_diagnostic_severity {
    HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO = 0,
    HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_WARNING = 1,
    HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_ERROR = 2
} hala_finance_market_data_diagnostic_severity;

typedef struct hala_finance_market_data_diagnostic_context_entry {
    const char *key;
    const char *value;
} hala_finance_market_data_diagnostic_context_entry;

typedef struct hala_finance_market_data_diagnostic_record {
    const char *code;
    hala_finance_market_data_diagnostic_severity severity;
    const char *message;
    const hala_finance_market_data_diagnostic_context_entry *context;
    size_t context_count;
} hala_finance_market_data_diagnostic_record;

typedef struct hala_finance_market_data_trading_calendar_schedule_feedback_bundle {
    const char *asset_id;
    const char *asset_path;
    const char *anchor_date;
    const char *calendar_id;
    const char *public_workflows_csv;
    const char *covered_workflows_csv;
    const char *uncovered_workflows_csv;
    double coverage_ratio;
    const char *evidence_bindings_csv;
    size_t schedule_count;
    const hala_finance_market_data_diagnostic_record *diagnostics;
    size_t diagnostic_count;
    size_t schema_version;
    const char *version_tag;
} hala_finance_market_data_trading_calendar_schedule_feedback_bundle;

typedef struct hala_finance_market_data_yield_curve_panel_version {
    const char *version_id;
    const char *asof_date;
    const char *source_batch;
    const char *diagnostic_status;
    const char *lineage_hash;
    const char *storage_layout;
} hala_finance_market_data_yield_curve_panel_version;

typedef struct hala_finance_market_data_yield_curve_panel_warehouse {
    const char *warehouse_id;
    const char *curve_family;
    const char *currency;
    size_t panel_count;
    const char *latest_version_id;
    const char *metadata_asset;
    const char *diagnostics_asset;
    const char *lineage_asset;
    const char *unit;
    const char *storage_layout;
    const char *interpolation_policy;
} hala_finance_market_data_yield_curve_panel_warehouse;

typedef struct hala_finance_market_data_yield_curve_panel_diagnostics_summary {
    const char *warehouse_id;
    const char *latest_version_id;
    size_t total_version_count;
    size_t passing_version_count;
    size_t warning_version_count;
    size_t failing_version_count;
    const char *metadata_asset;
    const char *diagnostics_asset;
    const char *lineage_asset;
} hala_finance_market_data_yield_curve_panel_diagnostics_summary;

typedef struct hala_finance_market_data_yield_curve_fitting_quote {
    const char *quote_id;
    const char *workflow_id;
    const char *version_id;
    double tenor_years;
    double zero_rate_percent;
    const char *source_asset;
    const char *diagnostic_code;
} hala_finance_market_data_yield_curve_fitting_quote;

typedef struct hala_finance_market_data_yield_curve_fitting_query {
    const char *query_id;
    double tenor_years;
} hala_finance_market_data_yield_curve_fitting_query;

typedef struct hala_finance_market_data_yield_curve_fitted_row {
    const char *query_id;
    const char *workflow_id;
    const char *version_id;
    double tenor_years;
    double fitted_zero_rate_percent;
    double discount_factor;
    double lower_anchor_tenor_years;
    double upper_anchor_tenor_years;
    const char *interpolation_mode;
    double cross_workflow_delta_gap_bps;
    const char *diagnostic_code;
} hala_finance_market_data_yield_curve_fitted_row;

typedef struct hala_finance_market_data_yield_curve_fitting_summary {
    const char *lane_id;
    const char *acceptance_case_id;
    const char *sample_asset;
    const char *version_id;
    size_t workflow_count;
    size_t quote_count;
    size_t query_count;
    size_t fitted_row_count;
    size_t exact_match_count;
    size_t interpolated_count;
    double min_fitted_zero_rate_percent;
    double max_fitted_zero_rate_percent;
    double min_discount_factor;
    double max_discount_factor;
    double max_abs_reference_error_bps;
    double max_cross_workflow_delta_gap_bps;
    double threshold_bps;
    const char *diagnostic_code;
} hala_finance_market_data_yield_curve_fitting_summary;

typedef struct hala_finance_market_data_factor_definition {
    const char *factor_id;
    const char *display_name;
    const char *category;
    const char *frequency;
    const char *owner_role;
    const char *methodology_asset;
    const char *metadata_asset;
    const char *exposure_report_asset;
} hala_finance_market_data_factor_definition;

typedef struct hala_finance_market_data_factor_library_asset {
    const char *asset_id;
    const char *display_name;
    const char *factor_set_id;
    const char *asset_path;
    const char *supported_workflows_csv;
    size_t factor_count;
    const char *diagnostic_code;
} hala_finance_market_data_factor_library_asset;

typedef struct hala_finance_market_data_factor_exposure {
    const char *factor_id;
    double net_exposure;
    double gross_exposure;
    const char *diagnostic_tag;
} hala_finance_market_data_factor_exposure;

typedef struct hala_finance_market_data_exposure_report {
    const char *report_id;
    const char *factor_set_id;
    const char *universe_id;
    const char *asof_date;
    const char *methodology_version;
    const char *diagnostics_asset;
    const char *lineage_asset;
    size_t factor_count;
    double largest_abs_exposure;
} hala_finance_market_data_exposure_report;

typedef struct hala_finance_market_data_exposure_report_summary {
    const char *report_id;
    const char *factor_set_id;
    const char *universe_id;
    size_t factor_count;
    size_t watch_factor_count;
    double largest_abs_exposure;
    const char *diagnostics_asset;
    const char *lineage_asset;
} hala_finance_market_data_exposure_report_summary;

typedef struct hala_finance_market_data_workflow_session_asset_bundle {
    char bundle_id[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_TEXT_CAPACITY];
    char asset_path[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_TEXT_CAPACITY];
    char workflow_id_storage[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_TEXT_CAPACITY];
    char role_id_storage[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_TEXT_CAPACITY];
    char anchor_date_storage[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_DATE_CAPACITY];
    char effective_session_date_storage[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_DATE_CAPACITY];
    const char *workflow_id;
    const char *role_id;
    const char *anchor_date;
    const char *effective_session_date;
    hala_finance_market_data_trading_calendar_workflow_schedule schedule;
    const hala_finance_market_data_catalog_entry *catalog_entries
        [HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ENTRY_CAPACITY];
    size_t catalog_entry_count;
    const hala_finance_market_data_workflow_access_profile *access_profile;
    hala_finance_market_data_access_decision access_decisions
        [HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ENTRY_CAPACITY];
    size_t access_decision_count;
    char authorized_entry_ids_csv[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_TEXT_CAPACITY];
    char denied_entry_ids_csv[HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_TEXT_CAPACITY];
    const char *served_assets_csv;
    const hala_finance_market_data_factor_library_asset *factor_library;
    const hala_finance_market_data_yield_curve_panel_version *yield_curve_version;
    const hala_finance_market_data_exposure_report *factor_exposure_report;
    const hala_finance_market_data_exposure_report_summary *factor_exposure_report_summary;
    hala_finance_market_data_diagnostic_record diagnostics
        [HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_DIAGNOSTIC_CAPACITY];
    size_t diagnostic_count;
} hala_finance_market_data_workflow_session_asset_bundle;

enum {
    HALA_FINANCE_MARKET_DATA_TICK_FEATURE_LAST_PRICE_MISSING = 1u << 0,
    HALA_FINANCE_MARKET_DATA_TICK_FEATURE_SPREAD_BPS_MISSING = 1u << 1,
    HALA_FINANCE_MARKET_DATA_TICK_FEATURE_VOLUME_RATIO_MISSING = 1u << 2,
    HALA_FINANCE_MARKET_DATA_TICK_FEATURE_MICROPRICE_BIAS_MISSING = 1u << 3
};

typedef struct hala_finance_market_data_missing_value_repair_policy {
    const char *field_name;
    const char *primary_strategy;
    const char *fallback_strategy;
    const char *baseline_source;
    const char *reset_scope;
    const char *diagnostic_code;
} hala_finance_market_data_missing_value_repair_policy;

typedef struct hala_finance_market_data_permissioned_tick_feature_row {
    const char *row_id;
    const char *session_date;
    const char *bucket_start;
    const char *instrument_id;
    const char *permission_scope;
    unsigned int missing_mask;
    double last_price;
    double spread_bps;
    double volume_ratio_5m;
    double microprice_bias;
} hala_finance_market_data_permissioned_tick_feature_row;

typedef struct hala_finance_market_data_missing_value_repair_summary {
    const char *lane_id;
    const char *acceptance_case_id;
    const char *sample_asset;
    size_t row_count;
    size_t field_count;
    size_t missing_before_count;
    size_t repaired_count;
    size_t unresolved_count;
    size_t forward_fill_count;
    size_t backward_fill_count;
    size_t baseline_fill_count;
    double repaired_ratio;
    double unresolved_ratio;
    const char *primary_strategy;
    const char *fallback_strategy;
    const char *diagnostic_code;
} hala_finance_market_data_missing_value_repair_summary;

typedef struct hala_finance_market_data_outlier_clipping_policy {
    const char *field_name;
    const char *detector;
    const char *lower_strategy;
    const char *upper_strategy;
    double mad_multiplier;
    double min_scale;
    const char *diagnostic_code;
} hala_finance_market_data_outlier_clipping_policy;

typedef struct hala_finance_market_data_outlier_clipping_summary {
    const char *lane_id;
    const char *acceptance_case_id;
    const char *sample_asset;
    size_t row_count;
    size_t field_count;
    size_t clipped_count;
    size_t lower_clipped_count;
    size_t upper_clipped_count;
    size_t unchanged_count;
    double clipped_ratio;
    const char *detector;
    const char *fallback_scale_policy;
    const char *diagnostic_code;
} hala_finance_market_data_outlier_clipping_summary;

typedef struct hala_finance_market_data_corporate_action_event {
    const char *event_id;
    const char *instrument_id;
    const char *ex_date;
    const char *action_type;
    double ratio_numerator;
    double ratio_denominator;
    double cash_amount;
    const char *currency;
    const char *reference_session_date;
    double reference_close_price;
    const char *diagnostic_code;
} hala_finance_market_data_corporate_action_event;

typedef struct hala_finance_market_data_corporate_action_price_row {
    const char *row_id;
    const char *session_date;
    const char *instrument_id;
    double close_price;
    double volume;
} hala_finance_market_data_corporate_action_price_row;

typedef struct hala_finance_market_data_corporate_action_adjusted_row {
    const char *row_id;
    const char *session_date;
    const char *instrument_id;
    double raw_close_price;
    double adjusted_close_price;
    double raw_volume;
    double adjusted_volume;
    double cumulative_price_factor;
    double cumulative_volume_factor;
    size_t applied_event_count;
} hala_finance_market_data_corporate_action_adjusted_row;

typedef struct hala_finance_market_data_corporate_action_adjustment_summary {
    const char *lane_id;
    const char *acceptance_case_id;
    const char *sample_asset;
    size_t event_count;
    size_t raw_row_count;
    size_t adjusted_row_count;
    size_t split_event_count;
    size_t cash_dividend_event_count;
    size_t rows_with_adjustments;
    size_t max_applied_event_count;
    double min_cumulative_price_factor;
    double max_cumulative_price_factor;
    double min_cumulative_volume_factor;
    double max_cumulative_volume_factor;
    const char *diagnostic_code;
} hala_finance_market_data_corporate_action_adjustment_summary;

typedef struct hala_finance_market_data_volatility_surface_node {
    const char *surface_id;
    const char *asof_date;
    const char *underlying_id;
    double tenor_years;
    double moneyness;
    double implied_vol;
    const char *diagnostic_code;
} hala_finance_market_data_volatility_surface_node;

typedef struct hala_finance_market_data_volatility_surface_query {
    const char *query_id;
    const char *surface_id;
    double tenor_years;
    double moneyness;
} hala_finance_market_data_volatility_surface_query;

typedef struct hala_finance_market_data_volatility_surface_interpolated_row {
    const char *query_id;
    const char *surface_id;
    double tenor_years;
    double moneyness;
    double interpolated_vol;
    double lower_tenor_years;
    double upper_tenor_years;
    double lower_moneyness;
    double upper_moneyness;
    const char *interpolation_mode;
    const char *diagnostic_code;
} hala_finance_market_data_volatility_surface_interpolated_row;

typedef struct hala_finance_market_data_volatility_surface_interpolation_summary {
    const char *lane_id;
    const char *acceptance_case_id;
    const char *sample_asset;
    size_t node_count;
    size_t query_count;
    size_t tenor_bucket_count;
    size_t moneyness_bucket_count;
    size_t exact_match_count;
    size_t linear_tenor_count;
    size_t linear_moneyness_count;
    size_t bilinear_count;
    double min_interpolated_vol;
    double max_interpolated_vol;
    double max_abs_error;
    double max_relative_error;
    const char *diagnostic_code;
} hala_finance_market_data_volatility_surface_interpolation_summary;

typedef struct hala_finance_market_data_monte_carlo_pricing_task_ticket {
    const char *ticket_id;
    const char *workflow_id;
    const char *scenario_id;
    const char *underlying_id;
    const char *curve_query_id;
    const char *curve_workflow_id;
    const char *curve_version_id;
    const char *factor_report_id;
    const char *volatility_surface_id;
    const char *volatility_query_id;
    const char *option_type;
    const char *exercise_style;
    const char *valuation_date;
    double maturity_years;
    double spot;
    double strike;
    double risk_free_rate_percent;
    double implied_vol;
    size_t simulation_count;
    size_t time_step_count;
    int antithetic;
    unsigned long long rng_seed;
    double confidence_level;
    const char *input_assets_csv;
    const char *report_asset;
    const char *diagnostics_asset;
    const char *lineage_asset;
    const char *diagnostic_code;
} hala_finance_market_data_monte_carlo_pricing_task_ticket;

typedef struct hala_finance_market_data_greeks_result_row {
    const char *greek_id;
    double estimate;
    double analytic_reference;
    double std_error;
    double abs_error;
    double relative_error;
    double bump_size;
    const char *diagnostic_code;
} hala_finance_market_data_greeks_result_row;

typedef struct hala_finance_market_data_greeks_result_warehouse {
    const char *warehouse_id;
    const char *ticket_id;
    const char *workflow_id;
    size_t row_count;
    const char *report_asset;
    const char *diagnostics_asset;
    const char *lineage_asset;
    const char *archive_asset;
    const char *diagnostic_code;
} hala_finance_market_data_greeks_result_warehouse;

typedef struct hala_finance_market_data_monte_carlo_pricing_summary {
    const char *lane_id;
    const char *acceptance_case_id;
    const char *sample_asset;
    size_t simulation_count;
    size_t antithetic_pair_count;
    size_t time_step_count;
    unsigned long long rng_seed;
    double confidence_level;
    double analytic_price;
    double price_estimate;
    double price_std_error;
    double confidence_interval_low;
    double confidence_interval_high;
    double price_abs_error;
    double price_relative_error;
    double max_abs_greek_error;
    double max_relative_greek_error;
    int analytic_price_in_confidence_interval;
    const char *diagnostic_code;
} hala_finance_market_data_monte_carlo_pricing_summary;

typedef struct hala_finance_market_data_promotion_rule {
    const char *lane_id;
    const char *display_name;
    const char *current_commitment;
    const char *target_commitment;
    const char *stage_target;
    const char *required_acceptance_case;
    const char *required_gate;
    const char *exit_condition;
    const char *diagnostics_asset;
} hala_finance_market_data_promotion_rule;

typedef struct hala_finance_market_data_promotion_status {
    const char *lane_id;
    const char *current_stage;
    const char *target_stage;
    int ready_in_current_stage;
    const char *blocking_acceptance_case;
    const char *blocking_gate;
    const char *next_action;
    const char *diagnostic_code;
} hala_finance_market_data_promotion_status;

typedef struct hala_finance_market_data_freeze_readiness_report {
    const char *report_id;
    const char *asset_path;
    const char *packet_id;
    const char *current_stage;
    const char *promotion_target;
    const char *status;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t formal_object_count;
    size_t workflow_count;
    size_t stage_deliverable_count;
    size_t acceptance_case_count;
    size_t public_sample_count;
    size_t format_contract_count;
    size_t performance_profile_count;
    size_t integration_target_count;
    size_t formal_asset_return_path_count;
    size_t shared_reclaim_point_count;
    double public_capability_coverage_ratio;
    double formal_object_coverage_ratio;
    double workflow_coverage_ratio;
    double stage_deliverable_coverage_ratio;
    double acceptance_case_coverage_ratio;
    double public_sample_coverage_ratio;
    double format_contract_coverage_ratio;
    double performance_profile_coverage_ratio;
    double integration_target_coverage_ratio;
    double formal_asset_return_path_coverage_ratio;
    double shared_reclaim_point_coverage_ratio;
    double calendar_service_coverage_ratio;
    double promotion_lane_readiness_ratio;
    size_t promotion_blocker_count;
    int freeze_ready;
    int promotion_ready;
    const char *blocking_items_csv;
    const char *diagnostic_code;
} hala_finance_market_data_freeze_readiness_report;

typedef struct hala_finance_market_data_first_usable_readiness_report {
    const char *report_id;
    const char *asset_path;
    const char *packet_id;
    const char *current_stage;
    const char *target_stage;
    const char *status;
    int ready;
    int foundation_ready;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t workflow_count;
    size_t integration_target_count;
    size_t first_usable_promotion_lane_count;
    size_t ready_first_usable_promotion_lane_count;
    const char *pending_first_usable_promotion_lane_ids_csv;
    const char *first_usable_bridge_plan_ids_csv;
    const char *blocking_items_csv;
    const char *diagnostic_code;
} hala_finance_market_data_first_usable_readiness_report;

typedef struct hala_finance_market_data_acceptance_case {
    const char *case_id;
    const char *scenario_name;
    const char *primary_workflow;
    const char *required_objects_csv;
    const char *metric_focus_csv;
    const char *asset_path;
    int public_sample;
} hala_finance_market_data_acceptance_case;

typedef struct hala_finance_market_data_acceptance_suite {
    const hala_finance_market_data_acceptance_gate *gates;
    size_t gate_count;
    const hala_finance_market_data_acceptance_case *cases;
    size_t case_count;
} hala_finance_market_data_acceptance_suite;

typedef struct hala_finance_market_data_foundation_packet {
    const char *packet_id;
    hala_finance_market_data_stage stage;
    int schema_version;
    const char *version_tag;
    const char *market_data_directory_asset_path;
    size_t public_capability_count;
    size_t internal_validation_capability_count;
    size_t runtime_alignment_count;
    size_t integration_target_count;
    size_t reference_profile_count;
    size_t format_contract_count;
    size_t performance_profile_count;
    size_t capability_commitment_count;
    size_t coordination_contract_count;
    size_t reclaim_point_count;
    size_t stage_deliverable_count;
    size_t workflow_binding_count;
    size_t formal_object_count;
    size_t workflow_count;
    size_t acceptance_gate_count;
    size_t template_asset_count;
    size_t bridge_plan_count;
    size_t formal_asset_return_path_count;
    size_t catalog_entry_count;
    size_t dataset_access_grant_count;
    size_t access_strategy_contract_count;
    size_t trading_calendar_session_count;
    size_t yield_curve_panel_version_count;
    size_t factor_definition_count;
    size_t factor_exposure_count;
    size_t promotion_rule_count;
    size_t promotion_status_count;
    size_t diagnostic_count;
    size_t acceptance_case_count;
} hala_finance_market_data_foundation_packet;

typedef struct hala_finance_market_data_foundation_contracts {
    const hala_finance_market_data_foundation_packet *packet;
    const char *market_data_directory_asset_path;
    const char *const *public_capabilities;
    size_t public_capability_count;
    const char *const *internal_validation_capabilities;
    size_t internal_validation_capability_count;
    const char *const *runtime_alignment;
    size_t runtime_alignment_count;
    const char *const *integration_targets;
    size_t integration_target_count;
    const char *const *reference_profiles;
    size_t reference_profile_count;
    const hala_finance_market_data_catalog_asset *market_data_catalog;
    const hala_finance_market_data_catalog_entry *catalog_entries;
    size_t catalog_entry_count;
    const hala_finance_market_data_directory_archive_manifest *directory_archive_manifest;
    const hala_finance_market_data_format_contract *format_contracts;
    size_t format_contract_count;
    const hala_finance_market_data_performance_profile *performance_profiles;
    size_t performance_profile_count;
    const hala_finance_market_data_capability_commitment *capability_commitments;
    size_t capability_commitment_count;
    const hala_finance_market_data_coordination_contract *coordination_contracts;
    size_t coordination_contract_count;
    const hala_finance_market_data_foundation_reclaim_point *reclaim_points;
    size_t reclaim_point_count;
    const hala_finance_market_data_stage_deliverable *stage_deliverables;
    size_t stage_deliverable_count;
    const hala_finance_market_data_workflow_binding *workflow_bindings;
    size_t workflow_binding_count;
    const hala_finance_market_data_formal_object *formal_objects;
    size_t formal_object_count;
    const hala_finance_market_data_workflow_contract *workflows;
    size_t workflow_count;
    const hala_finance_market_data_acceptance_suite *acceptance_suite;
    const hala_finance_market_data_template_asset *template_assets;
    size_t template_asset_count;
    const hala_finance_market_data_bridge_plan *bridge_plans;
    size_t bridge_plan_count;
    const hala_finance_market_data_formal_asset_return_path *formal_asset_return_paths;
    size_t formal_asset_return_path_count;
    const hala_finance_market_data_delivery_coverage *delivery_coverage;
    const hala_finance_market_data_freeze_readiness_report *freeze_readiness_report;
    const hala_finance_market_data_first_usable_readiness_report *first_usable_readiness_report;
    const hala_finance_market_data_directory_refresh_bundle *directory_refresh_bundle;
    const hala_finance_market_data_dataset_access_registry *dataset_access_registry;
    const hala_finance_market_data_access_strategy_registry *access_strategy_registry;
    const hala_finance_market_data_dataset_access_grant *dataset_access_grants;
    size_t dataset_access_grant_count;
    const hala_finance_market_data_access_strategy_contract *access_strategy_contracts;
    size_t access_strategy_contract_count;
    const hala_finance_market_data_trading_calendar_service *trading_calendar_service;
    const hala_finance_market_data_calendar_session *trading_calendar_sessions;
    size_t trading_calendar_session_count;
    const hala_finance_market_data_trading_calendar_service_coverage *trading_calendar_service_coverage;
    const hala_finance_market_data_trading_calendar_schedule_feedback_bundle *trading_calendar_schedule_feedback_bundle;
    const hala_finance_market_data_yield_curve_panel_warehouse *yield_curve_panel_warehouse;
    const hala_finance_market_data_yield_curve_panel_version *yield_curve_panel_versions;
    size_t yield_curve_panel_version_count;
    const hala_finance_market_data_yield_curve_panel_diagnostics_summary *yield_curve_panel_summary;
    const hala_finance_market_data_factor_library_asset *factor_library;
    const hala_finance_market_data_factor_definition *factor_definitions;
    size_t factor_definition_count;
    const hala_finance_market_data_factor_exposure *factor_exposures;
    size_t factor_exposure_count;
    const hala_finance_market_data_exposure_report *factor_exposure_report;
    const hala_finance_market_data_exposure_report_summary *factor_exposure_report_summary;
    const hala_finance_market_data_promotion_rule *promotion_rules;
    size_t promotion_rule_count;
    const hala_finance_market_data_promotion_status *promotion_statuses;
    size_t promotion_status_count;
    const hala_finance_market_data_diagnostic_record *diagnostics;
    size_t diagnostic_count;
} hala_finance_market_data_foundation_contracts;

const hala_finance_market_data_foundation_packet *hala_finance_market_data_foundation_packet_get(void);
const hala_finance_market_data_acceptance_suite *hala_finance_market_data_acceptance_suite_get(void);
const hala_finance_market_data_foundation_contracts *hala_finance_market_data_foundation_contracts_get(void);
const hala_finance_market_data_freeze_readiness_report *hala_finance_market_data_freeze_readiness_report_get(void);
const hala_finance_market_data_first_usable_readiness_report *hala_finance_market_data_first_usable_readiness_report_get(void);
size_t hala_finance_market_data_foundation_packet_diagnostic_count(void);
const hala_finance_market_data_diagnostic_record *hala_finance_market_data_foundation_packet_diagnostic_at(
    size_t index
);
const hala_finance_market_data_diagnostic_record *hala_finance_market_data_foundation_packet_diagnostic_find(
    const char *diagnostic_code
);

size_t hala_finance_market_data_public_capability_count(void);
const char *hala_finance_market_data_public_capability_at(size_t index);

size_t hala_finance_market_data_internal_validation_capability_count(void);
const char *hala_finance_market_data_internal_validation_capability_at(size_t index);

size_t hala_finance_market_data_runtime_alignment_count(void);
const char *hala_finance_market_data_runtime_alignment_at(size_t index);

size_t hala_finance_market_data_integration_target_count(void);
const char *hala_finance_market_data_integration_target_at(size_t index);

size_t hala_finance_market_data_reference_profile_count(void);
const char *hala_finance_market_data_reference_profile_at(size_t index);

size_t hala_finance_market_data_reclaim_point_count(void);
const hala_finance_market_data_foundation_reclaim_point *hala_finance_market_data_reclaim_point_at(size_t index);
const hala_finance_market_data_foundation_reclaim_point *hala_finance_market_data_reclaim_point_find(const char *reclaim_id);

size_t hala_finance_market_data_stage_deliverable_count(void);
const hala_finance_market_data_stage_deliverable *hala_finance_market_data_stage_deliverable_at(size_t index);
const hala_finance_market_data_stage_deliverable *hala_finance_market_data_stage_deliverable_find(const char *deliverable_id);

size_t hala_finance_market_data_workflow_binding_count(void);
const hala_finance_market_data_workflow_binding *hala_finance_market_data_workflow_binding_at(size_t index);
const hala_finance_market_data_workflow_binding *hala_finance_market_data_workflow_binding_find(const char *binding_id);
const hala_finance_market_data_workflow_binding *hala_finance_market_data_workflow_binding_for_workflow(
    const char *workflow_id
);
size_t hala_finance_market_data_workflow_access_profile_count(void);
const hala_finance_market_data_workflow_access_profile *hala_finance_market_data_workflow_access_profile_at(
    size_t index
);
const hala_finance_market_data_workflow_access_profile *hala_finance_market_data_workflow_access_profile_find(
    const char *workflow_id,
    const char *role_id
);
const hala_finance_market_data_delivery_coverage *hala_finance_market_data_delivery_coverage_get(void);

size_t hala_finance_market_data_format_contract_count(void);
const hala_finance_market_data_format_contract *hala_finance_market_data_format_contract_at(size_t index);
const hala_finance_market_data_format_contract *hala_finance_market_data_format_contract_find(const char *format_id);

size_t hala_finance_market_data_performance_profile_count(void);
const hala_finance_market_data_performance_profile *hala_finance_market_data_performance_profile_at(size_t index);
const hala_finance_market_data_performance_profile *hala_finance_market_data_performance_profile_find(
    const char *profile_id
);

size_t hala_finance_market_data_capability_commitment_count(void);
const hala_finance_market_data_capability_commitment *hala_finance_market_data_capability_commitment_at(size_t index);
const hala_finance_market_data_capability_commitment *hala_finance_market_data_capability_commitment_find(
    const char *capability_id
);

size_t hala_finance_market_data_coordination_contract_count(void);
const hala_finance_market_data_coordination_contract *hala_finance_market_data_coordination_contract_at(size_t index);
const hala_finance_market_data_coordination_contract *hala_finance_market_data_coordination_contract_find(
    const char *contract_id
);

size_t hala_finance_market_data_formal_object_count(void);
const hala_finance_market_data_formal_object *hala_finance_market_data_formal_object_at(size_t index);
const hala_finance_market_data_formal_object *hala_finance_market_data_formal_object_find(const char *object_id);

size_t hala_finance_market_data_workflow_count(void);
const hala_finance_market_data_workflow_contract *hala_finance_market_data_workflow_at(size_t index);
const hala_finance_market_data_workflow_contract *hala_finance_market_data_workflow_find(const char *workflow_id);

size_t hala_finance_market_data_acceptance_gate_count(void);
const hala_finance_market_data_acceptance_gate *hala_finance_market_data_acceptance_gate_at(size_t index);
const hala_finance_market_data_acceptance_gate *hala_finance_market_data_acceptance_gate_find(const char *gate_id);

size_t hala_finance_market_data_template_asset_count(void);
const hala_finance_market_data_template_asset *hala_finance_market_data_template_asset_at(size_t index);
const hala_finance_market_data_template_asset *hala_finance_market_data_template_asset_find(const char *template_id);

size_t hala_finance_market_data_bridge_plan_count(void);
const hala_finance_market_data_bridge_plan *hala_finance_market_data_bridge_plan_at(size_t index);
const hala_finance_market_data_bridge_plan *hala_finance_market_data_bridge_plan_find(const char *bridge_id);

size_t hala_finance_market_data_formal_asset_return_path_count(void);
const hala_finance_market_data_formal_asset_return_path *hala_finance_market_data_formal_asset_return_path_at(
    size_t index
);
const hala_finance_market_data_formal_asset_return_path *hala_finance_market_data_formal_asset_return_path_find(
    const char *asset_id
);

const hala_finance_market_data_catalog_asset *hala_finance_market_data_catalog_asset_get(void);
size_t hala_finance_market_data_catalog_entry_count(void);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_at(size_t index);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_find(const char *entry_id);
size_t hala_finance_market_data_catalog_entries_for_data_kind_count(const char *data_kind);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_data_kind_at(
    const char *data_kind,
    size_t index
);
size_t hala_finance_market_data_catalog_entries_for_format_count(const char *format_name);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_format_at(
    const char *format_name,
    size_t index
);
size_t hala_finance_market_data_catalog_entries_for_permission_count(const char *permission_scope);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_permission_at(
    const char *permission_scope,
    size_t index
);
size_t hala_finance_market_data_catalog_entries_for_workflow_count(const char *workflow_id);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_workflow_at(
    const char *workflow_id,
    size_t index
);
int hala_finance_market_data_catalog_entry_supports_format(const char *entry_id, const char *format_name);
hala_finance_market_data_catalog_comparison hala_finance_market_data_catalog_compare(
    const char *left_entry_id,
    const char *right_entry_id
);
const hala_finance_market_data_directory_archive_manifest *hala_finance_market_data_directory_archive_manifest_get(void);
const hala_finance_market_data_directory_refresh_bundle *hala_finance_market_data_directory_refresh_bundle_get(void);
size_t hala_finance_market_data_directory_refresh_bundle_refreshed_entry_count(void);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_directory_refresh_bundle_refreshed_entry_at(
    size_t index
);
size_t hala_finance_market_data_directory_refresh_bundle_entries_for_workflow_count(const char *workflow_id);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_directory_refresh_bundle_entry_for_workflow_at(
    const char *workflow_id,
    size_t index
);
size_t hala_finance_market_data_directory_refresh_bundle_return_paths_for_workflow_count(const char *workflow_id);
const hala_finance_market_data_formal_asset_return_path *
hala_finance_market_data_directory_refresh_bundle_return_path_for_workflow_at(
    const char *workflow_id,
    size_t index
);

const hala_finance_market_data_dataset_access_registry *hala_finance_market_data_dataset_access_registry_get(void);
const hala_finance_market_data_access_strategy_registry *hala_finance_market_data_access_strategy_registry_get(void);
size_t hala_finance_market_data_dataset_access_grant_count(void);
const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_at(size_t index);
const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_find(const char *grant_id);
size_t hala_finance_market_data_dataset_access_grants_for_role_count(const char *role_id);
const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_for_role_at(
    const char *role_id,
    size_t index
);
size_t hala_finance_market_data_dataset_access_grants_for_permission_count(const char *permission_scope);
const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_for_permission_at(
    const char *permission_scope,
    size_t index
);
size_t hala_finance_market_data_access_strategy_contract_count(void);
const hala_finance_market_data_access_strategy_contract *hala_finance_market_data_access_strategy_contract_at(size_t index);
const hala_finance_market_data_access_strategy_contract *hala_finance_market_data_access_strategy_contract_find(
    const char *strategy_id
);
const hala_finance_market_data_access_strategy_contract *hala_finance_market_data_access_strategy_contract_for_workflow_role(
    const char *workflow_id,
    const char *role_id
);
hala_finance_market_data_access_decision hala_finance_market_data_request_access(
    const char *entry_id,
    const char *role_id,
    const char *purpose,
    const char *session_date
);
hala_finance_market_data_access_decision hala_finance_market_data_request_access_for_format(
    const char *entry_id,
    const char *role_id,
    const char *purpose,
    const char *session_date,
    const char *requested_format
);

const hala_finance_market_data_trading_calendar_service *hala_finance_market_data_trading_calendar_service_get(void);
size_t hala_finance_market_data_trading_calendar_session_count(void);
const hala_finance_market_data_calendar_session *hala_finance_market_data_trading_calendar_session_at(size_t index);
const hala_finance_market_data_calendar_session *hala_finance_market_data_trading_calendar_session_find(const char *session_date);
size_t hala_finance_market_data_trading_calendar_session_span_count(const char *start_date, const char *end_date);
const hala_finance_market_data_calendar_session *hala_finance_market_data_trading_calendar_session_span_at(
    const char *start_date,
    const char *end_date,
    size_t index
);
int hala_finance_market_data_trading_calendar_is_session(const char *session_date);
const char *hala_finance_market_data_trading_calendar_session_on_or_after(const char *session_date);
const char *hala_finance_market_data_trading_calendar_next_session(const char *session_date);
const char *hala_finance_market_data_trading_calendar_previous_session(const char *session_date);
size_t hala_finance_market_data_trading_calendar_schedule_example_count(void);
const hala_finance_market_data_trading_calendar_workflow_schedule *hala_finance_market_data_trading_calendar_schedule_example_at(
    size_t index
);
size_t hala_finance_market_data_trading_calendar_schedule_all_count(void);
hala_finance_market_data_trading_calendar_workflow_schedule hala_finance_market_data_trading_calendar_schedule_all_at(
    const char *anchor_date,
    size_t index
);
hala_finance_market_data_calendar_roll_window hala_finance_market_data_trading_calendar_roll_window(
    const char *anchor_date
);
hala_finance_market_data_trading_calendar_workflow_schedule hala_finance_market_data_trading_calendar_schedule_workflow(
    const char *workflow_id,
    const char *anchor_date
);
const hala_finance_market_data_trading_calendar_service_coverage *
hala_finance_market_data_trading_calendar_service_coverage_get(void);
double hala_finance_market_data_public_workflow_service_coverage_ratio(void);
const hala_finance_market_data_trading_calendar_schedule_feedback_bundle *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_get(void);
size_t hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_count(void);
const hala_finance_market_data_trading_calendar_workflow_schedule *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_at(size_t index);
size_t hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_count(void);
const hala_finance_market_data_diagnostic_record *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_at(size_t index);
const hala_finance_market_data_diagnostic_record *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_find(
    const char *diagnostic_code
);
const hala_finance_market_data_workflow_session_asset_bundle *
hala_finance_market_data_workflow_session_asset_bundle_resolve(
    const char *workflow_id,
    const char *role_id,
    const char *anchor_date
);
const hala_finance_market_data_catalog_entry *hala_finance_market_data_workflow_session_asset_bundle_catalog_entry_at(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    size_t index
);
const hala_finance_market_data_access_decision *
hala_finance_market_data_workflow_session_asset_bundle_access_decision_at(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    size_t index
);
const hala_finance_market_data_diagnostic_record *
hala_finance_market_data_workflow_session_asset_bundle_diagnostic_at(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    size_t index
);
const hala_finance_market_data_diagnostic_record *
hala_finance_market_data_workflow_session_asset_bundle_diagnostic_find(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    const char *diagnostic_code
);

const hala_finance_market_data_yield_curve_panel_warehouse *hala_finance_market_data_yield_curve_panel_warehouse_get(void);
size_t hala_finance_market_data_yield_curve_panel_version_count(void);
const hala_finance_market_data_yield_curve_panel_version *hala_finance_market_data_yield_curve_panel_version_at(size_t index);
const hala_finance_market_data_yield_curve_panel_version *hala_finance_market_data_yield_curve_panel_version_find(
    const char *version_id
);
const hala_finance_market_data_yield_curve_panel_version *hala_finance_market_data_yield_curve_panel_version_on_or_before(
    const char *asof_date
);
hala_finance_market_data_yield_curve_panel_diagnostics_summary hala_finance_market_data_yield_curve_panel_diagnostics_summary_get(
    void
);

size_t hala_finance_market_data_yield_curve_fitting_quote_count(void);
const hala_finance_market_data_yield_curve_fitting_quote *hala_finance_market_data_yield_curve_fitting_quote_at(
    size_t index
);

size_t hala_finance_market_data_yield_curve_fitting_query_sample_count(void);
const hala_finance_market_data_yield_curve_fitting_query *hala_finance_market_data_yield_curve_fitting_query_sample_at(
    size_t index
);

size_t hala_finance_market_data_yield_curve_fitted_reference_count(void);
const hala_finance_market_data_yield_curve_fitted_row *hala_finance_market_data_yield_curve_fitted_reference_at(
    size_t index
);

size_t hala_finance_market_data_yield_curve_fitted_sample_count(void);
const hala_finance_market_data_yield_curve_fitted_row *hala_finance_market_data_yield_curve_fitted_sample_at(
    size_t index
);

const hala_finance_market_data_yield_curve_fitting_summary *hala_finance_market_data_yield_curve_fitting_summary_get(
    void
);

int hala_finance_market_data_yield_curve_fitting_bridge_evaluation(
    const hala_finance_market_data_yield_curve_fitting_quote *input_quotes,
    size_t quote_count,
    const hala_finance_market_data_yield_curve_fitting_query *queries,
    size_t query_count,
    hala_finance_market_data_yield_curve_fitted_row *output_rows,
    size_t output_capacity,
    hala_finance_market_data_yield_curve_fitting_summary *summary
);

const hala_finance_market_data_factor_library_asset *hala_finance_market_data_factor_library_asset_get(void);
size_t hala_finance_market_data_factor_definition_count(void);
const hala_finance_market_data_factor_definition *hala_finance_market_data_factor_definition_at(size_t index);
const hala_finance_market_data_factor_definition *hala_finance_market_data_factor_definition_find(const char *factor_id);

size_t hala_finance_market_data_factor_exposure_count(void);
const hala_finance_market_data_factor_exposure *hala_finance_market_data_factor_exposure_at(size_t index);
const hala_finance_market_data_factor_exposure *hala_finance_market_data_factor_exposure_find(const char *factor_id);

const hala_finance_market_data_exposure_report *hala_finance_market_data_exposure_report_get(void);
hala_finance_market_data_exposure_report_summary hala_finance_market_data_exposure_report_summary_get(void);

size_t hala_finance_market_data_missing_value_repair_policy_count(void);
const hala_finance_market_data_missing_value_repair_policy *hala_finance_market_data_missing_value_repair_policy_at(
    size_t index
);

size_t hala_finance_market_data_permissioned_tick_feature_sample_count(void);
const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_permissioned_tick_feature_sample_at(
    size_t index
);

size_t hala_finance_market_data_missing_value_repair_sample_count(void);
const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_missing_value_repair_sample_at(
    size_t index
);

const hala_finance_market_data_missing_value_repair_summary *hala_finance_market_data_missing_value_repair_summary_get(
    void
);

int hala_finance_market_data_missing_value_repair_rows(
    const hala_finance_market_data_permissioned_tick_feature_row *input_rows,
    size_t row_count,
    hala_finance_market_data_permissioned_tick_feature_row *output_rows,
    hala_finance_market_data_missing_value_repair_summary *summary
);

size_t hala_finance_market_data_outlier_clipping_policy_count(void);
const hala_finance_market_data_outlier_clipping_policy *hala_finance_market_data_outlier_clipping_policy_at(
    size_t index
);

size_t hala_finance_market_data_outlier_clipping_input_sample_count(void);
const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_outlier_clipping_input_sample_at(
    size_t index
);

size_t hala_finance_market_data_outlier_clipping_sample_count(void);
const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_outlier_clipping_sample_at(
    size_t index
);

const hala_finance_market_data_outlier_clipping_summary *hala_finance_market_data_outlier_clipping_summary_get(
    void
);

int hala_finance_market_data_outlier_clipping_rows(
    const hala_finance_market_data_permissioned_tick_feature_row *input_rows,
    size_t row_count,
    hala_finance_market_data_permissioned_tick_feature_row *output_rows,
    hala_finance_market_data_outlier_clipping_summary *summary
);

size_t hala_finance_market_data_corporate_action_event_count(void);
const hala_finance_market_data_corporate_action_event *hala_finance_market_data_corporate_action_event_at(
    size_t index
);
const hala_finance_market_data_corporate_action_event *hala_finance_market_data_corporate_action_event_find(
    const char *event_id
);

size_t hala_finance_market_data_corporate_action_price_sample_count(void);
const hala_finance_market_data_corporate_action_price_row *hala_finance_market_data_corporate_action_price_sample_at(
    size_t index
);

size_t hala_finance_market_data_corporate_action_adjusted_reference_count(void);
const hala_finance_market_data_corporate_action_adjusted_row *
hala_finance_market_data_corporate_action_adjusted_reference_at(size_t index);

size_t hala_finance_market_data_corporate_action_adjusted_sample_count(void);
const hala_finance_market_data_corporate_action_adjusted_row *hala_finance_market_data_corporate_action_adjusted_sample_at(
    size_t index
);

const hala_finance_market_data_corporate_action_adjustment_summary *
hala_finance_market_data_corporate_action_adjustment_summary_get(void);

int hala_finance_market_data_corporate_action_adjustment_rows(
    const hala_finance_market_data_corporate_action_price_row *input_rows,
    size_t row_count,
    const hala_finance_market_data_corporate_action_event *events,
    size_t event_count,
    hala_finance_market_data_corporate_action_adjusted_row *output_rows,
    hala_finance_market_data_corporate_action_adjustment_summary *summary
);

size_t hala_finance_market_data_volatility_surface_node_count(void);
const hala_finance_market_data_volatility_surface_node *hala_finance_market_data_volatility_surface_node_at(
    size_t index
);

size_t hala_finance_market_data_volatility_surface_query_sample_count(void);
const hala_finance_market_data_volatility_surface_query *hala_finance_market_data_volatility_surface_query_sample_at(
    size_t index
);

size_t hala_finance_market_data_volatility_surface_interpolated_reference_count(void);
const hala_finance_market_data_volatility_surface_interpolated_row *
hala_finance_market_data_volatility_surface_interpolated_reference_at(size_t index);

size_t hala_finance_market_data_volatility_surface_interpolated_sample_count(void);
const hala_finance_market_data_volatility_surface_interpolated_row *
hala_finance_market_data_volatility_surface_interpolated_sample_at(size_t index);

const hala_finance_market_data_volatility_surface_interpolation_summary *
hala_finance_market_data_volatility_surface_interpolation_summary_get(void);

int hala_finance_market_data_volatility_surface_interpolation(
    const hala_finance_market_data_volatility_surface_node *input_nodes,
    size_t node_count,
    const hala_finance_market_data_volatility_surface_query *queries,
    size_t query_count,
    hala_finance_market_data_volatility_surface_interpolated_row *output_rows,
    hala_finance_market_data_volatility_surface_interpolation_summary *summary
);

const hala_finance_market_data_monte_carlo_pricing_task_ticket *
hala_finance_market_data_monte_carlo_pricing_task_ticket_get(void);

size_t hala_finance_market_data_greeks_result_row_count(void);
const hala_finance_market_data_greeks_result_row *hala_finance_market_data_greeks_result_row_at(size_t index);

const hala_finance_market_data_greeks_result_warehouse *
hala_finance_market_data_greeks_result_warehouse_get(void);

const hala_finance_market_data_monte_carlo_pricing_summary *
hala_finance_market_data_monte_carlo_pricing_summary_get(void);

int hala_finance_market_data_monte_carlo_pricing_sample_evaluate(
    const hala_finance_market_data_monte_carlo_pricing_task_ticket *ticket,
    hala_finance_market_data_greeks_result_row *output_rows,
    size_t output_count,
    hala_finance_market_data_greeks_result_warehouse *warehouse,
    hala_finance_market_data_monte_carlo_pricing_summary *summary
);

size_t hala_finance_market_data_promotion_rule_count(void);
const hala_finance_market_data_promotion_rule *hala_finance_market_data_promotion_rule_at(size_t index);
const hala_finance_market_data_promotion_rule *hala_finance_market_data_promotion_rule_find(const char *lane_id);

size_t hala_finance_market_data_promotion_status_count(void);
const hala_finance_market_data_promotion_status *hala_finance_market_data_promotion_status_at(size_t index);
const hala_finance_market_data_promotion_status *hala_finance_market_data_promotion_status_find(const char *lane_id);

size_t hala_finance_market_data_acceptance_case_count(void);
const hala_finance_market_data_acceptance_case *hala_finance_market_data_acceptance_case_at(size_t index);
const hala_finance_market_data_acceptance_case *hala_finance_market_data_acceptance_case_find(const char *case_id);

#ifdef __cplusplus
}
#endif
