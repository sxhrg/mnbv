// hola/core/numeric_diff.cpp - 数值微分与灵敏度基元实现
// Forward/Central/Richardson 差分, 梯度, Jacobian, Hessian, 方向导数, 灵敏度
#include "hola/core/numeric_diff.h"
#include <cmath>
#include <algorithm>

namespace hola::math {

// ============================================================================
// 内部辅助
// ============================================================================

// 安全步长下限: 避免 h=0 导致除零
static constexpr double min_step = 1e-15;

static double safe_h(double h) noexcept {
    return std::abs(h) < min_step ? min_step : std::abs(h);
}

// ============================================================================
// derivative — 一元函数数值导数
// ============================================================================

double derivative(
    const std::function<double(double)>& f,
    double x,
    double h,
    DiffMethod method) noexcept
{
    if (!f) return 0.0;
    h = safe_h(h);

    switch (method) {
    case DiffMethod::Forward:
        // 前向差分 O(h): f'(x) ≈ (f(x+h) - f(x)) / h
        return (f(x + h) - f(x)) / h;

    case DiffMethod::Central:
        // 中心差分 O(h²): f'(x) ≈ (f(x+h) - f(x-h)) / (2h)
        return (f(x + h) - f(x - h)) / (2.0 * h);

    case DiffMethod::Richardson: {
        // Richardson 外推 O(h⁴):
        // D(h)   = (f(x+h) - f(x-h)) / (2h)        — O(h²)
        // D(h/2) = (f(x+h/2) - f(x-h/2)) / h       — O(h²)
        // R = (4·D(h/2) - D(h)) / 3                  — O(h⁴)
        double d1 = (f(x + h) - f(x - h)) / (2.0 * h);
        double h2 = h * 0.5;
        double d2 = (f(x + h2) - f(x - h2)) / (2.0 * h2);
        return (4.0 * d2 - d1) / 3.0;
    }
    }

    // fallback: 中心差分
    return (f(x + h) - f(x - h)) / (2.0 * h);
}

// ============================================================================
// second_derivative — 二阶导数 (中心差分)
// ============================================================================

double second_derivative(
    const std::function<double(double)>& f,
    double x,
    double h) noexcept
{
    if (!f) return 0.0;
    h = safe_h(h);

    // f''(x) ≈ (f(x+h) - 2·f(x) + f(x-h)) / h²
    // 数值稳定: 先算差再除，减少灾难性抵消
    double fp = f(x + h);
    double fc = f(x);
    double fm = f(x - h);
    return (fp - 2.0 * fc + fm) / (h * h);
}

// ============================================================================
// gradient — 多元函数梯度
// ============================================================================

std::vector<double> gradient(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    double h) noexcept
{
    const std::size_t n = x.size();
    std::vector<double> grad(n, 0.0);
    if (!f || n == 0) return grad;
    h = safe_h(h);

    // 工作副本，逐分量扰动
    std::vector<double> xp(x.begin(), x.end());

    for (std::size_t i = 0; i < n; ++i) {
        double orig = xp[i];

        // 中心差分: ∂f/∂xᵢ ≈ (f(x + hᵢ) - f(x - hᵢ)) / (2h)
        xp[i] = orig + h;
        double fp = f(xp);
        xp[i] = orig - h;
        double fm = f(xp);
        xp[i] = orig;

        grad[i] = (fp - fm) / (2.0 * h);
    }

    return grad;
}

// ============================================================================
// jacobian — 向量函数的 Jacobian 矩阵
// ============================================================================

std::vector<std::vector<double>> jacobian(
    const std::function<std::vector<double>(std::span<const double>)>& f,
    std::span<const double> x,
    double h) noexcept
{
    std::vector<std::vector<double>> jac;
    if (!f || x.empty()) return jac;
    h = safe_h(h);

    const std::size_t n = x.size();
    std::vector<double> xp(x.begin(), x.end());

    // 先求一次 f(x) 确定输出维度
    auto f0 = f(x);
    const std::size_t m = f0.size();
    if (m == 0) return jac;

    // J[i][j] = ∂fᵢ/∂xⱼ, 行优先 m×n
    jac.resize(m, std::vector<double>(n, 0.0));

    for (std::size_t j = 0; j < n; ++j) {
        double orig = xp[j];

        xp[j] = orig + h;
        auto fp = f(xp);
        xp[j] = orig - h;
        auto fm = f(xp);
        xp[j] = orig;

        double inv2h = 1.0 / (2.0 * h);
        for (std::size_t i = 0; i < m; ++i) {
            jac[i][j] = (fp[i] - fm[i]) * inv2h;
        }
    }

    return jac;
}

// ============================================================================
// hessian — 二阶 Hessian 矩阵 (对称)
// ============================================================================

std::vector<std::vector<double>> hessian(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    double h) noexcept
{
    const std::size_t n = x.size();
    std::vector<std::vector<double>> H(n, std::vector<double>(n, 0.0));
    if (!f || n == 0) return H;
    h = safe_h(h);

    std::vector<double> xp(x.begin(), x.end());

    // 对角元素: ∂²f/∂xᵢ² ≈ (f(x+hᵢ) - 2f(x) + f(x-hᵢ)) / h²
    // 交叉项:   ∂²f/(∂xᵢ∂xⱼ) ≈ (f(x+hᵢ+hⱼ) - f(x+hᵢ-hⱼ) - f(x-hᵢ+hⱼ) + f(x-hᵢ-hⱼ)) / (4h²)
    double h2 = h * h;

    for (std::size_t i = 0; i < n; ++i) {
        // 对角元素
        double orig_i = xp[i];

        xp[i] = orig_i + h;
        double fpi = f(xp);
        xp[i] = orig_i - h;
        double fmi = f(xp);
        xp[i] = orig_i;
        double fc = f(xp);

        H[i][i] = (fpi - 2.0 * fc + fmi) / h2;

        // 交叉项 (只算上三角，利用对称性)
        for (std::size_t j = i + 1; j < n; ++j) {
            double orig_j = xp[j];

            // f(x + hᵢ + hⱼ)
            xp[i] = orig_i + h;
            xp[j] = orig_j + h;
            double fpp = f(xp);

            // f(x + hᵢ - hⱼ)
            xp[j] = orig_j - h;
            double fpm = f(xp);

            // f(x - hᵢ + hⱼ)
            xp[i] = orig_i - h;
            xp[j] = orig_j + h;
            double fmp = f(xp);

            // f(x - hᵢ - hⱼ)
            xp[j] = orig_j - h;
            double fmm = f(xp);

            // 恢复
            xp[i] = orig_i;
            xp[j] = orig_j;

            double val = (fpp - fpm - fmp + fmm) / (4.0 * h2);
            H[i][j] = val;
            H[j][i] = val;  // 对称
        }
    }

    return H;
}

// ============================================================================
// directional_derivative — 方向导数
// ============================================================================

double directional_derivative(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    std::span<const double> dir,
    double h) noexcept
{
    if (!f || x.empty() || dir.empty() || x.size() != dir.size()) return 0.0;
    h = safe_h(h);

    const std::size_t n = x.size();

    // 归一化方向向量
    double norm = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        norm += dir[i] * dir[i];
    }
    norm = std::sqrt(norm);
    if (norm < 1e-300) return 0.0;  // 零向量

    double inv_norm = 1.0 / norm;

    // x + h·d̂ 和 x - h·d̂
    std::vector<double> xp(n), xm(n);
    for (std::size_t i = 0; i < n; ++i) {
        double d = dir[i] * inv_norm;
        xp[i] = x[i] + h * d;
        xm[i] = x[i] - h * d;
    }

    // 中心差分
    return (f(xp) - f(xm)) / (2.0 * h);
}

// ============================================================================
// sensitivity — 参数灵敏度 (偏导数绝对值)
// ============================================================================

double sensitivity(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    std::size_t param_idx,
    double h) noexcept
{
    if (!f || x.empty() || param_idx >= x.size()) return 0.0;
    h = safe_h(h);

    std::vector<double> xp(x.begin(), x.end());
    double orig = xp[param_idx];

    xp[param_idx] = orig + h;
    double fp = f(xp);
    xp[param_idx] = orig - h;
    double fm = f(xp);

    return std::abs((fp - fm) / (2.0 * h));
}

// ============================================================================
// adaptive_step — 自适应步长选择
// ============================================================================

double adaptive_step(
    const std::function<double(double)>& f,
    double x) noexcept
{
    if (!f) return 1e-8;

    // 中心差分最优步长: h ≈ ε^(1/3) · scale
    // ε_mach ≈ 2.22e-16 → ε^(1/3) ≈ 6.06e-6
    constexpr double cbrt_eps = 6.055454452393343e-6;  // std::cbrt(2.2204460492503131e-16)

    // scale = max(|x|, 1) 避免 x=0 时步长过小
    double scale = std::max(std::abs(x), 1.0);

    // 考虑函数值量级: 如果 |f(x)| 很大，需要更大步长
    double fx = std::abs(f(x));
    if (fx > 1.0) {
        // h ≈ ε^(1/3) · max(|x|, 1) · |f(x)|^(1/3) 的简化版
        // 避免过度放大，取 cbrt(fx) 但限制上界
        double fx_scale = std::cbrt(fx);
        fx_scale = std::min(fx_scale, 1e4);  // 上界防止步长过大
        scale *= fx_scale;
    }

    double h = cbrt_eps * scale;

    // 限制范围 [1e-12, 1e-2]
    h = std::max(h, 1e-12);
    h = std::min(h, 1e-2);

    return h;
}

} // namespace hola::math
