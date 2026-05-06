// hola/core/numeric_diff.h - 数值微分与灵敏度基元
// 为动画曲线求导、参数灵敏度分析、优化器梯度计算提供共享基元
// 零外部依赖，数值稳定优先
#pragma once

#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <span>
#include <vector>

namespace hola::math {

// ============================================================================
// 微分方法枚举
// ============================================================================

enum class DiffMethod : int {
    Forward,    // 前向差分 O(h)
    Central,    // 中心差分 O(h²)
    Richardson  // Richardson 外推 O(h⁴)
};

// ============================================================================
// 一元函数数值导数
// ============================================================================

// 一元函数数值导数
// f: 被微分函数
// x: 求导点
// h: 步长 (默认 1e-8)
// method: 微分方法 (默认 Central)
[[nodiscard]] double derivative(
    const std::function<double(double)>& f,
    double x,
    double h = 1e-8,
    DiffMethod method = DiffMethod::Central) noexcept;

// 二阶导数 — 中心差分: f''(x) ≈ (f(x+h) - 2f(x) + f(x-h)) / h²
[[nodiscard]] double second_derivative(
    const std::function<double(double)>& f,
    double x,
    double h = 1e-5) noexcept;

// ============================================================================
// 多元函数微分
// ============================================================================

// 多元函数梯度: ∂f/∂xᵢ 对每个分量
[[nodiscard]] std::vector<double> gradient(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    double h = 1e-8) noexcept;

// 向量函数的 Jacobian 矩阵 (行优先)
// J[i][j] = ∂fᵢ/∂xⱼ
[[nodiscard]] std::vector<std::vector<double>> jacobian(
    const std::function<std::vector<double>(std::span<const double>)>& f,
    std::span<const double> x,
    double h = 1e-8) noexcept;

// 二阶 Hessian 矩阵 (对称)
// H[i][j] = ∂²f / (∂xᵢ ∂xⱼ)
[[nodiscard]] std::vector<std::vector<double>> hessian(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    double h = 1e-5) noexcept;

// ============================================================================
// 方向导数与灵敏度
// ============================================================================

// 方向导数: Dᵥf(x) = lim_{t→0} (f(x + t·dir) - f(x)) / t
// dir 不要求单位化，内部会归一化
[[nodiscard]] double directional_derivative(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    std::span<const double> dir,
    double h = 1e-8) noexcept;

// 参数灵敏度: |∂f/∂x_{param_idx}|
[[nodiscard]] double sensitivity(
    const std::function<double(std::span<const double>)>& f,
    std::span<const double> x,
    std::size_t param_idx,
    double h = 1e-8) noexcept;

// ============================================================================
// 自适应步长
// ============================================================================

// 基于机器精度和函数值量级自动选择步长
// h ≈ ε^(1/3) * max(|x|, 1) (中心差分最优步长)
[[nodiscard]] double adaptive_step(
    const std::function<double(double)>& f,
    double x) noexcept;

} // namespace hola::math
