#pragma once
// hala_errorviz.h - 结果解释与误差可视化
// 冻结对象：误差地图、收敛曲线数据、精度热图数据、诊断摘要

#include <stdint.h>
#include <stddef.h>
#include "hala_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// ── 数据结构 ─────────────────────────────────────────────────────────────────

// 误差地图：参数空间上的误差分布
typedef struct HalaErrorMap {
    double*  param_values;   // 参数坐标，长度 n_points
    double*  error_values;   // 对应误差，长度 n_points
    size_t   n_points;
    double   param_lo;
    double   param_hi;
    double   error_min;
    double   error_max;
    double   error_mean;
    const char* param_name;
    const char* error_label;
} HalaErrorMap;

// 收敛曲线：迭代次数 vs 误差
typedef struct HalaConvergenceCurve {
    int*     iterations;     // 迭代次数序列
    double*  errors;         // 对应误差序列
    size_t   n_points;
    double   final_error;
    int      converged;
    int      iter_at_convergence;
    double   convergence_rate; // 估计收敛阶
} HalaConvergenceCurve;

// 二维精度热图：两个参数轴上的精度分布
typedef struct HalaPrecisionHeatmap {
    double*  values;         // shape: [n_rows * n_cols]，行主序
    size_t   n_rows;
    size_t   n_cols;
    double   axis0_lo, axis0_hi;
    double   axis1_lo, axis1_hi;
    const char* axis0_name;
    const char* axis1_name;
    double   vmin, vmax;     // 色标范围
} HalaPrecisionHeatmap;

// 诊断摘要：汇总统计
typedef struct HalaDiagnosticSummary {
    size_t   n_total;
    size_t   n_converged;
    size_t   n_failed;
    double   error_max;
    double   error_mean;
    double   error_median;
    double   error_p95;      // 95 百分位误差
    double   failure_rate;   // n_failed / n_total
    double   mean_iterations;
    double   total_elapsed_ms;
    const char* algorithm_name;
    const char* problem_description;
} HalaDiagnosticSummary;

// ── 函数原型 ─────────────────────────────────────────────────────────────────

// 分配/释放
HALA_API HalaErrorMap*          hala_error_map_new(size_t n_points);
HALA_API void                   hala_error_map_free(HalaErrorMap* m);
HALA_API HalaConvergenceCurve*  hala_convergence_curve_new(size_t n_points);
HALA_API void                   hala_convergence_curve_free(HalaConvergenceCurve* c);
HALA_API HalaPrecisionHeatmap*  hala_heatmap_new(size_t n_rows, size_t n_cols);
HALA_API void                   hala_heatmap_free(HalaPrecisionHeatmap* h);

// 从误差序列构建收敛曲线（自动估计收敛阶）
HALA_API int hala_build_convergence_curve(
    const double* errors, const int* iters,
    size_t n, double tol,
    HalaConvergenceCurve* out
);

// 从扫描结果构建误差地图
HALA_API int hala_build_error_map(
    const double* params, const double* errors,
    size_t n, const char* param_name,
    HalaErrorMap* out
);

// 计算诊断摘要
HALA_API HalaDiagnosticSummary hala_compute_summary(
    const double* errors, const int* converged,
    size_t n, const char* algo_name
);

// 将摘要序列化为字符串
HALA_API int hala_summary_to_str(
    const HalaDiagnosticSummary* s,
    char* buf, int buf_size
);

// 估计收敛阶（线性回归 log(e_n) vs n）
HALA_API double hala_estimate_convergence_order(
    const double* errors, size_t n
);

#ifdef __cplusplus
} // extern "C"
#endif
