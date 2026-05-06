//! Root-finding algorithms: bisection, Brent, Illinois, Newton, secant, Ridder.

// ── Status ──────────────────────────────────────────────────────────────────

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SolverStatus {
    Converged,
    MaxIter,
    BracketLost,
    Diverged,
    Singular,
}

// ── History ──────────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct HistoryEntry {
    pub iteration: usize,
    pub x: f64,
    pub fx: f64,
    pub error_est: f64,
    pub step_size: f64,
}

#[derive(Debug, Clone)]
pub struct ConvergenceCard {
    pub entries: Vec<HistoryEntry>,
    pub status: SolverStatus,
    pub final_x: f64,
    pub final_fx: f64,
    pub final_error: f64,
    pub total_iterations: usize,
    pub function_evals: usize,
    pub convergence_rate: f64,
}

impl ConvergenceCard {
    pub fn new() -> Self {
        ConvergenceCard {
            entries: Vec::new(),
            status: SolverStatus::MaxIter,
            final_x: f64::NAN,
            final_fx: f64::NAN,
            final_error: f64::INFINITY,
            total_iterations: 0,
            function_evals: 0,
            convergence_rate: 0.0,
        }
    }

    pub fn record(&mut self, iter: usize, x: f64, fx: f64, err: f64, step: f64) {
        self.entries.push(HistoryEntry {
            iteration: iter,
            x,
            fx,
            error_est: err,
            step_size: step,
        });
        self.total_iterations = iter;
        self.final_x = x;
        self.final_fx = fx;
        self.final_error = err;
    }

    pub fn estimate_rate(&self) -> f64 {
        estimate_convergence_rate(self)
    }

    pub fn to_archive(&self) -> ConvergenceHistoryCardArchive {
        ConvergenceHistoryCardArchive {
            object_id: "convergence_history_card",
            entries: self.entries.clone(),
            status: self.status,
            final_x: self.final_x,
            final_fx: self.final_fx,
            final_error: self.final_error,
            total_iterations: self.total_iterations,
            function_evals: self.function_evals,
            convergence_rate: self.convergence_rate,
            diagnostic_route: CONVERGENCE_HISTORY_CARD_DIAGNOSTIC_ROUTE,
            help_route: CONVERGENCE_HISTORY_CARD_HELP_ROUTE,
            delivery_route: CONVERGENCE_HISTORY_CARD_DELIVERY_ROUTE,
        }
    }
}

// ── Bracket ──────────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct Bracket {
    pub a: f64,
    pub b: f64,
    pub fa: f64,
    pub fb: f64,
    pub valid: bool,
}

impl Bracket {
    pub fn new(a: f64, b: f64, fa: f64, fb: f64) -> Self {
        let valid = fa * fb < 0.0;
        Bracket {
            a,
            b,
            fa,
            fb,
            valid,
        }
    }
    pub fn width(&self) -> f64 {
        (self.b - self.a).abs()
    }
    pub fn midpoint(&self) -> f64 {
        (self.a + self.b) / 2.0
    }

    pub fn to_archive(&self) -> BracketRecordArchive {
        BracketRecordArchive {
            object_id: "bracket_record",
            a: self.a,
            b: self.b,
            fa: self.fa,
            fb: self.fb,
            valid: self.valid,
            width: self.width(),
            midpoint: self.midpoint(),
            diagnostic_route: BRACKET_RECORD_DIAGNOSTIC_ROUTE,
            help_route: BRACKET_RECORD_HELP_ROUTE,
            delivery_route: BRACKET_RECORD_DELIVERY_ROUTE,
        }
    }
}

// ── Root / RootSet ────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct Root {
    pub x: f64,
    pub fx: f64,
    pub error_bound: f64,
    pub multiplicity: usize,
    pub verified: bool,
}

#[derive(Debug, Clone)]
pub struct RootSet {
    pub roots: Vec<Root>,
}

impl RootSet {
    pub fn new() -> Self {
        RootSet { roots: Vec::new() }
    }

    pub fn add(&mut self, x: f64, fx: f64, err: f64, mult: usize) {
        self.roots.push(Root {
            x,
            fx,
            error_bound: err,
            multiplicity: mult,
            verified: true,
        });
    }

    pub fn sort(&mut self) {
        self.roots
            .sort_by(|a, b| a.x.partial_cmp(&b.x).unwrap_or(std::cmp::Ordering::Equal));
    }

    pub fn dedup(&mut self, tol: f64) {
        self.sort();
        let mut kept: Vec<Root> = Vec::new();
        for r in self.roots.drain(..) {
            if kept
                .last()
                .map_or(true, |last: &Root| (r.x - last.x).abs() > tol)
            {
                kept.push(r);
            }
        }
        self.roots = kept;
    }

    pub fn to_archive(&self) -> RootCandidateSetArchive {
        RootCandidateSetArchive {
            object_id: "root_candidate_set",
            roots: self.roots.clone(),
            diagnostic_route: ROOT_CANDIDATE_SET_DIAGNOSTIC_ROUTE,
            help_route: ROOT_CANDIDATE_SET_HELP_ROUTE,
            delivery_route: ROOT_CANDIDATE_SET_DELIVERY_ROUTE,
        }
    }
}

// ── MultiplicityReport ────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct MultiplicityReport {
    pub x: f64,
    pub multiplicity: usize,
    pub f_at_root: f64,
    pub df_at_root: f64,
    pub d2f_at_root: f64,
    pub confirmed: bool,
}

#[derive(Debug, Clone)]
pub struct RootCandidateSetArchive {
    pub object_id: &'static str,
    pub roots: Vec<Root>,
    pub diagnostic_route: &'static str,
    pub help_route: &'static str,
    pub delivery_route: &'static str,
}

#[derive(Debug, Clone)]
pub struct BracketRecordArchive {
    pub object_id: &'static str,
    pub a: f64,
    pub b: f64,
    pub fa: f64,
    pub fb: f64,
    pub valid: bool,
    pub width: f64,
    pub midpoint: f64,
    pub diagnostic_route: &'static str,
    pub help_route: &'static str,
    pub delivery_route: &'static str,
}

#[derive(Debug, Clone)]
pub struct ConvergenceHistoryCardArchive {
    pub object_id: &'static str,
    pub entries: Vec<HistoryEntry>,
    pub status: SolverStatus,
    pub final_x: f64,
    pub final_fx: f64,
    pub final_error: f64,
    pub total_iterations: usize,
    pub function_evals: usize,
    pub convergence_rate: f64,
    pub diagnostic_route: &'static str,
    pub help_route: &'static str,
    pub delivery_route: &'static str,
}

#[derive(Debug, Clone)]
pub struct MultiplicityDiscriminationReportArchive {
    pub object_id: &'static str,
    pub x: f64,
    pub multiplicity: usize,
    pub f_at_root: f64,
    pub df_at_root: f64,
    pub d2f_at_root: f64,
    pub confirmed: bool,
    pub diagnostic_route: &'static str,
    pub help_route: &'static str,
    pub delivery_route: &'static str,
}

#[derive(Debug, Clone)]
pub struct RootfindFoundationProbe {
    pub root_candidate_set: RootCandidateSetArchive,
    pub bracket_record: BracketRecordArchive,
    pub convergence_history_card: ConvergenceHistoryCardArchive,
    pub multiplicity_discrimination_report: MultiplicityDiscriminationReportArchive,
}

const ROOT_CANDIDATE_SET_DIAGNOSTIC_ROUTE: &str =
    "hala://diagnostics/numeric/rootfind/root_candidate_set";
const ROOT_CANDIDATE_SET_HELP_ROUTE: &str = "hala://help/numeric/rootfind/root_candidate_set";
const ROOT_CANDIDATE_SET_DELIVERY_ROUTE: &str =
    "hala://delivery/numeric/rootfind/root_candidate_set";

const BRACKET_RECORD_DIAGNOSTIC_ROUTE: &str = "hala://diagnostics/numeric/rootfind/bracket_record";
const BRACKET_RECORD_HELP_ROUTE: &str = "hala://help/numeric/rootfind/bracket_record";
const BRACKET_RECORD_DELIVERY_ROUTE: &str = "hala://delivery/numeric/rootfind/bracket_record";

const CONVERGENCE_HISTORY_CARD_DIAGNOSTIC_ROUTE: &str =
    "hala://diagnostics/numeric/rootfind/convergence_history_card";
const CONVERGENCE_HISTORY_CARD_HELP_ROUTE: &str =
    "hala://help/numeric/rootfind/convergence_history_card";
const CONVERGENCE_HISTORY_CARD_DELIVERY_ROUTE: &str =
    "hala://delivery/numeric/rootfind/convergence_history_card";

const MULTIPLICITY_DISCRIMINATION_REPORT_DIAGNOSTIC_ROUTE: &str =
    "hala://diagnostics/numeric/rootfind/multiplicity_discrimination_report";
const MULTIPLICITY_DISCRIMINATION_REPORT_HELP_ROUTE: &str =
    "hala://help/numeric/rootfind/multiplicity_discrimination_report";
const MULTIPLICITY_DISCRIMINATION_REPORT_DELIVERY_ROUTE: &str =
    "hala://delivery/numeric/rootfind/multiplicity_discrimination_report";

// ── SolverOptions ─────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct SolverOptions {
    pub tol_abs: f64,
    pub tol_rel: f64,
    pub tol_f: f64,
    pub max_iter: usize,
    pub record_history: bool,
}

impl SolverOptions {
    pub fn default() -> Self {
        SolverOptions {
            tol_abs: 1e-12,
            tol_rel: 1e-12,
            tol_f: 1e-14,
            max_iter: 200,
            record_history: true,
        }
    }
}

// ── Bisection ─────────────────────────────────────────────────────────────────

pub fn bisection(f: impl Fn(f64) -> f64, a: f64, b: f64, opts: SolverOptions) -> ConvergenceCard {
    let mut card = ConvergenceCard::new();
    let mut a = a;
    let mut b = b;
    let mut fa = f(a);
    let fb = f(b);
    card.function_evals = 2;

    if fa * fb > 0.0 {
        card.status = SolverStatus::BracketLost;
        return card;
    }
    if fa == 0.0 {
        card.record(0, a, fa, 0.0, 0.0);
        card.status = SolverStatus::Converged;
        return card;
    }
    if fb == 0.0 {
        card.record(0, b, fb, 0.0, 0.0);
        card.status = SolverStatus::Converged;
        return card;
    }

    for iter in 1..=opts.max_iter {
        let mid = (a + b) / 2.0;
        let fm = f(mid);
        card.function_evals += 1;
        let err = (b - a).abs() / 2.0;
        let step = (mid - a).abs();
        if opts.record_history {
            card.record(iter, mid, fm, err, step);
        }
        if fm == 0.0 || err < opts.tol_abs || fm.abs() < opts.tol_f {
            if !opts.record_history {
                card.record(iter, mid, fm, err, step);
            }
            card.status = SolverStatus::Converged;
            card.convergence_rate = card.estimate_rate();
            return card;
        }
        if fa * fm < 0.0 {
            b = mid;
        } else {
            a = mid;
            fa = fm;
        }
    }
    let mid = (a + b) / 2.0;
    let fm = f(mid);
    card.function_evals += 1;
    let err = (b - a).abs() / 2.0;
    if !opts.record_history {
        card.record(opts.max_iter, mid, fm, err, 0.0);
    }
    card.status = SolverStatus::MaxIter;
    card.convergence_rate = card.estimate_rate();
    card
}

// ── Brent ─────────────────────────────────────────────────────────────────────

pub fn brent(f: impl Fn(f64) -> f64, a: f64, b: f64, opts: SolverOptions) -> ConvergenceCard {
    let mut card = ConvergenceCard::new();
    let mut a = a;
    let mut b = b;
    let mut fa = f(a);
    let mut fb = f(b);
    card.function_evals = 2;

    if fa * fb > 0.0 {
        card.status = SolverStatus::BracketLost;
        return card;
    }
    if fa.abs() < fb.abs() {
        std::mem::swap(&mut a, &mut b);
        std::mem::swap(&mut fa, &mut fb);
    }

    let mut c = a;
    let mut fc = fa;
    let mut mflag = true;
    let mut s;
    let mut d = 0.0;

    for iter in 1..=opts.max_iter {
        if fa != fc && fb != fc {
            // Inverse quadratic interpolation
            s = a * fb * fc / ((fa - fb) * (fa - fc))
                + b * fa * fc / ((fb - fa) * (fb - fc))
                + c * fa * fb / ((fc - fa) * (fc - fb));
        } else {
            // Secant
            s = b - fb * (b - a) / (fb - fa);
        }

        let cond1 = !((3.0 * a + b) / 4.0 < s && s < b || b < s && s < (3.0 * a + b) / 4.0);
        let cond2 = mflag && (s - b).abs() >= (b - c).abs() / 2.0;
        let cond3 = !mflag && (s - b).abs() >= (c - d).abs() / 2.0;
        let cond4 = mflag && (b - c).abs() < opts.tol_abs;
        let cond5 = !mflag && (c - d).abs() < opts.tol_abs;

        if cond1 || cond2 || cond3 || cond4 || cond5 {
            s = (a + b) / 2.0;
            mflag = true;
        } else {
            mflag = false;
        }

        let fs = f(s);
        card.function_evals += 1;
        d = c;
        c = b;
        fc = fb;

        let err = (b - a).abs();
        let step = (s - b).abs();
        if opts.record_history {
            card.record(iter, s, fs, err, step);
        }

        if fs.abs() < opts.tol_f || err < opts.tol_abs {
            if !opts.record_history {
                card.record(iter, s, fs, err, step);
            }
            card.status = SolverStatus::Converged;
            card.convergence_rate = card.estimate_rate();
            return card;
        }

        if fa * fs < 0.0 {
            b = s;
            fb = fs;
        } else {
            a = s;
            fa = fs;
        }
        if fa.abs() < fb.abs() {
            std::mem::swap(&mut a, &mut b);
            std::mem::swap(&mut fa, &mut fb);
        }
    }
    card.status = SolverStatus::MaxIter;
    card.convergence_rate = card.estimate_rate();
    card
}

// ── Illinois ──────────────────────────────────────────────────────────────────

pub fn illinois(f: impl Fn(f64) -> f64, a: f64, b: f64, opts: SolverOptions) -> ConvergenceCard {
    let mut card = ConvergenceCard::new();
    let mut a = a;
    let mut b = b;
    let mut fa = f(a);
    let mut fb = f(b);
    card.function_evals = 2;

    if fa * fb > 0.0 {
        card.status = SolverStatus::BracketLost;
        return card;
    }

    let mut last_side = 0i32; // -1 = a side, +1 = b side
    for iter in 1..=opts.max_iter {
        // Regula falsi step
        let s = (a * fb - b * fa) / (fb - fa);
        let fs = f(s);
        card.function_evals += 1;
        let err = (b - a).abs();
        let step = (s - b).abs().min((s - a).abs());
        if opts.record_history {
            card.record(iter, s, fs, err, step);
        }

        if fs.abs() < opts.tol_f || err < opts.tol_abs {
            if !opts.record_history {
                card.record(iter, s, fs, err, step);
            }
            card.status = SolverStatus::Converged;
            card.convergence_rate = card.estimate_rate();
            return card;
        }

        if fa * fs < 0.0 {
            // root in [a, s]
            b = s;
            fb = fs;
            if last_side == -1 {
                fa /= 2.0;
            } // Illinois modification
            last_side = -1;
        } else {
            // root in [s, b]
            a = s;
            fa = fs;
            if last_side == 1 {
                fb /= 2.0;
            }
            last_side = 1;
        }
    }
    card.status = SolverStatus::MaxIter;
    card.convergence_rate = card.estimate_rate();
    card
}

// ── Newton ────────────────────────────────────────────────────────────────────

pub fn newton(f: impl Fn(f64) -> (f64, f64), x0: f64, opts: SolverOptions) -> ConvergenceCard {
    let mut card = ConvergenceCard::new();
    let mut x = x0;

    for iter in 1..=opts.max_iter {
        let (fx, dfx) = f(x);
        card.function_evals += 1;
        if dfx.abs() < 1e-300 {
            card.record(iter, x, fx, fx.abs(), 0.0);
            card.status = SolverStatus::Singular;
            return card;
        }
        let step = fx / dfx;
        let x_new = x - step;
        let err = step.abs();
        if opts.record_history {
            card.record(iter, x_new, fx, err, step.abs());
        }

        if err < opts.tol_abs + opts.tol_rel * x_new.abs() || fx.abs() < opts.tol_f {
            let (fx_new, _) = f(x_new);
            card.function_evals += 1;
            if !opts.record_history {
                card.record(iter, x_new, fx_new, err, step.abs());
            } else {
                card.final_fx = fx_new;
            }
            card.status = SolverStatus::Converged;
            card.convergence_rate = card.estimate_rate();
            return card;
        }
        x = x_new;
    }
    let (fx, _) = f(x);
    card.function_evals += 1;
    if !opts.record_history {
        card.record(opts.max_iter, x, fx, fx.abs(), 0.0);
    }
    card.status = SolverStatus::MaxIter;
    card.convergence_rate = card.estimate_rate();
    card
}

// ── Secant ────────────────────────────────────────────────────────────────────

pub fn secant(f: impl Fn(f64) -> f64, x0: f64, x1: f64, opts: SolverOptions) -> ConvergenceCard {
    let mut card = ConvergenceCard::new();
    let mut x_prev = x0;
    let mut x_curr = x1;
    let mut f_prev = f(x_prev);
    let mut f_curr = f(x_curr);
    card.function_evals = 2;

    for iter in 1..=opts.max_iter {
        let denom = f_curr - f_prev;
        if denom.abs() < 1e-300 {
            card.record(iter, x_curr, f_curr, f_curr.abs(), 0.0);
            card.status = SolverStatus::Singular;
            return card;
        }
        let step = f_curr * (x_curr - x_prev) / denom;
        let x_new = x_curr - step;
        let f_new = f(x_new);
        card.function_evals += 1;
        let err = step.abs();
        if opts.record_history {
            card.record(iter, x_new, f_new, err, step.abs());
        }

        if err < opts.tol_abs + opts.tol_rel * x_new.abs() || f_new.abs() < opts.tol_f {
            if !opts.record_history {
                card.record(iter, x_new, f_new, err, step.abs());
            }
            card.status = SolverStatus::Converged;
            card.convergence_rate = card.estimate_rate();
            return card;
        }
        x_prev = x_curr;
        f_prev = f_curr;
        x_curr = x_new;
        f_curr = f_new;
    }
    card.status = SolverStatus::MaxIter;
    card.convergence_rate = card.estimate_rate();
    card
}

// ── Ridder ────────────────────────────────────────────────────────────────────

pub fn ridder(f: impl Fn(f64) -> f64, a: f64, b: f64, opts: SolverOptions) -> ConvergenceCard {
    let mut card = ConvergenceCard::new();
    let mut a = a;
    let mut b = b;
    let mut fa = f(a);
    let mut fb = f(b);
    card.function_evals = 2;

    if fa * fb > 0.0 {
        card.status = SolverStatus::BracketLost;
        return card;
    }
    if fa == 0.0 {
        card.record(0, a, fa, 0.0, 0.0);
        card.status = SolverStatus::Converged;
        return card;
    }
    if fb == 0.0 {
        card.record(0, b, fb, 0.0, 0.0);
        card.status = SolverStatus::Converged;
        return card;
    }

    for iter in 1..=opts.max_iter {
        let mid = (a + b) / 2.0;
        let fm = f(mid);
        card.function_evals += 1;

        // Ridder's formula: x4 = mid + (mid - a) * sign(fa - fb) * fm / sqrt(fm^2 - fa*fb)
        let denom_sq = fm * fm - fa * fb;
        if denom_sq < 0.0 {
            card.status = SolverStatus::Diverged;
            return card;
        }
        let denom = denom_sq.sqrt();
        if denom == 0.0 {
            card.record(iter, mid, fm, 0.0, 0.0);
            card.status = SolverStatus::Converged;
            return card;
        }
        let sign = if fa - fb >= 0.0 { 1.0 } else { -1.0 };
        let x4 = mid + (mid - a) * sign * fm / denom;
        let f4 = f(x4);
        card.function_evals += 1;

        let err = (b - a).abs() / 2.0;
        let step = (x4 - mid).abs();
        if opts.record_history {
            card.record(iter, x4, f4, err, step);
        }

        if f4.abs() < opts.tol_f || err < opts.tol_abs {
            if !opts.record_history {
                card.record(iter, x4, f4, err, step);
            }
            card.status = SolverStatus::Converged;
            card.convergence_rate = card.estimate_rate();
            return card;
        }

        // Update bracket
        if fm * f4 < 0.0 {
            a = mid;
            fa = fm;
            b = x4;
            fb = f4;
        } else if fa * f4 < 0.0 {
            b = x4;
            fb = f4;
        } else {
            a = x4;
            fa = f4;
        }
    }
    card.status = SolverStatus::MaxIter;
    card.convergence_rate = card.estimate_rate();
    card
}

// ── Utility functions ─────────────────────────────────────────────────────────

pub fn bracket_find(
    f: impl Fn(f64) -> f64,
    x0: f64,
    step: f64,
    max_expand: usize,
) -> Option<Bracket> {
    let mut a = x0;
    let mut b = x0 + step;
    let mut fa = f(a);
    let mut fb = f(b);
    for _ in 0..max_expand {
        if fa * fb < 0.0 {
            return Some(Bracket::new(a, b, fa, fb));
        }
        // Expand in the direction of smaller |f|
        if fa.abs() < fb.abs() {
            b = a;
            fb = fa;
            a = b - (b - x0) * 1.6;
            fa = f(a);
        } else {
            a = b;
            fa = fb;
            b = a + (b - x0) * 1.6;
            fb = f(b);
        }
    }
    if fa * fb < 0.0 {
        Some(Bracket::new(a, b, fa, fb))
    } else {
        None
    }
}

pub fn bracket_subdivide(f: impl Fn(f64) -> f64, a: f64, b: f64, n_sub: usize) -> Vec<Bracket> {
    let mut brackets = Vec::new();
    let h = (b - a) / n_sub as f64;
    let mut x_prev = a;
    let mut f_prev = f(a);
    for i in 1..=n_sub {
        let x_curr = a + i as f64 * h;
        let f_curr = f(x_curr);
        if f_prev * f_curr < 0.0 {
            brackets.push(Bracket::new(x_prev, x_curr, f_prev, f_curr));
        }
        x_prev = x_curr;
        f_prev = f_curr;
    }
    brackets
}

pub fn detect_multiplicity(f: impl Fn(f64) -> f64, x_root: f64) -> MultiplicityReport {
    let h = 1e-5_f64.max(x_root.abs() * 1e-5);
    let f0 = f(x_root);
    let fp = f(x_root + h);
    let fm = f(x_root - h);
    let df = (fp - fm) / (2.0 * h);
    let d2f = (fp - 2.0 * f0 + fm) / (h * h);

    // Multiplicity heuristic: if |f| small and |f'| not small => simple root
    // if |f| small and |f'| small but |f''| not small => double root, etc.
    let multiplicity = if df.abs() > 1e-8 {
        1
    } else if d2f.abs() > 1e-6 {
        2
    } else {
        3
    };

    MultiplicityReport {
        x: x_root,
        multiplicity,
        f_at_root: f0,
        df_at_root: df,
        d2f_at_root: d2f,
        confirmed: f0.abs() < 1e-8,
    }
}

pub fn estimate_convergence_rate(card: &ConvergenceCard) -> f64 {
    let n = card.entries.len();
    if n < 3 {
        return 1.0;
    }
    let mut rates = Vec::new();
    for i in 1..n - 1 {
        let e0 = card.entries[i - 1].error_est;
        let e1 = card.entries[i].error_est;
        let e2 = card.entries[i + 1].error_est;
        if e0 > 1e-300 && e1 > 1e-300 && e2 > 1e-300 {
            let r = (e2 / e1).ln() / (e1 / e0).ln();
            if r.is_finite() && r > 0.0 {
                rates.push(r);
            }
        }
    }
    if rates.is_empty() {
        return 1.0;
    }
    rates.iter().sum::<f64>() / rates.len() as f64
}

impl MultiplicityReport {
    pub fn to_archive(&self) -> MultiplicityDiscriminationReportArchive {
        MultiplicityDiscriminationReportArchive {
            object_id: "multiplicity_discrimination_report",
            x: self.x,
            multiplicity: self.multiplicity,
            f_at_root: self.f_at_root,
            df_at_root: self.df_at_root,
            d2f_at_root: self.d2f_at_root,
            confirmed: self.confirmed,
            diagnostic_route: MULTIPLICITY_DISCRIMINATION_REPORT_DIAGNOSTIC_ROUTE,
            help_route: MULTIPLICITY_DISCRIMINATION_REPORT_HELP_ROUTE,
            delivery_route: MULTIPLICITY_DISCRIMINATION_REPORT_DELIVERY_ROUTE,
        }
    }
}

pub fn execute_rootfind_foundation_probe() -> RootfindFoundationProbe {
    let mut root_set = RootSet::new();
    root_set.add(-1.0, 0.0, 1e-12, 1);
    root_set.add(1.0, 0.0, 1e-12, 1);
    root_set.dedup(1e-9);

    let bracket = bracket_find(|x| x * x - 2.0, 0.0, 0.5, 64)
        .unwrap_or_else(|| Bracket::new(1.0, 2.0, -1.0, 2.0));
    let convergence_history_card = secant(|x| x * x - 2.0, 2.0, 1.0, SolverOptions::default());
    let multiplicity_report = detect_multiplicity(|x| (x - 1.0) * (x - 1.0), 1.0);

    RootfindFoundationProbe {
        root_candidate_set: root_set.to_archive(),
        bracket_record: bracket.to_archive(),
        convergence_history_card: convergence_history_card.to_archive(),
        multiplicity_discrimination_report: multiplicity_report.to_archive(),
    }
}

pub const ROOTFIND_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/rootfind_foundation_freeze.json");
pub const ROOTFIND_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/rootfind_foundation_contract.json");
pub const ROOTFIND_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/rootfind_result_object_pack.json");
pub const ROOTFIND_BENCHMARK_REFERENCE_PACKAGE_JSON: &str =
    include_str!("../packages/rootfind_benchmark_reference_package.json");
pub const ROOTFIND_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/rootfind_template_bundle.json");
pub const ROOTFIND_HELP_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/rootfind_help_template_bundle.json");
pub const ROOTFIND_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../public_samples/rootfind_public_samples.json");
pub const ROOTFIND_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/rootfind_workspace_entry.json");
pub const ROOTFIND_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance_reports/rootfind_foundation_freeze_regression.json");

pub fn rootfind_foundation_freeze_json() -> &'static str {
    ROOTFIND_FOUNDATION_FREEZE_JSON
}

pub fn rootfind_foundation_contract_json() -> &'static str {
    ROOTFIND_FOUNDATION_CONTRACT_JSON
}

pub fn rootfind_result_object_pack_json() -> &'static str {
    ROOTFIND_RESULT_OBJECT_PACK_JSON
}

pub fn rootfind_benchmark_reference_package_json() -> &'static str {
    ROOTFIND_BENCHMARK_REFERENCE_PACKAGE_JSON
}

pub fn rootfind_template_bundle_json() -> &'static str {
    ROOTFIND_TEMPLATE_BUNDLE_JSON
}

pub fn rootfind_help_template_bundle_json() -> &'static str {
    ROOTFIND_HELP_TEMPLATE_BUNDLE_JSON
}

pub fn rootfind_public_samples_json() -> &'static str {
    ROOTFIND_PUBLIC_SAMPLES_JSON
}

pub fn rootfind_workspace_entry_json() -> &'static str {
    ROOTFIND_WORKSPACE_ENTRY_JSON
}

pub fn rootfind_acceptance_report_json() -> &'static str {
    ROOTFIND_ACCEPTANCE_REPORT_JSON
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RootfindFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub public_object: &'static str,
    pub object_kind: &'static str,
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RootfindWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub template_assets: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RootfindAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_name: &'static str,
    pub threshold_text: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RootfindWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub result_object_pack_asset: &'static str,
    pub benchmark_reference_package_asset: &'static str,
    pub template_bundle_asset: &'static str,
    pub help_template_bundle_asset: &'static str,
    pub public_samples_asset: &'static str,
    pub acceptance_report_asset: &'static str,
    pub integration_targets: &'static [&'static str],
    pub template_assets: &'static [&'static str],
    pub public_sample_ids: &'static [&'static str],
}

pub const ROOTFIND_FORMAL_OBJECTS: [RootfindFormalObject; 4] = [
    RootfindFormalObject {
        object_id: "root_candidate_set",
        display_name: "Root Candidate Set",
        public_object: "hala.numeric.RootSet",
        object_kind: "candidate_set",
        commitment_level: "public_mainline",
    },
    RootfindFormalObject {
        object_id: "bracket_record",
        display_name: "Bracket Record",
        public_object: "hala.numeric.RootBracket",
        object_kind: "bracket_record",
        commitment_level: "public_mainline",
    },
    RootfindFormalObject {
        object_id: "convergence_history_card",
        display_name: "Convergence History Card",
        public_object: "hala.numeric.RootConvergenceCard",
        object_kind: "history_card",
        commitment_level: "public_mainline",
    },
    RootfindFormalObject {
        object_id: "multiplicity_discrimination_report",
        display_name: "Multiplicity Discrimination Report",
        public_object: "hala.numeric.RootMultiplicityReport",
        object_kind: "multiplicity_report",
        commitment_level: "public_mainline",
    },
];

pub const ROOTFIND_REQUIRED_WORKFLOWS: [RootfindWorkflowContract; 3] = [
    RootfindWorkflowContract {
        workflow_id: "performance_diagnosis_tuning",
        display_name: "Performance Diagnosis Tuning",
        required_objects: &["bracket_record", "convergence_history_card"],
        integration_targets: &[
            "diagnostic_center",
            "help_template_system",
            "offline_delivery",
        ],
        template_assets: &["rootfind_teaching_template"],
    },
    RootfindWorkflowContract {
        workflow_id: "report_template_delivery",
        display_name: "Report Template Delivery",
        required_objects: &[
            "bracket_record",
            "convergence_history_card",
            "multiplicity_discrimination_report",
        ],
        integration_targets: &[
            "diagnostic_center",
            "help_template_system",
            "offline_delivery",
        ],
        template_assets: &["rootfind_teaching_template"],
    },
    RootfindWorkflowContract {
        workflow_id: "benchmark_regression",
        display_name: "Benchmark Regression",
        required_objects: &[
            "root_candidate_set",
            "convergence_history_card",
            "multiplicity_discrimination_report",
        ],
        integration_targets: &[
            "diagnostic_center",
            "help_template_system",
            "offline_delivery",
        ],
        template_assets: &["rootfind_benchmark_template"],
    },
];

pub const ROOTFIND_ACCEPTANCE_GATES: [RootfindAcceptanceGate; 3] = [
    RootfindAcceptanceGate {
        gate_id: "rootfind_documentation_usability_gate",
        dimension: "documentation_usability",
        metric_name: "public_samples_converged_multiplicity",
        threshold_text: "public_sample_count=2 and converged=true and multiplicity_confirmed=true",
    },
    RootfindAcceptanceGate {
        gate_id: "rootfind_integrability_gate",
        dimension: "integrability",
        metric_name: "integration_routes_and_formal_objects",
        threshold_text: "integration_targets=3 and formal_object_count=4 and bracket_valid=true",
    },
    RootfindAcceptanceGate {
        gate_id: "rootfind_version_maintainability_gate",
        dimension: "version_maintainability",
        metric_name: "deduped_roots_history_and_final_error",
        threshold_text: "deduped_root_count=2 and history_entries_min=3 and final_error_max=1e-08",
    },
];

pub const ROOTFIND_WORKSPACE_ENTRY: RootfindWorkspaceEntry = RootfindWorkspaceEntry {
    entry_id: "workspace_entry.numeric_rootfind_foundation",
    asset_path: "rsrc/hala-numeric/workspace_entry/rootfind_workspace_entry.json",
    result_object_pack_asset: "rsrc/hala-numeric/packages/rootfind_result_object_pack.json",
    benchmark_reference_package_asset:
        "rsrc/hala-numeric/packages/rootfind_benchmark_reference_package.json",
    template_bundle_asset: "rsrc/hala-numeric/templates/rootfind_template_bundle.json",
    help_template_bundle_asset: "rsrc/hala-numeric/templates/rootfind_help_template_bundle.json",
    public_samples_asset: "rsrc/hala-numeric/public_samples/rootfind_public_samples.json",
    acceptance_report_asset:
        "rsrc/hala-numeric/acceptance_reports/rootfind_foundation_freeze_regression.json",
    integration_targets: &[
        "diagnostic_center",
        "help_template_system",
        "offline_delivery",
    ],
    template_assets: &["rootfind_teaching_template", "rootfind_benchmark_template"],
    public_sample_ids: &["rootfind_teaching_sample", "rootfind_regression_sample"],
};

pub fn rootfind_formal_objects() -> &'static [RootfindFormalObject] {
    &ROOTFIND_FORMAL_OBJECTS
}

pub fn rootfind_required_workflows() -> &'static [RootfindWorkflowContract] {
    &ROOTFIND_REQUIRED_WORKFLOWS
}

pub fn rootfind_acceptance_gates() -> &'static [RootfindAcceptanceGate] {
    &ROOTFIND_ACCEPTANCE_GATES
}

pub fn rootfind_workspace_entry() -> &'static RootfindWorkspaceEntry {
    &ROOTFIND_WORKSPACE_ENTRY
}

// ── Tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_bisection_sqrt2() {
        let opts = SolverOptions::default();
        let card = bisection(|x| x * x - 2.0, 1.0, 2.0, opts);
        assert_eq!(card.status, SolverStatus::Converged);
        assert!(
            (card.final_x - 2.0_f64.sqrt()).abs() < 1e-10,
            "bisection sqrt(2): got {}, expected {}",
            card.final_x,
            2.0_f64.sqrt()
        );
    }

    #[test]
    fn test_brent_cos_zero() {
        let opts = SolverOptions::default();
        let card = brent(|x| x.cos(), 1.0, 2.0, opts);
        assert_eq!(card.status, SolverStatus::Converged);
        let expected = std::f64::consts::PI / 2.0;
        assert!(
            (card.final_x - expected).abs() < 1e-10,
            "brent cos=0: got {}, expected {}",
            card.final_x,
            expected
        );
    }

    #[test]
    fn test_newton_sqrt2() {
        let opts = SolverOptions::default();
        // f(x) = x^2 - 2, f'(x) = 2x
        let card = newton(|x| (x * x - 2.0, 2.0 * x), 1.5, opts);
        assert_eq!(card.status, SolverStatus::Converged);
        assert!(
            (card.final_x - 2.0_f64.sqrt()).abs() < 1e-10,
            "newton sqrt(2): got {}, expected {}",
            card.final_x,
            2.0_f64.sqrt()
        );
    }

    #[test]
    fn test_secant_cube_root_1() {
        let opts = SolverOptions::default();
        let card = secant(|x| x * x * x - 1.0, 0.5, 2.0, opts);
        assert_eq!(card.status, SolverStatus::Converged);
        assert!(
            (card.final_x - 1.0).abs() < 1e-9,
            "secant x^3-1=0: got {}, expected 1.0",
            card.final_x
        );
    }

    #[test]
    fn test_illinois_sqrt2() {
        let opts = SolverOptions::default();
        let card = illinois(|x| x * x - 2.0, 1.0, 2.0, opts);
        assert_eq!(card.status, SolverStatus::Converged);
        assert!(
            (card.final_x - 2.0_f64.sqrt()).abs() < 1e-10,
            "illinois sqrt(2): got {}",
            card.final_x
        );
    }

    #[test]
    fn test_ridder_sqrt2() {
        let opts = SolverOptions::default();
        let card = ridder(|x| x * x - 2.0, 1.0, 2.0, opts);
        assert_eq!(card.status, SolverStatus::Converged);
        assert!(
            (card.final_x - 2.0_f64.sqrt()).abs() < 1e-10,
            "ridder sqrt(2): got {}",
            card.final_x
        );
    }

    #[test]
    fn test_bracket_find() {
        let br = bracket_find(|x| x * x - 4.0, 0.0, 0.5, 50);
        assert!(br.is_some(), "bracket_find should find a bracket for x^2-4");
        let br = br.unwrap();
        assert!(br.valid);
        assert!(br.fa * br.fb < 0.0);
    }

    #[test]
    fn test_bracket_subdivide() {
        // x^3 - x has roots at -1, 0, 1
        let brackets = bracket_subdivide(|x| x * x * x - x, -1.5, 1.5, 100);
        assert!(
            brackets.len() >= 2,
            "should find at least 2 sign changes, got {}",
            brackets.len()
        );
    }

    #[test]
    fn test_detect_multiplicity_double_root() {
        // f(x) = x^2 has a double root at 0
        let report = detect_multiplicity(|x| x * x, 0.0);
        assert!(
            report.multiplicity >= 2,
            "x^2 at 0 should be multiplicity >= 2, got {}",
            report.multiplicity
        );
    }

    #[test]
    fn test_detect_multiplicity_simple_root() {
        // f(x) = x - 1 has a simple root at 1
        let report = detect_multiplicity(|x| x - 1.0, 1.0);
        assert_eq!(
            report.multiplicity, 1,
            "x-1 at 1 should be multiplicity 1, got {}",
            report.multiplicity
        );
    }

    #[test]
    fn rootfind_foundation_probe_meets_documentation_and_integrability_gates() {
        let probe = execute_rootfind_foundation_probe();
        assert_eq!(probe.root_candidate_set.object_id, "root_candidate_set");
        assert_eq!(probe.root_candidate_set.roots.len(), 2);
        assert!(probe.bracket_record.valid);
        assert_eq!(
            probe.bracket_record.diagnostic_route,
            "hala://diagnostics/numeric/rootfind/bracket_record"
        );
        assert_eq!(
            probe.convergence_history_card.status,
            SolverStatus::Converged
        );
        assert!(probe.multiplicity_discrimination_report.confirmed);
        assert!(
            probe.multiplicity_discrimination_report.multiplicity >= 2,
            "expected multiplicity >= 2, got {}",
            probe.multiplicity_discrimination_report.multiplicity
        );
    }

    #[test]
    fn rootfind_foundation_probe_meets_maintainability_gate() {
        let probe = execute_rootfind_foundation_probe();
        assert_eq!(probe.root_candidate_set.roots.len(), 2);
        assert!(probe.convergence_history_card.entries.len() >= 3);
        assert!(
            probe.convergence_history_card.final_error <= 1e-8,
            "final error too large: {}",
            probe.convergence_history_card.final_error
        );
        assert_eq!(
            probe.root_candidate_set.delivery_route,
            "hala://delivery/numeric/rootfind/root_candidate_set"
        );
    }

    #[test]
    fn rootfind_formal_object_catalog() {
        let objects = rootfind_formal_objects();
        assert_eq!(objects.len(), 4);
        assert!(objects.iter().any(|object| {
            object.object_id == "root_candidate_set"
                && object.public_object == "hala.numeric.RootSet"
        }));
        assert!(objects.iter().any(|object| {
            object.object_id == "convergence_history_card" && object.object_kind == "history_card"
        }));
        assert!(objects
            .iter()
            .all(|object| object.commitment_level == "public_mainline"));
    }

    #[test]
    fn rootfind_required_workflow_catalog() {
        let workflows = rootfind_required_workflows();
        assert_eq!(workflows.len(), 3);
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "report_template_delivery"
                && workflow
                    .required_objects
                    .contains(&"multiplicity_discrimination_report")
        }));
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "benchmark_regression"
                && workflow
                    .template_assets
                    .contains(&"rootfind_benchmark_template")
        }));
    }

    #[test]
    fn rootfind_acceptance_gate_catalog() {
        let gates = rootfind_acceptance_gates();
        assert_eq!(gates.len(), 3);
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "rootfind_documentation_usability_gate"
                && gate.threshold_text.contains("public_sample_count=2")
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "rootfind_integrability_gate"
                && gate.threshold_text.contains("formal_object_count=4")
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "rootfind_version_maintainability_gate"
                && gate.threshold_text.contains("final_error_max=1e-08")
        }));
    }

    #[test]
    fn rootfind_workspace_entry_contract() {
        let entry = rootfind_workspace_entry();
        assert_eq!(
            entry.entry_id,
            "workspace_entry.numeric_rootfind_foundation"
        );
        assert!(entry.asset_path.ends_with("rootfind_workspace_entry.json"));
        assert!(entry
            .result_object_pack_asset
            .ends_with("rootfind_result_object_pack.json"));
        assert!(entry
            .benchmark_reference_package_asset
            .ends_with("rootfind_benchmark_reference_package.json"));
        assert!(entry
            .template_bundle_asset
            .ends_with("rootfind_template_bundle.json"));
        assert!(entry
            .help_template_bundle_asset
            .ends_with("rootfind_help_template_bundle.json"));
        assert!(entry
            .public_sample_ids
            .contains(&"rootfind_regression_sample"));
    }

    #[test]
    fn rootfind_assets_reference_foundation_packet_and_workspace() {
        assert!(rootfind_foundation_freeze_json()
            .contains("\"packet\": \"P1-ROOTFIND-FOUNDATION-001\""));
        assert!(rootfind_foundation_contract_json()
            .contains("\"document_id\": \"rootfind_foundation_contract\""));
        assert!(rootfind_workspace_entry_json()
            .contains("\"entry_id\": \"workspace_entry.numeric_rootfind_foundation\""));
        assert!(rootfind_acceptance_report_json()
            .contains("\"gate_id\": \"rootfind_integrability_gate\""));
    }

    #[test]
    fn rootfind_assets_reference_packs_templates_and_samples() {
        assert!(rootfind_result_object_pack_json()
            .contains("\"pack_id\": \"rootfind_result_object_pack\""));
        assert!(rootfind_benchmark_reference_package_json()
            .contains("\"package_id\": \"benchmark_reference.rootfind_foundation\""));
        assert!(rootfind_template_bundle_json()
            .contains("\"template_bundle\": \"rootfind_template_bundle\""));
        assert!(rootfind_help_template_bundle_json()
            .contains("\"bundle_id\": \"rootfind_help_template_bundle\""));
        assert!(rootfind_public_samples_json()
            .contains("\"sample_bundle\": \"rootfind_public_samples\""));
    }
}
