//! Interval arithmetic and trusted range carriers for the numeric kernel.

use core::ops::{Add, Div, Mul, Neg, Sub};

#[inline]
fn next_down(x: f64) -> f64 {
    if x.is_nan() {
        return x;
    }
    if x == f64::NEG_INFINITY {
        return x;
    }
    let bits = x.to_bits();
    if (bits & 0x7FFF_FFFF_FFFF_FFFF) == 0 {
        return f64::from_bits(0x8000_0000_0000_0001);
    }
    if x > 0.0 {
        f64::from_bits(bits - 1)
    } else {
        f64::from_bits(bits + 1)
    }
}

#[inline]
fn next_up(x: f64) -> f64 {
    if x.is_nan() {
        return x;
    }
    if x == f64::INFINITY {
        return x;
    }
    let bits = x.to_bits();
    if (bits & 0x7FFF_FFFF_FFFF_FFFF) == 0 {
        return f64::from_bits(1);
    }
    if x > 0.0 {
        f64::from_bits(bits + 1)
    } else {
        f64::from_bits(bits - 1)
    }
}

#[inline]
fn round_down(x: f64) -> f64 {
    next_down(x)
}

#[inline]
fn round_up(x: f64) -> f64 {
    next_up(x)
}

#[inline]
fn outward_lo(x: f64) -> f64 {
    if x.is_nan() || x == 0.0 {
        x
    } else {
        round_down(x)
    }
}

#[inline]
fn outward_hi(x: f64) -> f64 {
    if x.is_nan() || x == 0.0 {
        x
    } else {
        round_up(x)
    }
}

#[inline]
fn mul_extended(a: f64, b: f64) -> f64 {
    if (a == 0.0 && b.is_infinite()) || (b == 0.0 && a.is_infinite()) {
        if a.is_sign_negative() ^ b.is_sign_negative() {
            -0.0
        } else {
            0.0
        }
    } else {
        a * b
    }
}

fn interval_from_candidates(candidates: &[f64]) -> Interval {
    let mut lo = f64::INFINITY;
    let mut hi = f64::NEG_INFINITY;
    let mut found = false;

    for &candidate in candidates {
        if candidate.is_nan() {
            continue;
        }
        found = true;
        lo = lo.min(candidate);
        hi = hi.max(candidate);
    }

    if !found {
        return Interval::ENTIRE;
    }

    Interval {
        lo: outward_lo(lo),
        hi: outward_hi(hi),
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Interval {
    pub lo: f64,
    pub hi: f64,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum IntervalClass {
    Proper,
    Empty,
    Entire,
    HalfInf,
    Point,
    Invalid,
}

impl IntervalClass {
    pub fn as_str(self) -> &'static str {
        match self {
            IntervalClass::Proper => "proper",
            IntervalClass::Empty => "empty",
            IntervalClass::Entire => "entire",
            IntervalClass::HalfInf => "half_inf",
            IntervalClass::Point => "point",
            IntervalClass::Invalid => "invalid",
        }
    }
}

impl Interval {
    pub const EMPTY: Self = Self {
        lo: f64::INFINITY,
        hi: f64::NEG_INFINITY,
    };
    pub const ENTIRE: Self = Self {
        lo: f64::NEG_INFINITY,
        hi: f64::INFINITY,
    };
    pub const ZERO: Self = Self { lo: 0.0, hi: 0.0 };
    pub const ONE: Self = Self { lo: 1.0, hi: 1.0 };

    pub fn from_f64(x: f64) -> Self {
        Self { lo: x, hi: x }
    }

    pub fn from_bounds(lo: f64, hi: f64) -> Self {
        Self { lo, hi }
    }

    pub fn from_midrad(mid: f64, rad: f64) -> Self {
        let r = rad.abs();
        Self {
            lo: round_down(mid - r),
            hi: round_up(mid + r),
        }
    }

    pub fn classify(self) -> IntervalClass {
        if self.lo.is_nan() || self.hi.is_nan() {
            return IntervalClass::Invalid;
        }
        if self.lo > self.hi {
            return IntervalClass::Empty;
        }
        if self.lo == f64::NEG_INFINITY && self.hi == f64::INFINITY {
            return IntervalClass::Entire;
        }
        if self.lo == f64::NEG_INFINITY || self.hi == f64::INFINITY {
            return IntervalClass::HalfInf;
        }
        if self.lo == self.hi {
            return IntervalClass::Point;
        }
        IntervalClass::Proper
    }

    pub fn width(self) -> f64 {
        if self.lo > self.hi {
            0.0
        } else {
            self.hi - self.lo
        }
    }

    pub fn midpoint(self) -> f64 {
        0.5 * (self.lo + self.hi)
    }

    pub fn radius(self) -> f64 {
        0.5 * (self.hi - self.lo)
    }

    pub fn contains(self, x: f64) -> bool {
        x >= self.lo && x <= self.hi
    }

    pub fn contains_iv(self, other: Self) -> bool {
        other.lo >= self.lo && other.hi <= self.hi
    }

    pub fn overlaps(self, other: Self) -> bool {
        self.lo <= other.hi && other.lo <= self.hi
    }

    pub fn is_empty(self) -> bool {
        self.lo > self.hi
    }

    pub fn is_entire(self) -> bool {
        self.lo == f64::NEG_INFINITY && self.hi == f64::INFINITY
    }

    pub fn abs(self) -> Self {
        if self.lo >= 0.0 {
            return self;
        }
        if self.hi <= 0.0 {
            return Self {
                lo: -self.hi,
                hi: -self.lo,
            };
        }
        Self {
            lo: 0.0,
            hi: self.lo.abs().max(self.hi),
        }
    }

    pub fn sqr(self) -> Self {
        if self.lo >= 0.0 {
            return Self {
                lo: round_down(self.lo * self.lo),
                hi: round_up(self.hi * self.hi),
            };
        }
        if self.hi <= 0.0 {
            return Self {
                lo: round_down(self.hi * self.hi),
                hi: round_up(self.lo * self.lo),
            };
        }
        let m = self.lo.abs().max(self.hi);
        Self {
            lo: 0.0,
            hi: round_up(m * m),
        }
    }

    pub fn sqrt(self) -> Self {
        if self.hi < 0.0 {
            return Self::EMPTY;
        }
        let lo = if self.lo <= 0.0 { 0.0 } else { self.lo };
        let slo = if lo > 0.0 { round_down(lo.sqrt()) } else { 0.0 };
        let shi = round_up(self.hi.sqrt());
        Self { lo: slo, hi: shi }
    }

    pub fn recip(self) -> Self {
        if self.is_empty() {
            return Self::EMPTY;
        }
        if self.lo <= 0.0 && self.hi >= 0.0 {
            return Self::ENTIRE;
        }
        Self {
            lo: outward_lo(1.0 / self.hi),
            hi: outward_hi(1.0 / self.lo),
        }
    }

    pub fn add_f64(self, b: f64) -> Self {
        Self {
            lo: round_down(self.lo + b),
            hi: round_up(self.hi + b),
        }
    }

    pub fn mul_f64(self, b: f64) -> Self {
        if self.is_empty() {
            return Self::EMPTY;
        }
        if b >= 0.0 {
            Self {
                lo: outward_lo(mul_extended(self.lo, b)),
                hi: outward_hi(mul_extended(self.hi, b)),
            }
        } else {
            Self {
                lo: outward_lo(mul_extended(self.hi, b)),
                hi: outward_hi(mul_extended(self.lo, b)),
            }
        }
    }

    pub fn intersect(self, other: Self) -> Self {
        let r = Self {
            lo: self.lo.max(other.lo),
            hi: self.hi.min(other.hi),
        };
        if r.lo > r.hi {
            Self::EMPTY
        } else {
            r
        }
    }

    pub fn hull(self, other: Self) -> Self {
        Self {
            lo: self.lo.min(other.lo),
            hi: self.hi.max(other.hi),
        }
    }

    pub fn to_archive(&self) -> IntervalObjectArchive {
        IntervalObjectArchive {
            object_id: "interval_object",
            lo: self.lo,
            hi: self.hi,
            class_tag: self.classify().as_str(),
            width: self.width(),
            midpoint: self.midpoint(),
            radius: self.radius(),
            data_route: "hala://data/numeric/interval/interval_object",
            report_route: "hala://report/numeric/interval/interval_object",
            diagnostic_route: "hala://diagnostics/numeric/interval/interval_object",
        }
    }
}

impl Add for Interval {
    type Output = Self;

    fn add(self, rhs: Self) -> Self {
        Self {
            lo: round_down(self.lo + rhs.lo),
            hi: round_up(self.hi + rhs.hi),
        }
    }
}

impl Sub for Interval {
    type Output = Self;

    fn sub(self, rhs: Self) -> Self {
        Self {
            lo: round_down(self.lo - rhs.hi),
            hi: round_up(self.hi - rhs.lo),
        }
    }
}

impl Mul for Interval {
    type Output = Self;

    fn mul(self, rhs: Self) -> Self {
        if self.is_empty() || rhs.is_empty() {
            return Self::EMPTY;
        }

        let p1 = mul_extended(self.lo, rhs.lo);
        let p2 = mul_extended(self.lo, rhs.hi);
        let p3 = mul_extended(self.hi, rhs.lo);
        let p4 = mul_extended(self.hi, rhs.hi);
        interval_from_candidates(&[p1, p2, p3, p4])
    }
}

impl Div for Interval {
    type Output = Self;

    fn div(self, rhs: Self) -> Self {
        if self.is_empty() || rhs.is_empty() {
            return Self::EMPTY;
        }
        if rhs.lo <= 0.0 && rhs.hi >= 0.0 {
            return Self::ENTIRE;
        }
        let q1 = self.lo / rhs.lo;
        let q2 = self.lo / rhs.hi;
        let q3 = self.hi / rhs.lo;
        let q4 = self.hi / rhs.hi;
        interval_from_candidates(&[q1, q2, q3, q4])
    }
}

impl Neg for Interval {
    type Output = Self;

    fn neg(self) -> Self {
        Self {
            lo: -self.hi,
            hi: -self.lo,
        }
    }
}

impl core::fmt::Display for Interval {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        write!(f, "[{:.16e}, {:.16e}]", self.lo, self.hi)
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct BoundEvidence {
    pub interval: Interval,
    pub width: f64,
    pub midpoint: f64,
    pub radius: f64,
    pub relative_width: f64,
    pub source: String,
}

impl BoundEvidence {
    pub fn new(iv: Interval, source: &str) -> Self {
        let width = iv.width();
        let midpoint = iv.midpoint();
        let relative_width = if midpoint.abs() > 0.0 {
            width / midpoint.abs()
        } else {
            width
        };
        Self {
            interval: iv,
            width,
            midpoint,
            radius: iv.radius(),
            relative_width,
            source: source.to_string(),
        }
    }

    pub fn to_archive(&self) -> BoundEvidenceArchive {
        BoundEvidenceArchive {
            object_id: "bounding_error_evidence",
            interval_lo: self.interval.lo,
            interval_hi: self.interval.hi,
            width: self.width,
            midpoint: self.midpoint,
            radius: self.radius,
            relative_width: self.relative_width,
            source: self.source.clone(),
            data_route: "hala://data/numeric/interval/bounding_error_evidence",
            report_route: "hala://report/numeric/interval/bounding_error_evidence",
            diagnostic_route: "hala://diagnostics/numeric/interval/bounding_error_evidence",
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ContractionRecord {
    pub before: Interval,
    pub after: Interval,
    pub contraction_ratio: f64,
    pub method: String,
    pub iteration: u32,
}

#[derive(Debug, Clone, Default, PartialEq)]
pub struct ContractionLog {
    pub items: Vec<ContractionRecord>,
}

impl ContractionLog {
    pub fn new() -> Self {
        Self { items: Vec::new() }
    }

    pub fn record(&mut self, before: Interval, after: Interval, method: &str, iteration: u32) {
        let wb = before.width();
        let wa = after.width();
        let ratio = if wb > 0.0 { wa / wb } else { 1.0 };
        self.items.push(ContractionRecord {
            before,
            after,
            contraction_ratio: ratio,
            method: method.to_string(),
            iteration,
        });
    }
}

impl ContractionRecord {
    pub fn to_archive(&self) -> ContractionRecordArchive {
        ContractionRecordArchive {
            object_id: "range_contraction_record",
            before_lo: self.before.lo,
            before_hi: self.before.hi,
            after_lo: self.after.lo,
            after_hi: self.after.hi,
            contraction_ratio: self.contraction_ratio,
            method: self.method.clone(),
            iteration: self.iteration,
            data_route: "hala://data/numeric/interval/range_contraction_record",
            report_route: "hala://report/numeric/interval/range_contraction_record",
            diagnostic_route: "hala://diagnostics/numeric/interval/range_contraction_record",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AssertionType {
    Contains,
    Excludes,
    Positive,
    Negative,
    Bounded,
}

impl AssertionType {
    pub fn as_str(self) -> &'static str {
        match self {
            AssertionType::Contains => "contains",
            AssertionType::Excludes => "excludes",
            AssertionType::Positive => "positive",
            AssertionType::Negative => "negative",
            AssertionType::Bounded => "bounded",
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct Assertion {
    pub assert_type: AssertionType,
    pub interval: Interval,
    pub test_value: f64,
    pub threshold: f64,
    pub passed: bool,
    pub description: String,
}

impl Assertion {
    pub fn contains(iv: Interval, val: f64, desc: &str) -> Self {
        Self {
            assert_type: AssertionType::Contains,
            interval: iv,
            test_value: val,
            threshold: 0.0,
            passed: iv.contains(val),
            description: desc.to_string(),
        }
    }

    pub fn positive(iv: Interval, desc: &str) -> Self {
        Self {
            assert_type: AssertionType::Positive,
            interval: iv,
            test_value: 0.0,
            threshold: 0.0,
            passed: iv.lo > 0.0,
            description: desc.to_string(),
        }
    }

    pub fn negative(iv: Interval, desc: &str) -> Self {
        Self {
            assert_type: AssertionType::Negative,
            interval: iv,
            test_value: 0.0,
            threshold: 0.0,
            passed: iv.hi < 0.0,
            description: desc.to_string(),
        }
    }

    pub fn bounded(iv: Interval, threshold: f64, desc: &str) -> Self {
        Self {
            assert_type: AssertionType::Bounded,
            interval: iv,
            test_value: 0.0,
            threshold,
            passed: iv.width() < threshold,
            description: desc.to_string(),
        }
    }

    pub fn to_archive(&self) -> AssertionArchive {
        AssertionArchive {
            object_id: "trusted_assertion_card",
            assertion_type: self.assert_type.as_str(),
            interval_lo: self.interval.lo,
            interval_hi: self.interval.hi,
            test_value: self.test_value,
            threshold: self.threshold,
            passed: self.passed,
            description: self.description.clone(),
            data_route: "hala://data/numeric/interval/trusted_assertion_card",
            report_route: "hala://report/numeric/interval/trusted_assertion_card",
            diagnostic_route: "hala://diagnostics/numeric/interval/trusted_assertion_card",
        }
    }
}

pub fn interval_newton_step<F, DF>(f: F, df: DF, x: Interval) -> Interval
where
    F: Fn(Interval) -> Interval,
    DF: Fn(Interval) -> Interval,
{
    let m = x.midpoint();
    let fm = f(Interval::from_f64(m));
    let dfx = df(x);

    if dfx.lo <= 0.0 && dfx.hi >= 0.0 {
        return x;
    }

    let ratio = fm / dfx;
    let newton = Interval::from_f64(m) - ratio;
    newton.intersect(x)
}

pub const INTERVAL_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/interval_foundation_freeze.json");
pub const INTERVAL_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/interval_foundation_contract.json");
pub const INTERVAL_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/interval_result_object_pack.json");
pub const INTERVAL_PROJECT_ENGINEERING_PACKAGE_JSON: &str =
    include_str!("../packages/interval_project_engineering_package.json");
pub const INTERVAL_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../public_samples/interval_public_samples.json");
pub const INTERVAL_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/interval_workflow_templates.json");
pub const INTERVAL_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/interval_workspace_entry.json");
pub const INTERVAL_REPORT_ARCHIVE_JSON: &str =
    include_str!("../reports/interval_report_archive.json");
pub const INTERVAL_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance_reports/interval_foundation_freeze_regression.json");

pub fn interval_foundation_freeze_json() -> &'static str {
    INTERVAL_FOUNDATION_FREEZE_JSON
}

pub fn interval_foundation_contract_json() -> &'static str {
    INTERVAL_FOUNDATION_CONTRACT_JSON
}

pub fn interval_result_object_pack_json() -> &'static str {
    INTERVAL_RESULT_OBJECT_PACK_JSON
}

pub fn interval_project_engineering_package_json() -> &'static str {
    INTERVAL_PROJECT_ENGINEERING_PACKAGE_JSON
}

pub fn interval_public_samples_json() -> &'static str {
    INTERVAL_PUBLIC_SAMPLES_JSON
}

pub fn interval_template_bundle_json() -> &'static str {
    INTERVAL_TEMPLATE_BUNDLE_JSON
}

pub fn interval_workspace_entry_json() -> &'static str {
    INTERVAL_WORKSPACE_ENTRY_JSON
}

pub fn interval_report_archive_json() -> &'static str {
    INTERVAL_REPORT_ARCHIVE_JSON
}

pub fn interval_acceptance_report_json() -> &'static str {
    INTERVAL_ACCEPTANCE_REPORT_JSON
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct IntervalFoundationAssetDocument {
    pub path: &'static str,
    pub contents: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct IntervalFoundationAssetWriteback {
    pub process_id: &'static str,
    pub entrypoint: &'static str,
    pub assets: &'static [IntervalFoundationAssetDocument],
}

pub const INTERVAL_FOUNDATION_WRITEBACK_ASSETS: [IntervalFoundationAssetDocument; 9] = [
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/assets/interval_foundation_freeze.json",
        contents: INTERVAL_FOUNDATION_FREEZE_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/interval_foundation_contract.json",
        contents: INTERVAL_FOUNDATION_CONTRACT_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/packages/interval_result_object_pack.json",
        contents: INTERVAL_RESULT_OBJECT_PACK_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/packages/interval_project_engineering_package.json",
        contents: INTERVAL_PROJECT_ENGINEERING_PACKAGE_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/templates/interval_workflow_templates.json",
        contents: INTERVAL_TEMPLATE_BUNDLE_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/interval_public_samples.json",
        contents: INTERVAL_PUBLIC_SAMPLES_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/workspace_entry/interval_workspace_entry.json",
        contents: INTERVAL_WORKSPACE_ENTRY_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/reports/interval_report_archive.json",
        contents: INTERVAL_REPORT_ARCHIVE_JSON,
    },
    IntervalFoundationAssetDocument {
        path: "rsrc/hala-numeric/acceptance_reports/interval_foundation_freeze_regression.json",
        contents: INTERVAL_ACCEPTANCE_REPORT_JSON,
    },
];

pub const INTERVAL_FOUNDATION_ASSET_WRITEBACK: IntervalFoundationAssetWriteback =
    IntervalFoundationAssetWriteback {
        process_id: "interval_foundation_asset_writeback",
        entrypoint: "hala.numeric.interval_write_foundation_assets",
        assets: &INTERVAL_FOUNDATION_WRITEBACK_ASSETS,
    };

pub fn interval_write_foundation_assets() -> &'static IntervalFoundationAssetWriteback {
    &INTERVAL_FOUNDATION_ASSET_WRITEBACK
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct IntervalFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub public_object: &'static str,
    pub object_kind: &'static str,
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct IntervalWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct IntervalAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_name: &'static str,
    pub threshold_text: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct IntervalWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub result_object_pack_asset: &'static str,
    pub project_package_asset: &'static str,
    pub template_bundle_asset: &'static str,
    pub contract_asset: &'static str,
    pub report_archive_asset: &'static str,
    pub acceptance_report_asset: &'static str,
    pub integration_targets: &'static [&'static str],
    pub asset_bundles: &'static [&'static str],
}

#[derive(Debug, Clone, PartialEq)]
pub struct IntervalObjectArchive {
    pub object_id: &'static str,
    pub lo: f64,
    pub hi: f64,
    pub class_tag: &'static str,
    pub width: f64,
    pub midpoint: f64,
    pub radius: f64,
    pub data_route: &'static str,
    pub report_route: &'static str,
    pub diagnostic_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct BoundEvidenceArchive {
    pub object_id: &'static str,
    pub interval_lo: f64,
    pub interval_hi: f64,
    pub width: f64,
    pub midpoint: f64,
    pub radius: f64,
    pub relative_width: f64,
    pub source: String,
    pub data_route: &'static str,
    pub report_route: &'static str,
    pub diagnostic_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ContractionRecordArchive {
    pub object_id: &'static str,
    pub before_lo: f64,
    pub before_hi: f64,
    pub after_lo: f64,
    pub after_hi: f64,
    pub contraction_ratio: f64,
    pub method: String,
    pub iteration: u32,
    pub data_route: &'static str,
    pub report_route: &'static str,
    pub diagnostic_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct AssertionArchive {
    pub object_id: &'static str,
    pub assertion_type: &'static str,
    pub interval_lo: f64,
    pub interval_hi: f64,
    pub test_value: f64,
    pub threshold: f64,
    pub passed: bool,
    pub description: String,
    pub data_route: &'static str,
    pub report_route: &'static str,
    pub diagnostic_route: &'static str,
}

pub const INTERVAL_FORMAL_OBJECTS: [IntervalFormalObject; 4] = [
    IntervalFormalObject {
        object_id: "interval_object",
        display_name: "Interval Object",
        public_object: "hala.numeric.Interval",
        object_kind: "range_carrier",
        commitment_level: "public_mainline",
    },
    IntervalFormalObject {
        object_id: "bounding_error_evidence",
        display_name: "Bounding Error Evidence",
        public_object: "hala.numeric.BoundEvidence",
        object_kind: "evidence_archive",
        commitment_level: "public_mainline",
    },
    IntervalFormalObject {
        object_id: "range_contraction_record",
        display_name: "Range Contraction Record",
        public_object: "hala.numeric.ContractionRecord",
        object_kind: "contraction_archive",
        commitment_level: "public_mainline",
    },
    IntervalFormalObject {
        object_id: "trusted_assertion_card",
        display_name: "Trusted Assertion Card",
        public_object: "hala.numeric.IntervalAssertion",
        object_kind: "assertion_card",
        commitment_level: "public_mainline",
    },
];

pub const INTERVAL_REQUIRED_WORKFLOWS: [IntervalWorkflowContract; 3] = [
    IntervalWorkflowContract {
        workflow_id: "numeric_execution_batch_dispatch",
        display_name: "Numeric Execution Batch Dispatch",
        required_objects: &["interval_object", "range_contraction_record"],
        integration_targets: &["data_catalog", "report_system", "diagnostic_center"],
    },
    IntervalWorkflowContract {
        workflow_id: "result_interpretation_error_review",
        display_name: "Result Interpretation Error Review",
        required_objects: &[
            "interval_object",
            "bounding_error_evidence",
            "trusted_assertion_card",
        ],
        integration_targets: &["data_catalog", "report_system", "diagnostic_center"],
    },
    IntervalWorkflowContract {
        workflow_id: "performance_diagnostics_tuning",
        display_name: "Performance Diagnostics Tuning",
        required_objects: &[
            "bounding_error_evidence",
            "range_contraction_record",
            "trusted_assertion_card",
        ],
        integration_targets: &["data_catalog", "report_system", "diagnostic_center"],
    },
];

pub const INTERVAL_ACCEPTANCE_GATES: [IntervalAcceptanceGate; 3] = [
    IntervalAcceptanceGate {
        gate_id: "interval_memory_envelope_gate",
        dimension: "memory_envelope",
        metric_name: "max_contraction_log_entries",
        threshold_text: "entries<=1 and contracted_width_lt_base_width",
    },
    IntervalAcceptanceGate {
        gate_id: "interval_diagnostics_gate",
        dimension: "error_diagnostics",
        metric_name: "assertion_passed_relative_width_contains_sqrt2",
        threshold_text:
            "assertion_passed=true and relative_width_positive=true and contains_sqrt2=true",
    },
    IntervalAcceptanceGate {
        gate_id: "interval_document_usability_gate",
        dimension: "document_usability",
        metric_name: "asset_and_sample_bundle_counts",
        threshold_text: "asset_count=6 and public_sample_count=2 and workflow_count=3",
    },
];

pub const INTERVAL_WORKSPACE_ENTRY: IntervalWorkspaceEntry = IntervalWorkspaceEntry {
    entry_id: "workspace_entry.numeric_interval_foundation",
    asset_path: "rsrc/hala-numeric/workspace_entry/interval_workspace_entry.json",
    result_object_pack_asset: "rsrc/hala-numeric/packages/interval_result_object_pack.json",
    project_package_asset: "rsrc/hala-numeric/packages/interval_project_engineering_package.json",
    template_bundle_asset: "rsrc/hala-numeric/templates/interval_workflow_templates.json",
    contract_asset: "rsrc/hala-numeric/documentation/interval_foundation_contract.json",
    report_archive_asset: "rsrc/hala-numeric/reports/interval_report_archive.json",
    acceptance_report_asset:
        "rsrc/hala-numeric/acceptance_reports/interval_foundation_freeze_regression.json",
    integration_targets: &["data_catalog", "report_system", "diagnostic_center"],
    asset_bundles: &[
        "project_package.interval_foundation",
        "report_archive.interval_foundation",
    ],
};

pub fn interval_formal_objects() -> &'static [IntervalFormalObject] {
    &INTERVAL_FORMAL_OBJECTS
}

pub fn interval_required_workflows() -> &'static [IntervalWorkflowContract] {
    &INTERVAL_REQUIRED_WORKFLOWS
}

pub fn interval_acceptance_gates() -> &'static [IntervalAcceptanceGate] {
    &INTERVAL_ACCEPTANCE_GATES
}

pub fn interval_workspace_entry() -> &'static IntervalWorkspaceEntry {
    &INTERVAL_WORKSPACE_ENTRY
}

#[cfg(test)]
mod topic03_interval_tests {
    use super::*;

    #[test]
    fn interval_newton_step_contracts_sqrt2_range() {
        let base = Interval::from_bounds(1.0, 2.0);
        let contracted = interval_newton_step(
            |x| x.sqr() - Interval::from_f64(2.0),
            |x| x.mul_f64(2.0),
            base,
        );
        assert!(contracted.width() < base.width());
        assert!(contracted.contains(2.0_f64.sqrt()));
    }

    #[test]
    fn interval_add() {
        let a = Interval::from_bounds(1.0, 2.0);
        let b = Interval::from_bounds(3.0, 4.0);
        let c = a + b;
        assert!(c.lo <= 4.0);
        assert!(c.hi >= 6.0);
    }

    #[test]
    fn interval_sub() {
        let a = Interval::from_bounds(3.0, 5.0);
        let b = Interval::from_bounds(1.0, 2.0);
        let c = a - b;
        assert!(c.lo <= 1.0);
        assert!(c.hi >= 4.0);
    }

    #[test]
    fn interval_mul() {
        let a = Interval::from_bounds(2.0, 3.0);
        let b = Interval::from_bounds(4.0, 5.0);
        let c = a * b;
        assert!(c.lo <= 8.0);
        assert!(c.hi >= 15.0);
    }

    #[test]
    fn interval_div() {
        let a = Interval::from_bounds(6.0, 12.0);
        let b = Interval::from_bounds(2.0, 3.0);
        let c = a / b;
        assert!(c.lo <= 2.0);
        assert!(c.hi >= 6.0);
    }

    #[test]
    fn interval_div_by_zero() {
        let a = Interval::from_bounds(1.0, 2.0);
        let b = Interval::from_bounds(-1.0, 1.0);
        let c = a / b;
        assert!(c.is_entire());
    }

    #[test]
    fn interval_mul_zero_by_entire_stays_zero() {
        let c = Interval::ZERO * Interval::ENTIRE;
        assert_eq!(c.lo, 0.0);
        assert_eq!(c.hi, 0.0);
        assert!(!c.lo.is_nan());
        assert!(!c.hi.is_nan());
    }

    #[test]
    fn interval_div_unbounded_by_unbounded_avoids_nan() {
        let a = Interval::from_bounds(1.0, f64::INFINITY);
        let b = Interval::from_bounds(1.0, f64::INFINITY);
        let c = a / b;
        assert_eq!(c.lo, 0.0);
        assert!(c.hi.is_infinite() && c.hi.is_sign_positive());
        assert!(!c.lo.is_nan());
        assert!(!c.hi.is_nan());
    }

    #[test]
    fn interval_recip_unbounded_positive_does_not_cross_zero() {
        let r = Interval::from_bounds(1.0, f64::INFINITY).recip();
        assert_eq!(r.lo, 0.0);
        assert!(r.hi >= 1.0);
    }

    #[test]
    fn interval_sqrt_and_sqr() {
        let a = Interval::from_bounds(4.0, 9.0);
        let s = a.sqrt();
        assert!(s.lo <= 2.0);
        assert!(s.hi >= 3.0);
        let b = Interval::from_bounds(-2.0, 3.0).sqr();
        assert_eq!(b.lo, 0.0);
        assert!(b.hi >= 9.0);
    }

    #[test]
    fn interval_intersect_hull_and_midrad() {
        let a = Interval::from_bounds(1.0, 5.0);
        let b = Interval::from_bounds(3.0, 7.0);
        let c = a.intersect(b);
        assert!(c.lo <= 3.0);
        assert!(c.hi >= 5.0);
        let d = Interval::from_bounds(1.0, 3.0).hull(Interval::from_bounds(5.0, 7.0));
        assert!(d.lo <= 1.0);
        assert!(d.hi >= 7.0);
        let e = Interval::from_midrad(5.0, 1.0);
        assert!(e.lo <= 4.0);
        assert!(e.hi >= 6.0);
    }

    #[test]
    fn assertion_and_contraction_basics() {
        let iv = Interval::from_bounds(1.0, 3.0);
        assert!(Assertion::contains(iv, 2.0, "test").passed);
        assert!(Assertion::positive(Interval::from_bounds(0.1, 2.0), "pos").passed);
        assert!(!Assertion::positive(Interval::from_bounds(-1.0, 2.0), "not pos").passed);

        let mut log = ContractionLog::new();
        let before = Interval::from_bounds(0.0, 10.0);
        let after = Interval::from_bounds(2.0, 5.0);
        log.record(before, after, "bisection", 1);
        assert_eq!(log.items.len(), 1);
        assert!(log.items[0].contraction_ratio < 1.0);

        let ev = BoundEvidence::new(iv, "test");
        assert!((ev.width - 2.0).abs() < 1e-10);
        assert!((ev.midpoint - 2.0).abs() < 1e-10);
    }

    #[test]
    fn interval_formal_object_catalog() {
        let objects = interval_formal_objects();
        assert_eq!(objects.len(), 4);
        assert!(objects.iter().any(|object| {
            object.object_id == "interval_object" && object.public_object == "hala.numeric.Interval"
        }));
        assert!(objects
            .iter()
            .all(|object| object.commitment_level == "public_mainline"));
    }

    #[test]
    fn interval_required_workflow_catalog() {
        let workflows = interval_required_workflows();
        assert_eq!(workflows.len(), 3);
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "numeric_execution_batch_dispatch"
                && workflow
                    .required_objects
                    .contains(&"range_contraction_record")
        }));
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "result_interpretation_error_review"
                && workflow
                    .required_objects
                    .contains(&"trusted_assertion_card")
        }));
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "performance_diagnostics_tuning"
                && workflow.integration_targets.contains(&"diagnostic_center")
        }));
    }

    #[test]
    fn interval_acceptance_gate_catalog() {
        let gates = interval_acceptance_gates();
        assert_eq!(gates.len(), 3);
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "interval_memory_envelope_gate" && gate.dimension == "memory_envelope"
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "interval_diagnostics_gate"
                && gate.metric_name == "assertion_passed_relative_width_contains_sqrt2"
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "interval_document_usability_gate"
                && gate.threshold_text.contains("asset_count=6")
        }));
    }

    #[test]
    fn interval_workspace_entry_contract() {
        let entry = interval_workspace_entry();
        assert_eq!(
            entry.entry_id,
            "workspace_entry.numeric_interval_foundation"
        );
        assert!(entry.asset_path.ends_with("interval_workspace_entry.json"));
        assert!(entry
            .result_object_pack_asset
            .ends_with("interval_result_object_pack.json"));
        assert!(entry
            .project_package_asset
            .ends_with("interval_project_engineering_package.json"));
        assert!(entry
            .template_bundle_asset
            .ends_with("interval_workflow_templates.json"));
        assert!(entry
            .contract_asset
            .ends_with("interval_foundation_contract.json"));
        assert!(entry
            .report_archive_asset
            .ends_with("interval_report_archive.json"));
        assert!(entry
            .acceptance_report_asset
            .ends_with("interval_foundation_freeze_regression.json"));
        assert!(entry
            .asset_bundles
            .contains(&"report_archive.interval_foundation"));
    }

    #[test]
    fn interval_writeback_entrypoint_exposes_all_foundation_assets() {
        let writeback = interval_write_foundation_assets();
        assert_eq!(writeback.process_id, "interval_foundation_asset_writeback");
        assert_eq!(
            writeback.entrypoint,
            "hala.numeric.interval_write_foundation_assets"
        );
        assert_eq!(writeback.assets.len(), 9);
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/packages/interval_project_engineering_package.json"
                && asset
                    .contents
                    .contains("\"package_id\": \"project_package.interval_foundation\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/reports/interval_report_archive.json"
                && asset
                    .contents
                    .contains("\"archive_id\": \"report_archive.interval_foundation\"")
        }));
    }

    #[test]
    fn interval_archive_exports() {
        let interval_archive = Interval::from_bounds(1.0, 2.0).to_archive();
        assert_eq!(interval_archive.object_id, "interval_object");
        assert_eq!(interval_archive.class_tag, "proper");
        assert!(interval_archive.data_route.starts_with("hala://data/"));

        let evidence_archive =
            BoundEvidence::new(Interval::from_bounds(1.0, 3.0), "sqrt2_enclosure").to_archive();
        assert_eq!(evidence_archive.object_id, "bounding_error_evidence");
        assert_eq!(evidence_archive.source, "sqrt2_enclosure");
        assert!(evidence_archive.relative_width > 0.0);

        let record_archive = ContractionRecord {
            before: Interval::from_bounds(1.0, 2.0),
            after: Interval::from_bounds(1.3, 1.5),
            contraction_ratio: 0.2,
            method: "newton".to_string(),
            iteration: 2,
        }
        .to_archive();
        assert_eq!(record_archive.object_id, "range_contraction_record");
        assert_eq!(record_archive.method, "newton");

        let assertion_archive =
            Assertion::bounded(Interval::from_bounds(1.4, 1.42), 0.1, "tight enough").to_archive();
        assert_eq!(assertion_archive.object_id, "trusted_assertion_card");
        assert_eq!(assertion_archive.assertion_type, "bounded");
        assert!(assertion_archive.passed);
    }

    #[test]
    fn embedded_assets_reference_foundation_packet() {
        assert!(interval_foundation_freeze_json()
            .contains("\"packet\": \"P1-INTERVAL-FOUNDATION-001\""));
        assert!(interval_foundation_contract_json()
            .contains("\"document_id\": \"interval_foundation_contract\""));
        assert!(interval_result_object_pack_json()
            .contains("\"pack_id\": \"interval_result_object_pack\""));
        assert!(interval_project_engineering_package_json()
            .contains("\"package_id\": \"project_package.interval_foundation\""));
    }

    #[test]
    fn embedded_assets_reference_workspace_and_acceptance_routes() {
        assert!(interval_workspace_entry_json()
            .contains("\"entry_id\": \"workspace_entry.numeric_interval_foundation\""));
        assert!(interval_workspace_entry_json().contains(
            "\"trusted_assertion_card\": \"hala://report/numeric/interval/trusted_assertion_card\""
        ));
        assert!(interval_report_archive_json()
            .contains("\"archive_id\": \"report_archive.interval_foundation\""));
        assert!(interval_acceptance_report_json()
            .contains("\"gate_id\": \"interval_diagnostics_gate\""));
    }

    #[test]
    fn embedded_assets_reference_samples_and_bundles() {
        assert!(interval_public_samples_json()
            .contains("\"sample_bundle\": \"interval_public_samples\""));
        assert!(interval_public_samples_json()
            .contains("\"sample_id\": \"interactive_interval_tuning\""));
        assert!(interval_template_bundle_json()
            .contains("\"template_bundle\": \"interval_workflow_templates\""));
        assert!(interval_acceptance_report_json()
            .contains("\"code\": \"HALA_INTERVAL_FOUNDATION_FROZEN\""));
    }
}
