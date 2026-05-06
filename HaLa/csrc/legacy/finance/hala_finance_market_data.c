#include "hala_finance_market_data.h"
#include "../../include/hala_memory.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(values) (sizeof(values) / sizeof((values)[0]))
#define HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION_VALUE 1
#define HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE "hala.finance.market_data.foundation.v1"
#define HALA_FINANCE_MARKET_DATA_PACKET_ID_VALUE "P1-FIN-MARKET-DATA-001"

static const char *const g_hala_finance_market_data_public_capabilities[] = {
    "unified_ingestion_csv_tsv_vendor_snapshot",
    "columnar_asset_parquet_arrow_interop",
    "market_data_catalog_asset",
    "trading_calendar_service",
    "dataset_access_grant_registry",
    "market_data_access_strategy_registry",
    "yield_curve_panel_warehouse",
    "factor_library_asset",
    "factor_exposure_report_asset",
    "diagnostics_and_version_trace",
    "market_data_foundation_readiness",
    "market_data_foundation_packet"
};

static const char *const g_hala_finance_market_data_internal_validation_capabilities[] = {
    "missing_value_repair_evaluation_lane",
    "outlier_clipping_evaluation_lane",
    "corporate_action_adjustment_benchmark_lane",
    "volatility_surface_interpolation_benchmark_lane",
    "yield_curve_fitting_bridge_evaluation",
    "avx2_column_return_lane",
    "avx512_pricing_and_greeks_lane",
    "cuda_monte_carlo_parallel_lane",
    "quantlib_workflow_reference_lane",
    "statsmodels_object_hint_reference_lane",
    "zipline_capability_threshold_lane",
    "external_bridge_exit_plan"
};

static const char *const g_hala_finance_market_data_runtime_alignment[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "optim.autodiff",
    "scheduler.simd_gpu_dispatch"
};

static const char *const g_hala_finance_market_data_integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char *const g_hala_finance_market_data_reference_profiles[] = {
    "quantlib_workflow_reference",
    "statsmodels_object_hint_reference",
    "zipline_capability_threshold"
};

static const hala_finance_market_data_formal_object g_hala_finance_market_data_formal_objects[] = {
    {
        "market_data_catalog",
        "Market Data Catalog",
        "market_data_directory/catalog_asset",
        "catalog_asset",
        "public_mainline",
        "market_data_access_and_permission_management",
        "desktop_shell.workspace",
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    },
    {
        "trading_calendar_service",
        "Trading Calendar Service",
        "market_data_directory/trading_calendar_service",
        "calendar_service",
        "public_mainline",
        "market_data_access_and_permission_management",
        "task_scheduler",
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    },
    {
        "dataset_access_grant",
        "Dataset Access Grant Registry",
        "market_data_directory/dataset_access_grant_registry",
        "permission_governance",
        "public_mainline",
        "market_data_access_and_permission_management",
        "project_space",
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    },
    {
        "market_data_access_strategy",
        "Market Data Access Strategy Registry",
        "market_data_directory/access_strategy_registry",
        "access_strategy_registry",
        "public_mainline",
        "market_data_access_and_permission_management",
        "desktop_shell.workspace",
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    },
    {
        "yield_curve_panel_warehouse",
        "Yield Curve Panel Warehouse",
        "fixed_income/yield_curve_panel_warehouse",
        "warehouse_asset",
        "public_mainline",
        "pricing_and_calibration_experiments",
        "project_space",
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    },
    {
        "factor_library",
        "Factor Library",
        "factor_research/factor_library",
        "library_asset",
        "public_mainline",
        "sequence_cleaning_and_feature_construction",
        "desktop_shell.workspace",
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    },
    {
        "factor_exposure_report",
        "Factor Exposure Report",
        "factor_research/exposure_reports/latest",
        "report_asset",
        "public_mainline",
        "pricing_and_calibration_experiments",
        "project_space",
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    }
};

static const hala_finance_market_data_workflow_contract g_hala_finance_market_data_workflows[] = {
    {
        "market_data_access_and_permission_management",
        "Market Data Access And Permission Management",
        "market_data_catalog,trading_calendar_service,dataset_access_grant",
        "market_data_catalog,dataset_access_grant,market_data_access_strategy",
        "public_mainline"
    },
    {
        "sequence_cleaning_and_feature_construction",
        "Sequence Cleaning And Feature Construction",
        "market_data_catalog,trading_calendar_service,factor_library",
        "factor_library,factor_exposure_report",
        "public_mainline"
    },
    {
        "pricing_and_calibration_experiments",
        "Pricing And Calibration Experiments",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
        "yield_curve_panel_warehouse,factor_exposure_report",
        "public_mainline"
    }
};

static const hala_finance_market_data_acceptance_gate g_hala_finance_market_data_acceptance_gates[] = {
    {
        "formal_object_coverage",
        "functional_coverage",
        "required_formal_object_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        "market_data_directory/catalog_asset"
    },
    {
        "public_workflow_service_coverage",
        "functional_coverage",
        "public_workflow_service_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        "market_data_directory/trading_calendar_service"
    },
    {
        "pricing_correctness_and_numerical_stability",
        "pricing_correctness_and_numerical_stability",
        "max_relative_curve_or_surface_error",
        "<=",
        1.0e-8,
        "relative_error",
        "public_samples/option_research_us_equity_surface"
    },
    {
        "risk_consistency",
        "risk_consistency",
        "cross_workflow_risk_delta_gap",
        "<=",
        0.5,
        "bp",
        "public_samples/fixed_income_cny_curve_pack"
    },
    {
        "throughput_and_memory_efficiency",
        "throughput_and_memory_efficiency",
        "min_tick_to_feature_rows_per_second",
        ">=",
        250000.0,
        "rows_per_second",
        "performance_profiles/throughput_memory_baseline"
    },
    {
        "memory_budget_per_row",
        "throughput_and_memory_efficiency",
        "max_intermediate_bytes_per_row",
        "<=",
        256.0,
        "bytes_per_row",
        "performance_profiles/throughput_memory_baseline"
    }
};

static const hala_finance_market_data_template_asset g_hala_finance_market_data_template_assets[] = {
    {
        "market_data_directory_contract",
        "Formal market data catalog contract and comparison view",
        "market_data_access_and_permission_management",
        "documentation/market_data_directory_contract",
        "public_mainline",
        "statsmodels_object_hint_reference"
    },
    {
        "trading_calendar_roll_workflow",
        "Trading calendar driven scheduling template",
        "market_data_access_and_permission_management",
        "templates/trading_calendar_roll_workflow",
        "public_mainline",
        "zipline_capability_threshold"
    },
    {
        "option_research_us_equity_surface",
        "Public sample for option and derivatives research",
        "pricing_and_calibration_experiments",
        "public_samples/option_research_us_equity_surface",
        "public_mainline",
        "quantlib_workflow_reference"
    },
    {
        "fixed_income_cny_curve_pack",
        "Public sample for fixed income and yield curve analysis",
        "pricing_and_calibration_experiments",
        "public_samples/fixed_income_cny_curve_pack",
        "public_mainline",
        "quantlib_workflow_reference"
    },
    {
        "yield_curve_panel_diagnostic_archive",
        "Yield curve panel metadata and lineage archive",
        "pricing_and_calibration_experiments",
        "templates/yield_curve_panel_diagnostic_archive",
        "public_mainline",
        "statsmodels_object_hint_reference"
    },
    {
        "factor_library_exposure_bundle",
        "Factor library with exposure report template bundle",
        "sequence_cleaning_and_feature_construction",
        "templates/factor_library_exposure_bundle",
        "public_mainline",
        "zipline_capability_threshold"
    },
    {
        "hardware_promotion_evaluation",
        "Hardware promotion and stable degradation template",
        "pricing_and_calibration_experiments",
        "performance_profiles/hardware_promotion_evaluation",
        "internal_validation",
        "quantlib_workflow_reference"
    },
    {
        "external_bridge_exit",
        "External bridge replacement and exit plan",
        "market_data_access_and_permission_management",
        "bridge_plans/external_reference_exit",
        "internal_validation",
        "quantlib_workflow_reference"
    }
};

static const hala_finance_market_data_bridge_plan g_hala_finance_market_data_bridge_plans[] = {
    {
        "quantlib_reference",
        "QuantLib",
        "workflow organization and acceptance threshold comparison",
        "self_owned_curve_surface_pipeline",
        "all public pricing and calibration samples pass on self-owned implementations",
        "first_usable_capability"
    },
    {
        "statsmodels_reference",
        "statsmodels",
        "object model hints and template asset wording only",
        "self_owned_object_and_template_surface",
        "formal object names and report templates are consumed without external runtime dependency",
        "foundation_frozen"
    },
    {
        "zipline_reference",
        "Zipline",
        "capability threshold and format compatibility samples",
        "self_owned_market_data_workflow_baseline",
        "CSV/TSV, vendor snapshot, calendar, and factor workflows run through self-owned assets",
        "cross_module_coordination"
    }
};

static const hala_finance_market_data_foundation_reclaim_point g_hala_finance_market_data_reclaim_points[] = {
    {
        "runtime_error_model",
        "runtime.error_model",
        "unified runtime errors and diagnostic tags for ingestion, calendar, warehouse, and report objects",
        "market_data_catalog,trading_calendar_service,dataset_access_grant,yield_curve_panel_warehouse,factor_library,factor_exposure_report",
        "hala.core.foundation.DiagnosticRecord",
        "HALA_FINANCE_MARKET_DATA_RECLAIM_RUNTIME_READY"
    },
    {
        "allocator_object_pool",
        "memory.object_pool",
        "shared caches and staging buffers for market-data payloads and directory snapshots",
        "market_data_catalog,yield_curve_panel_warehouse,factor_library",
        "shared reusable market-data cache groups",
        "HALA_FINANCE_MARKET_DATA_RECLAIM_ALLOCATOR_READY"
    },
    {
        "tensor_sparse_container",
        "array.tensor_sparse_container",
        "columnar assets and sparse diagnostic overlays must stay on the shared container model",
        "market_data_catalog,yield_curve_panel_warehouse,factor_exposure_report",
        "columnar assets plus sparse diagnostics tags",
        "HALA_FINANCE_MARKET_DATA_RECLAIM_CONTAINER_READY"
    },
    {
        "numeric_special_core",
        "numeric.special_function_core",
        "curve and surface math baselines escalate to the shared numeric core instead of topic-private solvers",
        "yield_curve_panel_warehouse",
        "self_owned_curve_surface_pipeline",
        "HALA_FINANCE_MARKET_DATA_RECLAIM_NUMERIC_READY"
    },
    {
        "optim_autodiff",
        "optim.autodiff",
        "curve fitting and calibration promotion paths escalate into shared optimization and autodiff facilities",
        "yield_curve_panel_warehouse,factor_exposure_report",
        "curve_fitting_and_calibration_escalation",
        "HALA_FINANCE_MARKET_DATA_RECLAIM_OPTIM_READY"
    },
    {
        "scheduler_simd_gpu",
        "scheduler.simd_gpu_dispatch",
        "batch, parallel, SIMD, and GPU promotions remain scheduled by the unified runtime policy",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse",
        "task_scheduler.simd_gpu_policy",
        "HALA_FINANCE_MARKET_DATA_RECLAIM_SCHEDULER_READY"
    }
};

static const hala_finance_market_data_stage_deliverable g_hala_finance_market_data_stage_deliverables[] = {
    {
        "freeze_function_contracts",
        "functional_contract",
        "market_data_directory/catalog_asset",
        "market_data_access_and_permission_management",
        "public_mainline",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_FUNCTION_READY"
    },
    {
        "freeze_performance_profile",
        "performance_profile",
        "performance_profiles/throughput_memory_baseline",
        "sequence_cleaning_and_feature_construction",
        "internal_validation",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_PERFORMANCE_READY"
    },
    {
        "freeze_diagnostics_archive",
        "diagnostic_archive",
        "templates/yield_curve_panel_diagnostic_archive",
        "pricing_and_calibration_experiments",
        "public_mainline",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_DIAGNOSTICS_READY"
    },
    {
        "freeze_documentation_contract",
        "documentation_asset",
        "documentation/market_data_directory_contract",
        "market_data_access_and_permission_management",
        "public_mainline",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_DOCUMENTATION_READY"
    },
    {
        "freeze_readiness_report",
        "stage_readiness",
        "foundation_readiness/market_data_foundation_readiness",
        "market_data_access_and_permission_management",
        "public_mainline",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_READINESS_READY"
    },
    {
        "freeze_calendar_template",
        "workflow_template",
        "templates/trading_calendar_roll_workflow",
        "market_data_access_and_permission_management",
        "public_mainline",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_TEMPLATE_READY"
    },
    {
        "freeze_factor_bundle_template",
        "workflow_template",
        "templates/factor_library_exposure_bundle",
        "sequence_cleaning_and_feature_construction",
        "public_mainline",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_TEMPLATE_READY"
    },
    {
        "freeze_option_public_sample",
        "public_sample",
        "public_samples/option_research_us_equity_surface",
        "pricing_and_calibration_experiments",
        "public_mainline",
        1,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY"
    },
    {
        "freeze_rates_public_sample",
        "public_sample",
        "public_samples/fixed_income_cny_curve_pack",
        "pricing_and_calibration_experiments",
        "public_mainline",
        1,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY"
    },
    {
        "freeze_permissioned_pipeline_sample",
        "public_sample",
        "public_samples/permissioned_tick_to_feature_pipeline",
        "sequence_cleaning_and_feature_construction",
        "public_mainline",
        1,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY"
    },
    {
        "freeze_bridge_exit_plan",
        "bridge_exit_plan",
        "bridge_plans/external_reference_exit",
        "market_data_access_and_permission_management",
        "internal_validation",
        0,
        "HALA_FINANCE_MARKET_DATA_DELIVERABLE_BRIDGE_READY"
    }
};

static const hala_finance_market_data_workflow_binding g_hala_finance_market_data_workflow_bindings[] = {
    {
        "binding_market_data_access_and_permission_management",
        "market_data_access_and_permission_management",
        "cn_trading_calendar_core",
        "market_data_catalog",
        "dataset_access_grant",
        "research_public,research_restricted,desk_restricted",
        "market_data_catalog,trading_calendar_service,dataset_access_grant,market_data_access_strategy",
        "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY"
    },
    {
        "binding_sequence_cleaning_and_feature_construction",
        "sequence_cleaning_and_feature_construction",
        "cn_trading_calendar_core",
        "market_data_catalog",
        "dataset_access_grant",
        "research_public,research_restricted",
        "market_data_catalog,trading_calendar_service,factor_library,factor_exposure_report",
        "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY"
    },
    {
        "binding_pricing_and_calibration_experiments",
        "pricing_and_calibration_experiments",
        "cn_trading_calendar_core",
        "market_data_catalog",
        "dataset_access_grant",
        "desk_restricted,research_restricted",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
        "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY"
    }
};

static const hala_finance_market_data_workflow_access_request
    g_hala_finance_market_data_market_access_quant_researcher_requests[] = {
        { "historical_equity_1d_bars_cn_a", "research", "csv" },
        { "macro_indicator_monthly_cn_cpi", "research", "hdf5" }
    };

static const hala_finance_market_data_workflow_access_request
    g_hala_finance_market_data_sequence_feature_quant_researcher_requests[] = {
        { "futures_tick_trades_cffex_if", "feature_engineering", "vendor_snapshot" },
        { "cn_equity_style_factor_pack", "factor_research", "parquet" }
    };

static const hala_finance_market_data_workflow_access_request
    g_hala_finance_market_data_pricing_calibration_engineer_requests[] = {
        { "options_l2_order_book_sse50etf", "pricing_research", "vendor_snapshot" },
        { "cny_irs_yield_curve_panel", "curve_calibration", "hdf5" }
    };

static const hala_finance_market_data_workflow_access_profile g_hala_finance_market_data_workflow_access_profiles[] = {
    {
        "market_data_access_quant_researcher",
        "market_data_access_and_permission_management",
        "quant_researcher",
        g_hala_finance_market_data_market_access_quant_researcher_requests,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_market_access_quant_researcher_requests),
        "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_READY"
    },
    {
        "sequence_feature_quant_researcher",
        "sequence_cleaning_and_feature_construction",
        "quant_researcher",
        g_hala_finance_market_data_sequence_feature_quant_researcher_requests,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_sequence_feature_quant_researcher_requests),
        "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_READY"
    },
    {
        "pricing_calibration_engineer",
        "pricing_and_calibration_experiments",
        "financial_engineering_algorithm_engineer",
        g_hala_finance_market_data_pricing_calibration_engineer_requests,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_pricing_calibration_engineer_requests),
        "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_READY"
    }
};

static const hala_finance_market_data_access_strategy_contract g_hala_finance_market_data_access_strategy_contracts[] = {
    {
        "access_strategy.market_data_access_and_permission_management.quant_researcher",
        "market_data_access_and_permission_management",
        "quant_researcher",
        "binding_market_data_access_and_permission_management",
        "market_data_access_quant_researcher",
        "cn_trading_calendar_core",
        "market_data_catalog",
        "dataset_access_grant",
        "market_data_catalog,trading_calendar_service,dataset_access_grant",
        "market_data_catalog,dataset_access_grant,market_data_access_strategy",
        "research_public,research_restricted,desk_restricted",
        "historical_equity_1d_bars_cn_a,macro_indicator_monthly_cn_cpi",
        "research,research",
        "market_data_catalog,trading_calendar_service,dataset_access_grant,market_data_access_strategy",
        "task_scheduler",
        "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY"
    },
    {
        "access_strategy.sequence_cleaning_and_feature_construction.quant_researcher",
        "sequence_cleaning_and_feature_construction",
        "quant_researcher",
        "binding_sequence_cleaning_and_feature_construction",
        "sequence_feature_quant_researcher",
        "cn_trading_calendar_core",
        "market_data_catalog",
        "dataset_access_grant",
        "market_data_catalog,trading_calendar_service,factor_library",
        "factor_library,factor_exposure_report",
        "research_public,research_restricted",
        "futures_tick_trades_cffex_if,cn_equity_style_factor_pack",
        "feature_engineering,factor_research",
        "market_data_catalog,trading_calendar_service,factor_library,factor_exposure_report",
        "desktop_shell.workspace",
        "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY"
    },
    {
        "access_strategy.pricing_and_calibration_experiments.financial_engineering_algorithm_engineer",
        "pricing_and_calibration_experiments",
        "financial_engineering_algorithm_engineer",
        "binding_pricing_and_calibration_experiments",
        "pricing_calibration_engineer",
        "cn_trading_calendar_core",
        "market_data_catalog",
        "dataset_access_grant",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
        "yield_curve_panel_warehouse,factor_exposure_report",
        "desk_restricted,research_restricted",
        "options_l2_order_book_sse50etf,cny_irs_yield_curve_panel",
        "pricing_research,curve_calibration",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
        "project_space",
        "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY"
    }
};

static const hala_finance_market_data_delivery_coverage g_hala_finance_market_data_delivery_coverage = {
    "market_data_catalog,trading_calendar_service,dataset_access_grant,market_data_access_strategy,yield_curve_panel_warehouse,factor_library,factor_exposure_report",
    "performance_profiles/throughput_memory_baseline,internal_samples/volatility_surface_interpolation_benchmark,internal_samples/yield_curve_fitting_bridge_validation,performance_profiles/hardware_promotion_evaluation",
    "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN,HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN,HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY,HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN,HALA_FINANCE_MARKET_DATA_INTERNAL_LANES_NOT_PUBLIC",
    "rsrc/hala-finance/assets/market_data_foundation_freeze.json,documentation/market_data_directory_contract",
    "templates/trading_calendar_roll_workflow,templates/yield_curve_panel_diagnostic_archive,templates/factor_library_exposure_bundle,bridge_plans/external_reference_exit",
    "public_samples/option_research_us_equity_surface,public_samples/fixed_income_cny_curve_pack,public_samples/permissioned_tick_to_feature_pipeline"
};

static const hala_finance_market_data_trading_calendar_service_coverage
    g_hala_finance_market_data_trading_calendar_service_coverage = {
        "cn_trading_calendar_core",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "",
        1.0,
        "binding_market_data_access_and_permission_management,binding_sequence_cleaning_and_feature_construction,binding_pricing_and_calibration_experiments",
        "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY"
    };

static const hala_finance_market_data_diagnostic_context_entry
    g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_coverage_context[] = {
        { "covered_workflow_count", "3" },
        { "public_workflow_count", "3" },
        { "coverage_ratio", "1.0" }
    };

static const hala_finance_market_data_diagnostic_context_entry
    g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_ready_context[] = {
        { "anchor_date", "2026-03-22" },
        { "public_schedule_count", "3" },
        { "covered_workflow_count", "3" },
        { "public_workflow_count", "3" },
        { "coverage_ratio", "1.0" },
        { "evidence_binding_count", "3" },
        {
            "asset_path",
            "market_data_directory/trading_calendar_service/trading_calendar_schedule_feedback_bundle"
        }
    };

static const hala_finance_market_data_diagnostic_record
    g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics[] = {
        {
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "the trading calendar service directly serves every public workflow in the foundation stage",
            g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_coverage_context,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(
                g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_coverage_context
            )
        },
        {
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_FEEDBACK_BUNDLE_READY",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "the trading calendar feedback bundle freezes normalized workflow schedules, coverage, and evidence bindings for all public workflows",
            g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_ready_context,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(
                g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_ready_context
            )
        }
    };

static const hala_finance_market_data_format_contract g_hala_finance_market_data_format_contracts[] = {
    {
        "csv_tsv_ingestion_contract",
        "CSV and TSV Formal Intake Contract",
        "public_mainline",
        "row_text_interop",
        "historical_bars,macro_indicator,custom_factor",
        "delimiter_declared,encoding_declared,header_schema_frozen,frequency_or_timezone_declared",
        "desktop_shell.workspace,project_space",
        "HALA_FINANCE_MARKET_DATA_FORMAT_CSV_TSV_READY"
    },
    {
        "vendor_snapshot_ingestion_contract",
        "Vendor Snapshot Tick And Order Book Contract",
        "public_mainline",
        "snapshot_interop",
        "tick_trades,order_book",
        "vendor_schema_version,event_timezone,sequence_integrity,permission_scope_declared",
        "task_scheduler,project_space",
        "HALA_FINANCE_MARKET_DATA_FORMAT_VENDOR_SNAPSHOT_READY"
    },
    {
        "parquet_arrow_columnar_contract",
        "Parquet and Arrow Columnar Market Data Contract",
        "public_mainline",
        "columnar_interop",
        "historical_bars,tick_trades,order_book,yield_curve_panel,custom_factor",
        "column_units_declared,logical_types_frozen,lineage_version_embedded,nullability_declared",
        "desktop_shell.workspace,unified_report,unified_database",
        "HALA_FINANCE_MARKET_DATA_FORMAT_COLUMNAR_READY"
    },
    {
        "hdf5_scenario_cache_contract",
        "HDF5 Scenario Cache Metadata Contract",
        "public_mainline",
        "scenario_cache_interop",
        "macro_indicator,yield_curve_panel,custom_factor",
        "metadata_manifest,version_tag,unit_declaration,encoding_declaration,precision_declaration",
        "project_space,unified_report,unified_database",
        "HALA_FINANCE_MARKET_DATA_FORMAT_HDF5_READY"
    }
};

static const hala_finance_market_data_performance_profile g_hala_finance_market_data_performance_profiles[] = {
    {
        "throughput_memory_baseline",
        "Tick to Feature Throughput and Memory Baseline",
        "sequence_cleaning_and_feature_construction",
        "scheduler.simd_gpu_dispatch:portable_batch_cpu",
        "scheduler.simd_gpu_dispatch:single_stream_cpu",
        "min_tick_to_feature_rows_per_second",
        ">=",
        250000.0,
        "rows_per_second",
        "performance_profiles/throughput_memory_baseline",
        "HALA_FINANCE_MARKET_DATA_PROFILE_THROUGHPUT_READY"
    },
    {
        "volatility_surface_interpolation_benchmark",
        "Volatility Surface Interpolation Benchmark",
        "pricing_and_calibration_experiments",
        "numeric.special_function_core:vectorized_surface_interp",
        "numeric.special_function_core:scalar_surface_interp",
        "max_relative_surface_error",
        "<=",
        1.0e-8,
        "relative_error",
        "internal_samples/volatility_surface_interpolation_benchmark",
        "HALA_FINANCE_MARKET_DATA_PROFILE_SURFACE_READY"
    },
    {
        "yield_curve_fitting_bridge_profile",
        "Yield Curve Fitting Bridge Profile",
        "pricing_and_calibration_experiments",
        "optim.autodiff:shared_curve_fit",
        "optim.autodiff:deterministic_cpu_fit",
        "cross_workflow_curve_delta_gap",
        "<=",
        0.5,
        "bp",
        "internal_samples/yield_curve_fitting_bridge_validation",
        "HALA_FINANCE_MARKET_DATA_PROFILE_CURVE_FIT_READY"
    },
    {
        "hardware_promotion_policy",
        "Hardware Promotion With Stable Degradation Profile",
        "pricing_and_calibration_experiments",
        "scheduler.simd_gpu_dispatch:avx2_avx512_cuda",
        "scheduler.simd_gpu_dispatch:portable_scalar_cpu",
        "max_fallback_latency_multiplier",
        "<=",
        4.0,
        "latency_multiplier",
        "performance_profiles/hardware_promotion_evaluation",
        "HALA_FINANCE_MARKET_DATA_PROFILE_HARDWARE_READY"
    }
};

static const hala_finance_market_data_capability_commitment g_hala_finance_market_data_capability_commitments[] = {
    {
        "unified_ingestion_and_permission_governance",
        "Unified Ingestion And Permission Governance",
        "public_mainline",
        "foundation_frozen",
        "market_data_access_and_permission_management",
        "market_data_catalog,trading_calendar_service,dataset_access_grant,market_data_access_strategy",
        "formal_object_coverage",
        "runtime.error_model,runtime.diagnostic_tags",
        "foundation_frozen"
    },
    {
        "market_data_directory_compare_and_archive",
        "Market Data Directory Compare And Archive",
        "public_mainline",
        "foundation_frozen",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "market_data_catalog",
        "formal_object_coverage,throughput_and_memory_efficiency",
        "runtime.error_model,array.tensor_sparse_container",
        "foundation_frozen"
    },
    {
        "trading_calendar_workflow_service",
        "Trading Calendar Workflow Service",
        "public_mainline",
        "foundation_frozen",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "trading_calendar_service",
        "formal_object_coverage,public_workflow_service_coverage",
        "runtime.error_model,scheduler.simd_gpu_dispatch",
        "foundation_frozen"
    },
    {
        "yield_curve_panel_warehouse_traceability",
        "Yield Curve Panel Warehouse Traceability",
        "public_mainline",
        "foundation_frozen",
        "pricing_and_calibration_experiments",
        "yield_curve_panel_warehouse",
        "pricing_correctness_and_numerical_stability,risk_consistency",
        "runtime.error_model,numeric.special_function_core,optim.autodiff",
        "foundation_frozen"
    },
    {
        "factor_library_and_exposure_report",
        "Factor Library And Exposure Report",
        "public_mainline",
        "foundation_frozen",
        "sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "factor_library,factor_exposure_report",
        "formal_object_coverage,risk_consistency",
        "runtime.error_model,array.tensor_sparse_container",
        "foundation_frozen"
    },
    {
        "missing_value_repair",
        "Missing Value Repair",
        "internal_validation",
        "foundation_frozen",
        "sequence_cleaning_and_feature_construction",
        "factor_library,factor_exposure_report",
        "throughput_and_memory_efficiency",
        "runtime.error_model,scheduler.simd_gpu_dispatch",
        "first_usable_capability"
    },
    {
        "outlier_clipping",
        "Outlier Clipping",
        "internal_validation",
        "foundation_frozen",
        "sequence_cleaning_and_feature_construction",
        "factor_library,factor_exposure_report",
        "throughput_and_memory_efficiency",
        "runtime.error_model,scheduler.simd_gpu_dispatch",
        "first_usable_capability"
    },
    {
        "corporate_action_adjustment",
        "Corporate Action Adjustment",
        "internal_validation",
        "foundation_frozen",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "market_data_catalog,yield_curve_panel_warehouse,factor_exposure_report",
        "risk_consistency",
        "runtime.error_model,runtime.diagnostic_tags",
        "cross_module_coordination"
    },
    {
        "volatility_surface_interpolation",
        "Volatility Surface Interpolation",
        "internal_validation",
        "foundation_frozen",
        "pricing_and_calibration_experiments",
        "yield_curve_panel_warehouse",
        "pricing_correctness_and_numerical_stability,throughput_and_memory_efficiency",
        "runtime.error_model,numeric.special_function_core,scheduler.simd_gpu_dispatch",
        "performance_closure"
    },
    {
        "yield_curve_fitting",
        "Yield Curve Fitting",
        "internal_validation",
        "foundation_frozen",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse",
        "pricing_correctness_and_numerical_stability,risk_consistency",
        "runtime.error_model,optim.autodiff",
        "cross_module_coordination"
    }
};

static const hala_finance_market_data_coordination_contract g_hala_finance_market_data_coordination_contracts[] = {
    {
        "access_permission_workflow_contract",
        "market_data_access_and_permission_management",
        "primary_workflow",
        "catalog, calendar, and access registry are the frozen source objects for intake and permission governance",
        "directory asset, calendar schedules, access grants, and access strategies are the only public entrypoints promised in the foundation stage",
        "market_data_catalog,trading_calendar_service,dataset_access_grant,market_data_access_strategy",
        "foundation_frozen",
        "HALA_FINANCE_MARKET_DATA_COORDINATION_ACCESS_READY"
    },
    {
        "sequence_feature_workflow_contract",
        "sequence_cleaning_and_feature_construction",
        "downstream_workflow",
        "permissioned tick-to-feature and factor workflows consume the frozen catalog and calendar surfaces",
        "factor library and exposure report names are frozen and cannot be renamed during integration",
        "market_data_catalog,trading_calendar_service,factor_library,factor_exposure_report",
        "foundation_frozen",
        "HALA_FINANCE_MARKET_DATA_COORDINATION_FEATURE_READY"
    },
    {
        "pricing_calibration_workflow_contract",
        "pricing_and_calibration_experiments",
        "downstream_workflow",
        "option research and fixed-income workflows consume the frozen directory, calendar, and panel-warehouse surfaces",
        "yield curve panel warehouse diagnostics and lineage remain traceable across pricing and calibration experiments",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
        "foundation_frozen",
        "HALA_FINANCE_MARKET_DATA_COORDINATION_PRICING_READY"
    },
    {
        "quantlib_reference_contract",
        "QuantLib",
        "external_reference",
        "workflow organization and acceptance sample comparison only",
        "self-owned implementations remain the mainline and the bridge exits once public pricing and calibration samples pass on self-owned code",
        "yield_curve_panel_warehouse,option_research_us_equity_surface,fixed_income_cny_curve_pack",
        "foundation_frozen",
        "HALA_FINANCE_MARKET_DATA_COORDINATION_QUANTLIB_READY"
    },
    {
        "runtime_error_model_contract",
        "runtime.error_model",
        "shared_foundation",
        "ingestion, calendar rolls, panel diagnostics, and factor reports emit the unified diagnostic language",
        "topic-private exception vocabularies and failure categories are not permitted",
        "market_data_catalog,trading_calendar_service,dataset_access_grant,yield_curve_panel_warehouse,factor_library,factor_exposure_report",
        "foundation_frozen",
        "HALA_FINANCE_MARKET_DATA_COORDINATION_RUNTIME_READY"
    }
};

static const hala_finance_market_data_formal_asset_return_path g_hala_finance_market_data_formal_asset_return_paths[] = {
    {
        "market_data_directory_refresh_bundle",
        "market_data_catalog",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "foundation_frozen",
        "json,csv,parquet",
        "HALA_FINANCE_MARKET_DATA_RETURN_DIRECTORY_READY"
    },
    {
        "trading_calendar_schedule_feedback_bundle",
        "trading_calendar_service",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "foundation_frozen",
        "json,csv",
        "HALA_FINANCE_MARKET_DATA_RETURN_CALENDAR_READY"
    },
    {
        "yield_curve_panel_trace_bundle",
        "yield_curve_panel_warehouse",
        "pricing_and_calibration_experiments",
        "foundation_frozen",
        "parquet,arrow,hdf5",
        "HALA_FINANCE_MARKET_DATA_RETURN_CURVE_PANEL_READY"
    },
    {
        "factor_library_trace_bundle",
        "factor_library",
        "sequence_cleaning_and_feature_construction",
        "foundation_frozen",
        "csv,parquet,arrow,hdf5",
        "HALA_FINANCE_MARKET_DATA_RETURN_FACTOR_LIBRARY_READY"
    },
    {
        "factor_exposure_report_trace_bundle",
        "factor_exposure_report",
        "sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "foundation_frozen",
        "json,csv,parquet",
        "HALA_FINANCE_MARKET_DATA_RETURN_FACTOR_REPORT_READY"
    }
};

static const hala_finance_market_data_catalog_entry g_hala_finance_market_data_catalog_entries[] = {
    {
        "historical_equity_1d_bars_cn_a",
        "historical_bars",
        "self_owned_csv_import",
        "research_public",
        "csv,tsv,parquet,arrow",
        "market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a",
        "bars.cn_a.2026q1.v1",
        "market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a/diagnostics",
        "market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a/lineage"
    },
    {
        "futures_tick_trades_cffex_if",
        "tick_trades",
        "vendor_snapshot_gateway",
        "research_restricted",
        "csv,parquet,vendor_snapshot",
        "market_data_directory/catalog_asset/futures_tick_trades_cffex_if",
        "ticks.cffex_if.202603.v1",
        "market_data_directory/catalog_asset/futures_tick_trades_cffex_if/diagnostics",
        "market_data_directory/catalog_asset/futures_tick_trades_cffex_if/lineage"
    },
    {
        "options_l2_order_book_sse50etf",
        "order_book",
        "vendor_snapshot_gateway",
        "desk_restricted",
        "parquet,arrow,vendor_snapshot",
        "market_data_directory/catalog_asset/options_l2_order_book_sse50etf",
        "orderbook.sse50etf.202603.v1",
        "market_data_directory/catalog_asset/options_l2_order_book_sse50etf/diagnostics",
        "market_data_directory/catalog_asset/options_l2_order_book_sse50etf/lineage"
    },
    {
        "macro_indicator_monthly_cn_cpi",
        "macro_indicator",
        "self_owned_tsv_import",
        "research_public",
        "csv,tsv,hdf5",
        "market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi",
        "macro.cn_cpi.2026m02.v1",
        "market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi/diagnostics",
        "market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi/lineage"
    },
    {
        "cny_irs_yield_curve_panel",
        "yield_curve_panel",
        "self_owned_curve_builder",
        "desk_restricted",
        "parquet,arrow,hdf5",
        "fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel",
        "curve.cny_irs.20260320.v3",
        "fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel/diagnostics",
        "fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel/lineage"
    },
    {
        "cn_equity_style_factor_pack",
        "custom_factor",
        "self_owned_factor_pipeline",
        "research_restricted",
        "csv,parquet,arrow,hdf5",
        "factor_research/factor_library/cn_equity_style_factor_pack",
        "factors.cn_style.20260320.v2",
        "factor_research/factor_library/cn_equity_style_factor_pack/diagnostics",
        "factor_research/factor_library/cn_equity_style_factor_pack/lineage"
    }
};

static const hala_finance_market_data_catalog_asset g_hala_finance_market_data_catalog_asset = {
    "market_data_catalog",
    "Market Data Catalog",
    "market_data_directory/catalog_asset",
    "data_kind,provider,permission_scope,formats,latest_version_tag",
    "json,csv,parquet",
    "desktop_shell.workspace,task_scheduler,project_space",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries),
    "HALA_FINANCE_MARKET_DATA_CATALOG_ASSET_READY"
};

static const hala_finance_market_data_directory_archive_manifest g_hala_finance_market_data_directory_archive_manifest = {
    "market_data_directory",
    "market_data_directory",
    "market_data_directory/catalog_asset",
    "data_kind,provider,permission_scope,formats,latest_version_tag",
    "json,csv,parquet",
    "desktop_shell.workspace,task_scheduler,project_space",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries),
    "HALA_FINANCE_MARKET_DATA_DIRECTORY_READY"
};

static const hala_finance_market_data_dataset_access_grant g_hala_finance_market_data_dataset_access_grants[] = {
    {
        "grant_hist_bars_quant_research",
        "historical_equity_1d_bars_cn_a",
        "quant_researcher",
        "research",
        "research_public",
        "market_data_access_and_permission_management",
        "2026-03-01",
        "2026-12-31",
        "desktop_shell.workspace",
        "market_data_directory/dataset_access_grant_registry/grant_hist_bars_quant_research/diagnostics",
        "market_data_directory/dataset_access_grant_registry/grant_hist_bars_quant_research/lineage"
    },
    {
        "grant_macro_quant_research",
        "macro_indicator_monthly_cn_cpi",
        "quant_researcher",
        "research",
        "research_public",
        "market_data_access_and_permission_management",
        "2026-03-01",
        "2026-12-31",
        "desktop_shell.workspace",
        "market_data_directory/dataset_access_grant_registry/grant_macro_quant_research/diagnostics",
        "market_data_directory/dataset_access_grant_registry/grant_macro_quant_research/lineage"
    },
    {
        "grant_tick_feature_quant_research",
        "futures_tick_trades_cffex_if",
        "quant_researcher",
        "feature_engineering",
        "research_restricted",
        "sequence_cleaning_and_feature_construction",
        "2026-03-16",
        "2026-12-31",
        "project_space",
        "market_data_directory/dataset_access_grant_registry/grant_tick_feature_quant_research/diagnostics",
        "market_data_directory/dataset_access_grant_registry/grant_tick_feature_quant_research/lineage"
    },
    {
        "grant_order_book_derivatives_engineer",
        "options_l2_order_book_sse50etf",
        "financial_engineering_algorithm_engineer",
        "pricing_research",
        "desk_restricted",
        "pricing_and_calibration_experiments",
        "2026-03-16",
        "2026-12-31",
        "project_space",
        "market_data_directory/dataset_access_grant_registry/grant_order_book_derivatives_engineer/diagnostics",
        "market_data_directory/dataset_access_grant_registry/grant_order_book_derivatives_engineer/lineage"
    },
    {
        "grant_curve_panel_rates_engineer",
        "cny_irs_yield_curve_panel",
        "financial_engineering_algorithm_engineer",
        "curve_calibration",
        "desk_restricted",
        "pricing_and_calibration_experiments",
        "2026-03-16",
        "2026-12-31",
        "project_space",
        "market_data_directory/dataset_access_grant_registry/grant_curve_panel_rates_engineer/diagnostics",
        "market_data_directory/dataset_access_grant_registry/grant_curve_panel_rates_engineer/lineage"
    },
    {
        "grant_factor_pack_quant_research",
        "cn_equity_style_factor_pack",
        "quant_researcher",
        "factor_research",
        "research_restricted",
        "sequence_cleaning_and_feature_construction",
        "2026-03-16",
        "2026-12-31",
        "desktop_shell.workspace",
        "market_data_directory/dataset_access_grant_registry/grant_factor_pack_quant_research/diagnostics",
        "market_data_directory/dataset_access_grant_registry/grant_factor_pack_quant_research/lineage"
    }
};

static const hala_finance_market_data_dataset_access_registry g_hala_finance_market_data_dataset_access_registry = {
    "dataset_access_grant",
    "market_data_directory/dataset_access_grant_registry",
    "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
    "historical_equity_1d_bars_cn_a,futures_tick_trades_cffex_if,options_l2_order_book_sse50etf,macro_indicator_monthly_cn_cpi,cny_irs_yield_curve_panel,cn_equity_style_factor_pack",
    "",
    "quant_researcher,financial_engineering_algorithm_engineer",
    "research_public,research_restricted,desk_restricted",
    "market_data_directory/dataset_access_grant_registry/audit_log",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries),
    2U,
    3U,
    1.0,
    "HALA_FINANCE_MARKET_DATA_PERMISSION_GOVERNANCE_READY"
};

static const hala_finance_market_data_directory_refresh_bundle g_hala_finance_market_data_directory_refresh_bundle = {
    "market_data_directory_refresh_bundle",
    "market_data_directory/market_data_directory_refresh_bundle",
    &g_hala_finance_market_data_formal_asset_return_paths[0],
    &g_hala_finance_market_data_catalog_asset,
    &g_hala_finance_market_data_directory_archive_manifest,
    &g_hala_finance_market_data_dataset_access_registry,
    "historical_equity_1d_bars_cn_a,futures_tick_trades_cffex_if,options_l2_order_book_sse50etf,macro_indicator_monthly_cn_cpi,cny_irs_yield_curve_panel,cn_equity_style_factor_pack",
    "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
    "desktop_shell.workspace,task_scheduler,project_space",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries),
    3U,
    3U,
    HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION_VALUE,
    HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE,
    "HALA_FINANCE_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_READY"
};

static const hala_finance_market_data_access_strategy_registry g_hala_finance_market_data_access_strategy_registry = {
    "market_data_access_strategy",
    "market_data_directory/access_strategy_registry",
    g_hala_finance_market_data_access_strategy_contracts,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_access_strategy_contracts),
    "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
    "quant_researcher,financial_engineering_algorithm_engineer",
    "cn_trading_calendar_core",
    "dataset_access_grant",
    1.0,
    "market_data_directory/access_strategy_registry/audit",
    "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_READY"
};

static const hala_finance_market_data_calendar_session g_hala_finance_market_data_calendar_sessions[] = {
    { "2026-03-16", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-17", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-18", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-19", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-20", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-23", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-24", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-25", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-26", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" },
    { "2026-03-27", "09:30:00", "15:00:00", "regular", "15:30:00", "Asia/Shanghai" }
};

static const hala_finance_market_data_trading_calendar_service g_hala_finance_market_data_trading_calendar_service = {
    "cn_trading_calendar_core",
    "SSE/SZSE",
    "Asia/Shanghai",
    "market_data_directory/trading_calendar_service",
    "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions),
    "HALA_FINANCE_MARKET_DATA_CALENDAR_WORKFLOW_BOUND"
};

static const hala_finance_market_data_trading_calendar_workflow_schedule
    g_hala_finance_market_data_trading_calendar_schedule_examples[] = {
        {
            "market_data_access_and_permission_management",
            "2026-03-21",
            "2026-03-23",
            "2026-03-20",
            "2026-03-24",
            "15:30:00",
            "task_scheduler",
            "market_data_catalog,trading_calendar_service,dataset_access_grant",
            "market_data_catalog,dataset_access_grant,market_data_access_strategy",
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY"
        },
        {
            "sequence_cleaning_and_feature_construction",
            "2026-03-20",
            "2026-03-20",
            "2026-03-19",
            "2026-03-23",
            "15:30:00",
            "desktop_shell.workspace",
            "market_data_catalog,trading_calendar_service,factor_library",
            "factor_library,factor_exposure_report",
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY"
        },
        {
            "pricing_and_calibration_experiments",
            "2026-03-22",
            "2026-03-23",
            "2026-03-20",
            "2026-03-24",
            "15:30:00",
            "project_space",
            "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
            "yield_curve_panel_warehouse,factor_exposure_report",
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY"
        }
    };

static const hala_finance_market_data_trading_calendar_schedule_feedback_bundle
    g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle = {
        "trading_calendar_schedule_feedback_bundle",
        "market_data_directory/trading_calendar_service/trading_calendar_schedule_feedback_bundle",
        "2026-03-22",
        "cn_trading_calendar_core",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "market_data_access_and_permission_management,sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
        "",
        1.0,
        "binding_market_data_access_and_permission_management,binding_sequence_cleaning_and_feature_construction,binding_pricing_and_calibration_experiments",
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_trading_calendar_schedule_examples),
        g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(
            g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics
        ),
        HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION_VALUE,
        HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE
    };

static const hala_finance_market_data_yield_curve_panel_version g_hala_finance_market_data_yield_curve_panel_versions[] = {
    {
        "curve.cny_irs.20260318.v1",
        "2026-03-18",
        "curve_batch_20260318_1730",
        "pass_with_warnings",
        "lineage-a91f3c5d",
        "parquet_arrow_dense_panel"
    },
    {
        "curve.cny_irs.20260319.v2",
        "2026-03-19",
        "curve_batch_20260319_1730",
        "pass",
        "lineage-b83c1f04",
        "parquet_arrow_dense_panel"
    },
    {
        "curve.cny_irs.20260320.v3",
        "2026-03-20",
        "curve_batch_20260320_1730",
        "pass",
        "lineage-c62e4ad2",
        "parquet_arrow_dense_panel"
    }
};

static const hala_finance_market_data_yield_curve_panel_warehouse g_hala_finance_market_data_yield_curve_panel_warehouse = {
    "cny_irs_yield_curve_panel_warehouse",
    "irs_zero_curve",
    "CNY",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions),
    "curve.cny_irs.20260320.v3",
    "fixed_income/yield_curve_panel_warehouse/metadata",
    "fixed_income/yield_curve_panel_warehouse/diagnostics",
    "fixed_income/yield_curve_panel_warehouse/lineage",
    "percent",
    "parquet_arrow_hdf5",
    "shape_preserving_linear_in_log_discount"
};

static const double g_hala_finance_market_data_yield_curve_fitting_threshold_bps = 0.5;

static const hala_finance_market_data_yield_curve_fitting_quote g_hala_finance_market_data_yield_curve_fitting_quotes[] = {
    {
        "curve_fit_access_3m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        0.25,
        1.820,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_access_6m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        0.50,
        1.865,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_access_12m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        1.00,
        1.940,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_access_24m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        2.00,
        2.080,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_access_60m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        5.00,
        2.325,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_feature_3m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        0.25,
        1.822,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_feature_6m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        0.50,
        1.867,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_feature_12m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        1.00,
        1.943,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_feature_24m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        2.00,
        2.083,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_feature_60m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        5.00,
        2.328,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_pricing_3m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        0.25,
        1.819,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_pricing_6m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        0.50,
        1.864,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_pricing_12m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        1.00,
        1.939,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_pricing_24m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        2.00,
        2.081,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    },
    {
        "curve_fit_pricing_60m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        5.00,
        2.327,
        "fixed_income/yield_curve_panel_warehouse",
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY"
    }
};

static const hala_finance_market_data_yield_curve_fitting_query g_hala_finance_market_data_yield_curve_fitting_query_sample[] = {
    { "curve_fit_query_3m", 0.25 },
    { "curve_fit_query_9m", 0.75 },
    { "curve_fit_query_18m", 1.50 },
    { "curve_fit_query_42m", 3.50 },
    { "curve_fit_query_60m", 5.00 }
};

static const hala_finance_market_data_yield_curve_fitted_row g_hala_finance_market_data_yield_curve_fitted_reference[] = {
    {
        "curve_fit_query_3m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        0.25,
        1.820000000000,
        0.995460335568,
        0.25,
        0.25,
        "exact_match",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_3m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        0.25,
        1.822000000000,
        0.995455358279,
        0.25,
        0.25,
        "exact_match",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_3m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        0.25,
        1.819000000000,
        0.995462824222,
        0.25,
        0.25,
        "exact_match",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_9m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        0.75,
        1.915000000000,
        0.985740148685,
        0.50,
        1.00,
        "log_discount_linear",
        0.366666666667,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_9m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        0.75,
        1.917666666667,
        0.985720434079,
        0.50,
        1.00,
        "log_discount_linear",
        0.366666666667,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_9m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        0.75,
        1.914000000000,
        0.985747541764,
        0.50,
        1.00,
        "log_discount_linear",
        0.366666666667,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_18m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        1.50,
        2.033333333333,
        0.969960432067,
        1.00,
        2.00,
        "log_discount_linear",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_18m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        1.50,
        2.036333333333,
        0.969916784830,
        1.00,
        2.00,
        "log_discount_linear",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_18m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        1.50,
        2.033666666667,
        0.969955582277,
        1.00,
        2.00,
        "log_discount_linear",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_42m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        3.50,
        2.255000000000,
        0.924109230038,
        2.00,
        5.00,
        "log_discount_linear",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_42m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        3.50,
        2.258000000000,
        0.924012203663,
        2.00,
        5.00,
        "log_discount_linear",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_42m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        3.50,
        2.256714285714,
        0.924053785148,
        2.00,
        5.00,
        "log_discount_linear",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_60m",
        "market_data_access_and_permission_management",
        "curve.cny_irs.20260320.v3",
        5.00,
        2.325000000000,
        0.890252632317,
        5.00,
        5.00,
        "exact_match",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_60m",
        "sequence_cleaning_and_feature_construction",
        "curve.cny_irs.20260320.v3",
        5.00,
        2.328000000000,
        0.890119104437,
        5.00,
        5.00,
        "exact_match",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    },
    {
        "curve_fit_query_60m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        5.00,
        2.327000000000,
        0.890163611505,
        5.00,
        5.00,
        "exact_match",
        0.300000000000,
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
    }
};

static hala_finance_market_data_yield_curve_fitted_row g_hala_finance_market_data_yield_curve_fitted_sample[
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_reference)
];
static hala_finance_market_data_yield_curve_fitting_summary g_hala_finance_market_data_yield_curve_fitting_summary;
static int g_hala_finance_market_data_yield_curve_fitted_sample_ready = 0;

static const hala_finance_market_data_factor_definition g_hala_finance_market_data_factor_definitions[] = {
    {
        "value_book_to_price",
        "Book To Price",
        "value",
        "daily",
        "quant_researcher",
        "factor_research/factor_library/value_book_to_price/methodology",
        "factor_research/factor_library/value_book_to_price/metadata",
        "factor_research/exposure_reports/latest"
    },
    {
        "quality_return_on_equity",
        "Return On Equity",
        "quality",
        "daily",
        "quant_researcher",
        "factor_research/factor_library/quality_return_on_equity/methodology",
        "factor_research/factor_library/quality_return_on_equity/metadata",
        "factor_research/exposure_reports/latest"
    },
    {
        "low_volatility_63d",
        "Low Volatility 63d",
        "low_volatility",
        "daily",
        "quant_researcher",
        "factor_research/factor_library/low_volatility_63d/methodology",
        "factor_research/factor_library/low_volatility_63d/metadata",
        "factor_research/exposure_reports/latest"
    },
    {
        "liquidity_turnover_21d",
        "Turnover 21d",
        "liquidity",
        "daily",
        "quant_researcher",
        "factor_research/factor_library/liquidity_turnover_21d/methodology",
        "factor_research/factor_library/liquidity_turnover_21d/metadata",
        "factor_research/exposure_reports/latest"
    }
};

static const hala_finance_market_data_factor_library_asset g_hala_finance_market_data_factor_library_asset = {
    "factor_library",
    "Factor Library",
    "cn_equity_style_factor_pack",
    "factor_research/factor_library",
    "sequence_cleaning_and_feature_construction,pricing_and_calibration_experiments",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_definitions),
    "HALA_FINANCE_FACTOR_LIBRARY_OBJECT_FROZEN"
};

static const hala_finance_market_data_factor_exposure g_hala_finance_market_data_factor_exposures[] = {
    { "value_book_to_price", 0.84, 0.91, "stable" },
    { "quality_return_on_equity", 0.37, 0.44, "stable" },
    { "low_volatility_63d", -0.29, 0.35, "stable" },
    { "liquidity_turnover_21d", 0.18, 0.27, "watch" }
};

static const hala_finance_market_data_exposure_report g_hala_finance_market_data_exposure_report = {
    "factor_exposure.cn_a.large_cap.2026-03-20",
    "cn_equity_style_factor_pack",
    "cn_a_large_cap",
    "2026-03-20",
    "hala.factor.exposure.v1",
    "factor_research/exposure_reports/latest/diagnostics",
    "factor_research/exposure_reports/latest/lineage",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_exposures),
    0.84
};

static hala_finance_market_data_workflow_session_asset_bundle
    g_hala_finance_market_data_workflow_session_asset_bundle;

static const hala_finance_market_data_missing_value_repair_policy g_hala_finance_market_data_missing_value_repair_policies[] = {
    {
        "last_price",
        "forward_fill_same_session",
        "backward_fill_same_session_then_global_mean",
        "global_mean",
        "session_and_instrument",
        "HALA_FINANCE_MARKET_DATA_REPAIR_LAST_PRICE_POLICY_READY"
    },
    {
        "spread_bps",
        "forward_fill_same_session",
        "backward_fill_same_session_then_global_mean",
        "global_mean",
        "session_and_instrument",
        "HALA_FINANCE_MARKET_DATA_REPAIR_SPREAD_POLICY_READY"
    },
    {
        "volume_ratio_5m",
        "forward_fill_same_session",
        "backward_fill_same_session_then_global_mean",
        "global_mean",
        "session_and_instrument",
        "HALA_FINANCE_MARKET_DATA_REPAIR_VOLUME_POLICY_READY"
    },
    {
        "microprice_bias",
        "forward_fill_same_session",
        "backward_fill_same_session_then_global_mean",
        "global_mean",
        "session_and_instrument",
        "HALA_FINANCE_MARKET_DATA_REPAIR_MICROPRICE_POLICY_READY"
    }
};

static const hala_finance_market_data_permissioned_tick_feature_row
    g_hala_finance_market_data_permissioned_tick_feature_sample[] = {
        {
            "tick_feature_cn_a_20260319_093000",
            "2026-03-19",
            "09:30:00",
            "600000.SH",
            "research_restricted",
            HALA_FINANCE_MARKET_DATA_TICK_FEATURE_LAST_PRICE_MISSING |
                HALA_FINANCE_MARKET_DATA_TICK_FEATURE_VOLUME_RATIO_MISSING,
            0.0,
            7.2,
            0.0,
            -0.03
        },
        {
            "tick_feature_cn_a_20260319_093500",
            "2026-03-19",
            "09:35:00",
            "600000.SH",
            "research_restricted",
            HALA_FINANCE_MARKET_DATA_TICK_FEATURE_SPREAD_BPS_MISSING |
                HALA_FINANCE_MARKET_DATA_TICK_FEATURE_MICROPRICE_BIAS_MISSING,
            101.24,
            0.0,
            1.08,
            0.0
        },
        {
            "tick_feature_cn_a_20260319_094000",
            "2026-03-19",
            "09:40:00",
            "600000.SH",
            "research_restricted",
            0U,
            101.31,
            6.8,
            1.12,
            0.04
        },
        {
            "tick_feature_cn_a_20260319_094500",
            "2026-03-19",
            "09:45:00",
            "600000.SH",
            "research_restricted",
            HALA_FINANCE_MARKET_DATA_TICK_FEATURE_LAST_PRICE_MISSING,
            0.0,
            6.5,
            1.05,
            0.02
        },
        {
            "tick_feature_cn_a_20260320_093000",
            "2026-03-20",
            "09:30:00",
            "600000.SH",
            "research_restricted",
            HALA_FINANCE_MARKET_DATA_TICK_FEATURE_VOLUME_RATIO_MISSING |
                HALA_FINANCE_MARKET_DATA_TICK_FEATURE_MICROPRICE_BIAS_MISSING,
            101.52,
            6.4,
            0.0,
            0.0
        },
        {
            "tick_feature_cn_a_20260320_093500",
            "2026-03-20",
            "09:35:00",
            "600000.SH",
            "research_restricted",
            HALA_FINANCE_MARKET_DATA_TICK_FEATURE_SPREAD_BPS_MISSING,
            101.48,
            0.0,
            0.94,
            -0.01
        },
        {
            "tick_feature_cn_a_20260320_094000",
            "2026-03-20",
            "09:40:00",
            "600000.SH",
            "research_restricted",
            HALA_FINANCE_MARKET_DATA_TICK_FEATURE_LAST_PRICE_MISSING,
            0.0,
            6.1,
            0.97,
            0.03
        },
        {
            "tick_feature_cn_a_20260320_094500",
            "2026-03-20",
            "09:45:00",
            "600000.SH",
            "research_restricted",
            0U,
            101.63,
            6.0,
            1.03,
            0.01
        },
        {
            "tick_feature_cn_a_20260323_093000",
            "2026-03-23",
            "09:30:00",
            "600000.SH",
            "research_restricted",
            HALA_FINANCE_MARKET_DATA_TICK_FEATURE_LAST_PRICE_MISSING |
                HALA_FINANCE_MARKET_DATA_TICK_FEATURE_SPREAD_BPS_MISSING |
                HALA_FINANCE_MARKET_DATA_TICK_FEATURE_VOLUME_RATIO_MISSING |
                HALA_FINANCE_MARKET_DATA_TICK_FEATURE_MICROPRICE_BIAS_MISSING,
            0.0,
            0.0,
            0.0,
            0.0
        }
    };

static hala_finance_market_data_permissioned_tick_feature_row
    g_hala_finance_market_data_missing_value_repair_sample[
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_permissioned_tick_feature_sample)
    ];
static hala_finance_market_data_missing_value_repair_summary g_hala_finance_market_data_missing_value_repair_summary;
static int g_hala_finance_market_data_missing_value_repair_sample_ready = 0;

static const hala_finance_market_data_outlier_clipping_policy g_hala_finance_market_data_outlier_clipping_policies[] = {
    {
        "last_price",
        "median_absolute_deviation",
        "winsorize_to_lower_bound",
        "winsorize_to_upper_bound",
        6.0,
        0.5,
        "HALA_FINANCE_MARKET_DATA_OUTLIER_LAST_PRICE_POLICY_READY"
    },
    {
        "spread_bps",
        "median_absolute_deviation",
        "winsorize_to_lower_bound",
        "winsorize_to_upper_bound",
        6.0,
        0.25,
        "HALA_FINANCE_MARKET_DATA_OUTLIER_SPREAD_POLICY_READY"
    },
    {
        "volume_ratio_5m",
        "median_absolute_deviation",
        "winsorize_to_lower_bound",
        "winsorize_to_upper_bound",
        6.0,
        0.05,
        "HALA_FINANCE_MARKET_DATA_OUTLIER_VOLUME_POLICY_READY"
    },
    {
        "microprice_bias",
        "median_absolute_deviation",
        "winsorize_to_lower_bound",
        "winsorize_to_upper_bound",
        6.0,
        0.02,
        "HALA_FINANCE_MARKET_DATA_OUTLIER_MICROPRICE_POLICY_READY"
    }
};

static hala_finance_market_data_permissioned_tick_feature_row
    g_hala_finance_market_data_outlier_clipping_input_sample[
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_permissioned_tick_feature_sample)
    ];
static hala_finance_market_data_permissioned_tick_feature_row
    g_hala_finance_market_data_outlier_clipping_sample[
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_permissioned_tick_feature_sample)
    ];
static hala_finance_market_data_outlier_clipping_summary g_hala_finance_market_data_outlier_clipping_summary;
static int g_hala_finance_market_data_outlier_clipping_sample_ready = 0;

static const hala_finance_market_data_corporate_action_event g_hala_finance_market_data_corporate_action_events[] = {
    {
        "event_split_600000sh_20260318",
        "600000.SH",
        "2026-03-18",
        "split",
        2.0,
        1.0,
        0.0,
        "CNY",
        "2026-03-17",
        25.80,
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_SPLIT_READY"
    },
    {
        "event_cash_dividend_600000sh_20260320",
        "600000.SH",
        "2026-03-20",
        "cash_dividend",
        1.0,
        1.0,
        0.32,
        "CNY",
        "2026-03-19",
        12.80,
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_DIVIDEND_READY"
    }
};

static const hala_finance_market_data_corporate_action_price_row g_hala_finance_market_data_corporate_action_price_sample[] = {
    { "corp_action_600000sh_20260316", "2026-03-16", "600000.SH", 25.30, 1200000.0 },
    { "corp_action_600000sh_20260317", "2026-03-17", "600000.SH", 25.80, 1180000.0 },
    { "corp_action_600000sh_20260318", "2026-03-18", "600000.SH", 12.72, 2410000.0 },
    { "corp_action_600000sh_20260319", "2026-03-19", "600000.SH", 12.80, 2480000.0 },
    { "corp_action_600000sh_20260320", "2026-03-20", "600000.SH", 12.48, 2520000.0 },
    { "corp_action_600000sh_20260323", "2026-03-23", "600000.SH", 12.66, 2395000.0 }
};

static const hala_finance_market_data_corporate_action_adjusted_row
    g_hala_finance_market_data_corporate_action_adjusted_reference[] = {
        {
            "corp_action_600000sh_20260316",
            "2026-03-16",
            "600000.SH",
            25.30,
            12.33375,
            1200000.0,
            2400000.0,
            0.4875,
            2.0,
            2U
        },
        {
            "corp_action_600000sh_20260317",
            "2026-03-17",
            "600000.SH",
            25.80,
            12.5775,
            1180000.0,
            2360000.0,
            0.4875,
            2.0,
            2U
        },
        {
            "corp_action_600000sh_20260318",
            "2026-03-18",
            "600000.SH",
            12.72,
            12.402,
            2410000.0,
            2410000.0,
            0.975,
            1.0,
            1U
        },
        {
            "corp_action_600000sh_20260319",
            "2026-03-19",
            "600000.SH",
            12.80,
            12.48,
            2480000.0,
            2480000.0,
            0.975,
            1.0,
            1U
        },
        {
            "corp_action_600000sh_20260320",
            "2026-03-20",
            "600000.SH",
            12.48,
            12.48,
            2520000.0,
            2520000.0,
            1.0,
            1.0,
            0U
        },
        {
            "corp_action_600000sh_20260323",
            "2026-03-23",
            "600000.SH",
            12.66,
            12.66,
            2395000.0,
            2395000.0,
            1.0,
            1.0,
            0U
        }
    };

static hala_finance_market_data_corporate_action_adjusted_row
    g_hala_finance_market_data_corporate_action_adjusted_sample[
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_price_sample)
    ];
static hala_finance_market_data_corporate_action_adjustment_summary
    g_hala_finance_market_data_corporate_action_adjustment_summary;
static int g_hala_finance_market_data_corporate_action_adjusted_sample_ready = 0;

static const hala_finance_market_data_volatility_surface_node g_hala_finance_market_data_volatility_surface_nodes[] = {
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        0.25,
        0.90,
        0.220,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        0.25,
        1.00,
        0.210,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        0.25,
        1.10,
        0.200,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        0.50,
        0.90,
        0.230,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        0.50,
        1.00,
        0.220,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        0.50,
        1.10,
        0.210,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        1.00,
        0.90,
        0.250,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        1.00,
        1.00,
        0.240,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    },
    {
        "cn_a_share_call_surface_20260320",
        "2026-03-20",
        "600000.SH",
        1.00,
        1.10,
        0.230,
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY"
    }
};

static const hala_finance_market_data_volatility_surface_query g_hala_finance_market_data_volatility_surface_query_sample[] = {
    {
        "surface_query_exact_atm_half_year",
        "cn_a_share_call_surface_20260320",
        0.50,
        1.00
    },
    {
        "surface_query_linear_moneyness_mid",
        "cn_a_share_call_surface_20260320",
        0.50,
        0.95
    },
    {
        "surface_query_linear_tenor_atm",
        "cn_a_share_call_surface_20260320",
        0.75,
        1.00
    },
    {
        "surface_query_bilinear_left_skew",
        "cn_a_share_call_surface_20260320",
        0.75,
        0.95
    },
    {
        "surface_query_bilinear_right_wing",
        "cn_a_share_call_surface_20260320",
        0.375,
        1.05
    }
};

static const hala_finance_market_data_volatility_surface_interpolated_row
    g_hala_finance_market_data_volatility_surface_interpolated_reference[] = {
        {
            "surface_query_exact_atm_half_year",
            "cn_a_share_call_surface_20260320",
            0.50,
            1.00,
            0.220,
            0.50,
            0.50,
            1.00,
            1.00,
            "exact_match",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY"
        },
        {
            "surface_query_linear_moneyness_mid",
            "cn_a_share_call_surface_20260320",
            0.50,
            0.95,
            0.225,
            0.50,
            0.50,
            0.90,
            1.00,
            "linear_moneyness",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY"
        },
        {
            "surface_query_linear_tenor_atm",
            "cn_a_share_call_surface_20260320",
            0.75,
            1.00,
            0.230,
            0.50,
            1.00,
            1.00,
            1.00,
            "linear_tenor",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY"
        },
        {
            "surface_query_bilinear_left_skew",
            "cn_a_share_call_surface_20260320",
            0.75,
            0.95,
            0.235,
            0.50,
            1.00,
            0.90,
            1.00,
            "bilinear",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY"
        },
        {
            "surface_query_bilinear_right_wing",
            "cn_a_share_call_surface_20260320",
            0.375,
            1.05,
            0.210,
            0.25,
            0.50,
            1.00,
            1.10,
            "bilinear",
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY"
        }
    };

static hala_finance_market_data_volatility_surface_interpolated_row
    g_hala_finance_market_data_volatility_surface_interpolated_sample[
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_query_sample)
    ];
static hala_finance_market_data_volatility_surface_interpolation_summary
    g_hala_finance_market_data_volatility_surface_interpolation_summary;
static int g_hala_finance_market_data_volatility_surface_interpolated_sample_ready = 0;

static const hala_finance_market_data_monte_carlo_pricing_task_ticket
    g_hala_finance_market_data_monte_carlo_pricing_task_ticket = {
        "mc_pricing_cn_a_call_9m_atm_20260320",
        "pricing_and_calibration_experiments",
        "option_research_us_equity_surface",
        "600000.SH",
        "curve_fit_query_9m",
        "pricing_and_calibration_experiments",
        "curve.cny_irs.20260320.v3",
        "factor_exposure.cn_a.large_cap.2026-03-20",
        "cn_a_share_call_surface_20260320",
        "surface_query_linear_tenor_atm",
        "call",
        "european",
        "2026-03-20",
        0.75,
        100.0,
        100.0,
        1.914000000000,
        0.230000000000,
        8192U,
        48U,
        1,
        0xD20260320ULL,
        0.95,
        "public_samples/option_research_us_equity_surface,fixed_income/yield_curve_panel_warehouse,factor_research/exposure_reports/latest,internal_samples/volatility_surface_interpolation_benchmark",
        "pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm",
        "pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm/diagnostics",
        "pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm/lineage",
        "HALA_FINANCE_MARKET_DATA_MC_TASK_TICKET_READY"
    };
static hala_finance_market_data_greeks_result_row g_hala_finance_market_data_greeks_result_rows[5];
static hala_finance_market_data_greeks_result_warehouse g_hala_finance_market_data_greeks_result_warehouse;
static hala_finance_market_data_monte_carlo_pricing_summary g_hala_finance_market_data_monte_carlo_pricing_summary;
static int g_hala_finance_market_data_monte_carlo_pricing_ready = 0;

static const hala_finance_market_data_promotion_rule g_hala_finance_market_data_promotion_rules[] = {
    {
        "missing_value_repair_evaluation_lane",
        "Missing Value Repair",
        "internal_validation",
        "public_mainline",
        "first_usable_capability",
        "permissioned_tick_to_feature_pipeline",
        "throughput_and_memory_efficiency",
        "promote after the self-developed repair path passes the permissioned tick-to-feature workflow without bridge-only shortcuts",
        "internal_samples/missing_value_repair_evaluation/diagnostics"
    },
    {
        "outlier_clipping_evaluation_lane",
        "Outlier Clipping",
        "internal_validation",
        "public_mainline",
        "first_usable_capability",
        "permissioned_tick_to_feature_pipeline",
        "throughput_and_memory_efficiency",
        "promote after the self-developed clipping path remains within the rows-per-second and bytes-per-row gates",
        "internal_samples/outlier_clipping_evaluation/diagnostics"
    },
    {
        "corporate_action_adjustment_benchmark_lane",
        "Corporate Action Adjustment",
        "internal_validation",
        "public_mainline",
        "cross_module_coordination",
        "corporate_action_adjustment_benchmark",
        "risk_consistency",
        "promote after the adjustment chain is benchmarkable, diagnosable, and consistent across market-data, feature, and pricing workflows",
        "internal_samples/corporate_action_adjustment_benchmark/diagnostics"
    },
    {
        "volatility_surface_interpolation_benchmark_lane",
        "Volatility Surface Interpolation",
        "internal_validation",
        "public_mainline",
        "performance_closure",
        "volatility_surface_interpolation_benchmark",
        "pricing_correctness_and_numerical_stability",
        "promote after the self-developed surface interpolation path passes the shared benchmark and unified diagnostic language without topic-private failure modes",
        "internal_samples/volatility_surface_interpolation_benchmark/diagnostics"
    },
    {
        "yield_curve_fitting_bridge_evaluation",
        "Yield Curve Fitting",
        "internal_validation",
        "public_mainline",
        "cross_module_coordination",
        "yield_curve_fitting_bridge_validation",
        "risk_consistency",
        "promote after the self-developed curve fitting path is shared by market-data access, feature construction, and pricing workflows",
        "internal_samples/yield_curve_fitting_bridge_validation/diagnostics"
    }
};

static const hala_finance_market_data_promotion_status g_hala_finance_market_data_promotion_statuses[] = {
    {
        "missing_value_repair_evaluation_lane",
        "foundation_frozen",
        "first_usable_capability",
        1,
        "permissioned_tick_to_feature_pipeline",
        "throughput_and_memory_efficiency",
        "promotion rule satisfied; advance missing-value repair into the first usable capability stage",
        "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
    },
    {
        "outlier_clipping_evaluation_lane",
        "foundation_frozen",
        "first_usable_capability",
        1,
        "permissioned_tick_to_feature_pipeline",
        "throughput_and_memory_efficiency",
        "promotion rule satisfied; advance outlier clipping into the first usable capability stage",
        "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
    },
    {
        "corporate_action_adjustment_benchmark_lane",
        "foundation_frozen",
        "cross_module_coordination",
        1,
        "corporate_action_adjustment_benchmark",
        "risk_consistency",
        "promotion rule satisfied; advance corporate action adjustment into cross-module coordination",
        "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
    },
    {
        "volatility_surface_interpolation_benchmark_lane",
        "foundation_frozen",
        "performance_closure",
        1,
        "volatility_surface_interpolation_benchmark",
        "pricing_correctness_and_numerical_stability",
        "promotion rule satisfied; advance volatility surface interpolation into performance closure",
        "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
    },
    {
        "yield_curve_fitting_bridge_evaluation",
        "foundation_frozen",
        "cross_module_coordination",
        1,
        "yield_curve_fitting_bridge_validation",
        "risk_consistency",
        "promotion rule satisfied; advance yield curve fitting into cross-module coordination",
        "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
    }
};

static const hala_finance_market_data_acceptance_case g_hala_finance_market_data_acceptance_cases[] = {
    {
        "option_research_us_equity_surface",
        "Option and derivatives research sample with surface and order book assets",
        "pricing_and_calibration_experiments",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse",
        "pricing_correctness_and_numerical_stability,throughput_and_memory_efficiency",
        "public_samples/option_research_us_equity_surface",
        1
    },
    {
        "fixed_income_cny_curve_pack",
        "Fixed income and yield curve analysis sample for CNY IRS",
        "pricing_and_calibration_experiments",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
        "pricing_correctness_and_numerical_stability,risk_consistency",
        "public_samples/fixed_income_cny_curve_pack",
        1
    },
    {
        "permissioned_tick_to_feature_pipeline",
        "Permission-controlled tick to feature workflow with factor output",
        "sequence_cleaning_and_feature_construction",
        "market_data_catalog,trading_calendar_service,dataset_access_grant,factor_library",
        "throughput_and_memory_efficiency,functional_coverage",
        "public_samples/permissioned_tick_to_feature_pipeline",
        1
    },
    {
        "corporate_action_adjustment_benchmark",
        "Internal benchmark for corporate action adjustment traceability",
        "sequence_cleaning_and_feature_construction",
        "market_data_catalog,trading_calendar_service",
        "pricing_correctness_and_numerical_stability,risk_consistency",
        "internal_samples/corporate_action_adjustment_benchmark",
        0
    },
    {
        "volatility_surface_interpolation_benchmark",
        "Internal benchmark for unified volatility surface interpolation diagnostics",
        "pricing_and_calibration_experiments",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse",
        "pricing_correctness_and_numerical_stability,throughput_and_memory_efficiency",
        "internal_samples/volatility_surface_interpolation_benchmark",
        0
    },
    {
        "yield_curve_fitting_bridge_validation",
        "Internal validation for workflow-coupled yield curve fitting",
        "pricing_and_calibration_experiments",
        "market_data_catalog,trading_calendar_service,yield_curve_panel_warehouse,factor_exposure_report",
        "pricing_correctness_and_numerical_stability,risk_consistency",
        "internal_samples/yield_curve_fitting_bridge_validation",
        0
    }
};

static const hala_finance_market_data_acceptance_suite g_hala_finance_market_data_acceptance_suite = {
    /*
     * The public acceptance suite summarizes throughput and memory as one gate.
     * The dedicated memory budget threshold remains in the full gate catalog
     * for direct lookup and freeze-readiness accounting.
     */
    g_hala_finance_market_data_acceptance_gates,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_gates) - 1U,
    g_hala_finance_market_data_acceptance_cases,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_cases)
};

/*
 * Foundation summaries are frozen alongside the static contract tables so the
 * aggregate contract getter can stay zero-allocation and pointer-stable.
 */
static const hala_finance_market_data_yield_curve_panel_diagnostics_summary
g_hala_finance_market_data_yield_curve_panel_summary = {
    "cny_irs_yield_curve_panel_warehouse",
    "curve.cny_irs.20260320.v3",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions),
    2U,
    1U,
    0U,
    "fixed_income/yield_curve_panel_warehouse/metadata",
    "fixed_income/yield_curve_panel_warehouse/diagnostics",
    "fixed_income/yield_curve_panel_warehouse/lineage"
};

static const hala_finance_market_data_exposure_report_summary
g_hala_finance_market_data_exposure_report_summary = {
    "factor_exposure.cn_a.large_cap.2026-03-20",
    "cn_equity_style_factor_pack",
    "cn_a_large_cap",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_exposures),
    1U,
    0.84,
    "factor_research/exposure_reports/latest/diagnostics",
    "factor_research/exposure_reports/latest/lineage"
};

static const hala_finance_market_data_freeze_readiness_report
g_hala_finance_market_data_freeze_readiness_report = {
    "market_data_foundation_readiness",
    "foundation_readiness/market_data_foundation_readiness",
    HALA_FINANCE_MARKET_DATA_PACKET_ID_VALUE,
    "foundation_frozen",
    "first_usable_capability",
    "ready",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_public_capabilities),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_internal_validation_capabilities),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_objects),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_stage_deliverables),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_cases),
    3U,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_format_contracts),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_performance_profiles),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_integration_targets),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reclaim_points),
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    1.0,
    0U,
    1,
    1,
    "",
    "HALA_FINANCE_MARKET_DATA_FREEZE_READY"
};

static const hala_finance_market_data_first_usable_readiness_report
g_hala_finance_market_data_first_usable_readiness_report = {
    "market_data_first_usable_readiness",
    "first_usable_readiness/market_data_first_usable_readiness",
    HALA_FINANCE_MARKET_DATA_PACKET_ID_VALUE,
    "foundation_frozen",
    "first_usable_capability",
    "ready",
    1,
    1,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_public_capabilities),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_internal_validation_capabilities),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_integration_targets),
    2U,
    2U,
    "",
    "quantlib_reference",
    "",
    "HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READY"
};

static const hala_finance_market_data_diagnostic_context_entry
g_hala_finance_market_data_foundation_frozen_diagnostic_context[] = {
    { "formal_objects", "6" }
};

static const hala_finance_market_data_diagnostic_context_entry
g_hala_finance_market_data_governance_frozen_diagnostic_context[] = {
    { "capability_commitments", "4" },
    { "coordination_contracts", "4" },
    { "formal_asset_return_paths", "5" }
};

static const hala_finance_market_data_diagnostic_context_entry
g_hala_finance_market_data_workflow_service_coverage_diagnostic_context[] = {
    { "covered_workflow_count", "3" },
    { "public_workflow_count", "3" },
    { "coverage_ratio", "1.0" }
};

static const hala_finance_market_data_diagnostic_context_entry
g_hala_finance_market_data_delivery_coverage_diagnostic_context[] = {
    { "function_count", "7" },
    { "performance_count", "5" },
    { "documentation_count", "7" },
    { "template_count", "3" },
    { "public_sample_count", "3" }
};

static const hala_finance_market_data_diagnostic_context_entry
g_hala_finance_market_data_promotion_ready_diagnostic_context[] = {
    { "promotion_rule_count", "5" }
};

static const hala_finance_market_data_diagnostic_record
g_hala_finance_market_data_foundation_packet_diagnostics[] = {
    {
        "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN",
        HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
        "market data object semantics, acceptance samples, and integration interfaces are frozen for the foundation stage",
        g_hala_finance_market_data_foundation_frozen_diagnostic_context,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_foundation_frozen_diagnostic_context)
    },
    {
        "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
        HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
        "capability commitments, cross-topic coordination contracts, and formal asset return paths are frozen for the foundation stage",
        g_hala_finance_market_data_governance_frozen_diagnostic_context,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_governance_frozen_diagnostic_context)
    },
    {
        "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
        HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
        "the trading calendar service is frozen as a real workflow service across all public lanes",
        g_hala_finance_market_data_workflow_service_coverage_diagnostic_context,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_service_coverage_diagnostic_context)
    },
    {
        "HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN",
        HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
        "foundation-stage delivery coverage is frozen across function, performance, diagnostics, documentation, templates, and public samples",
        g_hala_finance_market_data_delivery_coverage_diagnostic_context,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_delivery_coverage_diagnostic_context)
    },
    {
        "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
        HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
        "internal validation lanes remain frozen in the foundation packet, but all promotion rules are satisfied for stage advancement",
        g_hala_finance_market_data_promotion_ready_diagnostic_context,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_ready_diagnostic_context)
    }
};

static const hala_finance_market_data_foundation_packet g_hala_finance_market_data_foundation_packet = {
    HALA_FINANCE_MARKET_DATA_PACKET_ID_VALUE,
    HALA_FINANCE_MARKET_DATA_STAGE_FOUNDATION_FROZEN,
    HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION_VALUE,
    HALA_FINANCE_MARKET_DATA_VERSION_TAG_VALUE,
    "market_data_directory/catalog_asset",
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_public_capabilities),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_internal_validation_capabilities),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_runtime_alignment),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_integration_targets),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reference_profiles),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_format_contracts),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_performance_profiles),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_capability_commitments),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_coordination_contracts),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reclaim_points),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_stage_deliverables),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_bindings),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_objects),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_gates),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_template_assets),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_bridge_plans),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_access_strategy_contracts),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_definitions),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_exposures),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_rules),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_statuses),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_foundation_packet_diagnostics),
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_cases)
};

static const hala_finance_market_data_foundation_contracts g_hala_finance_market_data_foundation_contracts = {
    &g_hala_finance_market_data_foundation_packet,
    "market_data_directory/catalog_asset",
    g_hala_finance_market_data_public_capabilities,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_public_capabilities),
    g_hala_finance_market_data_internal_validation_capabilities,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_internal_validation_capabilities),
    g_hala_finance_market_data_runtime_alignment,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_runtime_alignment),
    g_hala_finance_market_data_integration_targets,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_integration_targets),
    g_hala_finance_market_data_reference_profiles,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reference_profiles),
    &g_hala_finance_market_data_catalog_asset,
    g_hala_finance_market_data_catalog_entries,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries),
    &g_hala_finance_market_data_directory_archive_manifest,
    g_hala_finance_market_data_format_contracts,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_format_contracts),
    g_hala_finance_market_data_performance_profiles,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_performance_profiles),
    g_hala_finance_market_data_capability_commitments,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_capability_commitments),
    g_hala_finance_market_data_coordination_contracts,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_coordination_contracts),
    g_hala_finance_market_data_reclaim_points,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reclaim_points),
    g_hala_finance_market_data_stage_deliverables,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_stage_deliverables),
    g_hala_finance_market_data_workflow_bindings,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_bindings),
    g_hala_finance_market_data_formal_objects,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_objects),
    g_hala_finance_market_data_workflows,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows),
    &g_hala_finance_market_data_acceptance_suite,
    g_hala_finance_market_data_template_assets,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_template_assets),
    g_hala_finance_market_data_bridge_plans,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_bridge_plans),
    g_hala_finance_market_data_formal_asset_return_paths,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths),
    &g_hala_finance_market_data_delivery_coverage,
    &g_hala_finance_market_data_freeze_readiness_report,
    &g_hala_finance_market_data_first_usable_readiness_report,
    &g_hala_finance_market_data_directory_refresh_bundle,
    &g_hala_finance_market_data_dataset_access_registry,
    &g_hala_finance_market_data_access_strategy_registry,
    g_hala_finance_market_data_dataset_access_grants,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants),
    g_hala_finance_market_data_access_strategy_contracts,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_access_strategy_contracts),
    &g_hala_finance_market_data_trading_calendar_service,
    g_hala_finance_market_data_calendar_sessions,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions),
    &g_hala_finance_market_data_trading_calendar_service_coverage,
    &g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle,
    &g_hala_finance_market_data_yield_curve_panel_warehouse,
    g_hala_finance_market_data_yield_curve_panel_versions,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions),
    &g_hala_finance_market_data_yield_curve_panel_summary,
    &g_hala_finance_market_data_factor_library_asset,
    g_hala_finance_market_data_factor_definitions,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_definitions),
    g_hala_finance_market_data_factor_exposures,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_exposures),
    &g_hala_finance_market_data_exposure_report,
    &g_hala_finance_market_data_exposure_report_summary,
    g_hala_finance_market_data_promotion_rules,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_rules),
    g_hala_finance_market_data_promotion_statuses,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_statuses),
    g_hala_finance_market_data_foundation_packet_diagnostics,
    HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_foundation_packet_diagnostics)
};

static const char *hala_finance_market_data_string_at(const char *const *values, size_t count, size_t index)
{
    if (index >= count) {
        return NULL;
    }
    return values[index];
}

static const void *hala_finance_market_data_struct_at(const void *values,
                                                      size_t stride,
                                                      size_t count,
                                                      size_t index)
{
    if (index >= count) {
        return NULL;
    }
    return (const char *)values + (stride * index);
}

enum {
    HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY = 128
};

static void hala_finance_market_data_normalize_token(const char *value,
                                                     char *buffer,
                                                     size_t buffer_capacity)
{
    size_t output_index;
    int previous_was_separator;

    if (buffer == NULL || buffer_capacity == 0U) {
        return;
    }

    buffer[0] = '\0';
    if (value == NULL) {
        return;
    }

    output_index = 0U;
    previous_was_separator = 1;
    while (*value != '\0') {
        unsigned char character = (unsigned char)*value;
        if (isalnum(character) != 0) {
            if ((output_index + 1U) >= buffer_capacity) {
                break;
            }
            buffer[output_index++] = (char)tolower(character);
            previous_was_separator = 0;
        } else if (previous_was_separator == 0) {
            if ((output_index + 1U) >= buffer_capacity) {
                break;
            }
            buffer[output_index++] = '_';
            previous_was_separator = 1;
        }
        ++value;
    }

    if (output_index > 0U && buffer[output_index - 1U] == '_') {
        --output_index;
    }
    buffer[output_index] = '\0';
}

static int hala_finance_market_data_tokens_equal(const char *left, const char *right)
{
    char normalized_left[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];
    char normalized_right[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];

    hala_finance_market_data_normalize_token(left, normalized_left, sizeof(normalized_left));
    hala_finance_market_data_normalize_token(right, normalized_right, sizeof(normalized_right));
    if (normalized_left[0] == '\0' || normalized_right[0] == '\0') {
        return 0;
    }
    return strcmp(normalized_left, normalized_right) == 0;
}

static int hala_finance_market_data_csv_contains_token(const char *csv, const char *token)
{
    const char *cursor;
    char normalized_token[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];
    if (csv == NULL || token == NULL || *token == '\0') {
        return 0;
    }
    hala_finance_market_data_normalize_token(token, normalized_token, sizeof(normalized_token));
    if (normalized_token[0] == '\0') {
        return 0;
    }
    cursor = csv;
    while (*cursor != '\0') {
        const char *end;
        char candidate[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];
        size_t candidate_length;
        while (*cursor == ',' || *cursor == ' ') {
            ++cursor;
        }
        end = cursor;
        while (*end != '\0' && *end != ',') {
            ++end;
        }
        while (end > cursor && end[-1] == ' ') {
            --end;
        }
        candidate_length = (size_t)(end - cursor);
        if (candidate_length >= sizeof(candidate)) {
            candidate_length = sizeof(candidate) - 1U;
        }
        if (candidate_length != 0U) {
            memcpy(candidate, cursor, candidate_length);
            candidate[candidate_length] = '\0';
            if (hala_finance_market_data_tokens_equal(candidate, normalized_token) != 0) {
                return 1;
            }
        }
        if (*end == '\0') {
            break;
        }
        cursor = end + 1;
    }
    return 0;
}

static int hala_finance_market_data_string_matches(const char *candidate, const char *expected)
{
    if (candidate == NULL || expected == NULL) {
        return 0;
    }
    if (strcmp(candidate, expected) == 0) {
            return 1;
        }
    return hala_finance_market_data_tokens_equal(candidate, expected);
}

static const hala_finance_market_data_format_contract *
hala_finance_market_data_format_contract_for_request(
    const hala_finance_market_data_catalog_entry *entry,
    const char *requested_format
)
{
    const char *contract_id;
    const hala_finance_market_data_format_contract *contract;

    if (entry == NULL || requested_format == NULL || *requested_format == '\0') {
        return NULL;
    }

    if (hala_finance_market_data_string_matches(requested_format, "csv") != 0
        || hala_finance_market_data_string_matches(requested_format, "tsv") != 0) {
        contract_id = "csv_tsv_ingestion_contract";
    } else if (hala_finance_market_data_string_matches(requested_format, "vendor_snapshot") != 0) {
        contract_id = "vendor_snapshot_ingestion_contract";
    } else if (hala_finance_market_data_string_matches(requested_format, "parquet") != 0
               || hala_finance_market_data_string_matches(requested_format, "arrow") != 0) {
        contract_id = "parquet_arrow_columnar_contract";
    } else if (hala_finance_market_data_string_matches(requested_format, "hdf5") != 0) {
        contract_id = "hdf5_scenario_cache_contract";
    } else {
        return NULL;
    }

    contract = hala_finance_market_data_format_contract_find(contract_id);
    if (contract == NULL) {
        return NULL;
    }
    if (hala_finance_market_data_csv_contains_token(
            contract->supported_data_kinds_csv,
            entry->data_kind
        ) == 0) {
        return NULL;
    }
    return contract;
}

static void hala_finance_market_data_csv_append_token(char *buffer,
                                                      size_t buffer_capacity,
                                                      const char *token)
{
    size_t used_length;
    size_t token_length;

    if (buffer == NULL || buffer_capacity == 0 || token == NULL || *token == '\0') {
        return;
    }

    used_length = strlen(buffer);
    token_length = strlen(token);

    if (used_length != 0) {
        if ((used_length + 1U) >= buffer_capacity) {
            return;
        }
        buffer[used_length] = ',';
        ++used_length;
        buffer[used_length] = '\0';
    }

    if ((used_length + token_length) >= buffer_capacity) {
        token_length = buffer_capacity - used_length - 1U;
    }
    if (token_length == 0U) {
        return;
    }

    memcpy(buffer + used_length, token, token_length);
    buffer[used_length + token_length] = '\0';
}

static void hala_finance_market_data_csv_collect_tokens(char *buffer,
                                                        size_t buffer_capacity,
                                                        const char *source_csv,
                                                        const char *reference_csv,
                                                        int include_if_reference_contains)
{
    const char *cursor;

    if (buffer == NULL || buffer_capacity == 0U) {
        return;
    }
    buffer[0] = '\0';
    if (source_csv == NULL) {
        return;
    }

    cursor = source_csv;
    while (*cursor != '\0') {
        const char *start;
        const char *end;
        char token[64];
        size_t token_length;
        int reference_contains;

        while (*cursor == ',' || *cursor == ' ') {
            ++cursor;
        }
        start = cursor;
        while (*cursor != '\0' && *cursor != ',') {
            ++cursor;
        }
        end = cursor;
        while (end > start && end[-1] == ' ') {
            --end;
        }

        token_length = (size_t)(end - start);
        if (token_length == 0U) {
            if (*cursor == ',') {
                ++cursor;
            }
            continue;
        }
        if (token_length >= sizeof(token)) {
            token_length = sizeof(token) - 1U;
        }
        memcpy(token, start, token_length);
        token[token_length] = '\0';

        reference_contains = hala_finance_market_data_csv_contains_token(reference_csv, token);
        if ((reference_contains != 0) == (include_if_reference_contains != 0)) {
            hala_finance_market_data_csv_append_token(buffer, buffer_capacity, token);
        }

        if (*cursor == ',') {
            ++cursor;
        }
    }
}

static const char *hala_finance_market_data_workflow_workspace_target(const char *workflow_id)
{
    if (workflow_id == NULL) {
        return NULL;
    }
    if (hala_finance_market_data_string_matches(
            workflow_id,
            "market_data_access_and_permission_management"
        ) != 0) {
        return "task_scheduler";
    }
    if (hala_finance_market_data_string_matches(
            workflow_id,
            "sequence_cleaning_and_feature_construction"
        ) != 0) {
        return "desktop_shell.workspace";
    }
    if (hala_finance_market_data_string_matches(
            workflow_id,
            "pricing_and_calibration_experiments"
        ) != 0) {
        return "project_space";
    }
    return NULL;
}

enum {
    HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT = 4
};

static unsigned int hala_finance_market_data_missing_value_repair_field_mask(size_t field_index)
{
    static const unsigned int masks[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT] = {
        HALA_FINANCE_MARKET_DATA_TICK_FEATURE_LAST_PRICE_MISSING,
        HALA_FINANCE_MARKET_DATA_TICK_FEATURE_SPREAD_BPS_MISSING,
        HALA_FINANCE_MARKET_DATA_TICK_FEATURE_VOLUME_RATIO_MISSING,
        HALA_FINANCE_MARKET_DATA_TICK_FEATURE_MICROPRICE_BIAS_MISSING
    };
    return (field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT) ? masks[field_index] : 0U;
}

static double hala_finance_market_data_missing_value_repair_default_value(size_t field_index)
{
    static const double defaults[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT] = {
        100.0,
        6.0,
        1.0,
        0.0
    };
    return (field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT) ? defaults[field_index] : 0.0;
}

static double hala_finance_market_data_missing_value_repair_field_value(
    const hala_finance_market_data_permissioned_tick_feature_row *row,
    size_t field_index
)
{
    if (row == NULL) {
        return 0.0;
    }
    switch (field_index) {
    case 0:
        return row->last_price;
    case 1:
        return row->spread_bps;
    case 2:
        return row->volume_ratio_5m;
    case 3:
        return row->microprice_bias;
    default:
        return 0.0;
    }
}

static void hala_finance_market_data_missing_value_repair_set_field_value(
    hala_finance_market_data_permissioned_tick_feature_row *row,
    size_t field_index,
    double value
)
{
    if (row == NULL) {
        return;
    }
    switch (field_index) {
    case 0:
        row->last_price = value;
        break;
    case 1:
        row->spread_bps = value;
        break;
    case 2:
        row->volume_ratio_5m = value;
        break;
    case 3:
        row->microprice_bias = value;
        break;
    default:
        return;
    }
    row->missing_mask &= ~hala_finance_market_data_missing_value_repair_field_mask(field_index);
}

static int hala_finance_market_data_missing_value_repair_group_matches(
    const hala_finance_market_data_permissioned_tick_feature_row *left,
    const hala_finance_market_data_permissioned_tick_feature_row *right
)
{
    if (left == NULL || right == NULL) {
        return 0;
    }
    if (left->session_date == NULL || right->session_date == NULL ||
        left->instrument_id == NULL || right->instrument_id == NULL ||
        left->permission_scope == NULL || right->permission_scope == NULL) {
        return 0;
    }
    return strcmp(left->session_date, right->session_date) == 0 &&
           strcmp(left->instrument_id, right->instrument_id) == 0 &&
           strcmp(left->permission_scope, right->permission_scope) == 0;
}

static int hala_finance_market_data_missing_value_repair_find_neighbor(
    const hala_finance_market_data_permissioned_tick_feature_row *rows,
    size_t row_count,
    size_t index,
    size_t field_index,
    int direction,
    double *value_out
)
{
    size_t cursor;
    unsigned int mask;

    if (rows == NULL || value_out == NULL || index >= row_count) {
        return 0;
    }

    mask = hala_finance_market_data_missing_value_repair_field_mask(field_index);
    cursor = index;
    while (1) {
        if (direction < 0) {
            if (cursor == 0U) {
                break;
            }
            --cursor;
        } else {
            ++cursor;
            if (cursor >= row_count) {
                break;
            }
        }

        if (!hala_finance_market_data_missing_value_repair_group_matches(&rows[index], &rows[cursor])) {
            break;
        }

        if ((rows[cursor].missing_mask & mask) == 0U) {
            *value_out = hala_finance_market_data_missing_value_repair_field_value(&rows[cursor], field_index);
            return 1;
        }
    }

    return 0;
}

int hala_finance_market_data_missing_value_repair_rows(
    const hala_finance_market_data_permissioned_tick_feature_row *input_rows,
    size_t row_count,
    hala_finance_market_data_permissioned_tick_feature_row *output_rows,
    hala_finance_market_data_missing_value_repair_summary *summary
)
{
    double sums[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT] = { 0.0, 0.0, 0.0, 0.0 };
    size_t counts[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT] = { 0U, 0U, 0U, 0U };
    double means[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT];
    size_t index;
    size_t field_index;

    if (summary == NULL) {
        return 0;
    }

    summary->lane_id = "missing_value_repair_evaluation_lane";
    summary->acceptance_case_id = "permissioned_tick_to_feature_pipeline";
    summary->sample_asset = "public_samples/permissioned_tick_to_feature_pipeline";
    summary->row_count = row_count;
    summary->field_count = row_count * HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT;
    summary->missing_before_count = 0U;
    summary->repaired_count = 0U;
    summary->unresolved_count = 0U;
    summary->forward_fill_count = 0U;
    summary->backward_fill_count = 0U;
    summary->baseline_fill_count = 0U;
    summary->repaired_ratio = 1.0;
    summary->unresolved_ratio = 0.0;
    summary->primary_strategy = "forward_fill_same_session";
    summary->fallback_strategy = "backward_fill_same_session_then_global_mean";
    summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_EMPTY";

    if (row_count == 0U) {
        return 1;
    }

    if (input_rows == NULL || output_rows == NULL) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_INVALID_ARGUMENT";
        return 0;
    }

    for (index = 0; index < row_count; ++index) {
        output_rows[index] = input_rows[index];
        for (field_index = 0; field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT; ++field_index) {
            unsigned int mask = hala_finance_market_data_missing_value_repair_field_mask(field_index);
            if ((input_rows[index].missing_mask & mask) != 0U) {
                continue;
            }
            sums[field_index] += hala_finance_market_data_missing_value_repair_field_value(&input_rows[index], field_index);
            ++counts[field_index];
        }
    }

    for (field_index = 0; field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT; ++field_index) {
        if (counts[field_index] != 0U) {
            means[field_index] = sums[field_index] / (double)counts[field_index];
        } else {
            means[field_index] = hala_finance_market_data_missing_value_repair_default_value(field_index);
        }
    }

    for (index = 0; index < row_count; ++index) {
        for (field_index = 0; field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT; ++field_index) {
            unsigned int mask = hala_finance_market_data_missing_value_repair_field_mask(field_index);
            double fill_value;
            if ((input_rows[index].missing_mask & mask) == 0U) {
                continue;
            }

            ++summary->missing_before_count;
            if (hala_finance_market_data_missing_value_repair_find_neighbor(
                    input_rows, row_count, index, field_index, -1, &fill_value
                )) {
                ++summary->forward_fill_count;
                ++summary->repaired_count;
                hala_finance_market_data_missing_value_repair_set_field_value(&output_rows[index], field_index, fill_value);
                continue;
            }

            if (hala_finance_market_data_missing_value_repair_find_neighbor(
                    input_rows, row_count, index, field_index, 1, &fill_value
                )) {
                ++summary->backward_fill_count;
                ++summary->repaired_count;
                hala_finance_market_data_missing_value_repair_set_field_value(&output_rows[index], field_index, fill_value);
                continue;
            }

            fill_value = means[field_index];
            ++summary->baseline_fill_count;
            ++summary->repaired_count;
            hala_finance_market_data_missing_value_repair_set_field_value(&output_rows[index], field_index, fill_value);
        }
    }

    if (summary->missing_before_count != 0U) {
        summary->repaired_ratio = (double)summary->repaired_count / (double)summary->missing_before_count;
        summary->unresolved_ratio = (double)summary->unresolved_count / (double)summary->missing_before_count;
    }
    summary->diagnostic_code = (summary->unresolved_count == 0U)
                                   ? "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_READY"
                                   : "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_PARTIAL";

    return 1;
}

static void hala_finance_market_data_missing_value_repair_ensure_sample(void)
{
    if (g_hala_finance_market_data_missing_value_repair_sample_ready != 0) {
        return;
    }

    (void)hala_finance_market_data_missing_value_repair_rows(
        g_hala_finance_market_data_permissioned_tick_feature_sample,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_permissioned_tick_feature_sample),
        g_hala_finance_market_data_missing_value_repair_sample,
        &g_hala_finance_market_data_missing_value_repair_summary
    );
    g_hala_finance_market_data_missing_value_repair_sample_ready = 1;
}

static int hala_finance_market_data_compare_double_values(const void *left, const void *right)
{
    double left_value;
    double right_value;

    left_value = *(const double *)left;
    right_value = *(const double *)right;
    if (left_value < right_value) {
        return -1;
    }
    if (left_value > right_value) {
        return 1;
    }
    return 0;
}

static double hala_finance_market_data_median(double *values, size_t count)
{
    size_t midpoint;

    if (values == NULL || count == 0U) {
        return 0.0;
    }

    qsort(values, count, sizeof(values[0]), hala_finance_market_data_compare_double_values);
    midpoint = count / 2U;
    if ((count % 2U) != 0U) {
        return values[midpoint];
    }
    return (values[midpoint - 1U] + values[midpoint]) * 0.5;
}

static double hala_finance_market_data_outlier_clipping_min_scale(size_t field_index)
{
    static const double minimum_scales[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT] = {
        0.5,
        0.25,
        0.05,
        0.02
    };
    return (field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT) ? minimum_scales[field_index] : 0.0;
}

static int hala_finance_market_data_outlier_clipping_bounds(
    const hala_finance_market_data_permissioned_tick_feature_row *rows,
    size_t row_count,
    size_t field_index,
    double *lower_bound_out,
    double *upper_bound_out
)
{
    unsigned int mask;
    size_t index;
    size_t value_count;
    double *values;
    double *deviations;
    double median;
    double mad;
    double scale;
    double lower_bound;
    double upper_bound;

    if (rows == NULL || lower_bound_out == NULL || upper_bound_out == NULL) {
        return 0;
    }

    mask = hala_finance_market_data_missing_value_repair_field_mask(field_index);
    value_count = 0U;
    for (index = 0; index < row_count; ++index) {
        if ((rows[index].missing_mask & mask) == 0U) {
            ++value_count;
        }
    }

    if (value_count == 0U) {
        return 0;
    }

    values = (double *)hala_alloc(value_count * sizeof(values[0]));
    deviations = (double *)hala_alloc(value_count * sizeof(deviations[0]));
    if (values == NULL || deviations == NULL) {
        hala_free(values);
        hala_free(deviations);
        return 0;
    }

    value_count = 0U;
    for (index = 0; index < row_count; ++index) {
        if ((rows[index].missing_mask & mask) != 0U) {
            continue;
        }
        values[value_count] = hala_finance_market_data_missing_value_repair_field_value(&rows[index], field_index);
        ++value_count;
    }

    median = hala_finance_market_data_median(values, value_count);
    for (index = 0; index < value_count; ++index) {
        deviations[index] = fabs(values[index] - median);
    }
    mad = hala_finance_market_data_median(deviations, value_count);
    scale = 1.4826 * mad;
    if (scale < hala_finance_market_data_outlier_clipping_min_scale(field_index)) {
        scale = hala_finance_market_data_outlier_clipping_min_scale(field_index);
    }

    lower_bound = median - (6.0 * scale);
    upper_bound = median + (6.0 * scale);
    if (field_index != 3U && lower_bound < 0.0) {
        lower_bound = 0.0;
    }

    *lower_bound_out = lower_bound;
    *upper_bound_out = upper_bound;
    hala_free(values);
    hala_free(deviations);
    return 1;
}

int hala_finance_market_data_outlier_clipping_rows(
    const hala_finance_market_data_permissioned_tick_feature_row *input_rows,
    size_t row_count,
    hala_finance_market_data_permissioned_tick_feature_row *output_rows,
    hala_finance_market_data_outlier_clipping_summary *summary
)
{
    double lower_bounds[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT];
    double upper_bounds[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT];
    int bound_available[HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT];
    size_t index;
    size_t field_index;

    if (summary == NULL) {
        return 0;
    }

    summary->lane_id = "outlier_clipping_evaluation_lane";
    summary->acceptance_case_id = "permissioned_tick_to_feature_pipeline";
    summary->sample_asset = "public_samples/permissioned_tick_to_feature_pipeline";
    summary->row_count = row_count;
    summary->field_count = 0U;
    summary->clipped_count = 0U;
    summary->lower_clipped_count = 0U;
    summary->upper_clipped_count = 0U;
    summary->unchanged_count = 0U;
    summary->clipped_ratio = 0.0;
    summary->detector = "median_absolute_deviation";
    summary->fallback_scale_policy = "scaled_mad_with_min_scale_floor";
    summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_EMPTY";

    if (row_count == 0U) {
        return 1;
    }

    if (input_rows == NULL || output_rows == NULL) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_INVALID_ARGUMENT";
        return 0;
    }

    for (field_index = 0; field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT; ++field_index) {
        bound_available[field_index] = hala_finance_market_data_outlier_clipping_bounds(
            input_rows,
            row_count,
            field_index,
            &lower_bounds[field_index],
            &upper_bounds[field_index]
        );
    }

    for (index = 0; index < row_count; ++index) {
        output_rows[index] = input_rows[index];
        for (field_index = 0; field_index < HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT; ++field_index) {
            unsigned int mask;
            double value;
            double clipped_value;

            if (bound_available[field_index] == 0) {
                continue;
            }

            mask = hala_finance_market_data_missing_value_repair_field_mask(field_index);
            if ((input_rows[index].missing_mask & mask) != 0U) {
                continue;
            }

            ++summary->field_count;
            value = hala_finance_market_data_missing_value_repair_field_value(&input_rows[index], field_index);
            clipped_value = value;
            if (value < lower_bounds[field_index]) {
                clipped_value = lower_bounds[field_index];
                ++summary->clipped_count;
                ++summary->lower_clipped_count;
            } else if (value > upper_bounds[field_index]) {
                clipped_value = upper_bounds[field_index];
                ++summary->clipped_count;
                ++summary->upper_clipped_count;
            } else {
                ++summary->unchanged_count;
                continue;
            }

            hala_finance_market_data_missing_value_repair_set_field_value(&output_rows[index], field_index, clipped_value);
        }
    }

    if (summary->field_count == 0U) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_OBSERVATIONS";
        return 1;
    }

    summary->clipped_ratio = (double)summary->clipped_count / (double)summary->field_count;
    summary->diagnostic_code = (summary->clipped_count == 0U)
                                   ? "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_CHANGES"
                                   : "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_READY";
    return 1;
}

static void hala_finance_market_data_outlier_clipping_ensure_sample(void)
{
    if (g_hala_finance_market_data_outlier_clipping_sample_ready != 0) {
        return;
    }

    hala_finance_market_data_missing_value_repair_ensure_sample();
    memcpy(
        g_hala_finance_market_data_outlier_clipping_input_sample,
        g_hala_finance_market_data_missing_value_repair_sample,
        sizeof(g_hala_finance_market_data_outlier_clipping_input_sample)
    );
    g_hala_finance_market_data_outlier_clipping_input_sample[4].last_price = 148.0;
    g_hala_finance_market_data_outlier_clipping_input_sample[5].spread_bps = 28.0;
    g_hala_finance_market_data_outlier_clipping_input_sample[6].volume_ratio_5m = 3.6;
    g_hala_finance_market_data_outlier_clipping_input_sample[8].microprice_bias = -0.72;

    (void)hala_finance_market_data_outlier_clipping_rows(
        g_hala_finance_market_data_outlier_clipping_input_sample,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_outlier_clipping_input_sample),
        g_hala_finance_market_data_outlier_clipping_sample,
        &g_hala_finance_market_data_outlier_clipping_summary
    );
    g_hala_finance_market_data_outlier_clipping_sample_ready = 1;
}

static int hala_finance_market_data_double_within_tolerance(double left, double right, double tolerance)
{
    return fabs(left - right) <= tolerance;
}

static int hala_finance_market_data_corporate_action_event_factors(
    const hala_finance_market_data_corporate_action_event *event,
    double *price_factor_out,
    double *volume_factor_out
)
{
    if (event == NULL || price_factor_out == NULL || volume_factor_out == NULL) {
        return 0;
    }

    if (event->action_type == NULL) {
        return 0;
    }

    if (strcmp(event->action_type, "split") == 0) {
        if (event->ratio_numerator <= 0.0 || event->ratio_denominator <= 0.0) {
            return 0;
        }
        *price_factor_out = event->ratio_denominator / event->ratio_numerator;
        *volume_factor_out = event->ratio_numerator / event->ratio_denominator;
        return 1;
    }

    if (strcmp(event->action_type, "cash_dividend") == 0) {
        if (event->reference_close_price <= event->cash_amount || event->reference_close_price <= 0.0) {
            return 0;
        }
        *price_factor_out = (event->reference_close_price - event->cash_amount) / event->reference_close_price;
        *volume_factor_out = 1.0;
        return 1;
    }

    return 0;
}

int hala_finance_market_data_corporate_action_adjustment_rows(
    const hala_finance_market_data_corporate_action_price_row *input_rows,
    size_t row_count,
    const hala_finance_market_data_corporate_action_event *events,
    size_t event_count,
    hala_finance_market_data_corporate_action_adjusted_row *output_rows,
    hala_finance_market_data_corporate_action_adjustment_summary *summary
)
{
    size_t index;
    size_t event_index;

    if (summary == NULL) {
        return 0;
    }

    summary->lane_id = "corporate_action_adjustment_benchmark_lane";
    summary->acceptance_case_id = "corporate_action_adjustment_benchmark";
    summary->sample_asset = "internal_samples/corporate_action_adjustment_benchmark";
    summary->event_count = event_count;
    summary->raw_row_count = row_count;
    summary->adjusted_row_count = row_count;
    summary->split_event_count = 0U;
    summary->cash_dividend_event_count = 0U;
    summary->rows_with_adjustments = 0U;
    summary->max_applied_event_count = 0U;
    summary->min_cumulative_price_factor = 1.0;
    summary->max_cumulative_price_factor = 1.0;
    summary->min_cumulative_volume_factor = 1.0;
    summary->max_cumulative_volume_factor = 1.0;
    summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_EMPTY";

    if (row_count == 0U) {
        return 1;
    }

    if (input_rows == NULL || output_rows == NULL || (event_count != 0U && events == NULL)) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_INVALID_ARGUMENT";
        return 0;
    }

    for (event_index = 0; event_index < event_count; ++event_index) {
        if (events[event_index].action_type == NULL) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENT_INVALID";
            return 0;
        }
        if (strcmp(events[event_index].action_type, "split") == 0) {
            ++summary->split_event_count;
        } else if (strcmp(events[event_index].action_type, "cash_dividend") == 0) {
            ++summary->cash_dividend_event_count;
        } else {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENT_INVALID";
            return 0;
        }
    }

    for (index = 0; index < row_count; ++index) {
        double cumulative_price_factor;
        double cumulative_volume_factor;
        size_t applied_event_count;

        cumulative_price_factor = 1.0;
        cumulative_volume_factor = 1.0;
        applied_event_count = 0U;

        for (event_index = 0; event_index < event_count; ++event_index) {
            double price_factor;
            double volume_factor;

            if (input_rows[index].instrument_id == NULL || events[event_index].instrument_id == NULL ||
                input_rows[index].session_date == NULL || events[event_index].ex_date == NULL) {
                summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENT_INVALID";
                return 0;
            }

            if (strcmp(input_rows[index].instrument_id, events[event_index].instrument_id) != 0) {
                continue;
            }
            if (strcmp(input_rows[index].session_date, events[event_index].ex_date) >= 0) {
                continue;
            }

            if (!hala_finance_market_data_corporate_action_event_factors(
                    &events[event_index], &price_factor, &volume_factor
                )) {
                summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENT_INVALID";
                return 0;
            }

            cumulative_price_factor *= price_factor;
            cumulative_volume_factor *= volume_factor;
            ++applied_event_count;
        }

        output_rows[index].row_id = input_rows[index].row_id;
        output_rows[index].session_date = input_rows[index].session_date;
        output_rows[index].instrument_id = input_rows[index].instrument_id;
        output_rows[index].raw_close_price = input_rows[index].close_price;
        output_rows[index].adjusted_close_price = input_rows[index].close_price * cumulative_price_factor;
        output_rows[index].raw_volume = input_rows[index].volume;
        output_rows[index].adjusted_volume = input_rows[index].volume * cumulative_volume_factor;
        output_rows[index].cumulative_price_factor = cumulative_price_factor;
        output_rows[index].cumulative_volume_factor = cumulative_volume_factor;
        output_rows[index].applied_event_count = applied_event_count;

        if (applied_event_count != 0U) {
            ++summary->rows_with_adjustments;
        }
        if (applied_event_count > summary->max_applied_event_count) {
            summary->max_applied_event_count = applied_event_count;
        }
        if (cumulative_price_factor < summary->min_cumulative_price_factor) {
            summary->min_cumulative_price_factor = cumulative_price_factor;
        }
        if (cumulative_price_factor > summary->max_cumulative_price_factor) {
            summary->max_cumulative_price_factor = cumulative_price_factor;
        }
        if (cumulative_volume_factor < summary->min_cumulative_volume_factor) {
            summary->min_cumulative_volume_factor = cumulative_volume_factor;
        }
        if (cumulative_volume_factor > summary->max_cumulative_volume_factor) {
            summary->max_cumulative_volume_factor = cumulative_volume_factor;
        }
    }

    summary->diagnostic_code = (summary->rows_with_adjustments == 0U)
                                   ? "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_NO_CHANGES"
                                   : "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_READY";
    return 1;
}

static void hala_finance_market_data_corporate_action_adjustment_ensure_sample(void)
{
    size_t index;

    if (g_hala_finance_market_data_corporate_action_adjusted_sample_ready != 0) {
        return;
    }

    if (!hala_finance_market_data_corporate_action_adjustment_rows(
            g_hala_finance_market_data_corporate_action_price_sample,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_price_sample),
            g_hala_finance_market_data_corporate_action_events,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_events),
            g_hala_finance_market_data_corporate_action_adjusted_sample,
            &g_hala_finance_market_data_corporate_action_adjustment_summary
        )) {
        return;
    }

    for (index = 0U; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_adjusted_reference);
         ++index) {
        const hala_finance_market_data_corporate_action_adjusted_row *actual;
        const hala_finance_market_data_corporate_action_adjusted_row *expected;

        actual = &g_hala_finance_market_data_corporate_action_adjusted_sample[index];
        expected = &g_hala_finance_market_data_corporate_action_adjusted_reference[index];

        if (actual->applied_event_count != expected->applied_event_count ||
            !hala_finance_market_data_double_within_tolerance(
                actual->adjusted_close_price, expected->adjusted_close_price, 1.0e-9
            ) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->adjusted_volume, expected->adjusted_volume, 1.0e-6
            ) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->cumulative_price_factor, expected->cumulative_price_factor, 1.0e-12
            ) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->cumulative_volume_factor, expected->cumulative_volume_factor, 1.0e-12
            )) {
            g_hala_finance_market_data_corporate_action_adjustment_summary.diagnostic_code =
                "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_MISMATCH";
            g_hala_finance_market_data_corporate_action_adjusted_sample_ready = 1;
            return;
        }
    }

    g_hala_finance_market_data_corporate_action_adjustment_summary.diagnostic_code =
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_READY";
    g_hala_finance_market_data_corporate_action_adjusted_sample_ready = 1;
}

static int hala_finance_market_data_double_compare(const void *left, const void *right)
{
    const double left_value = *(const double *)left;
    const double right_value = *(const double *)right;
    if (left_value < right_value) {
        return -1;
    }
    if (left_value > right_value) {
        return 1;
    }
    return 0;
}

static int hala_finance_market_data_volatility_surface_append_unique_double(
    double *values,
    size_t capacity,
    size_t *count,
    double value
)
{
    size_t index;

    if (values == NULL || count == NULL) {
        return 0;
    }

    for (index = 0; index < *count; ++index) {
        if (hala_finance_market_data_double_within_tolerance(values[index], value, 1.0e-12)) {
            return 1;
        }
    }

    if (*count >= capacity) {
        return 0;
    }

    values[*count] = value;
    ++(*count);
    return 1;
}

static int hala_finance_market_data_volatility_surface_axis_bounds(
    const double *values,
    size_t count,
    double target,
    double *lower_out,
    double *upper_out
)
{
    int lower_found = 0;
    int upper_found = 0;
    size_t index;

    if (values == NULL || count == 0U || lower_out == NULL || upper_out == NULL) {
        return 0;
    }

    for (index = 0; index < count; ++index) {
        if (values[index] <= target || hala_finance_market_data_double_within_tolerance(values[index], target, 1.0e-12)) {
            *lower_out = values[index];
            lower_found = 1;
        }
        if (!upper_found &&
            (values[index] >= target || hala_finance_market_data_double_within_tolerance(values[index], target, 1.0e-12))) {
            *upper_out = values[index];
            upper_found = 1;
        }
    }

    return lower_found && upper_found;
}

static const hala_finance_market_data_volatility_surface_node *hala_finance_market_data_volatility_surface_find_node(
    const hala_finance_market_data_volatility_surface_node *input_nodes,
    size_t node_count,
    const char *surface_id,
    double tenor_years,
    double moneyness
)
{
    size_t index;

    if (input_nodes == NULL || surface_id == NULL) {
        return NULL;
    }

    for (index = 0; index < node_count; ++index) {
        if (input_nodes[index].surface_id == NULL) {
            continue;
        }
        if (strcmp(input_nodes[index].surface_id, surface_id) != 0) {
            continue;
        }
        if (!hala_finance_market_data_double_within_tolerance(input_nodes[index].tenor_years, tenor_years, 1.0e-12)) {
            continue;
        }
        if (!hala_finance_market_data_double_within_tolerance(input_nodes[index].moneyness, moneyness, 1.0e-12)) {
            continue;
        }
        return &input_nodes[index];
    }

    return NULL;
}

int hala_finance_market_data_volatility_surface_interpolation(
    const hala_finance_market_data_volatility_surface_node *input_nodes,
    size_t node_count,
    const hala_finance_market_data_volatility_surface_query *queries,
    size_t query_count,
    hala_finance_market_data_volatility_surface_interpolated_row *output_rows,
    hala_finance_market_data_volatility_surface_interpolation_summary *summary
)
{
    const char *surface_id;
    double *tenor_values;
    double *moneyness_values;
    size_t tenor_count;
    size_t moneyness_count;
    size_t node_index;
    size_t query_index;
    int success;

    if (summary == NULL) {
        return 0;
    }

    summary->lane_id = "volatility_surface_interpolation_benchmark_lane";
    summary->acceptance_case_id = "volatility_surface_interpolation_benchmark";
    summary->sample_asset = "internal_samples/volatility_surface_interpolation_benchmark";
    summary->node_count = node_count;
    summary->query_count = query_count;
    summary->tenor_bucket_count = 0U;
    summary->moneyness_bucket_count = 0U;
    summary->exact_match_count = 0U;
    summary->linear_tenor_count = 0U;
    summary->linear_moneyness_count = 0U;
    summary->bilinear_count = 0U;
    summary->min_interpolated_vol = 0.0;
    summary->max_interpolated_vol = 0.0;
    summary->max_abs_error = 0.0;
    summary->max_relative_error = 0.0;
    summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_INVALID_ARGUMENT";

    if ((node_count != 0U && input_nodes == NULL) || (query_count != 0U && queries == NULL) ||
        (query_count != 0U && output_rows == NULL)) {
        return 0;
    }

    if (node_count == 0U) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_EMPTY";
        return 1;
    }

    tenor_values = (double *)hala_alloc(node_count * sizeof(double));
    moneyness_values = (double *)hala_alloc(node_count * sizeof(double));
    if (tenor_values == NULL || moneyness_values == NULL) {
        hala_free(tenor_values);
        hala_free(moneyness_values);
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_ALLOCATION_FAILED";
        return 0;
    }

    surface_id = NULL;
    tenor_count = 0U;
    moneyness_count = 0U;
    success = 0;

    for (node_index = 0U; node_index < node_count; ++node_index) {
        size_t previous_index;

        if (input_nodes[node_index].surface_id == NULL || input_nodes[node_index].asof_date == NULL ||
            input_nodes[node_index].underlying_id == NULL || input_nodes[node_index].diagnostic_code == NULL) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_INVALID";
            goto cleanup;
        }
        if (input_nodes[node_index].implied_vol <= 0.0) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_INVALID";
            goto cleanup;
        }

        if (surface_id == NULL) {
            surface_id = input_nodes[node_index].surface_id;
        } else if (strcmp(surface_id, input_nodes[node_index].surface_id) != 0) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_SURFACE_ID_MISMATCH";
            goto cleanup;
        }

        for (previous_index = 0U; previous_index < node_index; ++previous_index) {
            if (strcmp(input_nodes[previous_index].surface_id, input_nodes[node_index].surface_id) == 0 &&
                hala_finance_market_data_double_within_tolerance(
                    input_nodes[previous_index].tenor_years, input_nodes[node_index].tenor_years, 1.0e-12
                ) &&
                hala_finance_market_data_double_within_tolerance(
                    input_nodes[previous_index].moneyness, input_nodes[node_index].moneyness, 1.0e-12
                )) {
                summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_DUPLICATE_NODE";
                goto cleanup;
            }
        }

        if (!hala_finance_market_data_volatility_surface_append_unique_double(
                tenor_values, node_count, &tenor_count, input_nodes[node_index].tenor_years
            ) ||
            !hala_finance_market_data_volatility_surface_append_unique_double(
                moneyness_values, node_count, &moneyness_count, input_nodes[node_index].moneyness
            )) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_ALLOCATION_FAILED";
            goto cleanup;
        }
    }

    qsort(tenor_values, tenor_count, sizeof(tenor_values[0]), hala_finance_market_data_double_compare);
    qsort(moneyness_values, moneyness_count, sizeof(moneyness_values[0]), hala_finance_market_data_double_compare);

    summary->tenor_bucket_count = tenor_count;
    summary->moneyness_bucket_count = moneyness_count;

    if (query_count == 0U) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_NO_QUERIES";
        success = 1;
        goto cleanup;
    }

    for (query_index = 0U; query_index < query_count; ++query_index) {
        const hala_finance_market_data_volatility_surface_node *lower_left;
        const hala_finance_market_data_volatility_surface_node *lower_right;
        const hala_finance_market_data_volatility_surface_node *upper_left;
        const hala_finance_market_data_volatility_surface_node *upper_right;
        double lower_tenor;
        double upper_tenor;
        double lower_moneyness;
        double upper_moneyness;
        double interpolated_vol;
        const char *interpolation_mode;

        if (queries[query_index].query_id == NULL || queries[query_index].surface_id == NULL) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_QUERY_INVALID";
            goto cleanup;
        }
        if (strcmp(queries[query_index].surface_id, surface_id) != 0) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_SURFACE_ID_MISMATCH";
            goto cleanup;
        }
        if (!hala_finance_market_data_volatility_surface_axis_bounds(
                tenor_values, tenor_count, queries[query_index].tenor_years, &lower_tenor, &upper_tenor
            ) ||
            !hala_finance_market_data_volatility_surface_axis_bounds(
                moneyness_values, moneyness_count, queries[query_index].moneyness, &lower_moneyness, &upper_moneyness
            )) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_QUERY_OUT_OF_DOMAIN";
            goto cleanup;
        }

        lower_left = hala_finance_market_data_volatility_surface_find_node(
            input_nodes, node_count, surface_id, lower_tenor, lower_moneyness
        );
        lower_right = hala_finance_market_data_volatility_surface_find_node(
            input_nodes, node_count, surface_id, lower_tenor, upper_moneyness
        );
        upper_left = hala_finance_market_data_volatility_surface_find_node(
            input_nodes, node_count, surface_id, upper_tenor, lower_moneyness
        );
        upper_right = hala_finance_market_data_volatility_surface_find_node(
            input_nodes, node_count, surface_id, upper_tenor, upper_moneyness
        );
        if (lower_left == NULL || lower_right == NULL || upper_left == NULL || upper_right == NULL) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INCOMPLETE_CELL";
            goto cleanup;
        }

        if (hala_finance_market_data_double_within_tolerance(lower_tenor, upper_tenor, 1.0e-12) &&
            hala_finance_market_data_double_within_tolerance(lower_moneyness, upper_moneyness, 1.0e-12)) {
            interpolated_vol = lower_left->implied_vol;
            interpolation_mode = "exact_match";
            ++summary->exact_match_count;
        } else if (hala_finance_market_data_double_within_tolerance(lower_tenor, upper_tenor, 1.0e-12)) {
            const double weight =
                (queries[query_index].moneyness - lower_moneyness) / (upper_moneyness - lower_moneyness);
            interpolated_vol = lower_left->implied_vol + (weight * (lower_right->implied_vol - lower_left->implied_vol));
            interpolation_mode = "linear_moneyness";
            ++summary->linear_moneyness_count;
        } else if (hala_finance_market_data_double_within_tolerance(lower_moneyness, upper_moneyness, 1.0e-12)) {
            const double weight = (queries[query_index].tenor_years - lower_tenor) / (upper_tenor - lower_tenor);
            interpolated_vol = lower_left->implied_vol + (weight * (upper_left->implied_vol - lower_left->implied_vol));
            interpolation_mode = "linear_tenor";
            ++summary->linear_tenor_count;
        } else {
            const double tenor_weight = (queries[query_index].tenor_years - lower_tenor) / (upper_tenor - lower_tenor);
            const double moneyness_weight =
                (queries[query_index].moneyness - lower_moneyness) / (upper_moneyness - lower_moneyness);
            interpolated_vol =
                ((1.0 - tenor_weight) * (1.0 - moneyness_weight) * lower_left->implied_vol) +
                ((1.0 - tenor_weight) * moneyness_weight * lower_right->implied_vol) +
                (tenor_weight * (1.0 - moneyness_weight) * upper_left->implied_vol) +
                (tenor_weight * moneyness_weight * upper_right->implied_vol);
            interpolation_mode = "bilinear";
            ++summary->bilinear_count;
        }

        if (query_index == 0U || interpolated_vol < summary->min_interpolated_vol) {
            summary->min_interpolated_vol = interpolated_vol;
        }
        if (query_index == 0U || interpolated_vol > summary->max_interpolated_vol) {
            summary->max_interpolated_vol = interpolated_vol;
        }

        output_rows[query_index].query_id = queries[query_index].query_id;
        output_rows[query_index].surface_id = queries[query_index].surface_id;
        output_rows[query_index].tenor_years = queries[query_index].tenor_years;
        output_rows[query_index].moneyness = queries[query_index].moneyness;
        output_rows[query_index].interpolated_vol = interpolated_vol;
        output_rows[query_index].lower_tenor_years = lower_tenor;
        output_rows[query_index].upper_tenor_years = upper_tenor;
        output_rows[query_index].lower_moneyness = lower_moneyness;
        output_rows[query_index].upper_moneyness = upper_moneyness;
        output_rows[query_index].interpolation_mode = interpolation_mode;
        output_rows[query_index].diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY";
    }

    summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY";
    success = 1;

cleanup:
    hala_free(tenor_values);
    hala_free(moneyness_values);
    return success;
}

static void hala_finance_market_data_volatility_surface_interpolation_ensure_sample(void)
{
    size_t index;
    size_t compare_count;
    int benchmark_ready;
    double max_abs_error;
    double max_relative_error;

    if (g_hala_finance_market_data_volatility_surface_interpolated_sample_ready != 0) {
        return;
    }

    if (!hala_finance_market_data_volatility_surface_interpolation(
            g_hala_finance_market_data_volatility_surface_nodes,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_nodes),
            g_hala_finance_market_data_volatility_surface_query_sample,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_query_sample),
            g_hala_finance_market_data_volatility_surface_interpolated_sample,
            &g_hala_finance_market_data_volatility_surface_interpolation_summary
        )) {
        return;
    }

    benchmark_ready =
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_interpolated_sample) ==
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_interpolated_reference);
    max_abs_error = 0.0;
    max_relative_error = 0.0;
    compare_count = HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_interpolated_reference);

    for (index = 0U; index < compare_count; ++index) {
        const hala_finance_market_data_volatility_surface_interpolated_row *actual;
        const hala_finance_market_data_volatility_surface_interpolated_row *expected;
        double abs_error;
        double relative_denominator;
        double relative_error;

        actual = &g_hala_finance_market_data_volatility_surface_interpolated_sample[index];
        expected = &g_hala_finance_market_data_volatility_surface_interpolated_reference[index];
        abs_error = fabs(actual->interpolated_vol - expected->interpolated_vol);
        relative_denominator = fabs(expected->interpolated_vol);
        if (relative_denominator < 1.0e-12) {
            relative_denominator = 1.0e-12;
        }
        relative_error = abs_error / relative_denominator;
        if (abs_error > max_abs_error) {
            max_abs_error = abs_error;
        }
        if (relative_error > max_relative_error) {
            max_relative_error = relative_error;
        }

        if (actual->query_id == NULL || expected->query_id == NULL || actual->surface_id == NULL ||
            expected->surface_id == NULL || actual->interpolation_mode == NULL || expected->interpolation_mode == NULL ||
            strcmp(actual->query_id, expected->query_id) != 0 || strcmp(actual->surface_id, expected->surface_id) != 0 ||
            strcmp(actual->interpolation_mode, expected->interpolation_mode) != 0 ||
            !hala_finance_market_data_double_within_tolerance(actual->tenor_years, expected->tenor_years, 1.0e-12) ||
            !hala_finance_market_data_double_within_tolerance(actual->moneyness, expected->moneyness, 1.0e-12) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->interpolated_vol, expected->interpolated_vol, 1.0e-12
            ) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->lower_tenor_years, expected->lower_tenor_years, 1.0e-12
            ) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->upper_tenor_years, expected->upper_tenor_years, 1.0e-12
            ) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->lower_moneyness, expected->lower_moneyness, 1.0e-12
            ) ||
            !hala_finance_market_data_double_within_tolerance(
                actual->upper_moneyness, expected->upper_moneyness, 1.0e-12
            )) {
            benchmark_ready = 0;
        }
    }

    g_hala_finance_market_data_volatility_surface_interpolation_summary.max_abs_error = max_abs_error;
    g_hala_finance_market_data_volatility_surface_interpolation_summary.max_relative_error = max_relative_error;
    g_hala_finance_market_data_volatility_surface_interpolation_summary.diagnostic_code = benchmark_ready
                                                                                               ? "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_READY"
                                                                                               : "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_MISMATCH";
    g_hala_finance_market_data_volatility_surface_interpolated_sample_ready = 1;
}

const hala_finance_market_data_foundation_packet *hala_finance_market_data_foundation_packet_get(void)
{
    return &g_hala_finance_market_data_foundation_packet;
}

const hala_finance_market_data_acceptance_suite *hala_finance_market_data_acceptance_suite_get(void)
{
    return &g_hala_finance_market_data_acceptance_suite;
}

const hala_finance_market_data_foundation_contracts *hala_finance_market_data_foundation_contracts_get(void)
{
    return &g_hala_finance_market_data_foundation_contracts;
}

const hala_finance_market_data_freeze_readiness_report *hala_finance_market_data_freeze_readiness_report_get(void)
{
    return &g_hala_finance_market_data_freeze_readiness_report;
}

const hala_finance_market_data_first_usable_readiness_report *hala_finance_market_data_first_usable_readiness_report_get(
    void
)
{
    return &g_hala_finance_market_data_first_usable_readiness_report;
}

size_t hala_finance_market_data_foundation_packet_diagnostic_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_foundation_packet_diagnostics);
}

const hala_finance_market_data_diagnostic_record *hala_finance_market_data_foundation_packet_diagnostic_at(
    size_t index
)
{
    return (const hala_finance_market_data_diagnostic_record *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_foundation_packet_diagnostics,
        sizeof(g_hala_finance_market_data_foundation_packet_diagnostics[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_foundation_packet_diagnostics),
        index
    );
}

const hala_finance_market_data_diagnostic_record *hala_finance_market_data_foundation_packet_diagnostic_find(
    const char *diagnostic_code
)
{
    size_t index;

    if (diagnostic_code == NULL) {
        return NULL;
    }

    for (index = 0U; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_foundation_packet_diagnostics);
         ++index) {
        const hala_finance_market_data_diagnostic_record *diagnostic =
            &g_hala_finance_market_data_foundation_packet_diagnostics[index];
        if (strcmp(diagnostic->code, diagnostic_code) == 0) {
            return diagnostic;
        }
    }

    return NULL;
}

size_t hala_finance_market_data_public_capability_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_public_capabilities);
}

const char *hala_finance_market_data_public_capability_at(size_t index)
{
    return hala_finance_market_data_string_at(
        g_hala_finance_market_data_public_capabilities,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_public_capabilities),
        index
    );
}

size_t hala_finance_market_data_internal_validation_capability_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_internal_validation_capabilities);
}

const char *hala_finance_market_data_internal_validation_capability_at(size_t index)
{
    return hala_finance_market_data_string_at(
        g_hala_finance_market_data_internal_validation_capabilities,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_internal_validation_capabilities),
        index
    );
}

size_t hala_finance_market_data_runtime_alignment_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_runtime_alignment);
}

const char *hala_finance_market_data_runtime_alignment_at(size_t index)
{
    return hala_finance_market_data_string_at(
        g_hala_finance_market_data_runtime_alignment,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_runtime_alignment),
        index
    );
}

size_t hala_finance_market_data_integration_target_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_integration_targets);
}

const char *hala_finance_market_data_integration_target_at(size_t index)
{
    return hala_finance_market_data_string_at(
        g_hala_finance_market_data_integration_targets,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_integration_targets),
        index
    );
}

size_t hala_finance_market_data_reference_profile_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reference_profiles);
}

const char *hala_finance_market_data_reference_profile_at(size_t index)
{
    return hala_finance_market_data_string_at(
        g_hala_finance_market_data_reference_profiles,
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reference_profiles),
        index
    );
}

size_t hala_finance_market_data_reclaim_point_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reclaim_points);
}

const hala_finance_market_data_foundation_reclaim_point *hala_finance_market_data_reclaim_point_at(size_t index)
{
    return (const hala_finance_market_data_foundation_reclaim_point *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_reclaim_points,
        sizeof(g_hala_finance_market_data_reclaim_points[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reclaim_points),
        index
    );
}

const hala_finance_market_data_foundation_reclaim_point *hala_finance_market_data_reclaim_point_find(
    const char *reclaim_id
)
{
    size_t index;
    if (reclaim_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_reclaim_points); ++index) {
        if (strcmp(g_hala_finance_market_data_reclaim_points[index].reclaim_id, reclaim_id) == 0) {
            return &g_hala_finance_market_data_reclaim_points[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_stage_deliverable_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_stage_deliverables);
}

const hala_finance_market_data_stage_deliverable *hala_finance_market_data_stage_deliverable_at(size_t index)
{
    return (const hala_finance_market_data_stage_deliverable *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_stage_deliverables,
        sizeof(g_hala_finance_market_data_stage_deliverables[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_stage_deliverables),
        index
    );
}

const hala_finance_market_data_stage_deliverable *hala_finance_market_data_stage_deliverable_find(
    const char *deliverable_id
)
{
    size_t index;
    if (deliverable_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_stage_deliverables); ++index) {
        if (strcmp(g_hala_finance_market_data_stage_deliverables[index].deliverable_id, deliverable_id) == 0) {
            return &g_hala_finance_market_data_stage_deliverables[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_workflow_binding_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_bindings);
}

const hala_finance_market_data_workflow_binding *hala_finance_market_data_workflow_binding_at(size_t index)
{
    return (const hala_finance_market_data_workflow_binding *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_workflow_bindings,
        sizeof(g_hala_finance_market_data_workflow_bindings[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_bindings),
        index
    );
}

const hala_finance_market_data_workflow_binding *hala_finance_market_data_workflow_binding_find(const char *binding_id)
{
    size_t index;
    if (binding_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_bindings); ++index) {
        if (strcmp(g_hala_finance_market_data_workflow_bindings[index].binding_id, binding_id) == 0) {
            return &g_hala_finance_market_data_workflow_bindings[index];
        }
    }
    return NULL;
}

const hala_finance_market_data_workflow_binding *hala_finance_market_data_workflow_binding_for_workflow(
    const char *workflow_id
)
{
    size_t index;
    if (workflow_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_bindings); ++index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_workflow_bindings[index].workflow_id,
                workflow_id
            ) != 0) {
            return &g_hala_finance_market_data_workflow_bindings[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_workflow_access_profile_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_access_profiles);
}

const hala_finance_market_data_workflow_access_profile *hala_finance_market_data_workflow_access_profile_at(
    size_t index
)
{
    return (const hala_finance_market_data_workflow_access_profile *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_workflow_access_profiles,
        sizeof(g_hala_finance_market_data_workflow_access_profiles[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_access_profiles),
        index
    );
}

const hala_finance_market_data_workflow_access_profile *hala_finance_market_data_workflow_access_profile_find(
    const char *workflow_id,
    const char *role_id
)
{
    size_t index;
    if (workflow_id == NULL || role_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflow_access_profiles);
         ++index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_workflow_access_profiles[index].workflow_id,
                workflow_id
            ) == 0) {
            continue;
        }
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_workflow_access_profiles[index].role_id,
                role_id
            ) == 0) {
            continue;
        }
        return &g_hala_finance_market_data_workflow_access_profiles[index];
    }
    return NULL;
}

const hala_finance_market_data_delivery_coverage *hala_finance_market_data_delivery_coverage_get(void)
{
    return &g_hala_finance_market_data_delivery_coverage;
}

size_t hala_finance_market_data_format_contract_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_format_contracts);
}

const hala_finance_market_data_format_contract *hala_finance_market_data_format_contract_at(size_t index)
{
    return (const hala_finance_market_data_format_contract *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_format_contracts,
        sizeof(g_hala_finance_market_data_format_contracts[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_format_contracts),
        index
    );
}

const hala_finance_market_data_format_contract *hala_finance_market_data_format_contract_find(const char *format_id)
{
    size_t index;
    if (format_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_format_contracts); ++index) {
        if (strcmp(g_hala_finance_market_data_format_contracts[index].format_id, format_id) == 0) {
            return &g_hala_finance_market_data_format_contracts[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_performance_profile_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_performance_profiles);
}

const hala_finance_market_data_performance_profile *hala_finance_market_data_performance_profile_at(size_t index)
{
    return (const hala_finance_market_data_performance_profile *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_performance_profiles,
        sizeof(g_hala_finance_market_data_performance_profiles[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_performance_profiles),
        index
    );
}

const hala_finance_market_data_performance_profile *hala_finance_market_data_performance_profile_find(
    const char *profile_id
)
{
    size_t index;
    if (profile_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_performance_profiles); ++index) {
        if (strcmp(g_hala_finance_market_data_performance_profiles[index].profile_id, profile_id) == 0) {
            return &g_hala_finance_market_data_performance_profiles[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_capability_commitment_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_capability_commitments);
}

const hala_finance_market_data_capability_commitment *hala_finance_market_data_capability_commitment_at(size_t index)
{
    return (const hala_finance_market_data_capability_commitment *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_capability_commitments,
        sizeof(g_hala_finance_market_data_capability_commitments[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_capability_commitments),
        index
    );
}

const hala_finance_market_data_capability_commitment *hala_finance_market_data_capability_commitment_find(
    const char *capability_id
)
{
    size_t index;
    if (capability_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_capability_commitments);
         ++index) {
        if (strcmp(g_hala_finance_market_data_capability_commitments[index].capability_id, capability_id) == 0) {
            return &g_hala_finance_market_data_capability_commitments[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_coordination_contract_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_coordination_contracts);
}

const hala_finance_market_data_coordination_contract *hala_finance_market_data_coordination_contract_at(size_t index)
{
    return (const hala_finance_market_data_coordination_contract *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_coordination_contracts,
        sizeof(g_hala_finance_market_data_coordination_contracts[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_coordination_contracts),
        index
    );
}

const hala_finance_market_data_coordination_contract *hala_finance_market_data_coordination_contract_find(
    const char *contract_id
)
{
    size_t index;
    if (contract_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_coordination_contracts);
         ++index) {
        if (strcmp(g_hala_finance_market_data_coordination_contracts[index].contract_id, contract_id) == 0) {
            return &g_hala_finance_market_data_coordination_contracts[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_formal_object_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_objects);
}

const hala_finance_market_data_formal_object *hala_finance_market_data_formal_object_at(size_t index)
{
    return (const hala_finance_market_data_formal_object *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_formal_objects,
        sizeof(g_hala_finance_market_data_formal_objects[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_objects),
        index
    );
}

const hala_finance_market_data_formal_object *hala_finance_market_data_formal_object_find(const char *object_id)
{
    size_t index;
    if (object_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_objects); ++index) {
        if (strcmp(g_hala_finance_market_data_formal_objects[index].object_id, object_id) == 0) {
            return &g_hala_finance_market_data_formal_objects[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_workflow_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows);
}

const hala_finance_market_data_workflow_contract *hala_finance_market_data_workflow_at(size_t index)
{
    return (const hala_finance_market_data_workflow_contract *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_workflows,
        sizeof(g_hala_finance_market_data_workflows[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows),
        index
    );
}

const hala_finance_market_data_workflow_contract *hala_finance_market_data_workflow_find(const char *workflow_id)
{
    size_t index;
    if (workflow_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows); ++index) {
        if (hala_finance_market_data_string_matches(g_hala_finance_market_data_workflows[index].workflow_id, workflow_id) != 0) {
            return &g_hala_finance_market_data_workflows[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_acceptance_gate_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_gates);
}

const hala_finance_market_data_acceptance_gate *hala_finance_market_data_acceptance_gate_at(size_t index)
{
    return (const hala_finance_market_data_acceptance_gate *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_acceptance_gates,
        sizeof(g_hala_finance_market_data_acceptance_gates[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_gates),
        index
    );
}

const hala_finance_market_data_acceptance_gate *hala_finance_market_data_acceptance_gate_find(const char *gate_id)
{
    size_t index;
    if (gate_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_gates); ++index) {
        if (strcmp(g_hala_finance_market_data_acceptance_gates[index].gate_id, gate_id) == 0) {
            return &g_hala_finance_market_data_acceptance_gates[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_template_asset_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_template_assets);
}

const hala_finance_market_data_template_asset *hala_finance_market_data_template_asset_at(size_t index)
{
    return (const hala_finance_market_data_template_asset *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_template_assets,
        sizeof(g_hala_finance_market_data_template_assets[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_template_assets),
        index
    );
}

const hala_finance_market_data_template_asset *hala_finance_market_data_template_asset_find(const char *template_id)
{
    size_t index;
    if (template_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_template_assets); ++index) {
        if (strcmp(g_hala_finance_market_data_template_assets[index].template_id, template_id) == 0) {
            return &g_hala_finance_market_data_template_assets[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_bridge_plan_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_bridge_plans);
}

const hala_finance_market_data_bridge_plan *hala_finance_market_data_bridge_plan_at(size_t index)
{
    return (const hala_finance_market_data_bridge_plan *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_bridge_plans,
        sizeof(g_hala_finance_market_data_bridge_plans[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_bridge_plans),
        index
    );
}

const hala_finance_market_data_bridge_plan *hala_finance_market_data_bridge_plan_find(const char *bridge_id)
{
    size_t index;
    if (bridge_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_bridge_plans); ++index) {
        if (strcmp(g_hala_finance_market_data_bridge_plans[index].bridge_id, bridge_id) == 0) {
            return &g_hala_finance_market_data_bridge_plans[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_formal_asset_return_path_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths);
}

const hala_finance_market_data_formal_asset_return_path *hala_finance_market_data_formal_asset_return_path_at(
    size_t index
)
{
    return (const hala_finance_market_data_formal_asset_return_path *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_formal_asset_return_paths,
        sizeof(g_hala_finance_market_data_formal_asset_return_paths[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths),
        index
    );
}

const hala_finance_market_data_formal_asset_return_path *hala_finance_market_data_formal_asset_return_path_find(
    const char *asset_id
)
{
    size_t index;
    if (asset_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths);
         ++index) {
        if (strcmp(g_hala_finance_market_data_formal_asset_return_paths[index].asset_id, asset_id) == 0) {
            return &g_hala_finance_market_data_formal_asset_return_paths[index];
        }
    }
    return NULL;
}

const hala_finance_market_data_catalog_asset *hala_finance_market_data_catalog_asset_get(void)
{
    return &g_hala_finance_market_data_catalog_asset;
}

size_t hala_finance_market_data_catalog_entry_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_at(size_t index)
{
    return (const hala_finance_market_data_catalog_entry *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_catalog_entries,
        sizeof(g_hala_finance_market_data_catalog_entries[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries),
        index
    );
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_find(const char *entry_id)
{
    size_t index;
    if (entry_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries); ++index) {
        if (strcmp(g_hala_finance_market_data_catalog_entries[index].entry_id, entry_id) == 0) {
            return &g_hala_finance_market_data_catalog_entries[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_catalog_entries_for_data_kind_count(const char *data_kind)
{
    size_t index;
    size_t count;

    if (data_kind == NULL) {
        return 0U;
    }

    count = 0U;
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries); ++index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_catalog_entries[index].data_kind,
                data_kind
            ) != 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_data_kind_at(
    const char *data_kind,
    size_t index
)
{
    size_t source_index;
    size_t matched_index;

    if (data_kind == NULL) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0; source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
         ++source_index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_catalog_entries[source_index].data_kind,
                data_kind
            ) == 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_catalog_entries[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

size_t hala_finance_market_data_catalog_entries_for_format_count(const char *format_name)
{
    size_t index;
    size_t count;

    if (format_name == NULL) {
        return 0U;
    }

    count = 0U;
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries); ++index) {
        if (hala_finance_market_data_csv_contains_token(
                g_hala_finance_market_data_catalog_entries[index].formats_csv,
                format_name
            ) != 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_format_at(
    const char *format_name,
    size_t index
)
{
    size_t source_index;
    size_t matched_index;

    if (format_name == NULL) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0; source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
         ++source_index) {
        if (hala_finance_market_data_csv_contains_token(
                g_hala_finance_market_data_catalog_entries[source_index].formats_csv,
                format_name
            ) == 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_catalog_entries[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

size_t hala_finance_market_data_catalog_entries_for_permission_count(const char *permission_scope)
{
    size_t index;
    size_t count;

    if (permission_scope == NULL) {
        return 0U;
    }

    count = 0U;
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries); ++index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_catalog_entries[index].permission_scope,
                permission_scope
            ) != 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_permission_at(
    const char *permission_scope,
    size_t index
)
{
    size_t source_index;
    size_t matched_index;

    if (permission_scope == NULL) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0; source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
         ++source_index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_catalog_entries[source_index].permission_scope,
                permission_scope
            ) == 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_catalog_entries[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

size_t hala_finance_market_data_catalog_entries_for_workflow_count(const char *workflow_id)
{
    const hala_finance_market_data_workflow_binding *binding;
    size_t source_index;
    size_t count;

    binding = hala_finance_market_data_workflow_binding_for_workflow(workflow_id);
    if (binding == NULL) {
        return 0U;
    }

    count = 0U;
    for (source_index = 0; source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
         ++source_index) {
        if (hala_finance_market_data_csv_contains_token(
                binding->required_permission_scopes_csv,
                g_hala_finance_market_data_catalog_entries[source_index].permission_scope
            ) != 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_catalog_entry_for_workflow_at(
    const char *workflow_id,
    size_t index
)
{
    const hala_finance_market_data_workflow_binding *binding;
    size_t source_index;
    size_t matched_index;

    binding = hala_finance_market_data_workflow_binding_for_workflow(workflow_id);
    if (binding == NULL) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0; source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
         ++source_index) {
        if (hala_finance_market_data_csv_contains_token(
                binding->required_permission_scopes_csv,
                g_hala_finance_market_data_catalog_entries[source_index].permission_scope
            ) == 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_catalog_entries[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

int hala_finance_market_data_catalog_entry_supports_format(const char *entry_id, const char *format_name)
{
    const hala_finance_market_data_catalog_entry *entry = hala_finance_market_data_catalog_find(entry_id);
    if (entry == NULL) {
        return 0;
    }
    return hala_finance_market_data_csv_contains_token(entry->formats_csv, format_name);
}

hala_finance_market_data_catalog_comparison hala_finance_market_data_catalog_compare(
    const char *left_entry_id,
    const char *right_entry_id
)
{
    hala_finance_market_data_catalog_comparison comparison;
    const hala_finance_market_data_catalog_entry *left;
    const hala_finance_market_data_catalog_entry *right;

    memset(&comparison, 0, sizeof(comparison));
    comparison.left_entry_id = left_entry_id;
    comparison.right_entry_id = right_entry_id;
    comparison.diagnostic_code = "HALA_FINANCE_MARKET_DATA_CATALOG_COMPARE_INVALID";

    if (left_entry_id == NULL || right_entry_id == NULL) {
        return comparison;
    }

    left = hala_finance_market_data_catalog_find(left_entry_id);
    right = hala_finance_market_data_catalog_find(right_entry_id);
    if (left == NULL || right == NULL) {
        comparison.diagnostic_code = "HALA_FINANCE_MARKET_DATA_CATALOG_COMPARE_ENTRY_NOT_FOUND";
        return comparison;
    }

    comparison.left_entry_id = left->entry_id;
    comparison.right_entry_id = right->entry_id;
    comparison.same_data_kind = (strcmp(left->data_kind, right->data_kind) == 0);
    comparison.left_permission_scope = left->permission_scope;
    comparison.right_permission_scope = right->permission_scope;
    comparison.left_latest_version_tag = left->latest_version_tag;
    comparison.right_latest_version_tag = right->latest_version_tag;
    hala_finance_market_data_csv_collect_tokens(
        comparison.shared_formats_csv,
        sizeof(comparison.shared_formats_csv),
        left->formats_csv,
        right->formats_csv,
        1
    );
    hala_finance_market_data_csv_collect_tokens(
        comparison.left_only_formats_csv,
        sizeof(comparison.left_only_formats_csv),
        left->formats_csv,
        right->formats_csv,
        0
    );
    hala_finance_market_data_csv_collect_tokens(
        comparison.right_only_formats_csv,
        sizeof(comparison.right_only_formats_csv),
        right->formats_csv,
        left->formats_csv,
        0
    );
    comparison.diagnostic_code = "HALA_FINANCE_MARKET_DATA_CATALOG_COMPARE_READY";
    return comparison;
}

const hala_finance_market_data_directory_archive_manifest *hala_finance_market_data_directory_archive_manifest_get(void)
{
    return &g_hala_finance_market_data_directory_archive_manifest;
}

const hala_finance_market_data_directory_refresh_bundle *hala_finance_market_data_directory_refresh_bundle_get(void)
{
    return &g_hala_finance_market_data_directory_refresh_bundle;
}

size_t hala_finance_market_data_directory_refresh_bundle_refreshed_entry_count(void)
{
    return g_hala_finance_market_data_directory_refresh_bundle.refreshed_entry_count;
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_directory_refresh_bundle_refreshed_entry_at(
    size_t index
)
{
    const hala_finance_market_data_catalog_entry *entry =
        hala_finance_market_data_catalog_entry_at(index);

    if (entry == NULL) {
        return NULL;
    }
    if (hala_finance_market_data_csv_contains_token(
            g_hala_finance_market_data_directory_refresh_bundle.refreshed_entry_ids_csv,
            entry->entry_id
        ) == 0) {
        return NULL;
    }
    return entry;
}

size_t hala_finance_market_data_directory_refresh_bundle_entries_for_workflow_count(const char *workflow_id)
{
    const hala_finance_market_data_workflow_binding *binding;
    size_t index;
    size_t count;

    if (hala_finance_market_data_csv_contains_token(
            g_hala_finance_market_data_directory_refresh_bundle.covered_workflows_csv,
            workflow_id
        ) == 0) {
        return 0U;
    }

    binding = hala_finance_market_data_workflow_binding_for_workflow(workflow_id);
    if (binding == NULL) {
        return 0U;
    }

    count = 0U;
    for (index = 0U; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
         ++index) {
        const hala_finance_market_data_catalog_entry *entry = &g_hala_finance_market_data_catalog_entries[index];
        if (hala_finance_market_data_csv_contains_token(
                g_hala_finance_market_data_directory_refresh_bundle.refreshed_entry_ids_csv,
                entry->entry_id
            ) == 0) {
            continue;
        }
        if (hala_finance_market_data_csv_contains_token(binding->required_permission_scopes_csv, entry->permission_scope)
            == 0) {
            continue;
        }
        ++count;
    }
    return count;
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_directory_refresh_bundle_entry_for_workflow_at(
    const char *workflow_id,
    size_t index
)
{
    const hala_finance_market_data_workflow_binding *binding;
    size_t source_index;
    size_t matched_index;

    if (hala_finance_market_data_csv_contains_token(
            g_hala_finance_market_data_directory_refresh_bundle.covered_workflows_csv,
            workflow_id
        ) == 0) {
        return NULL;
    }

    binding = hala_finance_market_data_workflow_binding_for_workflow(workflow_id);
    if (binding == NULL) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0U;
         source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_catalog_entries);
         ++source_index) {
        const hala_finance_market_data_catalog_entry *entry =
            &g_hala_finance_market_data_catalog_entries[source_index];
        if (hala_finance_market_data_csv_contains_token(
                g_hala_finance_market_data_directory_refresh_bundle.refreshed_entry_ids_csv,
                entry->entry_id
            ) == 0) {
            continue;
        }
        if (hala_finance_market_data_csv_contains_token(binding->required_permission_scopes_csv, entry->permission_scope)
            == 0) {
            continue;
        }
        if (matched_index == index) {
            return entry;
        }
        ++matched_index;
    }
    return NULL;
}

size_t hala_finance_market_data_directory_refresh_bundle_return_paths_for_workflow_count(const char *workflow_id)
{
    size_t index;
    size_t count;

    count = 0U;
    for (index = 0U; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths);
         ++index) {
        if (hala_finance_market_data_csv_contains_token(
                g_hala_finance_market_data_formal_asset_return_paths[index].source_workflows_csv,
                workflow_id
            ) != 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_formal_asset_return_path *
hala_finance_market_data_directory_refresh_bundle_return_path_for_workflow_at(
    const char *workflow_id,
    size_t index
)
{
    size_t source_index;
    size_t matched_index;

    matched_index = 0U;
    for (source_index = 0U;
         source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_formal_asset_return_paths);
         ++source_index) {
        if (hala_finance_market_data_csv_contains_token(
                g_hala_finance_market_data_formal_asset_return_paths[source_index].source_workflows_csv,
                workflow_id
            ) == 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_formal_asset_return_paths[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

const hala_finance_market_data_dataset_access_registry *hala_finance_market_data_dataset_access_registry_get(void)
{
    return &g_hala_finance_market_data_dataset_access_registry;
}

const hala_finance_market_data_access_strategy_registry *hala_finance_market_data_access_strategy_registry_get(void)
{
    return &g_hala_finance_market_data_access_strategy_registry;
}

size_t hala_finance_market_data_dataset_access_grant_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants);
}

const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_at(size_t index)
{
    return (const hala_finance_market_data_dataset_access_grant *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_dataset_access_grants,
        sizeof(g_hala_finance_market_data_dataset_access_grants[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants),
        index
    );
}

const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_find(const char *grant_id)
{
    size_t index;
    if (grant_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants); ++index) {
        if (strcmp(g_hala_finance_market_data_dataset_access_grants[index].grant_id, grant_id) == 0) {
            return &g_hala_finance_market_data_dataset_access_grants[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_dataset_access_grants_for_role_count(const char *role_id)
{
    size_t index;
    size_t count;

    if (role_id == NULL) {
        return 0U;
    }

    count = 0U;
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants); ++index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_dataset_access_grants[index].role_id,
                role_id
            ) != 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_for_role_at(
    const char *role_id,
    size_t index
)
{
    size_t source_index;
    size_t matched_index;

    if (role_id == NULL) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0;
         source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants);
         ++source_index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_dataset_access_grants[source_index].role_id,
                role_id
            ) == 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_dataset_access_grants[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

size_t hala_finance_market_data_dataset_access_grants_for_permission_count(const char *permission_scope)
{
    size_t index;
    size_t count;

    if (permission_scope == NULL) {
        return 0U;
    }

    count = 0U;
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants); ++index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_dataset_access_grants[index].permission_scope,
                permission_scope
            ) != 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_dataset_access_grant *hala_finance_market_data_dataset_access_grant_for_permission_at(
    const char *permission_scope,
    size_t index
)
{
    size_t source_index;
    size_t matched_index;

    if (permission_scope == NULL) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0;
         source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants);
         ++source_index) {
        if (hala_finance_market_data_string_matches(
                g_hala_finance_market_data_dataset_access_grants[source_index].permission_scope,
                permission_scope
            ) == 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_dataset_access_grants[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

size_t hala_finance_market_data_access_strategy_contract_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_access_strategy_contracts);
}

const hala_finance_market_data_access_strategy_contract *hala_finance_market_data_access_strategy_contract_at(size_t index)
{
    return (const hala_finance_market_data_access_strategy_contract *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_access_strategy_contracts,
        sizeof(g_hala_finance_market_data_access_strategy_contracts[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_access_strategy_contracts),
        index
    );
}

const hala_finance_market_data_access_strategy_contract *hala_finance_market_data_access_strategy_contract_find(
    const char *strategy_id
)
{
    size_t index;

    if (strategy_id == NULL) {
        return NULL;
    }

    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_access_strategy_contracts);
         ++index) {
        if (strcmp(g_hala_finance_market_data_access_strategy_contracts[index].strategy_id, strategy_id) == 0) {
            return &g_hala_finance_market_data_access_strategy_contracts[index];
        }
    }

    return NULL;
}

const hala_finance_market_data_access_strategy_contract *hala_finance_market_data_access_strategy_contract_for_workflow_role(
    const char *workflow_id,
    const char *role_id
)
{
    size_t index;

    if (workflow_id == NULL || role_id == NULL) {
        return NULL;
    }

    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_access_strategy_contracts);
         ++index) {
        const hala_finance_market_data_access_strategy_contract *contract =
            &g_hala_finance_market_data_access_strategy_contracts[index];
        if (strcmp(contract->workflow_id, workflow_id) != 0) {
            continue;
        }
        if (strcmp(contract->role_id, role_id) != 0) {
            continue;
        }
        return contract;
    }

    return NULL;
}

hala_finance_market_data_access_decision hala_finance_market_data_request_access(
    const char *entry_id,
    const char *role_id,
    const char *purpose,
    const char *session_date
)
{
    return hala_finance_market_data_request_access_for_format(
        entry_id,
        role_id,
        purpose,
        session_date,
        NULL
    );
}

hala_finance_market_data_access_decision hala_finance_market_data_request_access_for_format(
    const char *entry_id,
    const char *role_id,
    const char *purpose,
    const char *session_date,
    const char *requested_format
)
{
    hala_finance_market_data_access_decision decision;
    size_t index;
    decision.authorized = 0;
    decision.requested_entry_id = entry_id;
    decision.role_id = role_id;
    decision.purpose = purpose;
    decision.session_date = session_date;
    decision.matched_grant_id = NULL;
    decision.permission_scope = NULL;
    decision.workflow_id = NULL;
    decision.requested_format = requested_format;
    decision.format_contract_id = NULL;
    decision.diagnostic_code = "HALA_FINANCE_MARKET_DATA_ACCESS_DENIED";
    if (entry_id == NULL || role_id == NULL || purpose == NULL || session_date == NULL) {
        return decision;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_dataset_access_grants); ++index) {
        const hala_finance_market_data_dataset_access_grant *grant = &g_hala_finance_market_data_dataset_access_grants[index];
        const hala_finance_market_data_catalog_entry *catalog_entry;
        const hala_finance_market_data_format_contract *format_contract = NULL;
        if (hala_finance_market_data_string_matches(grant->entry_id, entry_id) == 0) {
            continue;
        }
        if (hala_finance_market_data_string_matches(grant->role_id, role_id) == 0) {
            continue;
        }
        if (hala_finance_market_data_string_matches(grant->purpose, purpose) == 0) {
            continue;
        }
        if (strcmp(session_date, grant->valid_from) < 0 || strcmp(session_date, grant->valid_until) > 0) {
            continue;
        }
        decision.matched_grant_id = grant->grant_id;
        decision.permission_scope = grant->permission_scope;
        decision.workflow_id = grant->workflow_id;

        catalog_entry = hala_finance_market_data_catalog_find(grant->entry_id);
        if (catalog_entry == NULL) {
            decision.diagnostic_code = "HALA_FINANCE_MARKET_DATA_ACCESS_ENTRY_NOT_FOUND";
            return decision;
        }
        if (requested_format != NULL && *requested_format != '\0') {
            if (hala_finance_market_data_catalog_entry_supports_format(
                    catalog_entry->entry_id,
                    requested_format
                ) == 0) {
                decision.diagnostic_code = "HALA_FINANCE_MARKET_DATA_ACCESS_FORMAT_UNSUPPORTED";
                return decision;
            }
            format_contract = hala_finance_market_data_format_contract_for_request(
                catalog_entry,
                requested_format
            );
            if (format_contract == NULL) {
                decision.diagnostic_code = "HALA_FINANCE_MARKET_DATA_ACCESS_FORMAT_CONTRACT_MISSING";
                return decision;
            }
            decision.format_contract_id = format_contract->format_id;
        }

        decision.authorized = 1;
        decision.diagnostic_code = "HALA_FINANCE_MARKET_DATA_ACCESS_GRANTED";
        return decision;
    }
    return decision;
}

const hala_finance_market_data_trading_calendar_service *hala_finance_market_data_trading_calendar_service_get(void)
{
    return &g_hala_finance_market_data_trading_calendar_service;
}

size_t hala_finance_market_data_trading_calendar_session_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions);
}

const hala_finance_market_data_calendar_session *hala_finance_market_data_trading_calendar_session_at(size_t index)
{
    return (const hala_finance_market_data_calendar_session *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_calendar_sessions,
        sizeof(g_hala_finance_market_data_calendar_sessions[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions),
        index
    );
}

const hala_finance_market_data_calendar_session *hala_finance_market_data_trading_calendar_session_find(const char *session_date)
{
    size_t index;
    if (session_date == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions); ++index) {
        if (strcmp(g_hala_finance_market_data_calendar_sessions[index].session_date, session_date) == 0) {
            return &g_hala_finance_market_data_calendar_sessions[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_trading_calendar_session_span_count(const char *start_date, const char *end_date)
{
    size_t index;
    size_t count;

    if (start_date == NULL || end_date == NULL || strcmp(start_date, end_date) > 0) {
        return 0U;
    }

    count = 0U;
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions); ++index) {
        const char *session_date = g_hala_finance_market_data_calendar_sessions[index].session_date;
        if (strcmp(session_date, start_date) >= 0 && strcmp(session_date, end_date) <= 0) {
            ++count;
        }
    }
    return count;
}

const hala_finance_market_data_calendar_session *hala_finance_market_data_trading_calendar_session_span_at(
    const char *start_date,
    const char *end_date,
    size_t index
)
{
    size_t source_index;
    size_t matched_index;

    if (start_date == NULL || end_date == NULL || strcmp(start_date, end_date) > 0) {
        return NULL;
    }

    matched_index = 0U;
    for (source_index = 0; source_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions);
         ++source_index) {
        const char *session_date = g_hala_finance_market_data_calendar_sessions[source_index].session_date;
        if (strcmp(session_date, start_date) < 0 || strcmp(session_date, end_date) > 0) {
            continue;
        }
        if (matched_index == index) {
            return &g_hala_finance_market_data_calendar_sessions[source_index];
        }
        ++matched_index;
    }
    return NULL;
}

int hala_finance_market_data_trading_calendar_is_session(const char *session_date)
{
    return hala_finance_market_data_trading_calendar_session_find(session_date) != NULL;
}

const char *hala_finance_market_data_trading_calendar_session_on_or_after(const char *session_date)
{
    size_t index;
    if (session_date == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions); ++index) {
        if (strcmp(g_hala_finance_market_data_calendar_sessions[index].session_date, session_date) >= 0) {
            return g_hala_finance_market_data_calendar_sessions[index].session_date;
        }
    }
    return NULL;
}

const char *hala_finance_market_data_trading_calendar_next_session(const char *session_date)
{
    size_t index;
    if (session_date == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions); ++index) {
        if (strcmp(g_hala_finance_market_data_calendar_sessions[index].session_date, session_date) > 0) {
            return g_hala_finance_market_data_calendar_sessions[index].session_date;
        }
    }
    return NULL;
}

const char *hala_finance_market_data_trading_calendar_previous_session(const char *session_date)
{
    size_t index;
    const char *previous = NULL;
    if (session_date == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_calendar_sessions); ++index) {
        if (strcmp(g_hala_finance_market_data_calendar_sessions[index].session_date, session_date) < 0) {
            previous = g_hala_finance_market_data_calendar_sessions[index].session_date;
        } else {
            break;
        }
    }
    return previous;
}

size_t hala_finance_market_data_trading_calendar_schedule_example_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_trading_calendar_schedule_examples);
}

const hala_finance_market_data_trading_calendar_workflow_schedule *hala_finance_market_data_trading_calendar_schedule_example_at(
    size_t index
)
{
    return (const hala_finance_market_data_trading_calendar_workflow_schedule *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_trading_calendar_schedule_examples,
        sizeof(g_hala_finance_market_data_trading_calendar_schedule_examples[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_trading_calendar_schedule_examples),
        index
    );
}

hala_finance_market_data_calendar_roll_window hala_finance_market_data_trading_calendar_roll_window(
    const char *anchor_date
)
{
    hala_finance_market_data_calendar_roll_window window;
    const hala_finance_market_data_calendar_session *session;
    window.anchor_date = anchor_date;
    window.effective_session_date = NULL;
    window.previous_session_date = NULL;
    window.next_session_date = NULL;
    window.settlement_cutoff = NULL;
    window.workflow_bindings_csv = g_hala_finance_market_data_trading_calendar_service.workflow_bindings_csv;
    window.diagnostic_code = NULL;
    if (anchor_date == NULL) {
        return window;
    }
    session = hala_finance_market_data_trading_calendar_session_find(anchor_date);
    if (session == NULL) {
        const char *rolled = hala_finance_market_data_trading_calendar_session_on_or_after(anchor_date);
        session = hala_finance_market_data_trading_calendar_session_find(rolled);
        if (session != NULL) {
            window.diagnostic_code = "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD";
        }
    } else {
        window.diagnostic_code = "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLL_READY";
    }
    if (session == NULL) {
        window.diagnostic_code = "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING";
        return window;
    }
    window.effective_session_date = session->session_date;
    window.previous_session_date = hala_finance_market_data_trading_calendar_previous_session(session->session_date);
    window.next_session_date = hala_finance_market_data_trading_calendar_next_session(session->session_date);
    window.settlement_cutoff = session->settlement_cutoff;
    return window;
}

hala_finance_market_data_trading_calendar_workflow_schedule hala_finance_market_data_trading_calendar_schedule_workflow(
    const char *workflow_id,
    const char *anchor_date
)
{
    hala_finance_market_data_trading_calendar_workflow_schedule schedule;
    hala_finance_market_data_calendar_roll_window roll_window;
    const hala_finance_market_data_workflow_contract *workflow;

    schedule.workflow_id = workflow_id;
    schedule.anchor_date = anchor_date;
    schedule.effective_session_date = NULL;
    schedule.previous_session_date = NULL;
    schedule.next_session_date = NULL;
    schedule.settlement_cutoff = NULL;
    schedule.workspace_target = NULL;
    schedule.required_objects_csv = NULL;
    schedule.outputs_csv = NULL;
    schedule.diagnostic_code = "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_INVALID";

    if (workflow_id == NULL || anchor_date == NULL) {
        return schedule;
    }

    workflow = hala_finance_market_data_workflow_find(workflow_id);
    if (workflow == NULL) {
        schedule.diagnostic_code = "HALA_FINANCE_MARKET_DATA_WORKFLOW_NOT_FOUND";
        return schedule;
    }

    schedule.workflow_id = workflow->workflow_id;

    roll_window = hala_finance_market_data_trading_calendar_roll_window(anchor_date);
    schedule.effective_session_date = roll_window.effective_session_date;
    schedule.previous_session_date = roll_window.previous_session_date;
    schedule.next_session_date = roll_window.next_session_date;
    schedule.settlement_cutoff = roll_window.settlement_cutoff;
    schedule.workspace_target = hala_finance_market_data_workflow_workspace_target(workflow->workflow_id);
    schedule.required_objects_csv = workflow->required_objects_csv;
    schedule.outputs_csv = workflow->outputs_csv;
    if (roll_window.effective_session_date == NULL) {
        schedule.diagnostic_code = "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING";
        return schedule;
    }
    schedule.diagnostic_code = "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY";
    return schedule;
}

size_t hala_finance_market_data_trading_calendar_schedule_all_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_workflows);
}

hala_finance_market_data_trading_calendar_workflow_schedule hala_finance_market_data_trading_calendar_schedule_all_at(
    const char *anchor_date,
    size_t index
)
{
    const hala_finance_market_data_workflow_contract *workflow = hala_finance_market_data_workflow_at(index);
    hala_finance_market_data_trading_calendar_workflow_schedule schedule;

    memset(&schedule, 0, sizeof(schedule));
    schedule.anchor_date = anchor_date;
    schedule.diagnostic_code = "HALA_FINANCE_MARKET_DATA_WORKFLOW_NOT_FOUND";

    if (workflow == NULL) {
        return schedule;
    }
    return hala_finance_market_data_trading_calendar_schedule_workflow(workflow->workflow_id, anchor_date);
}

const hala_finance_market_data_trading_calendar_service_coverage *
hala_finance_market_data_trading_calendar_service_coverage_get(void)
{
    return &g_hala_finance_market_data_trading_calendar_service_coverage;
}

double hala_finance_market_data_public_workflow_service_coverage_ratio(void)
{
    return g_hala_finance_market_data_trading_calendar_service_coverage.coverage_ratio;
}

const hala_finance_market_data_trading_calendar_schedule_feedback_bundle *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_get(void)
{
    return &g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle;
}

size_t hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_count(void)
{
    return g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle.schedule_count;
}

const hala_finance_market_data_trading_calendar_workflow_schedule *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_schedule_at(size_t index)
{
    return hala_finance_market_data_trading_calendar_schedule_example_at(index);
}

size_t hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(
        g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics
    );
}

const hala_finance_market_data_diagnostic_record *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_at(size_t index)
{
    return (const hala_finance_market_data_diagnostic_record *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics,
        sizeof(g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(
            g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics
        ),
        index
    );
}

const hala_finance_market_data_diagnostic_record *
hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostic_find(
    const char *diagnostic_code
)
{
    size_t index;
    if (diagnostic_code == NULL) {
        return NULL;
    }
    for (index = 0;
         index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(
             g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics
         );
         ++index) {
        if (strcmp(
                g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics[index].code,
                diagnostic_code
            ) == 0) {
            return &g_hala_finance_market_data_trading_calendar_schedule_feedback_bundle_diagnostics[index];
        }
    }
    return NULL;
}

const hala_finance_market_data_yield_curve_panel_warehouse *hala_finance_market_data_yield_curve_panel_warehouse_get(void)
{
    return &g_hala_finance_market_data_yield_curve_panel_warehouse;
}

size_t hala_finance_market_data_yield_curve_panel_version_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions);
}

const hala_finance_market_data_yield_curve_panel_version *hala_finance_market_data_yield_curve_panel_version_at(size_t index)
{
    return (const hala_finance_market_data_yield_curve_panel_version *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_yield_curve_panel_versions,
        sizeof(g_hala_finance_market_data_yield_curve_panel_versions[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions),
        index
    );
}

const hala_finance_market_data_yield_curve_panel_version *hala_finance_market_data_yield_curve_panel_version_find(
    const char *version_id
)
{
    size_t index;
    if (version_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions); ++index) {
        if (strcmp(g_hala_finance_market_data_yield_curve_panel_versions[index].version_id, version_id) == 0) {
            return &g_hala_finance_market_data_yield_curve_panel_versions[index];
        }
    }
    return NULL;
}

const hala_finance_market_data_yield_curve_panel_version *hala_finance_market_data_yield_curve_panel_version_on_or_before(
    const char *asof_date
)
{
    const hala_finance_market_data_yield_curve_panel_version *matched;
    size_t index;

    if (asof_date == NULL) {
        return NULL;
    }

    matched = NULL;
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_panel_versions); ++index) {
        const hala_finance_market_data_yield_curve_panel_version *version = &g_hala_finance_market_data_yield_curve_panel_versions[index];
        if (strcmp(version->asof_date, asof_date) <= 0) {
            matched = version;
        } else {
            break;
        }
    }
    return matched;
}

hala_finance_market_data_yield_curve_panel_diagnostics_summary hala_finance_market_data_yield_curve_panel_diagnostics_summary_get(
    void
)
{
    return g_hala_finance_market_data_yield_curve_panel_summary;
}

static double hala_finance_market_data_yield_curve_fitting_log_discount(double zero_rate_percent, double tenor_years)
{
    return -((double)zero_rate_percent / 100.0) * (double)tenor_years;
}

static int hala_finance_market_data_yield_curve_quote_compare_by_tenor(const void *left, const void *right)
{
    const hala_finance_market_data_yield_curve_fitting_quote *left_quote =
        (const hala_finance_market_data_yield_curve_fitting_quote *)left;
    const hala_finance_market_data_yield_curve_fitting_quote *right_quote =
        (const hala_finance_market_data_yield_curve_fitting_quote *)right;

    if (left_quote->tenor_years < right_quote->tenor_years) {
        return -1;
    }
    if (left_quote->tenor_years > right_quote->tenor_years) {
        return 1;
    }
    return 0;
}

static int hala_finance_market_data_yield_curve_tenor_bounds(
    const hala_finance_market_data_yield_curve_fitting_quote *quotes,
    size_t quote_count,
    double target_tenor,
    double *lower_tenor,
    double *upper_tenor
)
{
    int lower_found = 0;
    int upper_found = 0;
    size_t index;

    if (quotes == NULL || quote_count == 0U || lower_tenor == NULL || upper_tenor == NULL) {
        return 0;
    }

    for (index = 0U; index < quote_count; ++index) {
        double tenor = quotes[index].tenor_years;
        if (tenor <= target_tenor ||
            hala_finance_market_data_double_within_tolerance(tenor, target_tenor, 1.0e-12)) {
            *lower_tenor = tenor;
            lower_found = 1;
        }
        if (!upper_found &&
            (tenor >= target_tenor ||
             hala_finance_market_data_double_within_tolerance(tenor, target_tenor, 1.0e-12))) {
            *upper_tenor = tenor;
            upper_found = 1;
        }
    }

    return lower_found && upper_found;
}

int hala_finance_market_data_yield_curve_fitting_bridge_evaluation(
    const hala_finance_market_data_yield_curve_fitting_quote *input_quotes,
    size_t quote_count,
    const hala_finance_market_data_yield_curve_fitting_query *queries,
    size_t query_count,
    hala_finance_market_data_yield_curve_fitted_row *output_rows,
    size_t output_capacity,
    hala_finance_market_data_yield_curve_fitting_summary *summary
)
{
    const char **workflow_ids;
    size_t *workflow_offsets;
    size_t *workflow_counts;
    hala_finance_market_data_yield_curve_fitting_quote *sorted_quotes;
    const char *version_id;
    size_t workflow_count;
    size_t workflow_index;
    size_t quote_index;
    size_t query_index;
    size_t output_index;
    int success;

    if (summary == NULL) {
        return 0;
    }

    summary->lane_id = "yield_curve_fitting_bridge_evaluation";
    summary->acceptance_case_id = "yield_curve_fitting_bridge_validation";
    summary->sample_asset = "internal_samples/yield_curve_fitting_bridge_validation";
    summary->version_id = "";
    summary->workflow_count = 0U;
    summary->quote_count = quote_count;
    summary->query_count = query_count;
    summary->fitted_row_count = 0U;
    summary->exact_match_count = 0U;
    summary->interpolated_count = 0U;
    summary->min_fitted_zero_rate_percent = 0.0;
    summary->max_fitted_zero_rate_percent = 0.0;
    summary->min_discount_factor = 0.0;
    summary->max_discount_factor = 0.0;
    summary->max_abs_reference_error_bps = 0.0;
    summary->max_cross_workflow_delta_gap_bps = 0.0;
    summary->threshold_bps = g_hala_finance_market_data_yield_curve_fitting_threshold_bps;
    summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_INVALID_ARGUMENT";

    if ((quote_count != 0U && input_quotes == NULL) || (query_count != 0U && queries == NULL) ||
        (quote_count != 0U && query_count != 0U && output_rows == NULL)) {
        return 0;
    }

    if (quote_count == 0U) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_EMPTY";
        return 1;
    }

    version_id = input_quotes[0].version_id;
    if (version_id == NULL) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_INVALID_ARGUMENT";
        return 0;
    }
    summary->version_id = version_id;

    workflow_ids = (const char **)hala_alloc(quote_count * sizeof(const char *));
    workflow_offsets = (size_t *)hala_alloc(quote_count * sizeof(size_t));
    workflow_counts = (size_t *)hala_alloc(quote_count * sizeof(size_t));
    sorted_quotes = (hala_finance_market_data_yield_curve_fitting_quote *)hala_alloc(
        quote_count * sizeof(hala_finance_market_data_yield_curve_fitting_quote)
    );
    if (workflow_ids == NULL || workflow_offsets == NULL || workflow_counts == NULL || sorted_quotes == NULL) {
        hala_free(workflow_ids);
        hala_free(workflow_offsets);
        hala_free(workflow_counts);
        hala_free(sorted_quotes);
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_ALLOCATION_FAILED";
        return 0;
    }

    workflow_count = 0U;
    success = 0;

    for (quote_index = 0U; quote_index < quote_count; ++quote_index) {
        size_t existing_index;
        int found_workflow = 0;

        if (input_quotes[quote_index].quote_id == NULL || input_quotes[quote_index].workflow_id == NULL ||
            input_quotes[quote_index].version_id == NULL || input_quotes[quote_index].source_asset == NULL ||
            input_quotes[quote_index].diagnostic_code == NULL || input_quotes[quote_index].tenor_years <= 0.0 ||
            input_quotes[quote_index].zero_rate_percent <= 0.0) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_INVALID_ARGUMENT";
            goto cleanup;
        }
        if (strcmp(input_quotes[quote_index].version_id, version_id) != 0) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_VERSION_MISMATCH";
            goto cleanup;
        }

        for (existing_index = 0U; existing_index < workflow_count; ++existing_index) {
            if (strcmp(workflow_ids[existing_index], input_quotes[quote_index].workflow_id) == 0) {
                found_workflow = 1;
                break;
            }
        }
        if (!found_workflow) {
            workflow_ids[workflow_count] = input_quotes[quote_index].workflow_id;
            ++workflow_count;
        }
    }
    summary->workflow_count = workflow_count;

    if (query_count == 0U) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_NO_QUERIES";
        success = 1;
        goto cleanup;
    }

    if (output_capacity < (workflow_count * query_count)) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_OUTPUT_CAPACITY_TOO_SMALL";
        goto cleanup;
    }

    for (query_index = 0U; query_index < query_count; ++query_index) {
        size_t previous_query_index;
        if (queries[query_index].query_id == NULL || queries[query_index].tenor_years <= 0.0) {
            summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_INVALID_ARGUMENT";
            goto cleanup;
        }
        for (previous_query_index = 0U; previous_query_index < query_index; ++previous_query_index) {
            if (strcmp(queries[previous_query_index].query_id, queries[query_index].query_id) == 0) {
                summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_DUPLICATE_QUERY";
                goto cleanup;
            }
        }
    }

    output_index = 0U;
    for (workflow_index = 0U; workflow_index < workflow_count; ++workflow_index) {
        size_t offset = output_index;
        size_t count = 0U;
        size_t local_index;

        workflow_offsets[workflow_index] = offset;
        for (quote_index = 0U; quote_index < quote_count; ++quote_index) {
            if (strcmp(input_quotes[quote_index].workflow_id, workflow_ids[workflow_index]) == 0) {
                sorted_quotes[offset + count] = input_quotes[quote_index];
                ++count;
            }
        }
        workflow_counts[workflow_index] = count;
        output_index += count;
        qsort(
            sorted_quotes + offset,
            count,
            sizeof(sorted_quotes[0]),
            hala_finance_market_data_yield_curve_quote_compare_by_tenor
        );
        for (local_index = 1U; local_index < count; ++local_index) {
            if (hala_finance_market_data_double_within_tolerance(
                    sorted_quotes[offset + local_index - 1U].tenor_years,
                    sorted_quotes[offset + local_index].tenor_years,
                    1.0e-12
                )) {
                summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_DUPLICATE_TENOR";
                goto cleanup;
            }
        }
    }

    output_index = 0U;
    for (query_index = 0U; query_index < query_count; ++query_index) {
        for (workflow_index = 0U; workflow_index < workflow_count; ++workflow_index) {
            const hala_finance_market_data_yield_curve_fitting_quote *workflow_quotes =
                sorted_quotes + workflow_offsets[workflow_index];
            size_t workflow_quote_count = workflow_counts[workflow_index];
            double lower_tenor = 0.0;
            double upper_tenor = 0.0;
            const hala_finance_market_data_yield_curve_fitting_quote *lower_quote = NULL;
            const hala_finance_market_data_yield_curve_fitting_quote *upper_quote = NULL;
            double fitted_zero_rate;
            double discount_factor;
            const char *interpolation_mode;
            size_t local_index;

            if (!hala_finance_market_data_yield_curve_tenor_bounds(
                    workflow_quotes,
                    workflow_quote_count,
                    queries[query_index].tenor_years,
                    &lower_tenor,
                    &upper_tenor
                )) {
                summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_QUERY_OUTSIDE_DOMAIN";
                goto cleanup;
            }

            for (local_index = 0U; local_index < workflow_quote_count; ++local_index) {
                if (hala_finance_market_data_double_within_tolerance(
                        workflow_quotes[local_index].tenor_years, lower_tenor, 1.0e-12
                    )) {
                    lower_quote = &workflow_quotes[local_index];
                }
                if (hala_finance_market_data_double_within_tolerance(
                        workflow_quotes[local_index].tenor_years, upper_tenor, 1.0e-12
                    )) {
                    upper_quote = &workflow_quotes[local_index];
                }
            }
            if (lower_quote == NULL || upper_quote == NULL) {
                summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_QUERY_OUTSIDE_DOMAIN";
                goto cleanup;
            }

            if (hala_finance_market_data_double_within_tolerance(lower_tenor, upper_tenor, 1.0e-12)) {
                fitted_zero_rate = lower_quote->zero_rate_percent;
                interpolation_mode = "exact_match";
                ++summary->exact_match_count;
            } else {
                double weight = (queries[query_index].tenor_years - lower_tenor) / (upper_tenor - lower_tenor);
                double lower_log_discount = hala_finance_market_data_yield_curve_fitting_log_discount(
                    lower_quote->zero_rate_percent,
                    lower_tenor
                );
                double upper_log_discount = hala_finance_market_data_yield_curve_fitting_log_discount(
                    upper_quote->zero_rate_percent,
                    upper_tenor
                );
                double interpolated_log_discount = lower_log_discount + weight * (upper_log_discount - lower_log_discount);
                fitted_zero_rate = (-interpolated_log_discount / queries[query_index].tenor_years) * 100.0;
                interpolation_mode = "log_discount_linear";
                ++summary->interpolated_count;
            }

            discount_factor = exp(hala_finance_market_data_yield_curve_fitting_log_discount(
                fitted_zero_rate,
                queries[query_index].tenor_years
            ));

            output_rows[output_index].query_id = queries[query_index].query_id;
            output_rows[output_index].workflow_id = workflow_ids[workflow_index];
            output_rows[output_index].version_id = version_id;
            output_rows[output_index].tenor_years = queries[query_index].tenor_years;
            output_rows[output_index].fitted_zero_rate_percent = fitted_zero_rate;
            output_rows[output_index].discount_factor = discount_factor;
            output_rows[output_index].lower_anchor_tenor_years = lower_tenor;
            output_rows[output_index].upper_anchor_tenor_years = upper_tenor;
            output_rows[output_index].interpolation_mode = interpolation_mode;
            output_rows[output_index].cross_workflow_delta_gap_bps = 0.0;
            output_rows[output_index].diagnostic_code = "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY";

            if (output_index == 0U) {
                summary->min_fitted_zero_rate_percent = fitted_zero_rate;
                summary->max_fitted_zero_rate_percent = fitted_zero_rate;
                summary->min_discount_factor = discount_factor;
                summary->max_discount_factor = discount_factor;
            } else {
                if (fitted_zero_rate < summary->min_fitted_zero_rate_percent) {
                    summary->min_fitted_zero_rate_percent = fitted_zero_rate;
                }
                if (fitted_zero_rate > summary->max_fitted_zero_rate_percent) {
                    summary->max_fitted_zero_rate_percent = fitted_zero_rate;
                }
                if (discount_factor < summary->min_discount_factor) {
                    summary->min_discount_factor = discount_factor;
                }
                if (discount_factor > summary->max_discount_factor) {
                    summary->max_discount_factor = discount_factor;
                }
            }

            ++output_index;
        }
    }

    summary->fitted_row_count = output_index;
    for (query_index = 0U; query_index < query_count; ++query_index) {
        size_t row_base = query_index * workflow_count;
        double min_rate = output_rows[row_base].fitted_zero_rate_percent;
        double max_rate = output_rows[row_base].fitted_zero_rate_percent;
        double gap_bps;

        for (workflow_index = 1U; workflow_index < workflow_count; ++workflow_index) {
            double rate = output_rows[row_base + workflow_index].fitted_zero_rate_percent;
            if (rate < min_rate) {
                min_rate = rate;
            }
            if (rate > max_rate) {
                max_rate = rate;
            }
        }

        gap_bps = (max_rate - min_rate) * 100.0;
        if (gap_bps > summary->max_cross_workflow_delta_gap_bps) {
            summary->max_cross_workflow_delta_gap_bps = gap_bps;
        }
        for (workflow_index = 0U; workflow_index < workflow_count; ++workflow_index) {
            output_rows[row_base + workflow_index].cross_workflow_delta_gap_bps = gap_bps;
        }
    }

    summary->diagnostic_code = (
        summary->max_cross_workflow_delta_gap_bps <= g_hala_finance_market_data_yield_curve_fitting_threshold_bps
    ) ? "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
      : "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_GAP_BREACH";
    success = 1;

cleanup:
    hala_free(workflow_ids);
    hala_free(workflow_offsets);
    hala_free(workflow_counts);
    hala_free(sorted_quotes);
    return success;
}

static void hala_finance_market_data_yield_curve_fitting_ensure_sample(void)
{
    size_t compare_count;
    size_t index;
    int benchmark_ready;

    if (g_hala_finance_market_data_yield_curve_fitted_sample_ready != 0) {
        return;
    }

    if (!hala_finance_market_data_yield_curve_fitting_bridge_evaluation(
            g_hala_finance_market_data_yield_curve_fitting_quotes,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitting_quotes),
            g_hala_finance_market_data_yield_curve_fitting_query_sample,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitting_query_sample),
            g_hala_finance_market_data_yield_curve_fitted_sample,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_sample),
            &g_hala_finance_market_data_yield_curve_fitting_summary
        )) {
        return;
    }

    benchmark_ready = HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_sample) ==
                      HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_reference);
    compare_count = HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_reference);
    g_hala_finance_market_data_yield_curve_fitting_summary.max_abs_reference_error_bps = 0.0;

    for (index = 0U; index < compare_count; ++index) {
        double abs_reference_error_bps = fabs(
            g_hala_finance_market_data_yield_curve_fitted_sample[index].fitted_zero_rate_percent -
            g_hala_finance_market_data_yield_curve_fitted_reference[index].fitted_zero_rate_percent
        ) * 100.0;

        if (abs_reference_error_bps > g_hala_finance_market_data_yield_curve_fitting_summary.max_abs_reference_error_bps) {
            g_hala_finance_market_data_yield_curve_fitting_summary.max_abs_reference_error_bps = abs_reference_error_bps;
        }

        benchmark_ready = benchmark_ready &&
                          strcmp(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].query_id,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].query_id
                          ) == 0 &&
                          strcmp(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].workflow_id,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].workflow_id
                          ) == 0 &&
                          strcmp(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].version_id,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].version_id
                          ) == 0 &&
                          strcmp(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].interpolation_mode,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].interpolation_mode
                          ) == 0 &&
                          hala_finance_market_data_double_within_tolerance(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].tenor_years,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].tenor_years,
                              1.0e-12
                          ) &&
                          hala_finance_market_data_double_within_tolerance(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].fitted_zero_rate_percent,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].fitted_zero_rate_percent,
                              1.0e-12
                          ) &&
                          hala_finance_market_data_double_within_tolerance(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].discount_factor,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].discount_factor,
                              1.0e-12
                          ) &&
                          hala_finance_market_data_double_within_tolerance(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].lower_anchor_tenor_years,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].lower_anchor_tenor_years,
                              1.0e-12
                          ) &&
                          hala_finance_market_data_double_within_tolerance(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].upper_anchor_tenor_years,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].upper_anchor_tenor_years,
                              1.0e-12
                          ) &&
                          hala_finance_market_data_double_within_tolerance(
                              g_hala_finance_market_data_yield_curve_fitted_sample[index].cross_workflow_delta_gap_bps,
                              g_hala_finance_market_data_yield_curve_fitted_reference[index].cross_workflow_delta_gap_bps,
                              1.0e-12
                          );
    }

    if (!benchmark_ready) {
        g_hala_finance_market_data_yield_curve_fitting_summary.diagnostic_code =
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_MISMATCH";
    } else if (
        g_hala_finance_market_data_yield_curve_fitting_summary.max_cross_workflow_delta_gap_bps >
        g_hala_finance_market_data_yield_curve_fitting_threshold_bps
    ) {
        g_hala_finance_market_data_yield_curve_fitting_summary.diagnostic_code =
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_GAP_BREACH";
    } else {
        g_hala_finance_market_data_yield_curve_fitting_summary.diagnostic_code =
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_READY";
    }

    g_hala_finance_market_data_yield_curve_fitted_sample_ready = 1;
}

static double hala_finance_market_data_normal_cdf(double value)
{
    return 0.5 * erfc(-value / sqrt(2.0));
}

static double hala_finance_market_data_normal_pdf(double value)
{
    return exp(-0.5 * value * value) / sqrt(2.0 * 3.14159265358979323846);
}

static double hala_finance_market_data_confidence_z_score(double confidence_level)
{
    if (hala_finance_market_data_double_within_tolerance(confidence_level, 0.90, 1.0e-12)) {
        return 1.6448536269514722;
    }
    if (hala_finance_market_data_double_within_tolerance(confidence_level, 0.95, 1.0e-12)) {
        return 1.9599639845400540;
    }
    if (hala_finance_market_data_double_within_tolerance(confidence_level, 0.99, 1.0e-12)) {
        return 2.5758293035489004;
    }
    return 0.0;
}

static double hala_finance_market_data_black_scholes_call_price(
    double spot,
    double strike,
    double rate,
    double implied_vol,
    double maturity_years
)
{
    double sqrt_t;
    double d1;
    double d2;

    if (maturity_years <= 0.0) {
        return fmax(spot - strike, 0.0);
    }
    if (implied_vol <= 0.0) {
        return fmax(spot - strike * exp(-rate * maturity_years), 0.0);
    }

    sqrt_t = sqrt(maturity_years);
    d1 = (log(spot / strike) + (rate + 0.5 * implied_vol * implied_vol) * maturity_years) / (implied_vol * sqrt_t);
    d2 = d1 - implied_vol * sqrt_t;
    return spot * hala_finance_market_data_normal_cdf(d1) -
           strike * exp(-rate * maturity_years) * hala_finance_market_data_normal_cdf(d2);
}

static void hala_finance_market_data_black_scholes_call_greeks(
    double spot,
    double strike,
    double rate,
    double implied_vol,
    double maturity_years,
    double *delta_out,
    double *gamma_out,
    double *vega_out,
    double *rho_out,
    double *theta_out
)
{
    double sqrt_t = sqrt(maturity_years);
    double d1 =
        (log(spot / strike) + (rate + 0.5 * implied_vol * implied_vol) * maturity_years) / (implied_vol * sqrt_t);
    double d2 = d1 - implied_vol * sqrt_t;
    double pdf_d1 = hala_finance_market_data_normal_pdf(d1);
    double discount = exp(-rate * maturity_years);

    if (delta_out != NULL) {
        *delta_out = hala_finance_market_data_normal_cdf(d1);
    }
    if (gamma_out != NULL) {
        *gamma_out = pdf_d1 / (spot * implied_vol * sqrt_t);
    }
    if (vega_out != NULL) {
        *vega_out = spot * pdf_d1 * sqrt_t;
    }
    if (rho_out != NULL) {
        *rho_out = strike * maturity_years * discount * hala_finance_market_data_normal_cdf(d2);
    }
    if (theta_out != NULL) {
        *theta_out = -((spot * pdf_d1 * implied_vol) / (2.0 * sqrt_t)) -
                     rate * strike * discount * hala_finance_market_data_normal_cdf(d2);
    }
}

static unsigned long long hala_finance_market_data_xorshift64_star(unsigned long long *state)
{
    unsigned long long value;

    if (state == NULL) {
        return 0ULL;
    }

    value = *state;
    value ^= value >> 12;
    value ^= value << 25;
    value ^= value >> 27;
    *state = value;
    return value * 2685821657736338717ULL;
}

static double hala_finance_market_data_uniform_from_uint64(unsigned long long raw_value)
{
    double uniform = (double)(raw_value >> 11) * (1.0 / 9007199254740992.0);
    if (uniform < (1.0 / 9007199254740992.0)) {
        uniform = 1.0 / 9007199254740992.0;
    }
    return uniform;
}

static double hala_finance_market_data_box_muller_z0(unsigned long long *state)
{
    double u1 = hala_finance_market_data_uniform_from_uint64(hala_finance_market_data_xorshift64_star(state));
    double u2 = hala_finance_market_data_uniform_from_uint64(hala_finance_market_data_xorshift64_star(state));
    double radius = sqrt(-2.0 * log(u1));
    double angle = 2.0 * 3.14159265358979323846 * u2;
    return radius * cos(angle);
}

static void hala_finance_market_data_mean_and_std_error(
    double sum_value,
    double sum_sq_value,
    size_t observation_count,
    double *mean_out,
    double *std_error_out
)
{
    double mean;
    double variance;

    if (mean_out != NULL) {
        *mean_out = 0.0;
    }
    if (std_error_out != NULL) {
        *std_error_out = 0.0;
    }
    if (observation_count == 0U) {
        return;
    }

    mean = sum_value / (double)observation_count;
    if (mean_out != NULL) {
        *mean_out = mean;
    }
    if (observation_count == 1U || std_error_out == NULL) {
        return;
    }

    variance =
        (sum_sq_value - (sum_value * sum_value) / (double)observation_count) / (double)(observation_count - 1U);
    if (variance < 0.0) {
        variance = 0.0;
    }
    *std_error_out = sqrt(variance / (double)observation_count);
}

int hala_finance_market_data_monte_carlo_pricing_sample_evaluate(
    const hala_finance_market_data_monte_carlo_pricing_task_ticket *ticket,
    hala_finance_market_data_greeks_result_row *output_rows,
    size_t output_count,
    hala_finance_market_data_greeks_result_warehouse *warehouse,
    hala_finance_market_data_monte_carlo_pricing_summary *summary
)
{
    static const char *const greek_ids[] = {"delta", "gamma", "vega", "rho", "theta"};
    size_t pair_count;
    size_t pair_index;
    double rate;
    double implied_vol;
    double spot;
    double strike;
    double maturity_years;
    size_t time_step_count;
    double confidence_z;
    double spot_bump;
    double vol_bump;
    double rate_bump;
    double time_bump;
    double sigma_up;
    double sigma_down;
    double rate_up;
    double rate_down;
    double maturity_up;
    double maturity_down;
    double log_spot;
    double log_spot_up;
    double log_spot_down;
    double base_dt;
    double base_drift;
    double base_diffusion;
    double sigma_up_drift;
    double sigma_up_diffusion;
    double sigma_down_drift;
    double sigma_down_diffusion;
    double rate_up_drift;
    double rate_down_drift;
    double maturity_up_dt;
    double maturity_up_drift;
    double maturity_up_diffusion;
    double maturity_down_dt;
    double maturity_down_drift;
    double maturity_down_diffusion;
    double base_discount;
    double rate_up_discount;
    double rate_down_discount;
    double maturity_up_discount;
    double maturity_down_discount;
    double price_sum = 0.0;
    double price_sum_sq = 0.0;
    double greek_sums[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
    double greek_sum_sqs[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
    double bump_sizes[5];
    unsigned long long rng_state;
    double price_estimate;
    double price_std_error;
    double confidence_interval_low;
    double confidence_interval_high;
    double analytic_price;
    double analytic_delta;
    double analytic_gamma;
    double analytic_vega;
    double analytic_rho;
    double analytic_theta;
    double analytic_values[5];
    double max_abs_greek_error = 0.0;
    double max_relative_greek_error = 0.0;
    double price_abs_error;
    double price_relative_error;
    int analytic_price_in_confidence_interval;

    if (ticket == NULL || output_rows == NULL || output_count < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(greek_ids) ||
        warehouse == NULL || summary == NULL) {
        return 0;
    }

    summary->lane_id = "cuda_monte_carlo_parallel_lane";
    summary->acceptance_case_id = ticket->scenario_id;
    summary->sample_asset = "internal_samples/monte_carlo_pricing_european_call";
    summary->simulation_count = ticket->simulation_count;
    summary->antithetic_pair_count = ticket->simulation_count / 2U;
    summary->time_step_count = ticket->time_step_count;
    summary->rng_seed = ticket->rng_seed;
    summary->confidence_level = ticket->confidence_level;
    summary->analytic_price = 0.0;
    summary->price_estimate = 0.0;
    summary->price_std_error = 0.0;
    summary->confidence_interval_low = 0.0;
    summary->confidence_interval_high = 0.0;
    summary->price_abs_error = 0.0;
    summary->price_relative_error = 0.0;
    summary->max_abs_greek_error = 0.0;
    summary->max_relative_greek_error = 0.0;
    summary->analytic_price_in_confidence_interval = 0;
    summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_MC_PRICING_INVALID_TICKET";

    warehouse->warehouse_id = "greeks_result_warehouse_cn_a_call_9m_atm_20260320";
    warehouse->ticket_id = ticket->ticket_id;
    warehouse->workflow_id = ticket->workflow_id;
    warehouse->row_count = HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(greek_ids);
    warehouse->report_asset = "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/report";
    warehouse->diagnostics_asset = "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/diagnostics";
    warehouse->lineage_asset = "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/lineage";
    warehouse->archive_asset = "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/archive";
    warehouse->diagnostic_code = "HALA_FINANCE_MARKET_DATA_GREEKS_WAREHOUSE_READY";

    if (ticket->ticket_id == NULL || ticket->workflow_id == NULL || ticket->scenario_id == NULL ||
        ticket->underlying_id == NULL || ticket->curve_query_id == NULL || ticket->curve_workflow_id == NULL ||
        ticket->curve_version_id == NULL || ticket->factor_report_id == NULL || ticket->volatility_surface_id == NULL ||
        ticket->volatility_query_id == NULL || ticket->option_type == NULL || ticket->exercise_style == NULL ||
        ticket->valuation_date == NULL || ticket->diagnostic_code == NULL) {
        return 0;
    }
    if (ticket->simulation_count == 0U || (ticket->simulation_count % 2U) != 0U || ticket->time_step_count == 0U ||
        ticket->spot <= 0.0 || ticket->strike <= 0.0 || ticket->maturity_years <= 0.0 ||
        ticket->implied_vol <= 0.0) {
        return 0;
    }

    rate = ticket->risk_free_rate_percent / 100.0;
    implied_vol = ticket->implied_vol;
    spot = ticket->spot;
    strike = ticket->strike;
    maturity_years = ticket->maturity_years;
    time_step_count = ticket->time_step_count;
    pair_count = ticket->simulation_count / 2U;
    confidence_z = hala_finance_market_data_confidence_z_score(ticket->confidence_level);
    if (confidence_z <= 0.0) {
        summary->diagnostic_code = "HALA_FINANCE_MARKET_DATA_MC_PRICING_UNSUPPORTED_CONFIDENCE";
        return 0;
    }

    spot_bump = fmax(1.0, 0.01 * spot);
    vol_bump = 0.01;
    rate_bump = 0.0005;
    time_bump = fmin(1.0 / 365.0, maturity_years / 8.0);
    if (maturity_years - time_bump <= 0.0) {
        time_bump = maturity_years * 0.25;
    }

    sigma_up = implied_vol + vol_bump;
    sigma_down = fmax(implied_vol - vol_bump, 1.0e-6);
    rate_up = rate + rate_bump;
    rate_down = rate - rate_bump;
    maturity_up = maturity_years + time_bump;
    maturity_down = fmax(maturity_years - time_bump, 1.0e-6);

    log_spot = log(spot);
    log_spot_up = log(spot + spot_bump);
    log_spot_down = log(fmax(spot - spot_bump, 1.0e-6));

    base_dt = maturity_years / (double)time_step_count;
    base_drift = (rate - 0.5 * implied_vol * implied_vol) * base_dt;
    base_diffusion = implied_vol * sqrt(base_dt);
    sigma_up_drift = (rate - 0.5 * sigma_up * sigma_up) * base_dt;
    sigma_up_diffusion = sigma_up * sqrt(base_dt);
    sigma_down_drift = (rate - 0.5 * sigma_down * sigma_down) * base_dt;
    sigma_down_diffusion = sigma_down * sqrt(base_dt);
    rate_up_drift = (rate_up - 0.5 * implied_vol * implied_vol) * base_dt;
    rate_down_drift = (rate_down - 0.5 * implied_vol * implied_vol) * base_dt;
    maturity_up_dt = maturity_up / (double)time_step_count;
    maturity_up_drift = (rate - 0.5 * implied_vol * implied_vol) * maturity_up_dt;
    maturity_up_diffusion = implied_vol * sqrt(maturity_up_dt);
    maturity_down_dt = maturity_down / (double)time_step_count;
    maturity_down_drift = (rate - 0.5 * implied_vol * implied_vol) * maturity_down_dt;
    maturity_down_diffusion = implied_vol * sqrt(maturity_down_dt);

    base_discount = exp(-rate * maturity_years);
    rate_up_discount = exp(-rate_up * maturity_years);
    rate_down_discount = exp(-rate_down * maturity_years);
    maturity_up_discount = exp(-rate * maturity_up);
    maturity_down_discount = exp(-rate * maturity_down);

    rng_state = ticket->rng_seed;
    for (pair_index = 0U; pair_index < pair_count; ++pair_index) {
        size_t step_index;
        double log_base_pos = log_spot;
        double log_base_neg = log_spot;
        double log_spot_up_pos = log_spot_up;
        double log_spot_up_neg = log_spot_up;
        double log_spot_down_pos = log_spot_down;
        double log_spot_down_neg = log_spot_down;
        double log_sigma_up_pos = log_spot;
        double log_sigma_up_neg = log_spot;
        double log_sigma_down_pos = log_spot;
        double log_sigma_down_neg = log_spot;
        double log_rate_up_pos = log_spot;
        double log_rate_up_neg = log_spot;
        double log_rate_down_pos = log_spot;
        double log_rate_down_neg = log_spot;
        double log_maturity_up_pos = log_spot;
        double log_maturity_up_neg = log_spot;
        double log_maturity_down_pos = log_spot;
        double log_maturity_down_neg = log_spot;
        double price_observation;
        double spot_up_observation;
        double spot_down_observation;
        double sigma_up_observation;
        double sigma_down_observation;
        double rate_up_observation;
        double rate_down_observation;
        double maturity_up_observation;
        double maturity_down_observation;
        double greek_observations[5];

        for (step_index = 0U; step_index < time_step_count; ++step_index) {
            double normal_z = hala_finance_market_data_box_muller_z0(&rng_state);

            log_base_pos += base_drift + base_diffusion * normal_z;
            log_base_neg += base_drift - base_diffusion * normal_z;
            log_spot_up_pos += base_drift + base_diffusion * normal_z;
            log_spot_up_neg += base_drift - base_diffusion * normal_z;
            log_spot_down_pos += base_drift + base_diffusion * normal_z;
            log_spot_down_neg += base_drift - base_diffusion * normal_z;
            log_sigma_up_pos += sigma_up_drift + sigma_up_diffusion * normal_z;
            log_sigma_up_neg += sigma_up_drift - sigma_up_diffusion * normal_z;
            log_sigma_down_pos += sigma_down_drift + sigma_down_diffusion * normal_z;
            log_sigma_down_neg += sigma_down_drift - sigma_down_diffusion * normal_z;
            log_rate_up_pos += rate_up_drift + base_diffusion * normal_z;
            log_rate_up_neg += rate_up_drift - base_diffusion * normal_z;
            log_rate_down_pos += rate_down_drift + base_diffusion * normal_z;
            log_rate_down_neg += rate_down_drift - base_diffusion * normal_z;
            log_maturity_up_pos += maturity_up_drift + maturity_up_diffusion * normal_z;
            log_maturity_up_neg += maturity_up_drift - maturity_up_diffusion * normal_z;
            log_maturity_down_pos += maturity_down_drift + maturity_down_diffusion * normal_z;
            log_maturity_down_neg += maturity_down_drift - maturity_down_diffusion * normal_z;
        }

        price_observation = 0.5 *
                            (base_discount * fmax(exp(log_base_pos) - strike, 0.0) +
                             base_discount * fmax(exp(log_base_neg) - strike, 0.0));
        spot_up_observation = 0.5 *
                              (base_discount * fmax(exp(log_spot_up_pos) - strike, 0.0) +
                               base_discount * fmax(exp(log_spot_up_neg) - strike, 0.0));
        spot_down_observation = 0.5 *
                                (base_discount * fmax(exp(log_spot_down_pos) - strike, 0.0) +
                                 base_discount * fmax(exp(log_spot_down_neg) - strike, 0.0));
        sigma_up_observation = 0.5 *
                               (base_discount * fmax(exp(log_sigma_up_pos) - strike, 0.0) +
                                base_discount * fmax(exp(log_sigma_up_neg) - strike, 0.0));
        sigma_down_observation = 0.5 *
                                 (base_discount * fmax(exp(log_sigma_down_pos) - strike, 0.0) +
                                  base_discount * fmax(exp(log_sigma_down_neg) - strike, 0.0));
        rate_up_observation = 0.5 *
                              (rate_up_discount * fmax(exp(log_rate_up_pos) - strike, 0.0) +
                               rate_up_discount * fmax(exp(log_rate_up_neg) - strike, 0.0));
        rate_down_observation = 0.5 *
                                (rate_down_discount * fmax(exp(log_rate_down_pos) - strike, 0.0) +
                                 rate_down_discount * fmax(exp(log_rate_down_neg) - strike, 0.0));
        maturity_up_observation = 0.5 *
                                  (maturity_up_discount * fmax(exp(log_maturity_up_pos) - strike, 0.0) +
                                   maturity_up_discount * fmax(exp(log_maturity_up_neg) - strike, 0.0));
        maturity_down_observation = 0.5 *
                                    (maturity_down_discount * fmax(exp(log_maturity_down_pos) - strike, 0.0) +
                                     maturity_down_discount * fmax(exp(log_maturity_down_neg) - strike, 0.0));

        price_sum += price_observation;
        price_sum_sq += price_observation * price_observation;

        greek_observations[0] = (spot_up_observation - spot_down_observation) / (2.0 * spot_bump);
        greek_observations[1] =
            (spot_up_observation - 2.0 * price_observation + spot_down_observation) / (spot_bump * spot_bump);
        greek_observations[2] = (sigma_up_observation - sigma_down_observation) / (2.0 * vol_bump);
        greek_observations[3] = (rate_up_observation - rate_down_observation) / (2.0 * rate_bump);
        greek_observations[4] = (maturity_down_observation - maturity_up_observation) / (2.0 * time_bump);

        for (step_index = 0U; step_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(greek_ids); ++step_index) {
            greek_sums[step_index] += greek_observations[step_index];
            greek_sum_sqs[step_index] += greek_observations[step_index] * greek_observations[step_index];
        }
    }

    hala_finance_market_data_mean_and_std_error(price_sum, price_sum_sq, pair_count, &price_estimate, &price_std_error);
    confidence_interval_low = price_estimate - confidence_z * price_std_error;
    confidence_interval_high = price_estimate + confidence_z * price_std_error;
    analytic_price = hala_finance_market_data_black_scholes_call_price(spot, strike, rate, implied_vol, maturity_years);
    hala_finance_market_data_black_scholes_call_greeks(
        spot,
        strike,
        rate,
        implied_vol,
        maturity_years,
        &analytic_delta,
        &analytic_gamma,
        &analytic_vega,
        &analytic_rho,
        &analytic_theta
    );
    analytic_values[0] = analytic_delta;
    analytic_values[1] = analytic_gamma;
    analytic_values[2] = analytic_vega;
    analytic_values[3] = analytic_rho;
    analytic_values[4] = analytic_theta;
    bump_sizes[0] = spot_bump;
    bump_sizes[1] = spot_bump;
    bump_sizes[2] = vol_bump;
    bump_sizes[3] = rate_bump;
    bump_sizes[4] = time_bump;

    for (pair_index = 0U; pair_index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(greek_ids); ++pair_index) {
        double estimate;
        double std_error;
        double abs_error;
        double relative_denominator;
        double relative_error;

        hala_finance_market_data_mean_and_std_error(
            greek_sums[pair_index],
            greek_sum_sqs[pair_index],
            pair_count,
            &estimate,
            &std_error
        );
        abs_error = fabs(estimate - analytic_values[pair_index]);
        relative_denominator = fabs(analytic_values[pair_index]);
        if (relative_denominator < 1.0e-12) {
            relative_denominator = 1.0e-12;
        }
        relative_error = abs_error / relative_denominator;
        if (abs_error > max_abs_greek_error) {
            max_abs_greek_error = abs_error;
        }
        if (relative_error > max_relative_greek_error) {
            max_relative_greek_error = relative_error;
        }

        output_rows[pair_index].greek_id = greek_ids[pair_index];
        output_rows[pair_index].estimate = estimate;
        output_rows[pair_index].analytic_reference = analytic_values[pair_index];
        output_rows[pair_index].std_error = std_error;
        output_rows[pair_index].abs_error = abs_error;
        output_rows[pair_index].relative_error = relative_error;
        output_rows[pair_index].bump_size = bump_sizes[pair_index];
        output_rows[pair_index].diagnostic_code = (relative_error <= 0.12)
                                                      ? "HALA_FINANCE_MARKET_DATA_MC_GREEK_ROW_READY"
                                                      : "HALA_FINANCE_MARKET_DATA_MC_GREEK_ROW_NOISY";
    }

    price_abs_error = fabs(price_estimate - analytic_price);
    price_relative_error = price_abs_error / fmax(fabs(analytic_price), 1.0e-12);
    analytic_price_in_confidence_interval =
        (confidence_interval_low <= analytic_price && analytic_price <= confidence_interval_high) ? 1 : 0;

    summary->analytic_price = analytic_price;
    summary->price_estimate = price_estimate;
    summary->price_std_error = price_std_error;
    summary->confidence_interval_low = confidence_interval_low;
    summary->confidence_interval_high = confidence_interval_high;
    summary->price_abs_error = price_abs_error;
    summary->price_relative_error = price_relative_error;
    summary->max_abs_greek_error = max_abs_greek_error;
    summary->max_relative_greek_error = max_relative_greek_error;
    summary->analytic_price_in_confidence_interval = analytic_price_in_confidence_interval;
    summary->diagnostic_code =
        (analytic_price_in_confidence_interval != 0 && price_relative_error <= 0.03 && max_relative_greek_error <= 0.12)
            ? "HALA_FINANCE_MARKET_DATA_MC_PRICING_READY"
            : "HALA_FINANCE_MARKET_DATA_MC_PRICING_REVIEW_REQUIRED";

    return 1;
}

static void hala_finance_market_data_monte_carlo_pricing_ensure_sample(void)
{
    if (g_hala_finance_market_data_monte_carlo_pricing_ready != 0) {
        return;
    }

    if (!hala_finance_market_data_monte_carlo_pricing_sample_evaluate(
            &g_hala_finance_market_data_monte_carlo_pricing_task_ticket,
            g_hala_finance_market_data_greeks_result_rows,
            HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_greeks_result_rows),
            &g_hala_finance_market_data_greeks_result_warehouse,
            &g_hala_finance_market_data_monte_carlo_pricing_summary
        )) {
        return;
    }

    g_hala_finance_market_data_monte_carlo_pricing_ready = 1;
}

size_t hala_finance_market_data_yield_curve_fitting_quote_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitting_quotes);
}

const hala_finance_market_data_yield_curve_fitting_quote *hala_finance_market_data_yield_curve_fitting_quote_at(
    size_t index
)
{
    return (const hala_finance_market_data_yield_curve_fitting_quote *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_yield_curve_fitting_quotes,
        sizeof(g_hala_finance_market_data_yield_curve_fitting_quotes[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitting_quotes),
        index
    );
}

size_t hala_finance_market_data_yield_curve_fitting_query_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitting_query_sample);
}

const hala_finance_market_data_yield_curve_fitting_query *hala_finance_market_data_yield_curve_fitting_query_sample_at(
    size_t index
)
{
    return (const hala_finance_market_data_yield_curve_fitting_query *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_yield_curve_fitting_query_sample,
        sizeof(g_hala_finance_market_data_yield_curve_fitting_query_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitting_query_sample),
        index
    );
}

size_t hala_finance_market_data_yield_curve_fitted_reference_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_reference);
}

const hala_finance_market_data_yield_curve_fitted_row *hala_finance_market_data_yield_curve_fitted_reference_at(
    size_t index
)
{
    return (const hala_finance_market_data_yield_curve_fitted_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_yield_curve_fitted_reference,
        sizeof(g_hala_finance_market_data_yield_curve_fitted_reference[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_reference),
        index
    );
}

size_t hala_finance_market_data_yield_curve_fitted_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_sample);
}

const hala_finance_market_data_yield_curve_fitted_row *hala_finance_market_data_yield_curve_fitted_sample_at(
    size_t index
)
{
    hala_finance_market_data_yield_curve_fitting_ensure_sample();
    return (const hala_finance_market_data_yield_curve_fitted_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_yield_curve_fitted_sample,
        sizeof(g_hala_finance_market_data_yield_curve_fitted_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_yield_curve_fitted_sample),
        index
    );
}

const hala_finance_market_data_yield_curve_fitting_summary *hala_finance_market_data_yield_curve_fitting_summary_get(
    void
)
{
    hala_finance_market_data_yield_curve_fitting_ensure_sample();
    return &g_hala_finance_market_data_yield_curve_fitting_summary;
}

const hala_finance_market_data_factor_library_asset *hala_finance_market_data_factor_library_asset_get(void)
{
    return &g_hala_finance_market_data_factor_library_asset;
}

size_t hala_finance_market_data_factor_definition_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_definitions);
}

const hala_finance_market_data_factor_definition *hala_finance_market_data_factor_definition_at(size_t index)
{
    return (const hala_finance_market_data_factor_definition *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_factor_definitions,
        sizeof(g_hala_finance_market_data_factor_definitions[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_definitions),
        index
    );
}

const hala_finance_market_data_factor_definition *hala_finance_market_data_factor_definition_find(const char *factor_id)
{
    size_t index;
    if (factor_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_definitions); ++index) {
        if (strcmp(g_hala_finance_market_data_factor_definitions[index].factor_id, factor_id) == 0) {
            return &g_hala_finance_market_data_factor_definitions[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_factor_exposure_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_exposures);
}

const hala_finance_market_data_factor_exposure *hala_finance_market_data_factor_exposure_at(size_t index)
{
    return (const hala_finance_market_data_factor_exposure *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_factor_exposures,
        sizeof(g_hala_finance_market_data_factor_exposures[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_exposures),
        index
    );
}

const hala_finance_market_data_factor_exposure *hala_finance_market_data_factor_exposure_find(const char *factor_id)
{
    size_t index;
    if (factor_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_factor_exposures); ++index) {
        if (strcmp(g_hala_finance_market_data_factor_exposures[index].factor_id, factor_id) == 0) {
            return &g_hala_finance_market_data_factor_exposures[index];
        }
    }
    return NULL;
}

const hala_finance_market_data_exposure_report *hala_finance_market_data_exposure_report_get(void)
{
    return &g_hala_finance_market_data_exposure_report;
}

hala_finance_market_data_exposure_report_summary hala_finance_market_data_exposure_report_summary_get(void)
{
    return g_hala_finance_market_data_exposure_report_summary;
}

static void hala_finance_market_data_copy_string(char *buffer, size_t buffer_capacity, const char *value)
{
    size_t copy_length;
    if (buffer == NULL || buffer_capacity == 0U) {
        return;
    }
    buffer[0] = '\0';
    if (value == NULL) {
        return;
    }
    copy_length = strlen(value);
    if (copy_length >= buffer_capacity) {
        copy_length = buffer_capacity - 1U;
    }
    memcpy(buffer, value, copy_length);
    buffer[copy_length] = '\0';
}

static void hala_finance_market_data_buffer_append(char *buffer, size_t buffer_capacity, const char *value)
{
    size_t used_length;
    size_t append_length;
    if (buffer == NULL || buffer_capacity == 0U || value == NULL || value[0] == '\0') {
        return;
    }
    used_length = strlen(buffer);
    if (used_length >= (buffer_capacity - 1U)) {
        return;
    }
    append_length = strlen(value);
    if (append_length > (buffer_capacity - used_length - 1U)) {
        append_length = buffer_capacity - used_length - 1U;
    }
    memcpy(buffer + used_length, value, append_length);
    buffer[used_length + append_length] = '\0';
}

static void hala_finance_market_data_workflow_session_asset_bundle_reset(
    hala_finance_market_data_workflow_session_asset_bundle *bundle
)
{
    if (bundle == NULL) {
        return;
    }
    memset(bundle, 0, sizeof(*bundle));
}

static void hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
    hala_finance_market_data_workflow_session_asset_bundle *bundle,
    const char *diagnostic_code,
    hala_finance_market_data_diagnostic_severity severity,
    const char *message
)
{
    hala_finance_market_data_diagnostic_record *diagnostic;
    if (bundle == NULL || diagnostic_code == NULL || message == NULL) {
        return;
    }
    if (bundle->diagnostic_count >= HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_DIAGNOSTIC_CAPACITY) {
        return;
    }
    diagnostic = &bundle->diagnostics[bundle->diagnostic_count++];
    diagnostic->code = diagnostic_code;
    diagnostic->severity = severity;
    diagnostic->message = message;
    diagnostic->context = NULL;
    diagnostic->context_count = 0U;
}

static void hala_finance_market_data_build_workflow_session_bundle_id(
    char *buffer,
    size_t buffer_capacity,
    const char *workflow_id,
    const char *role_id,
    const char *effective_session_date,
    const char *anchor_date
)
{
    char normalized_workflow[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];
    char normalized_role[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];
    const char *session_token = effective_session_date;

    if (buffer == NULL || buffer_capacity == 0U) {
        return;
    }
    buffer[0] = '\0';
    hala_finance_market_data_normalize_token(workflow_id, normalized_workflow, sizeof(normalized_workflow));
    hala_finance_market_data_normalize_token(role_id, normalized_role, sizeof(normalized_role));
    if (session_token == NULL || session_token[0] == '\0') {
        session_token = anchor_date;
    }
    if (session_token == NULL || session_token[0] == '\0') {
        session_token = "unbound_session";
    }
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, "workflow_session_asset_bundle.");
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, normalized_workflow);
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, ".");
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, normalized_role);
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, ".");
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, session_token);
}

static void hala_finance_market_data_build_workflow_session_asset_path(
    char *buffer,
    size_t buffer_capacity,
    const char *workflow_id,
    const char *role_id,
    const char *effective_session_date
)
{
    char normalized_workflow[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];
    char normalized_role[HALA_FINANCE_MARKET_DATA_NORMALIZED_TOKEN_CAPACITY];
    const char *session_token = effective_session_date;

    if (buffer == NULL || buffer_capacity == 0U) {
        return;
    }
    buffer[0] = '\0';
    hala_finance_market_data_normalize_token(workflow_id, normalized_workflow, sizeof(normalized_workflow));
    hala_finance_market_data_normalize_token(role_id, normalized_role, sizeof(normalized_role));
    if (session_token == NULL || session_token[0] == '\0') {
        session_token = "unbound_session";
    }
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, "market_data_directory/workflow_session_asset_bundle/");
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, normalized_workflow);
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, "/");
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, normalized_role);
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, "/");
    hala_finance_market_data_buffer_append(buffer, buffer_capacity, session_token);
}

static int hala_finance_market_data_workflow_session_bundle_has_catalog_entry(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    const hala_finance_market_data_catalog_entry *catalog_entry
)
{
    size_t index;
    if (bundle == NULL || catalog_entry == NULL) {
        return 0;
    }
    for (index = 0; index < bundle->catalog_entry_count; ++index) {
        if (bundle->catalog_entries[index] == catalog_entry) {
            return 1;
        }
    }
    return 0;
}

static hala_finance_market_data_access_decision hala_finance_market_data_workflow_session_denied_decision(
    const char *entry_id,
    const char *role_id,
    const char *purpose,
    const char *session_date,
    const char *workflow_id,
    const char *requested_format,
    const char *diagnostic_code
)
{
    hala_finance_market_data_access_decision decision;
    decision.authorized = 0;
    decision.requested_entry_id = entry_id;
    decision.role_id = role_id;
    decision.purpose = purpose;
    decision.session_date = session_date;
    decision.matched_grant_id = NULL;
    decision.permission_scope = NULL;
    decision.workflow_id = workflow_id;
    decision.requested_format = requested_format;
    decision.format_contract_id = NULL;
    decision.diagnostic_code = diagnostic_code;
    return decision;
}

static const hala_finance_market_data_exposure_report *hala_finance_market_data_exposure_report_on_or_before(
    const char *session_date
)
{
    if (session_date == NULL) {
        return NULL;
    }
    if (strcmp(g_hala_finance_market_data_exposure_report.asof_date, session_date) <= 0) {
        return &g_hala_finance_market_data_exposure_report;
    }
    return NULL;
}

const hala_finance_market_data_workflow_session_asset_bundle *
hala_finance_market_data_workflow_session_asset_bundle_resolve(
    const char *workflow_id,
    const char *role_id,
    const char *anchor_date
)
{
    hala_finance_market_data_workflow_session_asset_bundle *bundle =
        &g_hala_finance_market_data_workflow_session_asset_bundle;
    hala_finance_market_data_calendar_roll_window roll_window;
    hala_finance_market_data_trading_calendar_workflow_schedule schedule;
    const hala_finance_market_data_workflow_access_profile *profile;
    const hala_finance_market_data_workflow_binding *binding;
    const char *decision_session_date;
    size_t index;

    hala_finance_market_data_workflow_session_asset_bundle_reset(bundle);
    hala_finance_market_data_copy_string(
        bundle->workflow_id_storage,
        sizeof(bundle->workflow_id_storage),
        workflow_id
    );
    hala_finance_market_data_copy_string(bundle->role_id_storage, sizeof(bundle->role_id_storage), role_id);
    hala_finance_market_data_copy_string(
        bundle->anchor_date_storage,
        sizeof(bundle->anchor_date_storage),
        anchor_date
    );
    bundle->workflow_id = bundle->workflow_id_storage;
    bundle->role_id = bundle->role_id_storage;
    bundle->anchor_date = bundle->anchor_date_storage;
    bundle->effective_session_date = NULL;

    roll_window = hala_finance_market_data_trading_calendar_roll_window(anchor_date);
    schedule = hala_finance_market_data_trading_calendar_schedule_workflow(workflow_id, anchor_date);
    profile = hala_finance_market_data_workflow_access_profile_find(workflow_id, role_id);

    if (schedule.workflow_id != NULL) {
        hala_finance_market_data_copy_string(
            bundle->workflow_id_storage,
            sizeof(bundle->workflow_id_storage),
            schedule.workflow_id
        );
    }
    if (profile != NULL) {
        hala_finance_market_data_copy_string(bundle->role_id_storage, sizeof(bundle->role_id_storage), profile->role_id);
    }
    if (schedule.effective_session_date != NULL) {
        hala_finance_market_data_copy_string(
            bundle->effective_session_date_storage,
            sizeof(bundle->effective_session_date_storage),
            schedule.effective_session_date
        );
        bundle->effective_session_date = bundle->effective_session_date_storage;
    }

    bundle->schedule = schedule;
    bundle->schedule.workflow_id = bundle->workflow_id;
    bundle->schedule.anchor_date = bundle->anchor_date;
    bundle->schedule.effective_session_date = bundle->effective_session_date;
    bundle->access_profile = profile;

    binding = hala_finance_market_data_workflow_binding_for_workflow(bundle->workflow_id);
    bundle->served_assets_csv = binding != NULL ? binding->served_assets_csv : NULL;

    hala_finance_market_data_build_workflow_session_bundle_id(
        bundle->bundle_id,
        sizeof(bundle->bundle_id),
        bundle->workflow_id,
        bundle->role_id,
        bundle->effective_session_date,
        bundle->anchor_date
    );
    hala_finance_market_data_build_workflow_session_asset_path(
        bundle->asset_path,
        sizeof(bundle->asset_path),
        bundle->workflow_id,
        bundle->role_id,
        bundle->effective_session_date
    );

    if (roll_window.diagnostic_code != NULL) {
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            roll_window.diagnostic_code,
            strcmp(roll_window.diagnostic_code, "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING") == 0
                ? HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_WARNING
                : HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            strcmp(roll_window.diagnostic_code, "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD") == 0
                ? "workflow session bundle resolved the anchor date by rolling forward to the next session"
                : strcmp(roll_window.diagnostic_code, "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLL_READY") == 0
                      ? "workflow session bundle resolved the anchor date directly to a trading session"
                      : "workflow session bundle could not resolve a trading session for the anchor date"
        );
    }
    if (schedule.diagnostic_code != NULL
        && (roll_window.diagnostic_code == NULL || strcmp(schedule.diagnostic_code, roll_window.diagnostic_code) != 0)) {
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            schedule.diagnostic_code,
            strcmp(schedule.diagnostic_code, "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY") == 0
                ? HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO
                : HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_WARNING,
            strcmp(schedule.diagnostic_code, "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY") == 0
                ? "workflow session bundle resolved a frozen workflow schedule"
                : strcmp(schedule.diagnostic_code, "HALA_FINANCE_MARKET_DATA_WORKFLOW_NOT_FOUND") == 0
                      ? "workflow session bundle could not resolve the requested workflow"
                      : "workflow session bundle resolved only a partial workflow schedule"
        );
    }
    if (profile != NULL) {
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            profile->diagnostic_code,
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "workflow access profile is frozen for the requested workflow and role"
        );
    } else {
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_ACCESS_PROFILE_MISSING",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_WARNING,
            "no frozen workflow access profile matches the requested workflow and role"
        );
    }

    bundle->catalog_entry_count = hala_finance_market_data_catalog_entries_for_workflow_count(bundle->workflow_id);
    if (bundle->catalog_entry_count > HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ENTRY_CAPACITY) {
        bundle->catalog_entry_count = HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ENTRY_CAPACITY;
    }
    for (index = 0; index < bundle->catalog_entry_count; ++index) {
        bundle->catalog_entries[index] = hala_finance_market_data_catalog_entry_for_workflow_at(bundle->workflow_id, index);
    }

    decision_session_date = bundle->effective_session_date != NULL ? bundle->effective_session_date : bundle->anchor_date;
    if (profile != NULL) {
        for (index = 0; index < profile->request_count; ++index) {
            hala_finance_market_data_access_decision decision;
            const hala_finance_market_data_catalog_entry *catalog_entry =
                hala_finance_market_data_catalog_find(profile->requests[index].entry_id);

            if (bundle->effective_session_date == NULL) {
                decision = hala_finance_market_data_workflow_session_denied_decision(
                    profile->requests[index].entry_id,
                    bundle->role_id,
                    profile->requests[index].purpose,
                    decision_session_date,
                    bundle->workflow_id,
                    profile->requests[index].requested_format,
                    "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_MISSING"
                );
            } else if (catalog_entry == NULL) {
                decision = hala_finance_market_data_workflow_session_denied_decision(
                    profile->requests[index].entry_id,
                    bundle->role_id,
                    profile->requests[index].purpose,
                    decision_session_date,
                    bundle->workflow_id,
                    profile->requests[index].requested_format,
                    "HALA_FINANCE_MARKET_DATA_WORKFLOW_ENTRY_NOT_FOUND"
                );
            } else if (hala_finance_market_data_workflow_session_bundle_has_catalog_entry(bundle, catalog_entry) == 0) {
                decision = hala_finance_market_data_workflow_session_denied_decision(
                    catalog_entry->entry_id,
                    bundle->role_id,
                    profile->requests[index].purpose,
                    decision_session_date,
                    bundle->workflow_id,
                    profile->requests[index].requested_format,
                    "HALA_FINANCE_MARKET_DATA_WORKFLOW_ENTRY_NOT_BOUND"
                );
            } else {
                decision = hala_finance_market_data_request_access_for_format(
                    catalog_entry->entry_id,
                    bundle->role_id,
                    profile->requests[index].purpose,
                    decision_session_date,
                    profile->requests[index].requested_format
                );
            }

            bundle->access_decisions[bundle->access_decision_count++] = decision;
            if (decision.authorized != 0) {
                hala_finance_market_data_csv_append_token(
                    bundle->authorized_entry_ids_csv,
                    sizeof(bundle->authorized_entry_ids_csv),
                    decision.requested_entry_id
                );
            } else {
                hala_finance_market_data_csv_append_token(
                    bundle->denied_entry_ids_csv,
                    sizeof(bundle->denied_entry_ids_csv),
                    decision.requested_entry_id
                );
            }
        }
    }

    if (bundle->effective_session_date != NULL
        && hala_finance_market_data_csv_contains_token(bundle->served_assets_csv, "yield_curve_panel_warehouse") != 0) {
        bundle->yield_curve_version = hala_finance_market_data_yield_curve_panel_version_on_or_before(
            bundle->effective_session_date
        );
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_CURVE_VERSION_RESOLVED",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "workflow session bundle resolved the yield curve panel version for the effective session"
        );
    }
    if (hala_finance_market_data_csv_contains_token(bundle->served_assets_csv, "factor_library") != 0) {
        bundle->factor_library = hala_finance_market_data_factor_library_asset_get();
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_LIBRARY_RESOLVED",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "workflow session bundle resolved the factor library for the requested workflow session"
        );
    }
    if (bundle->effective_session_date != NULL
        && hala_finance_market_data_csv_contains_token(bundle->served_assets_csv, "factor_exposure_report") != 0) {
        bundle->factor_exposure_report = hala_finance_market_data_exposure_report_on_or_before(
            bundle->effective_session_date
        );
        if (bundle->factor_exposure_report != NULL) {
            bundle->factor_exposure_report_summary = &g_hala_finance_market_data_exposure_report_summary;
        }
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_REPORT_RESOLVED",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "workflow session bundle resolved the factor exposure report for the effective session"
        );
    }
    if (bundle->factor_library != NULL && bundle->factor_exposure_report != NULL) {
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_FACTOR_BUNDLE_RESOLVED",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "workflow session bundle resolved the factor library and exposure report as one reusable bundle"
        );
    }

    if (bundle->access_decision_count > 0U && bundle->denied_entry_ids_csv[0] == '\0') {
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ASSET_BUNDLE_READY",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_INFO,
            "workflow session asset bundle resolved schedule, permissions, and concrete assets for the requested role"
        );
    } else {
        hala_finance_market_data_workflow_session_asset_bundle_add_diagnostic(
            bundle,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SESSION_ASSET_BUNDLE_PARTIAL",
            HALA_FINANCE_MARKET_DATA_DIAGNOSTIC_SEVERITY_WARNING,
            "workflow session asset bundle resolved only a partial workflow surface"
        );
    }

    return bundle;
}

const hala_finance_market_data_catalog_entry *hala_finance_market_data_workflow_session_asset_bundle_catalog_entry_at(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    size_t index
)
{
    if (bundle == NULL || index >= bundle->catalog_entry_count) {
        return NULL;
    }
    return bundle->catalog_entries[index];
}

const hala_finance_market_data_access_decision *
hala_finance_market_data_workflow_session_asset_bundle_access_decision_at(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    size_t index
)
{
    if (bundle == NULL || index >= bundle->access_decision_count) {
        return NULL;
    }
    return &bundle->access_decisions[index];
}

const hala_finance_market_data_diagnostic_record *hala_finance_market_data_workflow_session_asset_bundle_diagnostic_at(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    size_t index
)
{
    if (bundle == NULL || index >= bundle->diagnostic_count) {
        return NULL;
    }
    return &bundle->diagnostics[index];
}

const hala_finance_market_data_diagnostic_record *hala_finance_market_data_workflow_session_asset_bundle_diagnostic_find(
    const hala_finance_market_data_workflow_session_asset_bundle *bundle,
    const char *diagnostic_code
)
{
    size_t index;
    if (bundle == NULL || diagnostic_code == NULL) {
        return NULL;
    }
    for (index = 0; index < bundle->diagnostic_count; ++index) {
        if (strcmp(bundle->diagnostics[index].code, diagnostic_code) == 0) {
            return &bundle->diagnostics[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_missing_value_repair_policy_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_missing_value_repair_policies);
}

const hala_finance_market_data_missing_value_repair_policy *hala_finance_market_data_missing_value_repair_policy_at(
    size_t index
)
{
    return (const hala_finance_market_data_missing_value_repair_policy *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_missing_value_repair_policies,
        sizeof(g_hala_finance_market_data_missing_value_repair_policies[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_missing_value_repair_policies),
        index
    );
}

size_t hala_finance_market_data_permissioned_tick_feature_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_permissioned_tick_feature_sample);
}

const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_permissioned_tick_feature_sample_at(
    size_t index
)
{
    return (const hala_finance_market_data_permissioned_tick_feature_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_permissioned_tick_feature_sample,
        sizeof(g_hala_finance_market_data_permissioned_tick_feature_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_permissioned_tick_feature_sample),
        index
    );
}

size_t hala_finance_market_data_missing_value_repair_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_missing_value_repair_sample);
}

const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_missing_value_repair_sample_at(
    size_t index
)
{
    hala_finance_market_data_missing_value_repair_ensure_sample();
    return (const hala_finance_market_data_permissioned_tick_feature_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_missing_value_repair_sample,
        sizeof(g_hala_finance_market_data_missing_value_repair_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_missing_value_repair_sample),
        index
    );
}

const hala_finance_market_data_missing_value_repair_summary *hala_finance_market_data_missing_value_repair_summary_get(
    void
)
{
    hala_finance_market_data_missing_value_repair_ensure_sample();
    return &g_hala_finance_market_data_missing_value_repair_summary;
}

size_t hala_finance_market_data_outlier_clipping_policy_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_outlier_clipping_policies);
}

const hala_finance_market_data_outlier_clipping_policy *hala_finance_market_data_outlier_clipping_policy_at(
    size_t index
)
{
    return (const hala_finance_market_data_outlier_clipping_policy *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_outlier_clipping_policies,
        sizeof(g_hala_finance_market_data_outlier_clipping_policies[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_outlier_clipping_policies),
        index
    );
}

size_t hala_finance_market_data_outlier_clipping_input_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_outlier_clipping_input_sample);
}

const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_outlier_clipping_input_sample_at(
    size_t index
)
{
    hala_finance_market_data_outlier_clipping_ensure_sample();
    return (const hala_finance_market_data_permissioned_tick_feature_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_outlier_clipping_input_sample,
        sizeof(g_hala_finance_market_data_outlier_clipping_input_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_outlier_clipping_input_sample),
        index
    );
}

size_t hala_finance_market_data_outlier_clipping_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_outlier_clipping_sample);
}

const hala_finance_market_data_permissioned_tick_feature_row *hala_finance_market_data_outlier_clipping_sample_at(
    size_t index
)
{
    hala_finance_market_data_outlier_clipping_ensure_sample();
    return (const hala_finance_market_data_permissioned_tick_feature_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_outlier_clipping_sample,
        sizeof(g_hala_finance_market_data_outlier_clipping_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_outlier_clipping_sample),
        index
    );
}

const hala_finance_market_data_outlier_clipping_summary *hala_finance_market_data_outlier_clipping_summary_get(void)
{
    hala_finance_market_data_outlier_clipping_ensure_sample();
    return &g_hala_finance_market_data_outlier_clipping_summary;
}

size_t hala_finance_market_data_corporate_action_event_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_events);
}

const hala_finance_market_data_corporate_action_event *hala_finance_market_data_corporate_action_event_at(
    size_t index
)
{
    return (const hala_finance_market_data_corporate_action_event *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_corporate_action_events,
        sizeof(g_hala_finance_market_data_corporate_action_events[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_events),
        index
    );
}

const hala_finance_market_data_corporate_action_event *hala_finance_market_data_corporate_action_event_find(
    const char *event_id
)
{
    size_t index;
    if (event_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_events);
         ++index) {
        if (strcmp(g_hala_finance_market_data_corporate_action_events[index].event_id, event_id) == 0) {
            return &g_hala_finance_market_data_corporate_action_events[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_corporate_action_price_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_price_sample);
}

const hala_finance_market_data_corporate_action_price_row *hala_finance_market_data_corporate_action_price_sample_at(
    size_t index
)
{
    return (const hala_finance_market_data_corporate_action_price_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_corporate_action_price_sample,
        sizeof(g_hala_finance_market_data_corporate_action_price_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_price_sample),
        index
    );
}

size_t hala_finance_market_data_corporate_action_adjusted_reference_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_adjusted_reference);
}

const hala_finance_market_data_corporate_action_adjusted_row *
hala_finance_market_data_corporate_action_adjusted_reference_at(size_t index)
{
    return (const hala_finance_market_data_corporate_action_adjusted_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_corporate_action_adjusted_reference,
        sizeof(g_hala_finance_market_data_corporate_action_adjusted_reference[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_adjusted_reference),
        index
    );
}

size_t hala_finance_market_data_corporate_action_adjusted_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_adjusted_sample);
}

const hala_finance_market_data_corporate_action_adjusted_row *hala_finance_market_data_corporate_action_adjusted_sample_at(
    size_t index
)
{
    hala_finance_market_data_corporate_action_adjustment_ensure_sample();
    return (const hala_finance_market_data_corporate_action_adjusted_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_corporate_action_adjusted_sample,
        sizeof(g_hala_finance_market_data_corporate_action_adjusted_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_corporate_action_adjusted_sample),
        index
    );
}

const hala_finance_market_data_corporate_action_adjustment_summary *
hala_finance_market_data_corporate_action_adjustment_summary_get(void)
{
    hala_finance_market_data_corporate_action_adjustment_ensure_sample();
    return &g_hala_finance_market_data_corporate_action_adjustment_summary;
}

size_t hala_finance_market_data_volatility_surface_node_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_nodes);
}

const hala_finance_market_data_volatility_surface_node *hala_finance_market_data_volatility_surface_node_at(
    size_t index
)
{
    return (const hala_finance_market_data_volatility_surface_node *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_volatility_surface_nodes,
        sizeof(g_hala_finance_market_data_volatility_surface_nodes[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_nodes),
        index
    );
}

size_t hala_finance_market_data_volatility_surface_query_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_query_sample);
}

const hala_finance_market_data_volatility_surface_query *hala_finance_market_data_volatility_surface_query_sample_at(
    size_t index
)
{
    return (const hala_finance_market_data_volatility_surface_query *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_volatility_surface_query_sample,
        sizeof(g_hala_finance_market_data_volatility_surface_query_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_query_sample),
        index
    );
}

size_t hala_finance_market_data_volatility_surface_interpolated_reference_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_interpolated_reference);
}

const hala_finance_market_data_volatility_surface_interpolated_row *
hala_finance_market_data_volatility_surface_interpolated_reference_at(size_t index)
{
    return (const hala_finance_market_data_volatility_surface_interpolated_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_volatility_surface_interpolated_reference,
        sizeof(g_hala_finance_market_data_volatility_surface_interpolated_reference[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_interpolated_reference),
        index
    );
}

size_t hala_finance_market_data_volatility_surface_interpolated_sample_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_interpolated_sample);
}

const hala_finance_market_data_volatility_surface_interpolated_row *
hala_finance_market_data_volatility_surface_interpolated_sample_at(size_t index)
{
    hala_finance_market_data_volatility_surface_interpolation_ensure_sample();
    return (const hala_finance_market_data_volatility_surface_interpolated_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_volatility_surface_interpolated_sample,
        sizeof(g_hala_finance_market_data_volatility_surface_interpolated_sample[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_volatility_surface_interpolated_sample),
        index
    );
}

const hala_finance_market_data_volatility_surface_interpolation_summary *
hala_finance_market_data_volatility_surface_interpolation_summary_get(void)
{
    hala_finance_market_data_volatility_surface_interpolation_ensure_sample();
    return &g_hala_finance_market_data_volatility_surface_interpolation_summary;
}

const hala_finance_market_data_monte_carlo_pricing_task_ticket *
hala_finance_market_data_monte_carlo_pricing_task_ticket_get(void)
{
    return &g_hala_finance_market_data_monte_carlo_pricing_task_ticket;
}

size_t hala_finance_market_data_greeks_result_row_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_greeks_result_rows);
}

const hala_finance_market_data_greeks_result_row *hala_finance_market_data_greeks_result_row_at(size_t index)
{
    hala_finance_market_data_monte_carlo_pricing_ensure_sample();
    return (const hala_finance_market_data_greeks_result_row *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_greeks_result_rows,
        sizeof(g_hala_finance_market_data_greeks_result_rows[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_greeks_result_rows),
        index
    );
}

const hala_finance_market_data_greeks_result_warehouse *
hala_finance_market_data_greeks_result_warehouse_get(void)
{
    hala_finance_market_data_monte_carlo_pricing_ensure_sample();
    return &g_hala_finance_market_data_greeks_result_warehouse;
}

const hala_finance_market_data_monte_carlo_pricing_summary *
hala_finance_market_data_monte_carlo_pricing_summary_get(void)
{
    hala_finance_market_data_monte_carlo_pricing_ensure_sample();
    return &g_hala_finance_market_data_monte_carlo_pricing_summary;
}

size_t hala_finance_market_data_promotion_rule_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_rules);
}

const hala_finance_market_data_promotion_rule *hala_finance_market_data_promotion_rule_at(size_t index)
{
    return (const hala_finance_market_data_promotion_rule *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_promotion_rules,
        sizeof(g_hala_finance_market_data_promotion_rules[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_rules),
        index
    );
}

const hala_finance_market_data_promotion_rule *hala_finance_market_data_promotion_rule_find(const char *lane_id)
{
    size_t index;
    if (lane_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_rules); ++index) {
        if (strcmp(g_hala_finance_market_data_promotion_rules[index].lane_id, lane_id) == 0) {
            return &g_hala_finance_market_data_promotion_rules[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_promotion_status_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_statuses);
}

const hala_finance_market_data_promotion_status *hala_finance_market_data_promotion_status_at(size_t index)
{
    return (const hala_finance_market_data_promotion_status *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_promotion_statuses,
        sizeof(g_hala_finance_market_data_promotion_statuses[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_statuses),
        index
    );
}

const hala_finance_market_data_promotion_status *hala_finance_market_data_promotion_status_find(const char *lane_id)
{
    size_t index;
    if (lane_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_promotion_statuses); ++index) {
        if (strcmp(g_hala_finance_market_data_promotion_statuses[index].lane_id, lane_id) == 0) {
            return &g_hala_finance_market_data_promotion_statuses[index];
        }
    }
    return NULL;
}

size_t hala_finance_market_data_acceptance_case_count(void)
{
    return HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_cases);
}

const hala_finance_market_data_acceptance_case *hala_finance_market_data_acceptance_case_at(size_t index)
{
    return (const hala_finance_market_data_acceptance_case *)hala_finance_market_data_struct_at(
        g_hala_finance_market_data_acceptance_cases,
        sizeof(g_hala_finance_market_data_acceptance_cases[0]),
        HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_cases),
        index
    );
}

const hala_finance_market_data_acceptance_case *hala_finance_market_data_acceptance_case_find(const char *case_id)
{
    size_t index;
    if (case_id == NULL) {
        return NULL;
    }
    for (index = 0; index < HALA_FINANCE_MARKET_DATA_ARRAY_COUNT(g_hala_finance_market_data_acceptance_cases); ++index) {
        if (strcmp(g_hala_finance_market_data_acceptance_cases[index].case_id, case_id) == 0) {
            return &g_hala_finance_market_data_acceptance_cases[index];
        }
    }
    return NULL;
}
