//! Float-model foundation contracts and core IEEE 754 helpers for HaLa numeric.

use hala_runtime::{
    execute_task, CancellationToken, DeviceRuntimeStats, DiagnosticSnapshot, ErrorCode,
    FragmentationStats, RuntimeError, RuntimeResult, TaskOutcome, WarningEntry, WarningLevel,
    WarningSetSnapshot,
};
use std::{
    fs, io,
    path::{Path, PathBuf},
    sync::atomic::{AtomicU64, Ordering},
};

static FLOAT_MODEL_LOGICAL_NS: AtomicU64 = AtomicU64::new(1);

fn next_logical_timestamp_ns() -> u64 {
    FLOAT_MODEL_LOGICAL_NS.fetch_add(1, Ordering::Relaxed)
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum FloatClass {
    Normal,
    Subnormal,
    Zero,
    Infinite,
    QuietNaN,
    SignalingNaN,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct PrecisionFamily {
    pub name: &'static str,
    pub total_bits: u32,
    pub mantissa_bits: u32,
    pub exponent_bits: u32,
    pub exponent_bias: i32,
    pub epsilon: f64,
    pub min_positive: f64,
    pub min_normal: f64,
    pub max_finite: f64,
    pub radix: u32,
    pub proxy_declaration: bool,
}

impl PrecisionFamily {
    pub const fn significand_bits(&self) -> u32 {
        self.mantissa_bits + 1
    }

    pub const fn is_native_declaration(&self) -> bool {
        !self.proxy_declaration
    }
}

pub const PRECISION_F32: PrecisionFamily = PrecisionFamily {
    name: "float32",
    total_bits: 32,
    mantissa_bits: 23,
    exponent_bits: 8,
    exponent_bias: 127,
    epsilon: f32::EPSILON as f64,
    min_positive: f32::from_bits(1) as f64,
    min_normal: f32::MIN_POSITIVE as f64,
    max_finite: f32::MAX as f64,
    radix: 2,
    proxy_declaration: false,
};

pub const PRECISION_F64: PrecisionFamily = PrecisionFamily {
    name: "float64",
    total_bits: 64,
    mantissa_bits: 52,
    exponent_bits: 11,
    exponent_bias: 1023,
    epsilon: f64::EPSILON,
    min_positive: f64::from_bits(1),
    min_normal: f64::MIN_POSITIVE,
    max_finite: f64::MAX,
    radix: 2,
    proxy_declaration: false,
};

pub const PRECISION_F80: PrecisionFamily = PrecisionFamily {
    name: "float80",
    total_bits: 80,
    mantissa_bits: 63,
    exponent_bits: 15,
    exponent_bias: 16383,
    epsilon: 1.0842021724855044e-19,
    min_positive: 0.0,
    min_normal: 0.0,
    max_finite: f64::INFINITY,
    radix: 2,
    proxy_declaration: true,
};

pub const PRECISION_F128: PrecisionFamily = PrecisionFamily {
    name: "float128",
    total_bits: 128,
    mantissa_bits: 112,
    exponent_bits: 15,
    exponent_bias: 16383,
    epsilon: 1.9259299443872358e-34,
    min_positive: 0.0,
    min_normal: 0.0,
    max_finite: f64::INFINITY,
    radix: 2,
    proxy_declaration: true,
};

pub fn precision_family_declaration(name: &str) -> Option<&'static PrecisionFamily> {
    match name {
        "float32" => Some(&PRECISION_F32),
        "float64" => Some(&PRECISION_F64),
        "float80" => Some(&PRECISION_F80),
        "float128" => Some(&PRECISION_F128),
        _ => None,
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum WidePrecisionLane {
    DD,
    QD,
    Arbitrary,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct NativeWidePrecisionDescriptor {
    pub family: PrecisionFamily,
    pub backing_precision: WidePrecisionLane,
    pub native_roundtrip_ready: bool,
    pub surface_range_proxy: bool,
    pub min_subnormal_exp2: i32,
    pub min_normal_exp2: i32,
    pub max_finite_exp2: i32,
}

pub const NATIVE_WIDE_F80: NativeWidePrecisionDescriptor = NativeWidePrecisionDescriptor {
    family: PRECISION_F80,
    backing_precision: WidePrecisionLane::DD,
    native_roundtrip_ready: true,
    surface_range_proxy: true,
    min_subnormal_exp2: -16445,
    min_normal_exp2: -16382,
    max_finite_exp2: 16383,
};

pub const NATIVE_WIDE_F128: NativeWidePrecisionDescriptor = NativeWidePrecisionDescriptor {
    family: PRECISION_F128,
    backing_precision: WidePrecisionLane::QD,
    native_roundtrip_ready: false,
    surface_range_proxy: true,
    min_subnormal_exp2: -16494,
    min_normal_exp2: -16382,
    max_finite_exp2: 16383,
};

pub fn native_wide_precision_descriptor(
    name: &str,
) -> Option<&'static NativeWidePrecisionDescriptor> {
    match name {
        "float80" => Some(&NATIVE_WIDE_F80),
        "float128" => Some(&NATIVE_WIDE_F128),
        _ => None,
    }
}

pub fn native_wide_precision_descriptors() -> &'static [NativeWidePrecisionDescriptor] {
    &[NATIVE_WIDE_F80, NATIVE_WIDE_F128]
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum RoundingMode {
    NearestEven,
    TowardZero,
    TowardPosInf,
    TowardNegInf,
    NearestAway,
}

impl Default for RoundingMode {
    fn default() -> Self {
        Self::NearestEven
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RoundingSnapshot {
    pub current_mode: RoundingMode,
    pub previous_mode: RoundingMode,
    pub timestamp_ns: u64,
    pub switch_count: u64,
    pub thread_local: bool,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum FpException {
    Invalid,
    DivisionByZero,
    Overflow,
    Underflow,
    Inexact,
}

impl FpException {
    pub const fn warning_code(self) -> i32 {
        match self {
            Self::Invalid => 3101,
            Self::DivisionByZero => 3102,
            Self::Overflow => 3103,
            Self::Underflow => 3104,
            Self::Inexact => 3105,
        }
    }

    pub const fn warning_level(self) -> WarningLevel {
        match self {
            Self::Invalid | Self::DivisionByZero | Self::Overflow => WarningLevel::High,
            Self::Underflow => WarningLevel::Medium,
            Self::Inexact => WarningLevel::Low,
        }
    }

    pub const fn label(self) -> &'static str {
        match self {
            Self::Invalid => "invalid",
            Self::DivisionByZero => "division_by_zero",
            Self::Overflow => "overflow",
            Self::Underflow => "underflow",
            Self::Inexact => "inexact",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct ExceptionRecord {
    pub count: u64,
    pub first_value_bits: u64,
    pub last_value_bits: u64,
    pub first_trigger_location: &'static str,
    pub first_trigger_ns: u64,
    pub last_trigger_ns: u64,
    pub ever_raised: bool,
}

impl ExceptionRecord {
    pub const fn new() -> Self {
        Self {
            count: 0,
            first_value_bits: 0,
            last_value_bits: 0,
            first_trigger_location: "",
            first_trigger_ns: 0,
            last_trigger_ns: 0,
            ever_raised: false,
        }
    }

    pub fn raise(&mut self, value: f64) {
        self.raise_with_context(
            value,
            "float_model.unspecified",
            next_logical_timestamp_ns(),
        );
    }

    pub fn raise_with_context(&mut self, value: f64, location: &'static str, timestamp_ns: u64) {
        let bits = value.to_bits();
        if !self.ever_raised {
            self.first_value_bits = bits;
            self.first_trigger_location = location;
            self.first_trigger_ns = timestamp_ns;
            self.ever_raised = true;
        }
        self.last_value_bits = bits;
        self.last_trigger_ns = timestamp_ns;
        self.count += 1;
    }

    pub fn clear(&mut self) {
        *self = Self::new();
    }

    pub fn first_value(&self) -> Option<f64> {
        if self.ever_raised {
            Some(f64::from_bits(self.first_value_bits))
        } else {
            None
        }
    }

    pub fn last_value(&self) -> Option<f64> {
        if self.ever_raised {
            Some(f64::from_bits(self.last_value_bits))
        } else {
            None
        }
    }

    pub fn first_location(&self) -> Option<&'static str> {
        if self.ever_raised {
            Some(self.first_trigger_location)
        } else {
            None
        }
    }
}

impl Default for ExceptionRecord {
    fn default() -> Self {
        Self::new()
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct ExceptionFlags {
    pub invalid: ExceptionRecord,
    pub division_by_zero: ExceptionRecord,
    pub overflow: ExceptionRecord,
    pub underflow: ExceptionRecord,
    pub inexact: ExceptionRecord,
}

impl ExceptionFlags {
    pub const fn new() -> Self {
        Self {
            invalid: ExceptionRecord::new(),
            division_by_zero: ExceptionRecord::new(),
            overflow: ExceptionRecord::new(),
            underflow: ExceptionRecord::new(),
            inexact: ExceptionRecord::new(),
        }
    }

    pub fn raise(&mut self, exception: FpException, value: f64) {
        match exception {
            FpException::Invalid => self.invalid.raise(value),
            FpException::DivisionByZero => self.division_by_zero.raise(value),
            FpException::Overflow => self.overflow.raise(value),
            FpException::Underflow => self.underflow.raise(value),
            FpException::Inexact => self.inexact.raise(value),
        }
    }

    pub fn test(&self, exception: FpException) -> bool {
        match exception {
            FpException::Invalid => self.invalid.ever_raised,
            FpException::DivisionByZero => self.division_by_zero.ever_raised,
            FpException::Overflow => self.overflow.ever_raised,
            FpException::Underflow => self.underflow.ever_raised,
            FpException::Inexact => self.inexact.ever_raised,
        }
    }

    pub fn clear(&mut self, exception: FpException) {
        match exception {
            FpException::Invalid => self.invalid.clear(),
            FpException::DivisionByZero => self.division_by_zero.clear(),
            FpException::Overflow => self.overflow.clear(),
            FpException::Underflow => self.underflow.clear(),
            FpException::Inexact => self.inexact.clear(),
        }
    }

    pub fn active_flags(&self) -> Vec<FpException> {
        let mut active = Vec::new();
        if self.invalid.ever_raised {
            active.push(FpException::Invalid);
        }
        if self.division_by_zero.ever_raised {
            active.push(FpException::DivisionByZero);
        }
        if self.overflow.ever_raised {
            active.push(FpException::Overflow);
        }
        if self.underflow.ever_raised {
            active.push(FpException::Underflow);
        }
        if self.inexact.ever_raised {
            active.push(FpException::Inexact);
        }
        active
    }

    pub fn diagnostic_tags(&self) -> &'static [&'static str] {
        &["runtime.error_model", "runtime.diagnostic_tags"]
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ExceptionTriggerEvidence {
    pub trigger_count: u64,
    pub first_trigger_value: Option<f64>,
    pub last_trigger_value: Option<f64>,
    pub first_trigger_location: Option<&'static str>,
    pub first_trigger_ns: u64,
    pub last_trigger_ns: u64,
}

impl From<&ExceptionRecord> for ExceptionTriggerEvidence {
    fn from(record: &ExceptionRecord) -> Self {
        Self {
            trigger_count: record.count,
            first_trigger_value: record.first_value(),
            last_trigger_value: record.last_value(),
            first_trigger_location: record.first_location(),
            first_trigger_ns: record.first_trigger_ns,
            last_trigger_ns: record.last_trigger_ns,
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ExceptionFlagRecordArchive {
    pub object_id: &'static str,
    pub asset_path: &'static str,
    pub active_flags: Vec<FpException>,
    pub invalid: ExceptionTriggerEvidence,
    pub division_by_zero: ExceptionTriggerEvidence,
    pub overflow: ExceptionTriggerEvidence,
    pub underflow: ExceptionTriggerEvidence,
    pub inexact: ExceptionTriggerEvidence,
    pub diagnostic_tags: Vec<&'static str>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ReferenceComparison {
    pub computed: f64,
    pub reference: f64,
    pub absolute_error: f64,
    pub relative_error: f64,
    pub ulp_error: u64,
    pub tolerance_abs: f64,
    pub tolerance_rel: f64,
    pub tolerance_ulp: u64,
    pub within_abs_tol: bool,
    pub within_rel_tol: bool,
    pub within_ulp_tol: bool,
    pub both_nan: bool,
    pub both_inf: bool,
    pub passed: bool,
    pub within_tolerance: bool,
    pub interpretation: String,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ReferenceComparisonArchive {
    pub object_id: &'static str,
    pub asset_path: &'static str,
    pub diagnostic_tags: Vec<&'static str>,
    pub comparison: ReferenceComparison,
}

#[derive(Debug, Clone, PartialEq)]
pub struct FloatEnvironment {
    pub precision: PrecisionFamily,
    pub rounding_mode: RoundingMode,
    pub previous_rounding_mode: RoundingMode,
    pub round_switch_count: u64,
    pub exceptions: ExceptionFlags,
}

impl FloatEnvironment {
    pub fn default_f64() -> Self {
        Self {
            precision: PRECISION_F64,
            rounding_mode: RoundingMode::NearestEven,
            previous_rounding_mode: RoundingMode::NearestEven,
            round_switch_count: 0,
            exceptions: ExceptionFlags::new(),
        }
    }

    pub fn default_f32() -> Self {
        Self {
            precision: PRECISION_F32,
            rounding_mode: RoundingMode::NearestEven,
            previous_rounding_mode: RoundingMode::NearestEven,
            round_switch_count: 0,
            exceptions: ExceptionFlags::new(),
        }
    }

    pub fn save_rounding_snapshot(&self) -> RoundingSnapshot {
        RoundingSnapshot {
            current_mode: self.rounding_mode,
            previous_mode: self.previous_rounding_mode,
            timestamp_ns: next_logical_timestamp_ns(),
            switch_count: self.round_switch_count,
            thread_local: true,
        }
    }

    pub fn set_rounding_mode(&mut self, mode: RoundingMode) -> RoundingSnapshot {
        let snapshot = self.save_rounding_snapshot();
        if mode != self.rounding_mode {
            self.previous_rounding_mode = self.rounding_mode;
            self.rounding_mode = mode;
            self.round_switch_count = self.round_switch_count.saturating_add(1);
        }
        snapshot
    }

    pub fn restore_rounding_mode(&mut self, snapshot: &RoundingSnapshot) {
        self.rounding_mode = snapshot.current_mode;
        self.previous_rounding_mode = snapshot.previous_mode;
        self.round_switch_count = snapshot.switch_count;
    }

    pub fn exception_flag_record_archive(&self) -> ExceptionFlagRecordArchive {
        ExceptionFlagRecordArchive {
            object_id: "exception_flag_record",
            asset_path: "数值内核结果对象包/exception_flag_record",
            active_flags: self.exceptions.active_flags(),
            invalid: ExceptionTriggerEvidence::from(&self.exceptions.invalid),
            division_by_zero: ExceptionTriggerEvidence::from(&self.exceptions.division_by_zero),
            overflow: ExceptionTriggerEvidence::from(&self.exceptions.overflow),
            underflow: ExceptionTriggerEvidence::from(&self.exceptions.underflow),
            inexact: ExceptionTriggerEvidence::from(&self.exceptions.inexact),
            diagnostic_tags: self.exceptions.diagnostic_tags().to_vec(),
        }
    }
}

impl Default for FloatEnvironment {
    fn default() -> Self {
        Self::default_f64()
    }
}

pub fn fp_classify_f32(value: f32) -> FloatClass {
    let bits = value.to_bits();
    let exponent = (bits >> 23) & 0xff;
    let mantissa = bits & 0x7f_ffff;
    match (exponent, mantissa) {
        (0, 0) => FloatClass::Zero,
        (0, _) => FloatClass::Subnormal,
        (0xff, 0) => FloatClass::Infinite,
        (0xff, m) if m & 0x40_0000 != 0 => FloatClass::QuietNaN,
        (0xff, _) => FloatClass::SignalingNaN,
        _ => FloatClass::Normal,
    }
}

pub fn fp_classify_f64(value: f64) -> FloatClass {
    let bits = value.to_bits();
    let exponent = (bits >> 52) & 0x7ff;
    let mantissa = bits & 0x000f_ffff_ffff_ffff;
    match (exponent, mantissa) {
        (0, 0) => FloatClass::Zero,
        (0, _) => FloatClass::Subnormal,
        (0x7ff, 0) => FloatClass::Infinite,
        (0x7ff, m) if m & 0x0008_0000_0000_0000 != 0 => FloatClass::QuietNaN,
        (0x7ff, _) => FloatClass::SignalingNaN,
        _ => FloatClass::Normal,
    }
}

pub fn ulp_distance_f32(a: f32, b: f32) -> u32 {
    if a.is_nan() || b.is_nan() {
        return u32::MAX;
    }
    let to_ordered = |value: f32| -> i32 {
        let bits = value.to_bits() as i32;
        if bits < 0 {
            i32::MIN - bits
        } else {
            bits
        }
    };
    to_ordered(a).wrapping_sub(to_ordered(b)).unsigned_abs()
}

pub fn ulp_distance_f64(a: f64, b: f64) -> u64 {
    if a.is_nan() || b.is_nan() {
        return u64::MAX;
    }
    let to_ordered = |value: f64| -> i64 {
        let bits = value.to_bits() as i64;
        if bits < 0 {
            i64::MIN - bits
        } else {
            bits
        }
    };
    to_ordered(a).wrapping_sub(to_ordered(b)).unsigned_abs()
}

pub fn next_up_f64(value: f64) -> f64 {
    if value.is_nan() || value == f64::INFINITY {
        return value;
    }
    let bits = value.to_bits();
    if value >= 0.0 || bits == 0x8000_0000_0000_0000 {
        if bits == 0x8000_0000_0000_0000 {
            f64::from_bits(1)
        } else {
            f64::from_bits(bits + 1)
        }
    } else {
        f64::from_bits(bits - 1)
    }
}

pub fn next_down_f64(value: f64) -> f64 {
    -next_up_f64(-value)
}

fn reference_interpretation(
    within_abs_tol: bool,
    within_rel_tol: bool,
    within_ulp_tol: bool,
    both_nan: bool,
    both_inf: bool,
) -> String {
    if both_nan {
        return "comparison passes because both values are NaN under the frozen archive policy"
            .to_string();
    }
    if both_inf {
        return "comparison passes because both values are same-sign infinity under the frozen archive policy"
            .to_string();
    }
    if within_abs_tol && within_rel_tol && within_ulp_tol {
        "comparison passes only when abs, rel, and ulp gates all pass".to_string()
    } else {
        let mut failed = Vec::new();
        if !within_abs_tol {
            failed.push("abs");
        }
        if !within_rel_tol {
            failed.push("rel");
        }
        if !within_ulp_tol {
            failed.push("ulp");
        }
        format!(
            "comparison fails because {} gate(s) exceeded the frozen archive policy",
            failed.join(", ")
        )
    }
}

pub fn reference_compare_with_policy_f64(
    computed: f64,
    reference: f64,
    tolerance_abs: f64,
    tolerance_rel: f64,
    tolerance_ulp: u64,
) -> ReferenceComparison {
    if computed.is_nan() || reference.is_nan() {
        let paired_nan = computed.is_nan() && reference.is_nan();
        return ReferenceComparison {
            computed,
            reference,
            absolute_error: if paired_nan { 0.0 } else { f64::INFINITY },
            relative_error: if paired_nan { 0.0 } else { f64::INFINITY },
            ulp_error: if paired_nan { 0 } else { u64::MAX },
            tolerance_abs,
            tolerance_rel,
            tolerance_ulp,
            within_abs_tol: paired_nan,
            within_rel_tol: paired_nan,
            within_ulp_tol: paired_nan,
            both_nan: paired_nan,
            both_inf: false,
            passed: paired_nan,
            within_tolerance: paired_nan,
            interpretation: reference_interpretation(
                paired_nan, paired_nan, paired_nan, paired_nan, false,
            ),
        };
    }

    if computed.is_infinite() || reference.is_infinite() {
        let same_sign_infinity = computed.is_infinite()
            && reference.is_infinite()
            && computed.is_sign_positive() == reference.is_sign_positive();
        return ReferenceComparison {
            computed,
            reference,
            absolute_error: if same_sign_infinity {
                0.0
            } else {
                f64::INFINITY
            },
            relative_error: if same_sign_infinity {
                0.0
            } else {
                f64::INFINITY
            },
            ulp_error: if same_sign_infinity { 0 } else { u64::MAX },
            tolerance_abs,
            tolerance_rel,
            tolerance_ulp,
            within_abs_tol: same_sign_infinity,
            within_rel_tol: same_sign_infinity,
            within_ulp_tol: same_sign_infinity,
            both_nan: false,
            both_inf: same_sign_infinity,
            passed: same_sign_infinity,
            within_tolerance: same_sign_infinity,
            interpretation: reference_interpretation(
                same_sign_infinity,
                same_sign_infinity,
                same_sign_infinity,
                false,
                same_sign_infinity,
            ),
        };
    }

    let absolute_error = (computed - reference).abs();
    let relative_error = if reference == 0.0 {
        if computed == 0.0 {
            0.0
        } else {
            f64::INFINITY
        }
    } else {
        absolute_error / reference.abs()
    };
    let within_abs_tol = absolute_error <= tolerance_abs;
    let within_rel_tol = relative_error <= tolerance_rel;
    let ulp_error = ulp_distance_f64(computed, reference);
    let within_ulp_tol = ulp_error <= tolerance_ulp;
    let passed = within_abs_tol && within_rel_tol && within_ulp_tol;
    ReferenceComparison {
        computed,
        reference,
        absolute_error,
        relative_error,
        ulp_error,
        tolerance_abs,
        tolerance_rel,
        tolerance_ulp,
        within_abs_tol,
        within_rel_tol,
        within_ulp_tol,
        both_nan: false,
        both_inf: false,
        passed,
        within_tolerance: passed,
        interpretation: reference_interpretation(
            within_abs_tol,
            within_rel_tol,
            within_ulp_tol,
            false,
            false,
        ),
    }
}

pub fn reference_compare_f64(computed: f64, reference: f64, tolerance: f64) -> ReferenceComparison {
    reference_compare_with_policy_f64(computed, reference, tolerance, tolerance, 4)
}

impl ReferenceComparison {
    pub fn to_archive(&self) -> ReferenceComparisonArchive {
        ReferenceComparisonArchive {
            object_id: "reference_comparison_archive",
            asset_path: "数值内核结果对象包/reference_comparison_archive",
            diagnostic_tags: vec![
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
                "numeric.special_function_core",
            ],
            comparison: self.clone(),
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ReferenceCompareRequest {
    pub label: String,
    pub computed: f64,
    pub reference: f64,
    pub tolerance_abs: f64,
    pub tolerance_rel: f64,
    pub tolerance_ulp: u64,
}

impl ReferenceCompareRequest {
    pub fn new(label: impl Into<String>, computed: f64, reference: f64, tolerance: f64) -> Self {
        Self::with_policy(label, computed, reference, tolerance, tolerance, 4)
    }

    pub fn with_policy(
        label: impl Into<String>,
        computed: f64,
        reference: f64,
        tolerance_abs: f64,
        tolerance_rel: f64,
        tolerance_ulp: u64,
    ) -> Self {
        Self {
            label: label.into(),
            computed,
            reference,
            tolerance_abs,
            tolerance_rel,
            tolerance_ulp,
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ReferenceCompareBatchFormalContext {
    pub precision_family: PrecisionFamily,
    pub rounding_snapshot: RoundingSnapshot,
    pub exception_flag_record: ExceptionFlagRecordArchive,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ReferenceCompareBatch {
    pub request_count: usize,
    pub passed_count: usize,
    pub failed_count: usize,
    pub worst_case_label: String,
    pub worst_absolute_error: f64,
    pub worst_relative_error: f64,
    pub worst_ulp_error: u64,
    pub formal_context: ReferenceCompareBatchFormalContext,
    pub comparisons: Vec<ReferenceComparison>,
    pub archives: Vec<ReferenceComparisonArchive>,
}

fn float_model_error(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message).with_context("component", "float_model")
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

fn push_exception_warning(
    entries: &mut Vec<WarningEntry>,
    exception: FpException,
    record: &ExceptionRecord,
    timestamp_us: i64,
) -> RuntimeResult<()> {
    if !record.ever_raised {
        return Ok(());
    }
    let first = record.first_value().unwrap_or(0.0);
    let last = record.last_value().unwrap_or(0.0);
    entries.push(WarningEntry::new(
        exception.warning_level(),
        "float_model.exception",
        exception.warning_code(),
        format!(
            "{} raised {} times (first={first:e}, last={last:e})",
            exception.label(),
            record.count
        ),
        file!(),
        line!() as i32,
        timestamp_us,
    )?);
    Ok(())
}

pub fn float_model_warning_snapshot(
    environment: &FloatEnvironment,
    timestamp_us: i64,
) -> RuntimeResult<WarningSetSnapshot> {
    let mut entries = Vec::new();

    if environment.precision.proxy_declaration {
        entries.push(WarningEntry::new(
            WarningLevel::Medium,
            "float_model.precision",
            3001,
            format!(
                "{} is currently a proxy declaration and must be backed by a promoted runtime lane",
                environment.precision.name
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?);
    }

    if environment.rounding_mode != RoundingMode::NearestEven {
        entries.push(WarningEntry::new(
            WarningLevel::Low,
            "float_model.rounding",
            3002,
            format!(
                "non-default rounding mode {:?} is active (switches={})",
                environment.rounding_mode, environment.round_switch_count
            ),
            file!(),
            line!() as i32,
            timestamp_us,
        )?);
    }

    push_exception_warning(
        &mut entries,
        FpException::Invalid,
        &environment.exceptions.invalid,
        timestamp_us,
    )?;
    push_exception_warning(
        &mut entries,
        FpException::DivisionByZero,
        &environment.exceptions.division_by_zero,
        timestamp_us,
    )?;
    push_exception_warning(
        &mut entries,
        FpException::Overflow,
        &environment.exceptions.overflow,
        timestamp_us,
    )?;
    push_exception_warning(
        &mut entries,
        FpException::Underflow,
        &environment.exceptions.underflow,
        timestamp_us,
    )?;
    push_exception_warning(
        &mut entries,
        FpException::Inexact,
        &environment.exceptions.inexact,
        timestamp_us,
    )?;

    let total_count = entries.len() as u32;
    let min_level = min_warning_level(&entries);
    WarningSetSnapshot::new(entries, total_count, 0, min_level)
}

pub fn float_model_diagnostic_snapshot(
    environment: &FloatEnvironment,
    warning_snapshot: &WarningSetSnapshot,
    timestamp_us: i64,
    cpu_features: u32,
) -> RuntimeResult<DiagnosticSnapshot> {
    DiagnosticSnapshot::new(
        timestamp_us,
        empty_fragmentation_stats(),
        1,
        1,
        warning_snapshot.total_count() as i32,
        warning_snapshot.warnings_by_level(),
        0,
        0,
        environment.round_switch_count as i64,
        cpu_features,
    )
}

pub fn execute_reference_compare_batch(
    token: &CancellationToken,
    requests: &[ReferenceCompareRequest],
) -> TaskOutcome<ReferenceCompareBatch> {
    execute_task(token, |token| {
        if requests.is_empty() {
            return Err(float_model_error(
                "reference compare batch requires at least one request",
            ));
        }

        let mut comparisons = Vec::with_capacity(requests.len());
        let mut passed_count = 0usize;
        let mut failed_count = 0usize;
        let mut worst_case_label = String::new();
        let mut worst_absolute_error = -1.0f64;
        let mut worst_relative_error = 0.0f64;
        let mut worst_ulp_error = 0u64;
        let mut archives = Vec::with_capacity(requests.len());
        let environment = FloatEnvironment::default_f64();
        let formal_context = ReferenceCompareBatchFormalContext {
            precision_family: environment.precision,
            rounding_snapshot: environment.save_rounding_snapshot(),
            exception_flag_record: environment.exception_flag_record_archive(),
        };

        for request in requests {
            token.check()?;
            if request.label.trim().is_empty() {
                return Err(float_model_error(
                    "reference compare request label must not be empty",
                ));
            }
            if request.tolerance_abs < 0.0 || request.tolerance_rel < 0.0 {
                return Err(
                    float_model_error("reference compare tolerances must be non-negative")
                        .with_context("label", request.label.clone()),
                );
            }

            let comparison = reference_compare_with_policy_f64(
                request.computed,
                request.reference,
                request.tolerance_abs,
                request.tolerance_rel,
                request.tolerance_ulp,
            );
            if comparison.passed {
                passed_count += 1;
            } else {
                failed_count += 1;
            }
            if comparison.absolute_error >= worst_absolute_error {
                worst_case_label = request.label.clone();
                worst_absolute_error = comparison.absolute_error;
                worst_relative_error = comparison.relative_error;
                worst_ulp_error = comparison.ulp_error;
            }
            archives.push(comparison.to_archive());
            comparisons.push(comparison);
        }

        Ok(ReferenceCompareBatch {
            request_count: requests.len(),
            passed_count,
            failed_count,
            worst_case_label,
            worst_absolute_error,
            worst_relative_error,
            worst_ulp_error,
            formal_context,
            comparisons,
            archives,
        })
    })
}

pub fn round_nearest_even_f64(value: f64) -> f64 {
    if value.is_nan() || value.is_infinite() {
        return value;
    }
    let floor = value.floor();
    let diff = value - floor;
    if diff < 0.5 {
        floor
    } else if diff > 0.5 {
        floor + 1.0
    } else if floor % 2.0 == 0.0 {
        floor
    } else {
        floor + 1.0
    }
}

pub fn round_toward_zero_f64(value: f64) -> f64 {
    value.trunc()
}

pub fn round_toward_pos_inf_f64(value: f64) -> f64 {
    value.ceil()
}

pub fn round_toward_neg_inf_f64(value: f64) -> f64 {
    value.floor()
}

pub const FLOAT_MODEL_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/float_model_foundation_freeze.json");
pub const FLOAT_MODEL_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/float_model_foundation_contract.json");
pub const FLOAT_MODEL_PRECISION_FAMILY_OBJECT_JSON: &str =
    include_str!("../documentation/float_model_precision_family_declaration_object.json");
pub const FLOAT_MODEL_ROUNDING_MODE_OBJECT_JSON: &str =
    include_str!("../documentation/float_model_rounding_mode_snapshot_object.json");
pub const FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_JSON: &str =
    include_str!("../documentation/float_model_exception_flag_record_object.json");
pub const FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_JSON: &str =
    include_str!("../documentation/float_model_reference_comparison_archive_object.json");
pub const FLOAT_MODEL_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/float_model_result_object_pack.json");
pub const FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_JSON: &str =
    include_str!("../packages/float_model_diagnostic_cache_pack.json");
pub const FLOAT_MODEL_PRECISION_POLICY_ENTRY_JSON: &str =
    include_str!("../documentation/float_model_precision_policy_confirmation_entry.json");
pub const FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_JSON: &str =
    include_str!("../documentation/float_model_input_unit_normalization_entry.json");
pub const FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_JSON: &str =
    include_str!("../documentation/float_model_algorithm_error_budgeting_entry.json");
pub const FLOAT_MODEL_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/float_model_workflow_templates.json");
pub const FLOAT_MODEL_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../public_samples/float_model_public_samples.json");
pub const FLOAT_MODEL_TEACHING_SAMPLE_JSON: &str =
    include_str!("../public_samples/float_model_teaching_sample.json");
pub const FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_JSON: &str =
    include_str!("../public_samples/input_unit_normalization_sample.json");
pub const FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_JSON: &str =
    include_str!("../public_samples/error_stability_repro_sample.json");
pub const FLOAT_MODEL_BATCH_VALIDATION_JSON: &str =
    include_str!("../public_samples/reference_compare_batch_validation.json");
pub const FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_JSON: &str =
    include_str!("../public_samples/exception_flag_record_batch_replay.json");
pub const FLOAT_MODEL_HARDWARE_PROFILE_JSON: &str =
    include_str!("../performance_profiles/float_model_hardware_promotion_evaluation.json");
pub const FLOAT_MODEL_BRIDGE_PLAN_JSON: &str =
    include_str!("../bridge_plans/float_model_external_bridge_plan.json");
pub const FLOAT_MODEL_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/float_model_workspace_entry.json");
pub const FLOAT_MODEL_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance_reports/float_model_foundation_freeze_regression.json");

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub object_kind: &'static str,
    pub commitment_level: &'static str,
    pub primary_workflow: &'static str,
    pub integration_target: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFormalObjectSemanticParameterContractEntry {
    pub parameter_key: &'static str,
    pub contract_text: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFormalObjectSemanticPackCarrierRoute {
    pub pack_id: &'static str,
    pub route: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFormalObjectSemanticWorkspaceEntryRoute {
    pub entry_target: &'static str,
    pub route: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFormalObjectSemantic {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub version_tag: &'static str,
    pub version_semantics: &'static str,
    pub parameter_contract: &'static [FloatModelFormalObjectSemanticParameterContractEntry],
    pub interpretation_contract: &'static str,
    pub shared_foundation_alignment: &'static [&'static str],
    pub pack_carrier_routes: &'static [FloatModelFormalObjectSemanticPackCarrierRoute],
    pub workspace_entry_routes: &'static [FloatModelFormalObjectSemanticWorkspaceEntryRoute],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub promoted_assets: &'static [&'static str],
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelCapabilityBoundary {
    pub boundary_id: &'static str,
    pub display_name: &'static str,
    pub commitment_level: &'static str,
    pub current_stage: &'static str,
    pub capabilities: &'static [&'static str],
    pub served_roles: &'static [&'static str],
    pub promotion_rules: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelRelationshipContract {
    pub relation_id: &'static str,
    pub target: &'static str,
    pub relation_kind: &'static str,
    pub served_workflows: &'static [&'static str],
    pub required_objects: &'static [&'static str],
    pub enforcement_assets: &'static [&'static str],
    pub summary: &'static str,
    pub stage_rule: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_name: &'static str,
    pub comparator: &'static str,
    pub threshold: i64,
    pub description: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelAcceptanceCase {
    pub case_id: &'static str,
    pub display_name: &'static str,
    pub workflow_id: &'static str,
    pub sample_name: &'static str,
    pub asset_path: &'static str,
    pub gate_ids: &'static [&'static str],
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelDeliveryChecklistItem {
    pub category: &'static str,
    pub required_assets: &'static [&'static str],
    pub acceptance_gates: &'static [&'static str],
    pub verification_entrypoint: &'static str,
    pub summary: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelStageCommitment {
    pub commitment_id: &'static str,
    pub display_name: &'static str,
    pub commitment_level: &'static str,
    pub current_stage: &'static str,
    pub promotion_stage: &'static str,
    pub status: &'static str,
    pub served_workflows: &'static [&'static str],
    pub formal_objects: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub summary: &'static str,
    pub promotion_condition: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelWorkspaceEntryObjectRoute {
    pub object_id: &'static str,
    pub route: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelWorkspaceEntryTargetRoutes {
    pub entry_target: &'static str,
    pub formal_object_routes: &'static [FloatModelWorkspaceEntryObjectRoute],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub result_object_pack_asset: &'static str,
    pub diagnostic_cache_pack_asset: &'static str,
    pub acceptance_report_asset: &'static str,
    pub asset_inventory: &'static [&'static str],
    pub public_sample_assets: &'static [&'static str],
    pub internal_validation_sample_assets: &'static [&'static str],
    pub document_asset_paths: &'static [FloatModelFoundationDocumentRoute],
    pub formal_object_entry_routes: &'static [FloatModelWorkspaceEntryTargetRoutes],
    pub integration_targets: &'static [&'static str],
    pub served_roles: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelBridgePlan {
    pub bridge_id: &'static str,
    pub bridge_name: &'static str,
    pub scope: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
    pub target_stage: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelHardwarePath {
    pub path_id: &'static str,
    pub display_name: &'static str,
    pub scope: &'static str,
    pub current_stage: &'static str,
    pub promotion_stage: &'static str,
    pub commitment_level: &'static str,
    pub user_value_rule: &'static str,
}

pub const FLOAT_MODEL_FORMAL_OBJECTS: [FloatModelFormalObject; 4] = [
    FloatModelFormalObject {
        object_id: "precision_family_declaration",
        display_name: "Precision Family Declaration",
        asset_path: "数值内核结果对象包/precision_family_declaration",
        object_kind: "declaration",
        commitment_level: "public_mainline",
        primary_workflow: "precision_policy_confirmation",
        integration_target: "desktop_shell.workspace",
    },
    FloatModelFormalObject {
        object_id: "rounding_mode_snapshot",
        display_name: "Rounding Mode Snapshot",
        asset_path: "数值内核结果对象包/rounding_mode_snapshot",
        object_kind: "snapshot",
        commitment_level: "public_mainline",
        primary_workflow: "input_unit_normalization",
        integration_target: "task_scheduler",
    },
    FloatModelFormalObject {
        object_id: "exception_flag_record",
        display_name: "Exception Flag Record",
        asset_path: "数值内核结果对象包/exception_flag_record",
        object_kind: "diagnostic_record",
        commitment_level: "public_mainline",
        primary_workflow: "algorithm_error_budgeting",
        integration_target: "task_scheduler",
    },
    FloatModelFormalObject {
        object_id: "reference_comparison_archive",
        display_name: "Reference Comparison Archive",
        asset_path: "数值内核结果对象包/reference_comparison_archive",
        object_kind: "comparison_archive",
        commitment_level: "public_mainline",
        primary_workflow: "algorithm_error_budgeting",
        integration_target: "project_space",
    },
];

pub const FLOAT_MODEL_FORMAL_OBJECT_SEMANTICS: [FloatModelFormalObjectSemantic; 4] = [
    FloatModelFormalObjectSemantic {
        object_id: "precision_family_declaration",
        display_name: "Precision Family Declaration Semantics",
        version_tag: "hala.numeric.float_model.foundation.v1",
        version_semantics: "field names and IEEE 754 meanings freeze in foundation_freeze; additive metadata requires keeping the object id stable until the version tag changes",
        parameter_contract: &[
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "name",
                contract_text: "precision family id, one of float32, float64, float80, float128",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "total_bits",
                contract_text: "declared storage width for the family envelope",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "mantissa_bits",
                contract_text: "fraction-bit count excluding the hidden leading bit",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "exponent_bits",
                contract_text: "biased exponent field width",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "exponent_bias",
                contract_text: "IEEE 754 exponent bias used for interpretation",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "radix",
                contract_text: "numeric radix and must remain 2 in the frozen model",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "epsilon",
                contract_text: "machine epsilon bound used by precision policy confirmation",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "min_positive",
                contract_text: "minimum positive subnormal represented by the family declaration",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "min_normal",
                contract_text: "minimum positive normal represented by the family declaration",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "max_finite",
                contract_text: "maximum finite magnitude or proxy sentinel during wide-precision bridging",
            },
        ],
        interpretation_contract: "declares the precision envelope that drives precision policy confirmation and feeds downstream normalization and error-budget workflows without redefining runtime error semantics",
        shared_foundation_alignment: &[
            "memory.object_pool",
            "array.tensor_sparse_container",
            "numeric.special_function_core",
        ],
        pack_carrier_routes: &[
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_result_object_pack",
                route: FLOAT_MODEL_FORMAL_OBJECTS[0].asset_path,
            },
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_diagnostic_cache_pack",
                route: "误差与诊断缓存包/precision_family_declaration",
            },
        ],
        workspace_entry_routes: &[
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "desktop_shell.workspace",
                route: "hala://desktop/numeric/float-model/result-object/precision_family_declaration",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "task_scheduler",
                route: "hala://scheduler/numeric/float-model/diagnostic-batch/precision_family_declaration",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "project_space",
                route: "hala://project/numeric/float-model-assets/precision_family_declaration",
            },
        ],
    },
    FloatModelFormalObjectSemantic {
        object_id: "rounding_mode_snapshot",
        display_name: "Rounding Mode Snapshot Semantics",
        version_tag: "hala.numeric.float_model.foundation.v1",
        version_semantics: "mode names, switch counters, and thread-local snapshot behavior are frozen during foundation_freeze; new rounding metadata requires a version-tag promotion review",
        parameter_contract: &[
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "current_mode",
                contract_text: "active rounding mode at snapshot capture time",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "previous_mode",
                contract_text: "last active rounding mode before the current one",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "timestamp_ns",
                contract_text: "monotonic timestamp used for scheduler and workspace replay ordering",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "switch_count",
                contract_text: "thread-local mode-switch count retained for regression checks",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "thread_local",
                contract_text: "must remain true while the frozen contract is tied to per-thread runtime state",
            },
        ],
        interpretation_contract: "captures the thread-local rounding state used by input normalization and scheduler replay, and must round-trip through the shared runtime error-model boundary without private exception semantics",
        shared_foundation_alignment: &["runtime.error_model", "runtime.diagnostic_tags"],
        pack_carrier_routes: &[
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_result_object_pack",
                route: FLOAT_MODEL_FORMAL_OBJECTS[1].asset_path,
            },
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_diagnostic_cache_pack",
                route: "误差与诊断缓存包/rounding_mode_snapshot",
            },
        ],
        workspace_entry_routes: &[
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "desktop_shell.workspace",
                route: "hala://desktop/numeric/float-model/result-object/rounding_mode_snapshot",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "task_scheduler",
                route: "hala://scheduler/numeric/float-model/diagnostic-batch/rounding_mode_snapshot",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "project_space",
                route: "hala://project/numeric/float-model-assets/rounding_mode_snapshot",
            },
        ],
    },
    FloatModelFormalObjectSemantic {
        object_id: "exception_flag_record",
        display_name: "Exception Flag Record Semantics",
        version_tag: "hala.numeric.float_model.foundation.v1",
        version_semantics: "shared exception names, trigger counters, first/last trigger evidence, and diagnostic tags are frozen during foundation_freeze; changing exception meaning requires shared-runtime alignment first",
        parameter_contract: &[
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "active_flags",
                contract_text: "active IEEE-style exception set reusing the shared runtime error model",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "invalid/division_by_zero/overflow/underflow/inexact",
                contract_text: "per-exception detail records carrying trigger_count, first_trigger_value, last_trigger_value, first_trigger_location, first_trigger_ns, last_trigger_ns",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "diagnostic_tags",
                contract_text: "must include runtime.error_model and runtime.diagnostic_tags before any topic-local tags",
            },
        ],
        interpretation_contract: "records shared runtime exception evidence for normalization and error-budget workflows and must never fork a private exception taxonomy away from the unified runtime model",
        shared_foundation_alignment: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
        ],
        pack_carrier_routes: &[
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_result_object_pack",
                route: FLOAT_MODEL_FORMAL_OBJECTS[2].asset_path,
            },
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_diagnostic_cache_pack",
                route: "误差与诊断缓存包/exception_flag_record",
            },
        ],
        workspace_entry_routes: &[
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "desktop_shell.workspace",
                route: "hala://desktop/numeric/float-model/result-object/exception_flag_record",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "task_scheduler",
                route: "hala://scheduler/numeric/float-model/diagnostic-batch/exception_flag_record",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "project_space",
                route: "hala://project/numeric/float-model-assets/exception_flag_record",
            },
        ],
    },
    FloatModelFormalObjectSemantic {
        object_id: "reference_comparison_archive",
        display_name: "Reference Comparison Archive Semantics",
        version_tag: "hala.numeric.float_model.foundation.v1",
        version_semantics: "comparison fields, tolerance gates, NaN/Inf policy bits, and interpretation wording are frozen during foundation_freeze; widening comparison policy requires a new version review and regression baseline",
        parameter_contract: &[
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "computed/reference",
                contract_text: "candidate result and reference baseline compared under the frozen archive policy",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "absolute_error/relative_error/ulp_error",
                contract_text: "three-way error evidence retained together and never reduced to a single scalar",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "tolerance_abs/tolerance_rel/tolerance_ulp",
                contract_text: "frozen acceptance gates for the archive evaluation",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "within_abs_tol/within_rel_tol/within_ulp_tol",
                contract_text: "per-gate pass flags retained for diagnostics and public explanation",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "both_nan/both_inf/passed",
                contract_text: "special-case and final decision flags governed by the shared comparison policy",
            },
            FloatModelFormalObjectSemanticParameterContractEntry {
                parameter_key: "interpretation",
                contract_text: "human-readable explanation used by public samples and downstream result interpretation",
            },
        ],
        interpretation_contract: "archives three-way error evidence for algorithm error budgeting and public result explanation, while reusing shared diagnostic tags and special-case handling instead of topic-local comparison rules",
        shared_foundation_alignment: &[
            "runtime.diagnostic_tags",
            "array.tensor_sparse_container",
            "numeric.special_function_core",
        ],
        pack_carrier_routes: &[
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_result_object_pack",
                route: FLOAT_MODEL_FORMAL_OBJECTS[3].asset_path,
            },
            FloatModelFormalObjectSemanticPackCarrierRoute {
                pack_id: "float_model_diagnostic_cache_pack",
                route: "误差与诊断缓存包/reference_comparison_archive",
            },
        ],
        workspace_entry_routes: &[
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "desktop_shell.workspace",
                route: "hala://desktop/numeric/float-model/result-object/reference_comparison_archive",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "task_scheduler",
                route: "hala://scheduler/numeric/float-model/diagnostic-batch/reference_comparison_archive",
            },
            FloatModelFormalObjectSemanticWorkspaceEntryRoute {
                entry_target: "project_space",
                route: "hala://project/numeric/float-model-assets/reference_comparison_archive",
            },
        ],
    },
];

pub const FLOAT_MODEL_REQUIRED_WORKFLOWS: [FloatModelWorkflowContract; 3] = [
    FloatModelWorkflowContract {
        workflow_id: "precision_policy_confirmation",
        display_name: "数值对象建模与精度策略确认",
        required_objects: &["precision_family_declaration", "rounding_mode_snapshot"],
        promoted_assets: &[
            "数值内核结果对象包/precision_family_declaration",
            "templates/precision_policy_confirmation",
        ],
        commitment_level: "public_mainline",
    },
    FloatModelWorkflowContract {
        workflow_id: "input_unit_normalization",
        display_name: "输入数据与单位量纲规范化",
        required_objects: &[
            "precision_family_declaration",
            "rounding_mode_snapshot",
            "exception_flag_record",
        ],
        promoted_assets: &[
            "误差与诊断缓存包/rounding_mode_snapshot",
            "templates/input_unit_rounding_normalization",
            "高精度与可信计算样例包/input_unit_normalization_sample",
        ],
        commitment_level: "public_mainline",
    },
    FloatModelWorkflowContract {
        workflow_id: "algorithm_error_budgeting",
        display_name: "算法选型与误差预算配置",
        required_objects: &[
            "precision_family_declaration",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        promoted_assets: &[
            "误差与诊断缓存包/reference_compare_batch_validation",
            "templates/algorithm_error_budget_alignment",
        ],
        commitment_level: "public_mainline",
    },
];

pub const FLOAT_MODEL_CAPABILITY_BOUNDARIES: [FloatModelCapabilityBoundary; 2] = [
    FloatModelCapabilityBoundary {
        boundary_id: "float_model_public_mainline_boundary",
        display_name: "Float model public mainline boundary",
        commitment_level: "public_mainline",
        current_stage: "foundation_freeze",
        capabilities: &[
            "precision_family_declaration_object",
            "rounding_mode_snapshot_object",
            "exception_flag_record_object",
            "reference_comparison_archive_object",
            "float_model_teaching_sample",
            "input_unit_normalization_sample",
            "error_stability_repro_sample",
            "acceptance_gate_manifest",
            "workspace_scheduler_project_routes",
            "template_assets",
            "float_model_foundation_packet",
        ],
        served_roles: &[
            "数值计算领域算法工程师",
            "数值计算应用研究者",
        ],
        promotion_rules: &[
            "foundation_freeze promises semantic stability, acceptance samples, and whole-machine entry for the four frozen formal objects",
            "new public capabilities may expand only in first_usable_capability after they reuse the shared runtime, memory, and tensor/container exits",
        ],
    },
    FloatModelCapabilityBoundary {
        boundary_id: "float_model_internal_validation_boundary",
        display_name: "Float model internal validation boundary",
        commitment_level: "internal_validation",
        current_stage: "foundation_freeze",
        capabilities: &[
            "avx2_scalar_error_analysis_batch_lane",
            "avx512_special_function_interval_batch_lane",
            "cpu_multiprecision_mixed_precision_scheduler_lane",
            "wide_precision_proxy_lane",
            "external_reference_profile_lane",
            "performance_promotion_benchmark_lane",
        ],
        served_roles: &["数值计算领域算法工程师"],
        promotion_rules: &[
            "wide-precision proxy and backend-bridge capabilities promote only after their formal bridge plans exit in first_usable_capability or cross_module_coordination",
            "hardware lanes promote only in performance_closure when user-visible gains are measured and all frozen acceptance gates stay green",
        ],
    },
];

pub const FLOAT_MODEL_RELATIONSHIP_MATRIX: [FloatModelRelationshipContract; 10] = [
    FloatModelRelationshipContract {
        relation_id: "workflow_precision_policy_confirmation",
        target: "数值对象建模与精度策略确认",
        relation_kind: "workflow_binding",
        served_workflows: &["precision_policy_confirmation"],
        required_objects: &["precision_family_declaration", "rounding_mode_snapshot"],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
            "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
        ],
        summary: "precision-family declarations and rounding snapshots are the formal public inputs that freeze precision-policy confirmation",
        stage_rule: "foundation_freeze keeps this workflow public and stable; later stages may add helpers but not replace the frozen object semantics",
    },
    FloatModelRelationshipContract {
        relation_id: "workflow_input_unit_normalization",
        target: "输入数据与单位量纲规范化",
        relation_kind: "workflow_binding",
        served_workflows: &["input_unit_normalization"],
        required_objects: &[
            "precision_family_declaration",
            "rounding_mode_snapshot",
            "exception_flag_record",
        ],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
            "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
        ],
        summary: "input normalization depends on shared precision, rounding, and exception evidence rather than topic-local preprocessing rules",
        stage_rule: "foundation_freeze requires this workflow to reuse shared runtime diagnostics and the frozen rounding snapshot semantics",
    },
    FloatModelRelationshipContract {
        relation_id: "workflow_algorithm_error_budgeting",
        target: "算法选型与误差预算配置",
        relation_kind: "workflow_binding",
        served_workflows: &["algorithm_error_budgeting"],
        required_objects: &[
            "precision_family_declaration",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
            "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json",
        ],
        summary: "algorithm error budgeting consumes formal precision envelopes, shared exception evidence, and three-way reference archives together",
        stage_rule: "foundation_freeze exposes this workflow publicly and reserves hardware-specific acceleration for later promotion stages",
    },
    FloatModelRelationshipContract {
        relation_id: "runtime_error_model_alignment",
        target: "统一运行时与错误模型",
        relation_kind: "shared_foundation_alignment",
        served_workflows: &[
            "precision_policy_confirmation",
            "input_unit_normalization",
            "algorithm_error_budgeting",
        ],
        required_objects: &[
            "rounding_mode_snapshot",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
            "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json",
            "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json",
        ],
        summary: "rounding and exception evidence must reuse shared runtime error semantics and diagnostic tags before any topic-local metadata",
        stage_rule: "foundation_freeze blocks private exception taxonomies, private error codes, and private replay semantics",
    },
    FloatModelRelationshipContract {
        relation_id: "memory_object_pool_alignment",
        target: "统一内存分配与对象池",
        relation_kind: "shared_foundation_alignment",
        served_workflows: &["input_unit_normalization", "algorithm_error_budgeting"],
        required_objects: &[
            "precision_family_declaration",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
            "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
        ],
        summary: "formal objects and intermediate caches must remain compatible with the shared allocator/object-pool contract instead of topic-private cache models",
        stage_rule: "foundation_freeze permits no long-lived private cache model for float-model packets or diagnostic archives",
    },
    FloatModelRelationshipContract {
        relation_id: "tensor_sparse_container_alignment",
        target: "数组张量与稀疏容器",
        relation_kind: "shared_foundation_alignment",
        served_workflows: &["precision_policy_confirmation", "algorithm_error_budgeting"],
        required_objects: &["precision_family_declaration", "reference_comparison_archive"],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
            "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
        ],
        summary: "result-object routing and reusable comparison assets must re-enter the shared tensor/sparse exits instead of creating topic-private operator endpoints",
        stage_rule: "foundation_freeze requires reusable carriers to flow back into the shared array/tensor/sparse layer",
    },
    FloatModelRelationshipContract {
        relation_id: "special_function_core_alignment",
        target: "数值与特殊函数核心",
        relation_kind: "shared_foundation_alignment",
        served_workflows: &["algorithm_error_budgeting"],
        required_objects: &["precision_family_declaration", "reference_comparison_archive"],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
            "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json",
        ],
        summary: "special-case handling and reference baselines reuse shared numeric-core policies instead of topic-local comparison shortcuts",
        stage_rule: "foundation_freeze treats special-function policy as shared numeric infrastructure, not as a float-model-specific fork",
    },
    FloatModelRelationshipContract {
        relation_id: "matlab_workflow_reference",
        target: "MATLAB 基础数学工具箱",
        relation_kind: "external_reference_policy",
        served_workflows: &[
            "precision_policy_confirmation",
            "input_unit_normalization",
            "algorithm_error_budgeting",
        ],
        required_objects: &[
            "precision_family_declaration",
            "rounding_mode_snapshot",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
        ],
        summary: "MATLAB is used only as a workflow-organization reference for formal task sequencing and not as the implementation主体",
        stage_rule: "foundation_freeze may borrow workflow structure, but implementation and frozen semantics remain self-developed",
    },
    FloatModelRelationshipContract {
        relation_id: "wolfram_threshold_reference",
        target: "Wolfram 数学函数体系",
        relation_kind: "external_reference_policy",
        served_workflows: &["algorithm_error_budgeting"],
        required_objects: &["reference_comparison_archive"],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
        ],
        summary: "Wolfram is used to set capability thresholds and result-interpretation wording for comparison archives",
        stage_rule: "foundation_freeze treats Wolfram as a threshold and interpretation reference only, never as the default implementation route",
    },
    FloatModelRelationshipContract {
        relation_id: "scipy_explanation_reference",
        target: "SciPy",
        relation_kind: "external_reference_policy",
        served_workflows: &["input_unit_normalization", "algorithm_error_budgeting"],
        required_objects: &["exception_flag_record", "reference_comparison_archive"],
        enforcement_assets: &[
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
        ],
        summary: "SciPy informs template wording and result explanation while implementation ownership remains inside HaLa",
        stage_rule: "foundation_freeze may mirror explanation standards from SciPy but does not delegate the default implementation path to it",
    },
];

pub const FLOAT_MODEL_ACCEPTANCE_GATES: [FloatModelAcceptanceGate; 13] = [
    FloatModelAcceptanceGate {
        gate_id: "formal_object_count_gate",
        dimension: "functional_completeness",
        metric_name: "formal_objects",
        comparator: "gte",
        threshold: 4,
        description: "freeze exactly four formal objects before capability expansion",
    },
    FloatModelAcceptanceGate {
        gate_id: "public_sample_count_gate",
        dimension: "functional_completeness",
        metric_name: "public_samples",
        comparator: "gte",
        threshold: 3,
        description: "publish all three formal public samples",
    },
    FloatModelAcceptanceGate {
        gate_id: "input_unit_normalization_public_sample_gate",
        dimension: "functional_completeness",
        metric_name: "input_unit_normalization_public_sample",
        comparator: "eq",
        threshold: 1,
        description: "publish a public input-unit normalization sample that carries frozen precision, rounding, and exception evidence",
    },
    FloatModelAcceptanceGate {
        gate_id: "workflow_binding_count_gate",
        dimension: "functional_completeness",
        metric_name: "workflow_bindings",
        comparator: "gte",
        threshold: 3,
        description: "bind directly to the three required numeric workflows",
    },
    FloatModelAcceptanceGate {
        gate_id: "integration_target_count_gate",
        dimension: "functional_completeness",
        metric_name: "integration_targets",
        comparator: "gte",
        threshold: 3,
        description: "wire desktop shell, task scheduler, and project space together",
    },
    FloatModelAcceptanceGate {
        gate_id: "delivery_category_count_gate",
        dimension: "functional_completeness",
        metric_name: "delivery_categories",
        comparator: "gte",
        threshold: 6,
        description: "cover functionality, performance, diagnostics, documentation, templates, and public samples",
    },
    FloatModelAcceptanceGate {
        gate_id: "sqrt2_reference_gate",
        dimension: "numerical_stability",
        metric_name: "sqrt2_reference_max_ulp",
        comparator: "lte",
        threshold: 4,
        description: "keep the sqrt(2) reference archive inside the ULP ceiling",
    },
    FloatModelAcceptanceGate {
        gate_id: "paired_nan_policy_gate",
        dimension: "numerical_stability",
        metric_name: "paired_nan_policy",
        comparator: "eq",
        threshold: 1,
        description: "paired NaN comparison must remain accepted",
    },
    FloatModelAcceptanceGate {
        gate_id: "paired_inf_policy_gate",
        dimension: "numerical_stability",
        metric_name: "paired_inf_policy",
        comparator: "eq",
        threshold: 1,
        description: "paired infinity comparison must only pass on matching signs",
    },
    FloatModelAcceptanceGate {
        gate_id: "teaching_halfway_cases_gate",
        dimension: "numerical_stability",
        metric_name: "teaching_halfway_cases",
        comparator: "gte",
        threshold: 4,
        description: "freeze the halfway rounding teaching sample",
    },
    FloatModelAcceptanceGate {
        gate_id: "round_mode_snapshot_budget_gate",
        dimension: "performance_ceiling",
        metric_name: "round_mode_switch_snapshot_ns_budget",
        comparator: "lte",
        threshold: 2000,
        description: "reserve the rounding snapshot budget for native promotion",
    },
    FloatModelAcceptanceGate {
        gate_id: "reference_compare_batch_size_gate",
        dimension: "performance_ceiling",
        metric_name: "reference_compare_batch_size",
        comparator: "gte",
        threshold: 1024,
        description: "validate batch reference comparison scale before performance promotion",
    },
    FloatModelAcceptanceGate {
        gate_id: "formal_object_batch_validation_gate",
        dimension: "performance_ceiling",
        metric_name: "formal_object_batch_validation_size",
        comparator: "gte",
        threshold: 256,
        description: "support batched validation on the frozen object semantics",
    },
];

pub const FLOAT_MODEL_ACCEPTANCE_CASES: [FloatModelAcceptanceCase; 5] = [
    FloatModelAcceptanceCase {
        case_id: "teaching_halfway_rounding_policy",
        display_name: "浮点模型与舍入行为 教学样例",
        workflow_id: "precision_policy_confirmation",
        sample_name: "float_model_teaching_sample",
        asset_path: "高精度与可信计算样例包/float_model_teaching_sample",
        gate_ids: &[
            "formal_object_count_gate",
            "workflow_binding_count_gate",
            "teaching_halfway_cases_gate",
        ],
        commitment_level: "public_mainline",
    },
    FloatModelAcceptanceCase {
        case_id: "input_unit_normalization_public_case",
        display_name: "输入数据与单位量纲规范化 正式样例",
        workflow_id: "input_unit_normalization",
        sample_name: "input_unit_normalization_sample",
        asset_path: "高精度与可信计算样例包/input_unit_normalization_sample",
        gate_ids: &[
            "public_sample_count_gate",
            "input_unit_normalization_public_sample_gate",
            "workflow_binding_count_gate",
        ],
        commitment_level: "public_mainline",
    },
    FloatModelAcceptanceCase {
        case_id: "error_stability_repro_case",
        display_name: "误差传播与稳定性诊断 科研复现实验",
        workflow_id: "algorithm_error_budgeting",
        sample_name: "error_stability_repro_sample",
        asset_path: "高精度与可信计算样例包/error_stability_repro_sample",
        gate_ids: &[
            "sqrt2_reference_gate",
            "paired_nan_policy_gate",
            "paired_inf_policy_gate",
        ],
        commitment_level: "public_mainline",
    },
    FloatModelAcceptanceCase {
        case_id: "reference_compare_batch_validation",
        display_name: "参考比较批量验证入口",
        workflow_id: "algorithm_error_budgeting",
        sample_name: "reference_compare_batch_validation",
        asset_path: "误差与诊断缓存包/reference_compare_batch_validation",
        gate_ids: &[
            "reference_compare_batch_size_gate",
            "formal_object_batch_validation_gate",
            "round_mode_snapshot_budget_gate",
        ],
        commitment_level: "internal_validation",
    },
    FloatModelAcceptanceCase {
        case_id: "exception_flag_record_batch_replay",
        display_name: "异常标志记录批量回放验证",
        workflow_id: "algorithm_error_budgeting",
        sample_name: "exception_flag_record_batch_replay",
        asset_path: "误差与诊断缓存包/exception_flag_record_batch_replay",
        gate_ids: &[
            "formal_object_batch_validation_gate",
            "workflow_binding_count_gate",
        ],
        commitment_level: "internal_validation",
    },
];

pub const FLOAT_MODEL_DELIVERY_CHECKLIST: [FloatModelDeliveryChecklistItem; 6] = [
    FloatModelDeliveryChecklistItem {
        category: "functionality",
        required_assets: &["rsrc/hala-numeric/packages/float_model_result_object_pack.json"],
        acceptance_gates: &[
            "formal_object_count_gate",
            "workflow_binding_count_gate",
            "integration_target_count_gate",
        ],
        verification_entrypoint: "hala.numeric.float_model_foundation_packet",
        summary: "freeze the four formal objects, their workflow bindings, and their whole-machine entry targets",
    },
    FloatModelDeliveryChecklistItem {
        category: "performance",
        required_assets: &[
            "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json",
            "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json",
        ],
        acceptance_gates: &[
            "round_mode_snapshot_budget_gate",
            "reference_compare_batch_size_gate",
            "formal_object_batch_validation_gate",
        ],
        verification_entrypoint: "hala.numeric.float_model_acceptance_report",
        summary: "reserve performance promotion lanes and quantify their batch and latency baselines without promoting them yet",
    },
    FloatModelDeliveryChecklistItem {
        category: "diagnostics",
        required_assets: &[
            "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
            "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json",
            "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json",
        ],
        acceptance_gates: &[
            "paired_nan_policy_gate",
            "paired_inf_policy_gate",
            "sqrt2_reference_gate",
        ],
        verification_entrypoint: "hala.numeric.float_model_acceptance_report",
        summary: "freeze diagnostic tags, acceptance reporting, and comparison interpretation for runtime-facing workflows",
    },
    FloatModelDeliveryChecklistItem {
        category: "documentation",
        required_assets: &[
            "rsrc/hala-numeric/assets/float_model_foundation_freeze.json",
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
            "rsrc/hala-numeric/documentation/float_model_rounding_mode_snapshot_object.json",
            "rsrc/hala-numeric/documentation/float_model_exception_flag_record_object.json",
            "rsrc/hala-numeric/documentation/float_model_reference_comparison_archive_object.json",
            "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json",
            "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json",
            "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json",
        ],
        acceptance_gates: &["delivery_category_count_gate"],
        verification_entrypoint: "hala.numeric.float_model_asset_sync_report",
        summary: "record stage rules, relation rules, bridge rules, and result-interpretation semantics in formal assets",
    },
    FloatModelDeliveryChecklistItem {
        category: "templates",
        required_assets: &["rsrc/hala-numeric/templates/float_model_workflow_templates.json"],
        acceptance_gates: &["delivery_category_count_gate", "workflow_binding_count_gate"],
        verification_entrypoint: "hala.numeric.float_model_asset_sync_report",
        summary: "keep workflow templates aligned with the frozen workflow contracts and external explanation standards",
    },
    FloatModelDeliveryChecklistItem {
        category: "public_samples",
        required_assets: &[
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
            "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json",
            "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json",
            "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json",
            "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
        ],
        acceptance_gates: &[
            "public_sample_count_gate",
            "input_unit_normalization_public_sample_gate",
            "teaching_halfway_cases_gate",
        ],
        verification_entrypoint: "hala.numeric.float_model_acceptance_report",
        summary: "ship public teaching, normalization, and reproducibility samples together with the workspace entry expected by formal users",
    },
];

pub const FLOAT_MODEL_STAGE_COMMITMENTS: [FloatModelStageCommitment; 5] = [
    FloatModelStageCommitment {
        commitment_id: "frozen_formal_objects_public_commitment",
        display_name: "Frozen formal objects public commitment",
        commitment_level: "public_mainline",
        current_stage: "foundation_freeze",
        promotion_stage: "first_usable_capability",
        status: "committed_now",
        served_workflows: &[
            "precision_policy_confirmation",
            "input_unit_normalization",
            "algorithm_error_budgeting",
        ],
        formal_objects: &[
            "precision_family_declaration",
            "rounding_mode_snapshot",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        summary: "foundation_freeze publicly commits the four formal objects, their object semantics, and their whole-machine entry routes before any capability expansion",
        promotion_condition: "first_usable_capability may add new public helpers only after the frozen objects keep the shared runtime, memory, and tensor/container exits unchanged",
    },
    FloatModelStageCommitment {
        commitment_id: "public_workflow_samples_commitment",
        display_name: "Public workflow sample commitment",
        commitment_level: "public_mainline",
        current_stage: "foundation_freeze",
        promotion_stage: "first_usable_capability",
        status: "committed_now",
        served_workflows: &[
            "precision_policy_confirmation",
            "input_unit_normalization",
            "algorithm_error_budgeting",
        ],
        formal_objects: &[
            "precision_family_declaration",
            "rounding_mode_snapshot",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        summary: "teaching, normalization, and reproducibility samples are public during foundation_freeze so formal users can execute the three required workflows without reading runtime internals",
        promotion_condition: "sample expansion in first_usable_capability must keep the same result interpretation and acceptance wording for the frozen objects",
    },
    FloatModelStageCommitment {
        commitment_id: "wide_precision_proxy_internal_commitment",
        display_name: "Wide-precision proxy internal commitment",
        commitment_level: "internal_validation",
        current_stage: "foundation_freeze",
        promotion_stage: "first_usable_capability",
        status: "validation_only",
        served_workflows: &["precision_policy_confirmation", "algorithm_error_budgeting"],
        formal_objects: &[
            "precision_family_declaration",
            "rounding_mode_snapshot",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        integration_targets: &["desktop_shell.workspace", "project_space"],
        summary: "float80 and float128 remain proxy declarations during foundation_freeze and are not yet public mainline implementation promises",
        promotion_condition: "promotion requires native wide-precision round-trip support for the four formal objects and green long-term regression across all acceptance dimensions",
    },
    FloatModelStageCommitment {
        commitment_id: "python_surface_bridge_internal_commitment",
        display_name: "Python surface bridge internal commitment",
        commitment_level: "internal_validation",
        current_stage: "foundation_freeze",
        promotion_stage: "cross_module_coordination",
        status: "validation_only",
        served_workflows: &[
            "precision_policy_confirmation",
            "input_unit_normalization",
            "algorithm_error_budgeting",
        ],
        formal_objects: &[
            "precision_family_declaration",
            "rounding_mode_snapshot",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        summary: "Python-surface fallback remains an internal bridge to keep workspace and scheduler entry available while whole-machine integration converges on the shared native route",
        promotion_condition: "cross_module_coordination promotes only when desktop shell, scheduler, and project space resolve the same native packet without Python fallback",
    },
    FloatModelStageCommitment {
        commitment_id: "hardware_lane_internal_commitment",
        display_name: "Hardware lane internal commitment",
        commitment_level: "internal_validation",
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        status: "validation_only",
        served_workflows: &["algorithm_error_budgeting"],
        formal_objects: &[
            "rounding_mode_snapshot",
            "exception_flag_record",
            "reference_comparison_archive",
        ],
        integration_targets: &["task_scheduler", "project_space"],
        summary: "AVX2, AVX-512, and CPU multiprecision lanes stay internal until measured user-visible gains justify a mainline promise",
        promotion_condition: "performance_closure promotes only when throughput or reproducibility improves and every frozen acceptance gate remains green",
    },
];

pub const FLOAT_MODEL_WORKSPACE_ASSET_INVENTORY: [&str; 22] = [
    "rsrc/hala-numeric/assets/float_model_foundation_freeze.json",
    "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
    "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
    "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
    "rsrc/hala-numeric/documentation/float_model_precision_family_declaration_object.json",
    "rsrc/hala-numeric/documentation/float_model_rounding_mode_snapshot_object.json",
    "rsrc/hala-numeric/documentation/float_model_exception_flag_record_object.json",
    "rsrc/hala-numeric/documentation/float_model_reference_comparison_archive_object.json",
    "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json",
    "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json",
    "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json",
    "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
    "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
    "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json",
    "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json",
    "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json",
    "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json",
    "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json",
    "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json",
    "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json",
    "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
    "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json",
];

pub const FLOAT_MODEL_WORKSPACE_DESKTOP_SHELL_ROUTES: [FloatModelWorkspaceEntryObjectRoute; 4] = [
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "precision_family_declaration",
        route: "hala://desktop/numeric/float-model/result-object/precision_family_declaration",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "rounding_mode_snapshot",
        route: "hala://desktop/numeric/float-model/result-object/rounding_mode_snapshot",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "exception_flag_record",
        route: "hala://desktop/numeric/float-model/result-object/exception_flag_record",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "reference_comparison_archive",
        route: "hala://desktop/numeric/float-model/result-object/reference_comparison_archive",
    },
];

pub const FLOAT_MODEL_WORKSPACE_TASK_SCHEDULER_ROUTES: [FloatModelWorkspaceEntryObjectRoute; 4] = [
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "precision_family_declaration",
        route: "hala://scheduler/numeric/float-model/diagnostic-batch/precision_family_declaration",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "rounding_mode_snapshot",
        route: "hala://scheduler/numeric/float-model/diagnostic-batch/rounding_mode_snapshot",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "exception_flag_record",
        route: "hala://scheduler/numeric/float-model/diagnostic-batch/exception_flag_record",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "reference_comparison_archive",
        route: "hala://scheduler/numeric/float-model/diagnostic-batch/reference_comparison_archive",
    },
];

pub const FLOAT_MODEL_WORKSPACE_PROJECT_SPACE_ROUTES: [FloatModelWorkspaceEntryObjectRoute; 4] = [
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "precision_family_declaration",
        route: "hala://project/numeric/float-model-assets/precision_family_declaration",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "rounding_mode_snapshot",
        route: "hala://project/numeric/float-model-assets/rounding_mode_snapshot",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "exception_flag_record",
        route: "hala://project/numeric/float-model-assets/exception_flag_record",
    },
    FloatModelWorkspaceEntryObjectRoute {
        object_id: "reference_comparison_archive",
        route: "hala://project/numeric/float-model-assets/reference_comparison_archive",
    },
];

pub const FLOAT_MODEL_WORKSPACE_ENTRY_ROUTES: [FloatModelWorkspaceEntryTargetRoutes; 3] = [
    FloatModelWorkspaceEntryTargetRoutes {
        entry_target: "desktop_shell.workspace",
        formal_object_routes: &FLOAT_MODEL_WORKSPACE_DESKTOP_SHELL_ROUTES,
    },
    FloatModelWorkspaceEntryTargetRoutes {
        entry_target: "task_scheduler",
        formal_object_routes: &FLOAT_MODEL_WORKSPACE_TASK_SCHEDULER_ROUTES,
    },
    FloatModelWorkspaceEntryTargetRoutes {
        entry_target: "project_space",
        formal_object_routes: &FLOAT_MODEL_WORKSPACE_PROJECT_SPACE_ROUTES,
    },
];

pub const FLOAT_MODEL_WORKSPACE_ENTRY: FloatModelWorkspaceEntry = FloatModelWorkspaceEntry {
    entry_id: "workspace_entry.numeric_float_model",
    asset_path: "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
    result_object_pack_asset: "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
    diagnostic_cache_pack_asset:
        "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
    acceptance_report_asset:
        "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json",
    asset_inventory: &FLOAT_MODEL_WORKSPACE_ASSET_INVENTORY,
    public_sample_assets: &[
        "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
        "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json",
        "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json",
        "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json",
    ],
    internal_validation_sample_assets: &[
        "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json",
        "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json",
    ],
    document_asset_paths: &FLOAT_MODEL_FOUNDATION_DOCUMENT_ROUTES,
    formal_object_entry_routes: &FLOAT_MODEL_WORKSPACE_ENTRY_ROUTES,
    integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
    served_roles: FLOAT_MODEL_CAPABILITY_BOUNDARIES[0].served_roles,
};

pub const FLOAT_MODEL_BRIDGE_PLANS: [FloatModelBridgePlan; 2] = [
    FloatModelBridgePlan {
        bridge_id: "wide_precision_proxy_bridge",
        bridge_name: "Wide-precision proxy declaration bridge",
        scope: "float80 and float128 declarations currently use Python-surface proxy envelopes during foundation freeze",
        replacement_plan: "replace proxy declarations with native wide-precision objects backed by the multiprecision CPU extension lane",
        exit_condition: "precision family, rounding snapshot, exception record, and reference archive all round-trip through native wide-precision workflows and pass long-term regression",
        target_stage: "first_usable_capability",
    },
    FloatModelBridgePlan {
        bridge_id: "python_surface_backend_bridge",
        bridge_name: "Python surface backend bridge",
        scope: "workspace and scheduler entry points may temporarily rely on the Python surface when the shared native bridge is unavailable",
        replacement_plan: "promote the unified native runtime route as the default whole-machine entry once desktop shell, scheduler, and project space all resolve the same float-model packet",
        exit_condition: "whole-machine routes load the float-model foundation packet without Python fallback and retain the shared runtime diagnostic tags",
        target_stage: "cross_module_coordination",
    },
];

pub const FLOAT_MODEL_HARDWARE_PATHS: [FloatModelHardwarePath; 3] = [
    FloatModelHardwarePath {
        path_id: "avx2_scalar_error_analysis_batch",
        display_name: "AVX2 scalar and error-analysis batch path",
        scope: "reference comparison and scalar error-analysis batching",
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        commitment_level: "internal_validation",
        user_value_rule: "promote only when batched diagnostics reduce wall-clock time in formal workflows",
    },
    FloatModelHardwarePath {
        path_id: "avx512_special_function_interval_batch",
        display_name: "AVX-512 special-function and interval batch path",
        scope: "special-function boundary cases and interval batch processing",
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        commitment_level: "internal_validation",
        user_value_rule: "promote only when public samples gain measurable stability or throughput",
    },
    FloatModelHardwarePath {
        path_id: "cpu_multiprecision_mixed_precision_scheduler",
        display_name: "CPU multiprecision and mixed-precision scheduler path",
        scope: "high-precision CPU expansion and mixed-precision scheduling",
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        commitment_level: "internal_validation",
        user_value_rule: "promote only when the mixed-precision workflow improves reproducibility or operator latency",
    },
];

pub fn float_model_foundation_freeze_json() -> &'static str {
    FLOAT_MODEL_FOUNDATION_FREEZE_JSON
}

pub fn float_model_foundation_contract_json() -> &'static str {
    FLOAT_MODEL_FOUNDATION_CONTRACT_JSON
}

pub fn float_model_result_object_pack_json() -> &'static str {
    FLOAT_MODEL_RESULT_OBJECT_PACK_JSON
}

pub fn float_model_diagnostic_cache_pack_json() -> &'static str {
    FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_JSON
}

pub fn float_model_precision_family_declaration_object_json() -> &'static str {
    FLOAT_MODEL_PRECISION_FAMILY_OBJECT_JSON
}

pub fn float_model_rounding_mode_snapshot_object_json() -> &'static str {
    FLOAT_MODEL_ROUNDING_MODE_OBJECT_JSON
}

pub fn float_model_exception_flag_record_object_json() -> &'static str {
    FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_JSON
}

pub fn float_model_reference_comparison_archive_object_json() -> &'static str {
    FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_JSON
}

pub fn float_model_precision_policy_confirmation_entry_json() -> &'static str {
    FLOAT_MODEL_PRECISION_POLICY_ENTRY_JSON
}

pub fn float_model_input_unit_normalization_entry_json() -> &'static str {
    FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_JSON
}

pub fn float_model_algorithm_error_budgeting_entry_json() -> &'static str {
    FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_JSON
}

pub fn float_model_template_bundle_json() -> &'static str {
    FLOAT_MODEL_TEMPLATE_BUNDLE_JSON
}

pub fn float_model_public_samples_json() -> &'static str {
    FLOAT_MODEL_PUBLIC_SAMPLES_JSON
}

pub fn float_model_teaching_sample_json() -> &'static str {
    FLOAT_MODEL_TEACHING_SAMPLE_JSON
}

pub fn float_model_input_unit_normalization_sample_json() -> &'static str {
    FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_JSON
}

pub fn float_model_error_stability_repro_sample_json() -> &'static str {
    FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_JSON
}

pub fn float_model_batch_validation_json() -> &'static str {
    FLOAT_MODEL_BATCH_VALIDATION_JSON
}

pub fn float_model_exception_batch_replay_json() -> &'static str {
    FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_JSON
}

pub fn float_model_hardware_profile_json() -> &'static str {
    FLOAT_MODEL_HARDWARE_PROFILE_JSON
}

pub fn float_model_bridge_plan_json() -> &'static str {
    FLOAT_MODEL_BRIDGE_PLAN_JSON
}

pub fn float_model_workspace_entry_json() -> &'static str {
    FLOAT_MODEL_WORKSPACE_ENTRY_JSON
}

pub fn float_model_acceptance_report_json() -> &'static str {
    FLOAT_MODEL_ACCEPTANCE_REPORT_JSON
}

fn normalize_foundation_asset_document(contents: &str) -> String {
    contents.replace("\r\n", "\n").trim_end().to_string()
}

fn float_model_workspace_root() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("..").join("..")
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFoundationAssetDocument {
    pub path: &'static str,
    pub contents: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFoundationDocumentRoute {
    pub document_key: &'static str,
    pub asset_path: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FloatModelFoundationAssetWriteback {
    pub process_id: &'static str,
    pub entrypoint: &'static str,
    pub assets: &'static [FloatModelFoundationAssetDocument],
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct FloatModelAssetStatus {
    pub asset_path: &'static str,
    pub resolved_path: PathBuf,
    pub exists: bool,
    pub in_sync: bool,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct FloatModelAssetSyncReport {
    pub root_path: PathBuf,
    pub checked_assets: usize,
    pub in_sync: bool,
    pub missing_assets: Vec<&'static str>,
    pub drifted_assets: Vec<&'static str>,
    pub asset_statuses: Vec<FloatModelAssetStatus>,
}

pub const FLOAT_MODEL_FOUNDATION_WRITEBACK_ASSETS: [FloatModelFoundationAssetDocument; 22] = [
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/assets/float_model_foundation_freeze.json",
        contents: FLOAT_MODEL_FOUNDATION_FREEZE_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
        contents: FLOAT_MODEL_RESULT_OBJECT_PACK_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
        contents: FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
        contents: FLOAT_MODEL_FOUNDATION_CONTRACT_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/float_model_precision_family_declaration_object.json",
        contents: FLOAT_MODEL_PRECISION_FAMILY_OBJECT_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/float_model_rounding_mode_snapshot_object.json",
        contents: FLOAT_MODEL_ROUNDING_MODE_OBJECT_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/float_model_exception_flag_record_object.json",
        contents: FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_JSON,
    },
    FloatModelFoundationAssetDocument {
        path:
            "rsrc/hala-numeric/documentation/float_model_reference_comparison_archive_object.json",
        contents: FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_JSON,
    },
    FloatModelFoundationAssetDocument {
        path:
            "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json",
        contents: FLOAT_MODEL_PRECISION_POLICY_ENTRY_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json",
        contents: FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json",
        contents: FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
        contents: FLOAT_MODEL_TEMPLATE_BUNDLE_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
        contents: FLOAT_MODEL_PUBLIC_SAMPLES_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json",
        contents: FLOAT_MODEL_TEACHING_SAMPLE_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json",
        contents: FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json",
        contents: FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json",
        contents: FLOAT_MODEL_BATCH_VALIDATION_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json",
        contents: FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_JSON,
    },
    FloatModelFoundationAssetDocument {
        path:
            "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json",
        contents: FLOAT_MODEL_HARDWARE_PROFILE_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json",
        contents: FLOAT_MODEL_BRIDGE_PLAN_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
        contents: FLOAT_MODEL_WORKSPACE_ENTRY_JSON,
    },
    FloatModelFoundationAssetDocument {
        path: "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json",
        contents: FLOAT_MODEL_ACCEPTANCE_REPORT_JSON,
    },
];

pub const FLOAT_MODEL_FOUNDATION_DOCUMENT_ROUTES: [FloatModelFoundationDocumentRoute; 22] = [
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_foundation_freeze",
        asset_path: "rsrc/hala-numeric/assets/float_model_foundation_freeze.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_foundation_contract",
        asset_path: "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "precision_family_declaration",
        asset_path: "rsrc/hala-numeric/documentation/float_model_precision_family_declaration_object.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "rounding_mode_snapshot",
        asset_path: "rsrc/hala-numeric/documentation/float_model_rounding_mode_snapshot_object.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "exception_flag_record",
        asset_path: "rsrc/hala-numeric/documentation/float_model_exception_flag_record_object.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "reference_comparison_archive",
        asset_path:
            "rsrc/hala-numeric/documentation/float_model_reference_comparison_archive_object.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_result_object_pack",
        asset_path: "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_diagnostic_cache_pack",
        asset_path: "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "precision_policy_confirmation",
        asset_path:
            "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "input_unit_normalization",
        asset_path:
            "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "algorithm_error_budgeting",
        asset_path:
            "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_workflow_templates",
        asset_path: "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_public_samples",
        asset_path: "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_teaching_sample",
        asset_path: "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "input_unit_normalization_sample",
        asset_path: "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "error_stability_repro_sample",
        asset_path: "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "reference_compare_batch_validation",
        asset_path: "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "exception_flag_record_batch_replay",
        asset_path: "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_hardware_promotion_evaluation",
        asset_path:
            "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_external_bridge_plan",
        asset_path: "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "workspace_entry.numeric_float_model",
        asset_path: "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
    },
    FloatModelFoundationDocumentRoute {
        document_key: "float_model_foundation_freeze_regression",
        asset_path:
            "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json",
    },
];

pub const FLOAT_MODEL_FOUNDATION_ASSET_WRITEBACK: FloatModelFoundationAssetWriteback =
    FloatModelFoundationAssetWriteback {
        process_id: "float_model_foundation_asset_writeback",
        entrypoint: "hala.numeric.float_model_write_foundation_assets",
        assets: &FLOAT_MODEL_FOUNDATION_WRITEBACK_ASSETS,
    };

pub fn float_model_write_foundation_assets() -> &'static FloatModelFoundationAssetWriteback {
    &FLOAT_MODEL_FOUNDATION_ASSET_WRITEBACK
}

pub fn float_model_foundation_asset_document(
    asset_path: &str,
) -> Option<&'static FloatModelFoundationAssetDocument> {
    let path = asset_path.trim();
    if path.is_empty() {
        return None;
    }
    FLOAT_MODEL_FOUNDATION_WRITEBACK_ASSETS
        .iter()
        .find(|asset| asset.path == path)
}

pub fn float_model_document_asset_paths() -> &'static [FloatModelFoundationDocumentRoute] {
    &FLOAT_MODEL_FOUNDATION_DOCUMENT_ROUTES
}

pub fn float_model_document_asset_path(document_key: &str) -> Option<&'static str> {
    let key = document_key.trim();
    if key.is_empty() {
        return None;
    }
    FLOAT_MODEL_FOUNDATION_DOCUMENT_ROUTES
        .iter()
        .find(|route| route.document_key == key)
        .map(|route| route.asset_path)
}

pub fn float_model_document(
    document_key: &str,
) -> Option<&'static FloatModelFoundationAssetDocument> {
    let asset_path = float_model_document_asset_path(document_key)?;
    float_model_foundation_asset_document(asset_path)
}

pub fn float_model_asset_status(asset_path: &str) -> Option<FloatModelAssetStatus> {
    float_model_asset_status_at(asset_path, float_model_workspace_root())
}

pub fn float_model_asset_status_at(
    asset_path: &str,
    root: impl AsRef<Path>,
) -> Option<FloatModelAssetStatus> {
    let path = asset_path.trim();
    if path.is_empty() {
        return None;
    }
    float_model_asset_sync_report_at(root)
        .asset_statuses
        .into_iter()
        .find(|status| status.asset_path == path)
}

pub fn float_model_document_status(document_key: &str) -> Option<FloatModelAssetStatus> {
    float_model_document_status_at(document_key, float_model_workspace_root())
}

pub fn float_model_document_status_at(
    document_key: &str,
    root: impl AsRef<Path>,
) -> Option<FloatModelAssetStatus> {
    let asset_path = float_model_document_asset_path(document_key)?;
    float_model_asset_status_at(asset_path, root)
}

pub fn float_model_write_foundation_asset_document(
    asset_path: &str,
    root: impl AsRef<Path>,
) -> io::Result<PathBuf> {
    let asset = float_model_foundation_asset_document(asset_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown float-model foundation asset document: {asset_path}"),
        )
    })?;
    let resolved_path = root.as_ref().join(asset.path);
    if let Some(parent) = resolved_path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(&resolved_path, asset.contents)?;
    Ok(resolved_path)
}

pub fn float_model_write_foundation_document(
    document_key: &str,
    root: impl AsRef<Path>,
) -> io::Result<PathBuf> {
    let asset_path = float_model_document_asset_path(document_key).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown float-model foundation document: {document_key}"),
        )
    })?;
    float_model_write_foundation_asset_document(asset_path, root)
}

pub fn float_model_write_foundation_documents(
    document_keys: &[&str],
    root: impl AsRef<Path>,
) -> io::Result<Vec<PathBuf>> {
    let root_path = root.as_ref().to_path_buf();
    document_keys
        .iter()
        .map(|document_key| float_model_write_foundation_document(document_key, &root_path))
        .collect()
}

pub fn float_model_asset_sync_report() -> FloatModelAssetSyncReport {
    float_model_asset_sync_report_at(float_model_workspace_root())
}

pub fn float_model_asset_sync_report_at(root: impl AsRef<Path>) -> FloatModelAssetSyncReport {
    let root_path = root.as_ref().to_path_buf();
    let mut missing_assets = Vec::new();
    let mut drifted_assets = Vec::new();
    let mut asset_statuses = Vec::with_capacity(FLOAT_MODEL_FOUNDATION_WRITEBACK_ASSETS.len());

    for asset in FLOAT_MODEL_FOUNDATION_WRITEBACK_ASSETS.iter() {
        let resolved_path = root_path.join(asset.path);
        let exists = resolved_path.is_file();
        let mut in_sync = false;

        if !exists {
            missing_assets.push(asset.path);
        } else if let Ok(on_disk_contents) = fs::read_to_string(&resolved_path) {
            in_sync = normalize_foundation_asset_document(&on_disk_contents)
                == normalize_foundation_asset_document(asset.contents);
            if !in_sync {
                drifted_assets.push(asset.path);
            }
        } else {
            drifted_assets.push(asset.path);
        }

        asset_statuses.push(FloatModelAssetStatus {
            asset_path: asset.path,
            resolved_path,
            exists,
            in_sync,
        });
    }

    FloatModelAssetSyncReport {
        root_path,
        checked_assets: asset_statuses.len(),
        in_sync: missing_assets.is_empty() && drifted_assets.is_empty(),
        missing_assets,
        drifted_assets,
        asset_statuses,
    }
}

pub fn float_model_formal_objects() -> &'static [FloatModelFormalObject] {
    &FLOAT_MODEL_FORMAL_OBJECTS
}

pub fn float_model_formal_object_semantics() -> &'static [FloatModelFormalObjectSemantic] {
    &FLOAT_MODEL_FORMAL_OBJECT_SEMANTICS
}

pub fn float_model_required_workflows() -> &'static [FloatModelWorkflowContract] {
    &FLOAT_MODEL_REQUIRED_WORKFLOWS
}

pub fn float_model_capability_boundaries() -> &'static [FloatModelCapabilityBoundary] {
    &FLOAT_MODEL_CAPABILITY_BOUNDARIES
}

pub fn float_model_relationship_matrix() -> &'static [FloatModelRelationshipContract] {
    &FLOAT_MODEL_RELATIONSHIP_MATRIX
}

pub fn float_model_acceptance_gates() -> &'static [FloatModelAcceptanceGate] {
    &FLOAT_MODEL_ACCEPTANCE_GATES
}

pub fn float_model_acceptance_cases() -> &'static [FloatModelAcceptanceCase] {
    &FLOAT_MODEL_ACCEPTANCE_CASES
}

pub fn float_model_delivery_checklist() -> &'static [FloatModelDeliveryChecklistItem] {
    &FLOAT_MODEL_DELIVERY_CHECKLIST
}

pub fn float_model_stage_commitments() -> &'static [FloatModelStageCommitment] {
    &FLOAT_MODEL_STAGE_COMMITMENTS
}

pub fn float_model_workspace_entry() -> &'static FloatModelWorkspaceEntry {
    &FLOAT_MODEL_WORKSPACE_ENTRY
}

pub fn float_model_bridge_plans() -> &'static [FloatModelBridgePlan] {
    &FLOAT_MODEL_BRIDGE_PLANS
}

pub fn float_model_hardware_paths() -> &'static [FloatModelHardwarePath] {
    &FLOAT_MODEL_HARDWARE_PATHS
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn precision_f32_sanity() {
        assert_eq!(PRECISION_F32.total_bits, 32);
        assert_eq!(PRECISION_F32.mantissa_bits, 23);
        assert_eq!(PRECISION_F32.significand_bits(), 24);
        assert_eq!(PRECISION_F32.exponent_bits, 8);
        assert_eq!(PRECISION_F32.exponent_bias, 127);
        assert!(PRECISION_F32.is_native_declaration());
        assert!((PRECISION_F32.epsilon - f32::EPSILON as f64).abs() < 1e-20);
    }

    #[test]
    fn precision_f64_sanity() {
        assert_eq!(PRECISION_F64.total_bits, 64);
        assert_eq!(PRECISION_F64.mantissa_bits, 52);
        assert_eq!(PRECISION_F64.significand_bits(), 53);
        assert_eq!(PRECISION_F64.exponent_bits, 11);
        assert_eq!(PRECISION_F64.exponent_bias, 1023);
        assert_eq!(PRECISION_F64.epsilon, f64::EPSILON);
    }

    #[test]
    fn wide_precision_proxy_declarations_are_visible() {
        let f80 = precision_family_declaration("float80").expect("float80 declaration");
        let f128 = precision_family_declaration("float128").expect("float128 declaration");
        assert_eq!(f80.total_bits, 80);
        assert_eq!(f80.mantissa_bits, 63);
        assert!(f80.proxy_declaration);
        assert_eq!(f128.total_bits, 128);
        assert_eq!(f128.mantissa_bits, 112);
        assert!(f128.proxy_declaration);
    }

    #[test]
    fn native_wide_precision_bridge_state_is_visible() {
        let f80 = native_wide_precision_descriptor("float80").expect("float80 bridge");
        let f128 = native_wide_precision_descriptor("float128").expect("float128 bridge");

        assert_eq!(f80.backing_precision, WidePrecisionLane::DD);
        assert!(f80.native_roundtrip_ready);
        assert!(f80.surface_range_proxy);
        assert_eq!(f80.min_subnormal_exp2, -16445);
        assert_eq!(f80.min_normal_exp2, -16382);
        assert_eq!(f80.max_finite_exp2, 16383);

        assert_eq!(f128.backing_precision, WidePrecisionLane::QD);
        assert!(!f128.native_roundtrip_ready);
        assert!(f128.surface_range_proxy);
        assert_eq!(f128.min_subnormal_exp2, -16494);
    }

    #[test]
    fn native_wide_precision_descriptor_catalog_lists_both_bridge_lanes() {
        let descriptors = native_wide_precision_descriptors();

        assert_eq!(descriptors.len(), 2);
        assert_eq!(descriptors[0], NATIVE_WIDE_F80);
        assert_eq!(descriptors[1], NATIVE_WIDE_F128);
        assert!(descriptors[0].native_roundtrip_ready);
        assert!(!descriptors[1].native_roundtrip_ready);
    }

    #[test]
    fn exception_flags_raise_test_clear() {
        let mut flags = ExceptionFlags::new();
        assert!(!flags.test(FpException::Overflow));
        flags.raise(FpException::Overflow, 1.0e308);
        assert!(flags.test(FpException::Overflow));
        assert_eq!(flags.overflow.count, 1);
        flags.clear(FpException::Overflow);
        assert!(!flags.test(FpException::Overflow));
    }

    #[test]
    fn exception_record_first_last() {
        let mut record = ExceptionRecord::new();
        record.raise_with_context(1.0, "float_model.test.first", 11);
        record.raise_with_context(2.0, "float_model.test.second", 27);
        assert_eq!(record.first_value(), Some(1.0));
        assert_eq!(record.last_value(), Some(2.0));
        assert_eq!(record.count, 2);
        assert_eq!(record.first_location(), Some("float_model.test.first"));
        assert_eq!(record.first_trigger_ns, 11);
        assert_eq!(record.last_trigger_ns, 27);
    }

    #[test]
    fn float_environment_rounding_snapshot() {
        let mut env = FloatEnvironment::default_f64();
        let snapshot = env.save_rounding_snapshot();
        assert_eq!(snapshot.current_mode, RoundingMode::NearestEven);
        assert_eq!(snapshot.previous_mode, RoundingMode::NearestEven);
        assert_eq!(snapshot.switch_count, 0);
        assert!(snapshot.thread_local);

        let undo = env.set_rounding_mode(RoundingMode::TowardZero);
        assert_eq!(env.rounding_mode, RoundingMode::TowardZero);
        assert_eq!(env.previous_rounding_mode, RoundingMode::NearestEven);
        assert_eq!(env.round_switch_count, 1);
        assert_eq!(undo.current_mode, RoundingMode::NearestEven);
        assert_eq!(undo.previous_mode, RoundingMode::NearestEven);
        assert_eq!(undo.switch_count, 0);

        let active = env.save_rounding_snapshot();
        assert_eq!(active.current_mode, RoundingMode::TowardZero);
        assert_eq!(active.previous_mode, RoundingMode::NearestEven);
        assert_eq!(active.switch_count, 1);
        assert!(active.thread_local);

        env.restore_rounding_mode(&snapshot);
        assert_eq!(env.rounding_mode, RoundingMode::NearestEven);
        assert_eq!(env.previous_rounding_mode, RoundingMode::NearestEven);
        assert_eq!(env.round_switch_count, 0);
    }

    #[test]
    fn foundation_freeze_formal_objects_are_complete() {
        let objects = float_model_formal_objects();
        assert_eq!(objects.len(), 4);
        assert_eq!(objects[0].object_id, "precision_family_declaration");
        assert_eq!(
            objects[1].asset_path,
            "数值内核结果对象包/rounding_mode_snapshot"
        );
        assert_eq!(
            objects[2].asset_path,
            "数值内核结果对象包/exception_flag_record"
        );
        assert_eq!(objects[3].object_id, "reference_comparison_archive");
        assert_eq!(
            objects[0].asset_path,
            "数值内核结果对象包/precision_family_declaration"
        );
    }

    #[test]
    fn workflow_contracts_bind_required_objects() {
        let workflows = float_model_required_workflows();
        assert_eq!(workflows.len(), 3);
        assert!(workflows[0]
            .required_objects
            .contains(&"precision_family_declaration"));
        assert!(workflows[2]
            .required_objects
            .contains(&"reference_comparison_archive"));
    }

    #[test]
    fn acceptance_gates_cover_three_dimensions() {
        let gates = float_model_acceptance_gates();
        assert_eq!(gates.len(), 12);
        assert!(gates
            .iter()
            .any(|gate| gate.dimension == "functional_completeness"));
        assert!(gates
            .iter()
            .any(|gate| gate.dimension == "numerical_stability"));
        assert!(gates
            .iter()
            .any(|gate| gate.dimension == "performance_ceiling"));
    }

    #[test]
    fn workspace_entry_routes_whole_machine_targets() {
        let entry = float_model_workspace_entry();
        assert_eq!(entry.entry_id, "workspace_entry.numeric_float_model");
        assert_eq!(entry.integration_targets.len(), 3);
        assert_eq!(entry.asset_inventory.len(), 22);
        assert_eq!(entry.document_asset_paths.len(), 22);
        assert_eq!(entry.formal_object_entry_routes.len(), 3);
        assert_eq!(entry.served_roles.len(), 2);
        assert!(entry
            .integration_targets
            .contains(&"desktop_shell.workspace"));
        assert!(entry.integration_targets.contains(&"task_scheduler"));
        assert!(entry.integration_targets.contains(&"project_space"));
        assert_eq!(entry.public_sample_assets.len(), 4);
        assert_eq!(entry.internal_validation_sample_assets.len(), 2);
        assert_eq!(
            entry.public_sample_assets[0],
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json"
        );
        assert_eq!(
            entry.public_sample_assets[1],
            "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json"
        );
        assert_eq!(
            entry.public_sample_assets[2],
            "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json"
        );
        assert_eq!(
            entry.public_sample_assets[3],
            "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json"
        );
        assert_eq!(
            entry.internal_validation_sample_assets[0],
            "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json"
        );
        assert_eq!(
            entry.internal_validation_sample_assets[1],
            "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json"
        );
        assert!(entry.asset_inventory.contains(
            &"rsrc/hala-numeric/documentation/float_model_foundation_contract.json"
        ));
        assert!(entry.document_asset_paths.iter().any(|route| {
            route.document_key == "float_model_foundation_contract"
                && route.asset_path
                    == "rsrc/hala-numeric/documentation/float_model_foundation_contract.json"
        }));
        let project_routes = entry
            .formal_object_entry_routes
            .iter()
            .find(|routes| routes.entry_target == "project_space")
            .expect("project-space routes");
        assert!(project_routes.formal_object_routes.iter().any(|route| {
            route.object_id == "reference_comparison_archive"
                && route.route
                    == "hala://project/numeric/float-model-assets/reference_comparison_archive"
        }));
    }

    #[test]
    fn embedded_assets_reference_foundation_packet() {
        assert!(
            float_model_foundation_freeze_json().contains("\"packet\": \"P1-FLOAT-MODEL-001\"")
        );
        assert!(float_model_foundation_contract_json()
            .contains("\"document_id\": \"float_model_foundation_contract\""));
        assert!(float_model_precision_family_declaration_object_json()
            .contains("\"document_id\": \"precision_family_declaration\""));
        assert!(float_model_rounding_mode_snapshot_object_json()
            .contains("\"document_id\": \"rounding_mode_snapshot\""));
        assert!(float_model_exception_flag_record_object_json()
            .contains("\"document_id\": \"exception_flag_record\""));
        assert!(float_model_reference_comparison_archive_object_json()
            .contains("\"document_id\": \"reference_comparison_archive\""));
        assert!(float_model_acceptance_report_json().contains("\"passed\": true"));
        assert!(
            float_model_workspace_entry_json().contains("workspace_entry.numeric_float_model")
        );
        assert!(
            float_model_teaching_sample_json().contains("\"name\": \"float_model_teaching_sample\"")
        );
        assert!(float_model_input_unit_normalization_sample_json()
            .contains("\"name\": \"input_unit_normalization_sample\""));
        assert!(float_model_error_stability_repro_sample_json()
            .contains("\"name\": \"error_stability_repro_sample\""));
        assert!(float_model_batch_validation_json()
            .contains("\"name\": \"reference_compare_batch_validation\""));
        assert!(float_model_exception_batch_replay_json()
            .contains("\"name\": \"exception_flag_record_batch_replay\""));
    }

    #[test]
    fn writeback_entrypoint_exposes_all_foundation_assets() {
        let writeback = float_model_write_foundation_assets();
        assert_eq!(
            writeback.process_id,
            "float_model_foundation_asset_writeback"
        );
        assert_eq!(
            writeback.entrypoint,
            "hala.numeric.float_model_write_foundation_assets"
        );
        assert_eq!(writeback.assets.len(), 22);
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/documentation/float_model_rounding_mode_snapshot_object.json"
                && asset
                    .contents
                    .contains("\"document_id\": \"rounding_mode_snapshot\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/documentation/float_model_exception_flag_record_object.json"
                && asset
                    .contents
                    .contains("\"document_id\": \"exception_flag_record\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/documentation/float_model_reference_comparison_archive_object.json"
                && asset
                    .contents
                    .contains("\"document_id\": \"reference_comparison_archive\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/packages/float_model_result_object_pack.json"
                && asset
                    .contents
                    .contains("\"pack_id\": \"float_model_result_object_pack\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json"
                && asset
                    .contents
                    .contains("\"pack_id\": \"float_model_diagnostic_cache_pack\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json"
                && asset
                    .contents
                    .contains("\"workflow_id\": \"precision_policy_confirmation\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json"
                && asset
                    .contents
                    .contains("\"workflow_id\": \"input_unit_normalization\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json"
                && asset
                    .contents
                    .contains("\"workflow_id\": \"algorithm_error_budgeting\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json"
                && asset
                    .contents
                    .contains("\"profile_id\": \"float_model_hardware_promotion_evaluation\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json"
                && asset
                    .contents
                    .contains("\"bridge_catalog\": \"float_model_external_bridge_plan\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json"
                && asset
                    .contents
                    .contains("\"name\": \"exception_flag_record_batch_replay\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json"
                && asset
                    .contents
                    .contains("\"name\": \"float_model_teaching_sample\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json"
                && asset
                    .contents
                    .contains("\"name\": \"input_unit_normalization_sample\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json"
                && asset
                    .contents
                    .contains("\"name\": \"error_stability_repro_sample\"")
        }));
    }

    #[test]
    fn document_key_routes_resolve_embedded_assets() {
        let routes = float_model_document_asset_paths();
        assert_eq!(routes.len(), 22);
        assert!(routes.iter().any(|route| {
            route.document_key == "float_model_foundation_contract"
                && route.asset_path
                    == "rsrc/hala-numeric/documentation/float_model_foundation_contract.json"
        }));
        assert!(routes.iter().all(|route| {
            FLOAT_MODEL_FOUNDATION_WRITEBACK_ASSETS
                .iter()
                .any(|asset| asset.path == route.asset_path)
        }));

        let contract = float_model_document("float_model_foundation_contract")
            .expect("foundation contract document route");
        assert_eq!(
            float_model_document_asset_path("float_model_foundation_contract"),
            Some(contract.path)
        );
        assert!(contract
            .contents
            .contains("\"document_id\": \"float_model_foundation_contract\""));

        let workspace = float_model_document("workspace_entry.numeric_float_model")
            .expect("workspace entry document route");
        assert!(workspace
            .contents
            .contains("\"entry_id\": \"workspace_entry.numeric_float_model\""));

        let precision_family = float_model_document("precision_family_declaration")
            .expect("precision family declaration document route");
        assert!(precision_family
            .contents
            .contains("\"document_id\": \"precision_family_declaration\""));
        let rounding_snapshot = float_model_document("rounding_mode_snapshot")
            .expect("rounding snapshot document route");
        assert!(rounding_snapshot
            .contents
            .contains("\"document_id\": \"rounding_mode_snapshot\""));
        let exception_record = float_model_document("exception_flag_record")
            .expect("exception record document route");
        assert!(exception_record
            .contents
            .contains("\"document_id\": \"exception_flag_record\""));
        let reference_archive = float_model_document("reference_comparison_archive")
            .expect("reference archive document route");
        assert!(reference_archive
            .contents
            .contains("\"document_id\": \"reference_comparison_archive\""));
        let teaching_sample = float_model_document("float_model_teaching_sample")
            .expect("teaching sample document route");
        assert!(teaching_sample
            .contents
            .contains("\"name\": \"float_model_teaching_sample\""));
        let normalization_sample = float_model_document("input_unit_normalization_sample")
            .expect("normalization sample document route");
        assert!(normalization_sample
            .contents
            .contains("\"name\": \"input_unit_normalization_sample\""));
        let repro_sample = float_model_document("error_stability_repro_sample")
            .expect("repro sample document route");
        assert!(repro_sample
            .contents
            .contains("\"name\": \"error_stability_repro_sample\""));
    }

    #[test]
    fn document_key_status_and_writeback_follow_route_layer() {
        let temp_root = std::env::temp_dir().join(format!(
            "hala-float-model-document-route-{}-{}",
            std::process::id(),
            next_logical_timestamp_ns()
        ));
        let expected_rel_path =
            Path::new("rsrc/hala-numeric/documentation/float_model_foundation_contract.json");

        let before = float_model_document_status_at("float_model_foundation_contract", &temp_root)
            .expect("missing document status");
        assert!(!before.exists);
        assert!(!before.in_sync);
        assert_eq!(before.resolved_path, temp_root.join(expected_rel_path));

        let written_path =
            float_model_write_foundation_document("float_model_foundation_contract", &temp_root)
                .expect("write foundation contract by document key");
        assert_eq!(written_path, temp_root.join(expected_rel_path));

        let after = float_model_document_status_at("float_model_foundation_contract", &temp_root)
            .expect("written document status");
        assert!(after.exists);
        assert!(after.in_sync);
        assert_eq!(
            fs::read_to_string(&written_path).expect("read written foundation contract"),
            float_model_foundation_contract_json()
        );

        let batch_paths = float_model_write_foundation_documents(
            &[
                "float_model_foundation_contract",
                "workspace_entry.numeric_float_model",
            ],
            &temp_root,
        )
        .expect("batch write foundation documents");
        assert_eq!(batch_paths.len(), 2);
        assert_eq!(batch_paths[0], temp_root.join(expected_rel_path));
        assert_eq!(
            batch_paths[1],
            temp_root.join("rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json")
        );

        let _ = fs::remove_dir_all(&temp_root);
    }

    #[test]
    fn warning_snapshot_captures_proxy_precision_and_fp_exceptions() {
        let mut env = FloatEnvironment::default_f64();
        env.precision = PRECISION_F80;
        env.set_rounding_mode(RoundingMode::TowardZero);
        env.exceptions.raise(FpException::Overflow, f64::MAX);
        env.exceptions.raise(FpException::Inexact, 1.0 / 3.0);

        let snapshot = float_model_warning_snapshot(&env, 123).expect("warning snapshot");
        assert_eq!(snapshot.total_count(), 4);
        assert!(snapshot
            .entries()
            .iter()
            .any(|entry| entry.domain() == "float_model.precision"));
        assert!(snapshot
            .entries()
            .iter()
            .any(|entry| entry.domain() == "float_model.rounding"));
        assert!(snapshot
            .entries()
            .iter()
            .any(|entry| entry.code() == FpException::Overflow.warning_code()));
        assert!(snapshot
            .entries()
            .iter()
            .any(|entry| entry.code() == FpException::Inexact.warning_code()));
    }

    #[test]
    fn diagnostic_snapshot_routes_warning_counts_into_runtime_surface() {
        let mut env = FloatEnvironment::default_f64();
        env.exceptions.raise(FpException::Overflow, f64::MAX);
        let warnings = float_model_warning_snapshot(&env, 456).expect("warning snapshot");
        let snapshot =
            float_model_diagnostic_snapshot(&env, &warnings, 456, 0x12).expect("diagnostics");
        assert_eq!(snapshot.total_warnings(), warnings.total_count() as i32);
        assert_eq!(snapshot.warning_count(WarningLevel::High), 1);
        assert_eq!(snapshot.cpu_features(), 0x12);
    }

    #[test]
    fn exception_flag_record_archive_exports_runtime_tags_and_evidence() {
        let mut env = FloatEnvironment::default_f64();
        env.exceptions
            .overflow
            .raise_with_context(f64::MAX, "float_model.test.overflow", 99);

        let archive = env.exception_flag_record_archive();
        assert_eq!(archive.object_id, "exception_flag_record");
        assert!(archive.active_flags.contains(&FpException::Overflow));
        assert_eq!(
            archive.diagnostic_tags,
            vec!["runtime.error_model", "runtime.diagnostic_tags"]
        );
        assert_eq!(
            archive.overflow.first_trigger_location,
            Some("float_model.test.overflow")
        );
        assert_eq!(archive.overflow.first_trigger_ns, 99);
    }

    #[test]
    fn reference_compare_batch_executes_through_runtime_task_boundary() {
        let token = CancellationToken::new();
        let requests = vec![
            ReferenceCompareRequest::new("sqrt2", 2.0f64.sqrt(), std::f64::consts::SQRT_2, 1e-12),
            ReferenceCompareRequest::new("pi", std::f64::consts::PI, std::f64::consts::PI, 0.0),
        ];

        match execute_reference_compare_batch(&token, &requests) {
            TaskOutcome::Success(batch) => {
                assert_eq!(batch.request_count, 2);
                assert_eq!(batch.passed_count, 2);
                assert_eq!(batch.failed_count, 0);
                assert_eq!(batch.comparisons.len(), 2);
                assert_eq!(batch.archives.len(), 2);
                assert_eq!(batch.archives[0].object_id, "reference_comparison_archive");
            }
            other => panic!("unexpected task outcome: {other:?}"),
        }
    }

    #[test]
    fn reference_compare_batch_respects_runtime_cancellation() {
        let token = CancellationToken::new();
        token.cancel();
        let requests = vec![ReferenceCompareRequest::new("cancelled", 1.0, 1.0, 0.0)];

        match execute_reference_compare_batch(&token, &requests) {
            TaskOutcome::Cancelled(error) => assert_eq!(error.code(), ErrorCode::Cancelled),
            other => panic!("unexpected task outcome: {other:?}"),
        }
    }

    #[test]
    fn reference_compare_accepts_paired_nan_and_same_sign_infinity() {
        let paired_nan = reference_compare_f64(f64::NAN, f64::NAN, 0.0);
        assert!(paired_nan.within_tolerance);
        assert_eq!(paired_nan.ulp_error, 0);
        assert!(paired_nan.both_nan);
        assert!(paired_nan.passed);

        let paired_inf = reference_compare_f64(f64::INFINITY, f64::INFINITY, 0.0);
        assert!(paired_inf.within_tolerance);
        assert_eq!(paired_inf.ulp_error, 0);
        assert!(paired_inf.both_inf);

        let opposite_inf = reference_compare_f64(f64::INFINITY, f64::NEG_INFINITY, 0.0);
        assert!(!opposite_inf.within_tolerance);
        assert_eq!(opposite_inf.ulp_error, u64::MAX);
    }

    #[test]
    fn reference_comparison_archive_keeps_three_gate_contract() {
        let comparison = reference_compare_with_policy_f64(
            2.0f64.sqrt(),
            std::f64::consts::SQRT_2,
            1e-12,
            1e-12,
            4,
        );
        let archive = comparison.to_archive();
        assert_eq!(archive.object_id, "reference_comparison_archive");
        assert!(archive.comparison.within_abs_tol);
        assert!(archive.comparison.within_rel_tol);
        assert!(archive.comparison.within_ulp_tol);
        assert!(archive.comparison.passed);
        assert!(archive
            .comparison
            .interpretation
            .contains("abs, rel, and ulp gates"));
    }
}
