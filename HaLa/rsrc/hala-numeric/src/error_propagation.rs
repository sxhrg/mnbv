//! 误差传播分析 — 误差预算、条件数记录、稳定性评估、相消检测。
//!
//! 提供 [`ErrorBudget`]、[`ConditionRecord`]、[`StabilityCard`]、
//! [`DistortionPack`] 和聚合追踪器 [`ErrorTracker`]。

use hala_runtime::{
    execute_task, CancellationToken, DeviceRuntimeStats, DiagnosticSnapshot, ErrorCode,
    FragmentationStats, RuntimeError, RuntimeResult, TaskOutcome, WarningEntry, WarningLevel,
    WarningSetSnapshot,
};

// ── ErrorBudget ───────────────────────────────────────────────────────────────

/// 误差预算表：追踪各类误差来源并判断是否超出预算。
#[derive(Debug, Clone)]
pub struct ErrorBudget {
    /// 输入误差（来自测量或上游计算）
    pub input_error: f64,
    /// 舍入误差累积
    pub roundoff_error: f64,
    /// 截断误差累积
    pub truncation_error: f64,
    /// 相消误差累积
    pub cancellation_error: f64,
    /// 相对误差预算上限
    pub relative_budget: f64,
    /// 已记录的操作次数
    pub operation_count: u64,
}

impl ErrorBudget {
    /// 创建新预算，`input_err` 为初始输入误差，`rel_budget` 为相对预算上限。
    pub fn new(input_err: f64, rel_budget: f64) -> Self {
        ErrorBudget {
            input_error: input_err,
            roundoff_error: 0.0,
            truncation_error: 0.0,
            cancellation_error: 0.0,
            relative_budget: rel_budget,
            operation_count: 0,
        }
    }

    /// 累加舍入误差。
    pub fn add_roundoff(&mut self, err: f64) {
        self.roundoff_error += err.abs();
        self.operation_count += 1;
    }

    /// 累加截断误差。
    pub fn add_truncation(&mut self, err: f64) {
        self.truncation_error += err.abs();
        self.operation_count += 1;
    }

    /// 累加相消误差。
    pub fn add_cancellation(&mut self, err: f64) {
        self.cancellation_error += err.abs();
        self.operation_count += 1;
    }

    /// 返回总误差（各项之和）。
    pub fn total_error(&self) -> f64 {
        self.input_error + self.roundoff_error + self.truncation_error + self.cancellation_error
    }

    /// 判断总误差是否超出相对预算（以输入误差为参考基准）。
    ///
    /// 当 `input_error` 为零时，直接比较总误差与 `relative_budget`。
    pub fn is_exceeded(&self) -> bool {
        let base = if self.input_error.abs() > 0.0 {
            self.input_error.abs()
        } else {
            1.0
        };
        self.total_error() / base > self.relative_budget
    }
}

// ── ConditionRecord ───────────────────────────────────────────────────────────

/// 单次操作的条件放大记录。
#[derive(Debug, Clone)]
pub struct ConditionRecord {
    /// 条件数 κ
    pub condition_number: f64,
    /// 输入扰动量 |δx|
    pub input_perturbation: f64,
    /// 输出扰动量 |δf|
    pub output_perturbation: f64,
    /// 实际放大倍数 |δf/f| / |δx/x|
    pub amplification: f64,
    /// 是否为病态（condition_number > threshold）
    pub is_ill_conditioned: bool,
    /// 病态判定阈值
    pub threshold: f64,
    /// 操作名称
    pub operation_name: String,
}

/// 通过有限差分评估条件数并生成 [`ConditionRecord`]。
///
/// - `f_x`：f(x) 的值
/// - `f_x_perturbed`：f(x + δx) 的值
/// - `x`：输入点
/// - `x_perturbed`：扰动后的输入点
/// - `op_name`：操作名称
/// - `threshold`：病态判定阈值
pub fn eval_condition(
    f_x: f64,
    f_x_perturbed: f64,
    x: f64,
    x_perturbed: f64,
    op_name: &str,
    threshold: f64,
) -> ConditionRecord {
    let delta_x = (x_perturbed - x).abs();
    let delta_f = (f_x_perturbed - f_x).abs();

    let rel_input = if x.abs() > 0.0 {
        delta_x / x.abs()
    } else {
        delta_x
    };
    let rel_output = if f_x.abs() > 0.0 {
        delta_f / f_x.abs()
    } else {
        delta_f
    };

    let condition_number = if rel_input > 0.0 {
        rel_output / rel_input
    } else {
        0.0
    };
    let amplification = condition_number;

    ConditionRecord {
        condition_number,
        input_perturbation: delta_x,
        output_perturbation: delta_f,
        amplification,
        is_ill_conditioned: condition_number > threshold,
        threshold,
        operation_name: op_name.to_string(),
    }
}

// ── StabilityLevel ────────────────────────────────────────────────────────────

/// 数值稳定性等级。
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum StabilityLevel {
    /// 稳定：增长因子 < 2，丢失位数 < 2
    Stable,
    /// 边缘：增长因子 < 10，丢失位数 < 4
    Marginal,
    /// 不稳定：增长因子 < 1000，丢失位数 < 8
    Unstable,
    /// 灾难性：其余情况
    Catastrophic,
}

impl StabilityLevel {
    /// 根据增长因子和丢失有效位数确定稳定性等级。
    pub fn from_metrics(growth_factor: f64, digits_lost: f64) -> Self {
        if growth_factor < 2.0 && digits_lost < 2.0 {
            StabilityLevel::Stable
        } else if growth_factor < 10.0 && digits_lost < 4.0 {
            StabilityLevel::Marginal
        } else if growth_factor < 1000.0 && digits_lost < 8.0 {
            StabilityLevel::Unstable
        } else {
            StabilityLevel::Catastrophic
        }
    }
}

// ── StabilityCard ─────────────────────────────────────────────────────────────

/// 数值稳定性综合评估卡。
#[derive(Debug, Clone)]
pub struct StabilityCard {
    /// 当前稳定性等级
    pub level: StabilityLevel,
    /// 前向误差（计算值与真值之差的估计）
    pub forward_error: f64,
    /// 后向误差（使计算结果精确成立所需的最小输入扰动）
    pub backward_error: f64,
    /// 误差增长因子
    pub growth_factor: f64,
    /// 丢失的有效十进制位数
    pub significant_digits_lost: f64,
    /// 最坏条件数
    pub worst_condition: f64,
    /// 已记录的操作总数
    pub total_operations: u64,
    /// 相消事件次数
    pub cancellation_events: u64,
}

impl StabilityCard {
    /// 创建初始评估卡（全零，Stable 等级）。
    pub fn new() -> Self {
        StabilityCard {
            level: StabilityLevel::Stable,
            forward_error: 0.0,
            backward_error: 0.0,
            growth_factor: 1.0,
            significant_digits_lost: 0.0,
            worst_condition: 1.0,
            total_operations: 0,
            cancellation_events: 0,
        }
    }

    /// 记录一次操作的误差数据。
    pub fn record_operation(&mut self, forward_err: f64, backward_err: f64, condition: f64) {
        self.forward_error += forward_err.abs();
        if backward_err.abs() > self.backward_error {
            self.backward_error = backward_err.abs();
        }
        if condition > self.worst_condition {
            self.worst_condition = condition;
        }
        self.total_operations += 1;
    }

    /// 根据当前累积数据重新计算增长因子、丢失位数和稳定性等级。
    pub fn finalize(&mut self) {
        let base_eps = f64::EPSILON * self.total_operations.max(1) as f64;
        self.growth_factor = if base_eps > 0.0 {
            (self.forward_error / base_eps).max(1.0)
        } else {
            1.0
        };
        self.significant_digits_lost = if self.growth_factor > 1.0 {
            self.growth_factor.log10().max(0.0)
        } else {
            0.0
        };
        self.level = StabilityLevel::from_metrics(self.growth_factor, self.significant_digits_lost);
    }
}

impl Default for StabilityCard {
    fn default() -> Self {
        Self::new()
    }
}

// ── DistortionEvidence / DistortionPack ───────────────────────────────────────

/// 单条数值失真证据。
#[derive(Debug, Clone)]
pub struct DistortionEvidence {
    /// 原始值
    pub original: f64,
    /// 失真后的值
    pub distorted: f64,
    /// 失真幅度 |distorted - original|
    pub magnitude: f64,
    /// 丢失的有效十进制位数
    pub digits_lost: i32,
    /// 失真原因描述
    pub cause: String,
}

/// 失真证据集合。
#[derive(Debug, Clone, Default)]
pub struct DistortionPack {
    /// 所有失真证据条目
    pub items: Vec<DistortionEvidence>,
}

impl DistortionPack {
    /// 创建空集合。
    pub fn new() -> Self {
        DistortionPack { items: Vec::new() }
    }

    /// 记录一条失真证据。
    pub fn record(&mut self, original: f64, distorted: f64, cause: &str) {
        let magnitude = (distorted - original).abs();
        let digits_lost = if original.abs() > 0.0 && magnitude > 0.0 {
            let ratio = magnitude / original.abs();
            if ratio < 1.0 {
                (-ratio.log10()).floor() as i32
            } else {
                0
            }
        } else {
            0
        };
        self.items.push(DistortionEvidence {
            original,
            distorted,
            magnitude,
            digits_lost,
            cause: cause.to_string(),
        });
    }
}

// ── ErrorTracker ──────────────────────────────────────────────────────────────

/// 聚合误差追踪器：整合预算、稳定性卡和失真证据。
#[derive(Debug, Clone)]
pub struct ErrorTracker {
    /// 误差预算
    pub budget: ErrorBudget,
    /// 稳定性评估卡
    pub stability: StabilityCard,
    /// 失真证据集合
    pub evidence: DistortionPack,
    /// 最坏条件记录
    pub worst_condition: Option<ConditionRecord>,
    /// 是否启用追踪（禁用时所有 record_* 为空操作）
    pub enabled: bool,
}

impl ErrorTracker {
    /// 创建新追踪器。
    pub fn new(input_err: f64, rel_budget: f64) -> Self {
        ErrorTracker {
            budget: ErrorBudget::new(input_err, rel_budget),
            stability: StabilityCard::new(),
            evidence: DistortionPack::new(),
            worst_condition: None,
            enabled: true,
        }
    }

    fn update_worst_condition(
        &mut self,
        operation_name: &str,
        condition_number: f64,
        input_perturbation: f64,
        output_perturbation: f64,
    ) {
        let threshold = 1.0e8;
        let record = ConditionRecord {
            condition_number,
            input_perturbation,
            output_perturbation,
            amplification: condition_number,
            is_ill_conditioned: condition_number > threshold,
            threshold,
            operation_name: operation_name.to_string(),
        };
        let should_replace = self
            .worst_condition
            .as_ref()
            .map(|current| record.condition_number > current.condition_number)
            .unwrap_or(true);
        if should_replace {
            self.worst_condition = Some(record);
        }
    }

    /// 记录加法操作 `result = a + b`。
    pub fn record_add(&mut self, a: f64, b: f64, result: f64) {
        if !self.enabled {
            return;
        }
        let roundoff = f64::EPSILON * result.abs();
        let condition = if result == 0.0 {
            f64::INFINITY
        } else {
            ((a.abs() + b.abs()) / result.abs()).max(1.0)
        };
        self.budget.add_roundoff(roundoff);
        self.stability
            .record_operation(roundoff, roundoff, condition);
        self.update_worst_condition(
            "add",
            condition,
            f64::EPSILON * a.abs().max(b.abs()),
            roundoff,
        );
    }

    /// 记录减法操作 `result = a - b`。
    pub fn record_sub(&mut self, a: f64, b: f64, result: f64) {
        if !self.enabled {
            return;
        }
        let roundoff = f64::EPSILON * result.abs();
        let mut output_perturbation = roundoff;
        let condition = if result == 0.0 {
            f64::INFINITY
        } else {
            ((a.abs() + b.abs()) / result.abs()).max(1.0)
        };
        self.budget.add_roundoff(roundoff);
        if let Some(digits) = detect_cancellation_f64(a, b, result) {
            let cancel_err = result.abs() * 10f64.powi(-digits);
            self.budget.add_cancellation(cancel_err);
            self.budget.operation_count = self.budget.operation_count.saturating_sub(1);
            self.stability.cancellation_events += 1;
            self.evidence
                .record(a, result, &format!("cancellation({digits} digits lost)"));
            output_perturbation += cancel_err;
        }
        self.stability
            .record_operation(roundoff, output_perturbation, condition);
        self.update_worst_condition(
            "sub",
            condition,
            f64::EPSILON * a.abs().max(b.abs()),
            output_perturbation,
        );
    }

    /// 记录乘法操作 `result = a * b`。
    pub fn record_mul(&mut self, a: f64, b: f64, result: f64) {
        if !self.enabled {
            return;
        }
        let roundoff = f64::EPSILON * result.abs();
        let condition = 1.0;
        self.budget.add_roundoff(roundoff);
        self.stability
            .record_operation(roundoff, roundoff, condition);
        self.update_worst_condition(
            "mul",
            condition,
            f64::EPSILON * a.abs().max(b.abs()),
            roundoff,
        );
    }

    /// 记录除法操作 `result = a / b`。
    pub fn record_div(&mut self, a: f64, b: f64, result: f64) {
        if !self.enabled {
            return;
        }
        let roundoff = f64::EPSILON * result.abs();
        let condition = (1.0 + a.abs() / b.abs().max(f64::MIN_POSITIVE)).max(1.0);
        self.budget.add_roundoff(roundoff);
        self.stability
            .record_operation(roundoff, roundoff, condition);
        self.update_worst_condition(
            "div",
            condition,
            f64::EPSILON * a.abs().max(b.abs()),
            roundoff,
        );
    }

    /// 获取当前稳定性评估卡（先调用 finalize 更新等级）。
    pub fn get_stability(&mut self) -> &StabilityCard {
        self.stability.finalize();
        &self.stability
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum TrackedScalarOperation {
    Add { a: f64, b: f64 },
    Sub { a: f64, b: f64 },
    Mul { a: f64, b: f64 },
    Div { a: f64, b: f64 },
}

#[derive(Debug, Clone)]
pub struct ErrorTrackingTaskReport {
    pub total_operations: usize,
    pub budget_exceeded: bool,
    pub total_error: f64,
    pub distortion_count: usize,
    pub cancellation_events: u64,
    pub worst_condition: f64,
    pub stability_level: StabilityLevel,
}

// ── 工具函数 ──────────────────────────────────────────────────────────────────

/// 检测减法相消：`result = a - b`。
///
/// 当 `|result| << max(|a|, |b|)` 时，返回丢失的十进制位数
/// `floor(-log10(|result| / max(|a|, |b|)))`，否则返回 `None`。
pub fn detect_cancellation_f64(a: f64, b: f64, result: f64) -> Option<i32> {
    let max_ab = a.abs().max(b.abs());
    if max_ab == 0.0 || result.is_nan() || result.is_infinite() {
        return None;
    }
    let ratio = result.abs() / max_ab;
    if ratio >= 1.0 || ratio == 0.0 {
        return None;
    }
    let digits_lost = (-ratio.log10()).floor() as i32;
    if digits_lost >= 1 {
        Some(digits_lost)
    } else {
        None
    }
}

/// 计算 `value` 的有效十进制位数。
///
/// 对零、NaN、Inf 返回 0；其余返回 f64 精度上限（约 15 位）。
pub fn significant_digits_f64(value: f64) -> i32 {
    if value == 0.0 || value.is_nan() || value.is_infinite() {
        return 0;
    }
    (-f64::EPSILON.log10()).floor() as i32
}

/// 通过有限差分估计函数 `f` 在点 `x` 处的条件数。
///
/// κ = |x · (f(x+δ) − f(x)) / (δ · f(x))|，δ = √ε · max(|x|, MIN_POSITIVE)。
pub fn estimate_condition_number(f: impl Fn(f64) -> f64, x: f64) -> f64 {
    let delta = f64::EPSILON.sqrt() * x.abs().max(f64::MIN_POSITIVE);
    let fx = f(x);
    let fx_delta = f(x + delta);
    if delta == 0.0 {
        return 0.0;
    }
    if fx == 0.0 {
        return if fx_delta == 0.0 { 0.0 } else { f64::INFINITY };
    }
    ((x * (fx_delta - fx)) / (delta * fx)).abs()
}

fn error_propagation_error(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message)
        .with_context("component", "error_propagation")
}

fn empty_fragmentation_stats() -> FragmentationStats {
    FragmentationStats::new(
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0.0,
        0,
        0,
        DeviceRuntimeStats::default(),
        0,
        0,
        0,
        0,
        0,
        0,
        0.0,
    )
    .expect("zeroed fragmentation stats should be valid")
}

fn min_warning_level(entries: &[WarningEntry]) -> WarningLevel {
    entries
        .iter()
        .map(|entry| entry.level())
        .min_by_key(|level| level.as_index())
        .unwrap_or(WarningLevel::Info)
}

pub fn error_propagation_warning_snapshot(
    tracker: &mut ErrorTracker,
    timestamp_us: i64,
) -> RuntimeResult<WarningSetSnapshot> {
    let mut entries = Vec::new();
    let stability = tracker.get_stability().clone();

    if tracker.budget.is_exceeded() {
        entries.push(WarningEntry::new(
            WarningLevel::High,
            "error_propagation.budget",
            3201,
            format!(
                "error budget exceeded: total_error={:e}, relative_budget={:e}",
                tracker.budget.total_error(),
                tracker.budget.relative_budget
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?);
    }

    if tracker.stability.cancellation_events > 0 {
        entries.push(WarningEntry::new(
            WarningLevel::Medium,
            "error_propagation.cancellation",
            3202,
            format!(
                "{} cancellation events detected during replay",
                tracker.stability.cancellation_events
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?);
    }

    if let Some(condition) = tracker.worst_condition.as_ref() {
        if condition.is_ill_conditioned {
            entries.push(WarningEntry::new(
                WarningLevel::High,
                "error_propagation.condition",
                3203,
                format!(
                    "{} exceeded condition threshold {} with κ={:e}",
                    condition.operation_name, condition.threshold, condition.condition_number
                ),
                file!(),
                line!() as i32,
                timestamp_us,
            )?);
        }
    }

    match stability.level {
        StabilityLevel::Stable => {}
        StabilityLevel::Marginal => entries.push(WarningEntry::new(
            WarningLevel::Low,
            "error_propagation.stability",
            3204,
            format!(
                "stability downgraded to marginal (growth_factor={:e}, digits_lost={:.2})",
                stability.growth_factor, stability.significant_digits_lost
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?),
        StabilityLevel::Unstable => entries.push(WarningEntry::new(
            WarningLevel::High,
            "error_propagation.stability",
            3205,
            format!(
                "stability degraded to unstable (growth_factor={:e}, digits_lost={:.2})",
                stability.growth_factor, stability.significant_digits_lost
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?),
        StabilityLevel::Catastrophic => entries.push(WarningEntry::new(
            WarningLevel::Critical,
            "error_propagation.stability",
            3206,
            format!(
                "catastrophic instability detected (growth_factor={:e}, digits_lost={:.2})",
                stability.growth_factor, stability.significant_digits_lost
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?),
    }

    if !tracker.evidence.items.is_empty() {
        entries.push(WarningEntry::new(
            WarningLevel::Medium,
            "error_propagation.distortion",
            3207,
            format!(
                "{} distortion evidence items captured for replay review",
                tracker.evidence.items.len()
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?);
    }

    let total_count = entries.len() as u32;
    let min_level = min_warning_level(&entries);
    WarningSetSnapshot::new(entries, total_count, 0, min_level)
}

pub fn error_propagation_diagnostic_snapshot(
    tracker: &mut ErrorTracker,
    warning_snapshot: &WarningSetSnapshot,
    timestamp_us: i64,
    cpu_features: u32,
) -> RuntimeResult<DiagnosticSnapshot> {
    let _ = tracker.get_stability();
    DiagnosticSnapshot::new(
        timestamp_us,
        empty_fragmentation_stats(),
        1,
        1,
        warning_snapshot.total_count() as i32,
        warning_snapshot.warnings_by_level(),
        0,
        0,
        tracker.budget.operation_count as i64,
        cpu_features,
    )
}

pub fn execute_error_tracking_task(
    token: &CancellationToken,
    input_error: f64,
    relative_budget: f64,
    operations: &[TrackedScalarOperation],
) -> TaskOutcome<ErrorTrackingTaskReport> {
    execute_task(token, |token| {
        if relative_budget < 0.0 {
            return Err(error_propagation_error(
                "relative error budget must be non-negative",
            ));
        }
        if operations.is_empty() {
            return Err(error_propagation_error(
                "error tracking task requires at least one operation",
            ));
        }

        let mut tracker = ErrorTracker::new(input_error, relative_budget);
        for operation in operations {
            token.check()?;
            match *operation {
                TrackedScalarOperation::Add { a, b } => tracker.record_add(a, b, a + b),
                TrackedScalarOperation::Sub { a, b } => tracker.record_sub(a, b, a - b),
                TrackedScalarOperation::Mul { a, b } => tracker.record_mul(a, b, a * b),
                TrackedScalarOperation::Div { a, b } => {
                    if b == 0.0 {
                        return Err(error_propagation_error(
                            "division by zero is not permitted in tracked scalar operations",
                        )
                        .with_context("operation", "div"));
                    }
                    tracker.record_div(a, b, a / b);
                }
            }
        }

        let stability = tracker.get_stability().clone();
        Ok(ErrorTrackingTaskReport {
            total_operations: tracker.budget.operation_count as usize,
            budget_exceeded: tracker.budget.is_exceeded(),
            total_error: tracker.budget.total_error(),
            distortion_count: tracker.evidence.items.len(),
            cancellation_events: tracker.stability.cancellation_events,
            worst_condition: tracker.stability.worst_condition,
            stability_level: stability.level,
        })
    })
}

pub const ERROR_PROPAGATION_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/error_propagation_foundation_freeze.json");
pub const ERROR_PROPAGATION_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/error_propagation_foundation_contract.json");
pub const ERROR_PROPAGATION_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/error_propagation_result_object_pack.json");
pub const ERROR_PROPAGATION_DIAGNOSTIC_CACHE_PACK_JSON: &str =
    include_str!("../packages/error_propagation_diagnostic_cache_pack.json");
pub const ERROR_PROPAGATION_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/error_propagation_workflow_templates.json");
pub const ERROR_PROPAGATION_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../public_samples/error_propagation_public_samples.json");
pub const ERROR_PROPAGATION_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/error_propagation_workspace_entry.json");
pub const ERROR_PROPAGATION_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance_reports/error_propagation_foundation_freeze_regression.json");

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ErrorPropagationFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub object_kind: &'static str,
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ErrorPropagationWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub promoted_assets: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ErrorPropagationAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_name: &'static str,
    pub comparator: &'static str,
    pub threshold: i64,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ErrorPropagationWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub result_object_pack_asset: &'static str,
    pub diagnostic_cache_pack_asset: &'static str,
    pub acceptance_report_asset: &'static str,
    pub integration_targets: &'static [&'static str],
}

pub const ERROR_PROPAGATION_FORMAL_OBJECTS: [ErrorPropagationFormalObject; 5] = [
    ErrorPropagationFormalObject {
        object_id: "error_budget_table",
        display_name: "Error Budget Table",
        asset_path: "数值内核结果对象包/error_budget_table",
        object_kind: "budget_table",
        commitment_level: "public_mainline",
    },
    ErrorPropagationFormalObject {
        object_id: "condition_amplification_record",
        display_name: "Condition Amplification Record",
        asset_path: "数值内核结果对象包/condition_amplification_record",
        object_kind: "condition_record",
        commitment_level: "public_mainline",
    },
    ErrorPropagationFormalObject {
        object_id: "stability_diagnostic_card",
        display_name: "Stability Diagnostic Card",
        asset_path: "数值内核结果对象包/stability_diagnostic_card",
        object_kind: "stability_card",
        commitment_level: "public_mainline",
    },
    ErrorPropagationFormalObject {
        object_id: "distortion_evidence_pack",
        display_name: "Distortion Evidence Pack",
        asset_path: "误差与诊断缓存包/distortion_evidence_pack",
        object_kind: "evidence_pack",
        commitment_level: "public_mainline",
    },
    ErrorPropagationFormalObject {
        object_id: "error_propagation_tracker",
        display_name: "Error Propagation Tracker",
        asset_path: "误差与诊断缓存包/error_propagation_tracker",
        object_kind: "aggregated_tracker",
        commitment_level: "public_mainline",
    },
];

pub const ERROR_PROPAGATION_REQUIRED_WORKFLOWS: [ErrorPropagationWorkflowContract; 3] = [
    ErrorPropagationWorkflowContract {
        workflow_id: "algorithm_error_budgeting",
        display_name: "算法选型与误差预算配置",
        required_objects: &[
            "error_budget_table",
            "condition_amplification_record",
            "stability_diagnostic_card",
        ],
        promoted_assets: &[
            "数值内核结果对象包/error_budget_table",
            "templates/error_budget_review_template",
        ],
    },
    ErrorPropagationWorkflowContract {
        workflow_id: "stability_diagnosis_replay",
        display_name: "误差传播与稳定性诊断 科研复现实验",
        required_objects: &[
            "condition_amplification_record",
            "stability_diagnostic_card",
            "distortion_evidence_pack",
        ],
        promoted_assets: &[
            "误差与诊断缓存包/distortion_evidence_pack",
            "templates/stability_replay_template",
        ],
    },
    ErrorPropagationWorkflowContract {
        workflow_id: "result_distortion_review",
        display_name: "结果解释与误差可视化复盘",
        required_objects: &[
            "stability_diagnostic_card",
            "distortion_evidence_pack",
            "error_propagation_tracker",
        ],
        promoted_assets: &[
            "误差与诊断缓存包/error_propagation_tracker",
            "public_samples/error_propagation_public_samples",
        ],
    },
];

pub const ERROR_PROPAGATION_ACCEPTANCE_GATES: [ErrorPropagationAcceptanceGate; 3] = [
    ErrorPropagationAcceptanceGate {
        gate_id: "frozen_formal_object_count_gate",
        dimension: "functional_completeness",
        metric_name: "aligned_formal_object_count",
        comparator: "eq",
        threshold: 5,
    },
    ErrorPropagationAcceptanceGate {
        gate_id: "ill_condition_detection_gate",
        dimension: "numerical_stability",
        metric_name: "condition_number_floor",
        comparator: "gte",
        threshold: 100000000,
    },
    ErrorPropagationAcceptanceGate {
        gate_id: "tracker_capture_budget_gate",
        dimension: "performance_ceiling",
        metric_name: "tracker_capture_ns",
        comparator: "lte",
        threshold: 20000000,
    },
];

pub const ERROR_PROPAGATION_WORKSPACE_ENTRY: ErrorPropagationWorkspaceEntry =
    ErrorPropagationWorkspaceEntry {
        entry_id: "workspace_entry.numeric_error_propagation",
        asset_path: "rsrc/hala-numeric/workspace_entry/error_propagation_workspace_entry.json",
        result_object_pack_asset:
            "rsrc/hala-numeric/packages/error_propagation_result_object_pack.json",
        diagnostic_cache_pack_asset:
            "rsrc/hala-numeric/packages/error_propagation_diagnostic_cache_pack.json",
        acceptance_report_asset:
            "rsrc/hala-numeric/acceptance_reports/error_propagation_foundation_freeze_regression.json",
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
    };

pub fn error_propagation_foundation_freeze_json() -> &'static str {
    ERROR_PROPAGATION_FOUNDATION_FREEZE_JSON
}

pub fn error_propagation_foundation_contract_json() -> &'static str {
    ERROR_PROPAGATION_FOUNDATION_CONTRACT_JSON
}

pub fn error_propagation_result_object_pack_json() -> &'static str {
    ERROR_PROPAGATION_RESULT_OBJECT_PACK_JSON
}

pub fn error_propagation_diagnostic_cache_pack_json() -> &'static str {
    ERROR_PROPAGATION_DIAGNOSTIC_CACHE_PACK_JSON
}

pub fn error_propagation_template_bundle_json() -> &'static str {
    ERROR_PROPAGATION_TEMPLATE_BUNDLE_JSON
}

pub fn error_propagation_public_samples_json() -> &'static str {
    ERROR_PROPAGATION_PUBLIC_SAMPLES_JSON
}

pub fn error_propagation_workspace_entry_json() -> &'static str {
    ERROR_PROPAGATION_WORKSPACE_ENTRY_JSON
}

pub fn error_propagation_acceptance_report_json() -> &'static str {
    ERROR_PROPAGATION_ACCEPTANCE_REPORT_JSON
}

pub fn error_propagation_formal_objects() -> &'static [ErrorPropagationFormalObject] {
    &ERROR_PROPAGATION_FORMAL_OBJECTS
}

pub fn error_propagation_required_workflows() -> &'static [ErrorPropagationWorkflowContract] {
    &ERROR_PROPAGATION_REQUIRED_WORKFLOWS
}

pub fn error_propagation_acceptance_gates() -> &'static [ErrorPropagationAcceptanceGate] {
    &ERROR_PROPAGATION_ACCEPTANCE_GATES
}

pub fn error_propagation_workspace_entry() -> &'static ErrorPropagationWorkspaceEntry {
    &ERROR_PROPAGATION_WORKSPACE_ENTRY
}

// ── Tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    // ── ErrorBudget ──

    #[test]
    fn budget_new_zero_errors() {
        let b = ErrorBudget::new(1e-10, 1e-6);
        assert_eq!(b.roundoff_error, 0.0);
        assert_eq!(b.truncation_error, 0.0);
        assert_eq!(b.cancellation_error, 0.0);
        assert_eq!(b.operation_count, 0);
    }

    #[test]
    fn budget_total_and_exceeded() {
        let mut b = ErrorBudget::new(1.0, 0.5);
        b.add_roundoff(0.1);
        b.add_truncation(0.2);
        b.add_cancellation(0.3);
        assert!((b.total_error() - 1.6).abs() < 1e-12);
        assert!(b.is_exceeded());
        assert_eq!(b.operation_count, 3);
    }

    #[test]
    fn budget_not_exceeded() {
        let mut b = ErrorBudget::new(1.0, 10.0);
        b.add_roundoff(1e-15);
        assert!(!b.is_exceeded());
    }

    // ── ConditionRecord ──

    #[test]
    fn eval_condition_identity() {
        let x = 2.0_f64;
        let delta = 1e-7;
        let rec = eval_condition(x, x + delta, x, x + delta, "identity", 100.0);
        assert!((rec.condition_number - 1.0).abs() < 0.01);
        assert!(!rec.is_ill_conditioned);
    }

    #[test]
    fn eval_condition_ill_conditioned() {
        let x = 2.0_f64;
        let delta = 1e-7;
        let fx = x.powi(10);
        let fx_d = (x + delta).powi(10);
        let rec = eval_condition(fx, fx_d, x, x + delta, "x^10", 5.0);
        assert!(rec.condition_number > 5.0);
        assert!(rec.is_ill_conditioned);
    }

    // ── StabilityLevel ──

    #[test]
    fn stability_level_classification() {
        assert_eq!(
            StabilityLevel::from_metrics(1.5, 1.0),
            StabilityLevel::Stable
        );
        assert_eq!(
            StabilityLevel::from_metrics(5.0, 3.0),
            StabilityLevel::Marginal
        );
        assert_eq!(
            StabilityLevel::from_metrics(100.0, 6.0),
            StabilityLevel::Unstable
        );
        assert_eq!(
            StabilityLevel::from_metrics(2000.0, 10.0),
            StabilityLevel::Catastrophic
        );
    }

    // ── StabilityCard ──

    #[test]
    fn stability_card_new_defaults() {
        let card = StabilityCard::new();
        assert_eq!(card.level, StabilityLevel::Stable);
        assert_eq!(card.total_operations, 0);
        assert_eq!(card.cancellation_events, 0);
    }

    #[test]
    fn stability_card_record_and_finalize() {
        let mut card = StabilityCard::new();
        for _ in 0..10 {
            card.record_operation(f64::EPSILON * 1e3, f64::EPSILON, 2.0);
        }
        card.finalize();
        assert_eq!(card.total_operations, 10);
        assert!(card.worst_condition >= 2.0);
    }

    // ── DistortionPack ──

    #[test]
    fn distortion_pack_record() {
        let mut pack = DistortionPack::new();
        pack.record(1.0, 1.001, "test");
        assert_eq!(pack.items.len(), 1);
        let ev = &pack.items[0];
        assert!((ev.magnitude - 0.001).abs() < 1e-12);
        assert_eq!(ev.cause, "test");
    }

    #[test]
    fn distortion_pack_digits_lost() {
        let mut pack = DistortionPack::new();
        // magnitude=1, original=1e6 → ratio=1e-6 → digits_lost=6
        pack.record(1e6, 1e6 + 1.0, "precision loss");
        assert_eq!(pack.items[0].digits_lost, 6);
    }

    // ── detect_cancellation_f64 ──

    #[test]
    fn cancellation_detected() {
        let a = 1_000_000.0_f64;
        let b = 999_999.0_f64;
        let result = a - b; // = 1.0, ratio = 1e-6 → 6 digits lost
        let digits = detect_cancellation_f64(a, b, result);
        assert!(digits.is_some());
        assert_eq!(digits.unwrap(), 6);
    }

    #[test]
    fn cancellation_not_detected_large_result() {
        let a = 1.0_f64;
        let b = 0.5_f64;
        let result = a - b; // = 0.5, ratio = 0.5 < 1 but only 0.3 digits → None
                            // ratio = 0.5/1.0 = 0.5 → -log10(0.5) ≈ 0.3 → floor = 0 → None
        assert!(detect_cancellation_f64(a, b, result).is_none());
    }

    #[test]
    fn cancellation_zero_result() {
        let a = 1.0_f64;
        let b = 1.0_f64;
        let result = a - b; // = 0.0, ratio = 0 → None
        assert!(detect_cancellation_f64(a, b, result).is_none());
    }

    // ── significant_digits_f64 ──

    #[test]
    fn significant_digits_normal() {
        let d = significant_digits_f64(1.23456789);
        assert!(d >= 15);
    }

    #[test]
    fn significant_digits_zero() {
        assert_eq!(significant_digits_f64(0.0), 0);
    }

    #[test]
    fn significant_digits_nan() {
        assert_eq!(significant_digits_f64(f64::NAN), 0);
    }

    // ── estimate_condition_number ──

    #[test]
    fn condition_number_linear() {
        let kappa = estimate_condition_number(|x| x, 2.0);
        assert!((kappa - 1.0).abs() < 0.01);
    }

    #[test]
    fn condition_number_square() {
        // f(x) = x^2 → κ = 2
        let kappa = estimate_condition_number(|x| x * x, 3.0);
        assert!((kappa - 2.0).abs() < 0.01);
    }

    #[test]
    fn condition_number_cube() {
        // f(x) = x^3 → κ = 3
        let kappa = estimate_condition_number(|x| x * x * x, 2.0);
        assert!((kappa - 3.0).abs() < 0.05);
    }

    #[test]
    fn condition_number_zero_crossing_escalates() {
        let kappa = estimate_condition_number(|x| x, 0.0);
        assert!(kappa.is_infinite());
    }

    // ── ErrorTracker ──

    #[test]
    fn tracker_add_no_cancellation() {
        let mut t = ErrorTracker::new(1e-15, 1e-10);
        t.record_add(1.0, 2.0, 3.0);
        assert_eq!(t.budget.operation_count, 1);
        assert_eq!(t.stability.cancellation_events, 0);
    }

    #[test]
    fn tracker_sub_cancellation() {
        let mut t = ErrorTracker::new(1e-15, 1e-10);
        let a = 1_000_000.0_f64;
        let b = 999_999.0_f64;
        t.record_sub(a, b, a - b);
        assert!(t.stability.cancellation_events > 0);
    }

    #[test]
    fn tracker_mul_div() {
        let mut t = ErrorTracker::new(1e-15, 1.0);
        t.record_mul(3.0, 4.0, 12.0);
        t.record_div(12.0, 4.0, 3.0);
        assert_eq!(t.budget.operation_count, 2);
    }

    #[test]
    fn tracker_get_stability_returns_card() {
        let mut t = ErrorTracker::new(1e-15, 1.0);
        t.record_add(1.0, 1.0, 2.0);
        let card = t.get_stability();
        assert!(card.total_operations >= 1);
    }

    #[test]
    fn tracker_disabled() {
        let mut t = ErrorTracker::new(0.0, 1.0);
        t.enabled = false;
        t.record_add(1.0, 2.0, 3.0);
        t.record_sub(5.0, 3.0, 2.0);
        assert_eq!(t.budget.operation_count, 0);
        assert_eq!(t.stability.total_operations, 0);
    }

    #[test]
    fn warning_snapshot_promotes_budget_and_stability_signals() {
        let mut tracker = ErrorTracker::new(1.0, 0.01);
        tracker.record_sub(1_000_000.0, 999_999.0, 1.0);
        tracker.budget.add_roundoff(1.0);

        let snapshot =
            error_propagation_warning_snapshot(&mut tracker, 321).expect("warning snapshot");
        assert!(snapshot.total_count() >= 2);
        assert!(snapshot
            .entries()
            .iter()
            .any(|entry| entry.domain() == "error_propagation.budget"));
        assert!(snapshot
            .entries()
            .iter()
            .any(|entry| entry.domain() == "error_propagation.cancellation"));
    }

    #[test]
    fn diagnostic_snapshot_routes_tracker_state_into_runtime_surface() {
        let mut tracker = ErrorTracker::new(1.0, 0.5);
        tracker.record_add(1.0, 2.0, 3.0);
        let warnings =
            error_propagation_warning_snapshot(&mut tracker, 654).expect("warning snapshot");
        let snapshot = error_propagation_diagnostic_snapshot(&mut tracker, &warnings, 654, 0x24)
            .expect("diagnostic snapshot");
        assert_eq!(snapshot.total_warnings(), warnings.total_count() as i32);
        assert_eq!(snapshot.cpu_features(), 0x24);
        assert_eq!(snapshot.uptime_us(), tracker.budget.operation_count as i64);
    }

    #[test]
    fn error_tracking_task_executes_through_runtime_boundary() {
        let token = CancellationToken::new();
        let operations = vec![
            TrackedScalarOperation::Add { a: 1.0, b: 2.0 },
            TrackedScalarOperation::Sub {
                a: 1_000_000.0,
                b: 999_999.0,
            },
        ];

        match execute_error_tracking_task(&token, 1.0, 0.1, &operations) {
            TaskOutcome::Success(report) => {
                assert_eq!(report.total_operations, 2);
                assert!(report.cancellation_events > 0);
                assert!(report.total_error > 0.0);
            }
            other => panic!("unexpected task outcome: {other:?}"),
        }
    }

    #[test]
    fn error_tracking_task_rejects_division_by_zero() {
        let token = CancellationToken::new();
        let operations = vec![TrackedScalarOperation::Div { a: 1.0, b: 0.0 }];

        match execute_error_tracking_task(&token, 1.0, 0.1, &operations) {
            TaskOutcome::Error(error) => assert_eq!(error.code(), ErrorCode::InvalidArgument),
            other => panic!("unexpected task outcome: {other:?}"),
        }
    }

    #[test]
    fn error_propagation_assets_and_formal_objects_are_exposed() {
        assert_eq!(error_propagation_formal_objects().len(), 5);
        assert!(error_propagation_required_workflows()
            .iter()
            .any(|workflow| workflow.workflow_id == "algorithm_error_budgeting"));
        assert!(error_propagation_acceptance_gates()
            .iter()
            .any(|gate| gate.gate_id == "tracker_capture_budget_gate"));
        assert!(error_propagation_foundation_contract_json()
            .contains("\"document_id\": \"error_propagation_foundation_contract\""));
        assert!(error_propagation_workspace_entry_json()
            .contains("workspace_entry.numeric_error_propagation"));
        assert!(error_propagation_acceptance_report_json().contains("\"passed\": true"));
    }
}
