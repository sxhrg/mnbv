// hola/simd/kernel_tuner.h - kernel启动参数调优
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola::simd {

struct KernelParam {
    std::string name;
    i32 value = 0;
    i32 min_value = 0;
    i32 max_value = 0;
    i32 step = 1;
};

struct KernelConfig {
    std::string kernel_name;
    std::vector<KernelParam> params;
};

struct BenchmarkResult {
    KernelConfig config;
    f64 elapsed_ms = 0.0;
    f64 throughput = 0.0;
};

class KernelTuner {
public:
    // 设置整个kernel配置
    Status set_config(KernelConfig config);

    // 为指定kernel添加单个参数
    Status add_param(std::string kernel, KernelParam param);

    // 网格搜索最优参数
    // benchmark函数接收当前参数组合，返回吞吐量（越大越好）
    using BenchmarkFunc = std::function<f64(std::span<const std::pair<std::string, i32>>)>;
    Result<BenchmarkResult> tune(std::string_view kernel, BenchmarkFunc benchmark);

    // 获取某kernel的最优结果
    const BenchmarkResult* best_config(std::string_view kernel) const;

    // 清除所有配置和结果
    void clear();

private:
    std::unordered_map<std::string, KernelConfig> configs_;
    std::unordered_map<std::string, BenchmarkResult> results_;
};

} // namespace hola::simd
