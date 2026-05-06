//! Tutorial examples and expert templates.
//! Topic 25 parity with the C catalog.

/// Frozen tutorial entry metadata.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct TutorialExample {
    pub name: &'static str,
    pub category: &'static str,
    pub description: &'static str,
    pub difficulty: u8,
    pub reference_value: f64,
}

const TUTORIALS: [TutorialExample; 26] = [
    TutorialExample {
        name: "sqrt2_newton",
        category: "rootfinding",
        description: "Newton method for sqrt(2)",
        difficulty: 1,
        reference_value: 1.41421356237309504,
    },
    TutorialExample {
        name: "pi_leibniz",
        category: "series",
        description: "Leibniz series for pi/4",
        difficulty: 1,
        reference_value: 0.78539816339744830,
    },
    TutorialExample {
        name: "e_taylor",
        category: "series",
        description: "Taylor series for e",
        difficulty: 1,
        reference_value: 2.71828182845904523,
    },
    TutorialExample {
        name: "integral_sin",
        category: "quadrature",
        description: "Integral of sin(x) from 0 to pi",
        difficulty: 1,
        reference_value: 2.0,
    },
    TutorialExample {
        name: "ode_decay",
        category: "ode",
        description: "Exponential decay dy/dt=-y",
        difficulty: 1,
        reference_value: 0.36787944117144232,
    },
    TutorialExample {
        name: "linear_interp",
        category: "interpolation",
        description: "Linear interpolation of sin(x)",
        difficulty: 1,
        reference_value: 0.70710678118654752,
    },
    TutorialExample {
        name: "trapezoid_rule",
        category: "quadrature",
        description: "Trapezoid rule for x^2 on [0,1]",
        difficulty: 1,
        reference_value: 0.33333333333333333,
    },
    TutorialExample {
        name: "forward_diff",
        category: "differentiation",
        description: "Forward difference of sin at x=1",
        difficulty: 1,
        reference_value: 0.54030230586813972,
    },
    TutorialExample {
        name: "runge_phenomenon",
        category: "interpolation",
        description: "Runge phenomenon demonstration",
        difficulty: 2,
        reference_value: 0.03846153846153846,
    },
    TutorialExample {
        name: "cancellation",
        category: "error_analysis",
        description: "Catastrophic cancellation demo",
        difficulty: 2,
        reference_value: 1e-15,
    },
    TutorialExample {
        name: "gauss_quad",
        category: "quadrature",
        description: "Gauss-Legendre exact for polynomials",
        difficulty: 2,
        reference_value: 0.66666666666666666,
    },
    TutorialExample {
        name: "brent_root",
        category: "rootfinding",
        description: "Brent method for cos(x)=0",
        difficulty: 2,
        reference_value: 1.57079632679489662,
    },
    TutorialExample {
        name: "cubic_spline",
        category: "interpolation",
        description: "Natural cubic spline interpolation",
        difficulty: 2,
        reference_value: 0.0,
    },
    TutorialExample {
        name: "romberg_int",
        category: "quadrature",
        description: "Romberg integration of exp(x)",
        difficulty: 2,
        reference_value: 1.71828182845904524,
    },
    TutorialExample {
        name: "dd_arithmetic",
        category: "multiprecision",
        description: "DoubleDouble pi computation",
        difficulty: 2,
        reference_value: 3.14159265358979324,
    },
    TutorialExample {
        name: "interval_sqrt",
        category: "interval",
        description: "Interval sqrt([4,9]) = [2,3]",
        difficulty: 2,
        reference_value: 2.5,
    },
    TutorialExample {
        name: "monte_carlo_pi",
        category: "random",
        description: "Monte Carlo estimation of pi",
        difficulty: 2,
        reference_value: 3.14159265358979324,
    },
    TutorialExample {
        name: "chebyshev_approx",
        category: "approximation",
        description: "Chebyshev approximation of sin(x)",
        difficulty: 2,
        reference_value: 0.0,
    },
    TutorialExample {
        name: "condition_number",
        category: "error_analysis",
        description: "Hilbert matrix condition number",
        difficulty: 3,
        reference_value: 4.766e5,
    },
    TutorialExample {
        name: "stiff_ode",
        category: "ode",
        description: "Stiff ODE: dy/dt=-1000y",
        difficulty: 3,
        reference_value: 0.0,
    },
    TutorialExample {
        name: "bessel_j0",
        category: "special_func",
        description: "Bessel J0 zeros",
        difficulty: 3,
        reference_value: 2.40482555769577277,
    },
    TutorialExample {
        name: "elliptic_agm",
        category: "special_func",
        description: "Complete elliptic K via AGM",
        difficulty: 3,
        reference_value: 1.85407467730137192,
    },
    TutorialExample {
        name: "dopri5_orbit",
        category: "ode",
        description: "Kepler orbit with DOPRI5",
        difficulty: 3,
        reference_value: 0.0,
    },
    TutorialExample {
        name: "poly_roots",
        category: "rootfinding",
        description: "Wilkinson polynomial roots",
        difficulty: 3,
        reference_value: 1.0,
    },
    TutorialExample {
        name: "tanh_sinh_sing",
        category: "quadrature",
        description: "Tanh-sinh for endpoint singularity",
        difficulty: 3,
        reference_value: 3.14159265358979324,
    },
    TutorialExample {
        name: "levin_divergent",
        category: "series",
        description: "Levin u-transform for divergent series",
        difficulty: 3,
        reference_value: 0.59634736232319407,
    },
];

/// Returns the frozen tutorial catalog as a shared slice.
pub fn catalog_slice() -> &'static [TutorialExample] {
    &TUTORIALS
}

/// Returns the frozen tutorial catalog as owned values.
pub fn catalog() -> Vec<TutorialExample> {
    TUTORIALS.to_vec()
}

/// Returns the number of catalog entries.
pub fn count() -> usize {
    TUTORIALS.len()
}

/// C-style alias for count().
pub fn tutorial_count() -> usize {
    count()
}

/// Finds an entry by name and returns its stable index.
pub fn find(name: &str) -> Option<usize> {
    TUTORIALS.iter().position(|entry| entry.name == name)
}

/// C-style alias for find().
pub fn tutorial_find(name: &str) -> Option<usize> {
    find(name)
}

/// Returns a catalog entry by index.
pub fn entry(index: usize) -> Option<&'static TutorialExample> {
    TUTORIALS.get(index)
}

/// C-style alias for entry().
pub fn tutorial_entry(index: usize) -> Option<&'static TutorialExample> {
    entry(index)
}

/// Returns the entry name for an index.
pub fn name(index: usize) -> Option<&'static str> {
    entry(index).map(|item| item.name)
}

/// C-style alias for name().
pub fn tutorial_name(index: usize) -> Option<&'static str> {
    name(index)
}

/// Returns the entry category for an index.
pub fn category(index: usize) -> Option<&'static str> {
    entry(index).map(|item| item.category)
}

/// C-style alias for category().
pub fn tutorial_category(index: usize) -> Option<&'static str> {
    category(index)
}

/// Returns the entry description for an index.
pub fn description(index: usize) -> Option<&'static str> {
    entry(index).map(|item| item.description)
}

/// C-style alias for description().
pub fn tutorial_description(index: usize) -> Option<&'static str> {
    description(index)
}

/// Returns the reference value for an index.
pub fn reference(index: usize) -> Option<f64> {
    entry(index).map(|item| item.reference_value)
}

/// C-style alias for reference().
pub fn tutorial_reference(index: usize) -> Option<f64> {
    reference(index)
}

/// Returns the difficulty for an index.
pub fn difficulty(index: usize) -> Option<u8> {
    entry(index).map(|item| item.difficulty)
}

/// C-style alias for difficulty().
pub fn tutorial_difficulty(index: usize) -> Option<u8> {
    difficulty(index)
}

/// Returns all entries in the requested category.
pub fn by_category(category_name: &str) -> Vec<TutorialExample> {
    TUTORIALS
        .iter()
        .copied()
        .filter(|entry| entry.category == category_name)
        .collect()
}

/// Returns all entries up to the requested difficulty.
pub fn by_difficulty(max_difficulty: u8) -> Vec<TutorialExample> {
    TUTORIALS
        .iter()
        .copied()
        .filter(|entry| entry.difficulty <= max_difficulty)
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn catalog_is_frozen_and_indexable() {
        assert_eq!(count(), 26);

        for index in 0..count() {
            let item = entry(index).unwrap();
            assert!((1..=3).contains(&item.difficulty));
            assert_eq!(name(index), Some(item.name));
            assert_eq!(category(index), Some(item.category));
            assert_eq!(description(index), Some(item.description));
            assert_eq!(reference(index), Some(item.reference_value));
            assert_eq!(difficulty(index), Some(item.difficulty));
            assert_eq!(find(item.name), Some(index));
        }

        assert_eq!(name(0), Some("sqrt2_newton"));
        assert_eq!(name(count() - 1), Some("levin_divergent"));
    }

    #[test]
    fn find_returns_expected_entries() {
        let gauss_quad = find("gauss_quad").unwrap();
        let monte_carlo_pi = find("monte_carlo_pi").unwrap();
        let gauss_quad_entry = entry(gauss_quad).unwrap();
        let monte_carlo_entry = entry(monte_carlo_pi).unwrap();

        assert_eq!(gauss_quad, 10);
        assert_eq!(monte_carlo_pi, 16);

        assert_eq!(gauss_quad_entry.category, "quadrature");
        assert_eq!(
            gauss_quad_entry.description,
            "Gauss-Legendre exact for polynomials"
        );
        assert_eq!(gauss_quad_entry.difficulty, 2);
        assert_eq!(gauss_quad_entry.reference_value, 2.0 / 3.0);

        assert_eq!(monte_carlo_entry.category, "random");
        assert_eq!(monte_carlo_entry.difficulty, 2);
        assert_eq!(monte_carlo_entry.reference_value, 3.14159265358979324);
    }

    #[test]
    fn invalid_queries_are_rejected_cleanly() {
        assert_eq!(find("missing_entry"), None);
        assert_eq!(entry(count()), None);
        assert_eq!(name(count()), None);
        assert_eq!(category(count()), None);
        assert_eq!(description(count()), None);
        assert_eq!(reference(count()), None);
        assert_eq!(difficulty(count()), None);
    }

    #[test]
    fn filters_match_catalog_contract() {
        let ode_examples = by_category("ode");
        let beginner_examples = by_difficulty(1);

        assert_eq!(ode_examples.len(), 3);
        assert!(ode_examples.iter().all(|entry| entry.category == "ode"));

        assert_eq!(beginner_examples.len(), 8);
        assert!(beginner_examples.iter().all(|entry| entry.difficulty <= 1));
    }
}
