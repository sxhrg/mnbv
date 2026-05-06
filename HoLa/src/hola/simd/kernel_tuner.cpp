// hola/simd/kernel_tuner.cpp - kernel启动参数调优实现
#include "hola/simd/kernel_tuner.h"

#include <chrono>
#include <limits>

namespace hola::simd {

Status KernelTuner::set_config(KernelConfig config) {
    if (config.kernel_name.empty()) {
        return Status::invalid_argument("kernel_name cannot be empty", "kernel_tuner");
    }
    for (auto& p : config.params) {
        if (p.name.empty()) {
            return Status::invalid_argument("param name cannot be empty", "kernel_tuner");
        }
        if (p.step <= 0) {
            return Status::invalid_argument("param step must be > 0", "kernel_tuner");
        }
        if (p.min_value > p.max_value) {
            return Status::invalid_argument("param min_value > max_value", "kernel_tuner");
        }
    }
    std::string name = config.kernel_name;
    configs_[name] = std::move(config);
    return {};
}

Status KernelTuner::add_param(std::string kernel, KernelParam param) {
    if (kernel.empty()) {
        return Status::invalid_argument("kernel name cannot be empty", "kernel_tuner");
    }
    if (param.name.empty()) {
        return Status::invalid_argument("param name cannot be empty", "kernel_tuner");
    }
    if (param.step <= 0) {
        return Status::invalid_argument("param step must be > 0", "kernel_tuner");
    }
    if (param.min_value > param.max_value) {
        return Status::invalid_argument("param min_value > max_value", "kernel_tuner");
    }
    configs_[kernel].kernel_name = kernel;
    configs_[kernel].params.push_back(std::move(param));
    return {};
}

Result<BenchmarkResult> KernelTuner::tune(std::string_view kernel, BenchmarkFunc benchmark) {
    auto it = configs_.find(std::string(kernel));
    if (it == configs_.end()) {
        return Status::not_found("kernel config not found: " + std::string(kernel), "kernel_tuner");
    }
    if (!benchmark) {
        return Status::invalid_argument("benchmark function is null", "kernel_tuner");
    }

    const auto& cfg = it->second;
    const auto& params = cfg.params;

    if (params.empty()) {
        return Status::invalid_argument("kernel has no params to tune", "kernel_tuner");
    }

    // 构建每个参数的取值范围
    std::vector<std::vector<i32>> ranges;
    ranges.reserve(params.size());
    for (auto& p : params) {
        std::vector<i32> vals;
        for (i32 v = p.min_value; v <= p.max_value; v += p.step) {
            vals.push_back(v);
        }
        if (vals.empty()) {
            vals.push_back(p.min_value);
        }
        ranges.push_back(std::move(vals));
    }

    // 网格搜索：遍历所有参数组合
    f64 best_throughput = -std::numeric_limits<f64>::infinity();
    f64 best_elapsed = 0.0;
    std::vector<std::pair<std::string, i32>> best_combo;

    // 用索引数组遍历笛卡尔积
    std::vector<i32> indices(params.size(), 0);
    std::vector<std::pair<std::string, i32>> current_combo(params.size());

    for (;;) {
        // 构建当前参数组合
        for (size_t i = 0; i < params.size(); ++i) {
            current_combo[i] = {params[i].name, ranges[i][indices[i]]};
        }

        // 计时并运行benchmark
        auto t0 = std::chrono::high_resolution_clock::now();
        f64 throughput = benchmark(current_combo);
        auto t1 = std::chrono::high_resolution_clock::now();
        f64 elapsed = std::chrono::duration<f64, std::milli>(t1 - t0).count();

        if (throughput > best_throughput) {
            best_throughput = throughput;
            best_elapsed = elapsed;
            best_combo = current_combo;
        }

        // 推进索引（最右侧先递增）
        bool done = true;
        for (i32 dim = static_cast<i32>(params.size()) - 1; dim >= 0; --dim) {
            indices[dim]++;
            if (indices[dim] < static_cast<i32>(ranges[dim].size())) {
                done = false;
                break;
            }
            indices[dim] = 0;
        }
        if (done) break;
    }

    // 构建最优配置
    BenchmarkResult result;
    result.config.kernel_name = std::string(kernel);
    for (auto& [name, val] : best_combo) {
        KernelParam p;
        p.name = name;
        p.value = val;
        // 从原始配置复制min/max/step
        for (auto& orig : params) {
            if (orig.name == name) {
                p.min_value = orig.min_value;
                p.max_value = orig.max_value;
                p.step = orig.step;
                break;
            }
        }
        result.config.params.push_back(std::move(p));
    }
    result.elapsed_ms = best_elapsed;
    result.throughput = best_throughput;

    results_[std::string(kernel)] = result;
    return result;
}

const BenchmarkResult* KernelTuner::best_config(std::string_view kernel) const {
    auto it = results_.find(std::string(kernel));
    if (it == results_.end()) return nullptr;
    return &it->second;
}

void KernelTuner::clear() {
    configs_.clear();
    results_.clear();
}

} // namespace hola::simd
