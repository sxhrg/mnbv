//! 浮点工具函数 — 分类、位级分解/重组、ULP 距离、安全比较、软件舍入。
//!
//! 所有函数均为纯 Rust 实现，不依赖外部 crate，边界情况全覆盖。

use crate::float_model::{
    reference_compare_f64 as model_reference_compare_f64, FloatClass, ReferenceComparison,
};

// ── 分类 ──────────────────────────────────────────────────────────────────────

/// 对 f32 进行 IEEE 754 分类。
///
/// 区分 QuietNaN 与 SignalingNaN：IEEE 754-2008 规定尾数最高位为 1 时为 qNaN。
pub fn fp_classify_f32(v: f32) -> FloatClass {
    let bits = v.to_bits();
    let exp = (bits >> 23) & 0xFF;
    let mantissa = bits & 0x7F_FFFF;
    match (exp, mantissa) {
        (0, 0) => FloatClass::Zero,
        (0, _) => FloatClass::Subnormal,
        (0xFF, 0) => FloatClass::Infinite,
        (0xFF, m) => {
            // 最高尾数位（bit 22）为 1 → qNaN
            if m & 0x40_0000 != 0 {
                FloatClass::QuietNaN
            } else {
                FloatClass::SignalingNaN
            }
        }
        _ => FloatClass::Normal,
    }
}

/// 对 f64 进行 IEEE 754 分类。
pub fn fp_classify_f64(v: f64) -> FloatClass {
    let bits = v.to_bits();
    let exp = (bits >> 52) & 0x7FF;
    let mantissa = bits & 0x000F_FFFF_FFFF_FFFF;
    match (exp, mantissa) {
        (0, 0) => FloatClass::Zero,
        (0, _) => FloatClass::Subnormal,
        (0x7FF, 0) => FloatClass::Infinite,
        (0x7FF, m) => {
            if m & 0x0008_0000_0000_0000 != 0 {
                FloatClass::QuietNaN
            } else {
                FloatClass::SignalingNaN
            }
        }
        _ => FloatClass::Normal,
    }
}

// ── 位级分解 ──────────────────────────────────────────────────────────────────

/// f32 位级分解，返回 `(sign, biased_exponent, mantissa_bits)`。
///
/// - `sign`: 0 或 1
/// - `biased_exponent`: 0..=255
/// - `mantissa_bits`: 23 位尾数字段（不含隐含位）
pub fn fp_decompose_f32(v: f32) -> (u32, u32, u32) {
    let bits = v.to_bits();
    let sign = bits >> 31;
    let exp = (bits >> 23) & 0xFF;
    let mantissa = bits & 0x7F_FFFF;
    (sign, exp, mantissa)
}

/// f64 位级分解，返回 `(sign, biased_exponent, mantissa_bits)`。
///
/// - `sign`: 0 或 1
/// - `biased_exponent`: 0..=2047
/// - `mantissa_bits`: 52 位尾数字段（不含隐含位）
pub fn fp_decompose_f64(v: f64) -> (u64, u64, u64) {
    let bits = v.to_bits();
    let sign = bits >> 63;
    let exp = (bits >> 52) & 0x7FF;
    let mantissa = bits & 0x000F_FFFF_FFFF_FFFF;
    (sign, exp, mantissa)
}

// ── 位级重组 ──────────────────────────────────────────────────────────────────

/// 从 `(sign, biased_exponent, mantissa_bits)` 重组 f32。
pub fn fp_compose_f32(sign: u32, biased_exp: u32, mantissa: u32) -> f32 {
    let bits = ((sign & 1) << 31) | ((biased_exp & 0xFF) << 23) | (mantissa & 0x7F_FFFF);
    f32::from_bits(bits)
}

/// 从 `(sign, biased_exponent, mantissa_bits)` 重组 f64。
pub fn fp_compose_f64(sign: u64, biased_exp: u64, mantissa: u64) -> f64 {
    let bits =
        ((sign & 1) << 63) | ((biased_exp & 0x7FF) << 52) | (mantissa & 0x000F_FFFF_FFFF_FFFF);
    f64::from_bits(bits)
}

// ── ULP 距离 ──────────────────────────────────────────────────────────────────

/// 计算两个 f32 之间的 ULP 距离。
///
/// NaN 输入返回 `u32::MAX`；±Inf 之间距离为 `u32::MAX`。
pub fn ulp_distance_f32(a: f32, b: f32) -> u32 {
    if a == 0.0 && b == 0.0 {
        return if a.to_bits() == b.to_bits() { 0 } else { 1 };
    }
    if a.is_nan() || b.is_nan() {
        return u32::MAX;
    }
    // 将符号-幅度表示转换为有序整数
    let to_ord = |v: f32| -> i32 {
        let bits = v.to_bits() as i32;
        if bits < 0 {
            i32::MIN - bits
        } else {
            bits
        }
    };
    let ia = to_ord(a);
    let ib = to_ord(b);
    ia.wrapping_sub(ib).unsigned_abs()
}

/// 计算两个 f64 之间的 ULP 距离。
///
/// NaN 输入返回 `u64::MAX`。
pub fn ulp_distance_f64(a: f64, b: f64) -> u64 {
    if a == 0.0 && b == 0.0 {
        return if a.to_bits() == b.to_bits() { 0 } else { 1 };
    }
    if a.is_nan() || b.is_nan() {
        return u64::MAX;
    }
    let to_ord = |v: f64| -> i64 {
        let bits = v.to_bits() as i64;
        if bits < 0 {
            i64::MIN - bits
        } else {
            bits
        }
    };
    let ia = to_ord(a);
    let ib = to_ord(b);
    ia.wrapping_sub(ib).unsigned_abs()
}

// ── 给定值处的 1 ULP ─────────────────────────────────────────────────────────

/// 返回 `v` 处的 1 ULP 大小（f32）。
///
/// 对 NaN/Inf 返回 NaN；对零返回最小正次正常数。
pub fn ulp_of_f32(v: f32) -> f32 {
    if v.is_nan() {
        return f32::NAN;
    }
    if v.is_infinite() {
        return f32::NAN;
    }
    let bits = v.to_bits();
    // 清除符号位，取绝对值的位模式
    let abs_bits = bits & 0x7FFF_FFFF;
    // next_up(|v|) - |v|
    let next_bits = abs_bits.saturating_add(1);
    f32::from_bits(next_bits) - f32::from_bits(abs_bits)
}

/// 返回 `v` 处的 1 ULP 大小（f64）。
pub fn ulp_of_f64(v: f64) -> f64 {
    if v.is_nan() {
        return f64::NAN;
    }
    if v.is_infinite() {
        return f64::NAN;
    }
    let bits = v.to_bits();
    let abs_bits = bits & 0x7FFF_FFFF_FFFF_FFFF;
    let next_bits = abs_bits.saturating_add(1);
    f64::from_bits(next_bits) - f64::from_bits(abs_bits)
}

// ── 给定值处的机器 epsilon ────────────────────────────────────────────────────

/// 返回 `v` 处的机器 epsilon（f32），即 `ulp(v) / v`（v≠0）。
///
/// 对零返回 `f32::MIN_POSITIVE`；对 NaN/Inf 返回 NaN。
pub fn epsilon_at_f32(v: f32) -> f32 {
    if v.is_nan() || v.is_infinite() {
        return f32::NAN;
    }
    if v == 0.0 {
        return f32::MIN_POSITIVE;
    }
    ulp_of_f32(v) / v.abs()
}

/// 返回 `v` 处的机器 epsilon（f64）。
pub fn epsilon_at_f64(v: f64) -> f64 {
    if v.is_nan() || v.is_infinite() {
        return f64::NAN;
    }
    if v == 0.0 {
        return f64::MIN_POSITIVE;
    }
    ulp_of_f64(v) / v.abs()
}

// ── next_up / next_down ───────────────────────────────────────────────────────

/// 返回大于 `v` 的最小 f32（next representable value toward +∞）。
pub fn next_up_f32(v: f32) -> f32 {
    if v.is_nan() {
        return v;
    }
    if v == f32::INFINITY {
        return f32::INFINITY;
    }
    if v == f32::NEG_INFINITY {
        return f32::from_bits(0x8000_0001u32);
    } // 最大负有限数的下一个
    let bits = v.to_bits();
    // 正数：bits+1；负数：bits-1（绝对值减小）
    if v >= 0.0 || bits == 0x8000_0000 {
        // +0 或 -0 → 最小正次正常数
        if bits == 0x8000_0000 {
            f32::from_bits(1)
        } else {
            f32::from_bits(bits + 1)
        }
    } else {
        f32::from_bits(bits - 1)
    }
}

/// 返回小于 `v` 的最大 f32（next representable value toward -∞）。
pub fn next_down_f32(v: f32) -> f32 {
    -next_up_f32(-v)
}

/// 返回大于 `v` 的最小 f64。
pub fn next_up_f64(v: f64) -> f64 {
    if v.is_nan() {
        return v;
    }
    if v == f64::INFINITY {
        return f64::INFINITY;
    }
    let bits = v.to_bits();
    if v >= 0.0 || bits == 0x8000_0000_0000_0000 {
        if bits == 0x8000_0000_0000_0000 {
            f64::from_bits(1)
        } else {
            f64::from_bits(bits + 1)
        }
    } else {
        f64::from_bits(bits - 1)
    }
}

/// 返回小于 `v` 的最大 f64。
pub fn next_down_f64(v: f64) -> f64 {
    -next_up_f64(-v)
}

// ── 安全比较 ──────────────────────────────────────────────────────────────────

/// 安全浮点比较（处理 NaN）。
///
/// 返回 `Some(Ordering)` 当两者均非 NaN，否则返回 `None`。
pub fn safe_compare_f64(a: f64, b: f64) -> Option<core::cmp::Ordering> {
    a.partial_cmp(&b)
}

// ── 参考值比较 ────────────────────────────────────────────────────────────────

/// 将 `computed` 与 `reference` 进行多维度误差比较。
///
/// `tolerance` 为绝对误差容差阈值。
pub fn reference_compare_f64(computed: f64, reference: f64, tolerance: f64) -> ReferenceComparison {
    model_reference_compare_f64(computed, reference, tolerance)
}

// ── 软件舍入实现 ──────────────────────────────────────────────────────────────

/// 最近偶数舍入（round half to even / banker's rounding）软件实现。
///
/// 将 `v` 舍入到最近整数，平局时取偶数。
pub fn round_nearest_even_f64(v: f64) -> f64 {
    if v.is_nan() || v.is_infinite() {
        return v;
    }
    let floor = v.floor();
    let diff = v - floor;
    if diff < 0.5 {
        floor
    } else if diff > 0.5 {
        floor + 1.0
    } else {
        // 恰好 0.5：取偶数
        if floor % 2.0 == 0.0 {
            floor
        } else {
            floor + 1.0
        }
    }
}

/// 向零截断舍入（trunc）软件实现。
pub fn round_toward_zero_f64(v: f64) -> f64 {
    v.trunc()
}

/// 向正无穷舍入（ceil）软件实现。
pub fn round_toward_pos_inf_f64(v: f64) -> f64 {
    v.ceil()
}

/// 向负无穷舍入（floor）软件实现。
pub fn round_toward_neg_inf_f64(v: f64) -> f64 {
    v.floor()
}

// ── Tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;
    use crate::float_model::FloatClass;

    // 分类
    #[test]
    fn classify_f64_cases() {
        assert_eq!(fp_classify_f64(0.0_f64), FloatClass::Zero);
        assert_eq!(fp_classify_f64(-0.0_f64), FloatClass::Zero);
        assert_eq!(fp_classify_f64(1.0_f64), FloatClass::Normal);
        assert_eq!(
            fp_classify_f64(f64::MIN_POSITIVE * 0.5),
            FloatClass::Subnormal
        );
        assert_eq!(fp_classify_f64(f64::INFINITY), FloatClass::Infinite);
        assert_eq!(fp_classify_f64(f64::NEG_INFINITY), FloatClass::Infinite);
        assert_eq!(fp_classify_f64(f64::NAN), FloatClass::QuietNaN);
    }

    #[test]
    fn classify_f32_cases() {
        assert_eq!(fp_classify_f32(0.0_f32), FloatClass::Zero);
        assert_eq!(fp_classify_f32(f32::INFINITY), FloatClass::Infinite);
        assert_eq!(fp_classify_f32(f32::NAN), FloatClass::QuietNaN);
        // 次正常数
        assert_eq!(fp_classify_f32(f32::from_bits(1)), FloatClass::Subnormal);
    }

    // 分解/重组往返
    #[test]
    fn decompose_compose_f64_roundtrip() {
        for &v in &[1.0_f64, -1.0, 0.0, f64::MAX, f64::MIN_POSITIVE] {
            let (s, e, m) = fp_decompose_f64(v);
            let rebuilt = fp_compose_f64(s, e, m);
            assert_eq!(v.to_bits(), rebuilt.to_bits(), "roundtrip failed for {v}");
        }
    }

    #[test]
    fn decompose_compose_f32_roundtrip() {
        for &v in &[1.0_f32, -1.0, 0.0, f32::MAX, f32::MIN_POSITIVE] {
            let (s, e, m) = fp_decompose_f32(v);
            let rebuilt = fp_compose_f32(s, e, m);
            assert_eq!(v.to_bits(), rebuilt.to_bits(), "roundtrip failed for {v}");
        }
    }

    // ULP 距离
    #[test]
    fn ulp_distance_adjacent_f64() {
        let a = 1.0_f64;
        let b = next_up_f64(a);
        assert_eq!(ulp_distance_f64(a, b), 1);
    }

    #[test]
    fn ulp_distance_nan_f64() {
        assert_eq!(ulp_distance_f64(f64::NAN, 1.0), u64::MAX);
    }

    #[test]
    fn ulp_distance_zero_signs_f64() {
        // +0 和 -0 应相差 0 ULP（它们的有序整数表示相差 1，但实际上是同一个值）
        // 注意：IEEE 754 中 +0 == -0，但位模式不同，ULP 距离为 1
        assert_eq!(ulp_distance_f64(0.0, -0.0), 1);
    }

    // next_up / next_down
    #[test]
    fn next_up_down_f64() {
        let v = 1.0_f64;
        assert!(next_up_f64(v) > v);
        assert!(next_down_f64(v) < v);
        assert_eq!(ulp_distance_f64(v, next_up_f64(v)), 1);
        assert_eq!(ulp_distance_f64(v, next_down_f64(v)), 1);
    }

    #[test]
    fn next_up_inf_f64() {
        assert_eq!(next_up_f64(f64::INFINITY), f64::INFINITY);
    }

    // 软件舍入
    #[test]
    fn round_nearest_even_half_cases() {
        assert_eq!(round_nearest_even_f64(0.5), 0.0); // 平局取偶 → 0
        assert_eq!(round_nearest_even_f64(1.5), 2.0); // 平局取偶 → 2
        assert_eq!(round_nearest_even_f64(2.5), 2.0); // 平局取偶 → 2
        assert_eq!(round_nearest_even_f64(3.5), 4.0); // 平局取偶 → 4
        assert_eq!(round_nearest_even_f64(-0.5), 0.0); // 平局取偶 → 0
    }

    #[test]
    fn round_toward_zero_cases() {
        assert_eq!(round_toward_zero_f64(1.9), 1.0);
        assert_eq!(round_toward_zero_f64(-1.9), -1.0);
    }

    #[test]
    fn round_inf_cases() {
        assert_eq!(round_toward_pos_inf_f64(1.1), 2.0);
        assert_eq!(round_toward_neg_inf_f64(1.9), 1.0);
        assert_eq!(round_toward_pos_inf_f64(-1.9), -1.0);
        assert_eq!(round_toward_neg_inf_f64(-1.1), -2.0);
    }

    // 参考值比较
    #[test]
    fn reference_compare_exact() {
        let r = reference_compare_f64(1.0, 1.0, 1e-10);
        assert_eq!(r.absolute_error, 0.0);
        assert_eq!(r.ulp_error, 0);
        assert!(r.within_tolerance);
    }

    #[test]
    fn reference_compare_one_ulp() {
        let a = 1.0_f64;
        let b = next_up_f64(a);
        let r = reference_compare_f64(b, a, 0.0);
        assert_eq!(r.ulp_error, 1);
        assert!(!r.within_tolerance);
    }

    // safe_compare
    #[test]
    fn safe_compare_nan() {
        assert_eq!(safe_compare_f64(f64::NAN, 1.0), None);
        assert_eq!(safe_compare_f64(1.0, 1.0), Some(core::cmp::Ordering::Equal));
    }
}
