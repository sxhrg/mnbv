"""
HaLa 统计分析 - 描述统计

提供集中趋势、离散程度、分布形状等描述统计功能。
纯 NumPy 实现，不依赖 SciPy。
"""

from pathlib import Path
import numpy as np
from typing import Union, Tuple, Optional, Dict, Sequence

import hala.stats._foundation as _stats_foundation

from hala.stats._foundation import (
    HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
    HALA_STATS_BACKFLOW_CONTRACT_PACKET,
    HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH,
    HALA_STATS_CAPABILITY_COMMITMENT_PACKET,
    HALA_STATS_FORMAL_OBJECT_PACKET,
    HALA_STATS_INTERPRETATION_PACKET,
    HALA_STATS_INTERNAL_SAMPLE_PACKAGE_PACKET,
    HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
    HALA_STATS_STAGE_CHECKLIST_PACKET,
    HALA_STATS_WORKFLOW_ENTRY_PACKET,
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
    hala_stats_foundation_manifest,
    hala_stats_foundation_native_bridge_status,
    hala_stats_foundation_packet,
    hala_stats_internal_foundation_stage_checklist,
    hala_stats_internal_foundation_manifest,
    hala_stats_internal_foundation_packet,
    hala_stats_internal_frozen_asset_bundle,
    hala_stats_internal_frozen_asset_registry,
    hala_stats_foundation_stage_checklist,
    hala_stats_frozen_asset_bundle,
    hala_stats_formal_object,
    hala_stats_formal_objects,
    hala_stats_internal_sample_packages,
    hala_stats_outlier_sample_record,
    hala_stats_performance_profiles,
    hala_stats_public_sample_package,
    hala_stats_public_sample_packages,
    hala_stats_result_object_asset_bundle,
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
    hala_stats_workflow_entry_asset_bundle,
    hala_stats_statistical_object_modeling_and_experiment_boundary_workflow,
    hala_stats_data_ingestion_and_cleaning_normalization_workflow,
    hala_stats_model_selection_and_inference_configuration_workflow,
    hala_stats_workspace_entry,
    hala_stats_workflow_contract,
    hala_stats_workflow_contracts,
)


# ============ 集中趋势 ============

def _native_axis_none_scalar(name: str, x, *extra: float) -> Optional[float]:
    return _stats_foundation._native_low_level_statistic(name, x, *extra)


def _native_axis_none_percentile(x, p) -> Optional[Union[float, np.ndarray]]:
    percentiles = np.asarray(p, dtype=np.float64)
    if percentiles.size == 0 or np.any(percentiles < 0.0) or np.any(percentiles > 100.0):
        return None
    native_values = []
    for percentile_value in percentiles.reshape(-1):
        native_value = _native_axis_none_scalar("percentile", x, float(percentile_value))
        if native_value is None:
            return None
        native_values.append(native_value)
    result = np.asarray(native_values, dtype=np.float64).reshape(percentiles.shape)
    return float(result) if np.ndim(percentiles) == 0 else result


def mean(x, axis: int = None, weights=None) -> Union[float, np.ndarray]:
    """
    计算算术平均值

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    weights : array_like, optional
        权重

    返回
    ----
    mean : float or ndarray
        平均值

    示例
    ----
    >>> mean([1, 2, 3, 4, 5])
    3.0
    """
    if axis is None and weights is None:
        native_value = _native_axis_none_scalar("mean_all", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x)
    if weights is not None:
        weights = np.asarray(weights)
        return np.average(x, axis=axis, weights=weights)
    return np.mean(x, axis=axis)


def median(x, axis: int = None) -> Union[float, np.ndarray]:
    """
    计算中位数

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴

    返回
    ----
    median : float or ndarray
        中位数

    示例
    ----
    >>> median([1, 2, 3, 4, 5])
    3.0
    """
    if axis is None:
        native_value = _native_axis_none_scalar("median", x)
        if native_value is not None:
            return native_value
    return np.median(x, axis=axis)


def mode(x, axis: int = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算众数

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴

    返回
    ----
    mode : ndarray
        众数
    count : ndarray
        众数出现次数

    示例
    ----
    >>> mode([1, 2, 2, 3, 3, 3])
    (3, 3)
    """
    x = np.asarray(x)
    if axis is None:
        x_flat = x.flatten()
        vals, counts = np.unique(x_flat, return_counts=True)
        max_idx = np.argmax(counts)
        return vals[max_idx], counts[max_idx]
    else:
        # 沿指定轴计算众数
        result_mode = np.apply_along_axis(
            lambda a: np.unique(a, return_counts=True), axis, x
        )
        # 简化：沿轴逐切片处理
        slices = np.moveaxis(x, axis, 0)
        modes = np.empty(slices.shape[1:] if slices.ndim > 1 else (1,))
        cnts = np.empty_like(modes, dtype=int)
        flat_slices = slices.reshape(slices.shape[0], -1).T
        for i, col in enumerate(flat_slices):
            vals, counts = np.unique(col, return_counts=True)
            max_idx = np.argmax(counts)
            modes.flat[i] = vals[max_idx]
            cnts.flat[i] = counts[max_idx]
        return modes, cnts


def geometric_mean(x, axis: int = None) -> Union[float, np.ndarray]:
    """
    计算几何平均值

    参数
    ----
    x : array_like
        输入数据（必须为正数）
    axis : int, optional
        计算轴

    返回
    ----
    gmean : float or ndarray
        几何平均值

    示例
    ----
    >>> geometric_mean([1, 2, 4, 8])
    2.8284...
    """
    if axis is None:
        native_value = _native_axis_none_scalar("geometric_mean", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    return np.exp(np.mean(np.log(x), axis=axis))


def harmonic_mean(x, axis: int = None) -> Union[float, np.ndarray]:
    """
    计算调和平均值

    参数
    ----
    x : array_like
        输入数据（必须为正数）
    axis : int, optional
        计算轴

    返回
    ----
    hmean : float or ndarray
        调和平均值

    示例
    ----
    >>> harmonic_mean([1, 2, 4])
    1.714...
    """
    if axis is None:
        native_value = _native_axis_none_scalar("harmonic_mean", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    n = x.shape[axis] if axis is not None else x.size
    return n / np.sum(1.0 / x, axis=axis)


def trimmed_mean(x, proportiontocut: float = 0.1, axis: int = None) -> Union[float, np.ndarray]:
    """
    计算截尾平均值

    参数
    ----
    x : array_like
        输入数据
    proportiontocut : float
        两端截去的比例
    axis : int, optional
        计算轴

    返回
    ----
    tmean : float or ndarray
        截尾平均值
    """
    if axis is None:
        native_value = _native_axis_none_scalar("trimmed_mean", x, float(proportiontocut))
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    if axis is None:
        x = x.flatten()
        x_sorted = np.sort(x)
        n = len(x_sorted)
        ncut = int(n * proportiontocut)
        if ncut == 0:
            return np.mean(x_sorted)
        return np.mean(x_sorted[ncut:-ncut])
    else:
        return np.apply_along_axis(
            lambda a: trimmed_mean(a, proportiontocut), axis, x
        )


def winsorized_mean(
    x,
    proportiontocut: float = 0.05,
    axis: int = None,
) -> Union[float, np.ndarray]:
    """Compute the winsorized mean used by the frozen summary-object contract."""
    if axis is None:
        native_value = _native_axis_none_scalar("winsorized_mean", x, float(proportiontocut))
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    if axis is None:
        return _stats_foundation._winsorized_mean(x.reshape(-1), float(proportiontocut))
    return np.apply_along_axis(
        lambda a: winsorized_mean(a, proportiontocut),
        axis,
        x,
    )


# ============ 离散程度 ============

def var(x, axis: int = None, ddof: int = 0) -> Union[float, np.ndarray]:
    """
    计算方差

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    ddof : int
        自由度修正 (0=总体方差, 1=样本方差)

    返回
    ----
    variance : float or ndarray
        方差

    示例
    ----
    >>> var([1, 2, 3, 4, 5], ddof=1)
    2.5
    """
    return np.var(x, axis=axis, ddof=ddof)


def std(x, axis: int = None, ddof: int = 0) -> Union[float, np.ndarray]:
    """
    计算标准差

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    ddof : int
        自由度修正

    返回
    ----
    std : float or ndarray
        标准差

    示例
    ----
    >>> std([1, 2, 3, 4, 5], ddof=1)
    1.5811...
    """
    return np.std(x, axis=axis, ddof=ddof)


def sem(x, axis: int = None, ddof: int = 1) -> Union[float, np.ndarray]:
    """
    计算标准误差

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    ddof : int
        自由度修正

    返回
    ----
    sem : float or ndarray
        标准误差

    示例
    ----
    >>> sem([1, 2, 3, 4, 5])
    0.7071...
    """
    x = np.asarray(x, dtype=np.float64)
    n = x.shape[axis] if axis is not None else x.size
    return np.std(x, axis=axis, ddof=ddof) / np.sqrt(n)


def iqr(x, axis: int = None, rng: Tuple[float, float] = (25, 75)) -> Union[float, np.ndarray]:
    """
    计算四分位距 (IQR)

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    rng : tuple
        百分位数范围

    返回
    ----
    iqr : float or ndarray
        四分位距

    示例
    ----
    >>> iqr([1, 2, 3, 4, 5, 6, 7, 8, 9, 10])
    4.5
    """
    x = np.asarray(x, dtype=np.float64)
    q1 = np.percentile(x, rng[0], axis=axis)
    q3 = np.percentile(x, rng[1], axis=axis)
    return q3 - q1


def raw_mad(x, axis: int = None, center=np.median) -> Union[float, np.ndarray]:
    """Compute the raw MAD used by the frozen robust metrics table."""
    if axis is None and center is np.median:
        native_value = _native_axis_none_scalar("mad", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    center_val = center(x, axis=axis)
    if axis is not None:
        center_val = np.expand_dims(center_val, axis=axis)
    abs_dev = np.abs(x - center_val)
    return np.median(abs_dev, axis=axis)


def normalized_mad(
    x,
    axis: int = None,
    center=np.median,
    scale: float = 1.4826,
) -> Union[float, np.ndarray]:
    """Compute the normalized MAD used by the legacy public MAD helper."""
    return raw_mad(x, axis=axis, center=center) * scale


def mad(x, axis: int = None, center=np.median, scale: float = 1.4826) -> Union[float, np.ndarray]:
    """
    计算中位数绝对偏差 (MAD)

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    center : callable
        中心函数
    scale : float
        缩放因子（1.4826 使 MAD 与正态分布的标准差一致）

    返回
    ----
    mad : float or ndarray
        中位数绝对偏差

    示例
    ----
    >>> mad([1, 2, 3, 4, 5])
    1.4826
    """
    return normalized_mad(x, axis=axis, center=center, scale=scale)


def biweight_midvariance(x, axis: int = None) -> Union[float, np.ndarray]:
    """Compute Tukey's biweight midvariance used by the frozen robust-metrics table."""
    if axis is None:
        native_value = _native_axis_none_scalar("biweight_midvariance", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    if axis is None:
        data = x.reshape(-1)
        median_value = float(np.median(data)) if data.size else float("nan")
        mad_value = float(raw_mad(data))
        return _stats_foundation._biweight_midvariance(data, median_value, mad_value)
    return np.apply_along_axis(biweight_midvariance, axis, x)


def qn_scale(x, axis: int = None) -> Union[float, np.ndarray]:
    """Compute the Qn robust scale estimator exposed by the frozen robust-metrics table."""
    if axis is None:
        native_value = _native_axis_none_scalar("qn_scale", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    if axis is None:
        return _stats_foundation._qn_scale(x.reshape(-1))
    return np.apply_along_axis(qn_scale, axis, x)


def sn_scale(x, axis: int = None) -> Union[float, np.ndarray]:
    """Compute the Sn robust scale estimator exposed by the frozen robust-metrics table."""
    if axis is None:
        native_value = _native_axis_none_scalar("sn_scale", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    if axis is None:
        return _stats_foundation._sn_scale(x.reshape(-1))
    return np.apply_along_axis(sn_scale, axis, x)


def range_(x, axis: int = None) -> Union[float, np.ndarray]:
    """
    计算极差（范围）

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴

    返回
    ----
    range : float or ndarray
        极差
    """
    x = np.asarray(x)
    return np.max(x, axis=axis) - np.min(x, axis=axis)


# ============ 分布形状 ============

def skewness(x, axis: int = None, bias: bool = True) -> Union[float, np.ndarray]:
    """
    计算偏度

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    bias : bool
        是否使用有偏估计

    返回
    ----
    skewness : float or ndarray
        偏度（正值右偏，负值左偏）

    示例
    ----
    >>> skewness([1, 2, 3, 4, 100])
    2.24...
    """
    if axis is None and bias:
        native_value = _native_axis_none_scalar("skewness", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    n = x.shape[axis] if axis is not None else x.size
    if axis is None:
        mean_value = np.mean(x)
        centered = x - mean_value
        m2 = np.mean(centered ** 2)
        m3 = np.mean(centered ** 3)
    else:
        mean_value = np.mean(x, axis=axis, keepdims=True)
        centered = x - mean_value
        m2 = np.mean(centered ** 2, axis=axis)
        m3 = np.mean(centered ** 3, axis=axis)
    skew = m3 / (m2 ** 1.5 + 1e-300)
    if not bias and n > 2:
        skew = skew * np.sqrt(n * (n - 1)) / (n - 2)
    return float(skew) if np.ndim(skew) == 0 else skew


def kurtosis(x, axis: int = None, fisher: bool = True, bias: bool = True) -> Union[float, np.ndarray]:
    """
    计算峰度

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    fisher : bool
        是否使用 Fisher 定义（正态分布峰度为 0）
    bias : bool
        是否使用有偏估计

    返回
    ----
    kurtosis : float or ndarray
        峰度

    示例
    ----
    >>> kurtosis([1, 2, 3, 4, 5])
    -1.3
    """
    if axis is None and fisher and bias:
        native_value = _native_axis_none_scalar("kurtosis", x)
        if native_value is not None:
            return native_value
    x = np.asarray(x, dtype=np.float64)
    n = x.shape[axis] if axis is not None else x.size
    m = np.mean(x, axis=axis, keepdims=True)
    m2 = np.mean((x - m) ** 2, axis=axis)
    m4 = np.mean((x - m) ** 4, axis=axis)
    kurt = m4 / (m2 ** 2 + 1e-300)
    if not bias and n > 3:
        # 无偏修正 (excess kurtosis)
        kurt = (n - 1) / ((n - 2) * (n - 3)) * ((n + 1) * kurt - 3 * (n - 1)) + 3
    if fisher:
        kurt = kurt - 3.0
    return float(kurt) if np.ndim(kurt) == 0 else kurt


# ============ 分位数 ============

def quantile(x, q, axis: int = None, method: str = 'linear') -> Union[float, np.ndarray]:
    """
    计算分位数

    参数
    ----
    x : array_like
        输入数据
    q : float or array_like
        分位数 (0-1)
    axis : int, optional
        计算轴
    method : str
        插值方法

    返回
    ----
    quantile : float or ndarray
        分位数值

    示例
    ----
    >>> quantile([1, 2, 3, 4, 5], 0.5)
    3.0
    >>> quantile([1, 2, 3, 4, 5], [0.25, 0.5, 0.75])
    array([2., 3., 4.])
    """
    if axis is None and method == "linear":
        native_value = _native_axis_none_percentile(
            x,
            np.asarray(q, dtype=np.float64) * 100.0,
        )
        if native_value is not None:
            return native_value
    return np.quantile(x, q, axis=axis, method=method)


def percentile(x, p, axis: int = None, method: str = 'linear') -> Union[float, np.ndarray]:
    """
    计算百分位数

    参数
    ----
    x : array_like
        输入数据
    p : float or array_like
        百分位数 (0-100)
    axis : int, optional
        计算轴
    method : str
        插值方法

    返回
    ----
    percentile : float or ndarray
        百分位数值

    示例
    ----
    >>> percentile([1, 2, 3, 4, 5], 50)
    3.0
    """
    if axis is None and method == "linear":
        native_value = _native_axis_none_percentile(x, p)
        if native_value is not None:
            return native_value
    return np.percentile(x, p, axis=axis, method=method)


# ============ 汇总统计 ============

def describe(x, axis: int = None, ddof: int = 1) -> Dict:
    """
    计算描述统计量汇总

    参数
    ----
    x : array_like
        输入数据
    axis : int, optional
        计算轴
    ddof : int
        自由度修正

    返回
    ----
    stats : dict
        包含以下键的字典:
        - nobs: 观测数
        - min: 最小值
        - max: 最大值
        - mean: 平均值
        - variance: 方差
        - skewness: 偏度
        - kurtosis: 峰度

    示例
    ----
    >>> stats = describe([1, 2, 3, 4, 5])
    >>> print(stats['mean'])
    3.0
    """
    x = np.asarray(x, dtype=np.float64)
    if axis is None:
        x_flat = x.flatten()
        n = len(x_flat)
        return {
            'nobs': n,
            'min': float(np.min(x_flat)),
            'max': float(np.max(x_flat)),
            'mean': float(np.mean(x_flat)),
            'variance': float(np.var(x_flat, ddof=ddof)),
            'skewness': float(skewness(x_flat)),
            'kurtosis': float(kurtosis(x_flat)),
        }
    else:
        n = x.shape[axis]
        return {
            'nobs': n,
            'min': np.min(x, axis=axis),
            'max': np.max(x, axis=axis),
            'mean': np.mean(x, axis=axis),
            'variance': np.var(x, axis=axis, ddof=ddof),
            'skewness': skewness(x, axis=axis),
            'kurtosis': kurtosis(x, axis=axis),
        }


def summary(
    x,
    percentiles: list = None,
    *,
    weights=None,
    include_diagnostics: bool = False,
) -> Dict:
    """
    计算数据摘要

    参数
    ----
    x : array_like
        输入数据
    percentiles : list, optional
        要计算的百分位数

    返回
    ----
    summary : dict
        数据摘要

    示例
    ----
    >>> s = summary([1, 2, 3, 4, 5, 6, 7, 8, 9, 10])
    """
    if percentiles is None:
        percentiles = [25, 50, 75]

    summary_object = hala_stats_statistical_summary(
        x,
        weights=weights,
        percentiles=percentiles,
    )
    return summary_object.to_legacy_dict(
        percentiles=percentiles,
        include_diagnostics=include_diagnostics,
    )


def statistical_summary(
    x,
    *,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
) -> StatisticalSummaryObject:
    """Build the frozen statistical summary object for the foundation stage."""
    return hala_stats_statistical_summary(
        x,
        weights=weights,
        percentiles=percentiles,
    )


def robust_metrics(
    x,
    *,
    weights=None,
) -> RobustMetricsTable:
    """Build the frozen robust metrics table for the foundation stage."""
    return hala_stats_robust_metrics_table(x, weights=weights)


def distribution_compare(
    x,
    *,
    weights=None,
) -> DistributionCompareCard:
    """Build the frozen distribution compare card for the foundation stage."""
    return hala_stats_distribution_compare_card(x, weights=weights)


def outlier_record(
    x,
    *,
    weights=None,
    method: str = "iqr",
    threshold: Optional[float] = None,
) -> OutlierSampleRecord:
    """Build the frozen outlier sample record for the foundation stage."""
    return hala_stats_outlier_sample_record(
        x,
        weights=weights,
        method=method,
        threshold=threshold,
    )


def result_package(
    x,
    *,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> StatsResultObjectPackage:
    """
    构建描述统计与稳健统计方向的正式结果对象包。

    该入口会一次性冻结统计摘要对象、稳健指标表、分布对照卡、
    异常样本记录与估计/检验缓存包，作为底座冻结阶段的正式主线载体。
    """
    return hala_stats_result_object_package(
        x,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )


def result_interpretation(
    x,
    *,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> StatsResultInterpretation:
    """Build the frozen result interpretation for the foundation stage."""
    return hala_stats_result_interpretation(
        x,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )


def estimation_test_cache_package(
    x,
    *,
    weights=None,
) -> StatsEstimationTestCachePackage:
    """Build the frozen estimation-and-test cache package for the foundation stage."""
    return hala_stats_estimation_test_cache_package(
        x,
        weights=weights,
    )


def result_package_contract() -> Dict[str, object]:
    """Build the frozen result-package contract for the foundation stage."""
    return hala_stats_result_object_package_contract()


def capability_commitment_contract() -> Dict[str, object]:
    """Build the frozen capability-commitment contract for the foundation stage."""
    return hala_stats_capability_commitment_contract()


def foundation_backflow_contract() -> Dict[str, object]:
    """Build the frozen shared-foundation backflow contract for the foundation stage."""
    return hala_stats_foundation_backflow_contract()


def foundation_native_bridge_status() -> Dict[str, object]:
    """Build the frozen native-bridge status for the foundation stage."""
    return hala_stats_foundation_native_bridge_status()


def external_reference_exit_plan() -> Dict[str, object]:
    """Build the frozen external-reference exit plan for the foundation stage."""
    return hala_stats_external_reference_exit_plan()


def result_package_asset_bundle(
    x,
    *,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> Dict[str, Dict[str, object]]:
    """Build the frozen result-package asset bundle for the foundation stage."""
    return hala_stats_result_object_asset_bundle(
        x,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )


def workflow_entry_asset_bundle(
    x,
    *,
    workflow_id: str,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> Dict[str, Dict[str, object]]:
    """Build the frozen workflow-entry asset bundle for the foundation stage."""
    return hala_stats_workflow_entry_asset_bundle(
        x,
        workflow_id=workflow_id,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def foundation_asset_bundle(*, public_only: bool = True) -> Dict[str, Dict[str, object]]:
    """Build the frozen foundation asset bundle for the foundation stage."""
    return hala_stats_frozen_asset_bundle(public_only=public_only)


def foundation_manifest(*, public_only: bool = True) -> Dict[str, object]:
    """Build the frozen foundation manifest for the foundation stage."""
    if public_only:
        return hala_stats_foundation_manifest()
    return hala_stats_internal_foundation_manifest()


def internal_foundation_manifest() -> Dict[str, object]:
    """Build the internal-only frozen foundation manifest."""
    return hala_stats_internal_foundation_manifest()


def foundation_packet(*, public_only: bool = True) -> StatsFoundationPacket:
    """Build the frozen foundation packet for the foundation stage."""
    if public_only:
        return hala_stats_foundation_packet()
    return hala_stats_internal_foundation_packet()


def internal_foundation_packet() -> StatsFoundationPacket:
    """Build the internal-only frozen foundation packet."""
    return hala_stats_internal_foundation_packet()


def performance_profiles(*, public_only: bool = True) -> Dict[str, Dict[str, object]]:
    """Build the frozen performance-profile assets for the foundation stage."""
    profiles = hala_stats_performance_profiles()
    if not public_only:
        return profiles
    return {
        path: payload
        for path, payload in profiles.items()
        if path != "performance_profiles/hardware_promotion_evaluation.json"
    }


def internal_performance_profiles() -> Dict[str, Dict[str, object]]:
    """Build the internal-inclusive frozen performance-profile assets."""
    return hala_stats_performance_profiles()


def write_result_package_assets(
    x,
    *,
    output_root: Optional[Path] = None,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> Dict[str, str]:
    """Write the frozen result-package asset bundle for the foundation stage."""
    return hala_stats_write_result_object_assets(
        x,
        output_root=output_root,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )


def write_workflow_entry_assets(
    x,
    *,
    output_root: Optional[Path] = None,
    workflow_id: str,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> Dict[str, str]:
    """Write the frozen workflow-entry asset bundle for the foundation stage."""
    return hala_stats_write_workflow_entry_assets(
        x,
        output_root=output_root,
        workflow_id=workflow_id,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def write_foundation_assets(
    *,
    output_root: Optional[Path] = None,
    public_only: bool = True,
) -> Dict[str, str]:
    """Write the frozen foundation asset bundle for the foundation stage."""
    return hala_stats_write_frozen_assets(
        output_root=output_root,
        public_only=public_only,
    )


def foundation_freeze_ready() -> bool:
    """Report whether the frozen foundation packet satisfies its readiness checks."""
    return hala_stats_foundation_freeze_ready()


def template_payloads(*, public_only: bool = True) -> Dict[str, Dict[str, object]]:
    """Build the frozen template payload bundle for the foundation stage."""
    return hala_stats_template_payloads(public_only=public_only)


def internal_template_payloads() -> Dict[str, Dict[str, object]]:
    """Build the internal-inclusive frozen template payload bundle."""
    return hala_stats_template_payloads(public_only=False)


def internal_foundation_asset_bundle() -> Dict[str, Dict[str, object]]:
    """Build the internal-only frozen foundation asset bundle."""
    return hala_stats_internal_frozen_asset_bundle()


def internal_foundation_asset_registry() -> Dict[str, Dict[str, object]]:
    """Build the internal-only frozen foundation asset registry."""
    return hala_stats_internal_frozen_asset_registry()


def write_internal_foundation_assets(
    *,
    output_root: Optional[Path] = None,
) -> Dict[str, str]:
    """Write the internal-only frozen foundation asset bundle."""
    return hala_stats_write_internal_frozen_assets(output_root=output_root)


def workspace_entry(*, public_only: bool = True) -> StatsWorkspaceEntry:
    """Build the frozen workspace entry for the foundation stage."""
    return hala_stats_workspace_entry(public_only=public_only)


def internal_workspace_entry() -> StatsWorkspaceEntry:
    """Build the internal-inclusive frozen workspace entry for the foundation stage."""
    return hala_stats_workspace_entry(public_only=False)


def workflow_entry(
    x,
    *,
    workflow_id: str,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    """Build the frozen workflow entry for one descriptive/robust public workflow."""
    return hala_stats_workflow_entry(
        x,
        workflow_id=workflow_id,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def statistical_object_modeling_and_experiment_boundary_workflow(
    x,
    *,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    """Build the frozen workflow entry for object modeling and experiment boundary confirmation."""
    return hala_stats_statistical_object_modeling_and_experiment_boundary_workflow(
        x,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def data_ingestion_and_cleaning_normalization_workflow(
    x,
    *,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    """Build the frozen workflow entry for data ingestion, cleaning, and normalization."""
    return hala_stats_data_ingestion_and_cleaning_normalization_workflow(
        x,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def model_selection_and_inference_configuration_workflow(
    x,
    *,
    weights=None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    """Build the frozen workflow entry for model selection and inference configuration."""
    return hala_stats_model_selection_and_inference_configuration_workflow(
        x,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def foundation_stage_checklist(*, public_only: bool = True) -> StatsFoundationStageChecklist:
    """Build the frozen stage checklist for the foundation stage."""
    if public_only:
        return hala_stats_foundation_stage_checklist()
    return hala_stats_internal_foundation_stage_checklist()


def internal_foundation_stage_checklist() -> StatsFoundationStageChecklist:
    """Build the internal-only frozen stage checklist for the foundation stage."""
    return hala_stats_internal_foundation_stage_checklist()


def acceptance_gates(*, public_only: bool = True) -> Tuple[StatsAcceptanceGate, ...]:
    """Build the frozen acceptance-gate register for the foundation stage."""
    if public_only:
        return hala_stats_acceptance_suite_definition(public_only=True).gates
    return hala_stats_acceptance_gates()


def acceptance_gate(
    gate_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsAcceptanceGate]:
    """Resolve one frozen acceptance gate by gate id."""
    return hala_stats_acceptance_gate(gate_id, public_only=public_only)


def acceptance_cases(*, public_only: bool = True) -> Tuple[StatsAcceptanceCase, ...]:
    """Build the frozen acceptance-case register for the foundation stage."""
    return hala_stats_acceptance_cases(public_only=public_only)


def acceptance_case(
    case_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsAcceptanceCase]:
    """Resolve one frozen acceptance case by case id."""
    return hala_stats_acceptance_case(case_id, public_only=public_only)


def acceptance_suite_definition(
    *,
    thresholds: Optional[StatsAcceptanceThresholds] = None,
    public_only: bool = True,
) -> StatsAcceptanceSuite:
    """Build the frozen acceptance-suite definition for the foundation stage."""
    return hala_stats_acceptance_suite_definition(
        thresholds=thresholds,
        public_only=public_only,
    )


def internal_acceptance_gates() -> Tuple[StatsAcceptanceGate, ...]:
    """Build the internal-only acceptance-gate register for the foundation stage."""
    return hala_stats_acceptance_gates()


def internal_acceptance_cases() -> Tuple[StatsAcceptanceCase, ...]:
    """Build the internal-only acceptance-case register for the foundation stage."""
    return hala_stats_acceptance_cases(public_only=False)


def internal_acceptance_suite_definition(
    *,
    thresholds: Optional[StatsAcceptanceThresholds] = None,
) -> StatsAcceptanceSuite:
    """Build the internal-only acceptance-suite definition for the foundation stage."""
    return hala_stats_acceptance_suite_definition(
        thresholds=thresholds,
        public_only=False,
    )


def formal_objects() -> Tuple[StatsFormalObject, ...]:
    """Build the frozen formal-object register for the foundation stage."""
    return hala_stats_formal_objects()


def formal_object(object_id: str) -> Optional[StatsFormalObject]:
    """Resolve one frozen formal object by object id."""
    return hala_stats_formal_object(object_id)


def workflow_contracts() -> Tuple[StatsWorkflowContract, ...]:
    """Build the frozen workflow-closure contracts for the foundation stage."""
    return hala_stats_workflow_contracts()


def workflow_contract(workflow_id: str) -> Optional[StatsWorkflowContract]:
    """Resolve one frozen workflow contract by workflow id."""
    return hala_stats_workflow_contract(workflow_id)


def template_assets(*, public_only: bool = True) -> Tuple[StatsTemplateAsset, ...]:
    """Build the frozen template-asset register for the foundation stage."""
    if public_only:
        return hala_stats_foundation_packet().template_assets
    return hala_stats_internal_foundation_packet().template_assets


def template_asset(
    template_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsTemplateAsset]:
    """Resolve one frozen template asset by template id."""
    return hala_stats_template_asset(template_id, public_only=public_only)


def internal_template_assets() -> Tuple[StatsTemplateAsset, ...]:
    """Build the internal-only template-asset register for the foundation stage."""
    return hala_stats_internal_foundation_packet().template_assets


def stage_deliverables(*, public_only: bool = True) -> Tuple[StatsStageDeliverable, ...]:
    """Build the frozen stage-deliverable register for the foundation stage."""
    if public_only:
        return hala_stats_foundation_packet().stage_deliverables
    return hala_stats_internal_foundation_packet().stage_deliverables


def stage_deliverable(
    deliverable_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsStageDeliverable]:
    """Resolve one frozen stage deliverable by deliverable id."""
    return hala_stats_stage_deliverable(deliverable_id, public_only=public_only)


def internal_stage_deliverables() -> Tuple[StatsStageDeliverable, ...]:
    """Build the internal-only stage-deliverable register for the foundation stage."""
    return hala_stats_internal_foundation_packet().stage_deliverables


def bridge_plans() -> Tuple[StatsBridgePlan, ...]:
    """Build the frozen external-bridge plan register for the foundation stage."""
    return hala_stats_bridge_plans()


def bridge_plan(bridge_id: str) -> Optional[StatsBridgePlan]:
    """Resolve one frozen external-bridge plan by bridge id."""
    return hala_stats_bridge_plan(bridge_id)


def capability_commitments() -> Tuple[StatsCapabilityCommitment, ...]:
    """Build the frozen capability-commitment register for the foundation stage."""
    return hala_stats_capability_commitments()


def capability_commitment(capability_id: str) -> Optional[StatsCapabilityCommitment]:
    """Resolve one frozen capability commitment by capability id."""
    return hala_stats_capability_commitment(capability_id)


def shared_foundation_reuse_points() -> Tuple[StatsSharedFoundationReusePoint, ...]:
    """Build the frozen shared-foundation reuse register for the foundation stage."""
    return hala_stats_shared_foundation_reuse_points()


def foundation_backflow_targets() -> Tuple[str, ...]:
    """Build the frozen shared-foundation backflow targets for the foundation stage."""
    return hala_stats_foundation_backflow_targets()


def public_sample_packages() -> Tuple[StatsPublicSamplePackage, ...]:
    """Build the frozen public sample packages for the foundation stage."""
    return hala_stats_public_sample_packages()


def public_sample_package(sample_id: str) -> Optional[StatsPublicSamplePackage]:
    """Resolve one frozen public sample package by sample id."""
    return hala_stats_public_sample_package(sample_id)


def internal_sample_packages() -> Tuple[StatsInternalSamplePackage, ...]:
    """Build the frozen internal validation sample packages for the foundation stage."""
    return hala_stats_internal_sample_packages()


def sample_case_assets(*, public_only: bool = True) -> Dict[str, Dict[str, object]]:
    """Build the frozen acceptance-sample assets for the foundation stage."""
    return hala_stats_sample_case_assets(public_only=public_only)


def internal_sample_case_assets() -> Dict[str, Dict[str, object]]:
    """Build the internal-only acceptance-sample assets for the foundation stage."""
    return hala_stats_sample_case_assets(public_only=False)


def acceptance_suite(
    *,
    thresholds: Optional[StatsAcceptanceThresholds] = None,
    performance_sample_size: int = 4096,
    seed: int = 20260321,
    public_only: bool = True,
) -> StatsAcceptanceReport:
    """Build the frozen acceptance report for the foundation stage."""
    return hala_stats_acceptance_suite(
        thresholds=thresholds,
        performance_sample_size=performance_sample_size,
        seed=seed,
        public_only=public_only,
    )


def internal_acceptance_suite(
    *,
    thresholds: Optional[StatsAcceptanceThresholds] = None,
    performance_sample_size: int = 4096,
    seed: int = 20260321,
) -> StatsAcceptanceReport:
    """Build the internal-only acceptance report for the foundation stage."""
    return hala_stats_acceptance_suite(
        thresholds=thresholds,
        performance_sample_size=performance_sample_size,
        seed=seed,
        public_only=False,
    )
