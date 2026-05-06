"""
HaLa 统计分析模块

提供描述统计、概率分布、假设检验、回归分析、贝叶斯推断、
MCMC采样、时间序列分析、生存分析等完整统计功能。
对标 MATLAB Statistics Toolbox + Econometrics Toolbox。
"""

from hala.stats.descriptive import (
    # 集中趋势
    mean, median, mode, geometric_mean, harmonic_mean, trimmed_mean, winsorized_mean,
    # 离散程度
    var, std, sem, iqr, raw_mad, normalized_mad, mad,
    biweight_midvariance, qn_scale, sn_scale, range_,
    # 分布形状
    skewness, kurtosis,
    # 分位数
    quantile, percentile,
    # 汇总统计
    describe, summary, statistical_summary, robust_metrics,
    distribution_compare, outlier_record, result_package, result_interpretation,
    estimation_test_cache_package,
    result_package_contract,
    capability_commitment_contract,
    foundation_backflow_contract,
    foundation_native_bridge_status,
    external_reference_exit_plan,
    result_package_asset_bundle, workflow_entry_asset_bundle, foundation_asset_bundle,
    foundation_manifest, internal_foundation_manifest,
    foundation_packet, internal_foundation_packet,
    performance_profiles, internal_performance_profiles,
    write_result_package_assets, write_workflow_entry_assets, write_foundation_assets,
    foundation_freeze_ready, template_payloads, internal_template_payloads,
    internal_foundation_asset_bundle, internal_foundation_asset_registry,
    write_internal_foundation_assets,
    workspace_entry, internal_workspace_entry,
    workflow_entry,
    statistical_object_modeling_and_experiment_boundary_workflow,
    data_ingestion_and_cleaning_normalization_workflow,
    model_selection_and_inference_configuration_workflow,
    foundation_stage_checklist, internal_foundation_stage_checklist,
    acceptance_gates, acceptance_gate, acceptance_cases, acceptance_case,
    acceptance_suite_definition,
    internal_acceptance_gates, internal_acceptance_cases,
    internal_acceptance_suite_definition,
    formal_objects, formal_object, workflow_contracts, workflow_contract, template_assets, template_asset,
    internal_template_assets, stage_deliverables, stage_deliverable,
    internal_stage_deliverables, bridge_plans, bridge_plan,
    capability_commitments, capability_commitment,
    shared_foundation_reuse_points, foundation_backflow_targets,
    public_sample_packages, public_sample_package, internal_sample_packages, sample_case_assets,
    internal_sample_case_assets,
    acceptance_suite, internal_acceptance_suite,
)
from hala.stats._foundation import (
    HALA_STATS_ACCEPTANCE_PACKET,
    HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
    HALA_STATS_BACKFLOW_CONTRACT_PACKET,
    HALA_STATS_CACHE_PACKAGE_PACKET,
    HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH,
    HALA_STATS_CAPABILITY_COMMITMENT_PACKET,
    HALA_STATS_FOUNDATION_PACKET,
    HALA_STATS_FORMAL_OBJECT_PACKET,
    HALA_STATS_INTERPRETATION_PACKET,
    HALA_STATS_INTERNAL_SAMPLE_PACKAGE_PACKET,
    HALA_STATS_WORKFLOW_ENTRY_PACKET,
    HALA_STATS_OBJECT_SCHEMA_VERSION,
    HALA_STATS_OBJECT_SEMANTIC_VERSION,
    HALA_STATS_OBJECT_VERSION_TAG,
    HALA_STATS_RESULT_PACKAGE_PACKET,
    HALA_STATS_SAMPLE_PACKAGE_PACKET,
    HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
    HALA_STATS_STAGE_CHECKLIST_PACKET,
    DistributionCompareCard,
    OutlierSample,
    OutlierSampleRecord,
    RobustMetricsTable,
    StatisticalSummaryObject,
    StatsAcceptanceCase,
    StatsAcceptanceGate,
    StatsAcceptanceReport,
    StatsAcceptanceSuite,
    StatsAcceptanceThresholds,
    StatsBridgePlan,
    StatsCapabilityCommitment,
    StatsCommitmentLevel,
    StatsEstimationTestCachePackage,
    StatsFormalObject,
    StatsFoundationPacket,
    StatsFoundationStageChecklist,
    StatsGateDimension,
    StatsInternalSamplePackage,
    StatsPublicSamplePackage,
    StatsResultInterpretation,
    StatsResultObjectPackage,
    StatsSharedFoundationReusePoint,
    StatsStageDeliverable,
    StatsStage,
    StatsTemplateAsset,
    StatsWorkspaceEntry,
    StatsWorkflowEntry,
    StatsWorkflowContract,
    hala_stats_acceptance_case,
    hala_stats_acceptance_cases,
    hala_stats_acceptance_gate,
    hala_stats_acceptance_gates,
    hala_stats_acceptance_suite,
    hala_stats_acceptance_suite_definition,
    hala_stats_bridge_plan,
    hala_stats_bridge_plans,
    hala_stats_capability_commitment,
    hala_stats_capability_commitment_contract,
    hala_stats_capability_commitments,
    hala_stats_distribution_compare_card,
    hala_stats_external_reference_exit_plan,
    hala_stats_estimation_test_cache_package,
    hala_stats_foundation_backflow_contract,
    hala_stats_foundation_backflow_targets,
    hala_stats_foundation_freeze_ready,
    hala_stats_foundation_native_bridge_status,
    hala_stats_foundation_stage_checklist,
    hala_stats_frozen_asset_bundle,
    hala_stats_formal_object,
    hala_stats_formal_objects,
    hala_stats_foundation_manifest,
    hala_stats_foundation_packet,
    hala_stats_internal_foundation_manifest,
    hala_stats_internal_foundation_packet,
    hala_stats_internal_foundation_stage_checklist,
    hala_stats_internal_frozen_asset_bundle,
    hala_stats_internal_frozen_asset_registry,
    hala_stats_internal_sample_packages,
    hala_stats_outlier_sample_record,
    hala_stats_performance_profiles,
    hala_stats_public_sample_package,
    hala_stats_public_sample_packages,
    hala_stats_result_object_asset_bundle,
    hala_stats_workflow_entry_asset_bundle,
    hala_stats_result_object_package_contract,
    hala_stats_result_object_package,
    hala_stats_result_interpretation,
    hala_stats_robust_metrics_table,
    hala_stats_sample_case_assets,
    hala_stats_shared_foundation_reuse_points,
    hala_stats_stage_deliverable,
    hala_stats_stage_deliverables,
    hala_stats_statistical_summary,
    hala_stats_template_asset,
    hala_stats_template_assets,
    hala_stats_template_payloads,
    hala_stats_write_frozen_assets,
    hala_stats_write_internal_frozen_assets,
    hala_stats_write_result_object_assets,
    hala_stats_write_workflow_entry_assets,
    hala_stats_workflow_entry,
    hala_stats_statistical_object_modeling_and_experiment_boundary_workflow,
    hala_stats_data_ingestion_and_cleaning_normalization_workflow,
    hala_stats_model_selection_and_inference_configuration_workflow,
    hala_stats_workspace_entry,
    hala_stats_workflow_contract,
    hala_stats_workflow_contracts,
)
from hala.stats.distributions import (
    # 连续分布
    norm, uniform, expon, gamma, beta,
    t, f, chi2,
    lognorm, weibull, pareto,
    cauchy, laplace, triang, rayleigh,
    logistic, gumbel_r, invgamma, invgauss,
    # 离散分布
    binom, poisson, geom, nbinom,
    hypergeom, bernoulli, randint, zipf,
    # 分布操作
    pdf, cdf, ppf, rvs,
)
from hala.stats.hypothesis import (
    # t 检验
    ttest_1samp, ttest_ind, ttest_rel,
    # 方差分析
    f_oneway, f_twoway, anova,
    # 非参数检验
    mannwhitneyu, wilcoxon, kruskal,
    # 正态性检验
    shapiro, normaltest, kstest,
    # 相关性检验
    pearsonr, spearmanr, kendalltau,
    # 卡方检验
    chisquare, chi2_contingency,
)
from hala.stats.regression import (
    # 线性回归
    linregress, ols, wls, gls,
    # 多项式回归
    polyfit, polyval,
    # 非线性回归
    curve_fit,
    # 逻辑回归
    logistic_regression,
)
from hala.stats.estimation import (
    BootstrapResult,
    ConfidenceInterval,
    EstimateResult,
    JackknifeResult,
    bootstrap,
    bootstrap_mean,
    bootstrap_median,
    bootstrap_var,
    ci_bootstrap,
    ci_mean,
    ci_mean_diff,
    ci_proportion,
    ci_variance,
    ci_wald,
    fit_distribution,
    jackknife,
    jackknife_mean,
    jackknife_var,
    kde as _estimation_kde,
    lmom_fit,
    lmoments,
    mle_bernoulli,
    mle_beta,
    mle_exponential,
    mle_fit,
    mle_gamma,
    mle_laplace,
    mle_lognormal,
    mle_normal,
    mle_cauchy,
    mle_pareto,
    mle_poisson,
    mle_uniform,
    mle_weibull,
    mom_fit,
    scott_bandwidth,
    silverman_bandwidth,
)
from hala.stats.multivariate import (
    # 协方差与相关
    cov, corrcoef, corr_matrix,
    # 主成分分析
    pca,
    # 因子分析
    factor_analysis,
    # 聚类分析
    kmeans, hierarchical, silhouette_score,
)
from hala.stats.bayesian import (
    # 共轭先验模型
    BetaBinomial, GammaPoisson, NormalNormal,
    NormalInverseGamma, DirichletMultinomial,
    # 贝叶斯因子
    bayes_factor, bayes_factor_normal_test,
    # 贝叶斯回归
    BayesianLinearRegression, BayesianRidge,
    # 模型选择
    dic, waic, loo_cv,
    # 先验分布
    NormalPrior, HalfNormalPrior, UniformPrior,
    ExponentialPrior, CauchyPrior, HalfCauchyPrior,
)
from hala.stats.mcmc import (
    # Metropolis-Hastings
    metropolis_hastings, adaptive_metropolis,
    # Gibbs
    gibbs_sampler, block_gibbs_sampler,
    # HMC 和 NUTS
    hmc, nuts,
    # 切片采样
    slice_sampler,
    # 诊断
    gelman_rubin, effective_sample_size, autocorrelation,
    geweke_test, mcmc_diagnostics,
    # 并行
    parallel_chains, combine_chains,
)
from hala.stats.timeseries import (
    # 基础操作
    difference, integrate, acf, pacf, ccf,
    # ARIMA 模型
    ARIMA, SARIMA, auto_arima,
    # 状态空间模型
    StateSpaceModel, local_level_model, local_linear_trend_model,
    # 统计检验
    adf_test, kpss_test, ljung_box_test, durbin_watson_test,
    # 便捷函数
    fit_arima, forecast_arima, kalman_filter,
    decompose, exponential_smoothing,
)
from hala.stats.arima import (
    # 高级时间序列模型
    ETS,
    VAR, VARResult,
    VECM, VECMResult,
    granger_causality, GrangerResult,
    IRFResult, FEVDResult,
    ForecastResult,
    adf_test as adf_test_extended,
)
from hala.stats.copula import (
    GaussianCopula, ClaytonCopula, GumbelCopula, FrankCopula,
    TCopula, pseudo_obs, copula_select, copula_gof,
    CopulaFitResult, GoFResult,
)
from hala.stats.mixture import (
    GaussianMixture, BernoulliMixture,
    select_n_components, kmeans_init,
)
from hala.stats.survival import (
    # Kaplan-Meier
    kaplan_meier, nelson_aalen,
    median_survival_time, restricted_mean_survival,
    # 生存曲线比较
    log_rank_test, gehan_wilcoxon_test, peto_peto_test,
    # Cox 模型
    CoxPH,
    schoenfeld_residuals, martingale_residuals, cox_snell_residuals,
    test_proportional_hazards,
    # 参数模型
    ExponentialModel, WeibullModel, LogNormalModel, LogLogisticModel,
    # 便捷函数
    fit_survival, compare_survival, fit_parametric,
)

__all__ = [
    # 描述统计
    "mean", "median", "mode", "geometric_mean", "harmonic_mean", "trimmed_mean",
    "winsorized_mean",
    "var", "std", "sem", "iqr", "raw_mad", "normalized_mad", "mad",
    "biweight_midvariance", "qn_scale", "sn_scale", "range_",
    "skewness", "kurtosis",
    "quantile", "percentile",
    "describe", "summary", "statistical_summary", "robust_metrics",
    "distribution_compare", "outlier_record", "result_package",
    "estimation_test_cache_package",
    "result_package_contract",
    "capability_commitment_contract",
    "foundation_backflow_contract",
    "foundation_native_bridge_status",
    "external_reference_exit_plan",
    "result_interpretation",
    "result_package_asset_bundle", "workflow_entry_asset_bundle", "foundation_asset_bundle",
    "foundation_manifest", "internal_foundation_manifest",
    "foundation_packet", "internal_foundation_packet",
    "performance_profiles", "internal_performance_profiles",
    "write_result_package_assets", "write_workflow_entry_assets", "write_foundation_assets",
    "foundation_freeze_ready", "template_payloads", "internal_template_payloads",
    "internal_foundation_asset_bundle", "internal_foundation_asset_registry",
    "write_internal_foundation_assets",
    "workspace_entry", "internal_workspace_entry",
    "foundation_stage_checklist", "internal_foundation_stage_checklist",
    "acceptance_gates", "acceptance_gate", "acceptance_cases", "acceptance_case",
    "acceptance_suite_definition",
    "internal_acceptance_gates", "internal_acceptance_cases",
    "internal_acceptance_suite_definition",
    "formal_objects", "formal_object", "workflow_contracts", "workflow_contract", "template_assets",
    "template_asset", "internal_template_assets", "stage_deliverables",
    "stage_deliverable", "internal_stage_deliverables", "bridge_plans", "bridge_plan",
    "capability_commitments", "capability_commitment",
    "shared_foundation_reuse_points", "foundation_backflow_targets",
    "public_sample_packages", "public_sample_package", "internal_sample_packages",
    "sample_case_assets",
    "internal_sample_case_assets",
    "acceptance_suite", "internal_acceptance_suite",
    "workflow_entry",
    "workflow_entry_asset_bundle",
    "statistical_object_modeling_and_experiment_boundary_workflow",
    "data_ingestion_and_cleaning_normalization_workflow",
    "model_selection_and_inference_configuration_workflow",
    "HALA_STATS_ACCEPTANCE_PACKET",
    "HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH",
    "HALA_STATS_BACKFLOW_CONTRACT_PACKET",
    "HALA_STATS_CACHE_PACKAGE_PACKET",
    "HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH",
    "HALA_STATS_CAPABILITY_COMMITMENT_PACKET",
    "HALA_STATS_FOUNDATION_PACKET",
    "HALA_STATS_FORMAL_OBJECT_PACKET",
    "HALA_STATS_INTERPRETATION_PACKET",
    "HALA_STATS_WORKFLOW_ENTRY_PACKET",
    "HALA_STATS_STAGE_CHECKLIST_ASSET_PATH",
    "HALA_STATS_STAGE_CHECKLIST_PACKET",
    "StatisticalSummaryObject",
    "RobustMetricsTable",
    "DistributionCompareCard",
    "OutlierSample",
    "OutlierSampleRecord",
    "StatsFormalObject",
    "StatsWorkflowContract",
    "StatsAcceptanceGate",
    "StatsAcceptanceCase",
    "StatsAcceptanceSuite",
    "StatsTemplateAsset",
    "StatsStageDeliverable",
    "StatsBridgePlan",
    "StatsCapabilityCommitment",
    "StatsFoundationPacket",
    "StatsFoundationStageChecklist",
    "StatsEstimationTestCachePackage",
    "StatsInternalSamplePackage",
    "StatsResultInterpretation",
    "StatsResultObjectPackage",
    "StatsPublicSamplePackage",
    "StatsSharedFoundationReusePoint",
    "StatsCommitmentLevel",
    "StatsGateDimension",
    "StatsStage",
    "StatsWorkspaceEntry",
    "StatsWorkflowEntry",
    "StatsAcceptanceThresholds",
    "StatsAcceptanceReport",
    "HALA_STATS_INTERNAL_SAMPLE_PACKAGE_PACKET",
    "HALA_STATS_OBJECT_SCHEMA_VERSION",
    "HALA_STATS_OBJECT_SEMANTIC_VERSION",
    "HALA_STATS_OBJECT_VERSION_TAG",
    "HALA_STATS_RESULT_PACKAGE_PACKET",
    "HALA_STATS_SAMPLE_PACKAGE_PACKET",
    "hala_stats_foundation_manifest",
    "hala_stats_formal_object",
    "hala_stats_formal_objects",
    "hala_stats_workflow_contract",
    "hala_stats_workflow_contracts",
    "result_package",
    "result_interpretation",
    "estimation_test_cache_package",
    "result_package_asset_bundle",
    "workflow_entry_asset_bundle",
    "write_result_package_assets",
    "write_workflow_entry_assets",
    "hala_stats_acceptance_gate",
    "hala_stats_acceptance_gates",
    "hala_stats_acceptance_case",
    "hala_stats_acceptance_cases",
    "hala_stats_acceptance_suite_definition",
    "hala_stats_template_assets",
    "hala_stats_stage_deliverables",
    "hala_stats_bridge_plan",
    "hala_stats_bridge_plans",
    "hala_stats_capability_commitment",
    "hala_stats_capability_commitment_contract",
    "hala_stats_capability_commitments",
    "hala_stats_external_reference_exit_plan",
    "hala_stats_foundation_backflow_contract",
    "hala_stats_foundation_backflow_targets",
    "hala_stats_foundation_freeze_ready",
    "hala_stats_internal_foundation_manifest",
    "hala_stats_internal_foundation_packet",
    "hala_stats_internal_foundation_stage_checklist",
    "hala_stats_internal_frozen_asset_bundle",
    "hala_stats_internal_frozen_asset_registry",
    "hala_stats_foundation_native_bridge_status",
    "hala_stats_foundation_stage_checklist",
    "hala_stats_frozen_asset_bundle",
    "hala_stats_foundation_packet",
    "hala_stats_performance_profiles",
    "hala_stats_internal_sample_packages",
    "hala_stats_result_object_asset_bundle",
    "hala_stats_workflow_entry_asset_bundle",
    "hala_stats_result_object_package_contract",
    "hala_stats_result_interpretation",
    "hala_stats_sample_case_assets",
    "hala_stats_shared_foundation_reuse_points",
    "hala_stats_stage_deliverable",
    "hala_stats_write_frozen_assets",
    "hala_stats_write_internal_frozen_assets",
    "hala_stats_write_result_object_assets",
    "hala_stats_write_workflow_entry_assets",
    "hala_stats_workflow_entry",
    "hala_stats_statistical_object_modeling_and_experiment_boundary_workflow",
    "hala_stats_data_ingestion_and_cleaning_normalization_workflow",
    "hala_stats_model_selection_and_inference_configuration_workflow",
    "hala_stats_workspace_entry",
    "hala_stats_statistical_summary",
    "hala_stats_robust_metrics_table",
    "hala_stats_distribution_compare_card",
    "hala_stats_outlier_sample_record",
    "hala_stats_estimation_test_cache_package",
    "hala_stats_result_object_package",
    "hala_stats_public_sample_package",
    "hala_stats_public_sample_packages",
    "hala_stats_acceptance_suite",
    "hala_stats_template_asset",
    "hala_stats_template_payloads",

    # 概率分布
    "norm", "uniform", "expon", "gamma", "beta",
    "t", "f", "chi2",
    "lognorm", "weibull", "pareto",
    "cauchy", "laplace", "triang", "rayleigh",
    "logistic", "gumbel_r", "invgamma", "invgauss",
    "binom", "poisson", "geom", "nbinom",
    "hypergeom", "bernoulli", "randint", "zipf",
    "pdf", "cdf", "ppf", "rvs",

    # 假设检验
    "ttest_1samp", "ttest_ind", "ttest_rel",
    "f_oneway", "f_twoway", "anova",
    "mannwhitneyu", "wilcoxon", "kruskal",
    "shapiro", "normaltest", "kstest",
    "pearsonr", "spearmanr", "kendalltau",
    "chisquare", "chi2_contingency",

    # 回归分析
    "linregress", "ols", "wls", "gls",
    "polyfit", "polyval",
    "curve_fit",
    "logistic_regression",
    "kde",
    "EstimateResult", "ConfidenceInterval",
    "BootstrapResult", "JackknifeResult",
    "fit_distribution",
    "mle_fit",
    "mle_normal", "mle_exponential", "mle_poisson",
    "mle_bernoulli", "mle_uniform", "mle_gamma",
    "mle_weibull", "mle_lognormal", "mle_beta",
    "mle_laplace", "mle_cauchy", "mle_pareto",
    "mom_fit", "lmom_fit", "lmoments",
    "ci_wald", "ci_mean", "ci_variance",
    "ci_mean_diff", "ci_proportion", "ci_bootstrap",
    "bootstrap", "bootstrap_mean", "bootstrap_median",
    "bootstrap_var", "jackknife", "jackknife_mean",
    "jackknife_var", "silverman_bandwidth", "scott_bandwidth",

    # 多元统计
    "cov", "corrcoef", "corr_matrix",
    "pca",
    "factor_analysis",
    "kmeans", "hierarchical", "silhouette_score",

    # 贝叶斯推断
    "BetaBinomial", "GammaPoisson", "NormalNormal",
    "NormalInverseGamma", "DirichletMultinomial",
    "bayes_factor", "bayes_factor_normal_test",
    "BayesianLinearRegression", "BayesianRidge",
    "dic", "waic", "loo_cv",
    "NormalPrior", "HalfNormalPrior", "UniformPrior",
    "ExponentialPrior", "CauchyPrior", "HalfCauchyPrior",

    # MCMC 采样
    "metropolis_hastings", "adaptive_metropolis",
    "gibbs_sampler", "block_gibbs_sampler",
    "hmc", "nuts",
    "slice_sampler",
    "gelman_rubin", "effective_sample_size", "autocorrelation",
    "geweke_test", "mcmc_diagnostics",
    "parallel_chains", "combine_chains",

    # 时间序列
    "difference", "integrate", "acf", "pacf", "ccf",
    "ARIMA", "SARIMA", "auto_arima",
    "StateSpaceModel", "local_level_model", "local_linear_trend_model",
    "adf_test", "kpss_test", "ljung_box_test", "durbin_watson_test",
    "fit_arima", "forecast_arima", "kalman_filter",
    "decompose", "exponential_smoothing",

    # 生存分析
    "kaplan_meier", "nelson_aalen",

    # 高级时间序列
    "ETS",
    "VAR", "VARResult",
    "VECM", "VECMResult",
    "granger_causality", "GrangerResult",
    "IRFResult", "FEVDResult",
    "ForecastResult",

    # 生存分析（续）
    "median_survival_time", "restricted_mean_survival",
    "log_rank_test", "gehan_wilcoxon_test", "peto_peto_test",
    "CoxPH",
    "schoenfeld_residuals", "martingale_residuals", "cox_snell_residuals",
    "test_proportional_hazards",
    "ExponentialModel", "WeibullModel", "LogNormalModel", "LogLogisticModel",
    "fit_survival", "compare_survival", "fit_parametric",

    # Copula
    "GaussianCopula", "ClaytonCopula", "GumbelCopula", "FrankCopula",
    "TCopula", "pseudo_obs", "copula_select", "copula_gof",
    "CopulaFitResult", "GoFResult",

    # 混合模型
    "GaussianMixture", "BernoulliMixture",
    "select_n_components", "kmeans_init",
]

# ==================== C-accelerated forwarding ====================
# Thin ctypes wrappers that call into libhala for hot-path stats ops.
# Every wrapper falls back to the original Python implementation on
# any failure (missing symbol, shape mismatch, etc.).

_SHARED_C_HOT_PATH_EXPORTS = frozenset({
    "kde",
    "linregress",
    "ols",
    "ttest_1samp",
    "ttest_ind",
})

_SHARED_C_HOT_PATH_METHODS = {
    "norm": frozenset({"cdf", "pdf", "ppf"}),
}

_PYTHON_ONLY_PUBLIC_EXPORTS = frozenset({
    "HALA_STATS_ACCEPTANCE_PACKET",
    "HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH",
    "HALA_STATS_BACKFLOW_CONTRACT_PACKET",
    "HALA_STATS_CACHE_PACKAGE_PACKET",
    "HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH",
    "HALA_STATS_CAPABILITY_COMMITMENT_PACKET",
    "BernoulliMixture",
    "ClaytonCopula",
    "DistributionCompareCard",
    "GaussianCopula",
    "GaussianMixture",
    "HALA_STATS_FOUNDATION_PACKET",
    "HALA_STATS_FORMAL_OBJECT_PACKET",
    "HALA_STATS_INTERPRETATION_PACKET",
    "HALA_STATS_INTERNAL_SAMPLE_PACKAGE_PACKET",
    "HALA_STATS_WORKFLOW_ENTRY_PACKET",
    "HALA_STATS_OBJECT_SCHEMA_VERSION",
    "HALA_STATS_OBJECT_SEMANTIC_VERSION",
    "HALA_STATS_OBJECT_VERSION_TAG",
    "HALA_STATS_RESULT_PACKAGE_PACKET",
    "HALA_STATS_SAMPLE_PACKAGE_PACKET",
    "HALA_STATS_STAGE_CHECKLIST_ASSET_PATH",
    "HALA_STATS_STAGE_CHECKLIST_PACKET",
    "OutlierSample",
    "OutlierSampleRecord",
    "RobustMetricsTable",
    "StatisticalSummaryObject",
    "StatsAcceptanceCase",
    "StatsAcceptanceGate",
    "StatsAcceptanceReport",
    "StatsAcceptanceSuite",
    "StatsAcceptanceThresholds",
    "StatsBridgePlan",
    "StatsCapabilityCommitment",
    "StatsCommitmentLevel",
    "StatsEstimationTestCachePackage",
    "StatsFormalObject",
    "StatsFoundationPacket",
    "StatsFoundationStageChecklist",
    "StatsGateDimension",
    "StatsInternalSamplePackage",
    "StatsPublicSamplePackage",
    "StatsResultInterpretation",
    "StatsResultObjectPackage",
    "StatsSharedFoundationReusePoint",
    "StatsStageDeliverable",
    "StatsStage",
    "StatsTemplateAsset",
    "StatsWorkspaceEntry",
    "StatsWorkflowEntry",
    "StatsWorkflowContract",
    "copula_select",
    "corrcoef",
    "cov",
    "hala_stats_acceptance_case",
    "hala_stats_acceptance_cases",
    "hala_stats_acceptance_gate",
    "hala_stats_acceptance_gates",
    "hala_stats_acceptance_suite",
    "hala_stats_acceptance_suite_definition",
    "hala_stats_bridge_plan",
    "hala_stats_bridge_plans",
    "hala_stats_capability_commitment",
    "hala_stats_capability_commitment_contract",
    "hala_stats_capability_commitments",
    "hala_stats_distribution_compare_card",
    "hala_stats_external_reference_exit_plan",
    "hala_stats_estimation_test_cache_package",
    "hala_stats_foundation_backflow_contract",
    "hala_stats_foundation_backflow_targets",
    "hala_stats_foundation_freeze_ready",
    "hala_stats_foundation_native_bridge_status",
    "hala_stats_foundation_stage_checklist",
    "hala_stats_frozen_asset_bundle",
    "hala_stats_formal_object",
    "hala_stats_formal_objects",
    "hala_stats_foundation_manifest",
    "hala_stats_foundation_packet",
    "hala_stats_internal_foundation_manifest",
    "hala_stats_internal_foundation_packet",
    "hala_stats_internal_foundation_stage_checklist",
    "hala_stats_internal_frozen_asset_bundle",
    "hala_stats_internal_frozen_asset_registry",
    "hala_stats_internal_sample_packages",
    "hala_stats_performance_profiles",
    "hala_stats_public_sample_package",
    "hala_stats_public_sample_packages",
    "hala_stats_result_object_asset_bundle",
    "hala_stats_workflow_entry_asset_bundle",
    "hala_stats_result_object_package_contract",
    "hala_stats_result_object_package",
    "hala_stats_result_interpretation",
    "hala_stats_robust_metrics_table",
    "hala_stats_sample_case_assets",
    "hala_stats_shared_foundation_reuse_points",
    "hala_stats_stage_deliverable",
    "hala_stats_stage_deliverables",
    "hala_stats_template_asset",
    "hala_stats_template_assets",
    "hala_stats_template_payloads",
    "hala_stats_write_frozen_assets",
    "hala_stats_write_internal_frozen_assets",
    "hala_stats_write_result_object_assets",
    "hala_stats_write_workflow_entry_assets",
    "hala_stats_workflow_entry",
    "hala_stats_statistical_object_modeling_and_experiment_boundary_workflow",
    "hala_stats_data_ingestion_and_cleaning_normalization_workflow",
    "hala_stats_model_selection_and_inference_configuration_workflow",
    "hala_stats_workspace_entry",
    "hala_stats_workflow_contract",
    "hala_stats_workflow_contracts",
    "foundation_stage_checklist",
    "acceptance_suite",
    "result_interpretation",
    "result_package",
    "estimation_test_cache_package",
    "result_package_contract",
    "capability_commitment_contract",
    "foundation_backflow_contract",
    "foundation_native_bridge_status",
    "external_reference_exit_plan",
    "result_package_asset_bundle",
    "workflow_entry_asset_bundle",
    "foundation_asset_bundle",
    "foundation_manifest",
    "internal_foundation_manifest",
    "performance_profiles",
    "internal_performance_profiles",
    "workspace_entry",
    "internal_workspace_entry",
    "workflow_entry",
    "statistical_object_modeling_and_experiment_boundary_workflow",
    "data_ingestion_and_cleaning_normalization_workflow",
    "model_selection_and_inference_configuration_workflow",
    "write_result_package_assets",
    "write_workflow_entry_assets",
    "write_foundation_assets",
    "foundation_freeze_ready",
    "template_payloads",
    "internal_template_payloads",
    "internal_foundation_asset_bundle",
    "internal_foundation_asset_registry",
    "write_internal_foundation_assets",
    "internal_foundation_packet",
    "formal_objects",
    "formal_object",
    "workflow_contracts",
    "workflow_contract",
    "acceptance_gates",
    "acceptance_gate",
    "acceptance_cases",
    "acceptance_case",
    "acceptance_suite_definition",
    "internal_acceptance_gates",
    "internal_acceptance_cases",
    "internal_acceptance_suite_definition",
    "template_assets",
    "template_asset",
    "internal_template_assets",
    "stage_deliverables",
    "stage_deliverable",
    "internal_stage_deliverables",
    "bridge_plans",
    "bridge_plan",
    "capability_commitments",
    "capability_commitment",
    "shared_foundation_reuse_points",
    "foundation_backflow_targets",
    "public_sample_packages",
    "public_sample_package",
    "internal_sample_packages",
    "sample_case_assets",
    "internal_sample_case_assets",
    "internal_foundation_stage_checklist",
    "internal_acceptance_suite",
    "raw_mad",
    "normalized_mad",
    "winsorized_mean",
    "biweight_midvariance",
    "qn_scale",
    "sn_scale",
    "statistical_summary",
    "robust_metrics",
    "distribution_compare",
    "outlier_record",
    "EstimateResult",
    "ConfidenceInterval",
    "BootstrapResult",
    "JackknifeResult",
    "fit_distribution",
    "mle_fit",
    "mle_normal",
    "mle_exponential",
    "mle_poisson",
    "mle_bernoulli",
    "mle_uniform",
    "mle_gamma",
    "mle_weibull",
    "mle_lognormal",
    "mle_beta",
    "mle_laplace",
    "mle_cauchy",
    "mle_pareto",
    "mom_fit",
    "lmom_fit",
    "lmoments",
    "ci_wald",
    "ci_mean",
    "ci_variance",
    "ci_mean_diff",
    "ci_proportion",
    "ci_bootstrap",
    "bootstrap",
    "bootstrap_mean",
    "bootstrap_median",
    "bootstrap_var",
    "jackknife",
    "jackknife_mean",
    "jackknife_var",
    "silverman_bandwidth",
    "scott_bandwidth",
    "select_n_components",
})


def _stats_native_active():
    try:
        from hala.backends._clib import get_lib
    except ImportError:
        return False
    return get_lib() is not None


def _stats_public_contract():
    native_active = _stats_native_active()
    foundation_bridge_status = foundation_native_bridge_status()
    return {
        "native_loader_available": native_active,
        "stable_public_exports": tuple(sorted(__all__)),
        "shared_c_hot_path_exports": tuple(sorted(_SHARED_C_HOT_PATH_EXPORTS)),
        "shared_c_hot_path_methods": {
            key: tuple(sorted(value))
            for key, value in _SHARED_C_HOT_PATH_METHODS.items()
        },
        "active_native_exports": tuple(
            sorted(_SHARED_C_HOT_PATH_EXPORTS if native_active else ())
        ),
        "foundation_packet": HALA_STATS_FOUNDATION_PACKET,
        "internal_foundation_packet": HALA_STATS_FOUNDATION_PACKET,
        "formal_object_packet": HALA_STATS_FORMAL_OBJECT_PACKET,
        "foundation_packet_export": "foundation_packet",
        "foundation_native_bridge_export": "foundation_native_bridge_status",
        "external_reference_exit_plan_export": "external_reference_exit_plan",
        "foundation_native_bridge_status": foundation_bridge_status,
        "acceptance_suite_entry_export": "acceptance_suite",
        "workspace_entry_export": "workspace_entry",
        "formal_result_package_entry_export": "result_package",
        "result_interpretation_export": "result_interpretation",
        "estimation_test_cache_package_export": "estimation_test_cache_package",
        "formal_result_package_contract_export": "result_package_contract",
        "foundation_capability_commitment_contract_export": (
            "capability_commitment_contract"
        ),
        "foundation_backflow_contract_export": "foundation_backflow_contract",
        "foundation_stage_checklist_export": "foundation_stage_checklist",
        "acceptance_gates_export": "acceptance_gates",
        "acceptance_gate_export": "acceptance_gate",
        "acceptance_cases_export": "acceptance_cases",
        "acceptance_case_export": "acceptance_case",
        "acceptance_suite_definition_export": "acceptance_suite_definition",
        "internal_acceptance_gates_export": "internal_acceptance_gates",
        "internal_acceptance_cases_export": "internal_acceptance_cases",
        "internal_acceptance_suite_definition_export": (
            "internal_acceptance_suite_definition"
        ),
        "formal_objects_export": "formal_objects",
        "formal_object_export": "formal_object",
        "workflow_contracts_export": "workflow_contracts",
        "workflow_contract_export": "workflow_contract",
        "template_assets_export": "template_assets",
        "template_asset_export": "template_asset",
        "stage_deliverables_export": "stage_deliverables",
        "stage_deliverable_export": "stage_deliverable",
        "bridge_plans_export": "bridge_plans",
        "bridge_plan_export": "bridge_plan",
        "capability_commitments_export": "capability_commitments",
        "capability_commitment_export": "capability_commitment",
        "shared_foundation_reuse_points_export": "shared_foundation_reuse_points",
        "foundation_backflow_targets_export": "foundation_backflow_targets",
        "public_sample_packages_export": "public_sample_packages",
        "public_sample_package_export": "public_sample_package",
        "internal_sample_packages_export": "internal_sample_packages",
        "sample_case_assets_export": "sample_case_assets",
        "internal_template_assets_export": "internal_template_assets",
        "internal_stage_deliverables_export": "internal_stage_deliverables",
        "internal_sample_case_assets_export": "internal_sample_case_assets",
        "formal_result_package_asset_bundle_export": (
            "result_package_asset_bundle"
        ),
        "workflow_entry_asset_bundle_export": "workflow_entry_asset_bundle",
        "formal_result_package_asset_writer_export": (
            "write_result_package_assets"
        ),
        "workflow_entry_asset_writer_export": "write_workflow_entry_assets",
        "foundation_asset_bundle_export": "foundation_asset_bundle",
        "foundation_manifest_export": "foundation_manifest",
        "internal_foundation_manifest_export": "internal_foundation_manifest",
        "internal_foundation_packet_export": "internal_foundation_packet",
        "foundation_performance_profiles_export": "performance_profiles",
        "internal_foundation_performance_profiles_export": (
            "internal_performance_profiles"
        ),
        "foundation_asset_writer_export": "write_foundation_assets",
        "foundation_freeze_ready_export": "foundation_freeze_ready",
        "template_payloads_export": "template_payloads",
        "internal_template_payloads_export": "internal_template_payloads",
        "internal_foundation_asset_bundle_export": "internal_foundation_asset_bundle",
        "internal_foundation_asset_registry_export": "internal_foundation_asset_registry",
        "internal_foundation_asset_writer_export": "write_internal_foundation_assets",
        "workflow_entry_export": "workflow_entry",
        "internal_workspace_entry_export": "internal_workspace_entry",
        "internal_foundation_stage_checklist_export": (
            "internal_foundation_stage_checklist"
        ),
        "internal_acceptance_suite_entry_export": "internal_acceptance_suite",
        "formal_object_entry_exports": (
            "statistical_summary",
            "robust_metrics",
            "distribution_compare",
            "outlier_record",
            "result_interpretation",
        ),
        "formal_workflow_entry_exports": (
            "workflow_entry",
            "statistical_object_modeling_and_experiment_boundary_workflow",
            "data_ingestion_and_cleaning_normalization_workflow",
            "model_selection_and_inference_configuration_workflow",
            "workflow_entry_asset_bundle",
            "write_workflow_entry_assets",
        ),
        "frozen_result_object_exports": (
            "StatisticalSummaryObject",
            "RobustMetricsTable",
            "DistributionCompareCard",
            "OutlierSampleRecord",
            "StatsEstimationTestCachePackage",
            "StatsResultInterpretation",
            "StatsWorkflowEntry",
            "statistical_summary",
            "robust_metrics",
            "distribution_compare",
            "outlier_record",
            "result_interpretation",
            "workflow_entry",
            "statistical_object_modeling_and_experiment_boundary_workflow",
            "data_ingestion_and_cleaning_normalization_workflow",
            "model_selection_and_inference_configuration_workflow",
            "StatsResultObjectPackage",
            "StatsWorkspaceEntry",
            "StatsFoundationStageChecklist",
            "StatsFormalObject",
            "StatsWorkflowContract",
            "StatsTemplateAsset",
            "StatsStageDeliverable",
            "StatsBridgePlan",
            "StatsCapabilityCommitment",
            "StatsSharedFoundationReusePoint",
            "StatsPublicSamplePackage",
            "StatsInternalSamplePackage",
            "result_package",
            "estimation_test_cache_package",
            "result_package_contract",
            "capability_commitment_contract",
            "foundation_backflow_contract",
            "foundation_native_bridge_status",
            "external_reference_exit_plan",
            "result_package_asset_bundle",
            "workflow_entry_asset_bundle",
            "foundation_asset_bundle",
            "foundation_manifest",
            "internal_foundation_manifest",
            "foundation_packet",
            "internal_foundation_packet",
            "performance_profiles",
            "internal_performance_profiles",
            "foundation_freeze_ready",
            "template_payloads",
            "internal_template_payloads",
            "internal_foundation_asset_bundle",
            "internal_foundation_asset_registry",
            "workspace_entry",
            "internal_workspace_entry",
            "foundation_stage_checklist",
            "internal_foundation_stage_checklist",
            "acceptance_gates",
            "acceptance_gate",
            "acceptance_cases",
            "acceptance_case",
            "acceptance_suite_definition",
            "internal_acceptance_gates",
            "internal_acceptance_cases",
            "internal_acceptance_suite_definition",
            "formal_objects",
            "formal_object",
            "workflow_contracts",
            "workflow_contract",
            "template_assets",
            "template_asset",
            "internal_template_assets",
            "stage_deliverables",
            "stage_deliverable",
            "internal_stage_deliverables",
            "bridge_plans",
            "bridge_plan",
            "capability_commitments",
            "capability_commitment",
            "shared_foundation_reuse_points",
            "foundation_backflow_targets",
            "public_sample_packages",
            "public_sample_package",
            "internal_sample_packages",
            "sample_case_assets",
            "internal_sample_case_assets",
            "internal_acceptance_suite",
            "hala_stats_foundation_stage_checklist",
            "write_result_package_assets",
            "write_workflow_entry_assets",
            "write_foundation_assets",
            "write_internal_foundation_assets",
        ),
        "python_only_public_exports": tuple(sorted(_PYTHON_ONLY_PUBLIC_EXPORTS)),
    }


def kde(data, eval_points, bandwidth=None):
    """Kernel density estimation with a stable Python fallback."""
    return _estimation_kde(data, eval_points, bandwidth=bandwidth)

def _patch_stats_functions():
    """Install C-accelerated versions of selected stats functions."""
    import numpy as np
    try:
        from hala.backends._clib import get_lib
        from hala.backends._array import as_double_p, as_int_p, out_double, out_int
    except ImportError:
        return

    lib = get_lib()
    if lib is None:
        return

    import ctypes
    import hala.stats.distributions as _dist_mod
    import hala.stats.regression as _reg_mod
    import hala.stats.hypothesis as _hyp_mod

    # ---- norm.pdf (distributions) ----------------------------------
    _norm_pdf_py = _dist_mod.norm.pdf

    @staticmethod
    def _norm_pdf_c(x, loc=0, scale=1):
        try:
            x_arr = np.atleast_1d(np.asarray(x, dtype=np.float64))
            scalar = np.ndim(x) == 0
            out = np.empty_like(x_arr)
            for i in range(x_arr.size):
                out.flat[i] = lib.hala_stats_normal_pdf(
                    float(x_arr.flat[i]), float(loc), float(scale))
            return float(out) if scalar else out
        except Exception:
            return _norm_pdf_py(x, loc=loc, scale=scale)

    _dist_mod.norm.pdf = _norm_pdf_c

    # ---- norm.cdf (distributions) ----------------------------------
    _norm_cdf_py = _dist_mod.norm.cdf

    @staticmethod
    def _norm_cdf_c(x, loc=0, scale=1):
        try:
            x_arr = np.atleast_1d(np.asarray(x, dtype=np.float64))
            scalar = np.ndim(x) == 0
            out = np.empty_like(x_arr)
            for i in range(x_arr.size):
                out.flat[i] = lib.hala_stats_normal_cdf(
                    float(x_arr.flat[i]), float(loc), float(scale))
            return float(out) if scalar else out
        except Exception:
            return _norm_cdf_py(x, loc=loc, scale=scale)

    _dist_mod.norm.cdf = _norm_cdf_c

    # ---- norm.ppf (distributions) ----------------------------------
    _norm_ppf_py = _dist_mod.norm.ppf

    @staticmethod
    def _norm_ppf_c(q, loc=0, scale=1):
        try:
            q_arr = np.atleast_1d(np.asarray(q, dtype=np.float64))
            scalar = np.ndim(q) == 0
            out = np.empty_like(q_arr)
            for i in range(q_arr.size):
                out.flat[i] = lib.hala_stats_normal_quantile(
                    float(q_arr.flat[i]), float(loc), float(scale))
            return float(out) if scalar else out
        except Exception:
            return _norm_ppf_py(q, loc=loc, scale=scale)

    _dist_mod.norm.ppf = _norm_ppf_c

    # ---- linregress (regression) -----------------------------------
    _linregress_py = _reg_mod.linregress
    _RegressionResult = _reg_mod.RegressionResult

    def _linregress_c(x, y):
        try:
            x = np.asarray(x, dtype=np.float64)
            y = np.asarray(y, dtype=np.float64)
            n = len(x)
            x_p, _ = as_double_p(x)
            y_p, _ = as_double_p(y)
            slope_p, slope_arr = out_double(1)
            intercept_p, intercept_arr = out_double(1)
            r2_p, r2_arr = out_double(1)
            lib.hala_stats_linear_regression(x_p, y_p, ctypes.c_int(n),
                                             slope_p, intercept_p, r2_p)
            slope = float(slope_arr[0])
            intercept = float(intercept_arr[0])
            r_squared = float(r2_arr[0])
            y_pred = slope * x + intercept
            residuals = y - y_pred
            ss_xx = np.sum((x - np.mean(x)) ** 2)
            ss_res = np.sum(residuals ** 2)
            se = np.sqrt(ss_res / max(n - 2, 1) / max(ss_xx, 1e-300))
            return _RegressionResult(
                slope=slope, intercept=intercept,
                coefficients=np.array([intercept, slope]),
                r_squared=r_squared, std_err=se,
                pvalue=None, residuals=residuals)
        except Exception:
            return _linregress_py(x, y)

    _reg_mod.linregress = _linregress_c
    globals()['linregress'] = _linregress_c

    # ---- ols / multiple regression (regression) --------------------
    _ols_py = _reg_mod.ols

    def _ols_c(X, y, add_constant=True):
        try:
            X = np.asarray(X, dtype=np.float64)
            y = np.asarray(y, dtype=np.float64)
            if X.ndim == 1:
                X = X.reshape(-1, 1)
            n, p = X.shape
            if add_constant:
                Xa = np.column_stack([np.ones(n), X])
                p_full = p + 1
            else:
                Xa = X
                p_full = p
            src_p, _ = as_double_p(Xa.ravel())
            y_p, _ = as_double_p(y)
            beta_p, beta = out_double(p_full)
            lib.hala_stats_multiple_regression(src_p, y_p, beta_p, n, p_full)
            # Fall through to Python for full OLSResult construction
            # but use C-computed coefficients
            result = _ols_py(X, y, add_constant=add_constant)
            result.coefficients = beta
            return result
        except Exception:
            return _ols_py(X, y, add_constant=add_constant)

    _reg_mod.ols = _ols_c
    globals()['ols'] = _ols_c

    # ---- ttest_1samp (hypothesis) ----------------------------------
    _ttest1_py = _hyp_mod.ttest_1samp
    _TestResult = _hyp_mod.TestResult

    def _ttest1_c(a, popmean, alternative='two-sided'):
        try:
            a = np.asarray(a, dtype=np.float64)
            n = len(a)
            a_p, _ = as_double_p(a)
            t_stat = lib.hala_stats_ttest_1sample(a_p, n, float(popmean))
            # Compute p-value from t statistic using Python fallback
            # (the C function returns the t statistic only)
            result = _ttest1_py(a, popmean, alternative=alternative)
            result.statistic = float(t_stat)
            return result
        except Exception:
            return _ttest1_py(a, popmean, alternative=alternative)

    _hyp_mod.ttest_1samp = _ttest1_c
    globals()['ttest_1samp'] = _ttest1_c

    # ---- ttest_ind (hypothesis) ------------------------------------
    _ttest2_py = _hyp_mod.ttest_ind

    def _ttest2_c(a, b, equal_var=True, alternative='two-sided'):
        try:
            a = np.asarray(a, dtype=np.float64)
            b = np.asarray(b, dtype=np.float64)
            a_p, _ = as_double_p(a)
            b_p, _ = as_double_p(b)
            t_stat = lib.hala_stats_ttest_2sample(a_p, len(a), b_p, len(b))
            result = _ttest2_py(a, b, equal_var=equal_var,
                                alternative=alternative)
            result.statistic = float(t_stat)
            return result
        except Exception:
            return _ttest2_py(a, b, equal_var=equal_var,
                              alternative=alternative)

    _hyp_mod.ttest_ind = _ttest2_c
    globals()['ttest_ind'] = _ttest2_c

    # ---- kde (exposed as hala.stats.kde_c) -------------------------
    _kde_py = globals()['kde']

    def _kde_c(data, eval_points, bandwidth=None):
        """Kernel density estimation via C library.

        Parameters
        ----------
        data : array_like, shape (n,)
        eval_points : array_like, shape (m,)
        bandwidth : float or None (Silverman's rule if None)

        Returns
        -------
        density : ndarray, shape (m,)
        """
        try:
            data = np.asarray(data, dtype=np.float64)
            eval_points = np.asarray(eval_points, dtype=np.float64)
            n = len(data)
            m = len(eval_points)
            if bandwidth is None:
                if n < 2:
                    bandwidth = 1.0
                else:
                    bandwidth = 1.06 * np.std(data, ddof=1) * n ** (-0.2)
            d_p, _ = as_double_p(data)
            e_p, _ = as_double_p(eval_points)
            out_p, density = out_double(m)
            lib.hala_stats_kde(d_p, n, e_p, out_p, m, float(bandwidth))
            return density
        except Exception:
            return _kde_py(data, eval_points, bandwidth=bandwidth)

    globals()['kde'] = _kde_c

try:
    _patch_stats_functions()
except Exception:
    pass
