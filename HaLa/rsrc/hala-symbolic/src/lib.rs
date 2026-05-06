//! HaLa Symbolic — Symbolic math: expressions, differentiation, simplification,
//! integration, polynomials.
//!
//! Pure-Rust, no external dependencies (std only).

use std::collections::HashMap;
use std::fmt;

pub const HALA_SYMBOLIC_FOUNDATION_PACKET_JSON: &str = include_str!("../foundation_packet.json");
pub const HALA_SYMBOLIC_FIRST_USABLE_PACKET_JSON: &str =
    include_str!("../first_usable_packet.json");
pub const HALA_SYMBOLIC_CROSS_MODULE_PACKET_JSON: &str =
    include_str!("../cross_module_packet.json");
pub const HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_JSON: &str =
    include_str!("../performance_closure_packet.json");
pub const HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_JSON: &str =
    include_str!("../acceptance_reports/foundation_freeze_snapshot.json");
pub const HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_JSON: &str =
    include_str!("../acceptance_reports/foundation_delivery_audit.json");
pub const HALA_SYMBOLIC_WORKSPACE_ENTRY_JSON: &str = include_str!("../workspace_entry.json");
pub const HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_JSON: &str =
    include_str!("../packages/symbolic-result-object-package/shared_binomial_result_object.json");
pub const HALA_SYMBOLIC_RULE_REWRITE_CACHE_JSON: &str =
    include_str!("../packages/rule-and-rewrite-cache-package/rewrite_cache_template.json");
pub const HALA_SYMBOLIC_HYBRID_SAMPLE_JSON: &str = include_str!(
    "../packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json"
);
pub const HALA_SYMBOLIC_TEACHING_SAMPLE_JSON: &str =
    include_str!("../teaching_samples/expression_tree_ir_teaching_sample.json");
pub const HALA_SYMBOLIC_RESEARCH_SAMPLE_JSON: &str =
    include_str!("../research_samples/lexer_parser_reproduction_sample.json");
pub const HALA_SYMBOLIC_HARDWARE_PROFILE_JSON: &str =
    include_str!("../performance_profiles/hardware_promotion_evaluation.json");
pub const HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_JSON: &str =
    include_str!("../capabilities/formal_modeling_domain_capability.json");
pub const HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_JSON: &str =
    include_str!("../capabilities/formal_parser_asset_load_capability.json");
pub const HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_JSON: &str =
    include_str!("../capabilities/formal_rule_strategy_capability.json");

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SymbolicAssetEntry {
    pub name: &'static str,
    pub path: &'static str,
    pub json: &'static str,
}

const HALA_SYMBOLIC_ASSET_REGISTRY: &[SymbolicAssetEntry] = &[
    SymbolicAssetEntry {
        name: "foundation_packet",
        path: "foundation_packet.json",
        json: HALA_SYMBOLIC_FOUNDATION_PACKET_JSON,
    },
    SymbolicAssetEntry {
        name: "first_usable_packet",
        path: "first_usable_packet.json",
        json: HALA_SYMBOLIC_FIRST_USABLE_PACKET_JSON,
    },
    SymbolicAssetEntry {
        name: "cross_module_packet",
        path: "cross_module_packet.json",
        json: HALA_SYMBOLIC_CROSS_MODULE_PACKET_JSON,
    },
    SymbolicAssetEntry {
        name: "performance_closure_packet",
        path: "performance_closure_packet.json",
        json: HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_JSON,
    },
    SymbolicAssetEntry {
        name: "foundation_freeze_snapshot",
        path: "acceptance_reports/foundation_freeze_snapshot.json",
        json: HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_JSON,
    },
    SymbolicAssetEntry {
        name: "foundation_delivery_audit",
        path: "acceptance_reports/foundation_delivery_audit.json",
        json: HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_JSON,
    },
    SymbolicAssetEntry {
        name: "workspace_entry",
        path: "workspace_entry.json",
        json: HALA_SYMBOLIC_WORKSPACE_ENTRY_JSON,
    },
    SymbolicAssetEntry {
        name: "shared_binomial_result_object",
        path: "packages/symbolic-result-object-package/shared_binomial_result_object.json",
        json: HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_JSON,
    },
    SymbolicAssetEntry {
        name: "rewrite_cache_template",
        path: "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json",
        json: HALA_SYMBOLIC_RULE_REWRITE_CACHE_JSON,
    },
    SymbolicAssetEntry {
        name: "hybrid_symbolic_numeric_sample",
        path: "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
        json: HALA_SYMBOLIC_HYBRID_SAMPLE_JSON,
    },
    SymbolicAssetEntry {
        name: "expression_tree_ir_teaching_sample",
        path: "teaching_samples/expression_tree_ir_teaching_sample.json",
        json: HALA_SYMBOLIC_TEACHING_SAMPLE_JSON,
    },
    SymbolicAssetEntry {
        name: "lexer_parser_reproduction_sample",
        path: "research_samples/lexer_parser_reproduction_sample.json",
        json: HALA_SYMBOLIC_RESEARCH_SAMPLE_JSON,
    },
    SymbolicAssetEntry {
        name: "hardware_promotion_evaluation",
        path: "performance_profiles/hardware_promotion_evaluation.json",
        json: HALA_SYMBOLIC_HARDWARE_PROFILE_JSON,
    },
    SymbolicAssetEntry {
        name: "formal_modeling_domain_capability",
        path: "capabilities/formal_modeling_domain_capability.json",
        json: HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_JSON,
    },
    SymbolicAssetEntry {
        name: "formal_parser_asset_load_capability",
        path: "capabilities/formal_parser_asset_load_capability.json",
        json: HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_JSON,
    },
    SymbolicAssetEntry {
        name: "formal_rule_strategy_capability",
        path: "capabilities/formal_rule_strategy_capability.json",
        json: HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_JSON,
    },
];

const HALA_SYMBOLIC_FOUNDATION_ASSET_NAMES: &[&str] = &[
    "foundation_packet",
    "foundation_freeze_snapshot",
    "foundation_delivery_audit",
    "workspace_entry",
    "shared_binomial_result_object",
    "rewrite_cache_template",
    "hybrid_symbolic_numeric_sample",
    "expression_tree_ir_teaching_sample",
    "lexer_parser_reproduction_sample",
    "hardware_promotion_evaluation",
    "formal_modeling_domain_capability",
    "formal_parser_asset_load_capability",
    "formal_rule_strategy_capability",
];

pub fn hala_symbolic_asset_registry() -> &'static [SymbolicAssetEntry] {
    HALA_SYMBOLIC_ASSET_REGISTRY
}

pub fn hala_symbolic_asset_names() -> &'static [&'static str] {
    &[
        "foundation_packet",
        "first_usable_packet",
        "cross_module_packet",
        "performance_closure_packet",
        "foundation_freeze_snapshot",
        "foundation_delivery_audit",
        "workspace_entry",
        "shared_binomial_result_object",
        "rewrite_cache_template",
        "hybrid_symbolic_numeric_sample",
        "expression_tree_ir_teaching_sample",
        "lexer_parser_reproduction_sample",
        "hardware_promotion_evaluation",
        "formal_modeling_domain_capability",
        "formal_parser_asset_load_capability",
        "formal_rule_strategy_capability",
    ]
}

pub fn hala_symbolic_foundation_asset_names() -> &'static [&'static str] {
    HALA_SYMBOLIC_FOUNDATION_ASSET_NAMES
}

pub fn hala_symbolic_asset_entry(name: &str) -> Option<&'static SymbolicAssetEntry> {
    HALA_SYMBOLIC_ASSET_REGISTRY
        .iter()
        .find(|entry| entry.name == name)
}

pub fn hala_symbolic_asset_path(name: &str) -> Option<&'static str> {
    hala_symbolic_asset_entry(name).map(|entry| entry.path)
}

pub fn hala_symbolic_asset_json(name: &str) -> Option<&'static str> {
    hala_symbolic_asset_entry(name).map(|entry| entry.json)
}

pub fn hala_symbolic_foundation_asset_entries() -> Vec<&'static SymbolicAssetEntry> {
    HALA_SYMBOLIC_FOUNDATION_ASSET_NAMES
        .iter()
        .filter_map(|name| hala_symbolic_asset_entry(name))
        .collect()
}

pub fn hala_symbolic_foundation_packet_json() -> &'static str {
    HALA_SYMBOLIC_FOUNDATION_PACKET_JSON
}

pub fn hala_symbolic_first_usable_packet_json() -> &'static str {
    HALA_SYMBOLIC_FIRST_USABLE_PACKET_JSON
}

pub fn hala_symbolic_cross_module_packet_json() -> &'static str {
    HALA_SYMBOLIC_CROSS_MODULE_PACKET_JSON
}

pub fn hala_symbolic_performance_closure_packet_json() -> &'static str {
    HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_JSON
}

pub fn hala_symbolic_foundation_freeze_snapshot_json() -> &'static str {
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_JSON
}

pub fn hala_symbolic_foundation_delivery_audit_json() -> &'static str {
    HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_JSON
}

pub fn hala_symbolic_workspace_entry_json() -> &'static str {
    HALA_SYMBOLIC_WORKSPACE_ENTRY_JSON
}

pub fn hala_symbolic_result_object_package_json() -> &'static str {
    HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_JSON
}

pub fn hala_symbolic_rule_rewrite_cache_json() -> &'static str {
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_JSON
}

pub fn hala_symbolic_hybrid_sample_json() -> &'static str {
    HALA_SYMBOLIC_HYBRID_SAMPLE_JSON
}

pub fn hala_symbolic_teaching_sample_json() -> &'static str {
    HALA_SYMBOLIC_TEACHING_SAMPLE_JSON
}

pub fn hala_symbolic_research_sample_json() -> &'static str {
    HALA_SYMBOLIC_RESEARCH_SAMPLE_JSON
}

pub fn hala_symbolic_hardware_profile_json() -> &'static str {
    HALA_SYMBOLIC_HARDWARE_PROFILE_JSON
}

pub fn hala_symbolic_formal_modeling_domain_capability_json() -> &'static str {
    HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_JSON
}

pub fn hala_symbolic_formal_parser_asset_load_capability_json() -> &'static str {
    HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_JSON
}

pub fn hala_symbolic_formal_rule_strategy_capability_json() -> &'static str {
    HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_JSON
}

// ── Expression tree ──

/// A symbolic mathematical expression.
#[derive(Clone, Debug, PartialEq)]
pub enum Expr {
    Num(f64),
    Var(String),
    Add(Box<Expr>, Box<Expr>),
    Sub(Box<Expr>, Box<Expr>),
    Mul(Box<Expr>, Box<Expr>),
    Div(Box<Expr>, Box<Expr>),
    Pow(Box<Expr>, Box<Expr>),
    Neg(Box<Expr>),
    Sin(Box<Expr>),
    Cos(Box<Expr>),
    Exp(Box<Expr>),
    Ln(Box<Expr>),
    Sqrt(Box<Expr>),
}

impl Expr {
    pub fn num(v: f64) -> Self {
        Expr::Num(v)
    }
    pub fn var(name: &str) -> Self {
        Expr::Var(name.to_string())
    }
    pub fn add(a: Expr, b: Expr) -> Self {
        Expr::Add(Box::new(a), Box::new(b))
    }
    pub fn sub(a: Expr, b: Expr) -> Self {
        Expr::Sub(Box::new(a), Box::new(b))
    }
    pub fn mul(a: Expr, b: Expr) -> Self {
        Expr::Mul(Box::new(a), Box::new(b))
    }
    pub fn div(a: Expr, b: Expr) -> Self {
        Expr::Div(Box::new(a), Box::new(b))
    }
    pub fn pow(a: Expr, b: Expr) -> Self {
        Expr::Pow(Box::new(a), Box::new(b))
    }
    pub fn neg(a: Expr) -> Self {
        Expr::Neg(Box::new(a))
    }
    pub fn sin(a: Expr) -> Self {
        Expr::Sin(Box::new(a))
    }
    pub fn cos(a: Expr) -> Self {
        Expr::Cos(Box::new(a))
    }
    pub fn exp(a: Expr) -> Self {
        Expr::Exp(Box::new(a))
    }
    pub fn ln(a: Expr) -> Self {
        Expr::Ln(Box::new(a))
    }
    pub fn sqrt(a: Expr) -> Self {
        Expr::Sqrt(Box::new(a))
    }

    pub fn eval(&self, vars: &HashMap<String, f64>) -> Result<f64, String> {
        match self {
            Expr::Num(v) => Ok(*v),
            Expr::Var(name) => vars
                .get(name)
                .copied()
                .ok_or(format!("Undefined: {}", name)),
            Expr::Add(a, b) => Ok(a.eval(vars)? + b.eval(vars)?),
            Expr::Sub(a, b) => Ok(a.eval(vars)? - b.eval(vars)?),
            Expr::Mul(a, b) => Ok(a.eval(vars)? * b.eval(vars)?),
            Expr::Div(a, b) => Ok(a.eval(vars)? / b.eval(vars)?),
            Expr::Pow(a, b) => Ok(a.eval(vars)?.powf(b.eval(vars)?)),
            Expr::Neg(a) => Ok(-a.eval(vars)?),
            Expr::Sin(a) => Ok(a.eval(vars)?.sin()),
            Expr::Cos(a) => Ok(a.eval(vars)?.cos()),
            Expr::Exp(a) => Ok(a.eval(vars)?.exp()),
            Expr::Ln(a) => Ok(a.eval(vars)?.ln()),
            Expr::Sqrt(a) => Ok(a.eval(vars)?.sqrt()),
        }
    }

    pub fn diff(&self, var: &str) -> Expr {
        match self {
            Expr::Num(_) => Expr::num(0.0),
            Expr::Var(name) => {
                if name == var {
                    Expr::num(1.0)
                } else {
                    Expr::num(0.0)
                }
            }
            Expr::Add(a, b) => Expr::add(a.diff(var), b.diff(var)),
            Expr::Sub(a, b) => Expr::sub(a.diff(var), b.diff(var)),
            Expr::Mul(a, b) => Expr::add(
                Expr::mul(a.diff(var), *b.clone()),
                Expr::mul(*a.clone(), b.diff(var)),
            ),
            Expr::Div(a, b) => Expr::div(
                Expr::sub(
                    Expr::mul(a.diff(var), *b.clone()),
                    Expr::mul(*a.clone(), b.diff(var)),
                ),
                Expr::mul(*b.clone(), *b.clone()),
            ),
            Expr::Pow(base, exp) => {
                // d/dx [f^g] = f^g * (g' * ln(f) + g * f'/f)
                if let Expr::Num(n) = exp.as_ref() {
                    // Simple power rule: n * f^(n-1) * f'
                    Expr::mul(
                        Expr::mul(Expr::num(*n), Expr::pow(*base.clone(), Expr::num(n - 1.0))),
                        base.diff(var),
                    )
                } else {
                    Expr::mul(
                        Expr::pow(*base.clone(), *exp.clone()),
                        Expr::add(
                            Expr::mul(exp.diff(var), Expr::ln(*base.clone())),
                            Expr::mul(*exp.clone(), Expr::div(base.diff(var), *base.clone())),
                        ),
                    )
                }
            }
            Expr::Neg(a) => Expr::neg(a.diff(var)),
            Expr::Sin(a) => Expr::mul(Expr::cos(*a.clone()), a.diff(var)),
            Expr::Cos(a) => Expr::neg(Expr::mul(Expr::sin(*a.clone()), a.diff(var))),
            Expr::Exp(a) => Expr::mul(Expr::exp(*a.clone()), a.diff(var)),
            Expr::Ln(a) => Expr::div(a.diff(var), *a.clone()),
            // d/dx sqrt(f) = f' / (2 * sqrt(f))
            Expr::Sqrt(a) => Expr::div(
                a.diff(var),
                Expr::mul(Expr::num(2.0), Expr::sqrt(*a.clone())),
            ),
        }
    }

    pub fn simplify(&self) -> Expr {
        match self {
            Expr::Add(a, b) => {
                let a = a.simplify();
                let b = b.simplify();
                match (&a, &b) {
                    (Expr::Num(x), _) if *x == 0.0 => b,
                    (_, Expr::Num(x)) if *x == 0.0 => a,
                    (Expr::Num(x), Expr::Num(y)) => Expr::num(x + y),
                    _ => Expr::add(a, b),
                }
            }
            Expr::Sub(a, b) => {
                let a = a.simplify();
                let b = b.simplify();
                match (&a, &b) {
                    (_, Expr::Num(x)) if *x == 0.0 => a,
                    (Expr::Num(x), Expr::Num(y)) => Expr::num(x - y),
                    _ if a == b => Expr::num(0.0),
                    _ => Expr::sub(a, b),
                }
            }
            Expr::Mul(a, b) => {
                let a = a.simplify();
                let b = b.simplify();
                match (&a, &b) {
                    (Expr::Num(x), _) if *x == 0.0 => Expr::num(0.0),
                    (_, Expr::Num(x)) if *x == 0.0 => Expr::num(0.0),
                    (Expr::Num(x), _) if *x == 1.0 => b,
                    (_, Expr::Num(x)) if *x == 1.0 => a,
                    (Expr::Num(x), Expr::Num(y)) => Expr::num(x * y),
                    _ => Expr::mul(a, b),
                }
            }
            Expr::Div(a, b) => {
                let a = a.simplify();
                let b = b.simplify();
                match (&a, &b) {
                    (Expr::Num(x), _) if *x == 0.0 => Expr::num(0.0),
                    (_, Expr::Num(x)) if *x == 1.0 => a,
                    (Expr::Num(x), Expr::Num(y)) => Expr::num(x / y),
                    _ if a == b => Expr::num(1.0),
                    _ => Expr::div(a, b),
                }
            }
            Expr::Pow(a, b) => {
                let a = a.simplify();
                let b = b.simplify();
                match (&a, &b) {
                    (_, Expr::Num(x)) if *x == 0.0 => Expr::num(1.0),
                    (_, Expr::Num(x)) if *x == 1.0 => a,
                    _ => Expr::pow(a, b),
                }
            }
            Expr::Neg(a) => {
                let a = a.simplify();
                match &a {
                    Expr::Num(x) => Expr::num(-x),
                    Expr::Neg(inner) => *inner.clone(),
                    _ => Expr::neg(a),
                }
            }
            _ => self.clone(),
        }
    }

    pub fn contains_var(&self, var: &str) -> bool {
        match self {
            Expr::Var(name) => name == var,
            Expr::Num(_) => false,
            Expr::Add(a, b)
            | Expr::Sub(a, b)
            | Expr::Mul(a, b)
            | Expr::Div(a, b)
            | Expr::Pow(a, b) => a.contains_var(var) || b.contains_var(var),
            Expr::Neg(a)
            | Expr::Sin(a)
            | Expr::Cos(a)
            | Expr::Exp(a)
            | Expr::Ln(a)
            | Expr::Sqrt(a) => a.contains_var(var),
        }
    }
}

impl fmt::Display for Expr {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        match self {
            Expr::Num(v) => write!(f, "{}", v),
            Expr::Var(name) => write!(f, "{}", name),
            Expr::Add(a, b) => write!(f, "({} + {})", a, b),
            Expr::Sub(a, b) => write!(f, "({} - {})", a, b),
            Expr::Mul(a, b) => write!(f, "({} * {})", a, b),
            Expr::Div(a, b) => write!(f, "({} / {})", a, b),
            Expr::Pow(a, b) => write!(f, "({} ^ {})", a, b),
            Expr::Neg(a) => write!(f, "(-{})", a),
            Expr::Sin(a) => write!(f, "sin({})", a),
            Expr::Cos(a) => write!(f, "cos({})", a),
            Expr::Exp(a) => write!(f, "exp({})", a),
            Expr::Ln(a) => write!(f, "ln({})", a),
            Expr::Sqrt(a) => write!(f, "sqrt({})", a),
        }
    }
}

// ── Polynomial ──

#[derive(Clone, Debug)]
pub struct Polynomial {
    pub coeffs: Vec<f64>,
} // coeffs[i] = coefficient of x^i

impl Polynomial {
    pub fn new(coeffs: Vec<f64>) -> Self {
        Polynomial { coeffs }
    }
    pub fn zero() -> Self {
        Polynomial { coeffs: vec![0.0] }
    }
    pub fn constant(c: f64) -> Self {
        Polynomial { coeffs: vec![c] }
    }
    pub fn degree(&self) -> usize {
        if self.coeffs.is_empty() {
            0
        } else {
            self.coeffs.len() - 1
        }
    }

    pub fn eval(&self, x: f64) -> f64 {
        let mut result = 0.0;
        let mut xi = 1.0;
        for &c in &self.coeffs {
            result += c * xi;
            xi *= x;
        }
        result
    }

    pub fn add(&self, other: &Polynomial) -> Polynomial {
        let n = self.coeffs.len().max(other.coeffs.len());
        let mut r = vec![0.0; n];
        for (i, &v) in self.coeffs.iter().enumerate() {
            r[i] += v;
        }
        for (i, &v) in other.coeffs.iter().enumerate() {
            r[i] += v;
        }
        Polynomial { coeffs: r }
    }

    pub fn mul(&self, other: &Polynomial) -> Polynomial {
        if self.coeffs.is_empty() || other.coeffs.is_empty() {
            return Polynomial::zero();
        }
        let mut r = vec![0.0; self.coeffs.len() + other.coeffs.len() - 1];
        for (i, &a) in self.coeffs.iter().enumerate() {
            for (j, &b) in other.coeffs.iter().enumerate() {
                r[i + j] += a * b;
            }
        }
        Polynomial { coeffs: r }
    }

    pub fn derivative(&self) -> Polynomial {
        if self.coeffs.len() <= 1 {
            return Polynomial::zero();
        }
        Polynomial {
            coeffs: self
                .coeffs
                .iter()
                .enumerate()
                .skip(1)
                .map(|(i, &c)| c * i as f64)
                .collect(),
        }
    }

    pub fn integral(&self) -> Polynomial {
        let mut r = vec![0.0];
        for (i, &c) in self.coeffs.iter().enumerate() {
            r.push(c / (i + 1) as f64);
        }
        Polynomial { coeffs: r }
    }

    pub fn roots_quadratic(&self) -> Option<Vec<f64>> {
        if self.coeffs.len() != 3 {
            return None;
        }
        let (c, b, a) = (self.coeffs[0], self.coeffs[1], self.coeffs[2]);
        let disc = b * b - 4.0 * a * c;
        if disc < 0.0 {
            return Some(Vec::new());
        }
        let sq = disc.sqrt();
        Some(vec![(-b + sq) / (2.0 * a), (-b - sq) / (2.0 * a)])
    }

    pub fn find_root(&self, x0: f64, tol: f64, max_iter: usize) -> Option<f64> {
        let dp = self.derivative();
        let mut x = x0;
        for _ in 0..max_iter {
            let fx = self.eval(x);
            if fx.abs() < tol {
                return Some(x);
            }
            let dfx = dp.eval(x);
            if dfx.abs() < 1e-15 {
                return None;
            }
            x -= fx / dfx;
        }
        Some(x)
    }
}

impl fmt::Display for Polynomial {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        let mut first = true;
        for (i, &c) in self.coeffs.iter().enumerate().rev() {
            if c.abs() < 1e-15 {
                continue;
            }
            if !first && c > 0.0 {
                write!(f, " + ")?;
            } else if !first && c < 0.0 {
                write!(f, " - ")?;
            }
            let ac = if first { c } else { c.abs() };
            match i {
                0 => write!(f, "{}", ac)?,
                1 => {
                    if ac == 1.0 {
                        write!(f, "x")?;
                    } else {
                        write!(f, "{}x", ac)?;
                    }
                }
                _ => {
                    if ac == 1.0 {
                        write!(f, "x^{}", i)?;
                    } else {
                        write!(f, "{}x^{}", ac, i)?;
                    }
                }
            }
            first = false;
        }
        if first {
            write!(f, "0")?;
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_diff_x_squared() {
        let e = Expr::pow(Expr::var("x"), Expr::num(2.0));
        let de = e.diff("x").simplify();
        let mut vars = HashMap::new();
        vars.insert("x".to_string(), 3.0);
        assert!((de.eval(&vars).unwrap() - 6.0).abs() < 1e-10);
    }

    #[test]
    fn test_polynomial_eval() {
        let p = Polynomial::new(vec![1.0, 2.0, 3.0]); // 1 + 2x + 3x^2
        assert!((p.eval(2.0) - 17.0).abs() < 1e-10);
    }

    #[test]
    fn test_polynomial_derivative() {
        let p = Polynomial::new(vec![1.0, 2.0, 3.0]);
        let dp = p.derivative(); // 2 + 6x
        assert!((dp.eval(1.0) - 8.0).abs() < 1e-10);
    }

    #[test]
    fn test_symbolic_asset_registry_covers_formal_foundation_entrypoints() {
        let names = hala_symbolic_asset_names();

        assert!(names.contains(&"foundation_packet"));
        assert!(names.contains(&"workspace_entry"));
        assert!(names.contains(&"formal_modeling_domain_capability"));
        assert!(names.contains(&"formal_parser_asset_load_capability"));
        assert!(names.contains(&"formal_rule_strategy_capability"));

        let entry = hala_symbolic_asset_entry("workspace_entry")
            .expect("workspace entry should be registered");
        assert_eq!(entry.path, "workspace_entry.json");
        assert_eq!(entry.json, HALA_SYMBOLIC_WORKSPACE_ENTRY_JSON);
        assert!(entry.json.contains("\"workspace_targets\""));
    }

    #[test]
    fn test_symbolic_asset_lookup_returns_stable_path_and_payload() {
        let path = hala_symbolic_asset_path("foundation_delivery_audit")
            .expect("foundation delivery audit path should exist");
        let json = hala_symbolic_asset_json("foundation_delivery_audit")
            .expect("foundation delivery audit payload should exist");

        assert_eq!(path, "acceptance_reports/foundation_delivery_audit.json");
        assert!(json.contains("\"packet\": \"P1-SYMBOLIC-DELIVERY-AUDIT-001\""));
        assert!(hala_symbolic_asset_json("missing_asset").is_none());
    }

    #[test]
    fn test_foundation_asset_entries_cover_foundation_freeze_bundle() {
        let names = hala_symbolic_foundation_asset_names();
        let entries = hala_symbolic_foundation_asset_entries();

        assert_eq!(entries.len(), names.len());
        assert!(names.contains(&"foundation_packet"));
        assert!(names.contains(&"foundation_freeze_snapshot"));
        assert!(names.contains(&"foundation_delivery_audit"));
        assert!(names.contains(&"workspace_entry"));
        assert!(names.contains(&"formal_modeling_domain_capability"));
        assert!(names.contains(&"formal_parser_asset_load_capability"));
        assert!(names.contains(&"formal_rule_strategy_capability"));
        assert!(!names.contains(&"first_usable_packet"));

        let workspace_entry = entries
            .iter()
            .find(|entry| entry.name == "workspace_entry")
            .expect("workspace entry should be part of the foundation bundle");
        assert_eq!(workspace_entry.path, "workspace_entry.json");

        let teaching_sample = entries
            .iter()
            .find(|entry| entry.name == "expression_tree_ir_teaching_sample")
            .expect("teaching sample should be part of the foundation bundle");
        assert!(teaching_sample.json.contains("\"sample_id\": \"teaching-shared-binomial\""));
    }
}
