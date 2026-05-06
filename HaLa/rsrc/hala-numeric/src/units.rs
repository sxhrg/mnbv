//! 单位制与量纲一致性 — 专题16

/// 7个SI基本量纲的指数向量。
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Dimension {
    pub length: i8,      // m
    pub mass: i8,        // kg
    pub time: i8,        // s
    pub current: i8,     // A
    pub temperature: i8, // K
    pub amount: i8,      // mol
    pub luminosity: i8,  // cd
}

impl Dimension {
    pub const DIMENSIONLESS: Self = Self {
        length: 0,
        mass: 0,
        time: 0,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const LENGTH: Self = Self {
        length: 1,
        mass: 0,
        time: 0,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const MASS: Self = Self {
        length: 0,
        mass: 1,
        time: 0,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const TIME: Self = Self {
        length: 0,
        mass: 0,
        time: 1,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const VELOCITY: Self = Self {
        length: 1,
        mass: 0,
        time: -1,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const ACCELERATION: Self = Self {
        length: 1,
        mass: 0,
        time: -2,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const FORCE: Self = Self {
        length: 1,
        mass: 1,
        time: -2,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const ENERGY: Self = Self {
        length: 2,
        mass: 1,
        time: -2,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };
    pub const POWER: Self = Self {
        length: 2,
        mass: 1,
        time: -3,
        current: 0,
        temperature: 0,
        amount: 0,
        luminosity: 0,
    };

    pub fn mul(self, other: Self) -> Self {
        Self {
            length: self.length + other.length,
            mass: self.mass + other.mass,
            time: self.time + other.time,
            current: self.current + other.current,
            temperature: self.temperature + other.temperature,
            amount: self.amount + other.amount,
            luminosity: self.luminosity + other.luminosity,
        }
    }
    pub fn div(self, other: Self) -> Self {
        Self {
            length: self.length - other.length,
            mass: self.mass - other.mass,
            time: self.time - other.time,
            current: self.current - other.current,
            temperature: self.temperature - other.temperature,
            amount: self.amount - other.amount,
            luminosity: self.luminosity - other.luminosity,
        }
    }
    pub fn pow(self, n: i8) -> Self {
        Self {
            length: self.length * n,
            mass: self.mass * n,
            time: self.time * n,
            current: self.current * n,
            temperature: self.temperature * n,
            amount: self.amount * n,
            luminosity: self.luminosity * n,
        }
    }
    pub fn compatible(&self, other: &Self) -> bool {
        self == other
    }
}

/// 单位 = 缩放因子 + 偏移 + 量纲。
#[derive(Debug, Clone, Copy)]
pub struct Unit {
    pub name: &'static str,
    pub scale: f64,
    pub offset: f64,
    pub dim: Dimension,
}

impl Unit {
    pub const fn new(name: &'static str, scale: f64, dim: Dimension) -> Self {
        Self {
            name,
            scale,
            offset: 0.0,
            dim,
        }
    }
    pub const fn with_offset(name: &'static str, scale: f64, offset: f64, dim: Dimension) -> Self {
        Self {
            name,
            scale,
            offset,
            dim,
        }
    }
}

/// 单位转换。
pub fn convert(value: f64, from: &Unit, to: &Unit) -> Result<f64, &'static str> {
    if !from.dim.compatible(&to.dim) {
        return Err("incompatible dimensions");
    }
    let si = (value + from.offset) * from.scale;
    Ok(si / to.scale - to.offset)
}

/// 带量纲的值。
#[derive(Debug, Clone, Copy)]
pub struct Quantity {
    pub value: f64,
    pub dim: Dimension,
}

impl Quantity {
    pub fn new(value: f64, dim: Dimension) -> Self {
        Self { value, dim }
    }
    pub fn add(self, other: Self) -> Result<Self, &'static str> {
        if !self.dim.compatible(&other.dim) {
            return Err("dimension mismatch");
        }
        Ok(Self {
            value: self.value + other.value,
            dim: self.dim,
        })
    }
    pub fn mul(self, other: Self) -> Self {
        Self {
            value: self.value * other.value,
            dim: self.dim.mul(other.dim),
        }
    }
    pub fn div(self, other: Self) -> Self {
        Self {
            value: self.value / other.value,
            dim: self.dim.div(other.dim),
        }
    }
}

// 预定义单位
pub const METER: Unit = Unit::new("m", 1.0, Dimension::LENGTH);
pub const KILOMETER: Unit = Unit::new("km", 1000.0, Dimension::LENGTH);
pub const CENTIMETER: Unit = Unit::new("cm", 0.01, Dimension::LENGTH);
pub const MILLIMETER: Unit = Unit::new("mm", 0.001, Dimension::LENGTH);
pub const KILOGRAM: Unit = Unit::new("kg", 1.0, Dimension::MASS);
pub const GRAM: Unit = Unit::new("g", 0.001, Dimension::MASS);
pub const SECOND: Unit = Unit::new("s", 1.0, Dimension::TIME);
pub const MINUTE: Unit = Unit::new("min", 60.0, Dimension::TIME);
pub const HOUR: Unit = Unit::new("h", 3600.0, Dimension::TIME);
pub const NEWTON: Unit = Unit::new("N", 1.0, Dimension::FORCE);
pub const JOULE: Unit = Unit::new("J", 1.0, Dimension::ENERGY);
pub const WATT: Unit = Unit::new("W", 1.0, Dimension::POWER);

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn km_to_m() {
        assert!((convert(1.0, &KILOMETER, &METER).unwrap() - 1000.0).abs() < 1e-10);
    }
    #[test]
    fn incompatible() {
        assert!(convert(1.0, &METER, &KILOGRAM).is_err());
    }
    #[test]
    fn quantity_add() {
        let a = Quantity::new(1.0, Dimension::LENGTH);
        let b = Quantity::new(2.0, Dimension::LENGTH);
        assert!((a.add(b).unwrap().value - 3.0).abs() < 1e-15);
    }
    #[test]
    fn quantity_mul_dim() {
        let f = Quantity::new(10.0, Dimension::FORCE);
        let d = Quantity::new(5.0, Dimension::LENGTH);
        let w = f.mul(d);
        assert_eq!(w.dim, Dimension::ENERGY);
        assert!((w.value - 50.0).abs() < 1e-15);
    }
}
