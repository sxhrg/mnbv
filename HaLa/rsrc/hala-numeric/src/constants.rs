//! 数值常量与标准表 — 专题17
//!
//! 数学常量、物理常量、常量注册表。

/// 数学常量（f64精度）。
pub mod math {
    pub const PI: f64 = 3.14159265358979323846264338327950288;
    pub const E: f64 = 2.71828182845904523536028747135266250;
    pub const SQRT2: f64 = 1.41421356237309504880168872420969808;
    pub const SQRT3: f64 = 1.73205080756887729352744634150587237;
    pub const LN2: f64 = 0.69314718055994530941723212145817657;
    pub const LN10: f64 = 2.30258509299404568401799145468436421;
    pub const LOG2E: f64 = 1.44269504088896340735992468100189214;
    pub const LOG10E: f64 = 0.43429448190325182765112891891660508;
    pub const EULER_GAMMA: f64 = 0.57721566490153286060651209008240243;
    pub const GOLDEN_RATIO: f64 = 1.61803398874989484820458683436563812;
    pub const CATALAN: f64 = 0.91596559417721901505460351493238411;
    pub const APERY: f64 = 1.20205690315959428539973816151144999; // zeta(3)
    pub const PI_2: f64 = 1.57079632679489661923132169163975144;
    pub const PI_4: f64 = 0.78539816339744830961566084581987572;
    pub const TAU: f64 = 6.28318530717958647692528676655900577;
    pub const FRAC_1_PI: f64 = 0.31830988618379067153776752674502872;
    pub const FRAC_2_PI: f64 = 0.63661977236758134307553505349005745;
    pub const FRAC_1_SQRT2: f64 = 0.70710678118654752440084436210484904;
}

/// 物理常量（CODATA 2018）。
pub mod physics {
    pub const SPEED_OF_LIGHT: f64 = 299792458.0; // m/s (exact)
    pub const PLANCK: f64 = 6.62607015e-34; // J*s (exact)
    pub const HBAR: f64 = 1.054571817e-34; // J*s
    pub const BOLTZMANN: f64 = 1.380649e-23; // J/K (exact)
    pub const AVOGADRO: f64 = 6.02214076e23; // 1/mol (exact)
    pub const ELEMENTARY_CHARGE: f64 = 1.602176634e-19; // C (exact)
    pub const VACUUM_PERMITTIVITY: f64 = 8.8541878128e-12; // F/m
    pub const VACUUM_PERMEABILITY: f64 = 1.25663706212e-6; // N/A^2
    pub const GRAVITATIONAL: f64 = 6.67430e-11; // m^3/(kg*s^2)
    pub const ELECTRON_MASS: f64 = 9.1093837015e-31; // kg
    pub const PROTON_MASS: f64 = 1.67262192369e-27; // kg
    pub const FINE_STRUCTURE: f64 = 7.2973525693e-3; // dimensionless
    pub const RYDBERG: f64 = 10973731.568160; // 1/m
    pub const GAS_CONSTANT: f64 = 8.314462618; // J/(mol*K)
    pub const STEFAN_BOLTZMANN: f64 = 5.670374419e-8; // W/(m^2*K^4)
}

/// 常量注册表条目。
#[derive(Debug, Clone)]
pub struct ConstantEntry {
    pub name: &'static str,
    pub symbol: &'static str,
    pub value: f64,
    pub unit: &'static str,
    pub source: &'static str,
    pub digits: u8,
}

/// 获取所有注册的数学常量。
pub fn math_constants() -> Vec<ConstantEntry> {
    vec![
        ConstantEntry {
            name: "pi",
            symbol: "π",
            value: math::PI,
            unit: "",
            source: "exact",
            digits: 15,
        },
        ConstantEntry {
            name: "e",
            symbol: "e",
            value: math::E,
            unit: "",
            source: "exact",
            digits: 15,
        },
        ConstantEntry {
            name: "sqrt2",
            symbol: "√2",
            value: math::SQRT2,
            unit: "",
            source: "exact",
            digits: 15,
        },
        ConstantEntry {
            name: "ln2",
            symbol: "ln(2)",
            value: math::LN2,
            unit: "",
            source: "exact",
            digits: 15,
        },
        ConstantEntry {
            name: "euler_gamma",
            symbol: "γ",
            value: math::EULER_GAMMA,
            unit: "",
            source: "DLMF",
            digits: 15,
        },
        ConstantEntry {
            name: "golden_ratio",
            symbol: "φ",
            value: math::GOLDEN_RATIO,
            unit: "",
            source: "exact",
            digits: 15,
        },
        ConstantEntry {
            name: "catalan",
            symbol: "G",
            value: math::CATALAN,
            unit: "",
            source: "DLMF",
            digits: 15,
        },
    ]
}

/// 获取所有注册的物理常量。
pub fn physics_constants() -> Vec<ConstantEntry> {
    vec![
        ConstantEntry {
            name: "speed_of_light",
            symbol: "c",
            value: physics::SPEED_OF_LIGHT,
            unit: "m/s",
            source: "CODATA2018",
            digits: 9,
        },
        ConstantEntry {
            name: "planck",
            symbol: "h",
            value: physics::PLANCK,
            unit: "J·s",
            source: "CODATA2018",
            digits: 9,
        },
        ConstantEntry {
            name: "boltzmann",
            symbol: "k_B",
            value: physics::BOLTZMANN,
            unit: "J/K",
            source: "CODATA2018",
            digits: 7,
        },
        ConstantEntry {
            name: "avogadro",
            symbol: "N_A",
            value: physics::AVOGADRO,
            unit: "1/mol",
            source: "CODATA2018",
            digits: 9,
        },
        ConstantEntry {
            name: "elementary_charge",
            symbol: "e",
            value: physics::ELEMENTARY_CHARGE,
            unit: "C",
            source: "CODATA2018",
            digits: 10,
        },
    ]
}

/// 按名称查找常量。
pub fn lookup(name: &str) -> Option<ConstantEntry> {
    math_constants()
        .into_iter()
        .chain(physics_constants())
        .find(|c| c.name == name)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn pi_value() {
        assert!((math::PI - std::f64::consts::PI).abs() < 1e-15);
    }
    #[test]
    fn e_value() {
        assert!((math::E - std::f64::consts::E).abs() < 1e-15);
    }
    #[test]
    fn lookup_pi() {
        let c = lookup("pi").unwrap();
        assert_eq!(c.symbol, "π");
    }
    #[test]
    fn lookup_c() {
        let c = lookup("speed_of_light").unwrap();
        assert_eq!(c.value, 299792458.0);
    }
    #[test]
    fn golden_ratio_property() {
        let phi = math::GOLDEN_RATIO;
        assert!((phi * phi - phi - 1.0).abs() < 1e-14);
    }
}
