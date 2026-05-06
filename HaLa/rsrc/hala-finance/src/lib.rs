//! HaLa Finance — Option pricing, risk metrics, portfolio optimization

use std::cmp::Ordering;
use std::collections::BTreeSet;
use std::f64::consts::PI;

fn erf_approx(x: f64) -> f64 {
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
fn norm_cdf(x: f64) -> f64 {
    0.5 * (1.0 + erf_approx(x / 2.0f64.sqrt()))
}
fn norm_pdf(x: f64) -> f64 {
    (-0.5 * x * x).exp() / (2.0 * PI).sqrt()
}

pub fn black_scholes_call(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> f64 {
    let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
    let d2 = d1 - sigma * t.sqrt();
    s * norm_cdf(d1) - k * (-r * t).exp() * norm_cdf(d2)
}

pub fn black_scholes_put(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> f64 {
    let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
    let d2 = d1 - sigma * t.sqrt();
    k * (-r * t).exp() * norm_cdf(-d2) - s * norm_cdf(-d1)
}

pub struct Greeks {
    pub delta: f64,
    pub gamma: f64,
    pub theta: f64,
    pub vega: f64,
    pub rho: f64,
}

pub fn greeks_call(s: f64, k: f64, r: f64, sigma: f64, t: f64) -> Greeks {
    let d1 = ((s / k).ln() + (r + 0.5 * sigma * sigma) * t) / (sigma * t.sqrt());
    let d2 = d1 - sigma * t.sqrt();
    Greeks {
        delta: norm_cdf(d1),
        gamma: norm_pdf(d1) / (s * sigma * t.sqrt()),
        theta: -(s * norm_pdf(d1) * sigma) / (2.0 * t.sqrt())
            - r * k * (-r * t).exp() * norm_cdf(d2),
        vega: s * norm_pdf(d1) * t.sqrt(),
        rho: k * t * (-r * t).exp() * norm_cdf(d2),
    }
}

pub fn implied_volatility_call(price: f64, s: f64, k: f64, r: f64, t: f64, tol: f64) -> f64 {
    let mut lo = 0.001;
    let mut hi = 5.0;
    for _ in 0..100 {
        let mid = (lo + hi) / 2.0;
        let p = black_scholes_call(s, k, r, mid, t);
        if (p - price).abs() < tol {
            return mid;
        }
        if p < price {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    (lo + hi) / 2.0
}

pub fn binomial_option(
    s: f64,
    k: f64,
    r: f64,
    sigma: f64,
    t: f64,
    n: usize,
    is_call: bool,
    is_american: bool,
) -> f64 {
    let dt = t / n as f64;
    let u = (sigma * dt.sqrt()).exp();
    let d = 1.0 / u;
    let p = ((r * dt).exp() - d) / (u - d);
    let disc = (-r * dt).exp();
    let mut prices = vec![0.0; n + 1];
    for i in 0..=n {
        let st = s * u.powi(i as i32) * d.powi((n - i) as i32);
        prices[i] = if is_call {
            (st - k).max(0.0)
        } else {
            (k - st).max(0.0)
        };
    }
    for step in (0..n).rev() {
        for i in 0..=step {
            prices[i] = disc * (p * prices[i + 1] + (1.0 - p) * prices[i]);
            if is_american {
                let st = s * u.powi(i as i32) * d.powi((step - i) as i32);
                let intrinsic = if is_call {
                    (st - k).max(0.0)
                } else {
                    (k - st).max(0.0)
                };
                prices[i] = prices[i].max(intrinsic);
            }
        }
    }
    prices[0]
}

pub fn sharpe_ratio(returns: &[f64], risk_free: f64) -> f64 {
    let n = returns.len() as f64;
    let mean = returns.iter().sum::<f64>() / n;
    let std = (returns.iter().map(|r| (r - mean).powi(2)).sum::<f64>() / (n - 1.0)).sqrt();
    if std < 1e-15 {
        return 0.0;
    }
    (mean - risk_free) / std
}

pub fn sortino_ratio(returns: &[f64], risk_free: f64) -> f64 {
    let n = returns.len() as f64;
    let mean = returns.iter().sum::<f64>() / n;
    let downside: f64 = returns
        .iter()
        .map(|r| (r - risk_free).min(0.0).powi(2))
        .sum::<f64>()
        / n;
    if downside < 1e-15 {
        return 0.0;
    }
    (mean - risk_free) / downside.sqrt()
}

pub fn max_drawdown(prices: &[f64]) -> f64 {
    let mut peak = prices[0];
    let mut max_dd = 0.0;
    for &p in prices {
        if p > peak {
            peak = p;
        }
        let dd = (peak - p) / peak;
        if dd > max_dd {
            max_dd = dd;
        }
    }
    max_dd
}

pub fn var_historical(returns: &[f64], confidence: f64) -> f64 {
    let mut sorted = returns.to_vec();
    sorted.sort_by(|a, b| a.partial_cmp(b).unwrap());
    let idx = ((1.0 - confidence) * sorted.len() as f64) as usize;
    -sorted[idx]
}

pub fn npv(rate: f64, cashflows: &[f64]) -> f64 {
    cashflows
        .iter()
        .enumerate()
        .map(|(i, &cf)| cf / (1.0 + rate).powi(i as i32))
        .sum()
}

pub fn irr(cashflows: &[f64], tol: f64) -> f64 {
    let mut lo = -0.5;
    let mut hi = 5.0;
    for _ in 0..200 {
        let mid = (lo + hi) / 2.0;
        let v = npv(mid, cashflows);
        if v.abs() < tol {
            return mid;
        }
        if v > 0.0 {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    (lo + hi) / 2.0
}

pub fn portfolio_return(weights: &[f64], returns: &[f64]) -> f64 {
    weights.iter().zip(returns.iter()).map(|(w, r)| w * r).sum()
}

pub fn portfolio_variance(weights: &[f64], cov_matrix: &[Vec<f64>]) -> f64 {
    let n = weights.len();
    let mut var = 0.0;
    for i in 0..n {
        for j in 0..n {
            var += weights[i] * weights[j] * cov_matrix[i][j];
        }
    }
    var
}

pub fn geometric_brownian_motion(
    s0: f64,
    mu: f64,
    sigma: f64,
    dt: f64,
    n_steps: usize,
    seed: u64,
) -> Vec<f64> {
    let mut rng_state = seed.wrapping_add(1);
    let mut rng = || -> f64 {
        rng_state ^= rng_state << 13;
        rng_state ^= rng_state >> 7;
        rng_state ^= rng_state << 17;
        (rng_state >> 11) as f64 / (1u64 << 53) as f64
    };
    let mut path = vec![s0];
    let sqrt_dt = dt.sqrt();
    for _ in 0..n_steps {
        let u1 = rng().max(1e-15);
        let u2 = rng();
        let z = (-2.0 * u1.ln()).sqrt() * (2.0 * PI * u2).cos();
        let s = path.last().unwrap();
        path.push(s * ((mu - 0.5 * sigma * sigma) * dt + sigma * sqrt_dt * z).exp());
    }
    path
}

pub const HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET: &str = "P1-FIN-MARKET-DATA-001";
pub const HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION: u32 = 1;
pub const HALA_FINANCE_MARKET_DATA_VERSION_TAG: &str = "hala.finance.market_data.foundation.v1";
pub const HALA_FINANCE_MARKET_DATA_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/market_data_foundation_freeze.json");
pub const HALA_FINANCE_MARKET_DATA_CATALOG_ASSET_JSON: &str =
    include_str!("../assets/market_data_catalog_asset.json");
pub const HALA_FINANCE_MARKET_DATA_DIRECTORY_ARCHIVE_MANIFEST_JSON: &str =
    include_str!("../assets/market_data_directory_archive_manifest_asset.json");
pub const HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_REGISTRY_JSON: &str =
    include_str!("../assets/dataset_access_grant_registry_asset.json");
pub const HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_JSON: &str =
    include_str!("../assets/market_data_access_strategy_registry_asset.json");
pub const HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_REPORT_JSON: &str =
    include_str!("../assets/market_data_foundation_readiness.json");
pub const HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_JSON: &str =
    include_str!("../assets/market_data_first_usable_readiness.json");
pub const HALA_FINANCE_MARKET_DATA_GOVERNANCE_FREEZE_JSON: &str =
    include_str!("../assets/market_data_governance_freeze_asset.json");
pub const HALA_FINANCE_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_JSON: &str =
    include_str!("../assets/market_data_directory_refresh_bundle_asset.json");
pub const HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_JSON: &str =
    include_str!("../assets/trading_calendar_schedule_feedback_bundle.json");
pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_TRACE_BUNDLE_JSON: &str =
    include_str!("../assets/yield_curve_panel_trace_bundle_asset.json");
pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_WAREHOUSE_JSON: &str =
    include_str!("../assets/yield_curve_panel_warehouse_asset.json");
pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_BRIDGE_VALIDATION_JSON: &str =
    include_str!("../assets/yield_curve_fitting_bridge_validation_asset.json");
pub const HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_BENCHMARK_JSON: &str =
    include_str!("../assets/corporate_action_adjustment_benchmark_asset.json");
pub const HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_INTERPOLATION_BENCHMARK_JSON: &str =
    include_str!("../assets/volatility_surface_interpolation_benchmark_asset.json");
pub const HALA_FINANCE_MARKET_DATA_OPTION_RESEARCH_US_EQUITY_SURFACE_JSON: &str =
    include_str!("../assets/option_research_us_equity_surface_asset.json");
pub const HALA_FINANCE_MARKET_DATA_FIXED_INCOME_CNY_CURVE_PACK_JSON: &str =
    include_str!("../assets/fixed_income_cny_curve_pack_asset.json");
pub const HALA_FINANCE_MARKET_DATA_PERMISSIONED_TICK_TO_FEATURE_PIPELINE_JSON: &str =
    include_str!("../assets/permissioned_tick_to_feature_pipeline_asset.json");
pub const HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_TRACE_BUNDLE_JSON: &str =
    include_str!("../assets/factor_library_trace_bundle_asset.json");
pub const HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURE_REPORT_TRACE_BUNDLE_JSON: &str =
    include_str!("../assets/factor_exposure_report_trace_bundle_asset.json");
pub const HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_ASSET_JSON: &str =
    include_str!("../assets/factor_library_asset.json");
pub const HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURE_REPORT_JSON: &str =
    include_str!("../assets/factor_exposure_report_asset.json");
pub const HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_EXPOSURE_BUNDLE_JSON: &str =
    include_str!("../assets/factor_library_exposure_bundle_asset.json");
pub const HALA_FINANCE_MARKET_DATA_MONTE_CARLO_PRICING_BENCHMARK_JSON: &str =
    include_str!("../assets/monte_carlo_pricing_benchmark_asset.json");
pub const HALA_FINANCE_MARKET_DATA_GREEKS_RESULT_WAREHOUSE_JSON: &str =
    include_str!("../assets/greeks_result_warehouse_asset.json");

pub const HALA_FINANCE_MARKET_DATA_FOUNDATION_READINESS_ASSET: &str =
    "foundation_readiness/market_data_foundation_readiness";
pub const HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_ASSET: &str =
    "first_usable_readiness/market_data_first_usable_readiness";
pub const HALA_FINANCE_MARKET_DATA_GOVERNANCE_FREEZE_ASSET: &str =
    "foundation_readiness/market_data_governance_freeze";

pub const HALA_FINANCE_MARKET_DATA_PUBLIC_CAPABILITIES: [&str; 12] = [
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
    "market_data_foundation_packet",
];

pub const HALA_FINANCE_MARKET_DATA_INTERNAL_VALIDATION_CAPABILITIES: [&str; 12] = [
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
    "external_bridge_exit_plan",
];

pub const HALA_FINANCE_MARKET_DATA_RUNTIME_ALIGNMENT: [&str; 7] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "optim.autodiff",
    "scheduler.simd_gpu_dispatch",
];

pub const HALA_FINANCE_MARKET_DATA_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataSharedFoundationAlignment {
    pub key: &'static str,
    pub value: &'static str,
}

pub const HALA_FINANCE_MARKET_DATA_SHARED_FOUNDATION_ALIGNMENT:
    [HalaFinanceMarketDataSharedFoundationAlignment; 6] = [
    HalaFinanceMarketDataSharedFoundationAlignment {
        key: "runtime_error_model",
        value: "hala.core.foundation.DiagnosticRecord",
    },
    HalaFinanceMarketDataSharedFoundationAlignment {
        key: "allocator_and_object_pool",
        value: "shared reusable market-data cache groups",
    },
    HalaFinanceMarketDataSharedFoundationAlignment {
        key: "array_tensor_sparse_container",
        value: "columnar assets plus sparse diagnostics tags",
    },
    HalaFinanceMarketDataSharedFoundationAlignment {
        key: "numeric_special_core",
        value: "self-owned curve and surface baseline without private exception semantics",
    },
    HalaFinanceMarketDataSharedFoundationAlignment {
        key: "optim_and_autodiff",
        value: "curve fitting and calibration escalation target",
    },
    HalaFinanceMarketDataSharedFoundationAlignment {
        key: "task_scheduler_simd_gpu",
        value: "single scheduling and hardware promotion policy",
    },
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaFinanceMarketDataStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaFinanceMarketDataCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub object_type: &'static str,
    pub commitment: HalaFinanceMarketDataCommitmentLevel,
    pub primary_workflow: &'static str,
    pub workspace_target: &'static str,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: HalaFinanceMarketDataCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataDatasetAccessGrant {
    pub grant_id: &'static str,
    pub entry_id: &'static str,
    pub role_id: &'static str,
    pub purpose: &'static str,
    pub permission_scope: &'static str,
    pub workflow_id: &'static str,
    pub valid_from: &'static str,
    pub valid_until: &'static str,
    pub workspace_target: &'static str,
    pub diagnostic_asset: &'static str,
    pub lineage_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataFactorExposure {
    pub factor_id: &'static str,
    pub net_exposure: f64,
    pub gross_exposure: f64,
    pub diagnostic_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataPromotionRule {
    pub lane_id: &'static str,
    pub display_name: &'static str,
    pub current_commitment: HalaFinanceMarketDataCommitmentLevel,
    pub target_commitment: HalaFinanceMarketDataCommitmentLevel,
    pub stage_target: HalaFinanceMarketDataStage,
    pub required_acceptance_case: &'static str,
    pub required_gate: &'static str,
    pub exit_condition: &'static str,
    pub diagnostics_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataAccessDecision {
    pub authorized: bool,
    pub matched_grant_id: Option<&'static str>,
    pub permission_scope: Option<&'static str>,
    pub workflow_id: Option<&'static str>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataDatasetAccessGrantRegistry {
    pub asset_id: &'static str,
    pub asset_path: &'static str,
    pub grants: &'static [HalaFinanceMarketDataDatasetAccessGrant],
    pub workflow_bindings: &'static [&'static str],
    pub covered_entries: &'static [&'static str],
    pub uncovered_entries: &'static [&'static str],
    pub roles: &'static [&'static str],
    pub permission_scopes: &'static [&'static str],
    pub audit_asset: &'static str,
    pub grant_count: usize,
    pub covered_entry_count: usize,
    pub role_count: usize,
    pub permission_scope_count: usize,
    pub catalog_entry_coverage_ratio: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataAccessStrategyContract {
    pub strategy_id: &'static str,
    pub workflow_id: &'static str,
    pub role_id: &'static str,
    pub workflow_binding_id: &'static str,
    pub access_profile_id: &'static str,
    pub calendar_id: &'static str,
    pub directory_asset_id: &'static str,
    pub access_registry_id: &'static str,
    pub required_objects: &'static [&'static str],
    pub workflow_outputs: &'static [&'static str],
    pub required_permission_scopes: &'static [&'static str],
    pub requested_entry_ids: &'static [&'static str],
    pub requested_purposes: &'static [&'static str],
    pub served_assets: &'static [&'static str],
    pub workspace_target: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataAccessStrategyRegistry {
    pub asset_id: &'static str,
    pub asset_path: &'static str,
    pub strategies: &'static [HalaFinanceMarketDataAccessStrategyContract],
    pub workflow_ids: &'static [&'static str],
    pub role_ids: &'static [&'static str],
    pub calendar_ids: &'static [&'static str],
    pub access_registry_id: &'static str,
    pub workflow_coverage_ratio: f64,
    pub audit_asset: &'static str,
    pub strategy_count: usize,
    pub workflow_count: usize,
    pub role_count: usize,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataDirectoryArchiveManifest {
    pub asset_id: &'static str,
    pub asset_path: &'static str,
    pub catalog_asset_path: &'static str,
    pub comparison_keys: &'static [&'static str],
    pub archive_formats: &'static [&'static str],
    pub workspace_targets: &'static [&'static str],
    pub entry_count: usize,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataAssetSnapshot {
    pub snapshot_id: &'static str,
    pub asset_path: Option<&'static str>,
    pub source_path: &'static str,
    pub json_payload: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataCatalogAsset {
    pub asset_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub comparison_keys: &'static [&'static str],
    pub archive_formats: &'static [&'static str],
    pub workspace_targets: &'static [&'static str],
    pub entry_count: usize,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataCalendarSession {
    pub session_date: &'static str,
    pub open_time: &'static str,
    pub close_time: &'static str,
    pub session_kind: &'static str,
    pub settlement_cutoff: &'static str,
    pub timezone: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
    pub workflow_id: &'static str,
    pub effective_session_date: Option<&'static str>,
    pub previous_session_date: Option<&'static str>,
    pub next_session_date: Option<&'static str>,
    pub settlement_cutoff: Option<&'static str>,
    pub workspace_target: Option<&'static str>,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataYieldCurvePanelVersion {
    pub version_id: &'static str,
    pub asof_date: &'static str,
    pub source_batch: &'static str,
    pub diagnostic_status: &'static str,
    pub lineage_hash: &'static str,
    pub storage_layout: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataYieldCurvePanelDiagnosticsSummary {
    pub warehouse_id: &'static str,
    pub latest_version_id: &'static str,
    pub total_version_count: usize,
    pub passing_version_count: usize,
    pub warning_version_count: usize,
    pub failing_version_count: usize,
    pub metadata_asset: &'static str,
    pub diagnostics_asset: &'static str,
    pub lineage_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataYieldCurveFittingQuote {
    pub quote_id: &'static str,
    pub workflow_id: &'static str,
    pub version_id: &'static str,
    pub tenor_years: f64,
    pub zero_rate_percent: f64,
    pub source_asset: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataYieldCurveFittingQuery {
    pub query_id: &'static str,
    pub tenor_years: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataYieldCurveFittedRow {
    pub query_id: &'static str,
    pub workflow_id: &'static str,
    pub version_id: &'static str,
    pub tenor_years: f64,
    pub fitted_zero_rate_percent: f64,
    pub discount_factor: f64,
    pub lower_anchor_tenor_years: f64,
    pub upper_anchor_tenor_years: f64,
    pub interpolation_mode: &'static str,
    pub cross_workflow_delta_gap_bps: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataYieldCurveFittingSummary {
    pub lane_id: &'static str,
    pub acceptance_case_id: &'static str,
    pub sample_asset: &'static str,
    pub version_id: &'static str,
    pub workflow_count: usize,
    pub quote_count: usize,
    pub query_count: usize,
    pub fitted_row_count: usize,
    pub exact_match_count: usize,
    pub interpolated_count: usize,
    pub min_fitted_zero_rate_percent: f64,
    pub max_fitted_zero_rate_percent: f64,
    pub min_discount_factor: f64,
    pub max_discount_factor: f64,
    pub max_abs_reference_error_bps: f64,
    pub max_cross_workflow_delta_gap_bps: f64,
    pub threshold_bps: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFinanceMarketDataYieldCurveFittingResult {
    pub fitted_rows: Vec<HalaFinanceMarketDataYieldCurveFittedRow>,
    pub summary: HalaFinanceMarketDataYieldCurveFittingSummary,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataExposureReportSummary {
    pub report_id: &'static str,
    pub factor_set_id: &'static str,
    pub universe_id: &'static str,
    pub factor_count: usize,
    pub watch_factor_count: usize,
    pub largest_abs_exposure: f64,
    pub diagnostics_asset: &'static str,
    pub lineage_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataMissingValueRepairPolicy {
    pub field_name: &'static str,
    pub primary_strategy: &'static str,
    pub fallback_strategy: &'static str,
    pub baseline_source: &'static str,
    pub reset_scope: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataPermissionedTickFeatureRow {
    pub row_id: &'static str,
    pub session_date: &'static str,
    pub bucket_start: &'static str,
    pub instrument_id: &'static str,
    pub permission_scope: &'static str,
    pub last_price: Option<f64>,
    pub spread_bps: Option<f64>,
    pub volume_ratio_5m: Option<f64>,
    pub microprice_bias: Option<f64>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataMissingValueRepairSummary {
    pub lane_id: &'static str,
    pub acceptance_case_id: &'static str,
    pub sample_asset: &'static str,
    pub row_count: usize,
    pub field_count: usize,
    pub missing_before_count: usize,
    pub repaired_count: usize,
    pub unresolved_count: usize,
    pub forward_fill_count: usize,
    pub backward_fill_count: usize,
    pub baseline_fill_count: usize,
    pub repaired_ratio: f64,
    pub unresolved_ratio: f64,
    pub primary_strategy: &'static str,
    pub fallback_strategy: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFinanceMarketDataMissingValueRepairResult {
    pub repaired_rows: Vec<HalaFinanceMarketDataPermissionedTickFeatureRow>,
    pub summary: HalaFinanceMarketDataMissingValueRepairSummary,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataOutlierClippingPolicy {
    pub field_name: &'static str,
    pub detector: &'static str,
    pub lower_strategy: &'static str,
    pub upper_strategy: &'static str,
    pub mad_multiplier: f64,
    pub min_scale: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataOutlierClippingSummary {
    pub lane_id: &'static str,
    pub acceptance_case_id: &'static str,
    pub sample_asset: &'static str,
    pub row_count: usize,
    pub field_count: usize,
    pub clipped_count: usize,
    pub lower_clipped_count: usize,
    pub upper_clipped_count: usize,
    pub unchanged_count: usize,
    pub clipped_ratio: f64,
    pub detector: &'static str,
    pub fallback_scale_policy: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFinanceMarketDataOutlierClippingResult {
    pub clipped_rows: Vec<HalaFinanceMarketDataPermissionedTickFeatureRow>,
    pub summary: HalaFinanceMarketDataOutlierClippingSummary,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataCorporateActionEvent {
    pub event_id: &'static str,
    pub instrument_id: &'static str,
    pub ex_date: &'static str,
    pub action_type: &'static str,
    pub ratio_numerator: f64,
    pub ratio_denominator: f64,
    pub cash_amount: f64,
    pub currency: &'static str,
    pub reference_session_date: &'static str,
    pub reference_close_price: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataCorporateActionPriceRow {
    pub row_id: &'static str,
    pub session_date: &'static str,
    pub instrument_id: &'static str,
    pub close_price: f64,
    pub volume: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataCorporateActionAdjustedRow {
    pub row_id: &'static str,
    pub session_date: &'static str,
    pub instrument_id: &'static str,
    pub raw_close_price: f64,
    pub adjusted_close_price: f64,
    pub raw_volume: f64,
    pub adjusted_volume: f64,
    pub cumulative_price_factor: f64,
    pub cumulative_volume_factor: f64,
    pub applied_event_count: usize,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataCorporateActionAdjustmentSummary {
    pub lane_id: &'static str,
    pub acceptance_case_id: &'static str,
    pub sample_asset: &'static str,
    pub event_count: usize,
    pub raw_row_count: usize,
    pub adjusted_row_count: usize,
    pub split_event_count: usize,
    pub cash_dividend_event_count: usize,
    pub rows_with_adjustments: usize,
    pub max_applied_event_count: usize,
    pub min_cumulative_price_factor: f64,
    pub max_cumulative_price_factor: f64,
    pub min_cumulative_volume_factor: f64,
    pub max_cumulative_volume_factor: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFinanceMarketDataCorporateActionAdjustmentResult {
    pub adjusted_rows: Vec<HalaFinanceMarketDataCorporateActionAdjustedRow>,
    pub summary: HalaFinanceMarketDataCorporateActionAdjustmentSummary,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataVolatilitySurfaceNode {
    pub surface_id: &'static str,
    pub asof_date: &'static str,
    pub underlying_id: &'static str,
    pub tenor_years: f64,
    pub moneyness: f64,
    pub implied_vol: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataVolatilitySurfaceQuery {
    pub query_id: &'static str,
    pub surface_id: &'static str,
    pub tenor_years: f64,
    pub moneyness: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow {
    pub query_id: &'static str,
    pub surface_id: &'static str,
    pub tenor_years: f64,
    pub moneyness: f64,
    pub interpolated_vol: f64,
    pub lower_tenor_years: f64,
    pub upper_tenor_years: f64,
    pub lower_moneyness: f64,
    pub upper_moneyness: f64,
    pub interpolation_mode: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataVolatilitySurfaceInterpolationSummary {
    pub lane_id: &'static str,
    pub acceptance_case_id: &'static str,
    pub sample_asset: &'static str,
    pub node_count: usize,
    pub query_count: usize,
    pub tenor_bucket_count: usize,
    pub moneyness_bucket_count: usize,
    pub exact_match_count: usize,
    pub linear_tenor_count: usize,
    pub linear_moneyness_count: usize,
    pub bilinear_count: usize,
    pub min_interpolated_vol: f64,
    pub max_interpolated_vol: f64,
    pub max_abs_error: f64,
    pub max_relative_error: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFinanceMarketDataVolatilitySurfaceInterpolationResult {
    pub interpolated_rows: Vec<HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow>,
    pub summary: HalaFinanceMarketDataVolatilitySurfaceInterpolationSummary,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataMonteCarloPricingTaskTicket {
    pub ticket_id: &'static str,
    pub workflow_id: &'static str,
    pub scenario_id: &'static str,
    pub underlying_id: &'static str,
    pub curve_query_id: &'static str,
    pub curve_workflow_id: &'static str,
    pub curve_version_id: &'static str,
    pub factor_report_id: &'static str,
    pub volatility_surface_id: &'static str,
    pub volatility_query_id: &'static str,
    pub option_type: &'static str,
    pub exercise_style: &'static str,
    pub valuation_date: &'static str,
    pub maturity_years: f64,
    pub spot: f64,
    pub strike: f64,
    pub risk_free_rate_percent: f64,
    pub implied_vol: f64,
    pub simulation_count: usize,
    pub time_step_count: usize,
    pub antithetic: bool,
    pub rng_seed: u64,
    pub confidence_level: f64,
    pub input_assets: &'static [&'static str],
    pub report_asset: &'static str,
    pub diagnostics_asset: &'static str,
    pub lineage_asset: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataGreeksResultRow {
    pub greek_id: &'static str,
    pub estimate: f64,
    pub analytic_reference: f64,
    pub std_error: f64,
    pub abs_error: f64,
    pub relative_error: f64,
    pub bump_size: f64,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataGreeksResultWarehouse {
    pub warehouse_id: &'static str,
    pub ticket_id: &'static str,
    pub workflow_id: &'static str,
    pub row_count: usize,
    pub report_asset: &'static str,
    pub diagnostics_asset: &'static str,
    pub lineage_asset: &'static str,
    pub archive_asset: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataMonteCarloPricingSummary {
    pub lane_id: &'static str,
    pub acceptance_case_id: &'static str,
    pub sample_asset: &'static str,
    pub simulation_count: usize,
    pub antithetic_pair_count: usize,
    pub time_step_count: usize,
    pub rng_seed: u64,
    pub confidence_level: f64,
    pub analytic_price: f64,
    pub price_estimate: f64,
    pub price_std_error: f64,
    pub confidence_interval_low: f64,
    pub confidence_interval_high: f64,
    pub price_abs_error: f64,
    pub price_relative_error: f64,
    pub max_abs_greek_error: f64,
    pub max_relative_greek_error: f64,
    pub analytic_price_in_confidence_interval: bool,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFinanceMarketDataMonteCarloPricingResult {
    pub task_ticket: HalaFinanceMarketDataMonteCarloPricingTaskTicket,
    pub greek_rows: Vec<HalaFinanceMarketDataGreeksResultRow>,
    pub warehouse: HalaFinanceMarketDataGreeksResultWarehouse,
    pub summary: HalaFinanceMarketDataMonteCarloPricingSummary,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataCatalogEntry {
    pub entry_id: &'static str,
    pub data_kind: &'static str,
    pub provider: &'static str,
    pub permission_scope: &'static str,
    pub formats: &'static [&'static str],
    pub asset_path: &'static str,
    pub latest_version_tag: &'static str,
    pub diagnostic_asset: &'static str,
    pub lineage_asset: &'static str,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataCatalogComparison {
    pub left_entry_id: &'static str,
    pub right_entry_id: &'static str,
    pub same_data_kind: bool,
    pub shared_formats: Vec<&'static str>,
    pub left_only_formats: Vec<&'static str>,
    pub right_only_formats: Vec<&'static str>,
    pub permission_scope_pair: [&'static str; 2],
    pub latest_version_pair: [&'static str; 2],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataTradingCalendarService {
    pub calendar_id: &'static str,
    pub exchange: &'static str,
    pub timezone: &'static str,
    pub asset_path: &'static str,
    pub sessions: &'static [HalaFinanceMarketDataCalendarSession],
    pub workflow_bindings: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataCalendarRollWindow {
    pub anchor_date: String,
    pub effective_session_date: Option<&'static str>,
    pub previous_session_date: Option<&'static str>,
    pub next_session_date: Option<&'static str>,
    pub settlement_cutoff: Option<&'static str>,
    pub workflow_bindings: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataYieldCurvePanelWarehouse {
    pub warehouse_id: &'static str,
    pub curve_family: &'static str,
    pub currency: &'static str,
    pub versions: &'static [HalaFinanceMarketDataYieldCurvePanelVersion],
    pub panel_count: usize,
    pub latest_version_id: &'static str,
    pub metadata_asset: &'static str,
    pub diagnostics_asset: &'static str,
    pub lineage_asset: &'static str,
    pub unit: &'static str,
    pub storage_layout: &'static str,
    pub interpolation_policy: &'static str,
    pub workspace_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataFactorDefinition {
    pub factor_id: &'static str,
    pub display_name: &'static str,
    pub category: &'static str,
    pub frequency: &'static str,
    pub owner_role: &'static str,
    pub methodology_asset: &'static str,
    pub metadata_asset: &'static str,
    pub exposure_report_asset: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataFactorLibraryAsset {
    pub asset_id: &'static str,
    pub display_name: &'static str,
    pub factor_set_id: &'static str,
    pub asset_path: &'static str,
    pub factors: &'static [HalaFinanceMarketDataFactorDefinition],
    pub supported_workflows: &'static [&'static str],
    pub factor_count: usize,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataExposureReport {
    pub report_id: &'static str,
    pub factor_set_id: &'static str,
    pub universe_id: &'static str,
    pub asof_date: &'static str,
    pub methodology_version: &'static str,
    pub exposures: &'static [HalaFinanceMarketDataFactorExposure],
    pub diagnostics_asset: &'static str,
    pub lineage_asset: &'static str,
    pub factor_count: usize,
    pub largest_abs_exposure: f64,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaFinanceMarketDataCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataBridgePlan {
    pub bridge_id: &'static str,
    pub reference_project: &'static str,
    pub temporary_scope: &'static str,
    pub self_owned_target: &'static str,
    pub exit_condition: &'static str,
    pub stage_target: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataFoundationReclaimPoint {
    pub reclaim_id: &'static str,
    pub shared_layer: &'static str,
    pub reuse_scope: &'static str,
    pub owned_assets: &'static [&'static str],
    pub escalation_target: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataStageDeliverable {
    pub deliverable_id: &'static str,
    pub deliverable_kind: &'static str,
    pub asset_path: &'static str,
    pub owner_workflow: &'static str,
    pub commitment: HalaFinanceMarketDataCommitmentLevel,
    pub public_sample: bool,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataWorkflowBinding {
    pub binding_id: &'static str,
    pub workflow_id: &'static str,
    pub calendar_id: &'static str,
    pub directory_asset_id: &'static str,
    pub access_registry_id: &'static str,
    pub required_permission_scopes: &'static [&'static str],
    pub served_assets: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataDeliveryCoverage {
    pub function: &'static [&'static str],
    pub performance: &'static [&'static str],
    pub diagnostic: &'static [&'static str],
    pub documentation: &'static [&'static str],
    pub template: &'static [&'static str],
    pub public_sample: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataTradingCalendarServiceCoverage {
    pub calendar_id: &'static str,
    pub public_workflows: &'static [&'static str],
    pub covered_workflows: &'static [&'static str],
    pub uncovered_workflows: &'static [&'static str],
    pub coverage_ratio: f64,
    pub evidence_bindings: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaFinanceMarketDataDiagnosticSeverity {
    Info,
    Warning,
    Error,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataDiagnosticContextEntry {
    pub key: &'static str,
    pub value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataDiagnosticRecord {
    pub code: &'static str,
    pub severity: HalaFinanceMarketDataDiagnosticSeverity,
    pub message: &'static str,
    pub context: &'static [HalaFinanceMarketDataDiagnosticContextEntry],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataFormatContract {
    pub format_id: &'static str,
    pub display_name: &'static str,
    pub commitment: HalaFinanceMarketDataCommitmentLevel,
    pub formal_path_kind: &'static str,
    pub supported_data_kinds: &'static [&'static str],
    pub metadata_requirements: &'static [&'static str],
    pub workspace_consumers: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataPerformanceProfile {
    pub profile_id: &'static str,
    pub display_name: &'static str,
    pub workflow_id: &'static str,
    pub accelerator_path: &'static str,
    pub fallback_path: &'static str,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_asset: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataCapabilityCommitment {
    pub capability_id: &'static str,
    pub display_name: &'static str,
    pub commitment: HalaFinanceMarketDataCommitmentLevel,
    pub stage: HalaFinanceMarketDataStage,
    pub workflow_lanes: &'static [&'static str],
    pub formal_objects: &'static [&'static str],
    pub acceptance_gate_ids: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub promotion_target: HalaFinanceMarketDataStage,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataCoordinationContract {
    pub contract_id: &'static str,
    pub counterpart: &'static str,
    pub relation_kind: &'static str,
    pub scope: &'static str,
    pub frozen_decision: &'static str,
    pub shared_assets: &'static [&'static str],
    pub frozen_stage: HalaFinanceMarketDataStage,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataFormalAssetReturnPath {
    pub asset_id: &'static str,
    pub return_target: &'static str,
    pub source_workflows: &'static [&'static str],
    pub required_stage: HalaFinanceMarketDataStage,
    pub archived_formats: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataAcceptanceCase {
    pub case_id: &'static str,
    pub scenario_name: &'static str,
    pub primary_workflow: &'static str,
    pub required_objects: &'static [&'static str],
    pub metric_focus: &'static [&'static str],
    pub asset_path: &'static str,
    pub public_sample: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataAcceptanceSuite {
    pub gates: &'static [HalaFinanceMarketDataAcceptanceGate],
    pub cases: &'static [HalaFinanceMarketDataAcceptanceCase],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataPromotionStatus {
    pub lane_id: &'static str,
    pub current_stage: HalaFinanceMarketDataStage,
    pub target_stage: HalaFinanceMarketDataStage,
    pub ready_in_current_stage: bool,
    pub blocking_acceptance_case: &'static str,
    pub blocking_gate: &'static str,
    pub next_action: &'static str,
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFinanceMarketDataReadinessGateStatus {
    pub gate_id: &'static str,
    pub passed: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataFreezeReadinessReport {
    pub report_id: &'static str,
    pub asset_path: &'static str,
    pub packet: &'static str,
    pub current_stage: HalaFinanceMarketDataStage,
    pub promotion_target: HalaFinanceMarketDataStage,
    pub status: &'static str,
    pub freeze_ready: bool,
    pub promotion_ready: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub formal_object_count: usize,
    pub workflow_count: usize,
    pub stage_deliverable_count: usize,
    pub acceptance_case_count: usize,
    pub public_sample_count: usize,
    pub format_contract_count: usize,
    pub performance_profile_count: usize,
    pub integration_target_count: usize,
    pub formal_asset_return_path_count: usize,
    pub shared_reclaim_point_count: usize,
    pub public_capability_coverage_ratio: f64,
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub stage_deliverable_coverage_ratio: f64,
    pub acceptance_case_coverage_ratio: f64,
    pub public_sample_coverage_ratio: f64,
    pub format_contract_coverage_ratio: f64,
    pub performance_profile_coverage_ratio: f64,
    pub integration_target_coverage_ratio: f64,
    pub formal_asset_return_path_coverage_ratio: f64,
    pub shared_reclaim_point_coverage_ratio: f64,
    pub calendar_service_coverage_ratio: f64,
    pub promotion_lane_readiness_ratio: f64,
    pub promotion_blocker_count: usize,
    pub gate_statuses: &'static [HalaFinanceMarketDataReadinessGateStatus],
    pub blocking_items: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataFirstUsableReadinessReport {
    pub report_id: &'static str,
    pub asset_path: &'static str,
    pub packet: &'static str,
    pub current_stage: HalaFinanceMarketDataStage,
    pub target_stage: HalaFinanceMarketDataStage,
    pub status: &'static str,
    pub ready: bool,
    pub foundation_ready: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub workflow_count: usize,
    pub integration_target_count: usize,
    pub first_usable_promotion_lane_count: usize,
    pub ready_first_usable_promotion_lane_count: usize,
    pub pending_first_usable_promotion_lane_ids: &'static [&'static str],
    pub first_usable_bridge_plan_ids: &'static [&'static str],
    pub blocking_items: &'static [&'static str],
    pub diagnostic_code: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFinanceMarketDataFoundationContracts {
    pub packet: &'static str,
    pub stage: HalaFinanceMarketDataStage,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub market_data_directory_asset_path: &'static str,
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub runtime_alignment: &'static [&'static str],
    pub shared_foundation_alignment: &'static [HalaFinanceMarketDataSharedFoundationAlignment],
    pub reference_profiles: &'static [&'static str],
    pub market_data_catalog: &'static HalaFinanceMarketDataCatalogAsset,
    pub directory_archive_manifest: &'static HalaFinanceMarketDataDirectoryArchiveManifest,
    pub format_contracts: &'static [HalaFinanceMarketDataFormatContract],
    pub performance_profiles: &'static [HalaFinanceMarketDataPerformanceProfile],
    pub capability_commitments: &'static [HalaFinanceMarketDataCapabilityCommitment],
    pub coordination_contracts: &'static [HalaFinanceMarketDataCoordinationContract],
    pub reclaim_points: &'static [HalaFinanceMarketDataFoundationReclaimPoint],
    pub stage_deliverables: &'static [HalaFinanceMarketDataStageDeliverable],
    pub workflow_bindings: &'static [HalaFinanceMarketDataWorkflowBinding],
    pub formal_objects: &'static [HalaFinanceMarketDataFormalObject],
    pub workflows: &'static [HalaFinanceMarketDataWorkflowContract],
    pub acceptance_suite: &'static HalaFinanceMarketDataAcceptanceSuite,
    pub acceptance_gates: &'static [HalaFinanceMarketDataAcceptanceGate],
    pub acceptance_cases: &'static [HalaFinanceMarketDataAcceptanceCase],
    pub template_assets: &'static [HalaFinanceMarketDataTemplateAsset],
    pub bridge_plans: &'static [HalaFinanceMarketDataBridgePlan],
    pub integration_targets: &'static [&'static str],
    pub delivery_coverage: &'static HalaFinanceMarketDataDeliveryCoverage,
    pub freeze_readiness_report: &'static HalaFinanceMarketDataFreezeReadinessReport,
    pub first_usable_readiness_report: &'static HalaFinanceMarketDataFirstUsableReadinessReport,
    pub dataset_access_registry: &'static HalaFinanceMarketDataDatasetAccessGrantRegistry,
    pub market_data_access_strategy_registry: &'static HalaFinanceMarketDataAccessStrategyRegistry,
    pub dataset_access_grants: &'static [HalaFinanceMarketDataDatasetAccessGrant],
    pub access_strategy_contracts: &'static [HalaFinanceMarketDataAccessStrategyContract],
    pub trading_calendar_service: &'static HalaFinanceMarketDataTradingCalendarService,
    pub trading_calendar_service_coverage:
        &'static HalaFinanceMarketDataTradingCalendarServiceCoverage,
    pub trading_calendar_schedule_examples:
        &'static [HalaFinanceMarketDataTradingCalendarWorkflowSchedule],
    pub yield_curve_panel_warehouse: &'static HalaFinanceMarketDataYieldCurvePanelWarehouse,
    pub yield_curve_panel_summary: &'static HalaFinanceMarketDataYieldCurvePanelDiagnosticsSummary,
    pub factor_library: &'static HalaFinanceMarketDataFactorLibraryAsset,
    pub factor_exposure_report: &'static HalaFinanceMarketDataExposureReport,
    pub factor_exposure_report_summary: &'static HalaFinanceMarketDataExposureReportSummary,
    pub factor_exposures: &'static [HalaFinanceMarketDataFactorExposure],
    pub formal_asset_return_paths: &'static [HalaFinanceMarketDataFormalAssetReturnPath],
    pub promotion_rules: &'static [HalaFinanceMarketDataPromotionRule],
    pub promotion_statuses: &'static [HalaFinanceMarketDataPromotionStatus],
    pub diagnostics: &'static [HalaFinanceMarketDataDiagnosticRecord],
}

pub type HalaFinanceMarketDataFoundationPacket = HalaFinanceMarketDataFoundationContracts;

pub const HALA_FINANCE_MARKET_DATA_FORMAL_OBJECTS: [HalaFinanceMarketDataFormalObject; 7] = [
    HalaFinanceMarketDataFormalObject {
        object_id: "market_data_catalog",
        display_name: "Market Data Catalog",
        asset_path: "market_data_directory/catalog_asset",
        object_type: "catalog_asset",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        primary_workflow: "market_data_access_and_permission_management",
        workspace_target: "desktop_shell.workspace",
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    },
    HalaFinanceMarketDataFormalObject {
        object_id: "trading_calendar_service",
        display_name: "Trading Calendar Service",
        asset_path: "market_data_directory/trading_calendar_service",
        object_type: "calendar_service",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        primary_workflow: "market_data_access_and_permission_management",
        workspace_target: "task_scheduler",
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    },
    HalaFinanceMarketDataFormalObject {
        object_id: "dataset_access_grant",
        display_name: "Dataset Access Grant Registry",
        asset_path: "market_data_directory/dataset_access_grant_registry",
        object_type: "permission_governance",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        primary_workflow: "market_data_access_and_permission_management",
        workspace_target: "project_space",
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    },
    HalaFinanceMarketDataFormalObject {
        object_id: "market_data_access_strategy",
        display_name: "Market Data Access Strategy Registry",
        asset_path: "market_data_directory/access_strategy_registry",
        object_type: "access_strategy_registry",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        primary_workflow: "market_data_access_and_permission_management",
        workspace_target: "desktop_shell.workspace",
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    },
    HalaFinanceMarketDataFormalObject {
        object_id: "yield_curve_panel_warehouse",
        display_name: "Yield Curve Panel Warehouse",
        asset_path: "fixed_income/yield_curve_panel_warehouse",
        object_type: "warehouse_asset",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        primary_workflow: "pricing_and_calibration_experiments",
        workspace_target: "project_space",
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    },
    HalaFinanceMarketDataFormalObject {
        object_id: "factor_library",
        display_name: "Factor Library",
        asset_path: "factor_research/factor_library",
        object_type: "library_asset",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        primary_workflow: "sequence_cleaning_and_feature_construction",
        workspace_target: "desktop_shell.workspace",
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    },
    HalaFinanceMarketDataFormalObject {
        object_id: "factor_exposure_report",
        display_name: "Factor Exposure Report",
        asset_path: "factor_research/exposure_reports/latest",
        object_type: "report_asset",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        primary_workflow: "pricing_and_calibration_experiments",
        workspace_target: "project_space",
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
    },
];

pub const HALA_FINANCE_MARKET_DATA_CATALOG_ASSET: HalaFinanceMarketDataCatalogAsset =
    HalaFinanceMarketDataCatalogAsset {
        asset_id: "market_data_catalog",
        display_name: "Market Data Catalog",
        asset_path: "market_data_directory/catalog_asset",
        comparison_keys: &[
            "data_kind",
            "provider",
            "permission_scope",
            "formats",
            "latest_version_tag",
        ],
        archive_formats: &["json", "csv", "parquet"],
        workspace_targets: &HALA_FINANCE_MARKET_DATA_INTEGRATION_TARGETS,
        entry_count: 6,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_CATALOG_ASSET_READY",
    };

pub const HALA_FINANCE_MARKET_DATA_DIRECTORY_ARCHIVE_MANIFEST:
    HalaFinanceMarketDataDirectoryArchiveManifest = HalaFinanceMarketDataDirectoryArchiveManifest {
    asset_id: "market_data_directory",
    asset_path: "market_data_directory",
    catalog_asset_path: "market_data_directory/catalog_asset",
    comparison_keys: &[
        "data_kind",
        "provider",
        "permission_scope",
        "formats",
        "latest_version_tag",
    ],
    archive_formats: &["json", "csv", "parquet"],
    workspace_targets: &HALA_FINANCE_MARKET_DATA_INTEGRATION_TARGETS,
    entry_count: 6,
};

pub const HALA_FINANCE_MARKET_DATA_CATALOG_ENTRIES: [HalaFinanceMarketDataCatalogEntry; 6] = [
    HalaFinanceMarketDataCatalogEntry {
        entry_id: "historical_equity_1d_bars_cn_a",
        data_kind: "historical_bars",
        provider: "self_owned_csv_import",
        permission_scope: "research_public",
        formats: &["csv", "tsv", "parquet", "arrow"],
        asset_path: "market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a",
        latest_version_tag: "bars.cn_a.2026q1.v1",
        diagnostic_asset:
            "market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a/diagnostics",
        lineage_asset: "market_data_directory/catalog_asset/historical_equity_1d_bars_cn_a/lineage",
    },
    HalaFinanceMarketDataCatalogEntry {
        entry_id: "futures_tick_trades_cffex_if",
        data_kind: "tick_trades",
        provider: "vendor_snapshot_gateway",
        permission_scope: "research_restricted",
        formats: &["csv", "parquet", "vendor_snapshot"],
        asset_path: "market_data_directory/catalog_asset/futures_tick_trades_cffex_if",
        latest_version_tag: "ticks.cffex_if.202603.v1",
        diagnostic_asset:
            "market_data_directory/catalog_asset/futures_tick_trades_cffex_if/diagnostics",
        lineage_asset: "market_data_directory/catalog_asset/futures_tick_trades_cffex_if/lineage",
    },
    HalaFinanceMarketDataCatalogEntry {
        entry_id: "options_l2_order_book_sse50etf",
        data_kind: "order_book",
        provider: "vendor_snapshot_gateway",
        permission_scope: "desk_restricted",
        formats: &["parquet", "arrow", "vendor_snapshot"],
        asset_path: "market_data_directory/catalog_asset/options_l2_order_book_sse50etf",
        latest_version_tag: "orderbook.sse50etf.202603.v1",
        diagnostic_asset:
            "market_data_directory/catalog_asset/options_l2_order_book_sse50etf/diagnostics",
        lineage_asset: "market_data_directory/catalog_asset/options_l2_order_book_sse50etf/lineage",
    },
    HalaFinanceMarketDataCatalogEntry {
        entry_id: "macro_indicator_monthly_cn_cpi",
        data_kind: "macro_indicator",
        provider: "self_owned_tsv_import",
        permission_scope: "research_public",
        formats: &["csv", "tsv", "hdf5"],
        asset_path: "market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi",
        latest_version_tag: "macro.cn_cpi.2026m02.v1",
        diagnostic_asset:
            "market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi/diagnostics",
        lineage_asset: "market_data_directory/catalog_asset/macro_indicator_monthly_cn_cpi/lineage",
    },
    HalaFinanceMarketDataCatalogEntry {
        entry_id: "cny_irs_yield_curve_panel",
        data_kind: "yield_curve_panel",
        provider: "self_owned_curve_builder",
        permission_scope: "desk_restricted",
        formats: &["parquet", "arrow", "hdf5"],
        asset_path: "fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel",
        latest_version_tag: "curve.cny_irs.20260320.v3",
        diagnostic_asset:
            "fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel/diagnostics",
        lineage_asset: "fixed_income/yield_curve_panel_warehouse/cny_irs_yield_curve_panel/lineage",
    },
    HalaFinanceMarketDataCatalogEntry {
        entry_id: "cn_equity_style_factor_pack",
        data_kind: "custom_factor",
        provider: "self_owned_factor_pipeline",
        permission_scope: "research_restricted",
        formats: &["csv", "parquet", "arrow", "hdf5"],
        asset_path: "factor_research/factor_library/cn_equity_style_factor_pack",
        latest_version_tag: "factors.cn_style.20260320.v2",
        diagnostic_asset: "factor_research/factor_library/cn_equity_style_factor_pack/diagnostics",
        lineage_asset: "factor_research/factor_library/cn_equity_style_factor_pack/lineage",
    },
];

pub const HALA_FINANCE_MARKET_DATA_WORKFLOWS: [HalaFinanceMarketDataWorkflowContract; 3] = [
    HalaFinanceMarketDataWorkflowContract {
        workflow_id: "market_data_access_and_permission_management",
        display_name: "Market Data Access And Permission Management",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
        ],
        outputs: &[
            "market_data_catalog",
            "dataset_access_grant",
            "market_data_access_strategy",
        ],
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
    },
    HalaFinanceMarketDataWorkflowContract {
        workflow_id: "sequence_cleaning_and_feature_construction",
        display_name: "Sequence Cleaning And Feature Construction",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "factor_library",
        ],
        outputs: &["factor_library", "factor_exposure_report"],
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
    },
    HalaFinanceMarketDataWorkflowContract {
        workflow_id: "pricing_and_calibration_experiments",
        display_name: "Pricing And Calibration Experiments",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        outputs: &["yield_curve_panel_warehouse", "factor_exposure_report"],
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
    },
];

pub const HALA_FINANCE_MARKET_DATA_RECLAIM_POINTS: [HalaFinanceMarketDataFoundationReclaimPoint; 6] = [
    HalaFinanceMarketDataFoundationReclaimPoint {
        reclaim_id: "runtime_error_model",
        shared_layer: "runtime.error_model",
        reuse_scope: "unified runtime errors and diagnostic tags for ingestion, calendar, warehouse, and report objects",
        owned_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "yield_curve_panel_warehouse",
            "factor_library",
            "factor_exposure_report",
        ],
        escalation_target: "hala.core.foundation.DiagnosticRecord",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RECLAIM_RUNTIME_READY",
    },
    HalaFinanceMarketDataFoundationReclaimPoint {
        reclaim_id: "allocator_object_pool",
        shared_layer: "memory.object_pool",
        reuse_scope: "shared caches and staging buffers for market-data payloads and directory snapshots",
        owned_assets: &["market_data_catalog", "yield_curve_panel_warehouse", "factor_library"],
        escalation_target: "shared reusable market-data cache groups",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RECLAIM_ALLOCATOR_READY",
    },
    HalaFinanceMarketDataFoundationReclaimPoint {
        reclaim_id: "tensor_sparse_container",
        shared_layer: "array.tensor_sparse_container",
        reuse_scope: "columnar assets and sparse diagnostic overlays must stay on the shared container model",
        owned_assets: &["market_data_catalog", "yield_curve_panel_warehouse", "factor_exposure_report"],
        escalation_target: "columnar assets plus sparse diagnostics tags",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RECLAIM_CONTAINER_READY",
    },
    HalaFinanceMarketDataFoundationReclaimPoint {
        reclaim_id: "numeric_special_core",
        shared_layer: "numeric.special_function_core",
        reuse_scope: "curve and surface math baselines escalate to the shared numeric core instead of topic-private solvers",
        owned_assets: &["yield_curve_panel_warehouse"],
        escalation_target: "self_owned_curve_surface_pipeline",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RECLAIM_NUMERIC_READY",
    },
    HalaFinanceMarketDataFoundationReclaimPoint {
        reclaim_id: "optim_autodiff",
        shared_layer: "optim.autodiff",
        reuse_scope: "curve fitting and calibration promotion paths escalate into shared optimization and autodiff facilities",
        owned_assets: &["yield_curve_panel_warehouse", "factor_exposure_report"],
        escalation_target: "curve_fitting_and_calibration_escalation",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RECLAIM_OPTIM_READY",
    },
    HalaFinanceMarketDataFoundationReclaimPoint {
        reclaim_id: "scheduler_simd_gpu",
        shared_layer: "scheduler.simd_gpu_dispatch",
        reuse_scope: "batch, parallel, SIMD, and GPU promotions remain scheduled by the unified runtime policy",
        owned_assets: &["market_data_catalog", "trading_calendar_service", "yield_curve_panel_warehouse"],
        escalation_target: "task_scheduler.simd_gpu_policy",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RECLAIM_SCHEDULER_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_STAGE_DELIVERABLES: [HalaFinanceMarketDataStageDeliverable; 11] = [
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_function_contracts",
        deliverable_kind: "functional_contract",
        asset_path: "market_data_directory/catalog_asset",
        owner_workflow: "market_data_access_and_permission_management",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_FUNCTION_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_performance_profile",
        deliverable_kind: "performance_profile",
        asset_path: "performance_profiles/throughput_memory_baseline",
        owner_workflow: "sequence_cleaning_and_feature_construction",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_PERFORMANCE_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_diagnostics_archive",
        deliverable_kind: "diagnostic_archive",
        asset_path: "templates/yield_curve_panel_diagnostic_archive",
        owner_workflow: "pricing_and_calibration_experiments",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_DIAGNOSTICS_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_documentation_contract",
        deliverable_kind: "documentation_asset",
        asset_path: "documentation/market_data_directory_contract",
        owner_workflow: "market_data_access_and_permission_management",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_DOCUMENTATION_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_readiness_report",
        deliverable_kind: "stage_readiness",
        asset_path: HALA_FINANCE_MARKET_DATA_FOUNDATION_READINESS_ASSET,
        owner_workflow: "market_data_access_and_permission_management",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_READINESS_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_calendar_template",
        deliverable_kind: "workflow_template",
        asset_path: "templates/trading_calendar_roll_workflow",
        owner_workflow: "market_data_access_and_permission_management",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_TEMPLATE_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_factor_bundle_template",
        deliverable_kind: "workflow_template",
        asset_path: "templates/factor_library_exposure_bundle",
        owner_workflow: "sequence_cleaning_and_feature_construction",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_TEMPLATE_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_option_public_sample",
        deliverable_kind: "public_sample",
        asset_path: "public_samples/option_research_us_equity_surface",
        owner_workflow: "pricing_and_calibration_experiments",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: true,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_rates_public_sample",
        deliverable_kind: "public_sample",
        asset_path: "public_samples/fixed_income_cny_curve_pack",
        owner_workflow: "pricing_and_calibration_experiments",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: true,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_permissioned_pipeline_sample",
        deliverable_kind: "public_sample",
        asset_path: "public_samples/permissioned_tick_to_feature_pipeline",
        owner_workflow: "sequence_cleaning_and_feature_construction",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        public_sample: true,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_SAMPLE_READY",
    },
    HalaFinanceMarketDataStageDeliverable {
        deliverable_id: "freeze_bridge_exit_plan",
        deliverable_kind: "bridge_exit_plan",
        asset_path: "bridge_plans/external_reference_exit",
        owner_workflow: "market_data_access_and_permission_management",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        public_sample: false,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_DELIVERABLE_BRIDGE_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDINGS: [HalaFinanceMarketDataWorkflowBinding; 3] = [
    HalaFinanceMarketDataWorkflowBinding {
        binding_id: "binding_market_data_access_and_permission_management",
        workflow_id: "market_data_access_and_permission_management",
        calendar_id: "cn_trading_calendar_core",
        directory_asset_id: "market_data_catalog",
        access_registry_id: "dataset_access_grant",
        required_permission_scopes: &["research_public", "research_restricted", "desk_restricted"],
        served_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "market_data_access_strategy",
        ],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY",
    },
    HalaFinanceMarketDataWorkflowBinding {
        binding_id: "binding_sequence_cleaning_and_feature_construction",
        workflow_id: "sequence_cleaning_and_feature_construction",
        calendar_id: "cn_trading_calendar_core",
        directory_asset_id: "market_data_catalog",
        access_registry_id: "dataset_access_grant",
        required_permission_scopes: &["research_public", "research_restricted"],
        served_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "factor_library",
            "factor_exposure_report",
        ],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY",
    },
    HalaFinanceMarketDataWorkflowBinding {
        binding_id: "binding_pricing_and_calibration_experiments",
        workflow_id: "pricing_and_calibration_experiments",
        calendar_id: "cn_trading_calendar_core",
        directory_asset_id: "market_data_catalog",
        access_registry_id: "dataset_access_grant",
        required_permission_scopes: &["desk_restricted", "research_restricted"],
        served_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDING_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE: HalaFinanceMarketDataDeliveryCoverage =
    HalaFinanceMarketDataDeliveryCoverage {
        function: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "market_data_access_strategy",
            "yield_curve_panel_warehouse",
            "factor_library",
            "factor_exposure_report",
        ],
        performance: &[
            "performance_profiles/throughput_memory_baseline",
            "internal_samples/volatility_surface_interpolation_benchmark",
            "internal_samples/yield_curve_fitting_bridge_validation",
            "performance_profiles/hardware_promotion_evaluation",
        ],
        diagnostic: &[
            "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN",
            "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
            "HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN",
            "HALA_FINANCE_MARKET_DATA_INTERNAL_LANES_NOT_PUBLIC",
        ],
        documentation: &[
            "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
            "documentation/market_data_directory_contract",
        ],
        template: &[
            "templates/trading_calendar_roll_workflow",
            "templates/yield_curve_panel_diagnostic_archive",
            "templates/factor_library_exposure_bundle",
            "bridge_plans/external_reference_exit",
        ],
        public_sample: &[
            "public_samples/option_research_us_equity_surface",
            "public_samples/fixed_income_cny_curve_pack",
            "public_samples/permissioned_tick_to_feature_pipeline",
        ],
    };

pub const HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE_COVERAGE:
    HalaFinanceMarketDataTradingCalendarServiceCoverage =
    HalaFinanceMarketDataTradingCalendarServiceCoverage {
        calendar_id: "cn_trading_calendar_core",
        public_workflows: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        covered_workflows: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        uncovered_workflows: &[],
        coverage_ratio: 1.0,
        evidence_bindings: &[
            "binding_market_data_access_and_permission_management",
            "binding_sequence_cleaning_and_feature_construction",
            "binding_pricing_and_calibration_experiments",
        ],
        diagnostic_code:
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
    };

pub const HALA_FINANCE_MARKET_DATA_FORMAT_CONTRACTS: [HalaFinanceMarketDataFormatContract; 4] = [
    HalaFinanceMarketDataFormatContract {
        format_id: "csv_tsv_ingestion_contract",
        display_name: "CSV and TSV Formal Intake Contract",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        formal_path_kind: "row_text_interop",
        supported_data_kinds: &["historical_bars", "macro_indicator", "custom_factor"],
        metadata_requirements: &[
            "delimiter_declared",
            "encoding_declared",
            "header_schema_frozen",
            "frequency_or_timezone_declared",
        ],
        workspace_consumers: &["desktop_shell.workspace", "project_space"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_FORMAT_CSV_TSV_READY",
    },
    HalaFinanceMarketDataFormatContract {
        format_id: "vendor_snapshot_ingestion_contract",
        display_name: "Vendor Snapshot Tick And Order Book Contract",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        formal_path_kind: "snapshot_interop",
        supported_data_kinds: &["tick_trades", "order_book"],
        metadata_requirements: &[
            "vendor_schema_version",
            "event_timezone",
            "sequence_integrity",
            "permission_scope_declared",
        ],
        workspace_consumers: &["task_scheduler", "project_space"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_FORMAT_VENDOR_SNAPSHOT_READY",
    },
    HalaFinanceMarketDataFormatContract {
        format_id: "parquet_arrow_columnar_contract",
        display_name: "Parquet and Arrow Columnar Market Data Contract",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        formal_path_kind: "columnar_interop",
        supported_data_kinds: &[
            "historical_bars",
            "tick_trades",
            "order_book",
            "yield_curve_panel",
            "custom_factor",
        ],
        metadata_requirements: &[
            "column_units_declared",
            "logical_types_frozen",
            "lineage_version_embedded",
            "nullability_declared",
        ],
        workspace_consumers: &[
            "desktop_shell.workspace",
            "unified_report",
            "unified_database",
        ],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_FORMAT_COLUMNAR_READY",
    },
    HalaFinanceMarketDataFormatContract {
        format_id: "hdf5_scenario_cache_contract",
        display_name: "HDF5 Scenario Cache Metadata Contract",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        formal_path_kind: "scenario_cache_interop",
        supported_data_kinds: &["macro_indicator", "yield_curve_panel", "custom_factor"],
        metadata_requirements: &[
            "metadata_manifest",
            "version_tag",
            "unit_declaration",
            "encoding_declaration",
            "precision_declaration",
        ],
        workspace_consumers: &["project_space", "unified_report", "unified_database"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_FORMAT_HDF5_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_PERFORMANCE_PROFILES: [HalaFinanceMarketDataPerformanceProfile;
    4] = [
    HalaFinanceMarketDataPerformanceProfile {
        profile_id: "throughput_memory_baseline",
        display_name: "Tick to Feature Throughput and Memory Baseline",
        workflow_id: "sequence_cleaning_and_feature_construction",
        accelerator_path: "scheduler.simd_gpu_dispatch:portable_batch_cpu",
        fallback_path: "scheduler.simd_gpu_dispatch:single_stream_cpu",
        metric_id: "min_tick_to_feature_rows_per_second",
        comparator: ">=",
        threshold: 250000.0,
        unit: "rows_per_second",
        evidence_asset: "performance_profiles/throughput_memory_baseline",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROFILE_THROUGHPUT_READY",
    },
    HalaFinanceMarketDataPerformanceProfile {
        profile_id: "volatility_surface_interpolation_benchmark",
        display_name: "Volatility Surface Interpolation Benchmark",
        workflow_id: "pricing_and_calibration_experiments",
        accelerator_path: "numeric.special_function_core:vectorized_surface_interp",
        fallback_path: "numeric.special_function_core:scalar_surface_interp",
        metric_id: "max_relative_surface_error",
        comparator: "<=",
        threshold: 1.0e-8,
        unit: "relative_error",
        evidence_asset: "internal_samples/volatility_surface_interpolation_benchmark",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROFILE_SURFACE_READY",
    },
    HalaFinanceMarketDataPerformanceProfile {
        profile_id: "yield_curve_fitting_bridge_profile",
        display_name: "Yield Curve Fitting Bridge Profile",
        workflow_id: "pricing_and_calibration_experiments",
        accelerator_path: "optim.autodiff:shared_curve_fit",
        fallback_path: "optim.autodiff:deterministic_cpu_fit",
        metric_id: "cross_workflow_curve_delta_gap",
        comparator: "<=",
        threshold: 0.5,
        unit: "bp",
        evidence_asset: "internal_samples/yield_curve_fitting_bridge_validation",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROFILE_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataPerformanceProfile {
        profile_id: "hardware_promotion_policy",
        display_name: "Hardware Promotion With Stable Degradation Profile",
        workflow_id: "pricing_and_calibration_experiments",
        accelerator_path: "scheduler.simd_gpu_dispatch:avx2_avx512_cuda",
        fallback_path: "scheduler.simd_gpu_dispatch:portable_scalar_cpu",
        metric_id: "max_fallback_latency_multiplier",
        comparator: "<=",
        threshold: 4.0,
        unit: "latency_multiplier",
        evidence_asset: "performance_profiles/hardware_promotion_evaluation",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROFILE_HARDWARE_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_CAPABILITY_COMMITMENTS:
    [HalaFinanceMarketDataCapabilityCommitment; 10] = [
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "unified_ingestion_and_permission_governance",
        display_name: "Unified Ingestion And Permission Governance",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &["market_data_access_and_permission_management"],
        formal_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "market_data_access_strategy",
        ],
        acceptance_gate_ids: &["formal_object_coverage"],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: HalaFinanceMarketDataStage::FoundationFrozen,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "market_data_directory_compare_and_archive",
        display_name: "Market Data Directory Compare And Archive",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        formal_objects: &["market_data_catalog"],
        acceptance_gate_ids: &["formal_object_coverage", "throughput_and_memory_efficiency"],
        diagnostic_tags: &["runtime.error_model", "array.tensor_sparse_container"],
        promotion_target: HalaFinanceMarketDataStage::FoundationFrozen,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "trading_calendar_workflow_service",
        display_name: "Trading Calendar Workflow Service",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        formal_objects: &["trading_calendar_service"],
        acceptance_gate_ids: &["formal_object_coverage", "public_workflow_service_coverage"],
        diagnostic_tags: &["runtime.error_model", "scheduler.simd_gpu_dispatch"],
        promotion_target: HalaFinanceMarketDataStage::FoundationFrozen,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "yield_curve_panel_warehouse_traceability",
        display_name: "Yield Curve Panel Warehouse Traceability",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &["pricing_and_calibration_experiments"],
        formal_objects: &["yield_curve_panel_warehouse"],
        acceptance_gate_ids: &[
            "pricing_correctness_and_numerical_stability",
            "risk_consistency",
        ],
        diagnostic_tags: &[
            "runtime.error_model",
            "numeric.special_function_core",
            "optim.autodiff",
        ],
        promotion_target: HalaFinanceMarketDataStage::FoundationFrozen,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "factor_library_and_exposure_report",
        display_name: "Factor Library And Exposure Report",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &[
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        formal_objects: &["factor_library", "factor_exposure_report"],
        acceptance_gate_ids: &["formal_object_coverage", "risk_consistency"],
        diagnostic_tags: &["runtime.error_model", "array.tensor_sparse_container"],
        promotion_target: HalaFinanceMarketDataStage::FoundationFrozen,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "missing_value_repair",
        display_name: "Missing Value Repair",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &["sequence_cleaning_and_feature_construction"],
        formal_objects: &["factor_library", "factor_exposure_report"],
        acceptance_gate_ids: &["throughput_and_memory_efficiency"],
        diagnostic_tags: &["runtime.error_model", "scheduler.simd_gpu_dispatch"],
        promotion_target: HalaFinanceMarketDataStage::FirstUsableCapability,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "outlier_clipping",
        display_name: "Outlier Clipping",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &["sequence_cleaning_and_feature_construction"],
        formal_objects: &["factor_library", "factor_exposure_report"],
        acceptance_gate_ids: &["throughput_and_memory_efficiency"],
        diagnostic_tags: &["runtime.error_model", "scheduler.simd_gpu_dispatch"],
        promotion_target: HalaFinanceMarketDataStage::FirstUsableCapability,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "corporate_action_adjustment",
        display_name: "Corporate Action Adjustment",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        formal_objects: &[
            "market_data_catalog",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        acceptance_gate_ids: &["risk_consistency"],
        diagnostic_tags: &["runtime.error_model", "runtime.diagnostic_tags"],
        promotion_target: HalaFinanceMarketDataStage::CrossModuleCoordination,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "volatility_surface_interpolation",
        display_name: "Volatility Surface Interpolation",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &["pricing_and_calibration_experiments"],
        formal_objects: &["yield_curve_panel_warehouse"],
        acceptance_gate_ids: &[
            "pricing_correctness_and_numerical_stability",
            "throughput_and_memory_efficiency",
        ],
        diagnostic_tags: &[
            "runtime.error_model",
            "numeric.special_function_core",
            "scheduler.simd_gpu_dispatch",
        ],
        promotion_target: HalaFinanceMarketDataStage::PerformanceClosure,
    },
    HalaFinanceMarketDataCapabilityCommitment {
        capability_id: "yield_curve_fitting",
        display_name: "Yield Curve Fitting",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        workflow_lanes: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        formal_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
        ],
        acceptance_gate_ids: &[
            "pricing_correctness_and_numerical_stability",
            "risk_consistency",
        ],
        diagnostic_tags: &["runtime.error_model", "optim.autodiff"],
        promotion_target: HalaFinanceMarketDataStage::CrossModuleCoordination,
    },
];

pub const HALA_FINANCE_MARKET_DATA_COORDINATION_CONTRACTS: [HalaFinanceMarketDataCoordinationContract; 5] = [
    HalaFinanceMarketDataCoordinationContract {
        contract_id: "access_permission_workflow_contract",
        counterpart: "market_data_access_and_permission_management",
        relation_kind: "primary_workflow",
        scope: "catalog, calendar, and access registry are the frozen source objects for intake and permission governance",
        frozen_decision: "directory asset, calendar schedules, access grants, and access strategies are the only public entrypoints promised in the foundation stage",
        shared_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "market_data_access_strategy",
        ],
        frozen_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_COORDINATION_ACCESS_READY",
    },
    HalaFinanceMarketDataCoordinationContract {
        contract_id: "sequence_feature_workflow_contract",
        counterpart: "sequence_cleaning_and_feature_construction",
        relation_kind: "downstream_workflow",
        scope: "permissioned tick-to-feature and factor workflows consume the frozen catalog and calendar surfaces",
        frozen_decision: "factor library and exposure report names are frozen and cannot be renamed during integration",
        shared_assets: &["market_data_catalog", "trading_calendar_service", "factor_library", "factor_exposure_report"],
        frozen_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_COORDINATION_FEATURE_READY",
    },
    HalaFinanceMarketDataCoordinationContract {
        contract_id: "pricing_calibration_workflow_contract",
        counterpart: "pricing_and_calibration_experiments",
        relation_kind: "downstream_workflow",
        scope: "option research and fixed-income workflows consume the frozen directory, calendar, and panel-warehouse surfaces",
        frozen_decision: "yield curve panel warehouse diagnostics and lineage remain traceable across pricing and calibration experiments",
        shared_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        frozen_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_COORDINATION_PRICING_READY",
    },
    HalaFinanceMarketDataCoordinationContract {
        contract_id: "quantlib_reference_contract",
        counterpart: "QuantLib",
        relation_kind: "external_reference",
        scope: "workflow organization and acceptance sample comparison only",
        frozen_decision: "self-owned implementations remain the mainline and the bridge exits once public pricing and calibration samples pass on self-owned code",
        shared_assets: &["yield_curve_panel_warehouse", "option_research_us_equity_surface", "fixed_income_cny_curve_pack"],
        frozen_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_COORDINATION_QUANTLIB_READY",
    },
    HalaFinanceMarketDataCoordinationContract {
        contract_id: "runtime_error_model_contract",
        counterpart: "runtime.error_model",
        relation_kind: "shared_foundation",
        scope: "ingestion, calendar rolls, panel diagnostics, and factor reports emit the unified diagnostic language",
        frozen_decision: "topic-private exception vocabularies and failure categories are not permitted",
        shared_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "yield_curve_panel_warehouse",
            "factor_library",
            "factor_exposure_report",
        ],
        frozen_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_COORDINATION_RUNTIME_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_FORMAL_ASSET_RETURN_PATHS:
    [HalaFinanceMarketDataFormalAssetReturnPath; 5] = [
    HalaFinanceMarketDataFormalAssetReturnPath {
        asset_id: "market_data_directory_refresh_bundle",
        return_target: "market_data_catalog",
        source_workflows: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        required_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        archived_formats: &["json", "csv", "parquet"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RETURN_DIRECTORY_READY",
    },
    HalaFinanceMarketDataFormalAssetReturnPath {
        asset_id: "trading_calendar_schedule_feedback_bundle",
        return_target: "trading_calendar_service",
        source_workflows: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        required_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        archived_formats: &["json", "csv"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RETURN_CALENDAR_READY",
    },
    HalaFinanceMarketDataFormalAssetReturnPath {
        asset_id: "yield_curve_panel_trace_bundle",
        return_target: "yield_curve_panel_warehouse",
        source_workflows: &["pricing_and_calibration_experiments"],
        required_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        archived_formats: &["parquet", "arrow", "hdf5"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RETURN_CURVE_PANEL_READY",
    },
    HalaFinanceMarketDataFormalAssetReturnPath {
        asset_id: "factor_library_trace_bundle",
        return_target: "factor_library",
        source_workflows: &["sequence_cleaning_and_feature_construction"],
        required_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        archived_formats: &["csv", "parquet", "arrow", "hdf5"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RETURN_FACTOR_LIBRARY_READY",
    },
    HalaFinanceMarketDataFormalAssetReturnPath {
        asset_id: "factor_exposure_report_trace_bundle",
        return_target: "factor_exposure_report",
        source_workflows: &[
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        required_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        archived_formats: &["json", "csv", "parquet"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_RETURN_FACTOR_REPORT_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_TEMPLATE_ASSETS: [HalaFinanceMarketDataTemplateAsset; 8] = [
    HalaFinanceMarketDataTemplateAsset {
        template_id: "market_data_directory_contract",
        scenario: "Formal market data catalog contract and comparison view",
        workflow_id: "market_data_access_and_permission_management",
        asset_path: "documentation/market_data_directory_contract",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        reference_profile: "statsmodels_object_hint_reference",
    },
    HalaFinanceMarketDataTemplateAsset {
        template_id: "trading_calendar_roll_workflow",
        scenario: "Trading calendar driven scheduling template",
        workflow_id: "market_data_access_and_permission_management",
        asset_path: "templates/trading_calendar_roll_workflow",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        reference_profile: "zipline_capability_threshold",
    },
    HalaFinanceMarketDataTemplateAsset {
        template_id: "option_research_us_equity_surface",
        scenario: "Public sample for option and derivatives research",
        workflow_id: "pricing_and_calibration_experiments",
        asset_path: "public_samples/option_research_us_equity_surface",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        reference_profile: "quantlib_workflow_reference",
    },
    HalaFinanceMarketDataTemplateAsset {
        template_id: "fixed_income_cny_curve_pack",
        scenario: "Public sample for fixed income and yield curve analysis",
        workflow_id: "pricing_and_calibration_experiments",
        asset_path: "public_samples/fixed_income_cny_curve_pack",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        reference_profile: "quantlib_workflow_reference",
    },
    HalaFinanceMarketDataTemplateAsset {
        template_id: "yield_curve_panel_diagnostic_archive",
        scenario: "Yield curve panel metadata and lineage archive",
        workflow_id: "pricing_and_calibration_experiments",
        asset_path: "templates/yield_curve_panel_diagnostic_archive",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        reference_profile: "statsmodels_object_hint_reference",
    },
    HalaFinanceMarketDataTemplateAsset {
        template_id: "factor_library_exposure_bundle",
        scenario: "Factor library with exposure report template bundle",
        workflow_id: "sequence_cleaning_and_feature_construction",
        asset_path: "templates/factor_library_exposure_bundle",
        commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        reference_profile: "zipline_capability_threshold",
    },
    HalaFinanceMarketDataTemplateAsset {
        template_id: "hardware_promotion_evaluation",
        scenario: "Hardware promotion and stable degradation template",
        workflow_id: "pricing_and_calibration_experiments",
        asset_path: "performance_profiles/hardware_promotion_evaluation",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        reference_profile: "quantlib_workflow_reference",
    },
    HalaFinanceMarketDataTemplateAsset {
        template_id: "external_bridge_exit",
        scenario: "External bridge replacement and exit plan",
        workflow_id: "market_data_access_and_permission_management",
        asset_path: "bridge_plans/external_reference_exit",
        commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        reference_profile: "quantlib_workflow_reference",
    },
];

pub const HALA_FINANCE_MARKET_DATA_BRIDGE_PLANS: [HalaFinanceMarketDataBridgePlan; 3] = [
    HalaFinanceMarketDataBridgePlan {
        bridge_id: "quantlib_reference",
        reference_project: "QuantLib",
        temporary_scope: "workflow organization and acceptance threshold comparison",
        self_owned_target: "self_owned_curve_surface_pipeline",
        exit_condition: "all public pricing and calibration samples pass on self-owned implementations",
        stage_target: "first_usable_capability",
    },
    HalaFinanceMarketDataBridgePlan {
        bridge_id: "statsmodels_reference",
        reference_project: "statsmodels",
        temporary_scope: "object model hints and template asset wording only",
        self_owned_target: "self_owned_object_and_template_surface",
        exit_condition: "formal object names and report templates are consumed without external runtime dependency",
        stage_target: "foundation_frozen",
    },
    HalaFinanceMarketDataBridgePlan {
        bridge_id: "zipline_reference",
        reference_project: "Zipline",
        temporary_scope: "capability threshold and format compatibility samples",
        self_owned_target: "self_owned_market_data_workflow_baseline",
        exit_condition: "CSV/TSV, vendor snapshot, calendar, and factor workflows run through self-owned assets",
        stage_target: "cross_module_coordination",
    },
];

pub const HALA_FINANCE_MARKET_DATA_CALENDAR_SESSIONS: [HalaFinanceMarketDataCalendarSession; 10] = [
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-16",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-17",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-18",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-19",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-20",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-23",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-24",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-25",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-26",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
    HalaFinanceMarketDataCalendarSession {
        session_date: "2026-03-27",
        open_time: "09:30:00",
        close_time: "15:00:00",
        session_kind: "regular",
        settlement_cutoff: "15:30:00",
        timezone: "Asia/Shanghai",
    },
];

pub const HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE:
    HalaFinanceMarketDataTradingCalendarService = HalaFinanceMarketDataTradingCalendarService {
    calendar_id: "cn_trading_calendar_core",
    exchange: "SSE/SZSE",
    timezone: "Asia/Shanghai",
    asset_path: "market_data_directory/trading_calendar_service",
    sessions: &HALA_FINANCE_MARKET_DATA_CALENDAR_SESSIONS,
    workflow_bindings: &[
        "market_data_access_and_permission_management",
        "sequence_cleaning_and_feature_construction",
        "pricing_and_calibration_experiments",
    ],
    diagnostic_code: "HALA_FINANCE_MARKET_DATA_CALENDAR_WORKFLOW_BOUND",
};

pub const HALA_FINANCE_MARKET_DATA_ACCEPTANCE_GATES: [HalaFinanceMarketDataAcceptanceGate; 6] = [
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "formal_object_coverage",
        dimension: "functional_coverage",
        metric_id: "required_formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_asset: "market_data_directory/catalog_asset",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "public_workflow_service_coverage",
        dimension: "functional_coverage",
        metric_id: "public_workflow_service_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_asset: "market_data_directory/trading_calendar_service",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "pricing_correctness_and_numerical_stability",
        dimension: "pricing_correctness_and_numerical_stability",
        metric_id: "max_relative_curve_or_surface_error",
        comparator: "<=",
        threshold: 1.0e-8,
        unit: "relative_error",
        evidence_asset: "public_samples/option_research_us_equity_surface",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "risk_consistency",
        dimension: "risk_consistency",
        metric_id: "cross_workflow_risk_delta_gap",
        comparator: "<=",
        threshold: 0.5,
        unit: "bp",
        evidence_asset: "public_samples/fixed_income_cny_curve_pack",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "throughput_and_memory_efficiency",
        dimension: "throughput_and_memory_efficiency",
        metric_id: "min_tick_to_feature_rows_per_second",
        comparator: ">=",
        threshold: 250000.0,
        unit: "rows_per_second",
        evidence_asset: "performance_profiles/throughput_memory_baseline",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "memory_budget_per_row",
        dimension: "throughput_and_memory_efficiency",
        metric_id: "max_intermediate_bytes_per_row",
        comparator: "<=",
        threshold: 256.0,
        unit: "bytes_per_row",
        evidence_asset: "performance_profiles/throughput_memory_baseline",
    },
];

pub const HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_GRANTS: [HalaFinanceMarketDataDatasetAccessGrant; 6] = [
    HalaFinanceMarketDataDatasetAccessGrant {
        grant_id: "grant_hist_bars_quant_research",
        entry_id: "historical_equity_1d_bars_cn_a",
        role_id: "quant_researcher",
        purpose: "research",
        permission_scope: "research_public",
        workflow_id: "market_data_access_and_permission_management",
        valid_from: "2026-03-01",
        valid_until: "2026-12-31",
        workspace_target: "desktop_shell.workspace",
        diagnostic_asset: "market_data_directory/dataset_access_grant_registry/grant_hist_bars_quant_research/diagnostics",
        lineage_asset: "market_data_directory/dataset_access_grant_registry/grant_hist_bars_quant_research/lineage",
    },
    HalaFinanceMarketDataDatasetAccessGrant {
        grant_id: "grant_macro_quant_research",
        entry_id: "macro_indicator_monthly_cn_cpi",
        role_id: "quant_researcher",
        purpose: "research",
        permission_scope: "research_public",
        workflow_id: "market_data_access_and_permission_management",
        valid_from: "2026-03-01",
        valid_until: "2026-12-31",
        workspace_target: "desktop_shell.workspace",
        diagnostic_asset: "market_data_directory/dataset_access_grant_registry/grant_macro_quant_research/diagnostics",
        lineage_asset: "market_data_directory/dataset_access_grant_registry/grant_macro_quant_research/lineage",
    },
    HalaFinanceMarketDataDatasetAccessGrant {
        grant_id: "grant_tick_feature_quant_research",
        entry_id: "futures_tick_trades_cffex_if",
        role_id: "quant_researcher",
        purpose: "feature_engineering",
        permission_scope: "research_restricted",
        workflow_id: "sequence_cleaning_and_feature_construction",
        valid_from: "2026-03-16",
        valid_until: "2026-12-31",
        workspace_target: "project_space",
        diagnostic_asset: "market_data_directory/dataset_access_grant_registry/grant_tick_feature_quant_research/diagnostics",
        lineage_asset: "market_data_directory/dataset_access_grant_registry/grant_tick_feature_quant_research/lineage",
    },
    HalaFinanceMarketDataDatasetAccessGrant {
        grant_id: "grant_order_book_derivatives_engineer",
        entry_id: "options_l2_order_book_sse50etf",
        role_id: "financial_engineering_algorithm_engineer",
        purpose: "pricing_research",
        permission_scope: "desk_restricted",
        workflow_id: "pricing_and_calibration_experiments",
        valid_from: "2026-03-16",
        valid_until: "2026-12-31",
        workspace_target: "project_space",
        diagnostic_asset: "market_data_directory/dataset_access_grant_registry/grant_order_book_derivatives_engineer/diagnostics",
        lineage_asset: "market_data_directory/dataset_access_grant_registry/grant_order_book_derivatives_engineer/lineage",
    },
    HalaFinanceMarketDataDatasetAccessGrant {
        grant_id: "grant_curve_panel_rates_engineer",
        entry_id: "cny_irs_yield_curve_panel",
        role_id: "financial_engineering_algorithm_engineer",
        purpose: "curve_calibration",
        permission_scope: "desk_restricted",
        workflow_id: "pricing_and_calibration_experiments",
        valid_from: "2026-03-16",
        valid_until: "2026-12-31",
        workspace_target: "project_space",
        diagnostic_asset: "market_data_directory/dataset_access_grant_registry/grant_curve_panel_rates_engineer/diagnostics",
        lineage_asset: "market_data_directory/dataset_access_grant_registry/grant_curve_panel_rates_engineer/lineage",
    },
    HalaFinanceMarketDataDatasetAccessGrant {
        grant_id: "grant_factor_pack_quant_research",
        entry_id: "cn_equity_style_factor_pack",
        role_id: "quant_researcher",
        purpose: "factor_research",
        permission_scope: "research_restricted",
        workflow_id: "sequence_cleaning_and_feature_construction",
        valid_from: "2026-03-16",
        valid_until: "2026-12-31",
        workspace_target: "desktop_shell.workspace",
        diagnostic_asset: "market_data_directory/dataset_access_grant_registry/grant_factor_pack_quant_research/diagnostics",
        lineage_asset: "market_data_directory/dataset_access_grant_registry/grant_factor_pack_quant_research/lineage",
    },
];

pub const HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_REGISTRY:
    HalaFinanceMarketDataDatasetAccessGrantRegistry =
    HalaFinanceMarketDataDatasetAccessGrantRegistry {
        asset_id: "dataset_access_grant",
        asset_path: "market_data_directory/dataset_access_grant_registry",
        grants: &HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_GRANTS,
        workflow_bindings: &[
            "market_data_access_and_permission_management",
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        covered_entries: &[
            "historical_equity_1d_bars_cn_a",
            "futures_tick_trades_cffex_if",
            "options_l2_order_book_sse50etf",
            "macro_indicator_monthly_cn_cpi",
            "cny_irs_yield_curve_panel",
            "cn_equity_style_factor_pack",
        ],
        uncovered_entries: &[],
        roles: &[
            "quant_researcher",
            "financial_engineering_algorithm_engineer",
        ],
        permission_scopes: &["research_public", "research_restricted", "desk_restricted"],
        audit_asset: "market_data_directory/dataset_access_grant_registry/audit_log",
        grant_count: HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_GRANTS.len(),
        covered_entry_count: HALA_FINANCE_MARKET_DATA_CATALOG_ENTRIES.len(),
        role_count: 2,
        permission_scope_count: 3,
        catalog_entry_coverage_ratio: 1.0,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PERMISSION_GOVERNANCE_READY",
    };

pub const HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_CONTRACTS:
    [HalaFinanceMarketDataAccessStrategyContract; 3] = [
    HalaFinanceMarketDataAccessStrategyContract {
        strategy_id: "access_strategy.market_data_access_and_permission_management.quant_researcher",
        workflow_id: "market_data_access_and_permission_management",
        role_id: "quant_researcher",
        workflow_binding_id: "binding_market_data_access_and_permission_management",
        access_profile_id: "market_data_access_quant_researcher",
        calendar_id: "cn_trading_calendar_core",
        directory_asset_id: "market_data_catalog",
        access_registry_id: "dataset_access_grant",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
        ],
        workflow_outputs: &[
            "market_data_catalog",
            "dataset_access_grant",
            "market_data_access_strategy",
        ],
        required_permission_scopes: &[
            "research_public",
            "research_restricted",
            "desk_restricted",
        ],
        requested_entry_ids: &[
            "historical_equity_1d_bars_cn_a",
            "macro_indicator_monthly_cn_cpi",
        ],
        requested_purposes: &["research", "research"],
        served_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "market_data_access_strategy",
        ],
        workspace_target: "task_scheduler",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY",
    },
    HalaFinanceMarketDataAccessStrategyContract {
        strategy_id: "access_strategy.sequence_cleaning_and_feature_construction.quant_researcher",
        workflow_id: "sequence_cleaning_and_feature_construction",
        role_id: "quant_researcher",
        workflow_binding_id: "binding_sequence_cleaning_and_feature_construction",
        access_profile_id: "sequence_feature_quant_researcher",
        calendar_id: "cn_trading_calendar_core",
        directory_asset_id: "market_data_catalog",
        access_registry_id: "dataset_access_grant",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "factor_library",
        ],
        workflow_outputs: &["factor_library", "factor_exposure_report"],
        required_permission_scopes: &["research_public", "research_restricted"],
        requested_entry_ids: &[
            "futures_tick_trades_cffex_if",
            "cn_equity_style_factor_pack",
        ],
        requested_purposes: &["feature_engineering", "factor_research"],
        served_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "factor_library",
            "factor_exposure_report",
        ],
        workspace_target: "desktop_shell.workspace",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY",
    },
    HalaFinanceMarketDataAccessStrategyContract {
        strategy_id: "access_strategy.pricing_and_calibration_experiments.financial_engineering_algorithm_engineer",
        workflow_id: "pricing_and_calibration_experiments",
        role_id: "financial_engineering_algorithm_engineer",
        workflow_binding_id: "binding_pricing_and_calibration_experiments",
        access_profile_id: "pricing_calibration_engineer",
        calendar_id: "cn_trading_calendar_core",
        directory_asset_id: "market_data_catalog",
        access_registry_id: "dataset_access_grant",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        workflow_outputs: &["yield_curve_panel_warehouse", "factor_exposure_report"],
        required_permission_scopes: &["desk_restricted", "research_restricted"],
        requested_entry_ids: &[
            "options_l2_order_book_sse50etf",
            "cny_irs_yield_curve_panel",
        ],
        requested_purposes: &["pricing_research", "curve_calibration"],
        served_assets: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        workspace_target: "project_space",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY:
    HalaFinanceMarketDataAccessStrategyRegistry = HalaFinanceMarketDataAccessStrategyRegistry {
    asset_id: "market_data_access_strategy",
    asset_path: "market_data_directory/access_strategy_registry",
    strategies: &HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_CONTRACTS,
    workflow_ids: &[
        "market_data_access_and_permission_management",
        "sequence_cleaning_and_feature_construction",
        "pricing_and_calibration_experiments",
    ],
    role_ids: &[
        "quant_researcher",
        "financial_engineering_algorithm_engineer",
    ],
    calendar_ids: &["cn_trading_calendar_core"],
    access_registry_id: "dataset_access_grant",
    workflow_coverage_ratio: 1.0,
    audit_asset: "market_data_directory/access_strategy_registry/audit",
    strategy_count: HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_CONTRACTS.len(),
    workflow_count: 3,
    role_count: 2,
    diagnostic_code: "HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_READY",
};

pub const HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURES: [HalaFinanceMarketDataFactorExposure; 4] = [
    HalaFinanceMarketDataFactorExposure {
        factor_id: "value_book_to_price",
        net_exposure: 0.84,
        gross_exposure: 0.91,
        diagnostic_tag: "stable",
    },
    HalaFinanceMarketDataFactorExposure {
        factor_id: "quality_return_on_equity",
        net_exposure: 0.37,
        gross_exposure: 0.44,
        diagnostic_tag: "stable",
    },
    HalaFinanceMarketDataFactorExposure {
        factor_id: "low_volatility_63d",
        net_exposure: -0.29,
        gross_exposure: 0.35,
        diagnostic_tag: "stable",
    },
    HalaFinanceMarketDataFactorExposure {
        factor_id: "liquidity_turnover_21d",
        net_exposure: 0.18,
        gross_exposure: 0.27,
        diagnostic_tag: "watch",
    },
];

pub const HALA_FINANCE_MARKET_DATA_FACTOR_DEFINITIONS: [HalaFinanceMarketDataFactorDefinition; 4] = [
    HalaFinanceMarketDataFactorDefinition {
        factor_id: "value_book_to_price",
        display_name: "Book To Price",
        category: "value",
        frequency: "daily",
        owner_role: "quant_researcher",
        methodology_asset: "factor_research/factor_library/value_book_to_price/methodology",
        metadata_asset: "factor_research/factor_library/value_book_to_price/metadata",
        exposure_report_asset: "factor_research/exposure_reports/latest",
    },
    HalaFinanceMarketDataFactorDefinition {
        factor_id: "quality_return_on_equity",
        display_name: "Return On Equity",
        category: "quality",
        frequency: "daily",
        owner_role: "quant_researcher",
        methodology_asset: "factor_research/factor_library/quality_return_on_equity/methodology",
        metadata_asset: "factor_research/factor_library/quality_return_on_equity/metadata",
        exposure_report_asset: "factor_research/exposure_reports/latest",
    },
    HalaFinanceMarketDataFactorDefinition {
        factor_id: "low_volatility_63d",
        display_name: "Low Volatility 63d",
        category: "low_volatility",
        frequency: "daily",
        owner_role: "quant_researcher",
        methodology_asset: "factor_research/factor_library/low_volatility_63d/methodology",
        metadata_asset: "factor_research/factor_library/low_volatility_63d/metadata",
        exposure_report_asset: "factor_research/exposure_reports/latest",
    },
    HalaFinanceMarketDataFactorDefinition {
        factor_id: "liquidity_turnover_21d",
        display_name: "Turnover 21d",
        category: "liquidity",
        frequency: "daily",
        owner_role: "quant_researcher",
        methodology_asset: "factor_research/factor_library/liquidity_turnover_21d/methodology",
        metadata_asset: "factor_research/factor_library/liquidity_turnover_21d/metadata",
        exposure_report_asset: "factor_research/exposure_reports/latest",
    },
];

pub const HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_ASSET: HalaFinanceMarketDataFactorLibraryAsset =
    HalaFinanceMarketDataFactorLibraryAsset {
        asset_id: "factor_library",
        display_name: "Factor Library",
        factor_set_id: "cn_equity_style_factor_pack",
        asset_path: "factor_research/factor_library",
        factors: &HALA_FINANCE_MARKET_DATA_FACTOR_DEFINITIONS,
        supported_workflows: &[
            "sequence_cleaning_and_feature_construction",
            "pricing_and_calibration_experiments",
        ],
        factor_count: HALA_FINANCE_MARKET_DATA_FACTOR_DEFINITIONS.len(),
        diagnostic_code: "HALA_FINANCE_FACTOR_LIBRARY_OBJECT_FROZEN",
    };

pub const HALA_FINANCE_MARKET_DATA_EXPOSURE_REPORT: HalaFinanceMarketDataExposureReport =
    HalaFinanceMarketDataExposureReport {
        report_id: "factor_exposure.cn_a.large_cap.2026-03-20",
        factor_set_id: "cn_equity_style_factor_pack",
        universe_id: "cn_a_large_cap",
        asof_date: "2026-03-20",
        methodology_version: "hala.factor.exposure.v1",
        exposures: &HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURES,
        diagnostics_asset: "factor_research/exposure_reports/latest/diagnostics",
        lineage_asset: "factor_research/exposure_reports/latest/lineage",
        factor_count: HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURES.len(),
        largest_abs_exposure: 0.84,
    };

pub const HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_POLICIES:
    [HalaFinanceMarketDataMissingValueRepairPolicy; 4] = [
    HalaFinanceMarketDataMissingValueRepairPolicy {
        field_name: "last_price",
        primary_strategy: "forward_fill_same_session",
        fallback_strategy: "backward_fill_same_session_then_global_mean",
        baseline_source: "global_mean",
        reset_scope: "session_and_instrument",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_REPAIR_LAST_PRICE_POLICY_READY",
    },
    HalaFinanceMarketDataMissingValueRepairPolicy {
        field_name: "spread_bps",
        primary_strategy: "forward_fill_same_session",
        fallback_strategy: "backward_fill_same_session_then_global_mean",
        baseline_source: "global_mean",
        reset_scope: "session_and_instrument",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_REPAIR_SPREAD_POLICY_READY",
    },
    HalaFinanceMarketDataMissingValueRepairPolicy {
        field_name: "volume_ratio_5m",
        primary_strategy: "forward_fill_same_session",
        fallback_strategy: "backward_fill_same_session_then_global_mean",
        baseline_source: "global_mean",
        reset_scope: "session_and_instrument",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_REPAIR_VOLUME_POLICY_READY",
    },
    HalaFinanceMarketDataMissingValueRepairPolicy {
        field_name: "microprice_bias",
        primary_strategy: "forward_fill_same_session",
        fallback_strategy: "backward_fill_same_session_then_global_mean",
        baseline_source: "global_mean",
        reset_scope: "session_and_instrument",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_REPAIR_MICROPRICE_POLICY_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_POLICIES:
    [HalaFinanceMarketDataOutlierClippingPolicy; 4] = [
    HalaFinanceMarketDataOutlierClippingPolicy {
        field_name: "last_price",
        detector: "median_absolute_deviation",
        lower_strategy: "winsorize_to_lower_bound",
        upper_strategy: "winsorize_to_upper_bound",
        mad_multiplier: 6.0,
        min_scale: 0.5,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_OUTLIER_LAST_PRICE_POLICY_READY",
    },
    HalaFinanceMarketDataOutlierClippingPolicy {
        field_name: "spread_bps",
        detector: "median_absolute_deviation",
        lower_strategy: "winsorize_to_lower_bound",
        upper_strategy: "winsorize_to_upper_bound",
        mad_multiplier: 6.0,
        min_scale: 0.25,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_OUTLIER_SPREAD_POLICY_READY",
    },
    HalaFinanceMarketDataOutlierClippingPolicy {
        field_name: "volume_ratio_5m",
        detector: "median_absolute_deviation",
        lower_strategy: "winsorize_to_lower_bound",
        upper_strategy: "winsorize_to_upper_bound",
        mad_multiplier: 6.0,
        min_scale: 0.05,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_OUTLIER_VOLUME_POLICY_READY",
    },
    HalaFinanceMarketDataOutlierClippingPolicy {
        field_name: "microprice_bias",
        detector: "median_absolute_deviation",
        lower_strategy: "winsorize_to_lower_bound",
        upper_strategy: "winsorize_to_upper_bound",
        mad_multiplier: 6.0,
        min_scale: 0.02,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_OUTLIER_MICROPRICE_POLICY_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_PERMISSIONED_TICK_FEATURE_SAMPLE:
    [HalaFinanceMarketDataPermissionedTickFeatureRow; 9] = [
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260319_093000",
        session_date: "2026-03-19",
        bucket_start: "09:30:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: None,
        spread_bps: Some(7.2),
        volume_ratio_5m: None,
        microprice_bias: Some(-0.03),
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260319_093500",
        session_date: "2026-03-19",
        bucket_start: "09:35:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: Some(101.24),
        spread_bps: None,
        volume_ratio_5m: Some(1.08),
        microprice_bias: None,
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260319_094000",
        session_date: "2026-03-19",
        bucket_start: "09:40:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: Some(101.31),
        spread_bps: Some(6.8),
        volume_ratio_5m: Some(1.12),
        microprice_bias: Some(0.04),
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260319_094500",
        session_date: "2026-03-19",
        bucket_start: "09:45:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: None,
        spread_bps: Some(6.5),
        volume_ratio_5m: Some(1.05),
        microprice_bias: Some(0.02),
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260320_093000",
        session_date: "2026-03-20",
        bucket_start: "09:30:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: Some(101.52),
        spread_bps: Some(6.4),
        volume_ratio_5m: None,
        microprice_bias: None,
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260320_093500",
        session_date: "2026-03-20",
        bucket_start: "09:35:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: Some(101.48),
        spread_bps: None,
        volume_ratio_5m: Some(0.94),
        microprice_bias: Some(-0.01),
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260320_094000",
        session_date: "2026-03-20",
        bucket_start: "09:40:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: None,
        spread_bps: Some(6.1),
        volume_ratio_5m: Some(0.97),
        microprice_bias: Some(0.03),
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260320_094500",
        session_date: "2026-03-20",
        bucket_start: "09:45:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: Some(101.63),
        spread_bps: Some(6.0),
        volume_ratio_5m: Some(1.03),
        microprice_bias: Some(0.01),
    },
    HalaFinanceMarketDataPermissionedTickFeatureRow {
        row_id: "tick_feature_cn_a_20260323_093000",
        session_date: "2026-03-23",
        bucket_start: "09:30:00",
        instrument_id: "600000.SH",
        permission_scope: "research_restricted",
        last_price: None,
        spread_bps: None,
        volume_ratio_5m: None,
        microprice_bias: None,
    },
];

pub const HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENTS:
    [HalaFinanceMarketDataCorporateActionEvent; 2] = [
    HalaFinanceMarketDataCorporateActionEvent {
        event_id: "event_split_600000sh_20260318",
        instrument_id: "600000.SH",
        ex_date: "2026-03-18",
        action_type: "split",
        ratio_numerator: 2.0,
        ratio_denominator: 1.0,
        cash_amount: 0.0,
        currency: "CNY",
        reference_session_date: "2026-03-17",
        reference_close_price: 25.80,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_SPLIT_READY",
    },
    HalaFinanceMarketDataCorporateActionEvent {
        event_id: "event_cash_dividend_600000sh_20260320",
        instrument_id: "600000.SH",
        ex_date: "2026-03-20",
        action_type: "cash_dividend",
        ratio_numerator: 1.0,
        ratio_denominator: 1.0,
        cash_amount: 0.32,
        currency: "CNY",
        reference_session_date: "2026-03-19",
        reference_close_price: 12.80,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_DIVIDEND_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_PRICE_SAMPLE:
    [HalaFinanceMarketDataCorporateActionPriceRow; 6] = [
    HalaFinanceMarketDataCorporateActionPriceRow {
        row_id: "corp_action_600000sh_20260316",
        session_date: "2026-03-16",
        instrument_id: "600000.SH",
        close_price: 25.30,
        volume: 1200000.0,
    },
    HalaFinanceMarketDataCorporateActionPriceRow {
        row_id: "corp_action_600000sh_20260317",
        session_date: "2026-03-17",
        instrument_id: "600000.SH",
        close_price: 25.80,
        volume: 1180000.0,
    },
    HalaFinanceMarketDataCorporateActionPriceRow {
        row_id: "corp_action_600000sh_20260318",
        session_date: "2026-03-18",
        instrument_id: "600000.SH",
        close_price: 12.72,
        volume: 2410000.0,
    },
    HalaFinanceMarketDataCorporateActionPriceRow {
        row_id: "corp_action_600000sh_20260319",
        session_date: "2026-03-19",
        instrument_id: "600000.SH",
        close_price: 12.80,
        volume: 2480000.0,
    },
    HalaFinanceMarketDataCorporateActionPriceRow {
        row_id: "corp_action_600000sh_20260320",
        session_date: "2026-03-20",
        instrument_id: "600000.SH",
        close_price: 12.48,
        volume: 2520000.0,
    },
    HalaFinanceMarketDataCorporateActionPriceRow {
        row_id: "corp_action_600000sh_20260323",
        session_date: "2026-03-23",
        instrument_id: "600000.SH",
        close_price: 12.66,
        volume: 2395000.0,
    },
];

pub const HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTED_REFERENCE:
    [HalaFinanceMarketDataCorporateActionAdjustedRow; 6] = [
    HalaFinanceMarketDataCorporateActionAdjustedRow {
        row_id: "corp_action_600000sh_20260316",
        session_date: "2026-03-16",
        instrument_id: "600000.SH",
        raw_close_price: 25.30,
        adjusted_close_price: 12.33375,
        raw_volume: 1200000.0,
        adjusted_volume: 2400000.0,
        cumulative_price_factor: 0.4875,
        cumulative_volume_factor: 2.0,
        applied_event_count: 2,
    },
    HalaFinanceMarketDataCorporateActionAdjustedRow {
        row_id: "corp_action_600000sh_20260317",
        session_date: "2026-03-17",
        instrument_id: "600000.SH",
        raw_close_price: 25.80,
        adjusted_close_price: 12.5775,
        raw_volume: 1180000.0,
        adjusted_volume: 2360000.0,
        cumulative_price_factor: 0.4875,
        cumulative_volume_factor: 2.0,
        applied_event_count: 2,
    },
    HalaFinanceMarketDataCorporateActionAdjustedRow {
        row_id: "corp_action_600000sh_20260318",
        session_date: "2026-03-18",
        instrument_id: "600000.SH",
        raw_close_price: 12.72,
        adjusted_close_price: 12.402,
        raw_volume: 2410000.0,
        adjusted_volume: 2410000.0,
        cumulative_price_factor: 0.975,
        cumulative_volume_factor: 1.0,
        applied_event_count: 1,
    },
    HalaFinanceMarketDataCorporateActionAdjustedRow {
        row_id: "corp_action_600000sh_20260319",
        session_date: "2026-03-19",
        instrument_id: "600000.SH",
        raw_close_price: 12.80,
        adjusted_close_price: 12.48,
        raw_volume: 2480000.0,
        adjusted_volume: 2480000.0,
        cumulative_price_factor: 0.975,
        cumulative_volume_factor: 1.0,
        applied_event_count: 1,
    },
    HalaFinanceMarketDataCorporateActionAdjustedRow {
        row_id: "corp_action_600000sh_20260320",
        session_date: "2026-03-20",
        instrument_id: "600000.SH",
        raw_close_price: 12.48,
        adjusted_close_price: 12.48,
        raw_volume: 2520000.0,
        adjusted_volume: 2520000.0,
        cumulative_price_factor: 1.0,
        cumulative_volume_factor: 1.0,
        applied_event_count: 0,
    },
    HalaFinanceMarketDataCorporateActionAdjustedRow {
        row_id: "corp_action_600000sh_20260323",
        session_date: "2026-03-23",
        instrument_id: "600000.SH",
        raw_close_price: 12.66,
        adjusted_close_price: 12.66,
        raw_volume: 2395000.0,
        adjusted_volume: 2395000.0,
        cumulative_price_factor: 1.0,
        cumulative_volume_factor: 1.0,
        applied_event_count: 0,
    },
];

pub const HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_NODES:
    [HalaFinanceMarketDataVolatilitySurfaceNode; 9] = [
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 0.25,
        moneyness: 0.90,
        implied_vol: 0.220,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 0.25,
        moneyness: 1.00,
        implied_vol: 0.210,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 0.25,
        moneyness: 1.10,
        implied_vol: 0.200,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 0.50,
        moneyness: 0.90,
        implied_vol: 0.230,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 0.50,
        moneyness: 1.00,
        implied_vol: 0.220,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 0.50,
        moneyness: 1.10,
        implied_vol: 0.210,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 1.00,
        moneyness: 0.90,
        implied_vol: 0.250,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 1.00,
        moneyness: 1.00,
        implied_vol: 0.240,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceNode {
        surface_id: "cn_a_share_call_surface_20260320",
        asof_date: "2026-03-20",
        underlying_id: "600000.SH",
        tenor_years: 1.00,
        moneyness: 1.10,
        implied_vol: 0.230,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_QUERY_SAMPLE:
    [HalaFinanceMarketDataVolatilitySurfaceQuery; 5] = [
    HalaFinanceMarketDataVolatilitySurfaceQuery {
        query_id: "surface_query_exact_atm_half_year",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.50,
        moneyness: 1.00,
    },
    HalaFinanceMarketDataVolatilitySurfaceQuery {
        query_id: "surface_query_linear_moneyness_mid",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.50,
        moneyness: 0.95,
    },
    HalaFinanceMarketDataVolatilitySurfaceQuery {
        query_id: "surface_query_linear_tenor_atm",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.75,
        moneyness: 1.00,
    },
    HalaFinanceMarketDataVolatilitySurfaceQuery {
        query_id: "surface_query_bilinear_left_skew",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.75,
        moneyness: 0.95,
    },
    HalaFinanceMarketDataVolatilitySurfaceQuery {
        query_id: "surface_query_bilinear_right_wing",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.375,
        moneyness: 1.05,
    },
];

pub const HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_INTERPOLATED_REFERENCE:
    [HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow; 5] = [
    HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow {
        query_id: "surface_query_exact_atm_half_year",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.50,
        moneyness: 1.00,
        interpolated_vol: 0.220,
        lower_tenor_years: 0.50,
        upper_tenor_years: 0.50,
        lower_moneyness: 1.00,
        upper_moneyness: 1.00,
        interpolation_mode: "exact_match",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow {
        query_id: "surface_query_linear_moneyness_mid",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.50,
        moneyness: 0.95,
        interpolated_vol: 0.225,
        lower_tenor_years: 0.50,
        upper_tenor_years: 0.50,
        lower_moneyness: 0.90,
        upper_moneyness: 1.00,
        interpolation_mode: "linear_moneyness",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow {
        query_id: "surface_query_linear_tenor_atm",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.75,
        moneyness: 1.00,
        interpolated_vol: 0.230,
        lower_tenor_years: 0.50,
        upper_tenor_years: 1.00,
        lower_moneyness: 1.00,
        upper_moneyness: 1.00,
        interpolation_mode: "linear_tenor",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow {
        query_id: "surface_query_bilinear_left_skew",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.75,
        moneyness: 0.95,
        interpolated_vol: 0.235,
        lower_tenor_years: 0.50,
        upper_tenor_years: 1.00,
        lower_moneyness: 0.90,
        upper_moneyness: 1.00,
        interpolation_mode: "bilinear",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
    },
    HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow {
        query_id: "surface_query_bilinear_right_wing",
        surface_id: "cn_a_share_call_surface_20260320",
        tenor_years: 0.375,
        moneyness: 1.05,
        interpolated_vol: 0.210,
        lower_tenor_years: 0.25,
        upper_tenor_years: 0.50,
        lower_moneyness: 1.00,
        upper_moneyness: 1.10,
        interpolation_mode: "bilinear",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_MONTE_CARLO_PRICING_TASK_TICKET:
    HalaFinanceMarketDataMonteCarloPricingTaskTicket =
    HalaFinanceMarketDataMonteCarloPricingTaskTicket {
        ticket_id: "mc_pricing_cn_a_call_9m_atm_20260320",
        workflow_id: "pricing_and_calibration_experiments",
        scenario_id: "option_research_us_equity_surface",
        underlying_id: "600000.SH",
        curve_query_id: "curve_fit_query_9m",
        curve_workflow_id: "pricing_and_calibration_experiments",
        curve_version_id: "curve.cny_irs.20260320.v3",
        factor_report_id: "factor_exposure.cn_a.large_cap.2026-03-20",
        volatility_surface_id: "cn_a_share_call_surface_20260320",
        volatility_query_id: "surface_query_linear_tenor_atm",
        option_type: "call",
        exercise_style: "european",
        valuation_date: "2026-03-20",
        maturity_years: 0.75,
        spot: 100.0,
        strike: 100.0,
        risk_free_rate_percent: 1.914000000000,
        implied_vol: 0.230000000000,
        simulation_count: 8192,
        time_step_count: 48,
        antithetic: true,
        rng_seed: 0xD20260320u64,
        confidence_level: 0.95,
        input_assets: &[
            "public_samples/option_research_us_equity_surface",
            "fixed_income/yield_curve_panel_warehouse",
            "factor_research/exposure_reports/latest",
            "internal_samples/volatility_surface_interpolation_benchmark",
        ],
        report_asset: "pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm",
        diagnostics_asset: "pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm/diagnostics",
        lineage_asset: "pricing/monte_carlo/pricing_task_ticket/cn_a_call_9m_atm/lineage",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_MC_TASK_TICKET_READY",
    };

pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_VERSIONS:
    [HalaFinanceMarketDataYieldCurvePanelVersion; 3] = [
    HalaFinanceMarketDataYieldCurvePanelVersion {
        version_id: "curve.cny_irs.20260318.v1",
        asof_date: "2026-03-18",
        source_batch: "curve_batch_20260318_1730",
        diagnostic_status: "pass_with_warnings",
        lineage_hash: "lineage-a91f3c5d",
        storage_layout: "parquet_arrow_dense_panel",
    },
    HalaFinanceMarketDataYieldCurvePanelVersion {
        version_id: "curve.cny_irs.20260319.v2",
        asof_date: "2026-03-19",
        source_batch: "curve_batch_20260319_1730",
        diagnostic_status: "pass",
        lineage_hash: "lineage-b83c1f04",
        storage_layout: "parquet_arrow_dense_panel",
    },
    HalaFinanceMarketDataYieldCurvePanelVersion {
        version_id: "curve.cny_irs.20260320.v3",
        asof_date: "2026-03-20",
        source_batch: "curve_batch_20260320_1730",
        diagnostic_status: "pass",
        lineage_hash: "lineage-c62e4ad2",
        storage_layout: "parquet_arrow_dense_panel",
    },
];

pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_WAREHOUSE:
    HalaFinanceMarketDataYieldCurvePanelWarehouse = HalaFinanceMarketDataYieldCurvePanelWarehouse {
    warehouse_id: "cny_irs_yield_curve_panel_warehouse",
    curve_family: "irs_zero_curve",
    currency: "CNY",
    versions: &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_VERSIONS,
    panel_count: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_VERSIONS.len(),
    latest_version_id: "curve.cny_irs.20260320.v3",
    metadata_asset: "fixed_income/yield_curve_panel_warehouse/metadata",
    diagnostics_asset: "fixed_income/yield_curve_panel_warehouse/diagnostics",
    lineage_asset: "fixed_income/yield_curve_panel_warehouse/lineage",
    unit: "percent",
    storage_layout: "parquet_arrow_hdf5",
    interpolation_policy: "shape_preserving_linear_in_log_discount",
    workspace_targets: &["project_space", "desktop_shell.workspace"],
};

pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_THRESHOLD_BPS: f64 = 0.5;

pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_QUOTES:
    [HalaFinanceMarketDataYieldCurveFittingQuote; 15] = [
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_access_3m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.25,
        zero_rate_percent: 1.820,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_access_6m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.50,
        zero_rate_percent: 1.865,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_access_12m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 1.00,
        zero_rate_percent: 1.940,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_access_24m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 2.00,
        zero_rate_percent: 2.080,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_access_60m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 5.00,
        zero_rate_percent: 2.325,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_feature_3m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.25,
        zero_rate_percent: 1.822,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_feature_6m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.50,
        zero_rate_percent: 1.867,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_feature_12m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 1.00,
        zero_rate_percent: 1.943,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_feature_24m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 2.00,
        zero_rate_percent: 2.083,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_feature_60m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 5.00,
        zero_rate_percent: 2.328,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_pricing_3m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.25,
        zero_rate_percent: 1.819,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_pricing_6m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.50,
        zero_rate_percent: 1.864,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_pricing_12m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 1.00,
        zero_rate_percent: 1.939,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_pricing_24m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 2.00,
        zero_rate_percent: 2.081,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
    HalaFinanceMarketDataYieldCurveFittingQuote {
        quote_id: "curve_fit_pricing_60m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 5.00,
        zero_rate_percent: 2.327,
        source_asset: "fixed_income/yield_curve_panel_warehouse",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_QUOTE_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_QUERY_SAMPLE:
    [HalaFinanceMarketDataYieldCurveFittingQuery; 5] = [
    HalaFinanceMarketDataYieldCurveFittingQuery {
        query_id: "curve_fit_query_3m",
        tenor_years: 0.25,
    },
    HalaFinanceMarketDataYieldCurveFittingQuery {
        query_id: "curve_fit_query_9m",
        tenor_years: 0.75,
    },
    HalaFinanceMarketDataYieldCurveFittingQuery {
        query_id: "curve_fit_query_18m",
        tenor_years: 1.50,
    },
    HalaFinanceMarketDataYieldCurveFittingQuery {
        query_id: "curve_fit_query_42m",
        tenor_years: 3.50,
    },
    HalaFinanceMarketDataYieldCurveFittingQuery {
        query_id: "curve_fit_query_60m",
        tenor_years: 5.00,
    },
];

pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTED_REFERENCE:
    [HalaFinanceMarketDataYieldCurveFittedRow; 15] = [
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_3m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.25,
        fitted_zero_rate_percent: 1.820000000000,
        discount_factor: 0.995460335568,
        lower_anchor_tenor_years: 0.25,
        upper_anchor_tenor_years: 0.25,
        interpolation_mode: "exact_match",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_3m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.25,
        fitted_zero_rate_percent: 1.822000000000,
        discount_factor: 0.995455358279,
        lower_anchor_tenor_years: 0.25,
        upper_anchor_tenor_years: 0.25,
        interpolation_mode: "exact_match",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_3m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.25,
        fitted_zero_rate_percent: 1.819000000000,
        discount_factor: 0.995462824222,
        lower_anchor_tenor_years: 0.25,
        upper_anchor_tenor_years: 0.25,
        interpolation_mode: "exact_match",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_9m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.75,
        fitted_zero_rate_percent: 1.915000000000,
        discount_factor: 0.985740148685,
        lower_anchor_tenor_years: 0.50,
        upper_anchor_tenor_years: 1.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.366666666667,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_9m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.75,
        fitted_zero_rate_percent: 1.917666666667,
        discount_factor: 0.985720434079,
        lower_anchor_tenor_years: 0.50,
        upper_anchor_tenor_years: 1.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.366666666667,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_9m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 0.75,
        fitted_zero_rate_percent: 1.914000000000,
        discount_factor: 0.985747541764,
        lower_anchor_tenor_years: 0.50,
        upper_anchor_tenor_years: 1.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.366666666667,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_18m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 1.50,
        fitted_zero_rate_percent: 2.033333333333,
        discount_factor: 0.969960432067,
        lower_anchor_tenor_years: 1.00,
        upper_anchor_tenor_years: 2.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_18m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 1.50,
        fitted_zero_rate_percent: 2.036333333333,
        discount_factor: 0.969916784830,
        lower_anchor_tenor_years: 1.00,
        upper_anchor_tenor_years: 2.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_18m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 1.50,
        fitted_zero_rate_percent: 2.033666666667,
        discount_factor: 0.969955582277,
        lower_anchor_tenor_years: 1.00,
        upper_anchor_tenor_years: 2.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_42m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 3.50,
        fitted_zero_rate_percent: 2.255000000000,
        discount_factor: 0.924109230038,
        lower_anchor_tenor_years: 2.00,
        upper_anchor_tenor_years: 5.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_42m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 3.50,
        fitted_zero_rate_percent: 2.258000000000,
        discount_factor: 0.924012203663,
        lower_anchor_tenor_years: 2.00,
        upper_anchor_tenor_years: 5.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_42m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 3.50,
        fitted_zero_rate_percent: 2.256714285714,
        discount_factor: 0.924053785148,
        lower_anchor_tenor_years: 2.00,
        upper_anchor_tenor_years: 5.00,
        interpolation_mode: "log_discount_linear",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_60m",
        workflow_id: "market_data_access_and_permission_management",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 5.00,
        fitted_zero_rate_percent: 2.325000000000,
        discount_factor: 0.890252632317,
        lower_anchor_tenor_years: 5.00,
        upper_anchor_tenor_years: 5.00,
        interpolation_mode: "exact_match",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_60m",
        workflow_id: "sequence_cleaning_and_feature_construction",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 5.00,
        fitted_zero_rate_percent: 2.328000000000,
        discount_factor: 0.890119104437,
        lower_anchor_tenor_years: 5.00,
        upper_anchor_tenor_years: 5.00,
        interpolation_mode: "exact_match",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
    HalaFinanceMarketDataYieldCurveFittedRow {
        query_id: "curve_fit_query_60m",
        workflow_id: "pricing_and_calibration_experiments",
        version_id: "curve.cny_irs.20260320.v3",
        tenor_years: 5.00,
        fitted_zero_rate_percent: 2.327000000000,
        discount_factor: 0.890163611505,
        lower_anchor_tenor_years: 5.00,
        upper_anchor_tenor_years: 5.00,
        interpolation_mode: "exact_match",
        cross_workflow_delta_gap_bps: 0.300000000000,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_PROMOTION_RULES: [HalaFinanceMarketDataPromotionRule; 5] = [
    HalaFinanceMarketDataPromotionRule {
        lane_id: "missing_value_repair_evaluation_lane",
        display_name: "Missing Value Repair",
        current_commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        target_commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage_target: HalaFinanceMarketDataStage::FirstUsableCapability,
        required_acceptance_case: "permissioned_tick_to_feature_pipeline",
        required_gate: "throughput_and_memory_efficiency",
        exit_condition: "promote after the self-developed repair path passes the permissioned tick-to-feature workflow without bridge-only shortcuts",
        diagnostics_asset: "internal_samples/missing_value_repair_evaluation/diagnostics",
    },
    HalaFinanceMarketDataPromotionRule {
        lane_id: "outlier_clipping_evaluation_lane",
        display_name: "Outlier Clipping",
        current_commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        target_commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage_target: HalaFinanceMarketDataStage::FirstUsableCapability,
        required_acceptance_case: "permissioned_tick_to_feature_pipeline",
        required_gate: "throughput_and_memory_efficiency",
        exit_condition: "promote after the self-developed clipping path remains within the rows-per-second and bytes-per-row gates",
        diagnostics_asset: "internal_samples/outlier_clipping_evaluation/diagnostics",
    },
    HalaFinanceMarketDataPromotionRule {
        lane_id: "corporate_action_adjustment_benchmark_lane",
        display_name: "Corporate Action Adjustment",
        current_commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        target_commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage_target: HalaFinanceMarketDataStage::CrossModuleCoordination,
        required_acceptance_case: "corporate_action_adjustment_benchmark",
        required_gate: "risk_consistency",
        exit_condition: "promote after the adjustment chain is benchmarkable, diagnosable, and consistent across market-data, feature, and pricing workflows",
        diagnostics_asset: "internal_samples/corporate_action_adjustment_benchmark/diagnostics",
    },
    HalaFinanceMarketDataPromotionRule {
        lane_id: "volatility_surface_interpolation_benchmark_lane",
        display_name: "Volatility Surface Interpolation",
        current_commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        target_commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage_target: HalaFinanceMarketDataStage::PerformanceClosure,
        required_acceptance_case: "volatility_surface_interpolation_benchmark",
        required_gate: "pricing_correctness_and_numerical_stability",
        exit_condition: "promote after the self-developed surface interpolation path passes the shared benchmark and unified diagnostic language without topic-private failure modes",
        diagnostics_asset: "internal_samples/volatility_surface_interpolation_benchmark/diagnostics",
    },
    HalaFinanceMarketDataPromotionRule {
        lane_id: "yield_curve_fitting_bridge_evaluation",
        display_name: "Yield Curve Fitting",
        current_commitment: HalaFinanceMarketDataCommitmentLevel::InternalValidation,
        target_commitment: HalaFinanceMarketDataCommitmentLevel::PublicMainline,
        stage_target: HalaFinanceMarketDataStage::CrossModuleCoordination,
        required_acceptance_case: "yield_curve_fitting_bridge_validation",
        required_gate: "risk_consistency",
        exit_condition: "promote after the self-developed curve fitting path is shared by market-data access, feature construction, and pricing workflows",
        diagnostics_asset: "internal_samples/yield_curve_fitting_bridge_validation/diagnostics",
    },
];

pub const HALA_FINANCE_MARKET_DATA_PROMOTION_STATUSES: [HalaFinanceMarketDataPromotionStatus; 5] = [
    HalaFinanceMarketDataPromotionStatus {
        lane_id: "missing_value_repair_evaluation_lane",
        current_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        target_stage: HalaFinanceMarketDataStage::FirstUsableCapability,
        ready_in_current_stage: true,
        blocking_acceptance_case: "permissioned_tick_to_feature_pipeline",
        blocking_gate: "throughput_and_memory_efficiency",
        next_action: "promotion rule satisfied; advance missing-value repair into the first usable capability stage",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
    },
    HalaFinanceMarketDataPromotionStatus {
        lane_id: "outlier_clipping_evaluation_lane",
        current_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        target_stage: HalaFinanceMarketDataStage::FirstUsableCapability,
        ready_in_current_stage: true,
        blocking_acceptance_case: "permissioned_tick_to_feature_pipeline",
        blocking_gate: "throughput_and_memory_efficiency",
        next_action: "promotion rule satisfied; advance outlier clipping into the first usable capability stage",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
    },
    HalaFinanceMarketDataPromotionStatus {
        lane_id: "corporate_action_adjustment_benchmark_lane",
        current_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        target_stage: HalaFinanceMarketDataStage::CrossModuleCoordination,
        ready_in_current_stage: true,
        blocking_acceptance_case: "corporate_action_adjustment_benchmark",
        blocking_gate: "risk_consistency",
        next_action: "promotion rule satisfied; advance corporate action adjustment into cross-module coordination",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
    },
    HalaFinanceMarketDataPromotionStatus {
        lane_id: "volatility_surface_interpolation_benchmark_lane",
        current_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        target_stage: HalaFinanceMarketDataStage::PerformanceClosure,
        ready_in_current_stage: true,
        blocking_acceptance_case: "volatility_surface_interpolation_benchmark",
        blocking_gate: "pricing_correctness_and_numerical_stability",
        next_action: "promotion rule satisfied; advance volatility surface interpolation into performance closure",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
    },
    HalaFinanceMarketDataPromotionStatus {
        lane_id: "yield_curve_fitting_bridge_evaluation",
        current_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        target_stage: HalaFinanceMarketDataStage::CrossModuleCoordination,
        ready_in_current_stage: true,
        blocking_acceptance_case: "yield_curve_fitting_bridge_validation",
        blocking_gate: "risk_consistency",
        next_action: "promotion rule satisfied; advance yield curve fitting into cross-module coordination",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_ACCEPTANCE_CASES: [HalaFinanceMarketDataAcceptanceCase; 6] = [
    HalaFinanceMarketDataAcceptanceCase {
        case_id: "option_research_us_equity_surface",
        scenario_name: "Option and derivatives research sample with surface and order book assets",
        primary_workflow: "pricing_and_calibration_experiments",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
        ],
        metric_focus: &[
            "pricing_correctness_and_numerical_stability",
            "throughput_and_memory_efficiency",
        ],
        asset_path: "public_samples/option_research_us_equity_surface",
        public_sample: true,
    },
    HalaFinanceMarketDataAcceptanceCase {
        case_id: "fixed_income_cny_curve_pack",
        scenario_name: "Fixed income and yield curve analysis sample for CNY IRS",
        primary_workflow: "pricing_and_calibration_experiments",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        metric_focus: &[
            "pricing_correctness_and_numerical_stability",
            "risk_consistency",
        ],
        asset_path: "public_samples/fixed_income_cny_curve_pack",
        public_sample: true,
    },
    HalaFinanceMarketDataAcceptanceCase {
        case_id: "permissioned_tick_to_feature_pipeline",
        scenario_name: "Permission-controlled tick to feature workflow with factor output",
        primary_workflow: "sequence_cleaning_and_feature_construction",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
            "factor_library",
        ],
        metric_focus: &["throughput_and_memory_efficiency", "functional_coverage"],
        asset_path: "public_samples/permissioned_tick_to_feature_pipeline",
        public_sample: true,
    },
    HalaFinanceMarketDataAcceptanceCase {
        case_id: "corporate_action_adjustment_benchmark",
        scenario_name: "Internal benchmark for corporate action adjustment traceability",
        primary_workflow: "sequence_cleaning_and_feature_construction",
        required_objects: &["market_data_catalog", "trading_calendar_service"],
        metric_focus: &[
            "pricing_correctness_and_numerical_stability",
            "risk_consistency",
        ],
        asset_path: "internal_samples/corporate_action_adjustment_benchmark",
        public_sample: false,
    },
    HalaFinanceMarketDataAcceptanceCase {
        case_id: "volatility_surface_interpolation_benchmark",
        scenario_name:
            "Internal benchmark for unified volatility surface interpolation diagnostics",
        primary_workflow: "pricing_and_calibration_experiments",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
        ],
        metric_focus: &[
            "pricing_correctness_and_numerical_stability",
            "throughput_and_memory_efficiency",
        ],
        asset_path: "internal_samples/volatility_surface_interpolation_benchmark",
        public_sample: false,
    },
    HalaFinanceMarketDataAcceptanceCase {
        case_id: "yield_curve_fitting_bridge_validation",
        scenario_name: "Internal validation for workflow-coupled yield curve fitting",
        primary_workflow: "pricing_and_calibration_experiments",
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        metric_focus: &[
            "pricing_correctness_and_numerical_stability",
            "risk_consistency",
        ],
        asset_path: "internal_samples/yield_curve_fitting_bridge_validation",
        public_sample: false,
    },
];

pub const HALA_FINANCE_MARKET_DATA_ACCEPTANCE_SUITE_GATES: [HalaFinanceMarketDataAcceptanceGate;
    5] = [
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "formal_object_coverage",
        dimension: "functional_coverage",
        metric_id: "required_formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_asset: "market_data_directory/catalog_asset",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "public_workflow_service_coverage",
        dimension: "functional_coverage",
        metric_id: "public_workflow_service_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_asset: "market_data_directory/trading_calendar_service",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "pricing_correctness_and_numerical_stability",
        dimension: "pricing_correctness_and_numerical_stability",
        metric_id: "max_relative_curve_or_surface_error",
        comparator: "<=",
        threshold: 1.0e-8,
        unit: "relative_error",
        evidence_asset: "public_samples/option_research_us_equity_surface",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "risk_consistency",
        dimension: "risk_consistency",
        metric_id: "cross_workflow_risk_delta_gap",
        comparator: "<=",
        threshold: 0.5,
        unit: "bp",
        evidence_asset: "public_samples/fixed_income_cny_curve_pack",
    },
    HalaFinanceMarketDataAcceptanceGate {
        gate_id: "throughput_and_memory_efficiency",
        dimension: "throughput_and_memory_efficiency",
        metric_id: "min_tick_to_feature_rows_per_second",
        comparator: ">=",
        threshold: 250000.0,
        unit: "rows_per_second",
        evidence_asset: "performance_profiles/throughput_memory_baseline",
    },
];

pub const HALA_FINANCE_MARKET_DATA_ACCEPTANCE_SUITE: HalaFinanceMarketDataAcceptanceSuite =
    HalaFinanceMarketDataAcceptanceSuite {
        gates: &HALA_FINANCE_MARKET_DATA_ACCEPTANCE_SUITE_GATES,
        cases: &HALA_FINANCE_MARKET_DATA_ACCEPTANCE_CASES,
    };

pub const HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_EXAMPLES:
    [HalaFinanceMarketDataTradingCalendarWorkflowSchedule; 3] = [
    HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
        workflow_id: "market_data_access_and_permission_management",
        effective_session_date: Some("2026-03-23"),
        previous_session_date: Some("2026-03-20"),
        next_session_date: Some("2026-03-24"),
        settlement_cutoff: Some("15:30:00"),
        workspace_target: Some("task_scheduler"),
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "dataset_access_grant",
        ],
        outputs: &[
            "market_data_catalog",
            "dataset_access_grant",
            "market_data_access_strategy",
        ],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY",
    },
    HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
        workflow_id: "sequence_cleaning_and_feature_construction",
        effective_session_date: Some("2026-03-20"),
        previous_session_date: Some("2026-03-19"),
        next_session_date: Some("2026-03-23"),
        settlement_cutoff: Some("15:30:00"),
        workspace_target: Some("desktop_shell.workspace"),
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "factor_library",
        ],
        outputs: &["factor_library", "factor_exposure_report"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY",
    },
    HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
        workflow_id: "pricing_and_calibration_experiments",
        effective_session_date: Some("2026-03-23"),
        previous_session_date: Some("2026-03-20"),
        next_session_date: Some("2026-03-24"),
        settlement_cutoff: Some("15:30:00"),
        workspace_target: Some("project_space"),
        required_objects: &[
            "market_data_catalog",
            "trading_calendar_service",
            "yield_curve_panel_warehouse",
            "factor_exposure_report",
        ],
        outputs: &["yield_curve_panel_warehouse", "factor_exposure_report"],
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY",
    },
];

pub const HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_SUMMARY:
    HalaFinanceMarketDataYieldCurvePanelDiagnosticsSummary =
    HalaFinanceMarketDataYieldCurvePanelDiagnosticsSummary {
        warehouse_id: "cny_irs_yield_curve_panel_warehouse",
        latest_version_id: "curve.cny_irs.20260320.v3",
        total_version_count: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_VERSIONS.len(),
        passing_version_count: 2,
        warning_version_count: 1,
        failing_version_count: 0,
        metadata_asset: "fixed_income/yield_curve_panel_warehouse/metadata",
        diagnostics_asset: "fixed_income/yield_curve_panel_warehouse/diagnostics",
        lineage_asset: "fixed_income/yield_curve_panel_warehouse/lineage",
    };

pub const HALA_FINANCE_MARKET_DATA_EXPOSURE_REPORT_SUMMARY:
    HalaFinanceMarketDataExposureReportSummary = HalaFinanceMarketDataExposureReportSummary {
    report_id: "factor_exposure.cn_a.large_cap.2026-03-20",
    factor_set_id: "cn_equity_style_factor_pack",
    universe_id: "cn_a_large_cap",
    factor_count: HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURES.len(),
    watch_factor_count: 1,
    largest_abs_exposure: 0.84,
    diagnostics_asset: "factor_research/exposure_reports/latest/diagnostics",
    lineage_asset: "factor_research/exposure_reports/latest/lineage",
};

pub const HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_GATE_STATUSES:
    [HalaFinanceMarketDataReadinessGateStatus; 12] = [
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "public_capability_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "formal_object_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "workflow_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "stage_deliverable_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "acceptance_case_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "public_sample_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "format_contract_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "performance_profile_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "integration_target_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "formal_asset_return_path_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "shared_reclaim_point_coverage",
        passed: true,
    },
    HalaFinanceMarketDataReadinessGateStatus {
        gate_id: "calendar_service_coverage",
        passed: true,
    },
];

pub const HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_BLOCKING_ITEMS: [&str; 0] = [];
pub const HALA_FINANCE_MARKET_DATA_FIRST_USABLE_PENDING_PROMOTION_LANE_IDS: [&str; 0] = [];
pub const HALA_FINANCE_MARKET_DATA_FIRST_USABLE_BRIDGE_PLAN_IDS: [&str; 1] = ["quantlib_reference"];
pub const HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_BLOCKING_ITEMS: [&str; 0] = [];

pub const HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_REPORT:
    HalaFinanceMarketDataFreezeReadinessReport = HalaFinanceMarketDataFreezeReadinessReport {
    report_id: "market_data_foundation_readiness",
    asset_path: HALA_FINANCE_MARKET_DATA_FOUNDATION_READINESS_ASSET,
    packet: HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET,
    current_stage: HalaFinanceMarketDataStage::FoundationFrozen,
    promotion_target: HalaFinanceMarketDataStage::FirstUsableCapability,
    status: "ready",
    freeze_ready: true,
    promotion_ready: true,
    public_capability_count: HALA_FINANCE_MARKET_DATA_PUBLIC_CAPABILITIES.len(),
    internal_validation_capability_count: HALA_FINANCE_MARKET_DATA_INTERNAL_VALIDATION_CAPABILITIES
        .len(),
    formal_object_count: HALA_FINANCE_MARKET_DATA_FORMAL_OBJECTS.len(),
    workflow_count: HALA_FINANCE_MARKET_DATA_WORKFLOWS.len(),
    stage_deliverable_count: HALA_FINANCE_MARKET_DATA_STAGE_DELIVERABLES.len(),
    acceptance_case_count: HALA_FINANCE_MARKET_DATA_ACCEPTANCE_CASES.len(),
    public_sample_count: 3,
    format_contract_count: HALA_FINANCE_MARKET_DATA_FORMAT_CONTRACTS.len(),
    performance_profile_count: HALA_FINANCE_MARKET_DATA_PERFORMANCE_PROFILES.len(),
    integration_target_count: HALA_FINANCE_MARKET_DATA_INTEGRATION_TARGETS.len(),
    formal_asset_return_path_count: HALA_FINANCE_MARKET_DATA_FORMAL_ASSET_RETURN_PATHS.len(),
    shared_reclaim_point_count: HALA_FINANCE_MARKET_DATA_RECLAIM_POINTS.len(),
    public_capability_coverage_ratio: 1.0,
    formal_object_coverage_ratio: 1.0,
    workflow_coverage_ratio: 1.0,
    stage_deliverable_coverage_ratio: 1.0,
    acceptance_case_coverage_ratio: 1.0,
    public_sample_coverage_ratio: 1.0,
    format_contract_coverage_ratio: 1.0,
    performance_profile_coverage_ratio: 1.0,
    integration_target_coverage_ratio: 1.0,
    formal_asset_return_path_coverage_ratio: 1.0,
    shared_reclaim_point_coverage_ratio: 1.0,
    calendar_service_coverage_ratio: 1.0,
    promotion_lane_readiness_ratio: 1.0,
    promotion_blocker_count: HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_BLOCKING_ITEMS.len(),
    gate_statuses: &HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_GATE_STATUSES,
    blocking_items: &HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_BLOCKING_ITEMS,
    diagnostic_code: "HALA_FINANCE_MARKET_DATA_FREEZE_READY",
};

pub const HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_REPORT:
    HalaFinanceMarketDataFirstUsableReadinessReport =
    HalaFinanceMarketDataFirstUsableReadinessReport {
        report_id: "market_data_first_usable_readiness",
        asset_path: HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_ASSET,
        packet: HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET,
        current_stage: HalaFinanceMarketDataStage::FoundationFrozen,
        target_stage: HalaFinanceMarketDataStage::FirstUsableCapability,
        status: "ready",
        ready: true,
        foundation_ready: true,
        public_capability_count: HALA_FINANCE_MARKET_DATA_PUBLIC_CAPABILITIES.len(),
        internal_validation_capability_count:
            HALA_FINANCE_MARKET_DATA_INTERNAL_VALIDATION_CAPABILITIES.len(),
        workflow_count: HALA_FINANCE_MARKET_DATA_WORKFLOWS.len(),
        integration_target_count: HALA_FINANCE_MARKET_DATA_INTEGRATION_TARGETS.len(),
        first_usable_promotion_lane_count: 2,
        ready_first_usable_promotion_lane_count: 2,
        pending_first_usable_promotion_lane_ids:
            &HALA_FINANCE_MARKET_DATA_FIRST_USABLE_PENDING_PROMOTION_LANE_IDS,
        first_usable_bridge_plan_ids: &HALA_FINANCE_MARKET_DATA_FIRST_USABLE_BRIDGE_PLAN_IDS,
        blocking_items: &HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_BLOCKING_ITEMS,
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READY",
    };

pub const HALA_FINANCE_MARKET_DATA_ASSET_SNAPSHOTS: [HalaFinanceMarketDataAssetSnapshot; 25] = [
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_catalog",
        asset_path: Some("market_data_directory/catalog_asset"),
        source_path: "rsrc/hala-finance/assets/market_data_catalog_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_CATALOG_ASSET_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_directory",
        asset_path: Some("market_data_directory"),
        source_path: "rsrc/hala-finance/assets/market_data_directory_archive_manifest_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_DIRECTORY_ARCHIVE_MANIFEST_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_foundation_freeze",
        asset_path: None,
        source_path: "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FOUNDATION_FREEZE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "dataset_access_grant",
        asset_path: Some("market_data_directory/dataset_access_grant_registry"),
        source_path: "rsrc/hala-finance/assets/dataset_access_grant_registry_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_REGISTRY_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_access_strategy",
        asset_path: Some("market_data_directory/access_strategy_registry"),
        source_path: "rsrc/hala-finance/assets/market_data_access_strategy_registry_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_foundation_readiness",
        asset_path: Some(HALA_FINANCE_MARKET_DATA_FOUNDATION_READINESS_ASSET),
        source_path: "rsrc/hala-finance/assets/market_data_foundation_readiness.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_REPORT_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_first_usable_readiness",
        asset_path: Some(HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_ASSET),
        source_path: "rsrc/hala-finance/assets/market_data_first_usable_readiness.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_governance_freeze",
        asset_path: Some(HALA_FINANCE_MARKET_DATA_GOVERNANCE_FREEZE_ASSET),
        source_path: "rsrc/hala-finance/assets/market_data_governance_freeze_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_GOVERNANCE_FREEZE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "market_data_directory_refresh_bundle",
        asset_path: Some("market_data_directory/market_data_directory_refresh_bundle"),
        source_path: "rsrc/hala-finance/assets/market_data_directory_refresh_bundle_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "trading_calendar_schedule_feedback_bundle",
        asset_path: Some(
            "market_data_directory/trading_calendar_service/trading_calendar_schedule_feedback_bundle",
        ),
        source_path: "rsrc/hala-finance/assets/trading_calendar_schedule_feedback_bundle.json",
        json_payload: HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "yield_curve_panel_trace_bundle",
        asset_path: Some("fixed_income/yield_curve_panel_warehouse/yield_curve_panel_trace_bundle"),
        source_path: "rsrc/hala-finance/assets/yield_curve_panel_trace_bundle_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_TRACE_BUNDLE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "factor_library_trace_bundle",
        asset_path: Some("factor_research/factor_library/factor_library_trace_bundle"),
        source_path: "rsrc/hala-finance/assets/factor_library_trace_bundle_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_TRACE_BUNDLE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "factor_exposure_report_trace_bundle",
        asset_path: Some(
            "factor_research/exposure_reports/latest/factor_exposure_report_trace_bundle",
        ),
        source_path: "rsrc/hala-finance/assets/factor_exposure_report_trace_bundle_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURE_REPORT_TRACE_BUNDLE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "option_research_us_equity_surface",
        asset_path: Some("public_samples/option_research_us_equity_surface"),
        source_path: "rsrc/hala-finance/assets/option_research_us_equity_surface_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_OPTION_RESEARCH_US_EQUITY_SURFACE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "fixed_income_cny_curve_pack",
        asset_path: Some("public_samples/fixed_income_cny_curve_pack"),
        source_path: "rsrc/hala-finance/assets/fixed_income_cny_curve_pack_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FIXED_INCOME_CNY_CURVE_PACK_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "permissioned_tick_to_feature_pipeline",
        asset_path: Some("public_samples/permissioned_tick_to_feature_pipeline"),
        source_path: "rsrc/hala-finance/assets/permissioned_tick_to_feature_pipeline_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_PERMISSIONED_TICK_TO_FEATURE_PIPELINE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "yield_curve_fitting_bridge_validation",
        asset_path: Some("internal_samples/yield_curve_fitting_bridge_validation"),
        source_path: "rsrc/hala-finance/assets/yield_curve_fitting_bridge_validation_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_BRIDGE_VALIDATION_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "corporate_action_adjustment_benchmark",
        asset_path: Some("internal_samples/corporate_action_adjustment_benchmark"),
        source_path: "rsrc/hala-finance/assets/corporate_action_adjustment_benchmark_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_BENCHMARK_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "volatility_surface_interpolation_benchmark",
        asset_path: Some("internal_samples/volatility_surface_interpolation_benchmark"),
        source_path: "rsrc/hala-finance/assets/volatility_surface_interpolation_benchmark_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_INTERPOLATION_BENCHMARK_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "yield_curve_panel_warehouse",
        asset_path: Some("fixed_income/yield_curve_panel_warehouse"),
        source_path: "rsrc/hala-finance/assets/yield_curve_panel_warehouse_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_WAREHOUSE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "factor_library",
        asset_path: Some("factor_research/factor_library"),
        source_path: "rsrc/hala-finance/assets/factor_library_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_ASSET_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "factor_exposure_report",
        asset_path: Some("factor_research/exposure_reports/latest"),
        source_path: "rsrc/hala-finance/assets/factor_exposure_report_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURE_REPORT_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "factor_library_exposure_bundle",
        asset_path: Some("templates/factor_library_exposure_bundle"),
        source_path: "rsrc/hala-finance/assets/factor_library_exposure_bundle_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_EXPOSURE_BUNDLE_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "monte_carlo_pricing_benchmark",
        asset_path: Some("internal_samples/monte_carlo_pricing_european_call"),
        source_path: "rsrc/hala-finance/assets/monte_carlo_pricing_benchmark_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_MONTE_CARLO_PRICING_BENCHMARK_JSON,
    },
    HalaFinanceMarketDataAssetSnapshot {
        snapshot_id: "greeks_result_warehouse",
        asset_path: Some("pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm"),
        source_path: "rsrc/hala-finance/assets/greeks_result_warehouse_asset.json",
        json_payload: HALA_FINANCE_MARKET_DATA_GREEKS_RESULT_WAREHOUSE_JSON,
    },
];

const HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN_DIAGNOSTIC_CONTEXT:
    [HalaFinanceMarketDataDiagnosticContextEntry; 1] =
    [HalaFinanceMarketDataDiagnosticContextEntry {
        key: "formal_objects",
        value: "6",
    }];

const HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN_DIAGNOSTIC_CONTEXT:
    [HalaFinanceMarketDataDiagnosticContextEntry; 3] = [
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "capability_commitments",
        value: "4",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "coordination_contracts",
        value: "4",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "formal_asset_return_paths",
        value: "5",
    },
];

const HALA_FINANCE_MARKET_DATA_WORKFLOW_SERVICE_COVERAGE_DIAGNOSTIC_CONTEXT:
    [HalaFinanceMarketDataDiagnosticContextEntry; 3] = [
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "covered_workflow_count",
        value: "3",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "public_workflow_count",
        value: "3",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "coverage_ratio",
        value: "1.0",
    },
];

const HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_DIAGNOSTIC_CONTEXT:
    [HalaFinanceMarketDataDiagnosticContextEntry; 5] = [
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "function_count",
        value: "7",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "performance_count",
        value: "5",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "documentation_count",
        value: "7",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "template_count",
        value: "3",
    },
    HalaFinanceMarketDataDiagnosticContextEntry {
        key: "public_sample_count",
        value: "3",
    },
];

const HALA_FINANCE_MARKET_DATA_PROMOTION_READY_DIAGNOSTIC_CONTEXT:
    [HalaFinanceMarketDataDiagnosticContextEntry; 1] =
    [HalaFinanceMarketDataDiagnosticContextEntry {
        key: "promotion_rule_count",
        value: "5",
    }];

pub const HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET_DIAGNOSTICS:
    [HalaFinanceMarketDataDiagnosticRecord; 5] = [
    HalaFinanceMarketDataDiagnosticRecord {
        code: "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN",
        severity: HalaFinanceMarketDataDiagnosticSeverity::Info,
        message:
            "market data object semantics, acceptance samples, and integration interfaces are frozen for the foundation stage",
        context: &HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN_DIAGNOSTIC_CONTEXT,
    },
    HalaFinanceMarketDataDiagnosticRecord {
        code: "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
        severity: HalaFinanceMarketDataDiagnosticSeverity::Info,
        message:
            "capability commitments, cross-topic coordination contracts, and formal asset return paths are frozen for the foundation stage",
        context: &HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN_DIAGNOSTIC_CONTEXT,
    },
    HalaFinanceMarketDataDiagnosticRecord {
        code: "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
        severity: HalaFinanceMarketDataDiagnosticSeverity::Info,
        message:
            "the trading calendar service is frozen as a real workflow service across all public lanes",
        context: &HALA_FINANCE_MARKET_DATA_WORKFLOW_SERVICE_COVERAGE_DIAGNOSTIC_CONTEXT,
    },
    HalaFinanceMarketDataDiagnosticRecord {
        code: "HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN",
        severity: HalaFinanceMarketDataDiagnosticSeverity::Info,
        message:
            "foundation-stage delivery coverage is frozen across function, performance, diagnostics, documentation, templates, and public samples",
        context: &HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_DIAGNOSTIC_CONTEXT,
    },
    HalaFinanceMarketDataDiagnosticRecord {
        code: "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
        severity: HalaFinanceMarketDataDiagnosticSeverity::Info,
        message:
            "internal validation lanes remain frozen in the foundation packet, but all promotion rules are satisfied for stage advancement",
        context: &HALA_FINANCE_MARKET_DATA_PROMOTION_READY_DIAGNOSTIC_CONTEXT,
    },
];

pub const HALA_FINANCE_MARKET_DATA_FOUNDATION_CONTRACTS: HalaFinanceMarketDataFoundationContracts =
    HalaFinanceMarketDataFoundationContracts {
        packet: HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET,
        stage: HalaFinanceMarketDataStage::FoundationFrozen,
        schema_version: HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION,
        version_tag: HALA_FINANCE_MARKET_DATA_VERSION_TAG,
        market_data_directory_asset_path: "market_data_directory/catalog_asset",
        public_capabilities: &HALA_FINANCE_MARKET_DATA_PUBLIC_CAPABILITIES,
        internal_validation_capabilities:
            &HALA_FINANCE_MARKET_DATA_INTERNAL_VALIDATION_CAPABILITIES,
        runtime_alignment: &HALA_FINANCE_MARKET_DATA_RUNTIME_ALIGNMENT,
        shared_foundation_alignment: &HALA_FINANCE_MARKET_DATA_SHARED_FOUNDATION_ALIGNMENT,
        reference_profiles: &HALA_FINANCE_MARKET_DATA_REFERENCE_PROFILES,
        market_data_catalog: &HALA_FINANCE_MARKET_DATA_CATALOG_ASSET,
        directory_archive_manifest: &HALA_FINANCE_MARKET_DATA_DIRECTORY_ARCHIVE_MANIFEST,
        format_contracts: &HALA_FINANCE_MARKET_DATA_FORMAT_CONTRACTS,
        performance_profiles: &HALA_FINANCE_MARKET_DATA_PERFORMANCE_PROFILES,
        capability_commitments: &HALA_FINANCE_MARKET_DATA_CAPABILITY_COMMITMENTS,
        coordination_contracts: &HALA_FINANCE_MARKET_DATA_COORDINATION_CONTRACTS,
        reclaim_points: &HALA_FINANCE_MARKET_DATA_RECLAIM_POINTS,
        stage_deliverables: &HALA_FINANCE_MARKET_DATA_STAGE_DELIVERABLES,
        workflow_bindings: &HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDINGS,
        formal_objects: &HALA_FINANCE_MARKET_DATA_FORMAL_OBJECTS,
        workflows: &HALA_FINANCE_MARKET_DATA_WORKFLOWS,
        acceptance_suite: &HALA_FINANCE_MARKET_DATA_ACCEPTANCE_SUITE,
        acceptance_gates: &HALA_FINANCE_MARKET_DATA_ACCEPTANCE_GATES,
        acceptance_cases: &HALA_FINANCE_MARKET_DATA_ACCEPTANCE_CASES,
        template_assets: &HALA_FINANCE_MARKET_DATA_TEMPLATE_ASSETS,
        bridge_plans: &HALA_FINANCE_MARKET_DATA_BRIDGE_PLANS,
        integration_targets: &HALA_FINANCE_MARKET_DATA_INTEGRATION_TARGETS,
        delivery_coverage: &HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE,
        freeze_readiness_report: &HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_REPORT,
        first_usable_readiness_report: &HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_REPORT,
        dataset_access_registry: &HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_REGISTRY,
        market_data_access_strategy_registry: &HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY,
        dataset_access_grants: &HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_GRANTS,
        access_strategy_contracts: &HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_CONTRACTS,
        trading_calendar_service: &HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE,
        trading_calendar_service_coverage:
            &HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE_COVERAGE,
        trading_calendar_schedule_examples:
            &HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_EXAMPLES,
        yield_curve_panel_warehouse: &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_WAREHOUSE,
        yield_curve_panel_summary: &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_SUMMARY,
        factor_library: &HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_ASSET,
        factor_exposure_report: &HALA_FINANCE_MARKET_DATA_EXPOSURE_REPORT,
        factor_exposure_report_summary: &HALA_FINANCE_MARKET_DATA_EXPOSURE_REPORT_SUMMARY,
        factor_exposures: &HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURES,
        formal_asset_return_paths: &HALA_FINANCE_MARKET_DATA_FORMAL_ASSET_RETURN_PATHS,
        promotion_rules: &HALA_FINANCE_MARKET_DATA_PROMOTION_RULES,
        promotion_statuses: &HALA_FINANCE_MARKET_DATA_PROMOTION_STATUSES,
        diagnostics: &HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET_DIAGNOSTICS,
    };

fn finance_market_data_workflow_workspace_target(workflow_id: &str) -> Option<&'static str> {
    match workflow_id {
        "market_data_access_and_permission_management" => Some("task_scheduler"),
        "sequence_cleaning_and_feature_construction" => Some("desktop_shell.workspace"),
        "pricing_and_calibration_experiments" => Some("project_space"),
        _ => None,
    }
}

const HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT: usize = 4;

fn finance_market_data_missing_value_repair_field_value(
    row: &HalaFinanceMarketDataPermissionedTickFeatureRow,
    field_index: usize,
) -> Option<f64> {
    match field_index {
        0 => row.last_price,
        1 => row.spread_bps,
        2 => row.volume_ratio_5m,
        3 => row.microprice_bias,
        _ => None,
    }
}

fn finance_market_data_missing_value_repair_set_field_value(
    row: &mut HalaFinanceMarketDataPermissionedTickFeatureRow,
    field_index: usize,
    value: f64,
) {
    match field_index {
        0 => row.last_price = Some(value),
        1 => row.spread_bps = Some(value),
        2 => row.volume_ratio_5m = Some(value),
        3 => row.microprice_bias = Some(value),
        _ => {}
    }
}

fn finance_market_data_missing_value_repair_default_value(field_index: usize) -> f64 {
    match field_index {
        0 => 100.0,
        1 => 6.0,
        2 => 1.0,
        3 => 0.0,
        _ => 0.0,
    }
}

fn finance_market_data_missing_value_repair_group_matches(
    left: &HalaFinanceMarketDataPermissionedTickFeatureRow,
    right: &HalaFinanceMarketDataPermissionedTickFeatureRow,
) -> bool {
    left.session_date == right.session_date
        && left.instrument_id == right.instrument_id
        && left.permission_scope == right.permission_scope
}

fn finance_market_data_missing_value_repair_find_neighbor(
    rows: &[HalaFinanceMarketDataPermissionedTickFeatureRow],
    index: usize,
    field_index: usize,
    direction: isize,
) -> Option<f64> {
    let reference = rows.get(index)?;
    let mut cursor = index as isize + direction;
    while cursor >= 0 && (cursor as usize) < rows.len() {
        let candidate = &rows[cursor as usize];
        if !finance_market_data_missing_value_repair_group_matches(reference, candidate) {
            break;
        }
        if let Some(value) =
            finance_market_data_missing_value_repair_field_value(candidate, field_index)
        {
            return Some(value);
        }
        cursor += direction;
    }
    None
}

pub fn finance_market_data_missing_value_repair_policies(
) -> &'static [HalaFinanceMarketDataMissingValueRepairPolicy] {
    &HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_POLICIES
}

pub fn finance_market_data_permissioned_tick_feature_sample(
) -> &'static [HalaFinanceMarketDataPermissionedTickFeatureRow] {
    &HALA_FINANCE_MARKET_DATA_PERMISSIONED_TICK_FEATURE_SAMPLE
}

pub fn finance_market_data_missing_value_repair(
    rows: &[HalaFinanceMarketDataPermissionedTickFeatureRow],
) -> HalaFinanceMarketDataMissingValueRepairResult {
    if rows.is_empty() {
        return HalaFinanceMarketDataMissingValueRepairResult {
            repaired_rows: Vec::new(),
            summary: HalaFinanceMarketDataMissingValueRepairSummary {
                lane_id: "missing_value_repair_evaluation_lane",
                acceptance_case_id: "permissioned_tick_to_feature_pipeline",
                sample_asset: "public_samples/permissioned_tick_to_feature_pipeline",
                row_count: 0,
                field_count: 0,
                missing_before_count: 0,
                repaired_count: 0,
                unresolved_count: 0,
                forward_fill_count: 0,
                backward_fill_count: 0,
                baseline_fill_count: 0,
                repaired_ratio: 1.0,
                unresolved_ratio: 0.0,
                primary_strategy: "forward_fill_same_session",
                fallback_strategy: "backward_fill_same_session_then_global_mean",
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_EMPTY",
            },
        };
    }

    let mut sums = [0.0; HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT];
    let mut counts = [0usize; HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT];
    for row in rows {
        for field_index in 0..HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT {
            if let Some(value) =
                finance_market_data_missing_value_repair_field_value(row, field_index)
            {
                sums[field_index] += value;
                counts[field_index] += 1;
            }
        }
    }

    let mut means = [0.0; HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT];
    for field_index in 0..HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT {
        means[field_index] = if counts[field_index] == 0 {
            finance_market_data_missing_value_repair_default_value(field_index)
        } else {
            sums[field_index] / counts[field_index] as f64
        };
    }

    let mut repaired_rows = rows.to_vec();
    let mut missing_before_count = 0usize;
    let mut repaired_count = 0usize;
    let mut unresolved_count = 0usize;
    let mut forward_fill_count = 0usize;
    let mut backward_fill_count = 0usize;
    let mut baseline_fill_count = 0usize;

    for (index, row) in rows.iter().enumerate() {
        for field_index in 0..HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT {
            if finance_market_data_missing_value_repair_field_value(row, field_index).is_some() {
                continue;
            }
            missing_before_count += 1;

            let fill_value = if let Some(value) =
                finance_market_data_missing_value_repair_find_neighbor(rows, index, field_index, -1)
            {
                forward_fill_count += 1;
                Some(value)
            } else if let Some(value) =
                finance_market_data_missing_value_repair_find_neighbor(rows, index, field_index, 1)
            {
                backward_fill_count += 1;
                Some(value)
            } else {
                baseline_fill_count += 1;
                Some(means[field_index])
            };

            if let Some(value) = fill_value {
                repaired_count += 1;
                finance_market_data_missing_value_repair_set_field_value(
                    &mut repaired_rows[index],
                    field_index,
                    value,
                );
            } else {
                unresolved_count += 1;
            }
        }
    }

    let diagnostic_code = if unresolved_count == 0 {
        "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_READY"
    } else {
        "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_PARTIAL"
    };

    HalaFinanceMarketDataMissingValueRepairResult {
        repaired_rows,
        summary: HalaFinanceMarketDataMissingValueRepairSummary {
            lane_id: "missing_value_repair_evaluation_lane",
            acceptance_case_id: "permissioned_tick_to_feature_pipeline",
            sample_asset: "public_samples/permissioned_tick_to_feature_pipeline",
            row_count: rows.len(),
            field_count: rows.len() * HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT,
            missing_before_count,
            repaired_count,
            unresolved_count,
            forward_fill_count,
            backward_fill_count,
            baseline_fill_count,
            repaired_ratio: if missing_before_count == 0 {
                1.0
            } else {
                repaired_count as f64 / missing_before_count as f64
            },
            unresolved_ratio: if missing_before_count == 0 {
                0.0
            } else {
                unresolved_count as f64 / missing_before_count as f64
            },
            primary_strategy: "forward_fill_same_session",
            fallback_strategy: "backward_fill_same_session_then_global_mean",
            diagnostic_code,
        },
    }
}

pub fn finance_market_data_missing_value_repair_sample(
) -> HalaFinanceMarketDataMissingValueRepairResult {
    finance_market_data_missing_value_repair(
        &HALA_FINANCE_MARKET_DATA_PERMISSIONED_TICK_FEATURE_SAMPLE,
    )
}

fn finance_market_data_median(values: &[f64]) -> Option<f64> {
    if values.is_empty() {
        return None;
    }
    let mut ordered = values.to_vec();
    ordered.sort_by(|left, right| left.partial_cmp(right).unwrap_or(Ordering::Equal));
    let midpoint = ordered.len() / 2;
    if (ordered.len() % 2) != 0 {
        Some(ordered[midpoint])
    } else {
        Some((ordered[midpoint - 1] + ordered[midpoint]) * 0.5)
    }
}

fn finance_market_data_outlier_clipping_min_scale(field_index: usize) -> f64 {
    match field_index {
        0 => 0.5,
        1 => 0.25,
        2 => 0.05,
        3 => 0.02,
        _ => 0.0,
    }
}

fn finance_market_data_outlier_clipping_bounds(
    rows: &[HalaFinanceMarketDataPermissionedTickFeatureRow],
    field_index: usize,
) -> Option<(f64, f64)> {
    let values: Vec<f64> = rows
        .iter()
        .filter_map(|row| finance_market_data_missing_value_repair_field_value(row, field_index))
        .collect();
    let median = finance_market_data_median(&values)?;
    let deviations: Vec<f64> = values.iter().map(|value| (value - median).abs()).collect();
    let mad = finance_market_data_median(&deviations)?;
    let scale = (1.4826 * mad).max(finance_market_data_outlier_clipping_min_scale(field_index));
    let mut lower_bound = median - (6.0 * scale);
    let upper_bound = median + (6.0 * scale);
    if field_index != 3 {
        lower_bound = lower_bound.max(0.0);
    }
    Some((lower_bound, upper_bound))
}

pub fn finance_market_data_outlier_clipping_policies(
) -> &'static [HalaFinanceMarketDataOutlierClippingPolicy] {
    &HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_POLICIES
}

pub fn finance_market_data_outlier_clipping(
    rows: &[HalaFinanceMarketDataPermissionedTickFeatureRow],
) -> HalaFinanceMarketDataOutlierClippingResult {
    if rows.is_empty() {
        return HalaFinanceMarketDataOutlierClippingResult {
            clipped_rows: Vec::new(),
            summary: HalaFinanceMarketDataOutlierClippingSummary {
                lane_id: "outlier_clipping_evaluation_lane",
                acceptance_case_id: "permissioned_tick_to_feature_pipeline",
                sample_asset: "public_samples/permissioned_tick_to_feature_pipeline",
                row_count: 0,
                field_count: 0,
                clipped_count: 0,
                lower_clipped_count: 0,
                upper_clipped_count: 0,
                unchanged_count: 0,
                clipped_ratio: 0.0,
                detector: "median_absolute_deviation",
                fallback_scale_policy: "scaled_mad_with_min_scale_floor",
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_EMPTY",
            },
        };
    }

    let bounds: [Option<(f64, f64)>; HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT] =
        core::array::from_fn(|field_index| {
            finance_market_data_outlier_clipping_bounds(rows, field_index)
        });

    let mut clipped_rows = rows.to_vec();
    let mut field_count = 0usize;
    let mut clipped_count = 0usize;
    let mut lower_clipped_count = 0usize;
    let mut upper_clipped_count = 0usize;
    let mut unchanged_count = 0usize;

    for (row_index, row) in rows.iter().enumerate() {
        for field_index in 0..HALA_FINANCE_MARKET_DATA_REPAIR_FIELD_COUNT {
            let Some((lower_bound, upper_bound)) = bounds[field_index] else {
                continue;
            };
            let Some(value) =
                finance_market_data_missing_value_repair_field_value(row, field_index)
            else {
                continue;
            };

            field_count += 1;
            if value < lower_bound {
                clipped_count += 1;
                lower_clipped_count += 1;
                finance_market_data_missing_value_repair_set_field_value(
                    &mut clipped_rows[row_index],
                    field_index,
                    lower_bound,
                );
            } else if value > upper_bound {
                clipped_count += 1;
                upper_clipped_count += 1;
                finance_market_data_missing_value_repair_set_field_value(
                    &mut clipped_rows[row_index],
                    field_index,
                    upper_bound,
                );
            } else {
                unchanged_count += 1;
            }
        }
    }

    let diagnostic_code = if field_count == 0 {
        "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_OBSERVATIONS"
    } else if clipped_count == 0 {
        "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_NO_CHANGES"
    } else {
        "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_READY"
    };

    HalaFinanceMarketDataOutlierClippingResult {
        clipped_rows,
        summary: HalaFinanceMarketDataOutlierClippingSummary {
            lane_id: "outlier_clipping_evaluation_lane",
            acceptance_case_id: "permissioned_tick_to_feature_pipeline",
            sample_asset: "public_samples/permissioned_tick_to_feature_pipeline",
            row_count: rows.len(),
            field_count,
            clipped_count,
            lower_clipped_count,
            upper_clipped_count,
            unchanged_count,
            clipped_ratio: if field_count == 0 {
                0.0
            } else {
                clipped_count as f64 / field_count as f64
            },
            detector: "median_absolute_deviation",
            fallback_scale_policy: "scaled_mad_with_min_scale_floor",
            diagnostic_code,
        },
    }
}

pub fn finance_market_data_outlier_clipping_input_sample(
) -> Vec<HalaFinanceMarketDataPermissionedTickFeatureRow> {
    let mut sample_rows = finance_market_data_missing_value_repair_sample().repaired_rows;
    sample_rows[4].last_price = Some(148.0);
    sample_rows[5].spread_bps = Some(28.0);
    sample_rows[6].volume_ratio_5m = Some(3.6);
    sample_rows[8].microprice_bias = Some(-0.72);
    sample_rows
}

pub fn finance_market_data_outlier_clipping_sample() -> HalaFinanceMarketDataOutlierClippingResult {
    let sample_rows = finance_market_data_outlier_clipping_input_sample();
    finance_market_data_outlier_clipping(&sample_rows)
}

fn finance_market_data_float_within_tolerance(left: f64, right: f64, tolerance: f64) -> bool {
    (left - right).abs() <= tolerance
}

fn finance_market_data_corporate_action_event_factors(
    event: &HalaFinanceMarketDataCorporateActionEvent,
) -> Option<(f64, f64)> {
    match event.action_type {
        "split" => {
            if event.ratio_numerator <= 0.0 || event.ratio_denominator <= 0.0 {
                None
            } else {
                Some((
                    event.ratio_denominator / event.ratio_numerator,
                    event.ratio_numerator / event.ratio_denominator,
                ))
            }
        }
        "cash_dividend" => {
            if event.reference_close_price <= event.cash_amount
                || event.reference_close_price <= 0.0
            {
                None
            } else {
                Some((
                    (event.reference_close_price - event.cash_amount) / event.reference_close_price,
                    1.0,
                ))
            }
        }
        _ => None,
    }
}

pub fn finance_market_data_corporate_action_events(
) -> &'static [HalaFinanceMarketDataCorporateActionEvent] {
    &HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENTS
}

pub fn finance_market_data_corporate_action_event(
    event_id: &str,
) -> Option<&'static HalaFinanceMarketDataCorporateActionEvent> {
    HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENTS
        .iter()
        .find(|event| event.event_id == event_id)
}

pub fn finance_market_data_corporate_action_price_sample(
) -> &'static [HalaFinanceMarketDataCorporateActionPriceRow] {
    &HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_PRICE_SAMPLE
}

pub fn finance_market_data_corporate_action_adjusted_reference(
) -> &'static [HalaFinanceMarketDataCorporateActionAdjustedRow] {
    &HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTED_REFERENCE
}

pub fn finance_market_data_corporate_action_adjustment(
    rows: &[HalaFinanceMarketDataCorporateActionPriceRow],
    events: &[HalaFinanceMarketDataCorporateActionEvent],
) -> Result<HalaFinanceMarketDataCorporateActionAdjustmentResult, &'static str> {
    if rows.is_empty() {
        return Ok(HalaFinanceMarketDataCorporateActionAdjustmentResult {
            adjusted_rows: Vec::new(),
            summary: HalaFinanceMarketDataCorporateActionAdjustmentSummary {
                lane_id: "corporate_action_adjustment_benchmark_lane",
                acceptance_case_id: "corporate_action_adjustment_benchmark",
                sample_asset: "internal_samples/corporate_action_adjustment_benchmark",
                event_count: events.len(),
                raw_row_count: 0,
                adjusted_row_count: 0,
                split_event_count: 0,
                cash_dividend_event_count: 0,
                rows_with_adjustments: 0,
                max_applied_event_count: 0,
                min_cumulative_price_factor: 1.0,
                max_cumulative_price_factor: 1.0,
                min_cumulative_volume_factor: 1.0,
                max_cumulative_volume_factor: 1.0,
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_EMPTY",
            },
        });
    }

    let mut split_event_count = 0usize;
    let mut cash_dividend_event_count = 0usize;
    for event in events {
        match event.action_type {
            "split" => split_event_count += 1,
            "cash_dividend" => cash_dividend_event_count += 1,
            _ => return Err("HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENT_INVALID"),
        }
    }

    let mut adjusted_rows = Vec::with_capacity(rows.len());
    let mut rows_with_adjustments = 0usize;
    let mut max_applied_event_count = 0usize;
    let mut min_cumulative_price_factor = 1.0;
    let mut max_cumulative_price_factor = 1.0;
    let mut min_cumulative_volume_factor = 1.0;
    let mut max_cumulative_volume_factor = 1.0;

    for row in rows {
        let mut cumulative_price_factor = 1.0;
        let mut cumulative_volume_factor = 1.0;
        let mut applied_event_count = 0usize;

        for event in events {
            if row.instrument_id != event.instrument_id || row.session_date >= event.ex_date {
                continue;
            }
            let Some((price_factor, volume_factor)) =
                finance_market_data_corporate_action_event_factors(event)
            else {
                return Err("HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENT_INVALID");
            };
            cumulative_price_factor *= price_factor;
            cumulative_volume_factor *= volume_factor;
            applied_event_count += 1;
        }

        if applied_event_count != 0 {
            rows_with_adjustments += 1;
        }
        max_applied_event_count = max_applied_event_count.max(applied_event_count);
        min_cumulative_price_factor = min_cumulative_price_factor.min(cumulative_price_factor);
        max_cumulative_price_factor = max_cumulative_price_factor.max(cumulative_price_factor);
        min_cumulative_volume_factor = min_cumulative_volume_factor.min(cumulative_volume_factor);
        max_cumulative_volume_factor = max_cumulative_volume_factor.max(cumulative_volume_factor);

        adjusted_rows.push(HalaFinanceMarketDataCorporateActionAdjustedRow {
            row_id: row.row_id,
            session_date: row.session_date,
            instrument_id: row.instrument_id,
            raw_close_price: row.close_price,
            adjusted_close_price: row.close_price * cumulative_price_factor,
            raw_volume: row.volume,
            adjusted_volume: row.volume * cumulative_volume_factor,
            cumulative_price_factor,
            cumulative_volume_factor,
            applied_event_count,
        });
    }

    Ok(HalaFinanceMarketDataCorporateActionAdjustmentResult {
        adjusted_rows,
        summary: HalaFinanceMarketDataCorporateActionAdjustmentSummary {
            lane_id: "corporate_action_adjustment_benchmark_lane",
            acceptance_case_id: "corporate_action_adjustment_benchmark",
            sample_asset: "internal_samples/corporate_action_adjustment_benchmark",
            event_count: events.len(),
            raw_row_count: rows.len(),
            adjusted_row_count: rows.len(),
            split_event_count,
            cash_dividend_event_count,
            rows_with_adjustments,
            max_applied_event_count,
            min_cumulative_price_factor,
            max_cumulative_price_factor,
            min_cumulative_volume_factor,
            max_cumulative_volume_factor,
            diagnostic_code: if rows_with_adjustments == 0 {
                "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_NO_CHANGES"
            } else {
                "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_READY"
            },
        },
    })
}

pub fn finance_market_data_corporate_action_adjusted_sample(
) -> HalaFinanceMarketDataCorporateActionAdjustmentResult {
    let mut result = finance_market_data_corporate_action_adjustment(
        &HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_PRICE_SAMPLE,
        &HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_EVENTS,
    )
    .expect("corporate action benchmark data must stay valid");

    let benchmark_ready = result.adjusted_rows.len()
        == HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTED_REFERENCE.len()
        && result
            .adjusted_rows
            .iter()
            .zip(HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTED_REFERENCE.iter())
            .all(|(actual, expected)| {
                actual.applied_event_count == expected.applied_event_count
                    && finance_market_data_float_within_tolerance(
                        actual.adjusted_close_price,
                        expected.adjusted_close_price,
                        1.0e-9,
                    )
                    && finance_market_data_float_within_tolerance(
                        actual.adjusted_volume,
                        expected.adjusted_volume,
                        1.0e-6,
                    )
                    && finance_market_data_float_within_tolerance(
                        actual.cumulative_price_factor,
                        expected.cumulative_price_factor,
                        1.0e-12,
                    )
                    && finance_market_data_float_within_tolerance(
                        actual.cumulative_volume_factor,
                        expected.cumulative_volume_factor,
                        1.0e-12,
                    )
            });

    result.summary.diagnostic_code = if benchmark_ready {
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_READY"
    } else {
        "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_MISMATCH"
    };
    result
}

pub fn finance_market_data_volatility_surface_nodes(
) -> &'static [HalaFinanceMarketDataVolatilitySurfaceNode] {
    &HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_NODES
}

pub fn finance_market_data_volatility_surface_query_sample(
) -> &'static [HalaFinanceMarketDataVolatilitySurfaceQuery] {
    &HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_QUERY_SAMPLE
}

pub fn finance_market_data_volatility_surface_interpolated_reference(
) -> &'static [HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow] {
    &HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_INTERPOLATED_REFERENCE
}

fn finance_market_data_volatility_surface_unique_values(
    nodes: &[HalaFinanceMarketDataVolatilitySurfaceNode],
    select: fn(&HalaFinanceMarketDataVolatilitySurfaceNode) -> f64,
) -> Vec<f64> {
    let mut values = Vec::new();
    for node in nodes {
        let value = select(node);
        if !values
            .iter()
            .any(|existing| finance_market_data_float_within_tolerance(*existing, value, 1.0e-12))
        {
            values.push(value);
        }
    }
    values.sort_by(|left, right| left.partial_cmp(right).unwrap_or(Ordering::Equal));
    values
}

fn finance_market_data_volatility_surface_bucket_bounds(
    values: &[f64],
    target: f64,
) -> Result<(f64, f64), &'static str> {
    let mut lower = None;
    let mut upper = None;

    for value in values {
        if *value <= target || finance_market_data_float_within_tolerance(*value, target, 1.0e-12) {
            lower = Some(*value);
        }
        if upper.is_none()
            && (*value >= target
                || finance_market_data_float_within_tolerance(*value, target, 1.0e-12))
        {
            upper = Some(*value);
        }
    }

    match (lower, upper) {
        (Some(lower), Some(upper)) => Ok((lower, upper)),
        _ => Err("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_QUERY_OUT_OF_DOMAIN"),
    }
}

fn finance_market_data_volatility_surface_find_node(
    nodes: &[HalaFinanceMarketDataVolatilitySurfaceNode],
    surface_id: &str,
    tenor_years: f64,
    moneyness: f64,
) -> Option<&HalaFinanceMarketDataVolatilitySurfaceNode> {
    nodes.iter().find(|node| {
        node.surface_id == surface_id
            && finance_market_data_float_within_tolerance(node.tenor_years, tenor_years, 1.0e-12)
            && finance_market_data_float_within_tolerance(node.moneyness, moneyness, 1.0e-12)
    })
}

pub fn finance_market_data_volatility_surface_interpolation(
    nodes: &[HalaFinanceMarketDataVolatilitySurfaceNode],
    queries: &[HalaFinanceMarketDataVolatilitySurfaceQuery],
) -> Result<HalaFinanceMarketDataVolatilitySurfaceInterpolationResult, &'static str> {
    if nodes.is_empty() {
        return Ok(HalaFinanceMarketDataVolatilitySurfaceInterpolationResult {
            interpolated_rows: Vec::new(),
            summary: HalaFinanceMarketDataVolatilitySurfaceInterpolationSummary {
                lane_id: "volatility_surface_interpolation_benchmark_lane",
                acceptance_case_id: "volatility_surface_interpolation_benchmark",
                sample_asset: "internal_samples/volatility_surface_interpolation_benchmark",
                node_count: 0,
                query_count: queries.len(),
                tenor_bucket_count: 0,
                moneyness_bucket_count: 0,
                exact_match_count: 0,
                linear_tenor_count: 0,
                linear_moneyness_count: 0,
                bilinear_count: 0,
                min_interpolated_vol: 0.0,
                max_interpolated_vol: 0.0,
                max_abs_error: 0.0,
                max_relative_error: 0.0,
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_EMPTY",
            },
        });
    }

    let surface_id = nodes[0].surface_id;
    for (index, node) in nodes.iter().enumerate() {
        if node.implied_vol <= 0.0 {
            return Err("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_NODE_INVALID");
        }
        if node.surface_id != surface_id {
            return Err("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_SURFACE_ID_MISMATCH");
        }
        if nodes[..index].iter().any(|previous| {
            previous.surface_id == node.surface_id
                && finance_market_data_float_within_tolerance(
                    previous.tenor_years,
                    node.tenor_years,
                    1.0e-12,
                )
                && finance_market_data_float_within_tolerance(
                    previous.moneyness,
                    node.moneyness,
                    1.0e-12,
                )
        }) {
            return Err("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_DUPLICATE_NODE");
        }
    }

    let tenors =
        finance_market_data_volatility_surface_unique_values(nodes, |node| node.tenor_years);
    let moneyness_levels =
        finance_market_data_volatility_surface_unique_values(nodes, |node| node.moneyness);

    if queries.is_empty() {
        return Ok(HalaFinanceMarketDataVolatilitySurfaceInterpolationResult {
            interpolated_rows: Vec::new(),
            summary: HalaFinanceMarketDataVolatilitySurfaceInterpolationSummary {
                lane_id: "volatility_surface_interpolation_benchmark_lane",
                acceptance_case_id: "volatility_surface_interpolation_benchmark",
                sample_asset: "internal_samples/volatility_surface_interpolation_benchmark",
                node_count: nodes.len(),
                query_count: 0,
                tenor_bucket_count: tenors.len(),
                moneyness_bucket_count: moneyness_levels.len(),
                exact_match_count: 0,
                linear_tenor_count: 0,
                linear_moneyness_count: 0,
                bilinear_count: 0,
                min_interpolated_vol: 0.0,
                max_interpolated_vol: 0.0,
                max_abs_error: 0.0,
                max_relative_error: 0.0,
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_NO_QUERIES",
            },
        });
    }

    let mut exact_match_count = 0usize;
    let mut linear_tenor_count = 0usize;
    let mut linear_moneyness_count = 0usize;
    let mut bilinear_count = 0usize;
    let mut min_interpolated_vol = 0.0;
    let mut max_interpolated_vol = 0.0;
    let mut interpolated_rows = Vec::with_capacity(queries.len());

    for (query_index, query) in queries.iter().enumerate() {
        if query.surface_id != surface_id {
            return Err("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_SURFACE_ID_MISMATCH");
        }

        let (lower_tenor, upper_tenor) =
            finance_market_data_volatility_surface_bucket_bounds(&tenors, query.tenor_years)?;
        let (lower_moneyness, upper_moneyness) =
            finance_market_data_volatility_surface_bucket_bounds(
                &moneyness_levels,
                query.moneyness,
            )?;
        let lower_left = finance_market_data_volatility_surface_find_node(
            nodes,
            surface_id,
            lower_tenor,
            lower_moneyness,
        )
        .ok_or("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INCOMPLETE_CELL")?;
        let lower_right = finance_market_data_volatility_surface_find_node(
            nodes,
            surface_id,
            lower_tenor,
            upper_moneyness,
        )
        .ok_or("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INCOMPLETE_CELL")?;
        let upper_left = finance_market_data_volatility_surface_find_node(
            nodes,
            surface_id,
            upper_tenor,
            lower_moneyness,
        )
        .ok_or("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INCOMPLETE_CELL")?;
        let upper_right = finance_market_data_volatility_surface_find_node(
            nodes,
            surface_id,
            upper_tenor,
            upper_moneyness,
        )
        .ok_or("HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INCOMPLETE_CELL")?;

        let (interpolated_vol, interpolation_mode) =
            if finance_market_data_float_within_tolerance(lower_tenor, upper_tenor, 1.0e-12)
                && finance_market_data_float_within_tolerance(
                    lower_moneyness,
                    upper_moneyness,
                    1.0e-12,
                )
            {
                exact_match_count += 1;
                (lower_left.implied_vol, "exact_match")
            } else if finance_market_data_float_within_tolerance(lower_tenor, upper_tenor, 1.0e-12)
            {
                let weight =
                    (query.moneyness - lower_moneyness) / (upper_moneyness - lower_moneyness);
                linear_moneyness_count += 1;
                (
                    lower_left.implied_vol
                        + weight * (lower_right.implied_vol - lower_left.implied_vol),
                    "linear_moneyness",
                )
            } else if finance_market_data_float_within_tolerance(
                lower_moneyness,
                upper_moneyness,
                1.0e-12,
            ) {
                let weight = (query.tenor_years - lower_tenor) / (upper_tenor - lower_tenor);
                linear_tenor_count += 1;
                (
                    lower_left.implied_vol
                        + weight * (upper_left.implied_vol - lower_left.implied_vol),
                    "linear_tenor",
                )
            } else {
                let tenor_weight = (query.tenor_years - lower_tenor) / (upper_tenor - lower_tenor);
                let moneyness_weight =
                    (query.moneyness - lower_moneyness) / (upper_moneyness - lower_moneyness);
                bilinear_count += 1;
                (
                    ((1.0 - tenor_weight) * (1.0 - moneyness_weight) * lower_left.implied_vol)
                        + ((1.0 - tenor_weight) * moneyness_weight * lower_right.implied_vol)
                        + (tenor_weight * (1.0 - moneyness_weight) * upper_left.implied_vol)
                        + (tenor_weight * moneyness_weight * upper_right.implied_vol),
                    "bilinear",
                )
            };

        if query_index == 0 {
            min_interpolated_vol = interpolated_vol;
            max_interpolated_vol = interpolated_vol;
        } else {
            min_interpolated_vol = min_interpolated_vol.min(interpolated_vol);
            max_interpolated_vol = max_interpolated_vol.max(interpolated_vol);
        }

        interpolated_rows.push(HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow {
            query_id: query.query_id,
            surface_id: query.surface_id,
            tenor_years: query.tenor_years,
            moneyness: query.moneyness,
            interpolated_vol,
            lower_tenor_years: lower_tenor,
            upper_tenor_years: upper_tenor,
            lower_moneyness,
            upper_moneyness,
            interpolation_mode,
            diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        });
    }

    Ok(HalaFinanceMarketDataVolatilitySurfaceInterpolationResult {
        interpolated_rows,
        summary: HalaFinanceMarketDataVolatilitySurfaceInterpolationSummary {
            lane_id: "volatility_surface_interpolation_benchmark_lane",
            acceptance_case_id: "volatility_surface_interpolation_benchmark",
            sample_asset: "internal_samples/volatility_surface_interpolation_benchmark",
            node_count: nodes.len(),
            query_count: queries.len(),
            tenor_bucket_count: tenors.len(),
            moneyness_bucket_count: moneyness_levels.len(),
            exact_match_count,
            linear_tenor_count,
            linear_moneyness_count,
            bilinear_count,
            min_interpolated_vol,
            max_interpolated_vol,
            max_abs_error: 0.0,
            max_relative_error: 0.0,
            diagnostic_code: "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_INTERPOLATION_READY",
        },
    })
}

pub fn finance_market_data_volatility_surface_interpolation_sample(
) -> HalaFinanceMarketDataVolatilitySurfaceInterpolationResult {
    let mut result = finance_market_data_volatility_surface_interpolation(
        &HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_NODES,
        &HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_QUERY_SAMPLE,
    )
    .expect("volatility surface benchmark data must stay valid");

    let mut benchmark_ready = result.interpolated_rows.len()
        == HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_INTERPOLATED_REFERENCE.len();
    let mut max_abs_error = 0.0;
    let mut max_relative_error = 0.0;

    for (actual, expected) in result
        .interpolated_rows
        .iter()
        .zip(HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_INTERPOLATED_REFERENCE.iter())
    {
        let abs_error = (actual.interpolated_vol - expected.interpolated_vol).abs();
        let rel_error = abs_error / expected.interpolated_vol.abs().max(1.0e-12);
        max_abs_error = max_abs_error.max(abs_error);
        max_relative_error = max_relative_error.max(rel_error);
        benchmark_ready = benchmark_ready
            && actual.query_id == expected.query_id
            && actual.surface_id == expected.surface_id
            && actual.interpolation_mode == expected.interpolation_mode
            && finance_market_data_float_within_tolerance(
                actual.tenor_years,
                expected.tenor_years,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.moneyness,
                expected.moneyness,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.interpolated_vol,
                expected.interpolated_vol,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.lower_tenor_years,
                expected.lower_tenor_years,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.upper_tenor_years,
                expected.upper_tenor_years,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.lower_moneyness,
                expected.lower_moneyness,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.upper_moneyness,
                expected.upper_moneyness,
                1.0e-12,
            );
    }

    result.summary.max_abs_error = max_abs_error;
    result.summary.max_relative_error = max_relative_error;
    result.summary.diagnostic_code = if benchmark_ready {
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_READY"
    } else {
        "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_MISMATCH"
    };
    result
}

fn finance_market_data_confidence_z_score(confidence_level: f64) -> Result<f64, &'static str> {
    if finance_market_data_float_within_tolerance(confidence_level, 0.90, 1.0e-12) {
        Ok(1.6448536269514722)
    } else if finance_market_data_float_within_tolerance(confidence_level, 0.95, 1.0e-12) {
        Ok(1.959963984540054)
    } else if finance_market_data_float_within_tolerance(confidence_level, 0.99, 1.0e-12) {
        Ok(2.5758293035489004)
    } else {
        Err("HALA_FINANCE_MARKET_DATA_MC_PRICING_UNSUPPORTED_CONFIDENCE")
    }
}

fn finance_market_data_xorshift64_star(state: &mut u64) -> u64 {
    let mut value = *state;
    value ^= value >> 12;
    value ^= value << 25;
    value ^= value >> 27;
    *state = value;
    value.wrapping_mul(2685821657736338717u64)
}

fn finance_market_data_uniform_from_u64(raw_value: u64) -> f64 {
    let uniform = ((raw_value >> 11) as f64) * (1.0 / 9007199254740992.0);
    uniform.max(1.0 / 9007199254740992.0)
}

fn finance_market_data_box_muller_z0(state: &mut u64) -> f64 {
    let u1 = finance_market_data_uniform_from_u64(finance_market_data_xorshift64_star(state));
    let u2 = finance_market_data_uniform_from_u64(finance_market_data_xorshift64_star(state));
    let radius = (-2.0 * u1.ln()).sqrt();
    let angle = 2.0 * PI * u2;
    radius * angle.cos()
}

fn finance_market_data_mean_and_std_error(
    sum_value: f64,
    sum_sq_value: f64,
    observation_count: usize,
) -> (f64, f64) {
    if observation_count == 0 {
        return (0.0, 0.0);
    }

    let mean = sum_value / observation_count as f64;
    if observation_count == 1 {
        return (mean, 0.0);
    }

    let variance = ((sum_sq_value - (sum_value * sum_value) / observation_count as f64)
        / (observation_count as f64 - 1.0))
        .max(0.0);
    (mean, (variance / observation_count as f64).sqrt())
}

fn finance_market_data_monte_carlo_pricing_evaluate(
    ticket: &HalaFinanceMarketDataMonteCarloPricingTaskTicket,
) -> Result<HalaFinanceMarketDataMonteCarloPricingResult, &'static str> {
    const GREEK_IDS: [&str; 5] = ["delta", "gamma", "vega", "rho", "theta"];

    if ticket.simulation_count == 0
        || ticket.simulation_count % 2 != 0
        || ticket.time_step_count == 0
        || ticket.spot <= 0.0
        || ticket.strike <= 0.0
        || ticket.maturity_years <= 0.0
        || ticket.implied_vol <= 0.0
    {
        return Err("HALA_FINANCE_MARKET_DATA_MC_PRICING_INVALID_TICKET");
    }

    let rate = ticket.risk_free_rate_percent / 100.0;
    let implied_vol = ticket.implied_vol;
    let spot = ticket.spot;
    let strike = ticket.strike;
    let maturity_years = ticket.maturity_years;
    let time_step_count = ticket.time_step_count;
    let pair_count = ticket.simulation_count / 2;
    let confidence_z = finance_market_data_confidence_z_score(ticket.confidence_level)?;
    let spot_bump = (0.01 * spot).max(1.0);
    let vol_bump = 0.01;
    let rate_bump = 0.0005;
    let mut time_bump = (1.0 / 365.0).min(maturity_years / 8.0);
    if maturity_years - time_bump <= 0.0 {
        time_bump = maturity_years * 0.25;
    }

    let sigma_up = implied_vol + vol_bump;
    let sigma_down = (implied_vol - vol_bump).max(1.0e-6);
    let rate_up = rate + rate_bump;
    let rate_down = rate - rate_bump;
    let maturity_up = maturity_years + time_bump;
    let maturity_down = (maturity_years - time_bump).max(1.0e-6);

    let log_spot = spot.ln();
    let log_spot_up = (spot + spot_bump).ln();
    let log_spot_down = (spot - spot_bump).max(1.0e-6).ln();

    let base_dt = maturity_years / time_step_count as f64;
    let base_drift = (rate - 0.5 * implied_vol * implied_vol) * base_dt;
    let base_diffusion = implied_vol * base_dt.sqrt();
    let sigma_up_drift = (rate - 0.5 * sigma_up * sigma_up) * base_dt;
    let sigma_up_diffusion = sigma_up * base_dt.sqrt();
    let sigma_down_drift = (rate - 0.5 * sigma_down * sigma_down) * base_dt;
    let sigma_down_diffusion = sigma_down * base_dt.sqrt();
    let rate_up_drift = (rate_up - 0.5 * implied_vol * implied_vol) * base_dt;
    let rate_down_drift = (rate_down - 0.5 * implied_vol * implied_vol) * base_dt;
    let maturity_up_dt = maturity_up / time_step_count as f64;
    let maturity_up_drift = (rate - 0.5 * implied_vol * implied_vol) * maturity_up_dt;
    let maturity_up_diffusion = implied_vol * maturity_up_dt.sqrt();
    let maturity_down_dt = maturity_down / time_step_count as f64;
    let maturity_down_drift = (rate - 0.5 * implied_vol * implied_vol) * maturity_down_dt;
    let maturity_down_diffusion = implied_vol * maturity_down_dt.sqrt();

    let base_discount = (-rate * maturity_years).exp();
    let rate_up_discount = (-rate_up * maturity_years).exp();
    let rate_down_discount = (-rate_down * maturity_years).exp();
    let maturity_up_discount = (-rate * maturity_up).exp();
    let maturity_down_discount = (-rate * maturity_down).exp();

    let mut rng_state = ticket.rng_seed;
    let mut price_sum = 0.0;
    let mut price_sum_sq = 0.0;
    let mut greek_sums = [0.0; 5];
    let mut greek_sum_sqs = [0.0; 5];

    for _pair_index in 0..pair_count {
        let mut log_base_pos = log_spot;
        let mut log_base_neg = log_spot;
        let mut log_spot_up_pos = log_spot_up;
        let mut log_spot_up_neg = log_spot_up;
        let mut log_spot_down_pos = log_spot_down;
        let mut log_spot_down_neg = log_spot_down;
        let mut log_sigma_up_pos = log_spot;
        let mut log_sigma_up_neg = log_spot;
        let mut log_sigma_down_pos = log_spot;
        let mut log_sigma_down_neg = log_spot;
        let mut log_rate_up_pos = log_spot;
        let mut log_rate_up_neg = log_spot;
        let mut log_rate_down_pos = log_spot;
        let mut log_rate_down_neg = log_spot;
        let mut log_maturity_up_pos = log_spot;
        let mut log_maturity_up_neg = log_spot;
        let mut log_maturity_down_pos = log_spot;
        let mut log_maturity_down_neg = log_spot;

        for _step_index in 0..time_step_count {
            let normal_z = finance_market_data_box_muller_z0(&mut rng_state);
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

        let price_observation = 0.5
            * (base_discount * (log_base_pos.exp() - strike).max(0.0)
                + base_discount * (log_base_neg.exp() - strike).max(0.0));
        let spot_up_observation = 0.5
            * (base_discount * (log_spot_up_pos.exp() - strike).max(0.0)
                + base_discount * (log_spot_up_neg.exp() - strike).max(0.0));
        let spot_down_observation = 0.5
            * (base_discount * (log_spot_down_pos.exp() - strike).max(0.0)
                + base_discount * (log_spot_down_neg.exp() - strike).max(0.0));
        let sigma_up_observation = 0.5
            * (base_discount * (log_sigma_up_pos.exp() - strike).max(0.0)
                + base_discount * (log_sigma_up_neg.exp() - strike).max(0.0));
        let sigma_down_observation = 0.5
            * (base_discount * (log_sigma_down_pos.exp() - strike).max(0.0)
                + base_discount * (log_sigma_down_neg.exp() - strike).max(0.0));
        let rate_up_observation = 0.5
            * (rate_up_discount * (log_rate_up_pos.exp() - strike).max(0.0)
                + rate_up_discount * (log_rate_up_neg.exp() - strike).max(0.0));
        let rate_down_observation = 0.5
            * (rate_down_discount * (log_rate_down_pos.exp() - strike).max(0.0)
                + rate_down_discount * (log_rate_down_neg.exp() - strike).max(0.0));
        let maturity_up_observation = 0.5
            * (maturity_up_discount * (log_maturity_up_pos.exp() - strike).max(0.0)
                + maturity_up_discount * (log_maturity_up_neg.exp() - strike).max(0.0));
        let maturity_down_observation = 0.5
            * (maturity_down_discount * (log_maturity_down_pos.exp() - strike).max(0.0)
                + maturity_down_discount * (log_maturity_down_neg.exp() - strike).max(0.0));

        price_sum += price_observation;
        price_sum_sq += price_observation * price_observation;

        let greek_observations = [
            (spot_up_observation - spot_down_observation) / (2.0 * spot_bump),
            (spot_up_observation - 2.0 * price_observation + spot_down_observation)
                / (spot_bump * spot_bump),
            (sigma_up_observation - sigma_down_observation) / (2.0 * vol_bump),
            (rate_up_observation - rate_down_observation) / (2.0 * rate_bump),
            (maturity_down_observation - maturity_up_observation) / (2.0 * time_bump),
        ];
        for (index, observation) in greek_observations.iter().enumerate() {
            greek_sums[index] += *observation;
            greek_sum_sqs[index] += observation * observation;
        }
    }

    let (price_estimate, price_std_error) =
        finance_market_data_mean_and_std_error(price_sum, price_sum_sq, pair_count);
    let confidence_interval_low = price_estimate - confidence_z * price_std_error;
    let confidence_interval_high = price_estimate + confidence_z * price_std_error;
    let analytic_price = black_scholes_call(spot, strike, rate, implied_vol, maturity_years);
    let analytic_greeks = greeks_call(spot, strike, rate, implied_vol, maturity_years);
    let analytic_values = [
        analytic_greeks.delta,
        analytic_greeks.gamma,
        analytic_greeks.vega,
        analytic_greeks.rho,
        analytic_greeks.theta,
    ];
    let bump_sizes = [spot_bump, spot_bump, vol_bump, rate_bump, time_bump];

    let mut max_abs_greek_error: f64 = 0.0;
    let mut max_relative_greek_error: f64 = 0.0;
    let mut greek_rows = Vec::with_capacity(GREEK_IDS.len());
    for index in 0..GREEK_IDS.len() {
        let (estimate, std_error) = finance_market_data_mean_and_std_error(
            greek_sums[index],
            greek_sum_sqs[index],
            pair_count,
        );
        let abs_error = (estimate - analytic_values[index]).abs();
        let relative_error = abs_error / analytic_values[index].abs().max(1.0e-12);
        max_abs_greek_error = max_abs_greek_error.max(abs_error);
        max_relative_greek_error = max_relative_greek_error.max(relative_error);
        greek_rows.push(HalaFinanceMarketDataGreeksResultRow {
            greek_id: GREEK_IDS[index],
            estimate,
            analytic_reference: analytic_values[index],
            std_error,
            abs_error,
            relative_error,
            bump_size: bump_sizes[index],
            diagnostic_code: if relative_error <= 0.12 {
                "HALA_FINANCE_MARKET_DATA_MC_GREEK_ROW_READY"
            } else {
                "HALA_FINANCE_MARKET_DATA_MC_GREEK_ROW_NOISY"
            },
        });
    }

    let price_abs_error = (price_estimate - analytic_price).abs();
    let price_relative_error = price_abs_error / analytic_price.abs().max(1.0e-12);
    let analytic_price_in_confidence_interval =
        confidence_interval_low <= analytic_price && analytic_price <= confidence_interval_high;
    let warehouse = HalaFinanceMarketDataGreeksResultWarehouse {
        warehouse_id: "greeks_result_warehouse_cn_a_call_9m_atm_20260320",
        ticket_id: ticket.ticket_id,
        workflow_id: ticket.workflow_id,
        row_count: GREEK_IDS.len(),
        report_asset: "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/report",
        diagnostics_asset:
            "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/diagnostics",
        lineage_asset: "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/lineage",
        archive_asset: "pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm/archive",
        diagnostic_code: "HALA_FINANCE_MARKET_DATA_GREEKS_WAREHOUSE_READY",
    };
    let summary = HalaFinanceMarketDataMonteCarloPricingSummary {
        lane_id: "cuda_monte_carlo_parallel_lane",
        acceptance_case_id: ticket.scenario_id,
        sample_asset: "internal_samples/monte_carlo_pricing_european_call",
        simulation_count: ticket.simulation_count,
        antithetic_pair_count: pair_count,
        time_step_count: ticket.time_step_count,
        rng_seed: ticket.rng_seed,
        confidence_level: ticket.confidence_level,
        analytic_price,
        price_estimate,
        price_std_error,
        confidence_interval_low,
        confidence_interval_high,
        price_abs_error,
        price_relative_error,
        max_abs_greek_error,
        max_relative_greek_error,
        analytic_price_in_confidence_interval,
        diagnostic_code: if analytic_price_in_confidence_interval
            && price_relative_error <= 0.03
            && max_relative_greek_error <= 0.12
        {
            "HALA_FINANCE_MARKET_DATA_MC_PRICING_READY"
        } else {
            "HALA_FINANCE_MARKET_DATA_MC_PRICING_REVIEW_REQUIRED"
        },
    };

    Ok(HalaFinanceMarketDataMonteCarloPricingResult {
        task_ticket: *ticket,
        greek_rows,
        warehouse,
        summary,
    })
}

pub fn finance_market_data_monte_carlo_pricing_task_ticket(
) -> &'static HalaFinanceMarketDataMonteCarloPricingTaskTicket {
    &HALA_FINANCE_MARKET_DATA_MONTE_CARLO_PRICING_TASK_TICKET
}

pub fn finance_market_data_monte_carlo_pricing_sample(
) -> HalaFinanceMarketDataMonteCarloPricingResult {
    finance_market_data_monte_carlo_pricing_evaluate(
        &HALA_FINANCE_MARKET_DATA_MONTE_CARLO_PRICING_TASK_TICKET,
    )
    .expect("Monte Carlo pricing benchmark data must stay valid")
}

pub fn finance_market_data_greeks_result_rows() -> Vec<HalaFinanceMarketDataGreeksResultRow> {
    finance_market_data_monte_carlo_pricing_sample().greek_rows
}

pub fn finance_market_data_greeks_result_warehouse() -> HalaFinanceMarketDataGreeksResultWarehouse {
    finance_market_data_monte_carlo_pricing_sample().warehouse
}

fn finance_market_data_calendar_roll_window(
    anchor_date: &str,
) -> (
    Option<&'static str>,
    Option<&'static str>,
    Option<&'static str>,
    Option<&'static str>,
) {
    let mut previous = None;
    let mut effective = None;
    let mut next = None;
    let mut settlement_cutoff = None;

    for (index, session) in HALA_FINANCE_MARKET_DATA_CALENDAR_SESSIONS
        .iter()
        .enumerate()
    {
        if session.session_date < anchor_date {
            previous = Some(session.session_date);
            continue;
        }
        effective = Some(session.session_date);
        settlement_cutoff = Some(session.settlement_cutoff);
        if session.session_date == anchor_date {
            next = HALA_FINANCE_MARKET_DATA_CALENDAR_SESSIONS
                .get(index + 1)
                .map(|value| value.session_date);
        } else {
            next = HALA_FINANCE_MARKET_DATA_CALENDAR_SESSIONS
                .get(index + 1)
                .map(|value| value.session_date);
        }
        break;
    }

    (effective, previous, next, settlement_cutoff)
}

pub fn finance_market_data_foundation_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FOUNDATION_FREEZE_JSON
}
pub fn finance_market_data_catalog_asset_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_CATALOG_ASSET_JSON
}
pub fn finance_market_data_directory_archive_manifest_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_DIRECTORY_ARCHIVE_MANIFEST_JSON
}
pub fn finance_market_data_dataset_access_registry_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_REGISTRY_JSON
}
pub fn finance_market_data_access_strategy_registry_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY_JSON
}
pub fn finance_market_data_freeze_readiness_report_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_REPORT_JSON
}
pub fn finance_market_data_first_usable_readiness_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_JSON
}
pub fn finance_market_data_governance_freeze_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_GOVERNANCE_FREEZE_JSON
}
pub fn finance_market_data_directory_refresh_bundle_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_DIRECTORY_REFRESH_BUNDLE_JSON
}
pub fn finance_market_data_trading_calendar_schedule_feedback_bundle_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_FEEDBACK_BUNDLE_JSON
}
pub fn finance_market_data_yield_curve_panel_trace_bundle_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_TRACE_BUNDLE_JSON
}
pub fn finance_market_data_yield_curve_panel_warehouse_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_WAREHOUSE_JSON
}
pub fn finance_market_data_yield_curve_fitting_bridge_validation_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_BRIDGE_VALIDATION_JSON
}
pub fn finance_market_data_corporate_action_adjustment_benchmark_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_ADJUSTMENT_BENCHMARK_JSON
}
pub fn finance_market_data_volatility_surface_interpolation_benchmark_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_VOLATILITY_SURFACE_INTERPOLATION_BENCHMARK_JSON
}
pub fn finance_market_data_option_research_us_equity_surface_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_OPTION_RESEARCH_US_EQUITY_SURFACE_JSON
}
pub fn finance_market_data_fixed_income_cny_curve_pack_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FIXED_INCOME_CNY_CURVE_PACK_JSON
}
pub fn finance_market_data_permissioned_tick_to_feature_pipeline_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_PERMISSIONED_TICK_TO_FEATURE_PIPELINE_JSON
}
pub fn finance_market_data_factor_library_trace_bundle_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_TRACE_BUNDLE_JSON
}
pub fn finance_market_data_factor_exposure_report_trace_bundle_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURE_REPORT_TRACE_BUNDLE_JSON
}
pub fn finance_market_data_factor_library_asset_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_ASSET_JSON
}
pub fn finance_market_data_factor_exposure_report_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURE_REPORT_JSON
}
pub fn finance_market_data_factor_library_exposure_bundle_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_EXPOSURE_BUNDLE_JSON
}
pub fn finance_market_data_monte_carlo_pricing_benchmark_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_MONTE_CARLO_PRICING_BENCHMARK_JSON
}
pub fn finance_market_data_greeks_result_warehouse_json() -> &'static str {
    HALA_FINANCE_MARKET_DATA_GREEKS_RESULT_WAREHOUSE_JSON
}

fn normalize_market_data_token(value: &str) -> String {
    let mut normalized = String::with_capacity(value.len());
    let mut previous_was_separator = true;
    for character in value
        .trim()
        .chars()
        .flat_map(|character| character.to_lowercase())
    {
        if character.is_alphanumeric() {
            normalized.push(character);
            previous_was_separator = false;
        } else if !previous_was_separator {
            normalized.push('_');
            previous_was_separator = true;
        }
    }
    if normalized.ends_with('_') {
        normalized.pop();
    }
    normalized
}

pub fn finance_market_data_asset_snapshots() -> &'static [HalaFinanceMarketDataAssetSnapshot] {
    &HALA_FINANCE_MARKET_DATA_ASSET_SNAPSHOTS
}
pub fn finance_market_data_asset_snapshot(
    snapshot_id: &str,
) -> Option<&'static HalaFinanceMarketDataAssetSnapshot> {
    let normalized = normalize_market_data_token(snapshot_id);
    if normalized.is_empty() {
        return None;
    }
    HALA_FINANCE_MARKET_DATA_ASSET_SNAPSHOTS
        .iter()
        .find(|snapshot| normalize_market_data_token(snapshot.snapshot_id) == normalized)
}
pub fn finance_market_data_asset_snapshot_by_path(
    asset_path: &str,
) -> Option<&'static HalaFinanceMarketDataAssetSnapshot> {
    let normalized = normalize_market_data_token(asset_path);
    if normalized.is_empty() {
        return None;
    }
    HALA_FINANCE_MARKET_DATA_ASSET_SNAPSHOTS
        .iter()
        .find(|snapshot| {
            snapshot.asset_path.map_or(false, |value| {
                normalize_market_data_token(value) == normalized
            })
        })
}
pub fn finance_market_data_asset_snapshot_by_source_path(
    source_path: &str,
) -> Option<&'static HalaFinanceMarketDataAssetSnapshot> {
    let normalized = normalize_market_data_token(source_path);
    if normalized.is_empty() {
        return None;
    }
    HALA_FINANCE_MARKET_DATA_ASSET_SNAPSHOTS
        .iter()
        .find(|snapshot| normalize_market_data_token(snapshot.source_path) == normalized)
}
pub fn finance_market_data_foundation_contracts(
) -> &'static HalaFinanceMarketDataFoundationContracts {
    &HALA_FINANCE_MARKET_DATA_FOUNDATION_CONTRACTS
}
pub fn finance_market_data_foundation_packet() -> &'static HalaFinanceMarketDataFoundationPacket {
    finance_market_data_foundation_contracts()
}
pub fn finance_market_data_foundation_packet_diagnostics(
) -> &'static [HalaFinanceMarketDataDiagnosticRecord] {
    finance_market_data_foundation_packet().diagnostics
}
pub fn finance_market_data_foundation_packet_diagnostic(
    diagnostic_code: &str,
) -> Option<&'static HalaFinanceMarketDataDiagnosticRecord> {
    finance_market_data_foundation_packet_diagnostics()
        .iter()
        .find(|diagnostic| diagnostic.code == diagnostic_code)
}
pub fn finance_market_data_freeze_readiness_report(
) -> &'static HalaFinanceMarketDataFreezeReadinessReport {
    &HALA_FINANCE_MARKET_DATA_FREEZE_READINESS_REPORT
}
pub fn finance_market_data_first_usable_readiness_report(
) -> &'static HalaFinanceMarketDataFirstUsableReadinessReport {
    &HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_REPORT
}
pub fn finance_market_data_catalog_asset() -> &'static HalaFinanceMarketDataCatalogAsset {
    &HALA_FINANCE_MARKET_DATA_CATALOG_ASSET
}
pub fn finance_market_data_directory_archive_manifest(
) -> &'static HalaFinanceMarketDataDirectoryArchiveManifest {
    &HALA_FINANCE_MARKET_DATA_DIRECTORY_ARCHIVE_MANIFEST
}

pub fn finance_market_data_catalog_entries() -> &'static [HalaFinanceMarketDataCatalogEntry] {
    &HALA_FINANCE_MARKET_DATA_CATALOG_ENTRIES
}

pub fn finance_market_data_catalog_entry(
    entry_id: &str,
) -> Option<&'static HalaFinanceMarketDataCatalogEntry> {
    HALA_FINANCE_MARKET_DATA_CATALOG_ENTRIES
        .iter()
        .find(|entry| entry.entry_id == entry_id)
}

pub fn finance_market_data_catalog_entry_supports_format(
    entry_id: &str,
    format_name: &str,
) -> bool {
    let Some(entry) = finance_market_data_catalog_entry(entry_id) else {
        return false;
    };
    let format_name = format_name.trim();
    entry
        .formats
        .iter()
        .any(|format| format.eq_ignore_ascii_case(format_name))
}

pub fn finance_market_data_catalog_entries_for_format(
    format_name: &str,
) -> Vec<&'static HalaFinanceMarketDataCatalogEntry> {
    let format_name = format_name.trim();
    HALA_FINANCE_MARKET_DATA_CATALOG_ENTRIES
        .iter()
        .filter(|entry| {
            entry
                .formats
                .iter()
                .any(|format| format.eq_ignore_ascii_case(format_name))
        })
        .collect()
}

pub fn finance_market_data_catalog_entries_for_permission(
    permission_scope: &str,
) -> Vec<&'static HalaFinanceMarketDataCatalogEntry> {
    HALA_FINANCE_MARKET_DATA_CATALOG_ENTRIES
        .iter()
        .filter(|entry| entry.permission_scope == permission_scope)
        .collect()
}

pub fn finance_market_data_catalog_compare(
    left_entry_id: &str,
    right_entry_id: &str,
) -> Option<HalaFinanceMarketDataCatalogComparison> {
    let left = finance_market_data_catalog_entry(left_entry_id)?;
    let right = finance_market_data_catalog_entry(right_entry_id)?;
    let left_formats: BTreeSet<_> = left.formats.iter().copied().collect();
    let right_formats: BTreeSet<_> = right.formats.iter().copied().collect();

    Some(HalaFinanceMarketDataCatalogComparison {
        left_entry_id: left.entry_id,
        right_entry_id: right.entry_id,
        same_data_kind: left.data_kind == right.data_kind,
        shared_formats: left_formats.intersection(&right_formats).copied().collect(),
        left_only_formats: left_formats.difference(&right_formats).copied().collect(),
        right_only_formats: right_formats.difference(&left_formats).copied().collect(),
        permission_scope_pair: [left.permission_scope, right.permission_scope],
        latest_version_pair: [left.latest_version_tag, right.latest_version_tag],
    })
}

pub fn finance_market_data_formal_object(
    object_id: &str,
) -> Option<&'static HalaFinanceMarketDataFormalObject> {
    HALA_FINANCE_MARKET_DATA_FORMAL_OBJECTS
        .iter()
        .find(|formal_object| formal_object.object_id == object_id)
}

pub fn finance_market_data_workflow(
    workflow_id: &str,
) -> Option<&'static HalaFinanceMarketDataWorkflowContract> {
    HALA_FINANCE_MARKET_DATA_WORKFLOWS
        .iter()
        .find(|workflow| workflow.workflow_id == workflow_id)
}

pub fn finance_market_data_acceptance_gate(
    gate_id: &str,
) -> Option<&'static HalaFinanceMarketDataAcceptanceGate> {
    HALA_FINANCE_MARKET_DATA_ACCEPTANCE_GATES
        .iter()
        .find(|gate| gate.gate_id == gate_id)
}

pub fn finance_market_data_reclaim_point(
    reclaim_id: &str,
) -> Option<&'static HalaFinanceMarketDataFoundationReclaimPoint> {
    HALA_FINANCE_MARKET_DATA_RECLAIM_POINTS
        .iter()
        .find(|reclaim_point| reclaim_point.reclaim_id == reclaim_id)
}

pub fn finance_market_data_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static HalaFinanceMarketDataStageDeliverable> {
    HALA_FINANCE_MARKET_DATA_STAGE_DELIVERABLES
        .iter()
        .find(|deliverable| deliverable.deliverable_id == deliverable_id)
}

pub fn finance_market_data_workflow_binding(
    binding_id: &str,
) -> Option<&'static HalaFinanceMarketDataWorkflowBinding> {
    HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDINGS
        .iter()
        .find(|binding| binding.binding_id == binding_id)
}

pub fn finance_market_data_workflow_binding_for_workflow(
    workflow_id: &str,
) -> Option<&'static HalaFinanceMarketDataWorkflowBinding> {
    HALA_FINANCE_MARKET_DATA_WORKFLOW_BINDINGS
        .iter()
        .find(|binding| binding.workflow_id == workflow_id)
}

pub fn finance_market_data_delivery_coverage() -> &'static HalaFinanceMarketDataDeliveryCoverage {
    &HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE
}

pub fn finance_market_data_format_contract(
    format_id: &str,
) -> Option<&'static HalaFinanceMarketDataFormatContract> {
    HALA_FINANCE_MARKET_DATA_FORMAT_CONTRACTS
        .iter()
        .find(|contract| contract.format_id == format_id)
}

pub fn finance_market_data_performance_profile(
    profile_id: &str,
) -> Option<&'static HalaFinanceMarketDataPerformanceProfile> {
    HALA_FINANCE_MARKET_DATA_PERFORMANCE_PROFILES
        .iter()
        .find(|profile| profile.profile_id == profile_id)
}

pub fn finance_market_data_capability_commitments(
) -> &'static [HalaFinanceMarketDataCapabilityCommitment] {
    &HALA_FINANCE_MARKET_DATA_CAPABILITY_COMMITMENTS
}

pub fn finance_market_data_capability_commitment(
    capability_id: &str,
) -> Option<&'static HalaFinanceMarketDataCapabilityCommitment> {
    HALA_FINANCE_MARKET_DATA_CAPABILITY_COMMITMENTS
        .iter()
        .find(|commitment| commitment.capability_id == capability_id)
}

pub fn finance_market_data_coordination_contracts(
) -> &'static [HalaFinanceMarketDataCoordinationContract] {
    &HALA_FINANCE_MARKET_DATA_COORDINATION_CONTRACTS
}

pub fn finance_market_data_coordination_contract(
    contract_id: &str,
) -> Option<&'static HalaFinanceMarketDataCoordinationContract> {
    HALA_FINANCE_MARKET_DATA_COORDINATION_CONTRACTS
        .iter()
        .find(|contract| contract.contract_id == contract_id)
}

pub fn finance_market_data_template_assets() -> &'static [HalaFinanceMarketDataTemplateAsset] {
    &HALA_FINANCE_MARKET_DATA_TEMPLATE_ASSETS
}

pub fn finance_market_data_template_asset(
    template_id: &str,
) -> Option<&'static HalaFinanceMarketDataTemplateAsset> {
    HALA_FINANCE_MARKET_DATA_TEMPLATE_ASSETS
        .iter()
        .find(|template| template.template_id == template_id)
}

pub fn finance_market_data_bridge_plans() -> &'static [HalaFinanceMarketDataBridgePlan] {
    &HALA_FINANCE_MARKET_DATA_BRIDGE_PLANS
}

pub fn finance_market_data_bridge_plan(
    bridge_id: &str,
) -> Option<&'static HalaFinanceMarketDataBridgePlan> {
    HALA_FINANCE_MARKET_DATA_BRIDGE_PLANS
        .iter()
        .find(|bridge| bridge.bridge_id == bridge_id)
}

pub fn finance_market_data_formal_asset_return_paths(
) -> &'static [HalaFinanceMarketDataFormalAssetReturnPath] {
    &HALA_FINANCE_MARKET_DATA_FORMAL_ASSET_RETURN_PATHS
}

pub fn finance_market_data_formal_asset_return_path(
    asset_id: &str,
) -> Option<&'static HalaFinanceMarketDataFormalAssetReturnPath> {
    HALA_FINANCE_MARKET_DATA_FORMAL_ASSET_RETURN_PATHS
        .iter()
        .find(|return_path| return_path.asset_id == asset_id)
}

pub fn finance_market_data_promotion_rules() -> &'static [HalaFinanceMarketDataPromotionRule] {
    &HALA_FINANCE_MARKET_DATA_PROMOTION_RULES
}

pub fn finance_market_data_promotion_rule(
    lane_id: &str,
) -> Option<&'static HalaFinanceMarketDataPromotionRule> {
    HALA_FINANCE_MARKET_DATA_PROMOTION_RULES
        .iter()
        .find(|rule| rule.lane_id == lane_id)
}

pub fn finance_market_data_promotion_status(
    lane_id: &str,
) -> Option<&'static HalaFinanceMarketDataPromotionStatus> {
    HALA_FINANCE_MARKET_DATA_PROMOTION_STATUSES
        .iter()
        .find(|status| status.lane_id == lane_id)
}

pub fn finance_market_data_acceptance_cases() -> &'static [HalaFinanceMarketDataAcceptanceCase] {
    &HALA_FINANCE_MARKET_DATA_ACCEPTANCE_CASES
}

pub fn finance_market_data_acceptance_case(
    case_id: &str,
) -> Option<&'static HalaFinanceMarketDataAcceptanceCase> {
    HALA_FINANCE_MARKET_DATA_ACCEPTANCE_CASES
        .iter()
        .find(|case| case.case_id == case_id)
}

pub fn finance_market_data_acceptance_suite() -> &'static HalaFinanceMarketDataAcceptanceSuite {
    &HALA_FINANCE_MARKET_DATA_ACCEPTANCE_SUITE
}

pub fn finance_market_data_dataset_access_grants(
) -> &'static [HalaFinanceMarketDataDatasetAccessGrant] {
    &HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_GRANTS
}

pub fn finance_market_data_dataset_access_registry(
) -> &'static HalaFinanceMarketDataDatasetAccessGrantRegistry {
    &HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_REGISTRY
}

pub fn finance_market_data_access_strategy_contracts(
) -> &'static [HalaFinanceMarketDataAccessStrategyContract] {
    &HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_CONTRACTS
}

pub fn finance_market_data_access_strategy_registry(
) -> &'static HalaFinanceMarketDataAccessStrategyRegistry {
    &HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_REGISTRY
}

pub fn finance_market_data_access_strategy_contract(
    strategy_id: &str,
) -> Option<&'static HalaFinanceMarketDataAccessStrategyContract> {
    HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_CONTRACTS
        .iter()
        .find(|contract| contract.strategy_id == strategy_id)
}

pub fn finance_market_data_access_strategy_contract_for_workflow_role(
    workflow_id: &str,
    role_id: &str,
) -> Option<&'static HalaFinanceMarketDataAccessStrategyContract> {
    HALA_FINANCE_MARKET_DATA_ACCESS_STRATEGY_CONTRACTS
        .iter()
        .find(|contract| contract.workflow_id == workflow_id && contract.role_id == role_id)
}

pub fn finance_market_data_dataset_access_grant(
    grant_id: &str,
) -> Option<&'static HalaFinanceMarketDataDatasetAccessGrant> {
    HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_GRANTS
        .iter()
        .find(|grant| grant.grant_id == grant_id)
}

pub fn finance_market_data_request_access(
    entry_id: &str,
    role_id: &str,
    purpose: &str,
    session_date: &str,
) -> HalaFinanceMarketDataAccessDecision {
    for grant in HALA_FINANCE_MARKET_DATA_DATASET_ACCESS_GRANTS {
        if grant.entry_id == entry_id
            && grant.role_id == role_id
            && grant.purpose == purpose
            && session_date >= grant.valid_from
            && session_date <= grant.valid_until
        {
            return HalaFinanceMarketDataAccessDecision {
                authorized: true,
                matched_grant_id: Some(grant.grant_id),
                permission_scope: Some(grant.permission_scope),
                workflow_id: Some(grant.workflow_id),
            };
        }
    }
    HalaFinanceMarketDataAccessDecision {
        authorized: false,
        matched_grant_id: None,
        permission_scope: None,
        workflow_id: None,
    }
}

pub fn finance_market_data_trading_calendar_service(
) -> &'static HalaFinanceMarketDataTradingCalendarService {
    &HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE
}

pub fn finance_market_data_trading_calendar_sessions(
) -> &'static [HalaFinanceMarketDataCalendarSession] {
    HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE.sessions
}

pub fn finance_market_data_trading_calendar_session(
    session_date: &str,
) -> Option<&'static HalaFinanceMarketDataCalendarSession> {
    HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE
        .sessions
        .iter()
        .find(|session| session.session_date == session_date)
}

pub fn finance_market_data_trading_calendar_is_session(session_date: &str) -> bool {
    finance_market_data_trading_calendar_session(session_date).is_some()
}

pub fn finance_market_data_trading_calendar_session_span(
    start_date: &str,
    end_date: &str,
) -> Vec<&'static HalaFinanceMarketDataCalendarSession> {
    if start_date > end_date {
        return Vec::new();
    }
    HALA_FINANCE_MARKET_DATA_CALENDAR_SESSIONS
        .iter()
        .filter(|session| session.session_date >= start_date && session.session_date <= end_date)
        .collect()
}

pub fn finance_market_data_trading_calendar_roll_window(
    anchor_date: &str,
) -> HalaFinanceMarketDataCalendarRollWindow {
    let anchor_is_session = HALA_FINANCE_MARKET_DATA_CALENDAR_SESSIONS
        .iter()
        .any(|session| session.session_date == anchor_date);
    let (effective_session_date, previous_session_date, next_session_date, settlement_cutoff) =
        finance_market_data_calendar_roll_window(anchor_date);
    let diagnostic_code = if effective_session_date.is_none() {
        "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING"
    } else if anchor_is_session {
        "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLL_READY"
    } else {
        "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD"
    };

    HalaFinanceMarketDataCalendarRollWindow {
        anchor_date: anchor_date.to_owned(),
        effective_session_date,
        previous_session_date,
        next_session_date,
        settlement_cutoff,
        workflow_bindings: HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE.workflow_bindings,
        diagnostic_code,
    }
}

pub fn finance_market_data_catalog_entries_for_workflow(
    workflow_id: &str,
) -> Vec<&'static HalaFinanceMarketDataCatalogEntry> {
    let Some(binding) = finance_market_data_workflow_binding_for_workflow(workflow_id) else {
        return Vec::new();
    };

    HALA_FINANCE_MARKET_DATA_CATALOG_ENTRIES
        .iter()
        .filter(|entry| {
            binding
                .required_permission_scopes
                .iter()
                .any(|scope| *scope == entry.permission_scope)
        })
        .collect()
}

pub fn finance_market_data_schedule_workflow(
    workflow_id: &str,
    anchor_date: &str,
) -> HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
    let Some(workflow) = finance_market_data_workflow(workflow_id) else {
        return HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
            workflow_id: "",
            effective_session_date: None,
            previous_session_date: None,
            next_session_date: None,
            settlement_cutoff: None,
            workspace_target: finance_market_data_workflow_workspace_target(workflow_id),
            required_objects: &[],
            outputs: &[],
            diagnostic_code: "HALA_FINANCE_MARKET_DATA_WORKFLOW_NOT_FOUND",
        };
    };

    let (effective_session_date, previous_session_date, next_session_date, settlement_cutoff) =
        finance_market_data_calendar_roll_window(anchor_date);
    let diagnostic_code = if effective_session_date.is_some() {
        "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY"
    } else {
        "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING"
    };

    HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
        workflow_id: workflow.workflow_id,
        effective_session_date,
        previous_session_date,
        next_session_date,
        settlement_cutoff,
        workspace_target: finance_market_data_workflow_workspace_target(workflow_id),
        required_objects: workflow.required_objects,
        outputs: workflow.outputs,
        diagnostic_code,
    }
}

pub fn finance_market_data_schedule_all(
    anchor_date: &str,
) -> Vec<HalaFinanceMarketDataTradingCalendarWorkflowSchedule> {
    HALA_FINANCE_MARKET_DATA_WORKFLOWS
        .iter()
        .map(|workflow| finance_market_data_schedule_workflow(workflow.workflow_id, anchor_date))
        .collect()
}

pub fn finance_market_data_schedule_examples(
) -> [HalaFinanceMarketDataTradingCalendarWorkflowSchedule; 3] {
    HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SCHEDULE_EXAMPLES
}

pub fn finance_market_data_trading_calendar_service_coverage(
) -> &'static HalaFinanceMarketDataTradingCalendarServiceCoverage {
    &HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE_COVERAGE
}

pub fn finance_market_data_public_workflow_service_coverage_ratio() -> f64 {
    HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_SERVICE_COVERAGE.coverage_ratio
}

pub fn finance_market_data_yield_curve_panel_warehouse(
) -> &'static HalaFinanceMarketDataYieldCurvePanelWarehouse {
    &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_WAREHOUSE
}

pub fn finance_market_data_yield_curve_panel_versions(
) -> &'static [HalaFinanceMarketDataYieldCurvePanelVersion] {
    HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_WAREHOUSE.versions
}

pub fn finance_market_data_yield_curve_panel_version(
    version_id: &str,
) -> Option<&'static HalaFinanceMarketDataYieldCurvePanelVersion> {
    HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_VERSIONS
        .iter()
        .find(|version| version.version_id == version_id)
}

pub fn finance_market_data_yield_curve_panel_version_on_or_before(
    asof_date: &str,
) -> Option<&'static HalaFinanceMarketDataYieldCurvePanelVersion> {
    let mut matched = None;
    for version in HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_VERSIONS.iter() {
        if version.asof_date <= asof_date {
            matched = Some(version);
        } else {
            break;
        }
    }
    matched
}

pub fn finance_market_data_yield_curve_panel_diagnostics_summary(
) -> HalaFinanceMarketDataYieldCurvePanelDiagnosticsSummary {
    HALA_FINANCE_MARKET_DATA_YIELD_CURVE_PANEL_SUMMARY
}

fn finance_market_data_yield_curve_fitting_log_discount(
    zero_rate_percent: f64,
    tenor_years: f64,
) -> f64 {
    -(zero_rate_percent / 100.0) * tenor_years
}

fn finance_market_data_yield_curve_fitting_bucket_bounds(
    quotes: &[HalaFinanceMarketDataYieldCurveFittingQuote],
    target_tenor: f64,
) -> Option<(f64, f64)> {
    let mut lower = None;
    let mut upper = None;
    for quote in quotes {
        if quote.tenor_years <= target_tenor
            || finance_market_data_float_within_tolerance(quote.tenor_years, target_tenor, 1.0e-12)
        {
            lower = Some(quote.tenor_years);
        }
        if upper.is_none()
            && (quote.tenor_years >= target_tenor
                || finance_market_data_float_within_tolerance(
                    quote.tenor_years,
                    target_tenor,
                    1.0e-12,
                ))
        {
            upper = Some(quote.tenor_years);
        }
    }
    match (lower, upper) {
        (Some(lower), Some(upper)) => Some((lower, upper)),
        _ => None,
    }
}

pub fn finance_market_data_yield_curve_fitting_quotes(
) -> &'static [HalaFinanceMarketDataYieldCurveFittingQuote] {
    &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_QUOTES
}

pub fn finance_market_data_yield_curve_fitting_query_sample(
) -> &'static [HalaFinanceMarketDataYieldCurveFittingQuery] {
    &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_QUERY_SAMPLE
}

pub fn finance_market_data_yield_curve_fitted_reference(
) -> &'static [HalaFinanceMarketDataYieldCurveFittedRow] {
    &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTED_REFERENCE
}

pub fn finance_market_data_yield_curve_fitting_bridge_evaluation(
    quotes: &[HalaFinanceMarketDataYieldCurveFittingQuote],
    queries: &[HalaFinanceMarketDataYieldCurveFittingQuery],
) -> Result<HalaFinanceMarketDataYieldCurveFittingResult, &'static str> {
    if quotes.is_empty() {
        return Ok(HalaFinanceMarketDataYieldCurveFittingResult {
            fitted_rows: Vec::new(),
            summary: HalaFinanceMarketDataYieldCurveFittingSummary {
                lane_id: "yield_curve_fitting_bridge_evaluation",
                acceptance_case_id: "yield_curve_fitting_bridge_validation",
                sample_asset: "internal_samples/yield_curve_fitting_bridge_validation",
                version_id: "",
                workflow_count: 0,
                quote_count: 0,
                query_count: queries.len(),
                fitted_row_count: 0,
                exact_match_count: 0,
                interpolated_count: 0,
                min_fitted_zero_rate_percent: 0.0,
                max_fitted_zero_rate_percent: 0.0,
                min_discount_factor: 0.0,
                max_discount_factor: 0.0,
                max_abs_reference_error_bps: 0.0,
                max_cross_workflow_delta_gap_bps: 0.0,
                threshold_bps: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_THRESHOLD_BPS,
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_EMPTY",
            },
        });
    }

    let version_id = quotes[0].version_id;
    let mut workflow_order = Vec::new();
    for quote in quotes {
        if quote.quote_id.is_empty()
            || quote.workflow_id.is_empty()
            || quote.version_id.is_empty()
            || quote.source_asset.is_empty()
            || quote.diagnostic_code.is_empty()
            || quote.tenor_years <= 0.0
            || quote.zero_rate_percent <= 0.0
        {
            return Err("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_INVALID_ARGUMENT");
        }
        if quote.version_id != version_id {
            return Err("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_VERSION_MISMATCH");
        }
        if !workflow_order.contains(&quote.workflow_id) {
            workflow_order.push(quote.workflow_id);
        }
    }

    if queries.is_empty() {
        return Ok(HalaFinanceMarketDataYieldCurveFittingResult {
            fitted_rows: Vec::new(),
            summary: HalaFinanceMarketDataYieldCurveFittingSummary {
                lane_id: "yield_curve_fitting_bridge_evaluation",
                acceptance_case_id: "yield_curve_fitting_bridge_validation",
                sample_asset: "internal_samples/yield_curve_fitting_bridge_validation",
                version_id,
                workflow_count: workflow_order.len(),
                quote_count: quotes.len(),
                query_count: 0,
                fitted_row_count: 0,
                exact_match_count: 0,
                interpolated_count: 0,
                min_fitted_zero_rate_percent: 0.0,
                max_fitted_zero_rate_percent: 0.0,
                min_discount_factor: 0.0,
                max_discount_factor: 0.0,
                max_abs_reference_error_bps: 0.0,
                max_cross_workflow_delta_gap_bps: 0.0,
                threshold_bps: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_THRESHOLD_BPS,
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_NO_QUERIES",
            },
        });
    }

    let mut seen_query_ids = BTreeSet::new();
    for query in queries {
        if query.query_id.is_empty() || query.tenor_years <= 0.0 {
            return Err("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_INVALID_ARGUMENT");
        }
        if !seen_query_ids.insert(query.query_id) {
            return Err("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_DUPLICATE_QUERY");
        }
    }

    let mut grouped_quotes = Vec::with_capacity(workflow_order.len());
    for workflow_id in workflow_order.iter() {
        let mut workflow_quotes: Vec<_> = quotes
            .iter()
            .copied()
            .filter(|quote| quote.workflow_id == *workflow_id)
            .collect();
        workflow_quotes.sort_by(|left, right| {
            left.tenor_years
                .partial_cmp(&right.tenor_years)
                .unwrap_or(Ordering::Equal)
        });
        for window in workflow_quotes.windows(2) {
            if finance_market_data_float_within_tolerance(
                window[0].tenor_years,
                window[1].tenor_years,
                1.0e-12,
            ) {
                return Err("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_DUPLICATE_TENOR");
            }
        }
        grouped_quotes.push(workflow_quotes);
    }

    let mut exact_match_count = 0usize;
    let mut interpolated_count = 0usize;
    let mut fitted_rows = Vec::with_capacity(workflow_order.len() * queries.len());
    let mut min_fitted_zero_rate_percent = 0.0;
    let mut max_fitted_zero_rate_percent = 0.0;
    let mut min_discount_factor = 0.0;
    let mut max_discount_factor = 0.0;

    for (query_index, query) in queries.iter().enumerate() {
        for (workflow_index, workflow_id) in workflow_order.iter().enumerate() {
            let workflow_quotes = &grouped_quotes[workflow_index];
            let Some((lower_tenor, upper_tenor)) =
                finance_market_data_yield_curve_fitting_bucket_bounds(
                    workflow_quotes,
                    query.tenor_years,
                )
            else {
                return Err("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_QUERY_OUTSIDE_DOMAIN");
            };

            let lower_quote = workflow_quotes
                .iter()
                .find(|quote| {
                    finance_market_data_float_within_tolerance(
                        quote.tenor_years,
                        lower_tenor,
                        1.0e-12,
                    )
                })
                .ok_or("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_QUERY_OUTSIDE_DOMAIN")?;
            let upper_quote = workflow_quotes
                .iter()
                .find(|quote| {
                    finance_market_data_float_within_tolerance(
                        quote.tenor_years,
                        upper_tenor,
                        1.0e-12,
                    )
                })
                .ok_or("HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_QUERY_OUTSIDE_DOMAIN")?;

            let (fitted_zero_rate_percent, interpolation_mode) =
                if finance_market_data_float_within_tolerance(lower_tenor, upper_tenor, 1.0e-12) {
                    exact_match_count += 1;
                    (lower_quote.zero_rate_percent, "exact_match")
                } else {
                    let weight = (query.tenor_years - lower_tenor) / (upper_tenor - lower_tenor);
                    let lower_log_discount = finance_market_data_yield_curve_fitting_log_discount(
                        lower_quote.zero_rate_percent,
                        lower_tenor,
                    );
                    let upper_log_discount = finance_market_data_yield_curve_fitting_log_discount(
                        upper_quote.zero_rate_percent,
                        upper_tenor,
                    );
                    let interpolated_log_discount =
                        lower_log_discount + weight * (upper_log_discount - lower_log_discount);
                    interpolated_count += 1;
                    (
                        (-interpolated_log_discount / query.tenor_years) * 100.0,
                        "log_discount_linear",
                    )
                };

            let discount_factor = finance_market_data_yield_curve_fitting_log_discount(
                fitted_zero_rate_percent,
                query.tenor_years,
            )
            .exp();

            if query_index == 0 && workflow_index == 0 {
                min_fitted_zero_rate_percent = fitted_zero_rate_percent;
                max_fitted_zero_rate_percent = fitted_zero_rate_percent;
                min_discount_factor = discount_factor;
                max_discount_factor = discount_factor;
            } else {
                min_fitted_zero_rate_percent =
                    min_fitted_zero_rate_percent.min(fitted_zero_rate_percent);
                max_fitted_zero_rate_percent =
                    max_fitted_zero_rate_percent.max(fitted_zero_rate_percent);
                min_discount_factor = min_discount_factor.min(discount_factor);
                max_discount_factor = max_discount_factor.max(discount_factor);
            }

            fitted_rows.push(HalaFinanceMarketDataYieldCurveFittedRow {
                query_id: query.query_id,
                workflow_id,
                version_id,
                tenor_years: query.tenor_years,
                fitted_zero_rate_percent,
                discount_factor,
                lower_anchor_tenor_years: lower_tenor,
                upper_anchor_tenor_years: upper_tenor,
                interpolation_mode,
                cross_workflow_delta_gap_bps: 0.0,
                diagnostic_code: "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY",
            });
        }
    }

    let mut max_cross_workflow_delta_gap_bps = 0.0;
    for query_index in 0..queries.len() {
        let start = query_index * workflow_order.len();
        let end = start + workflow_order.len();
        let mut min_rate = fitted_rows[start].fitted_zero_rate_percent;
        let mut max_rate = fitted_rows[start].fitted_zero_rate_percent;
        for row in fitted_rows[start..end].iter() {
            min_rate = min_rate.min(row.fitted_zero_rate_percent);
            max_rate = max_rate.max(row.fitted_zero_rate_percent);
        }
        let gap_bps = (max_rate - min_rate) * 100.0;
        max_cross_workflow_delta_gap_bps = max_cross_workflow_delta_gap_bps.max(gap_bps);
        for row in fitted_rows[start..end].iter_mut() {
            row.cross_workflow_delta_gap_bps = gap_bps;
        }
    }

    Ok(HalaFinanceMarketDataYieldCurveFittingResult {
        summary: HalaFinanceMarketDataYieldCurveFittingSummary {
            lane_id: "yield_curve_fitting_bridge_evaluation",
            acceptance_case_id: "yield_curve_fitting_bridge_validation",
            sample_asset: "internal_samples/yield_curve_fitting_bridge_validation",
            version_id,
            workflow_count: workflow_order.len(),
            quote_count: quotes.len(),
            query_count: queries.len(),
            fitted_row_count: fitted_rows.len(),
            exact_match_count,
            interpolated_count,
            min_fitted_zero_rate_percent,
            max_fitted_zero_rate_percent,
            min_discount_factor,
            max_discount_factor,
            max_abs_reference_error_bps: 0.0,
            max_cross_workflow_delta_gap_bps,
            threshold_bps: HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_THRESHOLD_BPS,
            diagnostic_code: if max_cross_workflow_delta_gap_bps
                <= HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_THRESHOLD_BPS
            {
                "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_READY"
            } else {
                "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FIT_GAP_BREACH"
            },
        },
        fitted_rows,
    })
}

pub fn finance_market_data_yield_curve_fitting_bridge_sample(
) -> HalaFinanceMarketDataYieldCurveFittingResult {
    let mut result = finance_market_data_yield_curve_fitting_bridge_evaluation(
        &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_QUOTES,
        &HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_QUERY_SAMPLE,
    )
    .expect("yield curve fitting benchmark data must stay valid");

    let mut benchmark_ready =
        result.fitted_rows.len() == HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTED_REFERENCE.len();
    let mut max_abs_reference_error_bps = 0.0;

    for (actual, expected) in result
        .fitted_rows
        .iter()
        .zip(HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTED_REFERENCE.iter())
    {
        let abs_reference_error_bps =
            (actual.fitted_zero_rate_percent - expected.fitted_zero_rate_percent).abs() * 100.0;
        max_abs_reference_error_bps = max_abs_reference_error_bps.max(abs_reference_error_bps);
        benchmark_ready = benchmark_ready
            && actual.query_id == expected.query_id
            && actual.workflow_id == expected.workflow_id
            && actual.version_id == expected.version_id
            && actual.interpolation_mode == expected.interpolation_mode
            && finance_market_data_float_within_tolerance(
                actual.tenor_years,
                expected.tenor_years,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.fitted_zero_rate_percent,
                expected.fitted_zero_rate_percent,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.discount_factor,
                expected.discount_factor,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.lower_anchor_tenor_years,
                expected.lower_anchor_tenor_years,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.upper_anchor_tenor_years,
                expected.upper_anchor_tenor_years,
                1.0e-12,
            )
            && finance_market_data_float_within_tolerance(
                actual.cross_workflow_delta_gap_bps,
                expected.cross_workflow_delta_gap_bps,
                1.0e-12,
            );
    }

    result.summary.max_abs_reference_error_bps = max_abs_reference_error_bps;
    result.summary.diagnostic_code = if !benchmark_ready {
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_MISMATCH"
    } else if result.summary.max_cross_workflow_delta_gap_bps
        > HALA_FINANCE_MARKET_DATA_YIELD_CURVE_FITTING_THRESHOLD_BPS
    {
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_GAP_BREACH"
    } else {
        "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_READY"
    };
    result
}

pub fn finance_market_data_factor_library_asset() -> &'static HalaFinanceMarketDataFactorLibraryAsset
{
    &HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_ASSET
}

pub fn finance_market_data_factor_definitions() -> &'static [HalaFinanceMarketDataFactorDefinition]
{
    HALA_FINANCE_MARKET_DATA_FACTOR_LIBRARY_ASSET.factors
}

pub fn finance_market_data_factor_definition(
    factor_id: &str,
) -> Option<&'static HalaFinanceMarketDataFactorDefinition> {
    HALA_FINANCE_MARKET_DATA_FACTOR_DEFINITIONS
        .iter()
        .find(|definition| definition.factor_id == factor_id)
}

pub fn finance_market_data_factor_exposures() -> &'static [HalaFinanceMarketDataFactorExposure] {
    &HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURES
}

pub fn finance_market_data_factor_exposure(
    factor_id: &str,
) -> Option<&'static HalaFinanceMarketDataFactorExposure> {
    HALA_FINANCE_MARKET_DATA_FACTOR_EXPOSURES
        .iter()
        .find(|exposure| exposure.factor_id == factor_id)
}

pub fn finance_market_data_exposure_report() -> &'static HalaFinanceMarketDataExposureReport {
    &HALA_FINANCE_MARKET_DATA_EXPOSURE_REPORT
}

pub fn finance_market_data_exposure_report_summary() -> HalaFinanceMarketDataExposureReportSummary {
    HALA_FINANCE_MARKET_DATA_EXPOSURE_REPORT_SUMMARY
}

// Align Rust helper names with the Python and legacy-C market-data surfaces.
pub fn finance_market_data_public_capabilities() -> &'static [&'static str] {
    finance_market_data_foundation_contracts().public_capabilities
}

pub fn finance_market_data_internal_validation_capabilities() -> &'static [&'static str] {
    finance_market_data_foundation_contracts().internal_validation_capabilities
}

pub fn finance_market_data_runtime_alignment() -> &'static [&'static str] {
    finance_market_data_foundation_contracts().runtime_alignment
}

pub fn finance_market_data_integration_targets() -> &'static [&'static str] {
    finance_market_data_foundation_contracts().integration_targets
}

pub fn finance_market_data_reference_profiles() -> &'static [&'static str] {
    finance_market_data_foundation_contracts().reference_profiles
}

pub fn finance_market_data_shared_foundation_alignment(
) -> &'static [HalaFinanceMarketDataSharedFoundationAlignment] {
    finance_market_data_foundation_contracts().shared_foundation_alignment
}

pub fn finance_market_data_reclaim_points() -> &'static [HalaFinanceMarketDataFoundationReclaimPoint]
{
    finance_market_data_foundation_contracts().reclaim_points
}

pub fn finance_market_data_reclaim_point_find(
    reclaim_id: &str,
) -> Option<&'static HalaFinanceMarketDataFoundationReclaimPoint> {
    finance_market_data_reclaim_point(reclaim_id)
}

pub fn finance_market_data_directory_asset(
) -> &'static HalaFinanceMarketDataDirectoryArchiveManifest {
    finance_market_data_directory_archive_manifest()
}

pub fn finance_market_data_formal_objects() -> &'static [HalaFinanceMarketDataFormalObject] {
    finance_market_data_foundation_contracts().formal_objects
}

pub fn finance_market_data_formal_object_find(
    object_id: &str,
) -> Option<&'static HalaFinanceMarketDataFormalObject> {
    finance_market_data_formal_object(object_id)
}

pub fn finance_market_data_workflow_contracts() -> &'static [HalaFinanceMarketDataWorkflowContract]
{
    finance_market_data_foundation_contracts().workflows
}

pub fn finance_market_data_workflow_contract_find(
    workflow_id: &str,
) -> Option<&'static HalaFinanceMarketDataWorkflowContract> {
    finance_market_data_workflow(workflow_id)
}

pub fn finance_market_data_workflow_bindings() -> &'static [HalaFinanceMarketDataWorkflowBinding] {
    finance_market_data_foundation_contracts().workflow_bindings
}

pub fn finance_market_data_workflow_binding_find(
    binding_id: &str,
) -> Option<&'static HalaFinanceMarketDataWorkflowBinding> {
    finance_market_data_workflow_binding(binding_id)
}

pub fn finance_market_data_format_contracts() -> &'static [HalaFinanceMarketDataFormatContract] {
    finance_market_data_foundation_contracts().format_contracts
}

pub fn finance_market_data_format_contract_find(
    format_id: &str,
) -> Option<&'static HalaFinanceMarketDataFormatContract> {
    finance_market_data_format_contract(format_id)
}

pub fn finance_market_data_performance_profiles(
) -> &'static [HalaFinanceMarketDataPerformanceProfile] {
    finance_market_data_foundation_contracts().performance_profiles
}

pub fn finance_market_data_performance_profile_find(
    profile_id: &str,
) -> Option<&'static HalaFinanceMarketDataPerformanceProfile> {
    finance_market_data_performance_profile(profile_id)
}

pub fn finance_market_data_acceptance_gates() -> &'static [HalaFinanceMarketDataAcceptanceGate] {
    finance_market_data_foundation_contracts().acceptance_gates
}

pub fn finance_market_data_acceptance_gate_find(
    gate_id: &str,
) -> Option<&'static HalaFinanceMarketDataAcceptanceGate> {
    finance_market_data_acceptance_gate(gate_id)
}

pub fn finance_market_data_template_asset_find(
    template_id: &str,
) -> Option<&'static HalaFinanceMarketDataTemplateAsset> {
    finance_market_data_template_asset(template_id)
}

pub fn finance_market_data_bridge_plan_find(
    bridge_id: &str,
) -> Option<&'static HalaFinanceMarketDataBridgePlan> {
    finance_market_data_bridge_plan(bridge_id)
}

pub fn finance_market_data_formal_asset_return_path_find(
    asset_id: &str,
) -> Option<&'static HalaFinanceMarketDataFormalAssetReturnPath> {
    finance_market_data_formal_asset_return_path(asset_id)
}

pub fn finance_market_data_stage_deliverables() -> &'static [HalaFinanceMarketDataStageDeliverable]
{
    finance_market_data_foundation_contracts().stage_deliverables
}

pub fn finance_market_data_stage_deliverable_find(
    deliverable_id: &str,
) -> Option<&'static HalaFinanceMarketDataStageDeliverable> {
    finance_market_data_stage_deliverable(deliverable_id)
}

pub fn finance_market_data_promotion_rule_find(
    lane_id: &str,
) -> Option<&'static HalaFinanceMarketDataPromotionRule> {
    finance_market_data_promotion_rule(lane_id)
}

pub fn finance_market_data_promotion_statuses() -> &'static [HalaFinanceMarketDataPromotionStatus] {
    finance_market_data_foundation_contracts().promotion_statuses
}

pub fn finance_market_data_promotion_status_find(
    lane_id: &str,
) -> Option<&'static HalaFinanceMarketDataPromotionStatus> {
    finance_market_data_promotion_status(lane_id)
}

pub fn finance_market_data_acceptance_case_find(
    case_id: &str,
) -> Option<&'static HalaFinanceMarketDataAcceptanceCase> {
    finance_market_data_acceptance_case(case_id)
}

pub fn finance_market_data_dataset_access_grant_find(
    grant_id: &str,
) -> Option<&'static HalaFinanceMarketDataDatasetAccessGrant> {
    finance_market_data_dataset_access_grant(grant_id)
}

pub fn finance_market_data_trading_calendar_session_find(
    session_date: &str,
) -> Option<&'static HalaFinanceMarketDataCalendarSession> {
    finance_market_data_trading_calendar_session(session_date)
}

pub fn finance_market_data_trading_calendar_schedule(
    workflow_id: &str,
    anchor_date: &str,
) -> HalaFinanceMarketDataTradingCalendarWorkflowSchedule {
    finance_market_data_schedule_workflow(workflow_id, anchor_date)
}

pub fn finance_market_data_trading_calendar_schedule_all(
    anchor_date: &str,
) -> Vec<HalaFinanceMarketDataTradingCalendarWorkflowSchedule> {
    finance_market_data_schedule_all(anchor_date)
}

pub fn finance_market_data_trading_calendar_schedule_examples(
) -> [HalaFinanceMarketDataTradingCalendarWorkflowSchedule; 3] {
    finance_market_data_schedule_examples()
}

pub fn finance_market_data_yield_curve_panel_version_find(
    version_id: &str,
) -> Option<&'static HalaFinanceMarketDataYieldCurvePanelVersion> {
    finance_market_data_yield_curve_panel_version(version_id)
}

pub fn finance_market_data_yield_curve_fitted_reference_sample(
) -> &'static [HalaFinanceMarketDataYieldCurveFittedRow] {
    finance_market_data_yield_curve_fitted_reference()
}

pub fn finance_market_data_corporate_action_event_find(
    event_id: &str,
) -> Option<&'static HalaFinanceMarketDataCorporateActionEvent> {
    finance_market_data_corporate_action_event(event_id)
}

pub fn finance_market_data_corporate_action_adjusted_reference_sample(
) -> &'static [HalaFinanceMarketDataCorporateActionAdjustedRow] {
    finance_market_data_corporate_action_adjusted_reference()
}

pub fn finance_market_data_volatility_surface_interpolated_reference_sample(
) -> &'static [HalaFinanceMarketDataVolatilitySurfaceInterpolatedRow] {
    finance_market_data_volatility_surface_interpolated_reference()
}

pub fn finance_market_data_factor_definition_find(
    factor_id: &str,
) -> Option<&'static HalaFinanceMarketDataFactorDefinition> {
    finance_market_data_factor_definition(factor_id)
}

pub fn finance_market_data_factor_exposure_find(
    factor_id: &str,
) -> Option<&'static HalaFinanceMarketDataFactorExposure> {
    finance_market_data_factor_exposure(factor_id)
}

pub fn finance_market_data_exposure_report_sample() -> &'static HalaFinanceMarketDataExposureReport
{
    finance_market_data_exposure_report()
}

pub fn finance_market_data_factor_exposure_report_summary(
) -> HalaFinanceMarketDataExposureReportSummary {
    finance_market_data_exposure_report_summary()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_bs_put_call_parity() {
        let s = 100.0;
        let k = 100.0;
        let r = 0.05;
        let sigma = 0.2;
        let t = 1.0;
        let c = black_scholes_call(s, k, r, sigma, t);
        let p = black_scholes_put(s, k, r, sigma, t);
        assert!((c - p - s + k * (-r * t).exp()).abs() < 1e-8);
    }

    #[test]
    fn test_market_data_foundation_contracts() {
        let contracts = finance_market_data_foundation_contracts();
        let readiness = finance_market_data_freeze_readiness_report();
        let first_usable = finance_market_data_first_usable_readiness_report();
        assert_eq!(contracts.packet, HALA_FINANCE_MARKET_DATA_FOUNDATION_PACKET);
        assert_eq!(
            contracts.schema_version,
            HALA_FINANCE_MARKET_DATA_SCHEMA_VERSION
        );
        assert_eq!(contracts.version_tag, HALA_FINANCE_MARKET_DATA_VERSION_TAG);
        assert_eq!(
            contracts.market_data_directory_asset_path,
            "market_data_directory/catalog_asset"
        );
        assert_eq!(contracts.formal_objects.len(), 7);
        assert_eq!(contracts.acceptance_gates.len(), 6);
        assert_eq!(contracts.acceptance_cases.len(), 6);
        assert_eq!(contracts.reclaim_points.len(), 6);
        assert_eq!(contracts.stage_deliverables.len(), 11);
        assert_eq!(contracts.workflow_bindings.len(), 3);
        assert_eq!(contracts.format_contracts.len(), 4);
        assert_eq!(contracts.performance_profiles.len(), 4);
        assert_eq!(contracts.shared_foundation_alignment.len(), 6);
        assert_eq!(contracts.capability_commitments.len(), 10);
        assert_eq!(contracts.coordination_contracts.len(), 5);
        assert_eq!(contracts.template_assets.len(), 8);
        assert_eq!(contracts.bridge_plans.len(), 3);
        assert_eq!(contracts.market_data_catalog.entry_count, 6);
        assert_eq!(
            contracts.market_data_catalog.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_CATALOG_ASSET_READY"
        );
        assert_eq!(contracts.acceptance_suite.gates.len(), 5);
        assert_eq!(contracts.acceptance_suite.cases.len(), 6);
        assert_eq!(
            contracts.dataset_access_registry.asset_id,
            "dataset_access_grant"
        );
        assert_eq!(
            contracts.market_data_access_strategy_registry.asset_id,
            "market_data_access_strategy"
        );
        assert_eq!(
            contracts
                .market_data_access_strategy_registry
                .workflow_coverage_ratio,
            1.0
        );
        assert_eq!(contracts.access_strategy_contracts.len(), 3);
        assert_eq!(contracts.dataset_access_registry.covered_entries.len(), 6);
        assert_eq!(contracts.dataset_access_registry.uncovered_entries.len(), 0);
        assert_eq!(contracts.dataset_access_registry.grant_count, 6);
        assert_eq!(contracts.dataset_access_registry.role_count, 2);
        assert_eq!(
            contracts
                .dataset_access_registry
                .catalog_entry_coverage_ratio,
            1.0
        );
        assert_eq!(contracts.dataset_access_grants.len(), 6);
        assert_eq!(
            contracts.trading_calendar_service.calendar_id,
            "cn_trading_calendar_core"
        );
        assert_eq!(contracts.trading_calendar_schedule_examples.len(), 3);
        assert_eq!(
            contracts.yield_curve_panel_warehouse.latest_version_id,
            "curve.cny_irs.20260320.v3"
        );
        assert_eq!(contracts.yield_curve_panel_summary.warning_version_count, 1);
        assert_eq!(contracts.factor_library.factor_count, 4);
        assert_eq!(contracts.factor_exposure_report.factor_count, 4);
        assert_eq!(
            contracts.factor_exposure_report_summary.watch_factor_count,
            1
        );
        assert_eq!(contracts.formal_asset_return_paths.len(), 5);
        assert_eq!(contracts.promotion_rules.len(), 5);
        assert_eq!(contracts.promotion_statuses.len(), 5);
        assert_eq!(contracts.delivery_coverage.public_sample.len(), 3);
        assert_eq!(
            contracts.freeze_readiness_report.asset_path,
            HALA_FINANCE_MARKET_DATA_FOUNDATION_READINESS_ASSET
        );
        assert_eq!(
            contracts.first_usable_readiness_report.asset_path,
            HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_ASSET
        );
        assert_eq!(contracts.freeze_readiness_report.status, "ready");
        assert!(contracts.freeze_readiness_report.freeze_ready);
        assert!(contracts.freeze_readiness_report.promotion_ready);
        assert_eq!(contracts.first_usable_readiness_report.status, "ready");
        assert!(contracts.first_usable_readiness_report.ready);
        assert!(contracts.first_usable_readiness_report.foundation_ready);
        assert_eq!(readiness.public_capability_count, 11);
        assert_eq!(readiness.stage_deliverable_count, 11);
        assert_eq!(readiness.promotion_blocker_count, 0);
        assert_eq!(
            first_usable.first_usable_bridge_plan_ids,
            &["quantlib_reference"]
        );
        assert_eq!(finance_market_data_delivery_coverage().function.len(), 6);
        assert_eq!(
            contracts.trading_calendar_service_coverage.coverage_ratio,
            1.0
        );
        assert_eq!(
            finance_market_data_trading_calendar_service_coverage().coverage_ratio,
            1.0
        );
        assert!(finance_market_data_foundation_json().contains("\"dataset_access_grants\""));
        assert!(finance_market_data_foundation_json()
            .contains("\"market_data_access_strategy_registry\""));
        assert!(finance_market_data_foundation_json().contains("\"workflow_bindings\""));
        assert!(finance_market_data_foundation_json().contains("\"format_contracts\""));
        assert!(finance_market_data_foundation_json().contains("\"performance_profiles\""));
        assert!(finance_market_data_foundation_json().contains("\"delivery_coverage\""));
        assert!(
            finance_market_data_foundation_json().contains("\"trading_calendar_service_coverage\"")
        );
        assert!(finance_market_data_foundation_json().contains("\"runtime_alignment\""));
        assert!(finance_market_data_foundation_json().contains("\"market_data_catalog\""));
        assert!(finance_market_data_foundation_json().contains("\"dataset_access_registry\""));
        assert!(finance_market_data_foundation_json().contains("\"acceptance_suite\""));
        assert!(finance_market_data_foundation_json()
            .contains("\"corporate_action_adjustment_benchmark\""));
        assert!(finance_market_data_foundation_json()
            .contains("\"yield_curve_fitting_bridge_validation\""));
        assert!(finance_market_data_foundation_json().contains("\"freeze_readiness_report\""));
        assert_eq!(
            finance_market_data_directory_archive_manifest().archive_formats,
            &["json", "csv", "parquet"]
        );
    }

    #[test]
    fn test_market_data_first_usable_readiness_report() {
        let contracts = finance_market_data_foundation_contracts();
        let report = finance_market_data_first_usable_readiness_report();

        assert_eq!(contracts.first_usable_readiness_report, report);
        assert_eq!(report.report_id, "market_data_first_usable_readiness");
        assert_eq!(
            report.asset_path,
            HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_ASSET
        );
        assert_eq!(
            report.current_stage,
            HalaFinanceMarketDataStage::FoundationFrozen
        );
        assert_eq!(
            report.target_stage,
            HalaFinanceMarketDataStage::FirstUsableCapability
        );
        assert_eq!(report.status, "ready");
        assert!(report.ready);
        assert!(report.foundation_ready);
        assert_eq!(report.public_capability_count, 11);
        assert_eq!(report.internal_validation_capability_count, 5);
        assert_eq!(report.workflow_count, 3);
        assert_eq!(report.integration_target_count, 3);
        assert_eq!(report.first_usable_promotion_lane_count, 2);
        assert_eq!(report.ready_first_usable_promotion_lane_count, 2);
        assert!(report.pending_first_usable_promotion_lane_ids.is_empty());
        assert_eq!(report.first_usable_bridge_plan_ids, &["quantlib_reference"]);
        assert!(report.blocking_items.is_empty());
        assert_eq!(
            report.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READY"
        );
    }

    #[test]
    fn test_market_data_asset_snapshot_registry_exposes_frozen_assets() {
        let snapshots = finance_market_data_asset_snapshots();
        let catalog = finance_market_data_asset_snapshot("market data catalog").unwrap();
        let directory = finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/market-data-directory-archive-manifest-asset.json",
        )
        .unwrap();
        let foundation = finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/market data foundation freeze.json",
        )
        .unwrap();
        let access_strategy =
            finance_market_data_asset_snapshot("market data access strategy").unwrap();
        let readiness =
            finance_market_data_asset_snapshot("market_data_foundation_readiness").unwrap();
        let first_usable =
            finance_market_data_asset_snapshot("market_data_first_usable_readiness").unwrap();
        let governance =
            finance_market_data_asset_snapshot("market_data_governance_freeze").unwrap();
        let directory_refresh =
            finance_market_data_asset_snapshot("market data directory refresh bundle").unwrap();
        let bundle =
            finance_market_data_asset_snapshot("Trading Calendar Schedule Feedback Bundle")
                .unwrap();
        let curve_panel_trace =
            finance_market_data_asset_snapshot("yield curve panel trace bundle").unwrap();
        let corporate_action =
            finance_market_data_asset_snapshot("corporate_action_adjustment_benchmark").unwrap();
        let volatility_surface =
            finance_market_data_asset_snapshot("volatility surface interpolation benchmark")
                .unwrap();
        let option_surface =
            finance_market_data_asset_snapshot("option research us equity surface").unwrap();
        let fixed_income =
            finance_market_data_asset_snapshot("fixed income cny curve pack").unwrap();
        let permissioned_pipeline =
            finance_market_data_asset_snapshot("permissioned tick to feature pipeline").unwrap();
        let factor_library =
            finance_market_data_asset_snapshot_by_path("factor research/factor library").unwrap();
        let factor_library_trace =
            finance_market_data_asset_snapshot("factor library trace bundle").unwrap();
        let factor_exposure = finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/factor exposure report asset.json",
        )
        .unwrap();
        let factor_exposure_trace =
            finance_market_data_asset_snapshot("factor exposure report trace bundle").unwrap();
        let curve_panel =
            finance_market_data_asset_snapshot_by_path("fixed income/yield curve panel warehouse")
                .unwrap();
        let monte_carlo =
            finance_market_data_asset_snapshot("monte carlo pricing benchmark").unwrap();
        let greeks = finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/greeks result warehouse asset.json",
        )
        .unwrap();

        assert_eq!(snapshots.len(), 25);
        assert_eq!(directory.snapshot_id, "market_data_directory");
        assert_eq!(
            snapshots
                .iter()
                .map(|snapshot| snapshot.snapshot_id)
                .collect::<Vec<_>>(),
            vec![
                "market_data_catalog",
                "market_data_directory",
                "market_data_foundation_freeze",
                "dataset_access_grant",
                "market_data_access_strategy",
                "market_data_foundation_readiness",
                "market_data_first_usable_readiness",
                "market_data_governance_freeze",
                "market_data_directory_refresh_bundle",
                "trading_calendar_schedule_feedback_bundle",
                "yield_curve_panel_trace_bundle",
                "factor_library_trace_bundle",
                "factor_exposure_report_trace_bundle",
                "option_research_us_equity_surface",
                "fixed_income_cny_curve_pack",
                "permissioned_tick_to_feature_pipeline",
                "yield_curve_fitting_bridge_validation",
                "corporate_action_adjustment_benchmark",
                "volatility_surface_interpolation_benchmark",
                "yield_curve_panel_warehouse",
                "factor_library",
                "factor_exposure_report",
                "factor_library_exposure_bundle",
                "monte_carlo_pricing_benchmark",
                "greeks_result_warehouse",
            ]
        );
        assert_eq!(
            catalog.asset_path,
            Some("market_data_directory/catalog_asset")
        );
        assert_eq!(
            directory.json_payload,
            finance_market_data_directory_archive_manifest_json()
        );
        assert_eq!(
            catalog.source_path,
            "rsrc/hala-finance/assets/market_data_catalog_asset.json"
        );
        assert_eq!(
            catalog.json_payload,
            finance_market_data_catalog_asset_json()
        );
        assert!(catalog
            .json_payload
            .contains("\"asset_id\": \"market_data_catalog\""));
        assert_eq!(foundation.asset_path, None);
        assert_eq!(
            foundation.source_path,
            "rsrc/hala-finance/assets/market_data_foundation_freeze.json"
        );
        assert_eq!(
            foundation.json_payload,
            finance_market_data_foundation_json()
        );
        assert!(foundation
            .json_payload
            .contains("\"packet\": \"P1-FIN-MARKET-DATA-001\""));
        assert_eq!(
            access_strategy.asset_path,
            Some("market_data_directory/access_strategy_registry")
        );
        assert_eq!(
            access_strategy.source_path,
            "rsrc/hala-finance/assets/market_data_access_strategy_registry_asset.json"
        );
        assert_eq!(
            access_strategy.json_payload,
            finance_market_data_access_strategy_registry_json()
        );
        assert_eq!(
            readiness.asset_path,
            Some(HALA_FINANCE_MARKET_DATA_FOUNDATION_READINESS_ASSET)
        );
        assert_eq!(
            readiness.json_payload,
            finance_market_data_freeze_readiness_report_json()
        );
        assert!(readiness.json_payload.contains("\"status\": \"ready\""));
        assert_eq!(
            first_usable.asset_path,
            Some(HALA_FINANCE_MARKET_DATA_FIRST_USABLE_READINESS_ASSET)
        );
        assert_eq!(
            first_usable.json_payload,
            finance_market_data_first_usable_readiness_json()
        );
        assert!(first_usable
            .json_payload
            .contains("\"target_stage\": \"first_usable_capability\""));
        assert_eq!(
            governance.asset_path,
            Some(HALA_FINANCE_MARKET_DATA_GOVERNANCE_FREEZE_ASSET)
        );
        assert_eq!(
            governance.json_payload,
            finance_market_data_governance_freeze_json()
        );
        assert!(governance
            .json_payload
            .contains("\"asset_id\": \"market_data_governance_freeze\""));
        assert_eq!(
            directory_refresh.asset_path,
            Some("market_data_directory/market_data_directory_refresh_bundle")
        );
        assert_eq!(
            directory_refresh.json_payload,
            finance_market_data_directory_refresh_bundle_json()
        );
        assert!(directory_refresh
            .json_payload
            .contains("\"asset_id\": \"market_data_directory_refresh_bundle\""));
        assert_eq!(
            bundle.json_payload,
            finance_market_data_trading_calendar_schedule_feedback_bundle_json()
        );
        assert!(bundle.json_payload.contains("\"coverage_ratio\": 1.0"));
        assert_eq!(
            curve_panel_trace.asset_path,
            Some("fixed_income/yield_curve_panel_warehouse/yield_curve_panel_trace_bundle")
        );
        assert_eq!(
            curve_panel_trace.json_payload,
            finance_market_data_yield_curve_panel_trace_bundle_json()
        );
        assert_eq!(
            corporate_action.json_payload,
            finance_market_data_corporate_action_adjustment_benchmark_json()
        );
        assert!(corporate_action
            .json_payload
            .contains("\"asset_id\": \"corporate_action_adjustment_benchmark\""));
        assert_eq!(
            volatility_surface.json_payload,
            finance_market_data_volatility_surface_interpolation_benchmark_json()
        );
        assert!(volatility_surface
            .json_payload
            .contains("\"asset_id\": \"volatility_surface_interpolation_benchmark\""));
        assert_eq!(
            option_surface.asset_path,
            Some("public_samples/option_research_us_equity_surface")
        );
        assert_eq!(
            option_surface.json_payload,
            finance_market_data_option_research_us_equity_surface_json()
        );
        assert_eq!(
            fixed_income.asset_path,
            Some("public_samples/fixed_income_cny_curve_pack")
        );
        assert_eq!(
            fixed_income.json_payload,
            finance_market_data_fixed_income_cny_curve_pack_json()
        );
        assert_eq!(
            permissioned_pipeline.asset_path,
            Some("public_samples/permissioned_tick_to_feature_pipeline")
        );
        assert_eq!(
            permissioned_pipeline.json_payload,
            finance_market_data_permissioned_tick_to_feature_pipeline_json()
        );
        assert_eq!(
            factor_library.asset_path,
            Some("factor_research/factor_library")
        );
        assert_eq!(
            factor_library.json_payload,
            finance_market_data_factor_library_asset_json()
        );
        assert!(factor_library
            .json_payload
            .contains("\"asset_id\": \"factor_library\""));
        assert_eq!(
            factor_library_trace.asset_path,
            Some("factor_research/factor_library/factor_library_trace_bundle")
        );
        assert_eq!(
            factor_library_trace.json_payload,
            finance_market_data_factor_library_trace_bundle_json()
        );
        assert_eq!(
            factor_exposure.asset_path,
            Some("factor_research/exposure_reports/latest")
        );
        assert_eq!(
            factor_exposure.json_payload,
            finance_market_data_factor_exposure_report_json()
        );
        assert!(factor_exposure
            .json_payload
            .contains("\"report_id\": \"factor_exposure.cn_a.large_cap.2026-03-20\""));
        assert_eq!(
            factor_exposure_trace.asset_path,
            Some("factor_research/exposure_reports/latest/factor_exposure_report_trace_bundle")
        );
        assert_eq!(
            factor_exposure_trace.json_payload,
            finance_market_data_factor_exposure_report_trace_bundle_json()
        );
        assert_eq!(curve_panel.snapshot_id, "yield_curve_panel_warehouse");
        assert_eq!(
            curve_panel.json_payload,
            finance_market_data_yield_curve_panel_warehouse_json()
        );
        assert_eq!(
            monte_carlo.asset_path,
            Some("internal_samples/monte_carlo_pricing_european_call")
        );
        assert_eq!(
            monte_carlo.json_payload,
            finance_market_data_monte_carlo_pricing_benchmark_json()
        );
        assert!(monte_carlo
            .json_payload
            .contains("\"asset_id\": \"monte_carlo_pricing_benchmark\""));
        assert_eq!(
            greeks.asset_path,
            Some("pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm")
        );
        assert_eq!(
            greeks.json_payload,
            finance_market_data_greeks_result_warehouse_json()
        );
        assert!(greeks
            .json_payload
            .contains("\"asset_id\": \"greeks_result_warehouse\""));
        assert!(finance_market_data_asset_snapshot("unknown snapshot").is_none());
        assert_eq!(
            finance_market_data_asset_snapshot_by_path("market_data_directory"),
            finance_market_data_asset_snapshot("market_data_directory")
        );
        assert!(finance_market_data_asset_snapshot_by_source_path(
            "rsrc/hala-finance/assets/unknown.json"
        )
        .is_none());
    }

    #[test]
    fn test_market_data_asset_json_helpers_cover_permission_curve_and_factor_assets() {
        assert_eq!(
            finance_market_data_directory_archive_manifest_json(),
            finance_market_data_asset_snapshot("market_data_directory")
                .unwrap()
                .json_payload
        );
        assert_eq!(
            finance_market_data_foundation_json(),
            finance_market_data_asset_snapshot("market_data_foundation_freeze")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_foundation_json().contains(
            "\"market_data_directory_asset_path\": \"market_data_directory/catalog_asset\""
        ));
        assert!(finance_market_data_directory_archive_manifest_json()
            .contains("\"asset_id\": \"market_data_directory\""));
        assert!(finance_market_data_directory_archive_manifest_json()
            .contains("\"asset_path\": \"market_data_directory\""));
        assert_eq!(
            finance_market_data_dataset_access_registry_json(),
            finance_market_data_asset_snapshot("dataset_access_grant")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_dataset_access_registry_json()
            .contains("\"asset_path\": \"market_data_directory/dataset_access_grant_registry\""));
        assert_eq!(
            finance_market_data_access_strategy_registry_json(),
            finance_market_data_asset_snapshot("market_data_access_strategy")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_access_strategy_registry_json()
            .contains("\"asset_path\": \"market_data_directory/access_strategy_registry\""));
        assert_eq!(
            finance_market_data_first_usable_readiness_json(),
            finance_market_data_asset_snapshot("market_data_first_usable_readiness")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_first_usable_readiness_json().contains("\"ready\": true"));
        assert_eq!(
            finance_market_data_governance_freeze_json(),
            finance_market_data_asset_snapshot("market_data_governance_freeze")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_governance_freeze_json()
            .contains("\"promotion_target\": \"first_usable_capability\""));
        assert_eq!(
            finance_market_data_directory_refresh_bundle_json(),
            finance_market_data_asset_snapshot("market_data_directory_refresh_bundle")
                .unwrap()
                .json_payload
        );
        assert!(
            finance_market_data_directory_refresh_bundle_json().contains(
                "\"asset_path\": \"market_data_directory/market_data_directory_refresh_bundle\""
            )
        );
        assert_eq!(
            finance_market_data_yield_curve_panel_trace_bundle_json(),
            finance_market_data_asset_snapshot("yield_curve_panel_trace_bundle")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_yield_curve_panel_trace_bundle_json()
            .contains("\"asset_path\": \"fixed_income/yield_curve_panel_warehouse/yield_curve_panel_trace_bundle\""));
        assert_eq!(
            finance_market_data_yield_curve_fitting_bridge_validation_json(),
            finance_market_data_asset_snapshot("yield_curve_fitting_bridge_validation")
                .unwrap()
                .json_payload
        );
        assert!(
            finance_market_data_yield_curve_fitting_bridge_validation_json()
                .contains("\"asset_id\": \"yield_curve_fitting_bridge_validation\"")
        );
        assert_eq!(
            finance_market_data_corporate_action_adjustment_benchmark_json(),
            finance_market_data_asset_snapshot("corporate_action_adjustment_benchmark")
                .unwrap()
                .json_payload
        );
        assert!(
            finance_market_data_corporate_action_adjustment_benchmark_json().contains(
                "\"asset_path\": \"internal_samples/corporate_action_adjustment_benchmark\""
            )
        );
        assert_eq!(
            finance_market_data_volatility_surface_interpolation_benchmark_json(),
            finance_market_data_asset_snapshot("volatility_surface_interpolation_benchmark")
                .unwrap()
                .json_payload
        );
        assert!(
            finance_market_data_volatility_surface_interpolation_benchmark_json().contains(
                "\"asset_path\": \"internal_samples/volatility_surface_interpolation_benchmark\""
            )
        );
        assert_eq!(
            finance_market_data_option_research_us_equity_surface_json(),
            finance_market_data_asset_snapshot("option_research_us_equity_surface")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_option_research_us_equity_surface_json()
            .contains("\"asset_path\": \"public_samples/option_research_us_equity_surface\""));
        assert_eq!(
            finance_market_data_fixed_income_cny_curve_pack_json(),
            finance_market_data_asset_snapshot("fixed_income_cny_curve_pack")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_fixed_income_cny_curve_pack_json()
            .contains("\"asset_path\": \"public_samples/fixed_income_cny_curve_pack\""));
        assert_eq!(
            finance_market_data_permissioned_tick_to_feature_pipeline_json(),
            finance_market_data_asset_snapshot("permissioned_tick_to_feature_pipeline")
                .unwrap()
                .json_payload
        );
        assert!(
            finance_market_data_permissioned_tick_to_feature_pipeline_json().contains(
                "\"asset_path\": \"public_samples/permissioned_tick_to_feature_pipeline\""
            )
        );
        assert_eq!(
            finance_market_data_factor_library_trace_bundle_json(),
            finance_market_data_asset_snapshot("factor_library_trace_bundle")
                .unwrap()
                .json_payload
        );
        assert!(
            finance_market_data_factor_library_trace_bundle_json().contains(
                "\"asset_path\": \"factor_research/factor_library/factor_library_trace_bundle\""
            )
        );
        assert_eq!(
            finance_market_data_factor_exposure_report_trace_bundle_json(),
            finance_market_data_asset_snapshot("factor_exposure_report_trace_bundle")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_factor_exposure_report_trace_bundle_json().contains(
            "\"asset_path\": \"factor_research/exposure_reports/latest/factor_exposure_report_trace_bundle\""
        ));
        assert_eq!(
            finance_market_data_factor_library_asset_json(),
            finance_market_data_asset_snapshot("factor_library")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_factor_library_asset_json()
            .contains("\"asset_path\": \"factor_research/factor_library\""));
        assert_eq!(
            finance_market_data_factor_exposure_report_json(),
            finance_market_data_asset_snapshot("factor_exposure_report")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_factor_exposure_report_json()
            .contains("\"asset_path\": \"factor_research/exposure_reports/latest\""));
        assert_eq!(
            finance_market_data_factor_library_exposure_bundle_json(),
            finance_market_data_asset_snapshot("factor_library_exposure_bundle")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_factor_library_exposure_bundle_json()
            .contains("\"asset_path\": \"templates/factor_library_exposure_bundle\""));
        assert_eq!(
            finance_market_data_monte_carlo_pricing_benchmark_json(),
            finance_market_data_asset_snapshot("monte_carlo_pricing_benchmark")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_monte_carlo_pricing_benchmark_json()
            .contains("\"asset_path\": \"internal_samples/monte_carlo_pricing_european_call\""));
        assert_eq!(
            finance_market_data_greeks_result_warehouse_json(),
            finance_market_data_asset_snapshot("greeks_result_warehouse")
                .unwrap()
                .json_payload
        );
        assert!(finance_market_data_greeks_result_warehouse_json().contains(
            "\"asset_path\": \"pricing/monte_carlo/greeks_result_warehouse/cn_a_call_9m_atm\""
        ));
    }

    #[test]
    fn test_market_data_access_grant_lookup() {
        let decision = finance_market_data_request_access(
            "futures_tick_trades_cffex_if",
            "quant_researcher",
            "feature_engineering",
            "2026-03-20",
        );
        let registry = finance_market_data_dataset_access_registry();
        let grant =
            finance_market_data_dataset_access_grant("grant_tick_feature_quant_research").unwrap();
        assert!(decision.authorized);
        assert_eq!(
            decision.workflow_id,
            Some("sequence_cleaning_and_feature_construction")
        );
        assert_eq!(
            registry.audit_asset,
            "market_data_directory/dataset_access_grant_registry/audit_log"
        );
        assert_eq!(
            registry.roles,
            &[
                "quant_researcher",
                "financial_engineering_algorithm_engineer"
            ]
        );
        assert_eq!(registry.permission_scopes.len(), 3);
        assert_eq!(grant.workspace_target, "project_space");
        assert!(grant.diagnostic_asset.ends_with("/diagnostics"));
    }

    #[test]
    fn test_market_data_access_strategy_contract_lookup() {
        let registry = finance_market_data_access_strategy_registry();
        let pricing = finance_market_data_access_strategy_contract_for_workflow_role(
            "pricing_and_calibration_experiments",
            "financial_engineering_algorithm_engineer",
        )
        .unwrap();
        let access_lane = finance_market_data_access_strategy_contract(
            "access_strategy.market_data_access_and_permission_management.quant_researcher",
        )
        .unwrap();

        assert_eq!(registry.asset_id, "market_data_access_strategy");
        assert_eq!(registry.strategy_count, 3);
        assert_eq!(registry.workflow_count, 3);
        assert_eq!(registry.role_count, 2);
        assert_eq!(registry.access_registry_id, "dataset_access_grant");
        assert_eq!(registry.workflow_coverage_ratio, 1.0);
        assert!(access_lane
            .served_assets
            .contains(&"market_data_access_strategy"));
        assert_eq!(access_lane.workspace_target, "task_scheduler");
        assert!(pricing
            .requested_entry_ids
            .contains(&"cny_irs_yield_curve_panel"));
        assert!(pricing.workflow_outputs.contains(&"factor_exposure_report"));
    }

    #[test]
    fn test_market_data_workflow_schedule() {
        let schedule = finance_market_data_schedule_workflow(
            "pricing_and_calibration_experiments",
            "2026-03-22",
        );
        assert_eq!(schedule.effective_session_date, Some("2026-03-23"));
        assert_eq!(schedule.workspace_target, Some("project_space"));
        assert_eq!(
            schedule.outputs,
            &["yield_curve_panel_warehouse", "factor_exposure_report"]
        );
        assert_eq!(
            schedule.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_WORKFLOW_SCHEDULE_READY"
        );
    }

    #[test]
    fn test_market_data_freeze_bindings_and_queries() {
        let binding = finance_market_data_workflow_binding_for_workflow(
            "sequence_cleaning_and_feature_construction",
        )
        .unwrap();
        let format_contract =
            finance_market_data_format_contract("hdf5_scenario_cache_contract").unwrap();
        let workflow_service_gate =
            finance_market_data_acceptance_gate("public_workflow_service_coverage").unwrap();
        let performance_profile =
            finance_market_data_performance_profile("hardware_promotion_policy").unwrap();
        let workflow_entries =
            finance_market_data_catalog_entries_for_workflow("pricing_and_calibration_experiments");
        let span = finance_market_data_trading_calendar_session_span("2026-03-19", "2026-03-23");
        let version =
            finance_market_data_yield_curve_panel_version_on_or_before("2026-03-19").unwrap();
        let status =
            finance_market_data_promotion_status("outlier_clipping_evaluation_lane").unwrap();

        assert_eq!(binding.calendar_id, "cn_trading_calendar_core");
        assert_eq!(format_contract.formal_path_kind, "scenario_cache_interop");
        assert_eq!(
            workflow_service_gate.metric_id,
            "public_workflow_service_coverage_ratio"
        );
        assert_eq!(workflow_service_gate.comparator, ">=");
        assert_eq!(
            performance_profile.workflow_id,
            "pricing_and_calibration_experiments"
        );
        assert_eq!(workflow_entries.len(), 4);
        assert_eq!(span.len(), 3);
        assert_eq!(span[0].session_date, "2026-03-19");
        assert_eq!(span[0].session_kind, "regular");
        assert_eq!(version.version_id, "curve.cny_irs.20260319.v2");
        assert_eq!(version.source_batch, "curve_batch_20260319_1730");
        assert!(status.ready_in_current_stage);
        assert_eq!(
            status.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_PROMOTION_READY"
        );
    }

    #[test]
    fn test_market_data_catalog_and_lookup_helpers() {
        let entries = finance_market_data_catalog_entries();
        let by_format = finance_market_data_catalog_entries_for_format("vendor_snapshot");
        let by_permission = finance_market_data_catalog_entries_for_permission("desk_restricted");
        let comparison = finance_market_data_catalog_compare(
            "futures_tick_trades_cffex_if",
            "options_l2_order_book_sse50etf",
        )
        .unwrap();
        let catalog_asset = finance_market_data_catalog_asset();
        let grant =
            finance_market_data_dataset_access_grant("grant_factor_pack_quant_research").unwrap();

        assert_eq!(entries.len(), 6);
        assert_eq!(catalog_asset.archive_formats, &["json", "csv", "parquet"]);
        assert!(finance_market_data_catalog_entry_supports_format(
            "cn_equity_style_factor_pack",
            "HDF5",
        ));
        assert_eq!(by_format.len(), 2);
        assert_eq!(by_permission.len(), 2);
        assert_eq!(
            comparison.shared_formats,
            vec!["parquet", "vendor_snapshot"]
        );
        assert_eq!(
            grant.workflow_id,
            "sequence_cleaning_and_feature_construction"
        );
    }

    #[test]
    fn test_market_data_support_assets_and_examples() {
        let calendar = finance_market_data_trading_calendar_service();
        let roll_window = finance_market_data_trading_calendar_roll_window("2026-03-22");
        let direct_roll_window = finance_market_data_trading_calendar_roll_window("2026-03-23");
        let missing_roll_window = finance_market_data_trading_calendar_roll_window("2026-03-30");
        let examples = finance_market_data_schedule_examples();
        let acceptance_suite = finance_market_data_acceptance_suite();
        let service_coverage = finance_market_data_trading_calendar_service_coverage();
        let warehouse = finance_market_data_yield_curve_panel_warehouse();
        let version =
            finance_market_data_yield_curve_panel_version("curve.cny_irs.20260320.v3").unwrap();
        let factor = finance_market_data_factor_definition("value_book_to_price").unwrap();
        let exposure = finance_market_data_factor_exposure("liquidity_turnover_21d").unwrap();
        let template = finance_market_data_template_asset("external_bridge_exit").unwrap();
        let bridge = finance_market_data_bridge_plan("zipline_reference").unwrap();
        let commitment = finance_market_data_capability_commitment("yield_curve_fitting").unwrap();
        let coordination =
            finance_market_data_coordination_contract("runtime_error_model_contract").unwrap();
        let return_path =
            finance_market_data_formal_asset_return_path("market_data_directory_refresh_bundle")
                .unwrap();
        let rule =
            finance_market_data_promotion_rule("yield_curve_fitting_bridge_evaluation").unwrap();
        let case = finance_market_data_acceptance_case("fixed_income_cny_curve_pack").unwrap();
        let readiness_deliverable =
            finance_market_data_stage_deliverable("freeze_readiness_report").unwrap();

        assert_eq!(calendar.sessions.len(), 10);
        assert_eq!(
            calendar.asset_path,
            "market_data_directory/trading_calendar_service"
        );
        assert!(finance_market_data_trading_calendar_is_session(
            "2026-03-20"
        ));
        assert_eq!(roll_window.effective_session_date, Some("2026-03-23"));
        assert_eq!(roll_window.previous_session_date, Some("2026-03-20"));
        assert_eq!(roll_window.next_session_date, Some("2026-03-24"));
        assert_eq!(roll_window.workflow_bindings, calendar.workflow_bindings);
        assert_eq!(
            roll_window.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLLED_FORWARD"
        );
        assert_eq!(
            direct_roll_window.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_CALENDAR_ROLL_READY"
        );
        assert_eq!(
            direct_roll_window.effective_session_date,
            Some("2026-03-23")
        );
        assert_eq!(missing_roll_window.effective_session_date, None);
        assert_eq!(
            missing_roll_window.workflow_bindings,
            calendar.workflow_bindings
        );
        assert_eq!(
            missing_roll_window.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_CALENDAR_WINDOW_MISSING"
        );
        assert_eq!(examples.len(), 3);
        assert_eq!(acceptance_suite.cases.len(), 6);
        assert_eq!(service_coverage.evidence_bindings.len(), 3);
        assert_eq!(
            finance_market_data_public_workflow_service_coverage_ratio(),
            1.0
        );
        assert_eq!(
            service_coverage.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY"
        );
        assert_eq!(warehouse.currency, "CNY");
        assert_eq!(warehouse.panel_count, 3);
        assert_eq!(version.lineage_hash, "lineage-c62e4ad2");
        assert_eq!(version.storage_layout, "parquet_arrow_dense_panel");
        assert_eq!(factor.category, "value");
        assert_eq!(exposure.diagnostic_tag, "watch");
        assert_eq!(
            template.commitment,
            HalaFinanceMarketDataCommitmentLevel::InternalValidation
        );
        assert_eq!(bridge.stage_target, "cross_module_coordination");
        assert_eq!(
            commitment.promotion_target,
            HalaFinanceMarketDataStage::CrossModuleCoordination
        );
        assert_eq!(coordination.counterpart, "runtime.error_model");
        assert_eq!(return_path.return_target, "market_data_catalog");
        assert_eq!(rule.required_gate, "risk_consistency");
        assert_eq!(rule.display_name, "Yield Curve Fitting");
        assert_eq!(
            rule.target_commitment,
            HalaFinanceMarketDataCommitmentLevel::PublicMainline
        );
        assert!(case.public_sample);
        assert_eq!(
            readiness_deliverable.asset_path,
            HALA_FINANCE_MARKET_DATA_FOUNDATION_READINESS_ASSET
        );
    }

    #[test]
    fn test_market_data_diagnostics_summaries() {
        let panel_summary = finance_market_data_yield_curve_panel_diagnostics_summary();
        let exposure_summary = finance_market_data_exposure_report_summary();
        let schedules = finance_market_data_schedule_all("2026-03-22");
        assert_eq!(panel_summary.warning_version_count, 1);
        assert_eq!(panel_summary.passing_version_count, 2);
        assert_eq!(exposure_summary.watch_factor_count, 1);
        assert!(exposure_summary.largest_abs_exposure >= 0.84);
        assert_eq!(schedules.len(), 3);
        assert_eq!(schedules[0].effective_session_date, Some("2026-03-23"));
    }

    #[test]
    fn test_market_data_foundation_packet_diagnostics_helpers() {
        let packet = finance_market_data_foundation_packet();
        let diagnostics = finance_market_data_foundation_packet_diagnostics();
        let governance = finance_market_data_foundation_packet_diagnostic(
            "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
        )
        .unwrap();

        assert_eq!(diagnostics, packet.diagnostics);
        assert_eq!(
            diagnostics
                .iter()
                .map(|diagnostic| diagnostic.code)
                .collect::<Vec<_>>(),
            vec![
                "HALA_FINANCE_MARKET_DATA_FOUNDATION_FROZEN",
                "HALA_FINANCE_MARKET_DATA_GOVERNANCE_FROZEN",
                "HALA_FINANCE_MARKET_DATA_TRADING_CALENDAR_WORKFLOW_SERVICE_COVERAGE_READY",
                "HALA_FINANCE_MARKET_DATA_DELIVERY_COVERAGE_FROZEN",
                "HALA_FINANCE_MARKET_DATA_PROMOTION_READY",
            ]
        );
        assert_eq!(
            governance
                .context
                .iter()
                .find(|entry| entry.key == "formal_asset_return_paths")
                .map(|entry| entry.value),
            Some("5")
        );
        assert_eq!(
            governance.severity,
            HalaFinanceMarketDataDiagnosticSeverity::Info
        );
        assert!(finance_market_data_foundation_packet_diagnostic(
            "HALA_FINANCE_MARKET_DATA_UNKNOWN"
        )
        .is_none());
    }

    #[test]
    fn test_market_data_python_parity_aliases() {
        let contracts = finance_market_data_foundation_contracts();

        assert_eq!(
            finance_market_data_public_capabilities(),
            contracts.public_capabilities
        );
        assert_eq!(
            finance_market_data_internal_validation_capabilities(),
            contracts.internal_validation_capabilities
        );
        assert_eq!(
            finance_market_data_runtime_alignment(),
            contracts.runtime_alignment
        );
        assert_eq!(
            finance_market_data_integration_targets(),
            contracts.integration_targets
        );
        assert_eq!(
            finance_market_data_reference_profiles(),
            contracts.reference_profiles
        );
        assert_eq!(
            finance_market_data_shared_foundation_alignment(),
            contracts.shared_foundation_alignment
        );
        assert_eq!(
            finance_market_data_reclaim_points(),
            contracts.reclaim_points
        );
        assert_eq!(
            finance_market_data_reclaim_point_find("runtime_error_model"),
            finance_market_data_reclaim_point("runtime_error_model")
        );
        assert_eq!(
            finance_market_data_directory_asset(),
            finance_market_data_directory_archive_manifest()
        );
        assert_eq!(
            finance_market_data_formal_objects(),
            contracts.formal_objects
        );
        assert_eq!(
            finance_market_data_formal_object_find("market_data_catalog"),
            finance_market_data_formal_object("market_data_catalog")
        );
        assert_eq!(
            finance_market_data_workflow_contracts(),
            contracts.workflows
        );
        assert_eq!(
            finance_market_data_workflow_contract_find("pricing_and_calibration_experiments"),
            finance_market_data_workflow("pricing_and_calibration_experiments")
        );
        assert_eq!(
            finance_market_data_workflow_bindings(),
            contracts.workflow_bindings
        );
        assert_eq!(
            finance_market_data_workflow_binding_find(
                "binding_pricing_and_calibration_experiments"
            ),
            finance_market_data_workflow_binding("binding_pricing_and_calibration_experiments")
        );
        assert_eq!(
            finance_market_data_format_contracts(),
            contracts.format_contracts
        );
        assert_eq!(
            finance_market_data_format_contract_find("hdf5_scenario_cache_contract"),
            finance_market_data_format_contract("hdf5_scenario_cache_contract")
        );
        assert_eq!(
            finance_market_data_performance_profiles(),
            contracts.performance_profiles
        );
        assert_eq!(
            finance_market_data_performance_profile_find("hardware_promotion_policy"),
            finance_market_data_performance_profile("hardware_promotion_policy")
        );
        assert_eq!(
            finance_market_data_acceptance_gates(),
            contracts.acceptance_gates
        );
        assert_eq!(
            finance_market_data_acceptance_gate_find("public_workflow_service_coverage"),
            finance_market_data_acceptance_gate("public_workflow_service_coverage")
        );
        assert_eq!(
            finance_market_data_stage_deliverables(),
            contracts.stage_deliverables
        );
        assert_eq!(
            finance_market_data_stage_deliverable_find("freeze_readiness_report"),
            finance_market_data_stage_deliverable("freeze_readiness_report")
        );
        assert_eq!(
            finance_market_data_template_asset_find("external_bridge_exit"),
            finance_market_data_template_asset("external_bridge_exit")
        );
        assert_eq!(
            finance_market_data_bridge_plan_find("zipline_reference"),
            finance_market_data_bridge_plan("zipline_reference")
        );
        assert_eq!(
            finance_market_data_formal_asset_return_path_find(
                "market_data_directory_refresh_bundle"
            ),
            finance_market_data_formal_asset_return_path("market_data_directory_refresh_bundle")
        );
        assert_eq!(
            finance_market_data_promotion_rule_find("yield_curve_fitting_bridge_evaluation"),
            finance_market_data_promotion_rule("yield_curve_fitting_bridge_evaluation")
        );
        assert_eq!(
            finance_market_data_promotion_statuses(),
            contracts.promotion_statuses
        );
        assert_eq!(
            finance_market_data_promotion_status_find("outlier_clipping_evaluation_lane"),
            finance_market_data_promotion_status("outlier_clipping_evaluation_lane")
        );
        assert_eq!(
            finance_market_data_acceptance_case_find("fixed_income_cny_curve_pack"),
            finance_market_data_acceptance_case("fixed_income_cny_curve_pack")
        );
        assert_eq!(
            finance_market_data_dataset_access_grant_find("grant_factor_pack_quant_research"),
            finance_market_data_dataset_access_grant("grant_factor_pack_quant_research")
        );
        assert_eq!(
            finance_market_data_trading_calendar_session_find("2026-03-20"),
            finance_market_data_trading_calendar_session("2026-03-20")
        );
        assert_eq!(
            finance_market_data_trading_calendar_schedule(
                "pricing_and_calibration_experiments",
                "2026-03-22",
            ),
            finance_market_data_schedule_workflow(
                "pricing_and_calibration_experiments",
                "2026-03-22",
            )
        );
        assert_eq!(
            finance_market_data_trading_calendar_schedule_all("2026-03-22"),
            finance_market_data_schedule_all("2026-03-22")
        );
        assert_eq!(
            finance_market_data_trading_calendar_schedule_examples(),
            finance_market_data_schedule_examples()
        );
        assert_eq!(
            finance_market_data_yield_curve_panel_version_find("curve.cny_irs.20260319.v2"),
            finance_market_data_yield_curve_panel_version("curve.cny_irs.20260319.v2")
        );
        assert_eq!(
            finance_market_data_yield_curve_fitted_reference_sample(),
            finance_market_data_yield_curve_fitted_reference()
        );
        assert_eq!(
            finance_market_data_corporate_action_event_find("event_split_600000sh_20260318"),
            finance_market_data_corporate_action_event("event_split_600000sh_20260318")
        );
        assert_eq!(
            finance_market_data_corporate_action_adjusted_reference_sample(),
            finance_market_data_corporate_action_adjusted_reference()
        );
        assert_eq!(
            finance_market_data_volatility_surface_interpolated_reference_sample(),
            finance_market_data_volatility_surface_interpolated_reference()
        );
        assert_eq!(
            finance_market_data_factor_definition_find("value_book_to_price"),
            finance_market_data_factor_definition("value_book_to_price")
        );
        assert_eq!(
            finance_market_data_factor_exposure_find("liquidity_turnover_21d"),
            finance_market_data_factor_exposure("liquidity_turnover_21d")
        );
        assert_eq!(
            finance_market_data_exposure_report_sample(),
            finance_market_data_exposure_report()
        );
        assert_eq!(
            finance_market_data_factor_exposure_report_summary(),
            finance_market_data_exposure_report_summary()
        );
    }

    #[test]
    fn test_market_data_missing_value_repair_sample() {
        let policies = finance_market_data_missing_value_repair_policies();
        let sample = finance_market_data_permissioned_tick_feature_sample();
        let result = finance_market_data_missing_value_repair_sample();

        assert_eq!(policies.len(), 4);
        assert_eq!(sample.len(), 9);
        assert_eq!(result.summary.missing_before_count, 13);
        assert_eq!(result.summary.repaired_count, 13);
        assert_eq!(result.summary.unresolved_count, 0);
        assert_eq!(result.summary.forward_fill_count, 5);
        assert_eq!(result.summary.backward_fill_count, 4);
        assert_eq!(result.summary.baseline_fill_count, 4);
        assert_eq!(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_MISSING_VALUE_REPAIR_READY"
        );
        assert!((result.repaired_rows[0].last_price.unwrap() - 101.24).abs() < 1.0e-12);
        assert!((result.repaired_rows[1].spread_bps.unwrap() - 7.2).abs() < 1.0e-12);
        assert!((result.repaired_rows[8].last_price.unwrap() - 101.436).abs() < 1.0e-12);
        assert!(
            (result.repaired_rows[8].volume_ratio_5m.unwrap() - 1.0316666666666667).abs() < 1.0e-12
        );
    }

    #[test]
    fn test_market_data_outlier_clipping_sample() {
        let policies = finance_market_data_outlier_clipping_policies();
        let input = finance_market_data_outlier_clipping_input_sample();
        let result = finance_market_data_outlier_clipping_sample();

        assert_eq!(policies.len(), 4);
        assert_eq!(input.len(), 9);
        assert_eq!(result.summary.field_count, 36);
        assert_eq!(result.summary.clipped_count, 4);
        assert_eq!(result.summary.lower_clipped_count, 1);
        assert_eq!(result.summary.upper_clipped_count, 3);
        assert_eq!(result.summary.unchanged_count, 32);
        assert_eq!(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_OUTLIER_CLIPPING_READY"
        );
        assert!(result.clipped_rows[4].last_price.unwrap() < input[4].last_price.unwrap());
        assert!(result.clipped_rows[5].spread_bps.unwrap() < input[5].spread_bps.unwrap());
        assert!(
            result.clipped_rows[6].volume_ratio_5m.unwrap() < input[6].volume_ratio_5m.unwrap()
        );
        assert!(
            result.clipped_rows[8].microprice_bias.unwrap() > input[8].microprice_bias.unwrap()
        );
        assert_eq!(result.clipped_rows[2], input[2]);
    }

    #[test]
    fn test_market_data_corporate_action_benchmark_sample() {
        let events = finance_market_data_corporate_action_events();
        let split =
            finance_market_data_corporate_action_event("event_split_600000sh_20260318").unwrap();
        let raw_rows = finance_market_data_corporate_action_price_sample();
        let reference = finance_market_data_corporate_action_adjusted_reference();
        let result = finance_market_data_corporate_action_adjusted_sample();

        assert_eq!(events.len(), 2);
        assert_eq!(split.action_type, "split");
        assert_eq!(raw_rows.len(), 6);
        assert_eq!(reference.len(), 6);
        assert_eq!(result.summary.event_count, 2);
        assert_eq!(result.summary.split_event_count, 1);
        assert_eq!(result.summary.cash_dividend_event_count, 1);
        assert_eq!(result.summary.rows_with_adjustments, 4);
        assert_eq!(result.summary.max_applied_event_count, 2);
        assert_eq!(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_CORPORATE_ACTION_BENCHMARK_READY"
        );
        assert!((result.adjusted_rows[0].adjusted_close_price - 12.33375).abs() < 1.0e-12);
        assert!((result.adjusted_rows[1].adjusted_volume - 2360000.0).abs() < 1.0e-6);
        assert!((result.adjusted_rows[2].cumulative_price_factor - 0.975).abs() < 1.0e-12);
        assert_eq!(result.adjusted_rows[5].applied_event_count, 0);
        assert_eq!(result.adjusted_rows, reference.to_vec());
    }

    #[test]
    fn test_market_data_volatility_surface_benchmark_sample() {
        let nodes = finance_market_data_volatility_surface_nodes();
        let queries = finance_market_data_volatility_surface_query_sample();
        let reference = finance_market_data_volatility_surface_interpolated_reference();
        let result = finance_market_data_volatility_surface_interpolation_sample();

        assert_eq!(nodes.len(), 9);
        assert_eq!(queries.len(), 5);
        assert_eq!(reference.len(), 5);
        assert_eq!(result.summary.node_count, 9);
        assert_eq!(result.summary.query_count, 5);
        assert_eq!(result.summary.tenor_bucket_count, 3);
        assert_eq!(result.summary.moneyness_bucket_count, 3);
        assert_eq!(result.summary.exact_match_count, 1);
        assert_eq!(result.summary.linear_tenor_count, 1);
        assert_eq!(result.summary.linear_moneyness_count, 1);
        assert_eq!(result.summary.bilinear_count, 2);
        assert_eq!(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_VOL_SURFACE_BENCHMARK_READY"
        );
        assert!((result.summary.max_abs_error - 0.0).abs() < 1.0e-12);
        assert!((result.summary.max_relative_error - 0.0).abs() < 1.0e-12);
        assert!((result.interpolated_rows[3].interpolated_vol - 0.235).abs() < 1.0e-12);
        assert_eq!(result.interpolated_rows, reference.to_vec());
    }

    #[test]
    fn test_market_data_yield_curve_fitting_bridge_sample() {
        let quotes = finance_market_data_yield_curve_fitting_quotes();
        let queries = finance_market_data_yield_curve_fitting_query_sample();
        let reference = finance_market_data_yield_curve_fitted_reference();
        let result = finance_market_data_yield_curve_fitting_bridge_sample();

        assert_eq!(quotes.len(), 15);
        assert_eq!(queries.len(), 5);
        assert_eq!(reference.len(), 15);
        assert_eq!(result.summary.workflow_count, 3);
        assert_eq!(result.summary.quote_count, 15);
        assert_eq!(result.summary.query_count, 5);
        assert_eq!(result.summary.fitted_row_count, 15);
        assert_eq!(result.summary.exact_match_count, 6);
        assert_eq!(result.summary.interpolated_count, 9);
        assert_eq!(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_YIELD_CURVE_BENCHMARK_READY"
        );
        assert!((result.summary.max_abs_reference_error_bps - 0.0).abs() < 1.0e-12);
        assert!(result.summary.max_cross_workflow_delta_gap_bps <= 0.5);
        assert!((result.fitted_rows[3].fitted_zero_rate_percent - 1.915).abs() < 1.0e-12);
        assert_eq!(result.fitted_rows, reference.to_vec());
    }

    #[test]
    fn test_market_data_monte_carlo_pricing_sample() {
        let ticket = finance_market_data_monte_carlo_pricing_task_ticket();
        let result = finance_market_data_monte_carlo_pricing_sample();
        let rows = finance_market_data_greeks_result_rows();
        let warehouse = finance_market_data_greeks_result_warehouse();

        assert_eq!(ticket.ticket_id, "mc_pricing_cn_a_call_9m_atm_20260320");
        assert_eq!(ticket.workflow_id, "pricing_and_calibration_experiments");
        assert_eq!(ticket.scenario_id, "option_research_us_equity_surface");
        assert_eq!(ticket.curve_query_id, "curve_fit_query_9m");
        assert_eq!(ticket.volatility_query_id, "surface_query_linear_tenor_atm");
        assert_eq!(ticket.simulation_count, 8192);
        assert_eq!(ticket.time_step_count, 48);
        assert!(ticket.antithetic);
        assert_eq!(result.task_ticket, *ticket);
        assert_eq!(result.greek_rows.len(), 5);
        assert_eq!(rows, result.greek_rows);
        assert_eq!(warehouse, result.warehouse);
        assert_eq!(result.warehouse.ticket_id, ticket.ticket_id);
        assert_eq!(result.warehouse.row_count, 5);
        assert_eq!(
            result.summary.diagnostic_code,
            "HALA_FINANCE_MARKET_DATA_MC_PRICING_READY"
        );
        assert!(result.summary.analytic_price_in_confidence_interval);
        assert!(result.summary.price_relative_error <= 0.03);
        assert!(result.summary.max_relative_greek_error <= 0.12);
        assert!(result.summary.confidence_interval_low <= result.summary.analytic_price);
        assert!(result.summary.analytic_price <= result.summary.confidence_interval_high);
        assert_eq!(result.greek_rows[0].greek_id, "delta");
        assert_eq!(result.greek_rows[4].greek_id, "theta");
    }
}
