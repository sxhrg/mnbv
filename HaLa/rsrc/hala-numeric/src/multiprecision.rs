//! 高精度计算与多精度工作流
//! 专题03: DoubleDouble算术、精度晋升策略、可信结果归档

use hala_runtime::{
    execute_task, CancellationToken, DeviceRuntimeStats, DiagnosticSnapshot, ErrorCode,
    FragmentationStats, RuntimeError, RuntimeResult, TaskOutcome, WarningEntry, WarningLevel,
    WarningSetSnapshot,
};
use std::cmp::Ordering;
use std::fmt;
use std::ops::{Add, Div, Mul, Neg, Sub};

// ── 内部辅助函数 ──

#[inline]
fn two_sum(a: f64, b: f64) -> (f64, f64) {
    let s = a + b;
    let v = s - a;
    let e = (a - (s - v)) + (b - v);
    (s, e)
}

#[inline]
fn quick_two_sum(a: f64, b: f64) -> (f64, f64) {
    let s = a + b;
    let e = b - (s - a);
    (s, e)
}

#[inline]
fn split(a: f64) -> (f64, f64) {
    let t = 134217729.0 * a; // (2^27 + 1) * a
    let hi = t - (t - a);
    let lo = a - hi;
    (hi, lo)
}

#[inline]
fn two_prod(a: f64, b: f64) -> (f64, f64) {
    let p = a * b;
    let (ahi, alo) = split(a);
    let (bhi, blo) = split(b);
    let e = ((ahi * bhi - p) + ahi * blo + alo * bhi) + alo * blo;
    (p, e)
}

// ── DoubleDouble ──

/// 双精度浮点数，约31位十进制精度（Knuth/Dekker算法）
#[derive(Debug, Clone, Copy)]
pub struct DoubleDouble {
    pub hi: f64,
    pub lo: f64,
}

impl DoubleDouble {
    pub fn from_f64(x: f64) -> Self {
        DoubleDouble { hi: x, lo: 0.0 }
    }
    pub fn from_parts(hi: f64, lo: f64) -> Self {
        Self::renormalize(hi, lo)
    }
    pub fn to_f64(self) -> f64 {
        self.hi + self.lo
    }

    #[inline]
    fn renormalize(hi: f64, lo: f64) -> Self {
        let (hi, lo) = two_sum(hi, lo);
        DoubleDouble { hi, lo }
    }

    pub fn add(self, other: Self) -> Self {
        let (s1, s2) = two_sum(self.hi, other.hi);
        let (t1, t2) = two_sum(self.lo, other.lo);
        let (s1, s2) = quick_two_sum(s1, s2 + t1);
        Self::renormalize(s1, s2 + t2)
    }

    pub fn sub(self, other: Self) -> Self {
        self.add(other.neg())
    }

    pub fn mul(self, other: Self) -> Self {
        let (p1, p2) = two_prod(self.hi, other.hi);
        let tail = p2 + self.hi * other.lo + self.lo * other.hi + self.lo * other.lo;
        Self::renormalize(p1, tail)
    }

    pub fn div(self, other: Self) -> Self {
        let q1 = self.hi / other.hi;
        let mut rem = self - other.mul_f64(q1);
        let q2 = rem.to_f64() / other.hi;
        rem = rem - other.mul_f64(q2);
        let q3 = rem.to_f64() / other.hi;
        Self::renormalize(q1, q2 + q3)
    }

    /// Newton迭代求平方根（两步）
    pub fn sqrt(self) -> Self {
        if self.hi < 0.0 || (self.hi == 0.0 && self.lo < 0.0) {
            return DoubleDouble {
                hi: f64::NAN,
                lo: 0.0,
            };
        }
        if self.is_zero() {
            return DD_ZERO;
        }

        let mut root = DoubleDouble::from_f64(self.hi.sqrt());
        for _ in 0..2 {
            let correction = (self - root * root).div_f64(2.0 * root.to_f64());
            root = root + correction;
        }
        root
    }

    pub fn abs(self) -> Self {
        if self.hi < 0.0 || (self.hi == 0.0 && self.lo < 0.0) {
            self.neg()
        } else {
            self
        }
    }
    pub fn neg(self) -> Self {
        DoubleDouble {
            hi: -self.hi,
            lo: -self.lo,
        }
    }
    pub fn is_zero(self) -> bool {
        self.hi == 0.0 && self.lo == 0.0
    }

    pub fn cmp(self, other: Self) -> Ordering {
        match self.hi.partial_cmp(&other.hi) {
            Some(Ordering::Equal) => self.lo.partial_cmp(&other.lo).unwrap_or(Ordering::Equal),
            Some(o) => o,
            None => Ordering::Equal,
        }
    }

    pub fn add_f64(self, b: f64) -> Self {
        self.add(DoubleDouble::from_f64(b))
    }

    pub fn mul_f64(self, b: f64) -> Self {
        let (p1, p2) = two_prod(self.hi, b);
        Self::renormalize(p1, p2 + self.lo * b)
    }

    pub fn div_f64(self, b: f64) -> Self {
        let q1 = self.hi / b;
        let mut rem = self - DoubleDouble::from_f64(q1).mul_f64(b);
        let q2 = rem.to_f64() / b;
        rem = rem - DoubleDouble::from_f64(q2).mul_f64(b);
        let q3 = rem.to_f64() / b;
        Self::renormalize(q1, q2 + q3)
    }

    pub fn exp(self) -> Self {
        if self.hi > 709.0 {
            return DoubleDouble {
                hi: f64::INFINITY,
                lo: 0.0,
            };
        }
        if self.hi < -745.0 {
            return DD_ZERO;
        }
        if self.is_zero() {
            return DD_ONE;
        }

        let k = (self.hi / DD_LN2.hi + if self.hi >= 0.0 { 0.5 } else { -0.5 }) as i32;
        let mut r = self - DD_LN2.mul_f64(k as f64);

        let m = 10;
        for _ in 0..m {
            r = r.mul_f64(0.5);
        }

        let mut sum = DD_ONE;
        let mut term = DD_ONE;
        for i in 1..=25 {
            term = (term * r).div_f64(i as f64);
            sum = sum + term;
            if term.hi.abs() < 1e-32 {
                break;
            }
        }

        for _ in 0..m {
            sum = sum * sum;
        }

        if k > 0 {
            for _ in 0..k {
                sum = sum + sum;
            }
        } else if k < 0 {
            for _ in 0..(-k) {
                sum = sum.mul_f64(0.5);
            }
        }

        sum
    }

    pub fn log(self) -> Self {
        if self.hi <= 0.0 {
            return DoubleDouble {
                hi: if self.hi == 0.0 {
                    f64::NEG_INFINITY
                } else {
                    f64::NAN
                },
                lo: 0.0,
            };
        }

        let bits = self.hi.to_bits();
        let exponent = (((bits >> 52) & 0x7ff) as i32) - 1023;
        let mantissa = f64::from_bits((bits & 0x000f_ffff_ffff_ffff) | 0x3ff0_0000_0000_0000);

        let t = mantissa - 1.0;
        let mut ln_m = 0.0;
        let mut term = t;
        for i in 1..=50 {
            ln_m += term / i as f64;
            term *= -t;
        }

        let mut x = DoubleDouble::from_f64(ln_m + exponent as f64 * DD_LN2.hi);
        for _ in 0..3 {
            let corr = self * (-x).exp() - DD_ONE;
            x = x + corr;
        }
        x
    }

    pub fn sin(self) -> Self {
        let pi2 = DD_PI + DD_PI;
        let k = (self.hi / pi2.hi + if self.hi >= 0.0 { 0.5 } else { -0.5 }) as i32;
        let x = if k != 0 {
            self - pi2.mul_f64(k as f64)
        } else {
            self
        };
        let x2 = x * x;
        let mut sum = x;
        let mut term = x;
        for i in 1..=20 {
            term = (term * x2).div_f64(-((2 * i) * (2 * i + 1)) as f64);
            sum = sum + term;
            if term.hi.abs() < 1e-32 {
                break;
            }
        }
        sum
    }

    pub fn cos(self) -> Self {
        let pi2 = DD_PI + DD_PI;
        let k = (self.hi / pi2.hi + if self.hi >= 0.0 { 0.5 } else { -0.5 }) as i32;
        let x = if k != 0 {
            self - pi2.mul_f64(k as f64)
        } else {
            self
        };
        let x2 = x * x;
        let mut sum = DD_ONE;
        let mut term = DD_ONE;
        for i in 1..=20 {
            term = (term * x2).div_f64(-((2 * i - 1) * (2 * i)) as f64);
            sum = sum + term;
            if term.hi.abs() < 1e-32 {
                break;
            }
        }
        sum
    }

    pub fn pow(self, other: Self) -> Self {
        if other.is_zero() {
            return DD_ONE;
        }
        if self.is_zero() {
            return DD_ZERO;
        }
        (other * self.log()).exp()
    }

    pub fn atan(self) -> Self {
        let mut reductions = 0;
        let mut x = self;
        let neg = x.hi < 0.0 || (x.hi == 0.0 && x.lo < 0.0);
        if neg {
            x = -x;
        }

        while x.hi > 0.5 {
            let s = (DD_ONE + x * x).sqrt();
            x = x / (DD_ONE + s);
            reductions += 1;
            if reductions > 20 {
                break;
            }
        }

        let x2 = x * x;
        let neg_x2 = -x2;
        let mut sum = x;
        let mut term = x;
        for k in 1..=30 {
            term = term * neg_x2;
            let contribution = term.div_f64((2 * k + 1) as f64);
            sum = sum + contribution;
            if contribution.hi.abs() < 1e-32 {
                break;
            }
        }

        for _ in 0..reductions {
            sum = sum + sum;
        }

        if neg {
            -sum
        } else {
            sum
        }
    }

    pub fn atan2(self, x: Self) -> Self {
        let half_pi = DD_PI.mul_f64(0.5);
        if x.is_zero() {
            if self.hi > 0.0 {
                return half_pi;
            }
            if self.hi < 0.0 {
                return -half_pi;
            }
            return DD_ZERO;
        }

        let base = (self / x).atan();
        if x.hi > 0.0 {
            return base;
        }
        if self.hi >= 0.0 {
            return base + DD_PI;
        }
        base - DD_PI
    }

    pub fn tan(self) -> Self {
        self.sin() / self.cos()
    }

    pub fn sinh(self) -> Self {
        let ea = self.exp();
        let ema = (-self).exp();
        (ea - ema).mul_f64(0.5)
    }

    pub fn cosh(self) -> Self {
        let ea = self.exp();
        let ema = (-self).exp();
        (ea + ema).mul_f64(0.5)
    }

    pub fn tanh(self) -> Self {
        let ea = self.exp();
        let ema = (-self).exp();
        (ea - ema) / (ea + ema)
    }

    pub fn asin(self) -> Self {
        let denom = (DD_ONE - self * self).sqrt();
        if denom.is_zero() {
            let half_pi = DD_PI.mul_f64(0.5);
            return if self.hi >= 0.0 { half_pi } else { -half_pi };
        }
        (self / denom).atan()
    }

    pub fn acos(self) -> Self {
        DD_PI.mul_f64(0.5) - self.asin()
    }

    pub fn gamma(self) -> Self {
        if self.hi < 0.5 {
            let sin_pi_x = (DD_PI * self).sin();
            return DD_PI / (sin_pi_x * (DD_ONE - self).gamma());
        }

        let x = self - DD_ONE;
        let t = x.add_f64(7.5);
        let mut sum = DoubleDouble::from_f64(LANCZOS_COEFFS[0]);
        for (i, coefficient) in LANCZOS_COEFFS.iter().enumerate().skip(1) {
            sum = sum + DoubleDouble::from_f64(*coefficient) / x.add_f64(i as f64);
        }

        let sqrt_2pi = DoubleDouble::from_f64(2.5066282746310002);
        let x_half = x.add_f64(0.5);
        sqrt_2pi * (x_half * t.log()).exp() * (-t).exp() * sum
    }

    pub fn lgamma(self) -> Self {
        self.gamma().abs().log()
    }

    pub fn erf(self) -> Self {
        if self.hi > 6.0 {
            return DD_ONE;
        }
        if self.hi < -6.0 {
            return -DD_ONE;
        }

        let x2 = self * self;
        let neg_x2 = -x2;
        let mut sum = self;
        let mut term = self;
        for n in 1..=40 {
            term = (term * neg_x2).div_f64(n as f64);
            let contribution = term.div_f64((2 * n + 1) as f64);
            sum = sum + contribution;
            if contribution.hi.abs() < 1e-32 {
                break;
            }
        }

        DoubleDouble::from_f64(1.1283791670955126) * sum
    }
}

impl Add for DoubleDouble {
    type Output = Self;
    fn add(self, rhs: Self) -> Self {
        DoubleDouble::add(self, rhs)
    }
}
impl Sub for DoubleDouble {
    type Output = Self;
    fn sub(self, rhs: Self) -> Self {
        DoubleDouble::sub(self, rhs)
    }
}
impl Mul for DoubleDouble {
    type Output = Self;
    fn mul(self, rhs: Self) -> Self {
        DoubleDouble::mul(self, rhs)
    }
}
impl Div for DoubleDouble {
    type Output = Self;
    fn div(self, rhs: Self) -> Self {
        DoubleDouble::div(self, rhs)
    }
}
impl Neg for DoubleDouble {
    type Output = Self;
    fn neg(self) -> Self {
        DoubleDouble::neg(self)
    }
}

impl PartialEq for DoubleDouble {
    fn eq(&self, other: &Self) -> bool {
        self.hi == other.hi && self.lo == other.lo
    }
}
impl PartialOrd for DoubleDouble {
    fn partial_cmp(&self, other: &Self) -> Option<Ordering> {
        Some(self.cmp(*other))
    }
}

impl fmt::Display for DoubleDouble {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let val = self.hi + self.lo;
        if let Some(p) = f.precision() {
            write!(f, "{:.prec$e}", val, prec = p)
        } else {
            write!(f, "{:.20e} (hi={:.17e}, lo={:.17e})", val, self.hi, self.lo)
        }
    }
}

// ── 常量 ──

pub const DD_ZERO: DoubleDouble = DoubleDouble { hi: 0.0, lo: 0.0 };
pub const DD_ONE: DoubleDouble = DoubleDouble { hi: 1.0, lo: 0.0 };
pub const DD_PI: DoubleDouble = DoubleDouble {
    hi: 3.141592653589793,
    lo: 1.2246467991473532e-16,
};
pub const DD_E: DoubleDouble = DoubleDouble {
    hi: 2.718281828459045,
    lo: 1.4456468917292502e-16,
};
pub const DD_LN2: DoubleDouble = DoubleDouble {
    hi: 0.6931471805599453,
    lo: 2.3190468138462996e-17,
};
const LANCZOS_COEFFS: [f64; 9] = [
    0.99999999999980993,
    676.5203681218851,
    -1259.1392167224028,
    771.32342877765313,
    -176.61502916214059,
    12.507343278686905,
    -0.13857109526572012,
    9.9843695780195716e-6,
    1.5056327351493116e-7,
];

// ── Precision ──

#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub enum Precision {
    F64,
    DD,
    QD,
    Arbitrary,
}

impl fmt::Display for Precision {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Precision::F64 => write!(f, "F64(~15位)"),
            Precision::DD => write!(f, "DD(~31位)"),
            Precision::QD => write!(f, "QD(~62位)"),
            Precision::Arbitrary => write!(f, "Arbitrary"),
        }
    }
}

// ── SwitchEvent / SwitchTrace ──

pub struct SwitchEvent {
    pub from: Precision,
    pub to: Precision,
    pub reason: String,
}

pub struct SwitchTrace {
    pub events: Vec<SwitchEvent>,
    pub current: Precision,
}

impl SwitchTrace {
    pub fn new(prec: Precision) -> Self {
        SwitchTrace {
            events: Vec::new(),
            current: prec,
        }
    }
    pub fn record(&mut self, from: Precision, to: Precision, reason: impl Into<String>) {
        self.events.push(SwitchEvent {
            from,
            to,
            reason: reason.into(),
        });
        self.current = to;
    }
}

// ── PromotePolicy / PromoteCard ──

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PromotePolicy {
    Never,
    OnLoss,
    OnIllConditioned,
    Always,
}

pub struct PromoteCard {
    pub policy: PromotePolicy,
    pub max_prec: Precision,
    pub loss_threshold: f64,
    pub condition_threshold: f64,
    pub promotions: u32,
    pub demotions: u32,
}

impl PromoteCard {
    pub fn new(policy: PromotePolicy, max_prec: Precision) -> Self {
        PromoteCard {
            policy,
            max_prec,
            loss_threshold: 4.0,
            condition_threshold: 1e8,
            promotions: 0,
            demotions: 0,
        }
    }

    pub fn check(&mut self, current: Precision, digits_lost: f64, condition: f64) -> Precision {
        let should_promote = match self.policy {
            PromotePolicy::Never => false,
            PromotePolicy::Always => true,
            PromotePolicy::OnLoss => digits_lost > self.loss_threshold,
            PromotePolicy::OnIllConditioned => {
                condition > self.condition_threshold || digits_lost > self.loss_threshold
            }
        };
        if should_promote {
            let next = self.next_prec(current).min(self.max_prec);
            if next > current {
                self.promotions += 1;
                return next;
            }
        }
        current
    }

    fn next_prec(&self, p: Precision) -> Precision {
        match p {
            Precision::F64 => Precision::DD,
            Precision::DD => Precision::QD,
            Precision::QD => Precision::Arbitrary,
            Precision::Arbitrary => Precision::Arbitrary,
        }
    }

    pub fn demote(&mut self, current: Precision) -> Precision {
        let prev = match current {
            Precision::Arbitrary => Precision::QD,
            Precision::QD => Precision::DD,
            Precision::DD => Precision::F64,
            Precision::F64 => Precision::F64,
        };
        if prev < current {
            self.demotions += 1;
        }
        prev
    }
}

// ── TrustedResult ──

pub struct TrustedResult {
    pub value_f64: f64,
    pub value_dd: DoubleDouble,
    pub computed_at: Precision,
    pub estimated_error: f64,
    pub reliable_digits: i32,
    pub verified: bool,
}

impl TrustedResult {
    pub fn from_f64(val: f64, err: f64) -> Self {
        let digits = if err == 0.0 || val == 0.0 {
            15
        } else {
            let rel = (err / val.abs()).abs();
            if rel > 0.0 {
                (-rel.log10()).floor() as i32
            } else {
                15
            }
        };
        TrustedResult {
            value_f64: val,
            value_dd: DoubleDouble::from_f64(val),
            computed_at: Precision::F64,
            estimated_error: err,
            reliable_digits: digits.max(0).min(15),
            verified: false,
        }
    }

    pub fn from_dd(val: DoubleDouble, err: f64) -> Self {
        let fv = val.to_f64();
        let digits = if err == 0.0 || fv == 0.0 {
            31
        } else {
            let rel = (err / fv.abs()).abs();
            if rel > 0.0 {
                (-rel.log10()).floor() as i32
            } else {
                31
            }
        };
        TrustedResult {
            value_f64: fv,
            value_dd: val,
            computed_at: Precision::DD,
            estimated_error: err,
            reliable_digits: digits.max(0).min(31),
            verified: false,
        }
    }

    pub fn verify(&mut self, higher_prec_val: DoubleDouble) {
        let diff = (self.value_dd - higher_prec_val).abs().to_f64().abs();
        let ref_val = higher_prec_val.to_f64().abs();
        if ref_val > 0.0 {
            let rel_err = diff / ref_val;
            self.estimated_error = diff;
            self.reliable_digits = if rel_err > 0.0 {
                (-rel_err.log10()).floor() as i32
            } else {
                31
            };
            self.reliable_digits = self.reliable_digits.max(0);
        }
        self.verified = diff <= ref_val * 1e-10 + f64::EPSILON;
    }
}

// ── Session ──

pub struct Session {
    pub active_prec: Precision,
    pub promote: PromoteCard,
    pub trace: SwitchTrace,
    pub operation_count: u32,
}

impl Session {
    pub fn new(prec: Precision, policy: PromotePolicy) -> Self {
        Session {
            active_prec: prec,
            promote: PromoteCard::new(policy, Precision::Arbitrary),
            trace: SwitchTrace::new(prec),
            operation_count: 0,
        }
    }

    pub fn promote(&mut self, reason: impl Into<String>) -> Precision {
        let next = self
            .promote
            .next_prec(self.active_prec)
            .min(self.promote.max_prec);
        if next > self.active_prec {
            let from = self.active_prec;
            self.trace.record(from, next, reason);
            self.active_prec = next;
            self.promote.promotions += 1;
            self.operation_count += 1;
        }
        self.active_prec
    }

    pub fn demote(&mut self, reason: impl Into<String>) -> Precision {
        let prev = self.promote.demote(self.active_prec);
        if prev < self.active_prec {
            let from = self.active_prec;
            self.trace.record(from, prev, reason);
            self.active_prec = prev;
            self.operation_count += 1;
        }
        self.active_prec
    }
}

pub const MULTIPRECISION_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/multiprecision_foundation_freeze.json");
pub const MULTIPRECISION_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/multiprecision_foundation_contract.json");
pub const MULTIPRECISION_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/multiprecision_result_object_pack.json");
pub const MULTIPRECISION_PROJECT_ENGINEERING_PACKAGE_JSON: &str =
    include_str!("../packages/multiprecision_project_engineering_package.json");
pub const MULTIPRECISION_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/multiprecision_workflow_templates.json");
pub const MULTIPRECISION_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../public_samples/multiprecision_public_samples.json");
pub const MULTIPRECISION_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/multiprecision_workspace_entry.json");
pub const MULTIPRECISION_REPORT_ARCHIVE_JSON: &str =
    include_str!("../reports/multiprecision_report_archive.json");
pub const MULTIPRECISION_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance_reports/multiprecision_foundation_freeze_regression.json");

pub fn multiprecision_foundation_freeze_json() -> &'static str {
    MULTIPRECISION_FOUNDATION_FREEZE_JSON
}

pub fn multiprecision_foundation_contract_json() -> &'static str {
    MULTIPRECISION_FOUNDATION_CONTRACT_JSON
}

pub fn multiprecision_result_object_pack_json() -> &'static str {
    MULTIPRECISION_RESULT_OBJECT_PACK_JSON
}

pub fn multiprecision_project_engineering_package_json() -> &'static str {
    MULTIPRECISION_PROJECT_ENGINEERING_PACKAGE_JSON
}

pub fn multiprecision_template_bundle_json() -> &'static str {
    MULTIPRECISION_TEMPLATE_BUNDLE_JSON
}

pub fn multiprecision_public_samples_json() -> &'static str {
    MULTIPRECISION_PUBLIC_SAMPLES_JSON
}

pub fn multiprecision_workspace_entry_json() -> &'static str {
    MULTIPRECISION_WORKSPACE_ENTRY_JSON
}

pub fn multiprecision_report_archive_json() -> &'static str {
    MULTIPRECISION_REPORT_ARCHIVE_JSON
}

pub fn multiprecision_acceptance_report_json() -> &'static str {
    MULTIPRECISION_ACCEPTANCE_REPORT_JSON
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MultiprecisionFoundationAssetDocument {
    pub path: &'static str,
    pub contents: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MultiprecisionFoundationAssetWriteback {
    pub process_id: &'static str,
    pub entrypoint: &'static str,
    pub assets: &'static [MultiprecisionFoundationAssetDocument],
}

pub const MULTIPRECISION_FOUNDATION_WRITEBACK_ASSETS: [MultiprecisionFoundationAssetDocument; 9] = [
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/assets/multiprecision_foundation_freeze.json",
        contents: MULTIPRECISION_FOUNDATION_FREEZE_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/documentation/multiprecision_foundation_contract.json",
        contents: MULTIPRECISION_FOUNDATION_CONTRACT_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/packages/multiprecision_result_object_pack.json",
        contents: MULTIPRECISION_RESULT_OBJECT_PACK_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json",
        contents: MULTIPRECISION_PROJECT_ENGINEERING_PACKAGE_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/templates/multiprecision_workflow_templates.json",
        contents: MULTIPRECISION_TEMPLATE_BUNDLE_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/public_samples/multiprecision_public_samples.json",
        contents: MULTIPRECISION_PUBLIC_SAMPLES_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/workspace_entry/multiprecision_workspace_entry.json",
        contents: MULTIPRECISION_WORKSPACE_ENTRY_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path: "rsrc/hala-numeric/reports/multiprecision_report_archive.json",
        contents: MULTIPRECISION_REPORT_ARCHIVE_JSON,
    },
    MultiprecisionFoundationAssetDocument {
        path:
            "rsrc/hala-numeric/acceptance_reports/multiprecision_foundation_freeze_regression.json",
        contents: MULTIPRECISION_ACCEPTANCE_REPORT_JSON,
    },
];

pub const MULTIPRECISION_FOUNDATION_ASSET_WRITEBACK: MultiprecisionFoundationAssetWriteback =
    MultiprecisionFoundationAssetWriteback {
        process_id: "multiprecision_foundation_asset_writeback",
        entrypoint: "hala.numeric.multiprecision_write_foundation_assets",
        assets: &MULTIPRECISION_FOUNDATION_WRITEBACK_ASSETS,
    };

pub fn multiprecision_write_foundation_assets() -> &'static MultiprecisionFoundationAssetWriteback {
    &MULTIPRECISION_FOUNDATION_ASSET_WRITEBACK
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MultiprecisionFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub object_kind: &'static str,
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MultiprecisionWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub promoted_assets: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MultiprecisionAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_name: &'static str,
    pub comparator: &'static str,
    pub threshold_text: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MultiprecisionWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub project_package_asset: &'static str,
    pub result_object_pack_asset: &'static str,
    pub report_archive_asset: &'static str,
    pub integration_targets: &'static [&'static str],
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct MultiprecisionSessionSummary {
    pub object_id: &'static str,
    pub active_precision: Precision,
    pub policy: PromotePolicy,
    pub operation_count: u32,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PrecisionSwitchTransition {
    pub from: Precision,
    pub to: Precision,
    pub reason: String,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PrecisionSwitchTraceArchive {
    pub object_id: &'static str,
    pub current_precision: Precision,
    pub transitions: Vec<PrecisionSwitchTransition>,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PromotionStrategyCardRecord {
    pub object_id: &'static str,
    pub policy: PromotePolicy,
    pub max_precision: Precision,
    pub loss_threshold: u32,
    pub condition_threshold: u64,
    pub promotions: u32,
    pub demotions: u32,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct TrustedResultArchive {
    pub object_id: &'static str,
    pub value_f64: f64,
    pub computed_at: Precision,
    pub estimated_error: f64,
    pub reliable_digits: i32,
    pub verified: bool,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct MultiprecisionDispatchRequest {
    pub label: String,
    pub computed_value: DoubleDouble,
    pub estimated_error: f64,
    pub digits_lost: f64,
    pub condition_number: f64,
    pub policy: PromotePolicy,
    pub max_precision: Precision,
    pub verify_against: Option<DoubleDouble>,
    pub return_to_base: bool,
}

impl MultiprecisionDispatchRequest {
    pub fn new(
        label: impl Into<String>,
        computed_value: DoubleDouble,
        estimated_error: f64,
        digits_lost: f64,
        condition_number: f64,
        policy: PromotePolicy,
        max_precision: Precision,
    ) -> Self {
        Self {
            label: label.into(),
            computed_value,
            estimated_error,
            digits_lost,
            condition_number,
            policy,
            max_precision,
            verify_against: None,
            return_to_base: false,
        }
    }

    pub fn with_verification_reference(mut self, reference: DoubleDouble) -> Self {
        self.verify_against = Some(reference);
        self
    }

    pub fn with_return_to_base(mut self, return_to_base: bool) -> Self {
        self.return_to_base = return_to_base;
        self
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct MultiprecisionDispatchRecord {
    pub label: String,
    pub highest_precision: Precision,
    pub session_summary: MultiprecisionSessionSummary,
    pub switch_trace_archive: PrecisionSwitchTraceArchive,
    pub promotion_strategy_record: PromotionStrategyCardRecord,
    pub trusted_result_archive: TrustedResultArchive,
}

#[derive(Debug, Clone, PartialEq)]
pub struct MultiprecisionBatchDispatchReport {
    pub request_count: usize,
    pub promoted_session_count: usize,
    pub verified_count: usize,
    pub highest_precision_reached: Precision,
    pub total_transitions: usize,
    pub records: Vec<MultiprecisionDispatchRecord>,
}

pub const MULTIPRECISION_FORMAL_OBJECTS: [MultiprecisionFormalObject; 4] = [
    MultiprecisionFormalObject {
        object_id: "multiprecision_session_summary",
        display_name: "高精度会话说明",
        asset_path: "project_space/multiprecision_session_summary",
        object_kind: "session_summary",
        commitment_level: "public_mainline",
    },
    MultiprecisionFormalObject {
        object_id: "precision_switch_trace_archive",
        display_name: "多精度切换轨迹",
        asset_path: "data_catalog/precision_switch_trace_archive",
        object_kind: "trace_archive",
        commitment_level: "public_mainline",
    },
    MultiprecisionFormalObject {
        object_id: "promotion_strategy_card_record",
        display_name: "精度晋升策略卡",
        asset_path: "project_space/promotion_strategy_card_record",
        object_kind: "promotion_card",
        commitment_level: "public_mainline",
    },
    MultiprecisionFormalObject {
        object_id: "trusted_result_archive",
        display_name: "可信结果归档",
        asset_path: "report_system/trusted_result_archive",
        object_kind: "trusted_archive",
        commitment_level: "public_mainline",
    },
];

pub const MULTIPRECISION_REQUIRED_WORKFLOWS: [MultiprecisionWorkflowContract; 3] = [
    MultiprecisionWorkflowContract {
        workflow_id: "algorithm_error_budgeting",
        display_name: "算法选型与误差预算配置",
        required_objects: &[
            "multiprecision_session_summary",
            "promotion_strategy_card_record",
        ],
        promoted_assets: &[
            "project_package.multiprecision_foundation",
            "multiprecision_enterprise_batch_template",
        ],
    },
    MultiprecisionWorkflowContract {
        workflow_id: "numeric_execution_batch_dispatch",
        display_name: "数值执行与批量调度",
        required_objects: &[
            "multiprecision_session_summary",
            "precision_switch_trace_archive",
            "trusted_result_archive",
        ],
        promoted_assets: &[
            "project_package.multiprecision_foundation",
            "report_archive.multiprecision_foundation",
        ],
    },
    MultiprecisionWorkflowContract {
        workflow_id: "result_interpretation_error_review",
        display_name: "结果解释与误差可视化复盘",
        required_objects: &["precision_switch_trace_archive", "trusted_result_archive"],
        promoted_assets: &[
            "multiprecision_interactive_review_template",
            "report_archive.multiprecision_foundation",
        ],
    },
];

pub const MULTIPRECISION_ACCEPTANCE_GATES: [MultiprecisionAcceptanceGate; 3] = [
    MultiprecisionAcceptanceGate {
        gate_id: "dd_native_surface_gate",
        dimension: "performance_ceiling",
        metric_name: "dd_core_ready",
        comparator: "eq",
        threshold_text: "true + max_pi_abs_error<=1e-15",
    },
    MultiprecisionAcceptanceGate {
        gate_id: "session_trace_envelope_gate",
        dimension: "memory_envelope",
        metric_name: "trace_envelope_replay_ready",
        comparator: "eq",
        threshold_text: "max_trace_entries<=6 + operation_trace_ratio=1:1 + final_precision=f64",
    },
    MultiprecisionAcceptanceGate {
        gate_id: "trusted_archive_diagnostics_gate",
        dimension: "error_diagnostics",
        metric_name: "trusted_verified_trace_reasons",
        comparator: "eq",
        threshold_text: "verified=true + min_reliable_digits>=31 + required_trace_reasons present",
    },
];

pub const MULTIPRECISION_WORKSPACE_ENTRY: MultiprecisionWorkspaceEntry =
    MultiprecisionWorkspaceEntry {
        entry_id: "workspace_entry.numeric_multiprecision_foundation",
        asset_path: "rsrc/hala-numeric/workspace_entry/multiprecision_workspace_entry.json",
        project_package_asset:
            "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json",
        result_object_pack_asset:
            "rsrc/hala-numeric/packages/multiprecision_result_object_pack.json",
        report_archive_asset: "rsrc/hala-numeric/reports/multiprecision_report_archive.json",
        integration_targets: &["project_space", "data_catalog", "report_system"],
    };

pub fn multiprecision_formal_objects() -> &'static [MultiprecisionFormalObject] {
    &MULTIPRECISION_FORMAL_OBJECTS
}

pub fn multiprecision_required_workflows() -> &'static [MultiprecisionWorkflowContract] {
    &MULTIPRECISION_REQUIRED_WORKFLOWS
}

pub fn multiprecision_acceptance_gates() -> &'static [MultiprecisionAcceptanceGate] {
    &MULTIPRECISION_ACCEPTANCE_GATES
}

pub fn multiprecision_workspace_entry() -> &'static MultiprecisionWorkspaceEntry {
    &MULTIPRECISION_WORKSPACE_ENTRY
}

impl Session {
    pub fn to_session_summary(&self) -> MultiprecisionSessionSummary {
        MultiprecisionSessionSummary {
            object_id: "multiprecision_session_summary",
            active_precision: self.active_prec,
            policy: self.promote.policy,
            operation_count: self.operation_count,
            project_route: "hala://project/numeric/multiprecision/multiprecision_session_summary",
            data_route: "hala://data/numeric/multiprecision/multiprecision_session_summary",
            report_route: "hala://report/numeric/multiprecision/multiprecision_session_summary",
        }
    }

    pub fn to_switch_trace_archive(&self) -> PrecisionSwitchTraceArchive {
        PrecisionSwitchTraceArchive {
            object_id: "precision_switch_trace_archive",
            current_precision: self.trace.current,
            transitions: self
                .trace
                .events
                .iter()
                .map(|event| PrecisionSwitchTransition {
                    from: event.from,
                    to: event.to,
                    reason: event.reason.clone(),
                })
                .collect(),
            project_route: "hala://project/numeric/multiprecision/precision_switch_trace_archive",
            data_route: "hala://data/numeric/multiprecision/precision_switch_trace_archive",
            report_route: "hala://report/numeric/multiprecision/precision_switch_trace_archive",
        }
    }
}

impl PromoteCard {
    pub fn to_record(&self) -> PromotionStrategyCardRecord {
        PromotionStrategyCardRecord {
            object_id: "promotion_strategy_card_record",
            policy: self.policy,
            max_precision: self.max_prec,
            loss_threshold: self.loss_threshold as u32,
            condition_threshold: self.condition_threshold as u64,
            promotions: self.promotions,
            demotions: self.demotions,
            project_route: "hala://project/numeric/multiprecision/promotion_strategy_card_record",
            data_route: "hala://data/numeric/multiprecision/promotion_strategy_card_record",
            report_route: "hala://report/numeric/multiprecision/promotion_strategy_card_record",
        }
    }
}

impl TrustedResult {
    pub fn to_archive(&self) -> TrustedResultArchive {
        TrustedResultArchive {
            object_id: "trusted_result_archive",
            value_f64: self.value_f64,
            computed_at: self.computed_at,
            estimated_error: self.estimated_error,
            reliable_digits: self.reliable_digits,
            verified: self.verified,
            project_route: "hala://project/numeric/multiprecision/trusted_result_archive",
            data_route: "hala://data/numeric/multiprecision/trusted_result_archive",
            report_route: "hala://report/numeric/multiprecision/trusted_result_archive",
        }
    }
}

// ── 测试 ──

fn multiprecision_error(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message)
        .with_context("component", "multiprecision")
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

fn lower_precision(current: Precision) -> Precision {
    match current {
        Precision::Arbitrary => Precision::QD,
        Precision::QD => Precision::DD,
        Precision::DD => Precision::F64,
        Precision::F64 => Precision::F64,
    }
}

fn desired_dispatch_precision(
    request: &MultiprecisionDispatchRequest,
    card: &PromoteCard,
) -> Precision {
    let mut desired = Precision::F64;
    match request.policy {
        PromotePolicy::Never => {}
        PromotePolicy::Always => desired = request.max_precision,
        PromotePolicy::OnLoss => {
            if request.digits_lost > card.loss_threshold {
                desired = Precision::DD;
            }
            if request.digits_lost > card.loss_threshold * 2.0 {
                desired = Precision::QD;
            }
            if request.digits_lost > card.loss_threshold * 4.0 {
                desired = Precision::Arbitrary;
            }
        }
        PromotePolicy::OnIllConditioned => {
            if request.digits_lost > card.loss_threshold
                || request.condition_number > card.condition_threshold
            {
                desired = Precision::DD;
            }
            if request.digits_lost > card.loss_threshold * 2.0
                || request.condition_number > card.condition_threshold * 10.0
            {
                desired = Precision::QD;
            }
            if request.digits_lost > card.loss_threshold * 4.0
                || request.condition_number > card.condition_threshold * 100.0
            {
                desired = Precision::Arbitrary;
            }
        }
    }
    desired.min(request.max_precision)
}

fn promotion_reason(request: &MultiprecisionDispatchRequest, current: Precision) -> &'static str {
    if request.condition_number > 1.0e8 {
        "ill_conditioned"
    } else if request.digits_lost > 12.0 || current >= Precision::DD {
        "catastrophic"
    } else {
        "loss_of_digits"
    }
}

pub fn multiprecision_warning_snapshot(
    report: &MultiprecisionBatchDispatchReport,
    timestamp_us: i64,
) -> RuntimeResult<WarningSetSnapshot> {
    let mut entries = Vec::new();

    for record in &report.records {
        if record.highest_precision > Precision::F64 {
            entries.push(WarningEntry::new(
                WarningLevel::Low,
                "multiprecision.promotion",
                3401,
                format!(
                    "{} promoted execution to {:?} and recorded {} replay transitions",
                    record.label,
                    record.highest_precision,
                    record.switch_trace_archive.transitions.len()
                ),
                file!(),
                line!() as i32,
                timestamp_us,
            )?);
        }

        if !record.trusted_result_archive.verified {
            entries.push(WarningEntry::new(
                WarningLevel::High,
                "multiprecision.trusted_result",
                3402,
                format!(
                    "{} is not yet verified at the trusted-result boundary (digits={}, error={:e})",
                    record.label,
                    record.trusted_result_archive.reliable_digits,
                    record.trusted_result_archive.estimated_error
                ),
                file!(),
                line!() as i32,
                timestamp_us,
            )?);
        }

        if record.switch_trace_archive.transitions.len() > 6 {
            entries.push(WarningEntry::new(
                WarningLevel::Medium,
                "multiprecision.trace",
                3403,
                format!(
                    "{} exceeded the trace-envelope gate with {} transitions",
                    record.label,
                    record.switch_trace_archive.transitions.len()
                ),
                file!(),
                line!() as i32,
                timestamp_us,
            )?);
        }

        if record.highest_precision > Precision::F64
            && record.trusted_result_archive.reliable_digits < 31
        {
            entries.push(WarningEntry::new(
                WarningLevel::Medium,
                "multiprecision.diagnostics",
                3404,
                format!(
                    "{} delivered only {} reliable digits after promotion",
                    record.label, record.trusted_result_archive.reliable_digits
                ),
                file!(),
                line!() as i32,
                timestamp_us,
            )?);
        }
    }

    let total_count = entries.len() as u32;
    let min_level = min_warning_level(&entries);
    WarningSetSnapshot::new(entries, total_count, 0, min_level)
}

pub fn multiprecision_diagnostic_snapshot(
    report: &MultiprecisionBatchDispatchReport,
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
        report.total_transitions as i64,
        cpu_features,
    )
}

pub fn execute_multiprecision_batch_dispatch(
    token: &CancellationToken,
    requests: &[MultiprecisionDispatchRequest],
) -> TaskOutcome<MultiprecisionBatchDispatchReport> {
    execute_task(token, |token| {
        if requests.is_empty() {
            return Err(multiprecision_error(
                "multiprecision batch dispatch requires at least one request",
            ));
        }

        let mut promoted_session_count = 0usize;
        let mut verified_count = 0usize;
        let mut highest_precision_reached = Precision::F64;
        let mut total_transitions = 0usize;
        let mut records = Vec::with_capacity(requests.len());

        for request in requests {
            token.check()?;

            if request.label.trim().is_empty() {
                return Err(multiprecision_error(
                    "multiprecision dispatch request label must not be empty",
                ));
            }
            if !request.estimated_error.is_finite() || request.estimated_error < 0.0 {
                return Err(multiprecision_error(
                    "multiprecision dispatch estimated_error must be finite and non-negative",
                )
                .with_context("label", request.label.clone()));
            }
            if !request.digits_lost.is_finite() || request.digits_lost < 0.0 {
                return Err(multiprecision_error(
                    "multiprecision dispatch digits_lost must be finite and non-negative",
                )
                .with_context("label", request.label.clone()));
            }
            if request.condition_number.is_nan() || request.condition_number < 0.0 {
                return Err(multiprecision_error(
                    "multiprecision dispatch condition_number must be non-negative or infinity",
                )
                .with_context("label", request.label.clone()));
            }

            let mut session = Session::new(Precision::F64, request.policy);
            session.promote.max_prec = request.max_precision;

            let desired = desired_dispatch_precision(request, &session.promote);
            while session.active_prec < desired {
                session.promote(promotion_reason(request, session.active_prec));
            }
            let highest_precision = session.active_prec;

            let mut trusted = if highest_precision == Precision::F64 {
                TrustedResult::from_f64(request.computed_value.to_f64(), request.estimated_error)
            } else {
                let mut trusted =
                    TrustedResult::from_dd(request.computed_value, request.estimated_error);
                trusted.computed_at = highest_precision;
                trusted
            };

            if let Some(reference) = request.verify_against {
                trusted.verify(reference);
            }

            if request.return_to_base {
                while session.active_prec > Precision::F64 {
                    let next = lower_precision(session.active_prec);
                    let reason = if next == Precision::F64 {
                        "restored"
                    } else {
                        "stabilized"
                    };
                    session.demote(reason);
                }
            }

            let session_summary = session.to_session_summary();
            let switch_trace_archive = session.to_switch_trace_archive();
            let promotion_strategy_record = session.promote.to_record();
            let trusted_result_archive = trusted.to_archive();

            if highest_precision > Precision::F64 {
                promoted_session_count += 1;
            }
            if trusted_result_archive.verified {
                verified_count += 1;
            }
            highest_precision_reached = highest_precision_reached.max(highest_precision);
            total_transitions += switch_trace_archive.transitions.len();

            records.push(MultiprecisionDispatchRecord {
                label: request.label.clone(),
                highest_precision,
                session_summary,
                switch_trace_archive,
                promotion_strategy_record,
                trusted_result_archive,
            });
        }

        Ok(MultiprecisionBatchDispatchReport {
            request_count: requests.len(),
            promoted_session_count,
            verified_count,
            highest_precision_reached,
            total_transitions,
            records,
        })
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_two_sum_exactness() {
        let (s, e) = two_sum(1.0_f64, 1e-17_f64);
        assert_eq!(s + e, 1.0_f64 + 1e-17_f64);
    }

    #[test]
    fn test_two_prod_exactness() {
        let a = 1.0 + f64::EPSILON;
        let (p, e) = two_prod(a, a);
        assert!(e.abs() < f64::EPSILON * p.abs() * 4.0 || e == 0.0);
    }

    #[test]
    fn test_dd_add_precision() {
        let a = DoubleDouble::from_f64(1.0);
        let b = DoubleDouble { hi: 1e-20, lo: 0.0 };
        let r = a.add(b).add(b);
        assert!((r.hi - 1.0).abs() < 1e-15);
    }

    #[test]
    fn test_dd_sub() {
        let r = DoubleDouble::from_f64(3.0) - DoubleDouble::from_f64(1.0);
        assert!((r.to_f64() - 2.0).abs() < 1e-15);
    }

    #[test]
    fn test_dd_mul_precision() {
        let r = DD_PI * DD_PI;
        let expected = std::f64::consts::PI * std::f64::consts::PI;
        assert!((r.to_f64() - expected).abs() < 1e-28);
    }

    #[test]
    fn test_dd_div_precision() {
        let r = DD_ONE / DoubleDouble::from_f64(3.0);
        let check = r * DoubleDouble::from_f64(3.0);
        assert!((check.to_f64() - 1.0).abs() < 1e-30);
    }

    #[test]
    fn test_dd_sqrt_precision() {
        let r = DoubleDouble::from_f64(2.0).sqrt();
        assert!((r.hi - std::f64::consts::SQRT_2).abs() < 1e-15);
        let r2 = r * r;
        assert!((r2.to_f64() - 2.0).abs() < 1e-28);
    }

    #[test]
    fn test_dd_sqrt_zero() {
        assert!(DD_ZERO.sqrt().is_zero());
    }

    #[test]
    fn test_dd_neg_abs() {
        let a = DoubleDouble::from_f64(-3.5);
        assert!((a.abs().to_f64() - 3.5).abs() < 1e-15);
        assert!(((-a).to_f64() - 3.5).abs() < 1e-15);
    }

    #[test]
    fn test_dd_cmp() {
        let a = DoubleDouble::from_f64(1.0);
        let b = DoubleDouble::from_f64(2.0);
        assert_eq!(a.cmp(b), Ordering::Less);
        assert_eq!(b.cmp(a), Ordering::Greater);
        assert_eq!(a.cmp(a), Ordering::Equal);
    }

    #[test]
    fn test_dd_constants() {
        assert!((DD_PI.to_f64() - std::f64::consts::PI).abs() < 1e-15);
        assert!((DD_E.to_f64() - std::f64::consts::E).abs() < 1e-15);
        assert!((DD_LN2.to_f64() - std::f64::consts::LN_2).abs() < 1e-15);
    }

    #[test]
    fn test_dd_core_transcendentals() {
        let x = DoubleDouble::from_f64(0.5);
        assert!((x.exp().to_f64() - 0.5f64.exp()).abs() < 1e-14);
        assert!((DoubleDouble::from_f64(2.0).log().to_f64() - 2.0f64.ln()).abs() < 1e-14);
        assert!((x.sin().to_f64() - 0.5f64.sin()).abs() < 1e-14);
        assert!((x.cos().to_f64() - 0.5f64.cos()).abs() < 1e-14);
        assert!(
            (DoubleDouble::from_f64(9.0)
                .pow(DoubleDouble::from_f64(0.5))
                .to_f64()
                - 3.0)
                .abs()
                < 1e-13
        );
    }

    #[test]
    fn test_dd_extended_trig_and_hyperbolic() {
        let x = DoubleDouble::from_f64(0.25);
        assert!((x.atan().to_f64() - 0.25f64.atan()).abs() < 1e-14);
        assert!(
            (DoubleDouble::from_f64(1.0)
                .atan2(DoubleDouble::from_f64(-1.0))
                .to_f64()
                - 3.0 * std::f64::consts::PI / 4.0)
                .abs()
                < 1e-14
        );
        assert!((x.tan().to_f64() - 0.25f64.tan()).abs() < 1e-14);
        assert!((x.sinh().to_f64() - 0.25f64.sinh()).abs() < 1e-14);
        assert!((x.cosh().to_f64() - 0.25f64.cosh()).abs() < 1e-14);
        assert!((x.tanh().to_f64() - 0.25f64.tanh()).abs() < 1e-14);
        assert!(
            (DoubleDouble::from_f64(0.5).asin().to_f64() - std::f64::consts::PI / 6.0).abs()
                < 1e-13
        );
        assert!(
            (DoubleDouble::from_f64(0.5).acos().to_f64() - std::f64::consts::PI / 3.0).abs()
                < 1e-13
        );
    }

    #[test]
    fn test_dd_special_functions() {
        assert!(
            (DoubleDouble::from_f64(0.5).gamma().to_f64() - std::f64::consts::PI.sqrt()).abs()
                < 1e-12
        );
        assert!((DoubleDouble::from_f64(5.0).lgamma().to_f64() - 24.0f64.ln()).abs() < 1e-12);
        assert!((DoubleDouble::from_f64(0.5).erf().to_f64() - 0.5204998778130465).abs() < 1e-12);
    }

    #[test]
    fn test_promote_never() {
        let mut c = PromoteCard::new(PromotePolicy::Never, Precision::Arbitrary);
        assert_eq!(c.check(Precision::F64, 10.0, 1e12), Precision::F64);
        assert_eq!(c.promotions, 0);
    }

    #[test]
    fn test_promote_always() {
        let mut c = PromoteCard::new(PromotePolicy::Always, Precision::Arbitrary);
        assert_eq!(c.check(Precision::F64, 0.0, 1.0), Precision::DD);
        assert_eq!(c.promotions, 1);
    }

    #[test]
    fn test_promote_on_loss() {
        let mut c = PromoteCard::new(PromotePolicy::OnLoss, Precision::Arbitrary);
        assert_eq!(c.check(Precision::F64, 2.0, 1.0), Precision::F64);
        assert_eq!(c.check(Precision::F64, 8.0, 1.0), Precision::DD);
        assert_eq!(c.promotions, 1);
    }

    #[test]
    fn test_promote_ill_conditioned() {
        let mut c = PromoteCard::new(PromotePolicy::OnIllConditioned, Precision::Arbitrary);
        assert_eq!(c.check(Precision::F64, 1.0, 1e10), Precision::DD);
    }

    #[test]
    fn test_trusted_from_f64() {
        let tr = TrustedResult::from_f64(1.0, 1e-12);
        assert!(!tr.verified && tr.reliable_digits > 0);
        assert_eq!(tr.computed_at, Precision::F64);
    }

    #[test]
    fn test_trusted_verify_pass() {
        let mut tr = TrustedResult::from_f64(1.0, 1e-8);
        tr.verify(DoubleDouble::from_f64(1.0));
        assert!(tr.verified);
    }

    #[test]
    fn test_trusted_verify_fail() {
        let mut tr = TrustedResult::from_f64(1.0, 0.0);
        tr.verify(DoubleDouble::from_f64(2.0));
        assert!(!tr.verified);
    }

    #[test]
    fn test_session_promote_demote() {
        let mut sess = Session::new(Precision::F64, PromotePolicy::OnLoss);
        assert_eq!(sess.promote("精度不足"), Precision::DD);
        assert_eq!(sess.demote("计算完成"), Precision::F64);
        assert_eq!(sess.trace.events.len(), 2);
        assert_eq!(sess.promote.promotions, 1);
        assert_eq!(sess.promote.demotions, 1);
        assert_eq!(sess.operation_count, 2);
        assert_eq!(sess.trace.current, Precision::F64);
    }

    #[test]
    fn test_switch_trace() {
        let mut t = SwitchTrace::new(Precision::F64);
        t.record(Precision::F64, Precision::DD, "测试晋升");
        assert_eq!(t.current, Precision::DD);
        assert_eq!(t.events[0].reason, "测试晋升");
    }

    #[test]
    fn test_dd_add_f64_mul_f64() {
        let a = DoubleDouble::from_f64(1.5);
        assert!((a.add_f64(0.5).to_f64() - 2.0).abs() < 1e-15);
        assert!((a.mul_f64(2.0).to_f64() - 3.0).abs() < 1e-15);
    }

    #[test]
    fn test_precision_ordering() {
        assert!(Precision::F64 < Precision::DD);
        assert!(Precision::DD < Precision::QD);
        assert!(Precision::QD < Precision::Arbitrary);
    }

    #[test]
    fn test_promote_card_respects_max_precision_without_false_counts() {
        let mut c = PromoteCard::new(PromotePolicy::Always, Precision::DD);
        assert_eq!(c.check(Precision::F64, 0.0, 1.0), Precision::DD);
        assert_eq!(c.promotions, 1);
        assert_eq!(c.check(Precision::DD, 0.0, 1.0), Precision::DD);
        assert_eq!(c.promotions, 1);
    }

    #[test]
    fn test_session_promote_respects_max_precision_and_counts_real_switches() {
        let mut sess = Session::new(Precision::DD, PromotePolicy::Always);
        sess.promote.max_prec = Precision::DD;
        assert_eq!(sess.promote("already_capped"), Precision::DD);
        assert_eq!(sess.promote.promotions, 0);
        assert_eq!(sess.operation_count, 0);
        assert!(sess.trace.events.is_empty());
    }

    #[test]
    fn test_multiprecision_formal_object_catalog() {
        let objects = multiprecision_formal_objects();
        assert_eq!(objects.len(), 4);
        assert!(objects.iter().any(|object| {
            object.object_id == "multiprecision_session_summary"
                && object.asset_path == "project_space/multiprecision_session_summary"
                && object.object_kind == "session_summary"
        }));
        assert!(objects.iter().any(|object| {
            object.object_id == "precision_switch_trace_archive"
                && object.asset_path == "data_catalog/precision_switch_trace_archive"
                && object.object_kind == "trace_archive"
        }));
        assert!(objects.iter().any(|object| {
            object.object_id == "promotion_strategy_card_record"
                && object.asset_path == "project_space/promotion_strategy_card_record"
                && object.object_kind == "promotion_card"
        }));
        assert!(objects.iter().any(|object| {
            object.object_id == "trusted_result_archive"
                && object.asset_path == "report_system/trusted_result_archive"
                && object.object_kind == "trusted_archive"
        }));
    }

    #[test]
    fn test_multiprecision_required_workflow_catalog() {
        let workflows = multiprecision_required_workflows();
        assert_eq!(workflows.len(), 3);
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "algorithm_error_budgeting"
                && workflow
                    .required_objects
                    .contains(&"promotion_strategy_card_record")
        }));
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "numeric_execution_batch_dispatch"
                && workflow
                    .required_objects
                    .contains(&"precision_switch_trace_archive")
                && workflow
                    .promoted_assets
                    .contains(&"report_archive.multiprecision_foundation")
        }));
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "result_interpretation_error_review"
                && workflow
                    .required_objects
                    .contains(&"trusted_result_archive")
        }));
    }

    #[test]
    fn test_multiprecision_acceptance_gate_catalog() {
        let gates = multiprecision_acceptance_gates();
        assert_eq!(gates.len(), 3);
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "dd_native_surface_gate"
                && gate.dimension == "performance_ceiling"
                && gate.threshold_text == "true + max_pi_abs_error<=1e-15"
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "session_trace_envelope_gate"
                && gate.dimension == "memory_envelope"
                && gate.metric_name == "trace_envelope_replay_ready"
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "trusted_archive_diagnostics_gate"
                && gate.dimension == "error_diagnostics"
                && gate.metric_name == "trusted_verified_trace_reasons"
        }));
    }

    #[test]
    fn test_multiprecision_workspace_entry_contract() {
        let entry = multiprecision_workspace_entry();
        assert_eq!(
            entry.entry_id,
            "workspace_entry.numeric_multiprecision_foundation"
        );
        assert_eq!(
            entry.asset_path,
            "rsrc/hala-numeric/workspace_entry/multiprecision_workspace_entry.json"
        );
        assert_eq!(
            entry.project_package_asset,
            "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json"
        );
        assert_eq!(
            entry.result_object_pack_asset,
            "rsrc/hala-numeric/packages/multiprecision_result_object_pack.json"
        );
        assert_eq!(
            entry.report_archive_asset,
            "rsrc/hala-numeric/reports/multiprecision_report_archive.json"
        );
        assert_eq!(
            entry.integration_targets,
            &["project_space", "data_catalog", "report_system"]
        );
    }

    #[test]
    fn test_multiprecision_writeback_entrypoint_exposes_all_foundation_assets() {
        let writeback = multiprecision_write_foundation_assets();
        assert_eq!(
            writeback.process_id,
            "multiprecision_foundation_asset_writeback"
        );
        assert_eq!(
            writeback.entrypoint,
            "hala.numeric.multiprecision_write_foundation_assets"
        );
        assert_eq!(writeback.assets.len(), 9);
        assert!(writeback.assets.iter().any(|asset| {
            asset.path
                == "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json"
                && asset
                    .contents
                    .contains("\"package_id\": \"project_package.multiprecision_foundation\"")
        }));
        assert!(writeback.assets.iter().any(|asset| {
            asset.path == "rsrc/hala-numeric/reports/multiprecision_report_archive.json"
                && asset
                    .contents
                    .contains("\"archive_id\": \"report_archive.multiprecision_foundation\"")
        }));
    }

    #[test]
    fn test_session_summary_export() {
        let mut sess = Session::new(Precision::DD, PromotePolicy::OnIllConditioned);
        sess.operation_count = 7;
        let summary = sess.to_session_summary();
        assert_eq!(summary.object_id, "multiprecision_session_summary");
        assert_eq!(summary.active_precision, Precision::DD);
        assert_eq!(summary.policy, PromotePolicy::OnIllConditioned);
        assert_eq!(summary.operation_count, 7);
        assert_eq!(
            summary.project_route,
            "hala://project/numeric/multiprecision/multiprecision_session_summary"
        );
        assert_eq!(
            summary.data_route,
            "hala://data/numeric/multiprecision/multiprecision_session_summary"
        );
        assert_eq!(
            summary.report_route,
            "hala://report/numeric/multiprecision/multiprecision_session_summary"
        );
    }

    #[test]
    fn test_switch_trace_archive_export() {
        let mut sess = Session::new(Precision::F64, PromotePolicy::Always);
        sess.promote("loss_budget_exceeded");
        sess.demote("stability_recovered");
        let archive = sess.to_switch_trace_archive();
        assert_eq!(archive.object_id, "precision_switch_trace_archive");
        assert_eq!(archive.current_precision, Precision::F64);
        assert_eq!(archive.transitions.len(), 2);
        assert_eq!(archive.transitions[0].from, Precision::F64);
        assert_eq!(archive.transitions[0].to, Precision::DD);
        assert_eq!(archive.transitions[0].reason, "loss_budget_exceeded");
        assert_eq!(archive.transitions[1].from, Precision::DD);
        assert_eq!(archive.transitions[1].to, Precision::F64);
        assert_eq!(archive.transitions[1].reason, "stability_recovered");
        assert_eq!(
            archive.project_route,
            "hala://project/numeric/multiprecision/precision_switch_trace_archive"
        );
        assert_eq!(
            archive.data_route,
            "hala://data/numeric/multiprecision/precision_switch_trace_archive"
        );
        assert_eq!(
            archive.report_route,
            "hala://report/numeric/multiprecision/precision_switch_trace_archive"
        );
    }

    #[test]
    fn test_promote_card_record_export() {
        let mut card = PromoteCard::new(PromotePolicy::OnLoss, Precision::QD);
        card.loss_threshold = 6.0;
        card.condition_threshold = 1.0e11;
        card.promotions = 3;
        card.demotions = 1;
        let record = card.to_record();
        assert_eq!(record.object_id, "promotion_strategy_card_record");
        assert_eq!(record.policy, PromotePolicy::OnLoss);
        assert_eq!(record.max_precision, Precision::QD);
        assert_eq!(record.loss_threshold, 6);
        assert_eq!(record.condition_threshold, 100_000_000_000);
        assert_eq!(record.promotions, 3);
        assert_eq!(record.demotions, 1);
        assert_eq!(
            record.project_route,
            "hala://project/numeric/multiprecision/promotion_strategy_card_record"
        );
        assert_eq!(
            record.data_route,
            "hala://data/numeric/multiprecision/promotion_strategy_card_record"
        );
        assert_eq!(
            record.report_route,
            "hala://report/numeric/multiprecision/promotion_strategy_card_record"
        );
    }

    #[test]
    fn test_trusted_result_archive_export() {
        let result = TrustedResult::from_dd(DD_PI, 1.0e-30);
        let archive = result.to_archive();
        assert_eq!(archive.object_id, "trusted_result_archive");
        assert_eq!(archive.value_f64, DD_PI.to_f64());
        assert_eq!(archive.computed_at, Precision::DD);
        assert_eq!(archive.estimated_error, 1.0e-30);
        assert_eq!(archive.reliable_digits, 30);
        assert!(!archive.verified);
        assert_eq!(
            archive.project_route,
            "hala://project/numeric/multiprecision/trusted_result_archive"
        );
        assert_eq!(
            archive.data_route,
            "hala://data/numeric/multiprecision/trusted_result_archive"
        );
        assert_eq!(
            archive.report_route,
            "hala://report/numeric/multiprecision/trusted_result_archive"
        );
    }

    #[test]
    fn embedded_assets_reference_foundation_packet() {
        assert!(multiprecision_foundation_freeze_json()
            .contains("\"packet\": \"P1-MULTIPRECISION-FOUNDATION-001\""));
        assert!(multiprecision_foundation_contract_json()
            .contains("\"document_id\": \"multiprecision_foundation_contract\""));
        assert!(multiprecision_result_object_pack_json()
            .contains("\"project_package_id\": \"project_package.multiprecision_foundation\""));
    }

    #[test]
    fn embedded_assets_reference_workspace_and_report_routes() {
        assert!(multiprecision_workspace_entry_json()
            .contains("\"entry_id\": \"workspace_entry.numeric_multiprecision_foundation\""));
        assert!(multiprecision_report_archive_json()
            .contains("\"archive_id\": \"report_archive.multiprecision_foundation\""));
        assert!(multiprecision_report_archive_json().contains(
            "\"trusted_result_archive_id\": \"archive.numeric.multiprecision.trusted-pi\""
        ));
    }

    #[test]
    fn embedded_assets_reference_samples_templates_and_acceptance() {
        assert!(multiprecision_template_bundle_json()
            .contains("\"template_bundle\": \"multiprecision_workflow_templates\""));
        assert!(multiprecision_public_samples_json()
            .contains("\"sample_bundle\": \"multiprecision_public_samples\""));
        assert!(multiprecision_acceptance_report_json()
            .contains("\"code\": \"HALA_MULTIPRECISION_FOUNDATION_FROZEN\""));
        assert!(multiprecision_project_engineering_package_json()
            .contains("\"package_id\": \"project_package.multiprecision_foundation\""));
    }

    #[test]
    fn multiprecision_formal_objects_are_frozen_for_foundation_direction() {
        let objects = multiprecision_formal_objects();
        assert_eq!(objects.len(), 4);
        assert!(objects.iter().any(|object| {
            object.object_id == "multiprecision_session_summary"
                && object.object_kind == "session_summary"
                && object.asset_path == "project_space/multiprecision_session_summary"
        }));
        assert!(objects.iter().any(|object| {
            object.object_id == "trusted_result_archive"
                && object.object_kind == "trusted_archive"
                && object.commitment_level == "public_mainline"
        }));
    }

    #[test]
    fn multiprecision_required_workflows_bind_objects_and_assets() {
        let workflows = multiprecision_required_workflows();
        assert_eq!(workflows.len(), 3);
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "numeric_execution_batch_dispatch"
                && workflow
                    .required_objects
                    .contains(&"precision_switch_trace_archive")
                && workflow
                    .required_objects
                    .contains(&"trusted_result_archive")
                && workflow
                    .promoted_assets
                    .contains(&"report_archive.multiprecision_foundation")
        }));
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "result_interpretation_error_review"
                && workflow
                    .promoted_assets
                    .contains(&"multiprecision_interactive_review_template")
        }));
    }

    #[test]
    fn multiprecision_acceptance_gates_cover_core_foundation_surfaces() {
        let gates = multiprecision_acceptance_gates();
        assert_eq!(gates.len(), 3);
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "dd_native_surface_gate"
                && gate.dimension == "performance_ceiling"
                && gate.threshold_text == "true + max_pi_abs_error<=1e-15"
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "session_trace_envelope_gate"
                && gate.dimension == "memory_envelope"
                && gate.metric_name == "trace_envelope_replay_ready"
                && gate.comparator == "eq"
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "trusted_archive_diagnostics_gate"
                && gate.dimension == "error_diagnostics"
                && gate.metric_name == "trusted_verified_trace_reasons"
                && gate.comparator == "eq"
        }));
    }

    #[test]
    fn multiprecision_workspace_entry_routes_project_data_and_report_assets() {
        let entry = multiprecision_workspace_entry();
        assert_eq!(
            entry.entry_id,
            "workspace_entry.numeric_multiprecision_foundation"
        );
        assert_eq!(
            entry.asset_path,
            "rsrc/hala-numeric/workspace_entry/multiprecision_workspace_entry.json"
        );
        assert_eq!(
            entry.project_package_asset,
            "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json"
        );
        assert_eq!(
            entry.result_object_pack_asset,
            "rsrc/hala-numeric/packages/multiprecision_result_object_pack.json"
        );
        assert_eq!(
            entry.report_archive_asset,
            "rsrc/hala-numeric/reports/multiprecision_report_archive.json"
        );
        assert_eq!(
            entry.integration_targets,
            &["project_space", "data_catalog", "report_system"]
        );
    }

    #[test]
    fn session_summary_export_preserves_precision_policy_and_routes() {
        let mut session = Session::new(Precision::DD, PromotePolicy::OnIllConditioned);
        session.active_prec = Precision::QD;
        session.operation_count = 7;

        let summary = session.to_session_summary();
        assert_eq!(summary.object_id, "multiprecision_session_summary");
        assert_eq!(summary.active_precision, Precision::QD);
        assert_eq!(summary.policy, PromotePolicy::OnIllConditioned);
        assert_eq!(summary.operation_count, 7);
        assert_eq!(
            summary.project_route,
            "hala://project/numeric/multiprecision/multiprecision_session_summary"
        );
        assert_eq!(
            summary.data_route,
            "hala://data/numeric/multiprecision/multiprecision_session_summary"
        );
        assert_eq!(
            summary.report_route,
            "hala://report/numeric/multiprecision/multiprecision_session_summary"
        );
    }

    #[test]
    fn switch_trace_archive_export_keeps_transitions_and_routes() {
        let mut session = Session::new(Precision::F64, PromotePolicy::Always);
        session.promote("loss-trigger");
        session.demote("stability-restored");

        let archive = session.to_switch_trace_archive();
        assert_eq!(archive.object_id, "precision_switch_trace_archive");
        assert_eq!(archive.current_precision, Precision::F64);
        assert_eq!(archive.transitions.len(), 2);
        assert_eq!(archive.transitions[0].from, Precision::F64);
        assert_eq!(archive.transitions[0].to, Precision::DD);
        assert_eq!(archive.transitions[0].reason, "loss-trigger");
        assert_eq!(archive.transitions[1].from, Precision::DD);
        assert_eq!(archive.transitions[1].to, Precision::F64);
        assert_eq!(archive.transitions[1].reason, "stability-restored");
        assert_eq!(
            archive.project_route,
            "hala://project/numeric/multiprecision/precision_switch_trace_archive"
        );
        assert_eq!(
            archive.data_route,
            "hala://data/numeric/multiprecision/precision_switch_trace_archive"
        );
        assert_eq!(
            archive.report_route,
            "hala://report/numeric/multiprecision/precision_switch_trace_archive"
        );
    }

    #[test]
    fn promotion_strategy_card_record_export_preserves_thresholds_and_counts() {
        let mut card = PromoteCard::new(PromotePolicy::OnLoss, Precision::QD);
        card.promotions = 3;
        card.demotions = 1;

        let record = card.to_record();
        assert_eq!(record.object_id, "promotion_strategy_card_record");
        assert_eq!(record.policy, PromotePolicy::OnLoss);
        assert_eq!(record.max_precision, Precision::QD);
        assert_eq!(record.loss_threshold, 4);
        assert_eq!(record.condition_threshold, 100_000_000);
        assert_eq!(record.promotions, 3);
        assert_eq!(record.demotions, 1);
        assert_eq!(
            record.project_route,
            "hala://project/numeric/multiprecision/promotion_strategy_card_record"
        );
        assert_eq!(
            record.data_route,
            "hala://data/numeric/multiprecision/promotion_strategy_card_record"
        );
        assert_eq!(
            record.report_route,
            "hala://report/numeric/multiprecision/promotion_strategy_card_record"
        );
    }

    #[test]
    fn trusted_result_archive_export_preserves_value_verification_and_routes() {
        let mut trusted =
            TrustedResult::from_dd(DoubleDouble::from_f64(std::f64::consts::PI), 1e-20);
        trusted.verified = true;

        let archive = trusted.to_archive();
        assert_eq!(archive.object_id, "trusted_result_archive");
        assert_eq!(archive.value_f64, std::f64::consts::PI);
        assert_eq!(archive.computed_at, Precision::DD);
        assert_eq!(archive.estimated_error, 1e-20);
        assert_eq!(archive.reliable_digits, 20);
        assert!(archive.verified);
        assert_eq!(
            archive.project_route,
            "hala://project/numeric/multiprecision/trusted_result_archive"
        );
        assert_eq!(
            archive.data_route,
            "hala://data/numeric/multiprecision/trusted_result_archive"
        );
        assert_eq!(
            archive.report_route,
            "hala://report/numeric/multiprecision/trusted_result_archive"
        );
    }

    #[test]
    fn multiprecision_batch_dispatch_executes_through_runtime_boundary() {
        let token = CancellationToken::new();
        let requests = vec![
            MultiprecisionDispatchRequest::new(
                "pi_replay",
                DD_PI,
                1e-30,
                9.0,
                1.0,
                PromotePolicy::OnLoss,
                Precision::QD,
            )
            .with_verification_reference(DD_PI)
            .with_return_to_base(true),
            MultiprecisionDispatchRequest::new(
                "e_baseline",
                DD_E,
                1e-6,
                0.0,
                0.0,
                PromotePolicy::Never,
                Precision::F64,
            ),
        ];

        match execute_multiprecision_batch_dispatch(&token, &requests) {
            TaskOutcome::Success(report) => {
                assert_eq!(report.request_count, 2);
                assert_eq!(report.promoted_session_count, 1);
                assert_eq!(report.verified_count, 1);
                assert_eq!(report.highest_precision_reached, Precision::QD);
                assert_eq!(report.records.len(), 2);
                assert_eq!(report.records[0].highest_precision, Precision::QD);
                assert_eq!(
                    report.records[0].session_summary.active_precision,
                    Precision::F64
                );
                assert_eq!(
                    report.records[0].trusted_result_archive.computed_at,
                    Precision::QD
                );
                assert!(report.records[0].trusted_result_archive.verified);
                assert_eq!(report.records[0].switch_trace_archive.transitions.len(), 4);
                assert_eq!(
                    report.records[0].switch_trace_archive.transitions[0].reason,
                    "loss_of_digits"
                );
                assert_eq!(
                    report.records[0].switch_trace_archive.transitions[1].reason,
                    "catastrophic"
                );
                assert_eq!(
                    report.records[0].switch_trace_archive.transitions[2].reason,
                    "stabilized"
                );
                assert_eq!(
                    report.records[0].switch_trace_archive.transitions[3].reason,
                    "restored"
                );
                assert!(!report.records[1].trusted_result_archive.verified);
            }
            other => panic!("unexpected task outcome: {other:?}"),
        }
    }

    #[test]
    fn multiprecision_batch_dispatch_respects_runtime_cancellation() {
        let token = CancellationToken::new();
        token.cancel();
        let requests = vec![MultiprecisionDispatchRequest::new(
            "cancelled",
            DD_PI,
            1e-30,
            9.0,
            1.0,
            PromotePolicy::OnLoss,
            Precision::QD,
        )];

        match execute_multiprecision_batch_dispatch(&token, &requests) {
            TaskOutcome::Cancelled(error) => assert_eq!(error.code(), ErrorCode::Cancelled),
            other => panic!("unexpected task outcome: {other:?}"),
        }
    }

    #[test]
    fn multiprecision_warning_snapshot_reports_promotions_and_unverified_results() {
        let token = CancellationToken::new();
        let report = match execute_multiprecision_batch_dispatch(
            &token,
            &[MultiprecisionDispatchRequest::new(
                "warning_case",
                DD_E,
                1e-6,
                9.0,
                0.0,
                PromotePolicy::OnLoss,
                Precision::QD,
            )
            .with_return_to_base(true)],
        ) {
            TaskOutcome::Success(report) => report,
            other => panic!("unexpected task outcome: {other:?}"),
        };

        let warnings =
            multiprecision_warning_snapshot(&report, 777).expect("warning snapshot should build");
        assert!(warnings.total_count() >= 2);
        assert!(warnings
            .entries()
            .iter()
            .any(|entry| entry.domain() == "multiprecision.promotion"));
        assert!(warnings
            .entries()
            .iter()
            .any(|entry| entry.domain() == "multiprecision.trusted_result"));
    }

    #[test]
    fn multiprecision_diagnostic_snapshot_routes_warning_totals_into_runtime_surface() {
        let token = CancellationToken::new();
        let report = match execute_multiprecision_batch_dispatch(
            &token,
            &[MultiprecisionDispatchRequest::new(
                "diag_case",
                DD_PI,
                1e-30,
                9.0,
                1.0,
                PromotePolicy::OnLoss,
                Precision::QD,
            )
            .with_verification_reference(DD_PI)
            .with_return_to_base(true)],
        ) {
            TaskOutcome::Success(report) => report,
            other => panic!("unexpected task outcome: {other:?}"),
        };
        let warnings = multiprecision_warning_snapshot(&report, 888).expect("warning snapshot");
        let snapshot = multiprecision_diagnostic_snapshot(&report, &warnings, 888, 0x33)
            .expect("diagnostic snapshot");
        assert_eq!(snapshot.total_warnings(), warnings.total_count() as i32);
        assert_eq!(snapshot.cpu_features(), 0x33);
        assert_eq!(snapshot.uptime_us(), report.total_transitions as i64);
    }
}
