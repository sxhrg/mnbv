#pragma once

#include "profiler_types.hpp"
#include <vector>
#include <functional>
#include <memory>

namespace hala {
namespace profiler {

// 调优目标
enum class TuningObjective {
    MINIMIZE_TIME,
    MINIMIZE_MEMORY,
    MAXIMIZE_THROUGHPUT,
    MINIMIZE_ENERGY,
    BALANCED
};

// 搜索策略
enum class SearchStrategy {
    GRID_SEARCH,
    RANDOM_SEARCH,
    BAYESIAN_OPTIMIZATION,
    GENETIC_ALGORITHM,
    SIMULATED_ANNEALING
};

class AutoTuner {
public:
    AutoTuner();
    ~AutoTuner();

    // 设置调优目标
    void set_objective(TuningObjective objective);

    // 设置搜索策略
    void set_search_strategy(SearchStrategy strategy);

    // 添加参数范围
    void add_parameter(const std::string& name, int min_value, int max_value, int step = 1);
    void add_parameter(const std::string& name, const std::vector<std::string>& options);

    // 设置评估函数
    void set_evaluation_function(
        std::function<double(const TuningParameters&)> eval_func);

    // 运行自动调优
    TuningResult run(int max_iterations = 100);

    // 获取最佳参数
    TuningParameters get_best_parameters() const;

    // 获取所有结果
    std::vector<TuningResult> get_all_results() const;

    // 生成优化建议
    struct OptimizationSuggestion {
        std::string category;
        std::string description;
        double expected_improvement;
        int priority;
    };
    std::vector<OptimizationSuggestion> generate_suggestions(
        const PerformanceReport& report) const;

    // 分析向量化机会
    struct VectorizationOpportunity {
        std::string function_name;
        std::string file_name;
        int line_number;
        std::string loop_type;
        int vector_width;
        double expected_speedup;
    };
    std::vector<VectorizationOpportunity> analyze_vectorization(
        const std::shared_ptr<CallInfo>& call_tree) const;

    // 分析内存布局
    struct MemoryLayoutSuggestion {
        std::string data_structure;
        std::string current_layout;
        std::string suggested_layout;
        std::string reason;
        double expected_improvement;
    };
    std::vector<MemoryLayoutSuggestion> analyze_memory_layout(
        const MemoryStats& stats) const;

    // 分析并行度
    struct ParallelismSuggestion {
        std::string function_name;
        int current_threads;
        int suggested_threads;
        std::string parallelization_strategy;
        double expected_speedup;
    };
    std::vector<ParallelismSuggestion> analyze_parallelism(
        const PerformanceReport& report) const;

private:
    // 搜索算法实现
    TuningResult grid_search(int max_iterations);
    TuningResult random_search(int max_iterations);
    TuningResult bayesian_optimization(int max_iterations);
    TuningResult genetic_algorithm(int max_iterations);
    TuningResult simulated_annealing(int max_iterations);

    // 评估参数
    double evaluate(const TuningParameters& params);

    // 生成随机参数
    TuningParameters generate_random_parameters() const;

    // 参数变异（用于遗传算法）
    TuningParameters mutate(const TuningParameters& params, double mutation_rate) const;

    // 参数交叉（用于遗传算法）
    TuningParameters crossover(const TuningParameters& params1,
                              const TuningParameters& params2) const;

    TuningObjective objective_;
    SearchStrategy strategy_;

    // 参数空间
    struct ParameterRange {
        std::string name;
        int min_value;
        int max_value;
        int step;
        std::vector<std::string> options;
        bool is_discrete;
    };
    std::vector<ParameterRange> parameter_ranges_;

    // 评估函数
    std::function<double(const TuningParameters&)> eval_func_;

    // 结果
    std::vector<TuningResult> results_;
    TuningParameters best_parameters_;
    double best_score_;
};

} // namespace profiler
} // namespace hala
