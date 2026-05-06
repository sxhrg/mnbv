#pragma once
// hala_fallback.h - 精度降级与回退策略
// 冻结对象：降级判定卡、回退路径表、差异比较报告、用户提示模板

#include <stdint.h>
#include <stddef.h>
#include "hala_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// ── 枚举 ────────────────────────────────────────────────────────────────────

typedef enum HalaFallbackPolicy {
    HALA_FALLBACK_NEVER        = 0,  // 从不降级，失败即报错
    HALA_FALLBACK_ON_ERROR     = 1,  // 仅在算法返回错误时降级
    HALA_FALLBACK_ON_TIMEOUT   = 2,  // 超时时降级
    HALA_FALLBACK_ALWAYS       = 3,  // 总是尝试所有实现，取最优
} HalaFallbackPolicy;

typedef enum HalaFallbackStatus {
    HALA_FALLBACK_OK            = 0,
    HALA_FALLBACK_DEGRADED      = 1,  // 使用了降级实现
    HALA_FALLBACK_ALL_FAILED    = 2,
} HalaFallbackStatus;

// ── 数据结构 ─────────────────────────────────────────────────────────────────

// 单个算法实现描述
typedef struct HalaImplDesc {
    const char* name;           // 实现名称，如 "double_gauss", "float_simpson"
    int         priority;       // 优先级（越小越优先）
    double      expected_cost;  // 预期相对计算代价（1.0 = 基准）
    double      precision_bits; // 预期有效位数
} HalaImplDesc;

// 回退链：按优先级排列的实现列表
typedef struct HalaFallbackChain {
    const HalaImplDesc* impls;
    size_t              n_impls;
    HalaFallbackPolicy  policy;
    double              timeout_ms;   // 0 = 不限时
    double              error_thresh; // 误差阈值，超过则触发降级
} HalaFallbackChain;

// 回退结果
typedef struct HalaFallbackResult {
    HalaFallbackStatus status;
    int                impl_used_index; // 实际使用的实现索引
    const char*        impl_used_name;
    int                n_attempts;      // 尝试次数
    double             value;           // 计算结果
    double             error_estimate;  // 误差估计
    double             elapsed_ms;      // 实际耗时
    double             perf_ratio;      // 与首选实现的性能比（>1 表示更慢）
    int                degraded;        // 是否发生了降级
} HalaFallbackResult;

// 降级判定卡（记录一次降级决策）
typedef struct HalaFallbackDecision {
    const char* reason;         // "error", "timeout", "policy_always"
    int         from_impl;
    int         to_impl;
    double      trigger_value;  // 触发降级的误差或耗时
} HalaFallbackDecision;

// ── 函数原型 ─────────────────────────────────────────────────────────────────

// 构建默认回退链（double -> float -> f16 近似）
HALA_API HalaFallbackChain hala_fallback_chain_default(HalaFallbackPolicy policy);

// 执行带回退的标量函数求值
// fn_table: 函数指针数组，与 chain->impls 一一对应，签名 double(*)(double, void*)
typedef double (*HalaScalarFn)(double x, void* ctx);
HALA_API HalaFallbackResult hala_try_with_fallback(
    const HalaFallbackChain* chain,
    const HalaScalarFn*      fn_table,
    double                   input,
    void*                    ctx
);

// 生成差异比较报告（写入 buf，返回实际写入字节数）
HALA_API int hala_fallback_diff_report(
    const HalaFallbackResult* result,
    char*                     buf,
    int                       buf_size
);

// 生成用户提示模板字符串
HALA_API const char* hala_fallback_user_hint(HalaFallbackStatus status);

#ifdef __cplusplus
} // extern "C"
#endif
