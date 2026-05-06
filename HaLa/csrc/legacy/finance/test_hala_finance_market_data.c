#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_finance.h"

#include "../../include/hala_memory.h"
#include "../../tests/hala_test.h"

#include <string.h>

#define ASSERT_STR_EQ(actual, expected) do { \
    ASSERT_NOT_NULL(actual); \
    ASSERT_NOT_NULL(expected); \
    ASSERT_EQ(strcmp((actual), (expected)), 0); \
} while(0)

#define ASSERT_TICK_ROW_EQ(actual_ptr, expected_ptr) do { \
    const hala_finance_market_data_permissioned_tick_feature_row *_actual = (actual_ptr); \
    const hala_finance_market_data_permissioned_tick_feature_row *_expected = (expected_ptr); \
    ASSERT_NOT_NULL(_actual); \
    ASSERT_NOT_NULL(_expected); \
    ASSERT_STR_EQ(_actual->row_id, _expected->row_id); \
    ASSERT_STR_EQ(_actual->session_date, _expected->session_date); \
    ASSERT_STR_EQ(_actual->bucket_start, _expected->bucket_start); \
    ASSERT_STR_EQ(_actual->instrument_id, _expected->instrument_id); \
    ASSERT_STR_EQ(_actual->permission_scope, _expected->permission_scope); \
    ASSERT_EQ(_actual->missing_mask, _expected->missing_mask); \
    ASSERT_NEAR(_actual->last_price, _expected->last_price, 1.0e-12); \
    ASSERT_NEAR(_actual->spread_bps, _expected->spread_bps, 1.0e-12); \
    ASSERT_NEAR(_actual->volume_ratio_5m, _expected->volume_ratio_5m, 1.0e-12); \
    ASSERT_NEAR(_actual->microprice_bias, _expected->microprice_bias, 1.0e-12); \
} while(0)

#define ASSERT_CORPORATE_ACTION_ROW_EQ(actual_ptr, expected_ptr) do { \
    const hala_finance_market_data_corporate_action_adjusted_row *_actual = (actual_ptr); \
    const hala_finance_market_data_corporate_action_adjusted_row *_expected = (expected_ptr); \
    ASSERT_NOT_NULL(_actual); \
    ASSERT_NOT_NULL(_expected); \
    ASSERT_STR_EQ(_actual->row_id, _expected->row_id); \
    ASSERT_STR_EQ(_actual->session_date, _expected->session_date); \
    ASSERT_STR_EQ(_actual->instrument_id, _expected->instrument_id); \
    ASSERT_NEAR(_actual->raw_close_price, _expected->raw_close_price, 1.0e-12); \
    ASSERT_NEAR(_actual->adjusted_close_price, _expected->adjusted_close_price, 1.0e-12); \
    ASSERT_NEAR(_actual->raw_volume, _expected->raw_volume, 1.0e-6); \
    ASSERT_NEAR(_actual->adjusted_volume, _expected->adjusted_volume, 1.0e-6); \
    ASSERT_NEAR(_actual->cumulative_price_factor, _expected->cumulative_price_factor, 1.0e-12); \
    ASSERT_NEAR(_actual->cumulative_volume_factor, _expected->cumulative_volume_factor, 1.0e-12); \
    ASSERT_EQ(_actual->applied_event_count, _expected->applied_event_count); \
} while(0)

#define ASSERT_VOLATILITY_ROW_EQ(actual_ptr, expected_ptr) do { \
    const hala_finance_market_data_volatility_surface_interpolated_row *_actual = (actual_ptr); \
    const hala_finance_market_data_volatility_surface_interpolated_row *_expected = (expected_ptr); \
    ASSERT_NOT_NULL(_actual); \
    ASSERT_NOT_NULL(_expected); \
    ASSERT_STR_EQ(_actual->query_id, _expected->query_id); \
    ASSERT_STR_EQ(_actual->surface_id, _expected->surface_id); \
    ASSERT_NEAR(_actual->tenor_years, _expected->tenor_years, 1.0e-12); \
    ASSERT_NEAR(_actual->moneyness, _expected->moneyness, 1.0e-12); \
    ASSERT_NEAR(_actual->interpolated_vol, _expected->interpolated_vol, 1.0e-12); \
    ASSERT_NEAR(_actual->lower_tenor_years, _expected->lower_tenor_years, 1.0e-12); \
    ASSERT_NEAR(_actual->upper_tenor_years, _expected->upper_tenor_years, 1.0e-12); \
    ASSERT_NEAR(_actual->lower_moneyness, _expected->lower_moneyness, 1.0e-12); \
    ASSERT_NEAR(_actual->upper_moneyness, _expected->upper_moneyness, 1.0e-12); \
    ASSERT_STR_EQ(_actual->interpolation_mode, _expected->interpolation_mode); \
    ASSERT_STR_EQ(_actual->diagnostic_code, _expected->diagnostic_code); \
} while(0)

#define ASSERT_YIELD_CURVE_ROW_EQ(actual_ptr, expected_ptr) do { \
    const hala_finance_market_data_yield_curve_fitted_row *_actual = (actual_ptr); \
    const hala_finance_market_data_yield_curve_fitted_row *_expected = (expected_ptr); \
    ASSERT_NOT_NULL(_actual); \
    ASSERT_NOT_NULL(_expected); \
    ASSERT_STR_EQ(_actual->query_id, _expected->query_id); \
    ASSERT_STR_EQ(_actual->workflow_id, _expected->workflow_id); \
    ASSERT_STR_EQ(_actual->version_id, _expected->version_id); \
    ASSERT_NEAR(_actual->tenor_years, _expected->tenor_years, 1.0e-12); \
    ASSERT_NEAR(_actual->fitted_zero_rate_percent, _expected->fitted_zero_rate_percent, 1.0e-12); \
    ASSERT_NEAR(_actual->discount_factor, _expected->discount_factor, 1.0e-12); \
    ASSERT_NEAR(_actual->lower_anchor_tenor_years, _expected->lower_anchor_tenor_years, 1.0e-12); \
    ASSERT_NEAR(_actual->upper_anchor_tenor_years, _expected->upper_anchor_tenor_years, 1.0e-12); \
    ASSERT_STR_EQ(_actual->interpolation_mode, _expected->interpolation_mode); \
    ASSERT_NEAR(_actual->cross_workflow_delta_gap_bps, _expected->cross_workflow_delta_gap_bps, 1.0e-12); \
    ASSERT_STR_EQ(_actual->diagnostic_code, _expected->diagnostic_code); \
} while(0)

#define ASSERT_GREEK_RESULT_ROW_EQ(actual_ptr, expected_ptr) do { \
    const hala_finance_market_data_greeks_result_row *_actual = (actual_ptr); \
    const hala_finance_market_data_greeks_result_row *_expected = (expected_ptr); \
    ASSERT_NOT_NULL(_actual); \
    ASSERT_NOT_NULL(_expected); \
    ASSERT_STR_EQ(_actual->greek_id, _expected->greek_id); \
    ASSERT_NEAR(_actual->estimate, _expected->estimate, 1.0e-12); \
    ASSERT_NEAR(_actual->analytic_reference, _expected->analytic_reference, 1.0e-12); \
    ASSERT_NEAR(_actual->std_error, _expected->std_error, 1.0e-12); \
    ASSERT_NEAR(_actual->abs_error, _expected->abs_error, 1.0e-12); \
    ASSERT_NEAR(_actual->relative_error, _expected->relative_error, 1.0e-12); \
    ASSERT_NEAR(_actual->bump_size, _expected->bump_size, 1.0e-12); \
    ASSERT_STR_EQ(_actual->diagnostic_code, _expected->diagnostic_code); \
} while(0)

TEST(finance_market_data_foundation_packet_is_public_and_quantified) {
    const hala_finance_market_data_foundation_packet *packet =
        hala_finance_market_data_foundation_packet_get();
    const hala_finance_market_data_foundation_contracts *contracts =
        hala_finance_market_data_foundation_contracts_get();
    const hala_finance_market_data_acceptance_suite *suite =
        hala_finance_market_data_acceptance_suite_get();

    ASSERT_NOT_NULL(packet);
    ASSERT_NOT_NULL(contracts);
    ASSERT_NOT_NULL(suite);
    ASSERT_EQ(strcmp(packet->packet_id, "P1-FIN-MARKET-DATA-001"), 0);
    ASSERT_EQ(packet->stage, HALA_FINANCE_MARKET_DATA_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(packet->schema_version, 1);
    ASSERT_EQ(strcmp(packet->version_tag, "hala.finance.market_data.foundation.v1"), 0);
    ASSERT_TRUE(packet->public_capability_count >= 8u);
    ASSERT_TRUE(packet->catalog_entry_count >= 4u);
    ASSERT_TRUE(packet->dataset_access_grant_count >= 4u);
    ASSERT_TRUE(packet->access_strategy_contract_count >= 3u);
    ASSERT_TRUE(packet->yield_curve_panel_version_count >= 3u);
    ASSERT_TRUE(packet->factor_exposure_count >= 3u);
    ASSERT_EQ(contracts->packet, packet);
    ASSERT_EQ(contracts->acceptance_suite, suite);
    ASSERT_NOT_NULL(contracts->market_data_catalog);
    ASSERT_NOT_NULL(contracts->dataset_access_registry);
    ASSERT_NOT_NULL(contracts->access_strategy_registry);
    ASSERT_NOT_NULL(contracts->trading_calendar_service);
    ASSERT_EQ(strcmp(contracts->market_data_catalog->asset_id, "market_data_catalog"), 0);
    PASS();
}

TEST(finance_market_data_reference_assets_and_summaries_are_queryable) {
    const hala_finance_market_data_catalog_asset *catalog =
        hala_finance_market_data_catalog_asset_get();
    const hala_finance_market_data_directory_archive_manifest *directory =
        hala_finance_market_data_directory_archive_manifest_get();
    const hala_finance_market_data_dataset_access_registry *registry =
        hala_finance_market_data_dataset_access_registry_get();
    const hala_finance_market_data_trading_calendar_service *calendar =
        hala_finance_market_data_trading_calendar_service_get();
    const hala_finance_market_data_workflow_binding *pricing_binding =
        hala_finance_market_data_workflow_binding_for_workflow(
            "pricing_and_calibration_experiments");
    const hala_finance_market_data_missing_value_repair_summary *missing_summary =
        hala_finance_market_data_missing_value_repair_summary_get();
    const hala_finance_market_data_outlier_clipping_summary *outlier_summary =
        hala_finance_market_data_outlier_clipping_summary_get();
    const hala_finance_market_data_corporate_action_adjustment_summary *corporate_summary =
        hala_finance_market_data_corporate_action_adjustment_summary_get();
    const hala_finance_market_data_volatility_surface_interpolation_summary *volatility_summary =
        hala_finance_market_data_volatility_surface_interpolation_summary_get();
    hala_finance_market_data_yield_curve_panel_diagnostics_summary curve_summary =
        hala_finance_market_data_yield_curve_panel_diagnostics_summary_get();
    hala_finance_market_data_exposure_report_summary exposure_summary =
        hala_finance_market_data_exposure_report_summary_get();

    ASSERT_NOT_NULL(catalog);
    ASSERT_NOT_NULL(directory);
    ASSERT_NOT_NULL(registry);
    ASSERT_NOT_NULL(calendar);
    ASSERT_NOT_NULL(pricing_binding);
    ASSERT_EQ(strcmp(catalog->asset_id, "market_data_catalog"), 0);
    ASSERT_EQ(strcmp(directory->asset_id, "market_data_directory"), 0);
    ASSERT_EQ(strcmp(directory->asset_path, "market_data_directory"), 0);
    ASSERT_TRUE(catalog->entry_count >= 4u);
    ASSERT_TRUE(registry->grant_count >= 4u);
    ASSERT_TRUE(registry->catalog_entry_coverage_ratio >= 1.0);
    ASSERT_TRUE(calendar->session_count >= 3u);
    ASSERT_NOT_NULL(strstr(pricing_binding->served_assets_csv, "yield_curve_panel_warehouse"));
    ASSERT_TRUE(curve_summary.total_version_count >= 3u);
    ASSERT_TRUE(curve_summary.passing_version_count >= 1u);
    ASSERT_TRUE(exposure_summary.factor_count >= 3u);
    ASSERT_TRUE(exposure_summary.watch_factor_count <= exposure_summary.factor_count);
    ASSERT_NOT_NULL(missing_summary);
    ASSERT_NOT_NULL(outlier_summary);
    ASSERT_NOT_NULL(corporate_summary);
    ASSERT_NOT_NULL(volatility_summary);
    ASSERT_TRUE(missing_summary->row_count > 0u);
    ASSERT_TRUE(outlier_summary->row_count > 0u);
    ASSERT_TRUE(corporate_summary->event_count > 0u);
    ASSERT_TRUE(volatility_summary->query_count > 0u);
    PASS();
}

TEST(finance_market_data_access_strategy_contracts_are_queryable) {
    const hala_finance_market_data_access_strategy_registry *registry =
        hala_finance_market_data_access_strategy_registry_get();
    const hala_finance_market_data_access_strategy_contract *pricing =
        hala_finance_market_data_access_strategy_contract_for_workflow_role(
            "pricing_and_calibration_experiments",
            "financial_engineering_algorithm_engineer");
    const hala_finance_market_data_access_strategy_contract *access_lane =
        hala_finance_market_data_access_strategy_contract_find(
            "access_strategy.market_data_access_and_permission_management.quant_researcher");

    ASSERT_NOT_NULL(registry);
    ASSERT_NOT_NULL(pricing);
    ASSERT_NOT_NULL(access_lane);
    ASSERT_EQ(strcmp(registry->asset_id, "market_data_access_strategy"), 0);
    ASSERT_EQ(registry->strategy_count, 3u);
    ASSERT_EQ(strcmp(registry->access_registry_id, "dataset_access_grant"), 0);
    ASSERT_TRUE(registry->workflow_coverage_ratio >= 1.0);
    ASSERT_NOT_NULL(strstr(registry->role_ids_csv, "quant_researcher"));
    ASSERT_EQ(
        hala_finance_market_data_access_strategy_contract_count(),
        registry->strategy_count
    );
    ASSERT_NOT_NULL(strstr(access_lane->served_assets_csv, "market_data_access_strategy"));
    ASSERT_EQ(strcmp(access_lane->workspace_target, "task_scheduler"), 0);
    ASSERT_NOT_NULL(strstr(pricing->requested_entry_ids_csv, "cny_irs_yield_curve_panel"));
    ASSERT_NOT_NULL(strstr(pricing->workflow_outputs_csv, "factor_exposure_report"));
    ASSERT_EQ(strcmp(pricing->diagnostic_code, "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY"), 0);
    PASS();
}

TEST(finance_market_data_freeze_readiness_and_stage_assets_are_formalized) {
    const hala_finance_market_data_foundation_contracts *contracts =
        hala_finance_market_data_foundation_contracts_get();
    const hala_finance_market_data_freeze_readiness_report *readiness =
        hala_finance_market_data_freeze_readiness_report_get();
    const hala_finance_market_data_stage_deliverable *deliverable =
        hala_finance_market_data_stage_deliverable_find("freeze_readiness_report");

    ASSERT_NOT_NULL(contracts);
    ASSERT_NOT_NULL(readiness);
    ASSERT_NOT_NULL(deliverable);
    ASSERT_EQ(contracts->freeze_readiness_report, readiness);
    ASSERT_EQ(strcmp(readiness->report_id, "market_data_foundation_readiness"), 0);
    ASSERT_EQ(strcmp(readiness->asset_path, "foundation_readiness/market_data_foundation_readiness"), 0);
    ASSERT_EQ(strcmp(readiness->status, "ready"), 0);
    ASSERT_TRUE(readiness->freeze_ready);
    ASSERT_TRUE(readiness->promotion_ready);
    ASSERT_EQ(readiness->public_capability_count, 12u);
    ASSERT_EQ(readiness->stage_deliverable_count, 11u);
    ASSERT_EQ(readiness->promotion_blocker_count, 0u);
    ASSERT_EQ(strcmp(readiness->blocking_items_csv, ""), 0);
    ASSERT_EQ(strcmp(readiness->diagnostic_code, "HALA_FINANCE_MARKET_DATA_FREEZE_READY"), 0);
    ASSERT_EQ(strcmp(deliverable->deliverable_kind, "stage_readiness"), 0);
    ASSERT_EQ(strcmp(deliverable->asset_path, readiness->asset_path), 0);
    PASS();
}

TEST(finance_market_data_first_usable_readiness_is_formalized_and_ready) {
    const hala_finance_market_data_foundation_contracts *contracts =
        hala_finance_market_data_foundation_contracts_get();
    const hala_finance_market_data_first_usable_readiness_report *readiness =
        hala_finance_market_data_first_usable_readiness_report_get();

    ASSERT_NOT_NULL(contracts);
    ASSERT_NOT_NULL(readiness);
    ASSERT_EQ(contracts->first_usable_readiness_report, readiness);
    ASSERT_STR_EQ(readiness->report_id, "market_data_first_usable_readiness");
    ASSERT_STR_EQ(
        readiness->asset_path,
        "first_usable_readiness/market_data_first_usable_readiness"
    );
    ASSERT_STR_EQ(readiness->packet_id, contracts->packet->packet_id);
    ASSERT_STR_EQ(readiness->current_stage, "foundation_frozen");
    ASSERT_STR_EQ(readiness->target_stage, "first_usable_capability");
    ASSERT_STR_EQ(readiness->status, "ready");
    ASSERT_TRUE(readiness->ready);
    ASSERT_TRUE(readiness->foundation_ready);
    ASSERT_EQ(readiness->public_capability_count, contracts->public_capability_count);
    ASSERT_EQ(
        readiness->internal_validation_capability_count,
        contracts->internal_validation_capability_count
    );
    ASSERT_EQ(readiness->workflow_count, contracts->workflow_count);
    ASSERT_EQ(readiness->integration_target_count, contracts->integration_target_count);
    ASSERT_EQ(readiness->first_usable_promotion_lane_count, 2u);
    ASSERT_EQ(readiness->ready_first_usable_promotion_lane_count, 2u);
    ASSERT_STR_EQ(readiness->pending_first_usable_promotion_lane_ids_csv, "");
    ASSERT_STR_EQ(readiness->first_usable_bridge_plan_ids_csv, "quantlib_reference");
    ASSERT_STR_EQ(readiness->blocking_items_csv, "");
    ASSERT_STR_EQ(readiness->diagnostic_code, "HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READY");
    PASS();
}

TEST(finance_market_data_foundation_packet_diagnostics_support_enumeration_and_lookup) {
    const hala_finance_market_data_foundation_packet *packet =
        hala_finance_market_data_foundation_packet_get();
    const hala_finance_market_data_foundation_contracts *contracts =
        hala_finance_market_data_foundation_contracts_get();
    const hala_finance_market_data_diagnostic_record *first =
        hala_finance_market_data_foundation_packet_diagnostic_at(0U);
    const hala_finance_market_data_diagnostic_record *governance =
        hala_finance_market_data_foundation_packet_diagnostic_find(
            "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN");
    const hala_finance_market_data_diagnostic_record *missing =
        hala_finance_market_data_foundation_packet_diagnostic_find(
            "HALA_FINANCE_MARKET_DATA_UNKNOWN");

    ASSERT_NOT_NULL(packet);
    ASSERT_NOT_NULL(contracts);
    ASSERT_EQ(hala_finance_market_data_foundation_packet_diagnostic_count(), 5u);
    ASSERT_EQ(packet->diagnostic_count, 5u);
    ASSERT_NOT_NULL(contracts->diagnostics);
    ASSERT_EQ(contracts->diagnostic_count, 5u);
    ASSERT_NOT_NULL(first);
    ASSERT_STR_EQ(first->code, "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN");
    ASSERT_EQ(first->severity, HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO);
    ASSERT_EQ(first->context_count, 1u);
    ASSERT_STR_EQ(first->context[0].key, "formal_objects");
    ASSERT_STR_EQ(first->context[0].value, "6");
    ASSERT_NOT_NULL(governance);
    ASSERT_STR_EQ(governance->code, "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN");
    ASSERT_EQ(governance->severity, HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO);
    ASSERT_EQ(governance->context_count, 3u);
    ASSERT_STR_EQ(governance->context[2].key, "formal_asset_return_paths");
    ASSERT_STR_EQ(governance->context[2].value, "5");
    ASSERT_TRUE(hala_finance_market_data_foundation_packet_diagnostic_at(5U) == NULL);
    ASSERT_TRUE(missing == NULL);
    PASS();
}

TEST(finance_market_data_workflow_access_calendar_and_lookup_paths_execute) {
    hala_finance_market_data_access_decision decision =
        hala_finance_market_data_request_access(
            "futures_tick_trades_cffex_if",
            "quant_researcher",
            "feature_engineering",
            "2026-03-20");
    const hala_finance_market_data_trading_calendar_service *calendar =
        hala_finance_market_data_trading_calendar_service_get();
    hala_finance_market_data_calendar_roll_window roll_window =
        hala_finance_market_data_trading_calendar_roll_window("2026-03-22");
    hala_finance_market_data_calendar_roll_window direct_roll_window =
        hala_finance_market_data_trading_calendar_roll_window("2026-03-23");
    hala_finance_market_data_calendar_roll_window missing_roll_window =
        hala_finance_market_data_trading_calendar_roll_window("2026-03-30");
    hala_finance_market_data_catalog_comparison comparison =
        hala_finance_market_data_catalog_compare(
            "futures_tick_trades_cffex_if",
            "options_l2_order_book_sse50etf");
    const hala_finance_market_data_workflow_binding *binding =
        hala_finance_market_data_workflow_binding_for_workflow(
            "pricing_and_calibration_experiments");
    const hala_finance_market_data_yield_curve_panel_version *curve_version =
        hala_finance_market_data_yield_curve_panel_version_on_or_before("2026-03-19");
    hala_finance_market_data_trading_calendar_workflow_schedule schedule =
        hala_finance_market_data_trading_calendar_schedule_workflow(
            "pricing_and_calibration_experiments",
            "2026-03-22");

    ASSERT_TRUE(decision.authorized);
    ASSERT_EQ(strcmp(decision.permission_scope, "research_restricted"), 0);
    ASSERT_EQ(strcmp(decision.workflow_id, "sequence_cleaning_and_feature_construction"), 0);
    ASSERT_EQ(strcmp(roll_window.effective_session_date, "2026-03-23"), 0);
    ASSERT_EQ(strcmp(roll_window.previous_session_date, "2026-03-20"), 0);
    ASSERT_EQ(strcmp(roll_window.next_session_date, "2026-03-24"), 0);
    ASSERT_EQ(strcmp(roll_window.workflow_bindings_csv, calendar->workflow_bindings_csv), 0);
    ASSERT_EQ(strcmp(roll_window.diagnostic_code, "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD"), 0);
    ASSERT_EQ(strcmp(direct_roll_window.diagnostic_code, "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLL_READY"), 0);
    ASSERT_EQ(strcmp(direct_roll_window.effective_session_date, "2026-03-23"), 0);
    ASSERT_EQ(strcmp(missing_roll_window.workflow_bindings_csv, calendar->workflow_bindings_csv), 0);
    ASSERT_TRUE(missing_roll_window.effective_session_date == NULL);
    ASSERT_EQ(strcmp(missing_roll_window.diagnostic_code, "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING"), 0);
    ASSERT_FALSE(comparison.same_data_kind);
    ASSERT_NOT_NULL(strstr(comparison.shared_formats_csv, "vendor_snapshot"));
    ASSERT_NOT_NULL(binding);
    ASSERT_NOT_NULL(curve_version);
    ASSERT_EQ(strcmp(curve_version->version_id, "curve.cny_irs.20260319.v2"), 0);
    ASSERT_EQ(strcmp(schedule.effective_session_date, "2026-03-23"), 0);
    ASSERT_EQ(strcmp(schedule.anchor_date, "2026-03-22"), 0);
    ASSERT_EQ(strcmp(schedule.workspace_target, "project_space"), 0);
    ASSERT_EQ(strcmp(schedule.diagnostic_code, "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY"), 0);
    PASS();
}

TEST(finance_market_data_permission_registry_supports_role_and_scope_queries) {
    const hala_finance_market_data_dataset_access_grant *quant_role_grant =
        hala_finance_market_data_dataset_access_grant_for_role_at("quant_researcher", 2U);
    const hala_finance_market_data_dataset_access_grant *desk_scope_grant =
        hala_finance_market_data_dataset_access_grant_for_permission_at("desk_restricted", 1U);

    ASSERT_EQ(hala_finance_market_data_dataset_access_grants_for_role_count("quant_researcher"), 4u);
    ASSERT_EQ(
        hala_finance_market_data_dataset_access_grants_for_permission_count("research_public"),
        2u
    );
    ASSERT_EQ(
        hala_finance_market_data_dataset_access_grants_for_permission_count("desk_restricted"),
        2u
    );
    ASSERT_EQ(hala_finance_market_data_dataset_access_grants_for_role_count(NULL), 0u);
    ASSERT_EQ(hala_finance_market_data_dataset_access_grants_for_permission_count(NULL), 0u);
    ASSERT_NOT_NULL(quant_role_grant);
    ASSERT_NOT_NULL(desk_scope_grant);
    ASSERT_STR_EQ(quant_role_grant->grant_id, "grant_tick_feature_quant_research");
    ASSERT_STR_EQ(quant_role_grant->permission_scope, "research_restricted");
    ASSERT_STR_EQ(desk_scope_grant->grant_id, "grant_curve_panel_rates_engineer");
    ASSERT_STR_EQ(desk_scope_grant->role_id, "financial_engineering_algorithm_engineer");
    ASSERT_TRUE(hala_finance_market_data_dataset_access_grant_for_role_at("quant_researcher", 4U) == NULL);
    ASSERT_TRUE(
        hala_finance_market_data_dataset_access_grant_for_permission_at("research_public", 2U) == NULL
    );
    PASS();
}

TEST(finance_market_data_access_requests_validate_catalog_formats_and_contracts) {
    hala_finance_market_data_access_decision vendor_snapshot_decision =
        hala_finance_market_data_request_access_for_format(
            "Futures Tick Trades Cffex If",
            "Quant Researcher",
            "Feature Engineering",
            "2026-03-20",
            "vendor-snapshot");
    hala_finance_market_data_access_decision hdf5_decision =
        hala_finance_market_data_request_access_for_format(
            "macro_indicator_monthly_cn_cpi",
            "quant_researcher",
            "research",
            "2026-03-20",
            "hdf5");
    hala_finance_market_data_access_decision unsupported_decision =
        hala_finance_market_data_request_access_for_format(
            "macro_indicator_monthly_cn_cpi",
            "quant_researcher",
            "research",
            "2026-03-20",
            "vendor_snapshot");
    hala_finance_market_data_access_decision expired_decision =
        hala_finance_market_data_request_access_for_format(
            "historical_equity_1d_bars_cn_a",
            "quant_researcher",
            "research",
            "2027-01-01",
            "csv");

    ASSERT_TRUE(vendor_snapshot_decision.authorized);
    ASSERT_STR_EQ(vendor_snapshot_decision.requested_format, "vendor-snapshot");
    ASSERT_STR_EQ(
        vendor_snapshot_decision.format_contract_id,
        "vendor_snapshot_ingestion_contract"
    );
    ASSERT_STR_EQ(
        vendor_snapshot_decision.diagnostic_code,
        "HALA_FINANCE_MARKET_DATA_ACCESS_GRANTED"
    );

    ASSERT_TRUE(hdf5_decision.authorized);
    ASSERT_STR_EQ(hdf5_decision.format_contract_id, "hdf5_scenario_cache_contract");
    ASSERT_STR_EQ(hdf5_decision.permission_scope, "research_public");

    ASSERT_FALSE(unsupported_decision.authorized);
    ASSERT_STR_EQ(unsupported_decision.requested_format, "vendor_snapshot");
    ASSERT_STR_EQ(unsupported_decision.matched_grant_id, "grant_macro_quant_research");
    ASSERT_TRUE(unsupported_decision.format_contract_id == NULL);
    ASSERT_STR_EQ(
        unsupported_decision.diagnostic_code,
        "HALA_FINANCE_MARKET_DATA_ACCESS_FORMAT_UNSUPPORTED"
    );

    ASSERT_FALSE(expired_decision.authorized);
    ASSERT_TRUE(expired_decision.matched_grant_id == NULL);
    ASSERT_STR_EQ(expired_decision.diagnostic_code, "HALA_FINANCE_MARKET_DATA_ACCESS_DENIED");
    PASS();
}

TEST(finance_market_data_catalog_supports_data_kind_queries) {
    const hala_finance_market_data_catalog_entry *yield_curve_entry =
        hala_finance_market_data_catalog_entry_for_data_kind_at("yield_curve_panel", 0U);
    const hala_finance_market_data_catalog_entry *factor_entry =
        hala_finance_market_data_catalog_entry_for_data_kind_at("custom_factor", 0U);

    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_data_kind_count("yield_curve_panel"), 1u);
    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_data_kind_count("custom_factor"), 1u);
    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_data_kind_count("macro_indicator"), 1u);
    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_data_kind_count("nonexistent_kind"), 0u);
    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_data_kind_count(NULL), 0u);
    ASSERT_NOT_NULL(yield_curve_entry);
    ASSERT_NOT_NULL(factor_entry);
    ASSERT_STR_EQ(yield_curve_entry->entry_id, "cny_irs_yield_curve_panel");
    ASSERT_STR_EQ(factor_entry->entry_id, "cn_equity_style_factor_pack");
    ASSERT_TRUE(hala_finance_market_data_catalog_entry_for_data_kind_at("yield_curve_panel", 1U) == NULL);
    ASSERT_TRUE(hala_finance_market_data_catalog_entry_for_data_kind_at(NULL, 0U) == NULL);
    PASS();
}

TEST(finance_market_data_directory_refresh_bundle_returns_catalog_assets) {
    const hala_finance_market_data_foundation_contracts *contracts =
        hala_finance_market_data_foundation_contracts_get();
    const hala_finance_market_data_directory_refresh_bundle *bundle =
        hala_finance_market_data_directory_refresh_bundle_get();
    const hala_finance_market_data_formal_asset_return_path *return_path =
        hala_finance_market_data_formal_asset_return_path_find("market_data_directory_refresh_bundle");
    const hala_finance_market_data_catalog_entry *first_entry =
        hala_finance_market_data_directory_refresh_bundle_refreshed_entry_at(0U);
    const hala_finance_market_data_catalog_entry *pricing_entry =
        hala_finance_market_data_directory_refresh_bundle_entry_for_workflow_at(
            "Pricing And Calibration Experiments",
            2U);
    const hala_finance_market_data_formal_asset_return_path *pricing_return_path =
        hala_finance_market_data_directory_refresh_bundle_return_path_for_workflow_at(
            "pricing_and_calibration_experiments",
            2U);

    ASSERT_NOT_NULL(contracts);
    ASSERT_NOT_NULL(bundle);
    ASSERT_NOT_NULL(return_path);
    ASSERT_NOT_NULL(first_entry);
    ASSERT_NOT_NULL(pricing_entry);
    ASSERT_NOT_NULL(pricing_return_path);
    ASSERT_EQ(contracts->directory_refresh_bundle, bundle);
    ASSERT_EQ(bundle->return_path, return_path);
    ASSERT_EQ(bundle->market_data_catalog, contracts->market_data_catalog);
    ASSERT_EQ(bundle->directory_archive_manifest, contracts->directory_archive_manifest);
    ASSERT_EQ(bundle->dataset_access_registry, contracts->dataset_access_registry);
    ASSERT_STR_EQ(bundle->asset_id, "market_data_directory_refresh_bundle");
    ASSERT_STR_EQ(bundle->asset_path, "market_data_directory/market_data_directory_refresh_bundle");
    ASSERT_STR_EQ(bundle->return_path->return_target, "market_data_catalog");
    ASSERT_STR_EQ(bundle->return_path->diagnostic_code, "HALA_FINANCE_MARKET_DATA_RETURN_DIRECTORY_READY");
    ASSERT_EQ(
        hala_finance_market_data_directory_refresh_bundle_refreshed_entry_count(),
        hala_finance_market_data_catalog_entry_count()
    );
    ASSERT_EQ(bundle->refreshed_entry_count, hala_finance_market_data_catalog_entry_count());
    ASSERT_EQ(bundle->covered_workflow_count, 3u);
    ASSERT_EQ(bundle->workspace_target_count, 3u);
    ASSERT_EQ(bundle->schema_version, 1);
    ASSERT_STR_EQ(bundle->version_tag, "hala.finance.market_data.foundation.v1");
    ASSERT_STR_EQ(bundle->diagnostic_code, "HALA_FINANCE_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_READY");
    ASSERT_STR_EQ(first_entry->entry_id, "historical_equity_1d_bars_cn_a");
    ASSERT_EQ(
        hala_finance_market_data_directory_refresh_bundle_entries_for_workflow_count(
            "pricing-and-calibration experiments"
        ),
        4u
    );
    ASSERT_STR_EQ(pricing_entry->entry_id, "cny_irs_yield_curve_panel");
    ASSERT_EQ(
        hala_finance_market_data_directory_refresh_bundle_return_paths_for_workflow_count(
            "pricing_and_calibration_experiments"
        ),
        4u
    );
    ASSERT_STR_EQ(pricing_return_path->asset_id, "yield_curve_panel_trace_bundle");
    ASSERT_TRUE(hala_finance_market_data_directory_refresh_bundle_refreshed_entry_at(99U) == NULL);
    ASSERT_TRUE(
        hala_finance_market_data_directory_refresh_bundle_entry_for_workflow_at(
            "unknown_workflow",
            0U
        ) == NULL
    );
    ASSERT_EQ(
        hala_finance_market_data_directory_refresh_bundle_return_paths_for_workflow_count(NULL),
        0u
    );
    PASS();
}

TEST(finance_market_data_normalized_lookup_variants_execute) {
    const hala_finance_market_data_catalog_entry *factor_entry =
        hala_finance_market_data_catalog_entry_for_data_kind_at(" Custom Factor ", 0U);
    const hala_finance_market_data_catalog_entry *restricted_entry =
        hala_finance_market_data_catalog_entry_for_permission_at("research restricted", 1U);
    const hala_finance_market_data_catalog_entry *workflow_entry =
        hala_finance_market_data_catalog_entry_for_workflow_at("Pricing-And-Calibration Experiments", 3U);
    const hala_finance_market_data_dataset_access_grant *role_grant =
        hala_finance_market_data_dataset_access_grant_for_role_at("Financial Engineering Algorithm Engineer", 1U);
    const hala_finance_market_data_dataset_access_grant *scope_grant =
        hala_finance_market_data_dataset_access_grant_for_permission_at("Desk Restricted", 1U);
    hala_finance_market_data_access_decision decision =
        hala_finance_market_data_request_access(
            "Futures Tick Trades Cffex If",
            "Quant Researcher",
            "Feature Engineering",
            "2026-03-20");
    hala_finance_market_data_trading_calendar_workflow_schedule schedule =
        hala_finance_market_data_trading_calendar_schedule_workflow(
            " Pricing-And-Calibration Experiments ",
            "2026-03-22");

    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_data_kind_count("Yield Curve Panel"), 1u);
    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_permission_count(" RESEARCH_RESTRICTED "), 2u);
    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_format_count("vendor-snapshot"), 2u);
    ASSERT_EQ(hala_finance_market_data_catalog_entries_for_workflow_count("Pricing And Calibration Experiments"), 4u);
    ASSERT_EQ(
        hala_finance_market_data_dataset_access_grants_for_role_count("financial engineering algorithm engineer"),
        2u
    );
    ASSERT_EQ(hala_finance_market_data_dataset_access_grants_for_permission_count("desk restricted"), 2u);
    ASSERT_NOT_NULL(factor_entry);
    ASSERT_NOT_NULL(restricted_entry);
    ASSERT_NOT_NULL(workflow_entry);
    ASSERT_NOT_NULL(role_grant);
    ASSERT_NOT_NULL(scope_grant);
    ASSERT_STR_EQ(factor_entry->entry_id, "cn_equity_style_factor_pack");
    ASSERT_STR_EQ(restricted_entry->entry_id, "cn_equity_style_factor_pack");
    ASSERT_STR_EQ(workflow_entry->entry_id, "cn_equity_style_factor_pack");
    ASSERT_STR_EQ(role_grant->grant_id, "grant_curve_panel_rates_engineer");
    ASSERT_STR_EQ(scope_grant->grant_id, "grant_curve_panel_rates_engineer");
    ASSERT_TRUE(decision.authorized);
    ASSERT_STR_EQ(decision.matched_grant_id, "grant_tick_feature_quant_research");
    ASSERT_STR_EQ(decision.permission_scope, "research_restricted");
    ASSERT_STR_EQ(decision.workflow_id, "sequence_cleaning_and_feature_construction");
    ASSERT_STR_EQ(schedule.workflow_id, "pricing_and_calibration_experiments");
    ASSERT_STR_EQ(schedule.effective_session_date, "2026-03-23");
    ASSERT_STR_EQ(schedule.workspace_target, "project_space");
    ASSERT_STR_EQ(schedule.diagnostic_code, "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY");
    PASS();
}

TEST(finance_market_data_support_assets_and_promotion_paths_execute) {
    const hala_finance_market_data_acceptance_suite *suite =
        hala_finance_market_data_acceptance_suite_get();
    const hala_finance_market_data_acceptance_gate *memory_gate =
        hala_finance_market_data_acceptance_gate_find("memory_budget_per_row");
    const hala_finance_market_data_trading_calendar_service_coverage *service_coverage =
        hala_finance_market_data_trading_calendar_service_coverage_get();
    const hala_finance_market_data_factor_definition *factor =
        hala_finance_market_data_factor_definition_find("value_book_to_price");
    const hala_finance_market_data_factor_exposure *exposure =
        hala_finance_market_data_factor_exposure_find("liquidity_turnover_21d");
    const hala_finance_market_data_template_asset *template =
        hala_finance_market_data_template_asset_find("external_bridge_exit");
    const hala_finance_market_data_bridge_plan *bridge =
        hala_finance_market_data_bridge_plan_find("zipline_reference");
    const hala_finance_market_data_capability_commitment *commitment =
        hala_finance_market_data_capability_commitment_find("yield_curve_fitting");
    const hala_finance_market_data_coordination_contract *coordination =
        hala_finance_market_data_coordination_contract_find("runtime_error_model_contract");
    const hala_finance_market_data_formal_asset_return_path *return_path =
        hala_finance_market_data_formal_asset_return_path_find("market_data_directory_refresh_bundle");
    const hala_finance_market_data_promotion_rule *rule =
        hala_finance_market_data_promotion_rule_find("yield_curve_fitting_bridge_evaluation");
    const hala_finance_market_data_promotion_status *status =
        hala_finance_market_data_promotion_status_find("outlier_clipping_evaluation_lane");
    const hala_finance_market_data_acceptance_case *acceptance_case =
        hala_finance_market_data_acceptance_case_find("fixed_income_cny_curve_pack");
    hala_finance_market_data_trading_calendar_workflow_schedule schedule =
        hala_finance_market_data_trading_calendar_schedule_all_at("2026-03-22", 0U);

    ASSERT_NOT_NULL(suite);
    ASSERT_NOT_NULL(memory_gate);
    ASSERT_NOT_NULL(service_coverage);
    ASSERT_NOT_NULL(factor);
    ASSERT_NOT_NULL(exposure);
    ASSERT_NOT_NULL(template);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(commitment);
    ASSERT_NOT_NULL(coordination);
    ASSERT_NOT_NULL(return_path);
    ASSERT_NOT_NULL(rule);
    ASSERT_NOT_NULL(status);
    ASSERT_NOT_NULL(acceptance_case);
    ASSERT_EQ(suite->gate_count, 5u);
    ASSERT_EQ(suite->case_count, 6u);
    ASSERT_EQ(hala_finance_market_data_acceptance_gate_count(), 6u);
    ASSERT_STR_EQ(suite->gates[0].gate_id, "formal_object_coverage");
    ASSERT_STR_EQ(suite->gates[4].gate_id, "throughput_and_memory_efficiency");
    ASSERT_STR_EQ(memory_gate->metric_id, "max_intermediate_bytes_per_row");
    ASSERT_NEAR(memory_gate->threshold, 256.0, 1.0e-12);
    ASSERT_NEAR(hala_finance_market_data_public_workflow_service_coverage_ratio(), 1.0, 1.0e-12);
    ASSERT_NEAR(service_coverage->coverage_ratio, 1.0, 1.0e-12);
    ASSERT_EQ(hala_finance_market_data_trading_calendar_schedule_all_count(), 3u);
    ASSERT_STR_EQ(schedule.workflow_id, "market_data_access_and_permission_management");
    ASSERT_STR_EQ(schedule.effective_session_date, "2026-03-23");
    ASSERT_STR_EQ(schedule.workspace_target, "task_scheduler");
    ASSERT_STR_EQ(factor->category, "value");
    ASSERT_STR_EQ(exposure->diagnostic_tag, "watch");
    ASSERT_STR_EQ(template->commitment, "internal_validation");
    ASSERT_STR_EQ(bridge->stage_target, "cross_module_coordination");
    ASSERT_STR_EQ(commitment->promotion_target, "cross_module_coordination");
    ASSERT_STR_EQ(coordination->counterpart, "runtime.error_model");
    ASSERT_STR_EQ(return_path->return_target, "market_data_catalog");
    ASSERT_STR_EQ(rule->display_name, "Yield Curve Fitting");
    ASSERT_STR_EQ(rule->required_gate, "risk_consistency");
    ASSERT_STR_EQ(rule->target_commitment, "public_mainline");
    ASSERT_TRUE(status->ready_in_current_stage);
    ASSERT_STR_EQ(status->blocking_gate, "throughput_and_memory_efficiency");
    ASSERT_STR_EQ(status->diagnostic_code, "HALA_FINANCE_MARKET_DATA_PROMOTION_READY");
    ASSERT_STR_EQ(acceptance_case->asset_path, "public_samples/fixed_income_cny_curve_pack");
    ASSERT_TRUE(acceptance_case->public_sample);
    PASS();
}

TEST(finance_market_data_trading_calendar_feedback_bundle_is_frozen_and_queryable) {
    const hala_finance_market_data_foundation_contracts *contracts =
        hala_finance_market_data_foundation_contracts_get();
    const hala_finance_market_data_trading_calendar_service_coverage *coverage =
        hala_finance_market_data_trading_calendar_service_coverage_get();
    const hala_finance_market_data_trading_calendar_schedule_feedback_bundle *bundle =
        hala_finance_market_data_trading_calendar_schedule_feedback_bundle_get();
    const hala_finance_market_data_trading_calendar_workflow_schedule *first_schedule =
        hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_at(0U);
    const hala_finance_market_data_trading_calendar_workflow_schedule *pricing_schedule =
        hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_at(2U);
    const hala_finance_market_data_diagnostic_record *ready =
        hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_find(
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_FEEDBACK_BUNDLE_READY");

    ASSERT_NOT_NULL(contracts);
    ASSERT_NOT_NULL(coverage);
    ASSERT_NOT_NULL(bundle);
    ASSERT_EQ(contracts->trading_calendar_schedule_feedback_bundle, bundle);
    ASSERT_STR_EQ(bundle->asset_id, "trading_calendar_schedule_feedback_bundle");
    ASSERT_STR_EQ(
        bundle->asset_path,
        "market_data_directory/trading_calendar_service/trading_calendar_schedule_feedback_bundle"
    );
    ASSERT_STR_EQ(bundle->anchor_date, "2026-03-22");
    ASSERT_STR_EQ(bundle->calendar_id, coverage->calendar_id);
    ASSERT_STR_EQ(bundle->public_workflows_csv, coverage->public_workflows_csv);
    ASSERT_STR_EQ(bundle->covered_workflows_csv, coverage->covered_workflows_csv);
    ASSERT_STR_EQ(bundle->uncovered_workflows_csv, coverage->uncovered_workflows_csv);
    ASSERT_NEAR(bundle->coverage_ratio, coverage->coverage_ratio, 1.0e-12);
    ASSERT_STR_EQ(bundle->evidence_bindings_csv, coverage->evidence_bindings_csv);
    ASSERT_EQ(bundle->schema_version, 1u);
    ASSERT_STR_EQ(bundle->version_tag, "hala.finance.market_data.foundation.v1");
    ASSERT_EQ(bundle->schedule_count, 3u);
    ASSERT_EQ(hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_count(), 3u);
    ASSERT_EQ(bundle->diagnostic_count, 2u);
    ASSERT_EQ(hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_count(), 2u);
    ASSERT_NOT_NULL(first_schedule);
    ASSERT_NOT_NULL(pricing_schedule);
    ASSERT_STR_EQ(first_schedule->workflow_id, "market_data_access_and_permission_management");
    ASSERT_STR_EQ(first_schedule->workspace_target, "task_scheduler");
    ASSERT_STR_EQ(pricing_schedule->workflow_id, "pricing_and_calibration_experiments");
    ASSERT_STR_EQ(pricing_schedule->effective_session_date, "2026-03-23");
    ASSERT_STR_EQ(pricing_schedule->workspace_target, "project_space");
    ASSERT_NOT_NULL(ready);
    ASSERT_EQ(ready->severity, HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO);
    ASSERT_EQ(ready->context_count, 7u);
    ASSERT_STR_EQ(ready->context[0].key, "anchor_date");
    ASSERT_STR_EQ(ready->context[0].value, "2026-03-22");
    ASSERT_STR_EQ(ready->context[6].key, "asset_path");
    ASSERT_STR_EQ(ready->context[6].value, bundle->asset_path);
    ASSERT_TRUE(hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_at(3U) == NULL);
    ASSERT_TRUE(
        hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_at(2U) == NULL
    );
    ASSERT_TRUE(
        hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_find(
            "HALA_FINANCE_MARKET_DATA_UNKNOWN"
        ) == NULL
    );
    PASS();
}

TEST(finance_market_data_workflow_session_asset_bundle_resolves_pricing_lane_assets) {
    const hala_finance_market_data_workflow_session_asset_bundle *bundle =
        hala_finance_market_data_workflow_session_asset_bundle_resolve(
            "Pricing And Calibration Experiments",
            "Financial Engineering Algorithm Engineer",
            "2026-03-22"
        );
    const hala_finance_market_data_catalog_entry *first_entry =
        hala_finance_market_data_workflow_session_asset_bundle_catalog_entry_at(bundle, 0U);
    const hala_finance_market_data_catalog_entry *last_entry =
        hala_finance_market_data_workflow_session_asset_bundle_catalog_entry_at(bundle, 3U);
    const hala_finance_market_data_access_decision *first_decision =
        hala_finance_market_data_workflow_session_asset_bundle_access_decision_at(bundle, 0U);
    const hala_finance_market_data_access_decision *second_decision =
        hala_finance_market_data_workflow_session_asset_bundle_access_decision_at(bundle, 1U);
    const hala_finance_market_data_diagnostic_record *rolled =
        hala_finance_market_data_workflow_session_asset_bundle_diagnostic_find(
            bundle,
            "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD"
        );
    const hala_finance_market_data_diagnostic_record *ready =
        hala_finance_market_data_workflow_session_asset_bundle_diagnostic_find(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ASSET_BUNDLE_READY"
        );

    ASSERT_NOT_NULL(bundle);
    ASSERT_STR_EQ(
        bundle->bundle_id,
        "workflow_session_asset_bundle.pricing_and_calibration_experiments.financial_engineering_algorithm_engineer.2026-03-23"
    );
    ASSERT_STR_EQ(bundle->workflow_id, "pricing_and_calibration_experiments");
    ASSERT_STR_EQ(bundle->role_id, "financial_engineering_algorithm_engineer");
    ASSERT_STR_EQ(bundle->anchor_date, "2026-03-22");
    ASSERT_STR_EQ(bundle->effective_session_date, "2026-03-23");
    ASSERT_STR_EQ(
        bundle->asset_path,
        "market_data_directory/workflow_session_asset_bundle/pricing_and_calibration_experiments/financial_engineering_algorithm_engineer/2026-03-23"
    );
    ASSERT_STR_EQ(bundle->schedule.workflow_id, bundle->workflow_id);
    ASSERT_STR_EQ(bundle->schedule.workspace_target, "project_space");
    ASSERT_STR_EQ(bundle->schedule.diagnostic_code, "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY");
    ASSERT_EQ(bundle->catalog_entry_count, 4u);
    ASSERT_NOT_NULL(first_entry);
    ASSERT_NOT_NULL(last_entry);
    ASSERT_STR_EQ(first_entry->entry_id, "futures_tick_trades_cffex_if");
    ASSERT_STR_EQ(last_entry->entry_id, "cn_equity_style_factor_pack");
    ASSERT_NOT_NULL(bundle->access_profile);
    ASSERT_STR_EQ(bundle->access_profile->profile_id, "pricing_calibration_engineer");
    ASSERT_EQ(bundle->access_profile->request_count, 2u);
    ASSERT_EQ(bundle->access_decision_count, 2u);
    ASSERT_NOT_NULL(first_decision);
    ASSERT_NOT_NULL(second_decision);
    ASSERT_TRUE(first_decision->authorized);
    ASSERT_TRUE(second_decision->authorized);
    ASSERT_STR_EQ(first_decision->requested_entry_id, "options_l2_order_book_sse50etf");
    ASSERT_STR_EQ(second_decision->requested_entry_id, "cny_irs_yield_curve_panel");
    ASSERT_STR_EQ(first_decision->requested_format, "vendor_snapshot");
    ASSERT_STR_EQ(first_decision->format_contract_id, "vendor_snapshot_ingestion_contract");
    ASSERT_STR_EQ(second_decision->requested_format, "hdf5");
    ASSERT_STR_EQ(second_decision->format_contract_id, "hdf5_scenario_cache_contract");
    ASSERT_STR_EQ(bundle->authorized_entry_ids_csv, "options_l2_order_book_sse50etf,cny_irs_yield_curve_panel");
    ASSERT_STR_EQ(bundle->denied_entry_ids_csv, "");
    ASSERT_NOT_NULL(strstr(bundle->served_assets_csv, "yield_curve_panel_warehouse"));
    ASSERT_NOT_NULL(strstr(bundle->served_assets_csv, "factor_exposure_report"));
    ASSERT_NOT_NULL(bundle->yield_curve_version);
    ASSERT_NOT_NULL(bundle->factor_exposure_report);
    ASSERT_STR_EQ(bundle->yield_curve_version->version_id, "curve.cny_irs.20260320.v3");
    ASSERT_STR_EQ(bundle->factor_exposure_report->report_id, "factor_exposure.cn_a.large_cap.2026-03-20");
    ASSERT_TRUE(bundle->diagnostic_count >= 5u);
    ASSERT_NOT_NULL(rolled);
    ASSERT_NOT_NULL(ready);
    ASSERT_EQ(rolled->severity, HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO);
    ASSERT_EQ(ready->severity, HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO);
    ASSERT_TRUE(hala_finance_market_data_workflow_session_asset_bundle_catalog_entry_at(bundle, 4U) == NULL);
    ASSERT_TRUE(
        hala_finance_market_data_workflow_session_asset_bundle_access_decision_at(bundle, 2U) == NULL
    );
    ASSERT_TRUE(
        hala_finance_market_data_workflow_session_asset_bundle_diagnostic_find(
            bundle,
            "HALA_FINANCE_MARKET_DATA_UNKNOWN"
        ) == NULL
    );
    PASS();
}

TEST(finance_market_data_workflow_session_asset_bundle_resolves_sequence_factor_assets) {
    const hala_finance_market_data_workflow_session_asset_bundle *bundle =
        hala_finance_market_data_workflow_session_asset_bundle_resolve(
            "Sequence Cleaning And Feature Construction",
            "Quant Researcher",
            "2026-03-22"
        );
    const hala_finance_market_data_access_decision *first_decision =
        hala_finance_market_data_workflow_session_asset_bundle_access_decision_at(bundle, 0U);
    const hala_finance_market_data_access_decision *second_decision =
        hala_finance_market_data_workflow_session_asset_bundle_access_decision_at(bundle, 1U);
    const hala_finance_market_data_diagnostic_record *factor_library_ready =
        hala_finance_market_data_workflow_session_asset_bundle_diagnostic_find(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_LIBRARY_RESOLVED"
        );
    const hala_finance_market_data_diagnostic_record *factor_bundle_ready =
        hala_finance_market_data_workflow_session_asset_bundle_diagnostic_find(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_BUNDLE_RESOLVED"
        );

    ASSERT_NOT_NULL(bundle);
    ASSERT_STR_EQ(bundle->workflow_id, "sequence_cleaning_and_feature_construction");
    ASSERT_STR_EQ(bundle->role_id, "quant_researcher");
    ASSERT_STR_EQ(bundle->effective_session_date, "2026-03-23");
    ASSERT_STR_EQ(bundle->schedule.workspace_target, "desktop_shell.workspace");
    ASSERT_NOT_NULL(bundle->access_profile);
    ASSERT_STR_EQ(bundle->access_profile->profile_id, "sequence_feature_quant_researcher");
    ASSERT_EQ(bundle->access_decision_count, 2u);
    ASSERT_NOT_NULL(first_decision);
    ASSERT_NOT_NULL(second_decision);
    ASSERT_TRUE(first_decision->authorized);
    ASSERT_TRUE(second_decision->authorized);
    ASSERT_STR_EQ(first_decision->requested_entry_id, "futures_tick_trades_cffex_if");
    ASSERT_STR_EQ(second_decision->requested_entry_id, "cn_equity_style_factor_pack");
    ASSERT_STR_EQ(first_decision->format_contract_id, "vendor_snapshot_ingestion_contract");
    ASSERT_STR_EQ(second_decision->format_contract_id, "parquet_arrow_columnar_contract");
    ASSERT_NOT_NULL(strstr(bundle->served_assets_csv, "factor_library"));
    ASSERT_NOT_NULL(strstr(bundle->served_assets_csv, "factor_exposure_report"));
    ASSERT_NOT_NULL(bundle->factor_library);
    ASSERT_NOT_NULL(bundle->factor_exposure_report);
    ASSERT_NOT_NULL(bundle->factor_exposure_report_summary);
    ASSERT_STR_EQ(bundle->factor_library->asset_id, "factor_library");
    ASSERT_STR_EQ(bundle->factor_library->factor_set_id, "cn_equity_style_factor_pack");
    ASSERT_STR_EQ(bundle->factor_exposure_report->report_id, "factor_exposure.cn_a.large_cap.2026-03-20");
    ASSERT_STR_EQ(bundle->factor_exposure_report_summary->report_id, bundle->factor_exposure_report->report_id);
    ASSERT_EQ(bundle->factor_exposure_report_summary->watch_factor_count, 1u);
    ASSERT_NOT_NULL(factor_library_ready);
    ASSERT_NOT_NULL(factor_bundle_ready);
    ASSERT_EQ(factor_library_ready->severity, HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO);
    ASSERT_EQ(factor_bundle_ready->severity, HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO);
    PASS();
}

TEST(finance_market_data_permissioned_pipeline_benchmarks_match_reference_samples) {
    enum {
        HALA_PERMISSIONED_SAMPLE_ROW_COUNT = 9
    };
    hala_finance_market_data_permissioned_tick_feature_row missing_input[HALA_PERMISSIONED_SAMPLE_ROW_COUNT];
    hala_finance_market_data_permissioned_tick_feature_row repaired_rows[HALA_PERMISSIONED_SAMPLE_ROW_COUNT];
    hala_finance_market_data_permissioned_tick_feature_row clipping_input[HALA_PERMISSIONED_SAMPLE_ROW_COUNT];
    hala_finance_market_data_permissioned_tick_feature_row clipped_rows[HALA_PERMISSIONED_SAMPLE_ROW_COUNT];
    hala_finance_market_data_missing_value_repair_summary missing_summary;
    hala_finance_market_data_outlier_clipping_summary clipping_summary;
    const hala_finance_market_data_missing_value_repair_summary *missing_sample_summary =
        hala_finance_market_data_missing_value_repair_summary_get();
    const hala_finance_market_data_outlier_clipping_summary *clipping_sample_summary =
        hala_finance_market_data_outlier_clipping_summary_get();
    size_t row_count = hala_finance_market_data_permissioned_tick_feature_sample_count();
    size_t clipping_input_count = hala_finance_market_data_outlier_clipping_input_sample_count();
    size_t index;

    ASSERT_EQ(hala_finance_market_data_missing_value_repair_policy_count(), 4u);
    ASSERT_EQ(hala_finance_market_data_outlier_clipping_policy_count(), 4u);
    ASSERT_EQ(row_count, HALA_PERMISSIONED_SAMPLE_ROW_COUNT);
    ASSERT_EQ(clipping_input_count, HALA_PERMISSIONED_SAMPLE_ROW_COUNT);
    ASSERT_NOT_NULL(missing_sample_summary);
    ASSERT_NOT_NULL(clipping_sample_summary);

    for (index = 0; index < row_count; ++index) {
        missing_input[index] = *hala_finance_market_data_permissioned_tick_feature_sample_at(index);
    }
    ASSERT_TRUE(hala_finance_market_data_missing_value_repair_rows(
        missing_input,
        row_count,
        repaired_rows,
        &missing_summary
    ));
    ASSERT_EQ(missing_summary.row_count, missing_sample_summary->row_count);
    ASSERT_EQ(missing_summary.field_count, missing_sample_summary->field_count);
    ASSERT_EQ(missing_summary.missing_before_count, 13u);
    ASSERT_EQ(missing_summary.repaired_count, 13u);
    ASSERT_EQ(missing_summary.unresolved_count, 0u);
    ASSERT_EQ(missing_summary.forward_fill_count, 5u);
    ASSERT_EQ(missing_summary.backward_fill_count, 4u);
    ASSERT_EQ(missing_summary.baseline_fill_count, 4u);
    ASSERT_STR_EQ(missing_summary.diagnostic_code, missing_sample_summary->diagnostic_code);
    for (index = 0; index < row_count; ++index) {
        ASSERT_TICK_ROW_EQ(&repaired_rows[index], hala_finance_market_data_missing_value_repair_sample_at(index));
    }

    for (index = 0; index < clipping_input_count; ++index) {
        clipping_input[index] = *hala_finance_market_data_outlier_clipping_input_sample_at(index);
    }
    ASSERT_TRUE(hala_finance_market_data_outlier_clipping_rows(
        clipping_input,
        clipping_input_count,
        clipped_rows,
        &clipping_summary
    ));
    ASSERT_EQ(clipping_summary.row_count, clipping_sample_summary->row_count);
    ASSERT_EQ(clipping_summary.field_count, 36u);
    ASSERT_EQ(clipping_summary.clipped_count, 4u);
    ASSERT_EQ(clipping_summary.lower_clipped_count, 1u);
    ASSERT_EQ(clipping_summary.upper_clipped_count, 3u);
    ASSERT_EQ(clipping_summary.unchanged_count, 32u);
    ASSERT_STR_EQ(clipping_summary.diagnostic_code, clipping_sample_summary->diagnostic_code);
    for (index = 0; index < clipping_input_count; ++index) {
        ASSERT_TICK_ROW_EQ(&clipped_rows[index], hala_finance_market_data_outlier_clipping_sample_at(index));
    }
    PASS();
}

TEST(finance_market_data_pricing_benchmarks_match_reference_samples) {
    enum {
        HALA_CORPORATE_ACTION_EVENT_COUNT = 2,
        HALA_CORPORATE_ACTION_ROW_COUNT = 6,
        HALA_VOLATILITY_SURFACE_NODE_COUNT = 9,
        HALA_VOLATILITY_SURFACE_QUERY_COUNT = 5,
        HALA_YIELD_CURVE_QUOTE_COUNT = 15,
        HALA_YIELD_CURVE_QUERY_COUNT = 5,
        HALA_YIELD_CURVE_OUTPUT_COUNT = 15
    };
    hala_finance_market_data_corporate_action_event events[HALA_CORPORATE_ACTION_EVENT_COUNT];
    hala_finance_market_data_corporate_action_price_row price_rows[HALA_CORPORATE_ACTION_ROW_COUNT];
    hala_finance_market_data_corporate_action_adjusted_row adjusted_rows[HALA_CORPORATE_ACTION_ROW_COUNT];
    hala_finance_market_data_volatility_surface_node nodes[HALA_VOLATILITY_SURFACE_NODE_COUNT];
    hala_finance_market_data_volatility_surface_query vol_queries[HALA_VOLATILITY_SURFACE_QUERY_COUNT];
    hala_finance_market_data_volatility_surface_interpolated_row vol_rows[HALA_VOLATILITY_SURFACE_QUERY_COUNT];
    hala_finance_market_data_yield_curve_fitting_quote quotes[HALA_YIELD_CURVE_QUOTE_COUNT];
    hala_finance_market_data_yield_curve_fitting_query curve_queries[HALA_YIELD_CURVE_QUERY_COUNT];
    hala_finance_market_data_yield_curve_fitted_row fitted_rows[HALA_YIELD_CURVE_OUTPUT_COUNT];
    hala_finance_market_data_corporate_action_adjustment_summary corporate_summary;
    hala_finance_market_data_volatility_surface_interpolation_summary volatility_summary;
    hala_finance_market_data_yield_curve_fitting_summary curve_summary;
    const hala_finance_market_data_corporate_action_adjustment_summary *corporate_benchmark_summary =
        hala_finance_market_data_corporate_action_adjustment_summary_get();
    const hala_finance_market_data_volatility_surface_interpolation_summary *volatility_benchmark_summary =
        hala_finance_market_data_volatility_surface_interpolation_summary_get();
    const hala_finance_market_data_yield_curve_fitting_summary *curve_benchmark_summary =
        hala_finance_market_data_yield_curve_fitting_summary_get();
    size_t index;

    ASSERT_NOT_NULL(corporate_benchmark_summary);
    ASSERT_NOT_NULL(volatility_benchmark_summary);
    ASSERT_NOT_NULL(curve_benchmark_summary);
    ASSERT_EQ(hala_finance_market_data_corporate_action_event_count(), HALA_CORPORATE_ACTION_EVENT_COUNT);
    ASSERT_EQ(hala_finance_market_data_corporate_action_price_sample_count(), HALA_CORPORATE_ACTION_ROW_COUNT);
    ASSERT_EQ(hala_finance_market_data_corporate_action_adjusted_reference_count(), HALA_CORPORATE_ACTION_ROW_COUNT);
    ASSERT_EQ(hala_finance_market_data_volatility_surface_node_count(), HALA_VOLATILITY_SURFACE_NODE_COUNT);
    ASSERT_EQ(hala_finance_market_data_volatility_surface_query_sample_count(), HALA_VOLATILITY_SURFACE_QUERY_COUNT);
    ASSERT_EQ(
        hala_finance_market_data_volatility_surface_interpolated_reference_count(),
        HALA_VOLATILITY_SURFACE_QUERY_COUNT
    );
    ASSERT_EQ(hala_finance_market_data_yield_curve_fitting_quote_count(), HALA_YIELD_CURVE_QUOTE_COUNT);
    ASSERT_EQ(hala_finance_market_data_yield_curve_fitting_query_sample_count(), HALA_YIELD_CURVE_QUERY_COUNT);
    ASSERT_EQ(hala_finance_market_data_yield_curve_fitted_reference_count(), HALA_YIELD_CURVE_OUTPUT_COUNT);

    for (index = 0; index < HALA_CORPORATE_ACTION_EVENT_COUNT; ++index) {
        events[index] = *hala_finance_market_data_corporate_action_event_at(index);
    }
    for (index = 0; index < HALA_CORPORATE_ACTION_ROW_COUNT; ++index) {
        price_rows[index] = *hala_finance_market_data_corporate_action_price_sample_at(index);
    }
    ASSERT_TRUE(hala_finance_market_data_corporate_action_adjustment_rows(
        price_rows,
        HALA_CORPORATE_ACTION_ROW_COUNT,
        events,
        HALA_CORPORATE_ACTION_EVENT_COUNT,
        adjusted_rows,
        &corporate_summary
    ));
    ASSERT_EQ(corporate_summary.event_count, 2u);
    ASSERT_EQ(corporate_summary.raw_row_count, 6u);
    ASSERT_EQ(corporate_summary.adjusted_row_count, 6u);
    ASSERT_EQ(corporate_summary.split_event_count, 1u);
    ASSERT_EQ(corporate_summary.cash_dividend_event_count, 1u);
    ASSERT_EQ(corporate_summary.rows_with_adjustments, 4u);
    ASSERT_EQ(corporate_summary.max_applied_event_count, 2u);
    ASSERT_STR_EQ(corporate_summary.diagnostic_code, "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_READY");
    ASSERT_STR_EQ(
        corporate_benchmark_summary->diagnostic_code,
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_READY"
    );
    for (index = 0; index < HALA_CORPORATE_ACTION_ROW_COUNT; ++index) {
        ASSERT_CORPORATE_ACTION_ROW_EQ(
            &adjusted_rows[index],
            hala_finance_market_data_corporate_action_adjusted_reference_at(index)
        );
    }

    for (index = 0; index < HALA_VOLATILITY_SURFACE_NODE_COUNT; ++index) {
        nodes[index] = *hala_finance_market_data_volatility_surface_node_at(index);
    }
    for (index = 0; index < HALA_VOLATILITY_SURFACE_QUERY_COUNT; ++index) {
        vol_queries[index] = *hala_finance_market_data_volatility_surface_query_sample_at(index);
    }
    ASSERT_TRUE(hala_finance_market_data_volatility_surface_interpolation(
        nodes,
        HALA_VOLATILITY_SURFACE_NODE_COUNT,
        vol_queries,
        HALA_VOLATILITY_SURFACE_QUERY_COUNT,
        vol_rows,
        &volatility_summary
    ));
    ASSERT_EQ(volatility_summary.node_count, 9u);
    ASSERT_EQ(volatility_summary.query_count, 5u);
    ASSERT_EQ(volatility_summary.tenor_bucket_count, 3u);
    ASSERT_EQ(volatility_summary.moneyness_bucket_count, 3u);
    ASSERT_EQ(volatility_summary.exact_match_count, 1u);
    ASSERT_EQ(volatility_summary.linear_tenor_count, 1u);
    ASSERT_EQ(volatility_summary.linear_moneyness_count, 1u);
    ASSERT_EQ(volatility_summary.bilinear_count, 2u);
    ASSERT_STR_EQ(volatility_summary.diagnostic_code, "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY");
    ASSERT_STR_EQ(
        volatility_benchmark_summary->diagnostic_code,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_READY"
    );
    ASSERT_NEAR(volatility_benchmark_summary->max_abs_error, 0.0, 1.0e-12);
    ASSERT_NEAR(volatility_benchmark_summary->max_relative_error, 0.0, 1.0e-12);
    for (index = 0; index < HALA_VOLATILITY_SURFACE_QUERY_COUNT; ++index) {
        ASSERT_VOLATILITY_ROW_EQ(
            &vol_rows[index],
            hala_finance_market_data_volatility_surface_interpolated_reference_at(index)
        );
    }

    for (index = 0; index < HALA_YIELD_CURVE_QUOTE_COUNT; ++index) {
        quotes[index] = *hala_finance_market_data_yield_curve_fitting_quote_at(index);
    }
    for (index = 0; index < HALA_YIELD_CURVE_QUERY_COUNT; ++index) {
        curve_queries[index] = *hala_finance_market_data_yield_curve_fitting_query_sample_at(index);
    }
    ASSERT_TRUE(hala_finance_market_data_yield_curve_fitting_bridge_evaluation(
        quotes,
        HALA_YIELD_CURVE_QUOTE_COUNT,
        curve_queries,
        HALA_YIELD_CURVE_QUERY_COUNT,
        fitted_rows,
        HALA_YIELD_CURVE_OUTPUT_COUNT,
        &curve_summary
    ));
    ASSERT_EQ(curve_summary.workflow_count, 3u);
    ASSERT_EQ(curve_summary.quote_count, 15u);
    ASSERT_EQ(curve_summary.query_count, 5u);
    ASSERT_EQ(curve_summary.fitted_row_count, 15u);
    ASSERT_EQ(curve_summary.exact_match_count, 6u);
    ASSERT_EQ(curve_summary.interpolated_count, 9u);
    ASSERT_STR_EQ(curve_summary.diagnostic_code, "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY");
    ASSERT_STR_EQ(
        curve_benchmark_summary->diagnostic_code,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_READY"
    );
    ASSERT_NEAR(curve_benchmark_summary->max_abs_reference_error_bps, 0.0, 1.0e-10);
    ASSERT_TRUE(curve_benchmark_summary->max_cross_workflow_delta_gap_bps <= 0.5);
    for (index = 0; index < HALA_YIELD_CURVE_OUTPUT_COUNT; ++index) {
        ASSERT_YIELD_CURVE_ROW_EQ(
            &fitted_rows[index],
            hala_finance_market_data_yield_curve_fitted_reference_at(index)
        );
    }
    PASS();
}

TEST(finance_market_data_monte_carlo_pricing_sample_is_traceable_and_stable) {
    enum {
        HALA_MC_GREEK_COUNT = 5
    };
    hala_finance_market_data_greeks_result_row rows[HALA_MC_GREEK_COUNT];
    hala_finance_market_data_greeks_result_warehouse warehouse;
    hala_finance_market_data_monte_carlo_pricing_summary summary;
    const hala_finance_market_data_monte_carlo_pricing_task_ticket *ticket =
        hala_finance_market_data_monte_carlo_pricing_task_ticket_get();
    const hala_finance_market_data_greeks_result_warehouse *sample_warehouse =
        hala_finance_market_data_greeks_result_warehouse_get();
    const hala_finance_market_data_monte_carlo_pricing_summary *sample_summary =
        hala_finance_market_data_monte_carlo_pricing_summary_get();
    size_t index;

    ASSERT_NOT_NULL(ticket);
    ASSERT_NOT_NULL(sample_warehouse);
    ASSERT_NOT_NULL(sample_summary);
    ASSERT_STR_EQ(ticket->ticket_id, "mc_pricing_cn_a_call_9m_atm_20260320");
    ASSERT_STR_EQ(ticket->workflow_id, "pricing_and_calibration_experiments");
    ASSERT_STR_EQ(ticket->scenario_id, "option_research_us_equity_surface");
    ASSERT_STR_EQ(ticket->curve_query_id, "curve_fit_query_9m");
    ASSERT_STR_EQ(ticket->curve_version_id, "curve.cny_irs.20260320.v3");
    ASSERT_STR_EQ(ticket->factor_report_id, "factor_exposure.cn_a.large_cap.2026-03-20");
    ASSERT_STR_EQ(ticket->volatility_query_id, "surface_query_linear_tenor_atm");
    ASSERT_EQ(ticket->simulation_count, 8192u);
    ASSERT_EQ(ticket->time_step_count, 48u);
    ASSERT_TRUE(ticket->antithetic);
    ASSERT_EQ(hala_finance_market_data_greeks_result_row_count(), HALA_MC_GREEK_COUNT);

    ASSERT_TRUE(hala_finance_market_data_monte_carlo_pricing_sample_evaluate(
        ticket,
        rows,
        HALA_MC_GREEK_COUNT,
        &warehouse,
        &summary
    ));
    ASSERT_STR_EQ(summary.diagnostic_code, "HALA_FINANCE_MARKET_DATA_MC_PRICING_READY");
    ASSERT_STR_EQ(summary.diagnostic_code, sample_summary->diagnostic_code);
    ASSERT_STR_EQ(warehouse.warehouse_id, sample_warehouse->warehouse_id);
    ASSERT_STR_EQ(warehouse.ticket_id, ticket->ticket_id);
    ASSERT_TRUE(summary.analytic_price_in_confidence_interval);
    ASSERT_TRUE(summary.price_relative_error <= 0.03);
    ASSERT_TRUE(summary.max_relative_greek_error <= 0.12);
    ASSERT_TRUE(summary.confidence_interval_low <= summary.analytic_price);
    ASSERT_TRUE(summary.analytic_price <= summary.confidence_interval_high);
    ASSERT_NEAR(summary.price_estimate, sample_summary->price_estimate, 1.0e-12);
    ASSERT_NEAR(summary.price_std_error, sample_summary->price_std_error, 1.0e-12);
    ASSERT_NEAR(summary.max_relative_greek_error, sample_summary->max_relative_greek_error, 1.0e-12);

    for (index = 0; index < HALA_MC_GREEK_COUNT; ++index) {
        ASSERT_GREEK_RESULT_ROW_EQ(rows + index, hala_finance_market_data_greeks_result_row_at(index));
    }
    PASS();
}

TEST(finance_market_data_transient_workspaces_flow_through_shared_memory_stats) {
    enum {
        HALA_PERMISSIONED_SAMPLE_ROW_COUNT = 9,
        HALA_VOLATILITY_SURFACE_NODE_COUNT = 9,
        HALA_VOLATILITY_SURFACE_QUERY_COUNT = 5,
        HALA_YIELD_CURVE_QUOTE_COUNT = 15,
        HALA_YIELD_CURVE_QUERY_COUNT = 5,
        HALA_YIELD_CURVE_OUTPUT_COUNT = 15
    };
    hala_finance_market_data_permissioned_tick_feature_row clipping_input[HALA_PERMISSIONED_SAMPLE_ROW_COUNT];
    hala_finance_market_data_permissioned_tick_feature_row clipped_rows[HALA_PERMISSIONED_SAMPLE_ROW_COUNT];
    hala_finance_market_data_outlier_clipping_summary clipping_summary;
    hala_finance_market_data_volatility_surface_node nodes[HALA_VOLATILITY_SURFACE_NODE_COUNT];
    hala_finance_market_data_volatility_surface_query vol_queries[HALA_VOLATILITY_SURFACE_QUERY_COUNT];
    hala_finance_market_data_volatility_surface_interpolated_row vol_rows[HALA_VOLATILITY_SURFACE_QUERY_COUNT];
    hala_finance_market_data_volatility_surface_interpolation_summary volatility_summary;
    hala_finance_market_data_yield_curve_fitting_quote quotes[HALA_YIELD_CURVE_QUOTE_COUNT];
    hala_finance_market_data_yield_curve_fitting_query curve_queries[HALA_YIELD_CURVE_QUERY_COUNT];
    hala_finance_market_data_yield_curve_fitted_row fitted_rows[HALA_YIELD_CURVE_OUTPUT_COUNT];
    hala_finance_market_data_yield_curve_fitting_summary curve_summary;
    hala_mem_stats_t before;
    hala_mem_stats_t after;
    size_t index;

    for (index = 0; index < HALA_PERMISSIONED_SAMPLE_ROW_COUNT; ++index) {
        clipping_input[index] = *hala_finance_market_data_outlier_clipping_input_sample_at(index);
    }
    for (index = 0; index < HALA_VOLATILITY_SURFACE_NODE_COUNT; ++index) {
        nodes[index] = *hala_finance_market_data_volatility_surface_node_at(index);
    }
    for (index = 0; index < HALA_VOLATILITY_SURFACE_QUERY_COUNT; ++index) {
        vol_queries[index] = *hala_finance_market_data_volatility_surface_query_sample_at(index);
    }
    for (index = 0; index < HALA_YIELD_CURVE_QUOTE_COUNT; ++index) {
        quotes[index] = *hala_finance_market_data_yield_curve_fitting_quote_at(index);
    }
    for (index = 0; index < HALA_YIELD_CURVE_QUERY_COUNT; ++index) {
        curve_queries[index] = *hala_finance_market_data_yield_curve_fitting_query_sample_at(index);
    }

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_TRUE(hala_finance_market_data_outlier_clipping_rows(
        clipping_input,
        HALA_PERMISSIONED_SAMPLE_ROW_COUNT,
        clipped_rows,
        &clipping_summary
    ));
    ASSERT_TRUE(hala_finance_market_data_volatility_surface_interpolation(
        nodes,
        HALA_VOLATILITY_SURFACE_NODE_COUNT,
        vol_queries,
        HALA_VOLATILITY_SURFACE_QUERY_COUNT,
        vol_rows,
        &volatility_summary
    ));
    ASSERT_TRUE(hala_finance_market_data_yield_curve_fitting_bridge_evaluation(
        quotes,
        HALA_YIELD_CURVE_QUOTE_COUNT,
        curve_queries,
        HALA_YIELD_CURVE_QUERY_COUNT,
        fitted_rows,
        HALA_YIELD_CURVE_OUTPUT_COUNT,
        &curve_summary
    ));

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.alloc_count > before.alloc_count);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    ASSERT_TRUE(after.peak_bytes >= after.bytes_allocated);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_finance_market_data");
    RUN_TEST(finance_market_data_foundation_packet_is_public_and_quantified);
    RUN_TEST(finance_market_data_reference_assets_and_summaries_are_queryable);
    RUN_TEST(finance_market_data_freeze_readiness_and_stage_assets_are_formalized);
    RUN_TEST(finance_market_data_first_usable_readiness_is_formalized_and_ready);
    RUN_TEST(finance_market_data_foundation_packet_diagnostics_support_enumeration_and_lookup);
    RUN_TEST(finance_market_data_workflow_access_calendar_and_lookup_paths_execute);
    RUN_TEST(finance_market_data_permission_registry_supports_role_and_scope_queries);
    RUN_TEST(finance_market_data_access_requests_validate_catalog_formats_and_contracts);
    RUN_TEST(finance_market_data_catalog_supports_data_kind_queries);
    RUN_TEST(finance_market_data_directory_refresh_bundle_returns_catalog_assets);
    RUN_TEST(finance_market_data_normalized_lookup_variants_execute);
    RUN_TEST(finance_market_data_support_assets_and_promotion_paths_execute);
    RUN_TEST(finance_market_data_trading_calendar_feedback_bundle_is_frozen_and_queryable);
    RUN_TEST(finance_market_data_workflow_session_asset_bundle_resolves_pricing_lane_assets);
    RUN_TEST(finance_market_data_workflow_session_asset_bundle_resolves_sequence_factor_assets);
    RUN_TEST(finance_market_data_permissioned_pipeline_benchmarks_match_reference_samples);
    RUN_TEST(finance_market_data_pricing_benchmarks_match_reference_samples);
    RUN_TEST(finance_market_data_monte_carlo_pricing_sample_is_traceable_and_stable);
    RUN_TEST(finance_market_data_transient_workspaces_flow_through_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
