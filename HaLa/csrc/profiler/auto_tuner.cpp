#include "auto_tuner.hpp"
#include <algorithm>
#include <random>
#include <cmath>
#include <limits>

namespace hala {
namespace profiler {

AutoTuner::AutoTuner()
    : objective_(TuningObjective::MINIMIZE_TIME),
      strategy_(SearchStrategy::GRID_SEARCH),
      best_score_(std::numeric_limits<double>::max()) {
}

AutoTuner::~AutoTuner() {
}

void AutoTuner::set_objective(TuningObjective objective) {
    objective_ = objective;
}

void AutoTuner::set_search_strategy(SearchStrategy strategy) {
    strategy_ = strategy;
}

void AutoTuner::add_parameter(const std::string& name, int min_value, int max_value, int step) {
    ParameterRange range;
    range.name = name;
    range.min_value = min_value;
    range.max_value = max_value;
    range.step = step;
    range.is_discrete = true;
    parameter_ranges_.push_back(range);
}

void AutoTuner::add_parameter(const std::string& name, const std::vector<std::string>& options) {
    ParameterRange range;
    range.name = name;
    range.options = options;
    range.is_discrete = false;
    parameter_ranges_.push_back(range);
}

void AutoTuner::set_evaluation_function(
    std::function<double(const TuningParameters&)> eval_func) {
    eval_func_ = eval_func;
}

TuningResult AutoTuner::run(int max_iterations) {
    if (!eval_func_) {
        return TuningResult();
    }

    results_.clear();
    best_score_ = std::numeric_limits<double>::max();

    TuningResult result;

    switch (strategy_) {
        case SearchStrategy::GRID_SEARCH:
            result = grid_search(max_iterations);
            break;
        case SearchStrategy::RANDOM_SEARCH:
            result = random_search(max_iterations);
            break;
        case SearchStrategy::BAYESIAN_OPTIMIZATION:
            result = bayesian_optimization(max_iterations);
            break;
        case SearchStrategy::GENETIC_ALGORITHM:
            result = genetic_algorithm(max_iterations);
            break;
        case SearchStrategy::SIMULATED_ANNEALING:
            result = simulated_annealing(max_iterations);
            break;
    }

    return result;
}

TuningResult AutoTuner::grid_search(int max_iterations) {
    // 网格搜索：遍历所有参数组合
    std::function<void(size_t, TuningParameters&)> search;
    search = [&](size_t param_idx, TuningParameters& params) {
        if (param_idx >= parameter_ranges_.size()) {
            double score = evaluate(params);

            TuningResult result;
            result.parameters = params;
            result.performance_score = score;
            results_.push_back(result);

            if (score < best_score_) {
                best_score_ = score;
                best_parameters_ = params;
            }
            return;
        }

        const auto& range = parameter_ranges_[param_idx];

        if (range.is_discrete) {
            for (int value = range.min_value; value <= range.max_value; value += range.step) {
                if (range.name == "thread_count") {
                    params.thread_count = value;
                } else if (range.name == "vector_width") {
                    params.vector_width = value;
                } else if (range.name == "unroll_factor") {
                    params.unroll_factor = value;
                } else if (range.name == "cache_line_size") {
                    params.cache_line_size = value;
                }

                search(param_idx + 1, params);

                if (results_.size() >= static_cast<size_t>(max_iterations)) {
                    return;
                }
            }
        } else {
            for (const auto& option : range.options) {
                if (range.name == "memory_layout") {
                    params.memory_layout = option;
                }

                search(param_idx + 1, params);

                if (results_.size() >= static_cast<size_t>(max_iterations)) {
                    return;
                }
            }
        }
    };

    TuningParameters params;
    search(0, params);

    TuningResult result;
    result.parameters = best_parameters_;
    result.performance_score = best_score_;
    return result;
}

TuningResult AutoTuner::random_search(int max_iterations) {
    // 随机搜索
    for (int i = 0; i < max_iterations; i++) {
        TuningParameters params = generate_random_parameters();
        double score = evaluate(params);

        TuningResult result;
        result.parameters = params;
        result.performance_score = score;
        results_.push_back(result);

        if (score < best_score_) {
            best_score_ = score;
            best_parameters_ = params;
        }
    }

    TuningResult result;
    result.parameters = best_parameters_;
    result.performance_score = best_score_;
    return result;
}

TuningResult AutoTuner::bayesian_optimization(int max_iterations) {
    // 贝叶斯优化（简化实现）
    // 实际应用中需要使用高斯过程等方法

    // 先进行一些随机采样
    int initial_samples = std::min(10, max_iterations / 2);
    for (int i = 0; i < initial_samples; i++) {
        TuningParameters params = generate_random_parameters();
        double score = evaluate(params);

        TuningResult result;
        result.parameters = params;
        result.performance_score = score;
        results_.push_back(result);

        if (score < best_score_) {
            best_score_ = score;
            best_parameters_ = params;
        }
    }

    // 然后基于已有结果进行优化
    for (int i = initial_samples; i < max_iterations; i++) {
        // 简化：在最佳参数附近搜索
        TuningParameters params = best_parameters_;

        // 随机扰动
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> dis(-0.2, 0.2);

        params.thread_count = std::max(1, static_cast<int>(params.thread_count * (1.0 + dis(gen))));
        params.vector_width = std::max(1, static_cast<int>(params.vector_width * (1.0 + dis(gen))));

        double score = evaluate(params);

        TuningResult result;
        result.parameters = params;
        result.performance_score = score;
        results_.push_back(result);

        if (score < best_score_) {
            best_score_ = score;
            best_parameters_ = params;
        }
    }

    TuningResult result;
    result.parameters = best_parameters_;
    result.performance_score = best_score_;
    return result;
}

TuningResult AutoTuner::genetic_algorithm(int max_iterations) {
    const int population_size = 20;
    const double mutation_rate = 0.1;
    const double crossover_rate = 0.7;

    // 初始化种群
    std::vector<TuningParameters> population;
    for (int i = 0; i < population_size; i++) {
        population.push_back(generate_random_parameters());
    }

    std::random_device rd;
    std::mt19937 gen(rd());

    for (int generation = 0; generation < max_iterations / population_size; generation++) {
        // 评估种群
        std::vector<std::pair<double, int>> fitness;
        for (size_t i = 0; i < population.size(); i++) {
            double score = evaluate(population[i]);
            fitness.push_back({score, i});

            if (score < best_score_) {
                best_score_ = score;
                best_parameters_ = population[i];
            }
        }

        // 排序（适应度越小越好）
        std::sort(fitness.begin(), fitness.end());

        // 选择
        std::vector<TuningParameters> new_population;
        for (int i = 0; i < population_size / 2; i++) {
            new_population.push_back(population[fitness[i].second]);
        }

        // 交叉和变异
        std::uniform_real_distribution<> dis(0.0, 1.0);
        while (new_population.size() < static_cast<size_t>(population_size)) {
            int idx1 = gen() % (population_size / 2);
            int idx2 = gen() % (population_size / 2);

            TuningParameters child;
            if (dis(gen) < crossover_rate) {
                child = crossover(new_population[idx1], new_population[idx2]);
            } else {
                child = new_population[idx1];
            }

            if (dis(gen) < mutation_rate) {
                child = mutate(child, mutation_rate);
            }

            new_population.push_back(child);
        }

        population = new_population;
    }

    TuningResult result;
    result.parameters = best_parameters_;
    result.performance_score = best_score_;
    return result;
}

TuningResult AutoTuner::simulated_annealing(int max_iterations) {
    TuningParameters current = generate_random_parameters();
    double current_score = evaluate(current);

    best_parameters_ = current;
    best_score_ = current_score;

    double temperature = 1000.0;
    const double cooling_rate = 0.95;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> dis(0.0, 1.0);

    for (int i = 0; i < max_iterations; i++) {
        // 生成邻居解
        TuningParameters neighbor = mutate(current, 0.3);
        double neighbor_score = evaluate(neighbor);

        // 决定是否接受
        double delta = neighbor_score - current_score;
        if (delta < 0 || dis(gen) < std::exp(-delta / temperature)) {
            current = neighbor;
            current_score = neighbor_score;

            if (current_score < best_score_) {
                best_score_ = current_score;
                best_parameters_ = current;
            }
        }

        temperature *= cooling_rate;
    }

    TuningResult result;
    result.parameters = best_parameters_;
    result.performance_score = best_score_;
    return result;
}

double AutoTuner::evaluate(const TuningParameters& params) {
    if (eval_func_) {
        return eval_func_(params);
    }
    return 0.0;
}

TuningParameters AutoTuner::generate_random_parameters() const {
    TuningParameters params;

    std::random_device rd;
    std::mt19937 gen(rd());

    for (const auto& range : parameter_ranges_) {
        if (range.is_discrete) {
            std::uniform_int_distribution<> dis(
                range.min_value / range.step,
                range.max_value / range.step
            );
            int value = dis(gen) * range.step;

            if (range.name == "thread_count") {
                params.thread_count = value;
            } else if (range.name == "vector_width") {
                params.vector_width = value;
            } else if (range.name == "unroll_factor") {
                params.unroll_factor = value;
            } else if (range.name == "cache_line_size") {
                params.cache_line_size = value;
            }
        } else {
            std::uniform_int_distribution<> dis(0, range.options.size() - 1);
            std::string value = range.options[dis(gen)];

            if (range.name == "memory_layout") {
                params.memory_layout = value;
            }
        }
    }

    return params;
}

TuningParameters AutoTuner::mutate(const TuningParameters& params, double mutation_rate) const {
    TuningParameters mutated = params;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> dis(0.0, 1.0);

    if (dis(gen) < mutation_rate) {
        mutated.thread_count = std::max(1, mutated.thread_count + (gen() % 5 - 2));
    }

    if (dis(gen) < mutation_rate) {
        mutated.vector_width = std::max(1, mutated.vector_width + (gen() % 3 - 1));
    }

    if (dis(gen) < mutation_rate) {
        mutated.unroll_factor = std::max(1, mutated.unroll_factor + (gen() % 3 - 1));
    }

    return mutated;
}

TuningParameters AutoTuner::crossover(const TuningParameters& params1,
                                     const TuningParameters& params2) const {
    TuningParameters child;

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> dis(0.0, 1.0);

    child.thread_count = dis(gen) < 0.5 ? params1.thread_count : params2.thread_count;
    child.vector_width = dis(gen) < 0.5 ? params1.vector_width : params2.vector_width;
    child.enable_simd = dis(gen) < 0.5 ? params1.enable_simd : params2.enable_simd;
    child.enable_prefetch = dis(gen) < 0.5 ? params1.enable_prefetch : params2.enable_prefetch;
    child.memory_layout = dis(gen) < 0.5 ? params1.memory_layout : params2.memory_layout;
    child.cache_line_size = dis(gen) < 0.5 ? params1.cache_line_size : params2.cache_line_size;
    child.unroll_factor = dis(gen) < 0.5 ? params1.unroll_factor : params2.unroll_factor;

    return child;
}

TuningParameters AutoTuner::get_best_parameters() const {
    return best_parameters_;
}

std::vector<TuningResult> AutoTuner::get_all_results() const {
    return results_;
}

std::vector<AutoTuner::OptimizationSuggestion> AutoTuner::generate_suggestions(
    const PerformanceReport& report) const {

    std::vector<OptimizationSuggestion> suggestions;

    // 分析缓存命中率
    auto cache_it = report.counters.find(EventType::CACHE_MISSES);
    if (cache_it != report.counters.end() && cache_it->second.count > 0) {
        OptimizationSuggestion sugg;
        sugg.category = "Cache";
        sugg.description = "High cache miss rate detected. Consider improving data locality.";
        sugg.expected_improvement = 20.0;
        sugg.priority = 1;
        suggestions.push_back(sugg);
    }

    // 分析分支预测
    auto branch_it = report.counters.find(EventType::BRANCH_MISSES);
    if (branch_it != report.counters.end() && branch_it->second.count > 0) {
        OptimizationSuggestion sugg;
        sugg.category = "Branch Prediction";
        sugg.description = "High branch miss rate. Consider using branchless code or profile-guided optimization.";
        sugg.expected_improvement = 10.0;
        sugg.priority = 2;
        suggestions.push_back(sugg);
    }

    // 分析内存使用
    if (report.memory_stats.peak_usage > report.memory_stats.current_usage * 2) {
        OptimizationSuggestion sugg;
        sugg.category = "Memory";
        sugg.description = "High peak memory usage detected. Consider memory pooling or streaming.";
        sugg.expected_improvement = 15.0;
        sugg.priority = 2;
        suggestions.push_back(sugg);
    }

    // 排序建议
    std::sort(suggestions.begin(), suggestions.end(),
              [](const OptimizationSuggestion& a, const OptimizationSuggestion& b) {
                  return a.priority < b.priority;
              });

    return suggestions;
}

std::vector<AutoTuner::VectorizationOpportunity> AutoTuner::analyze_vectorization(
    const std::shared_ptr<CallInfo>& call_tree) const {

    std::vector<VectorizationOpportunity> opportunities;

    // 简化实现：基于函数名和执行时间推断
    std::function<void(const std::shared_ptr<CallInfo>&)> analyze;
    analyze = [&](const std::shared_ptr<CallInfo>& node) {
        if (!node) return;

        // 检查是否是计算密集型函数
        if (node->total_time.count() > 1000000) { // > 1ms
            VectorizationOpportunity opp;
            opp.function_name = node->function_name;
            opp.file_name = node->file_name;
            opp.line_number = node->line_number;
            opp.loop_type = "data-parallel";
            opp.vector_width = 8; // AVX2
            opp.expected_speedup = 3.0;
            opportunities.push_back(opp);
        }

        for (const auto& child : node->children) {
            analyze(child);
        }
    };

    analyze(call_tree);

    return opportunities;
}

std::vector<AutoTuner::MemoryLayoutSuggestion> AutoTuner::analyze_memory_layout(
    const MemoryStats& stats) const {

    std::vector<MemoryLayoutSuggestion> suggestions;

    // 分析大小分布
    size_t small_allocs = 0;
    size_t large_allocs = 0;

    for (const auto& [size, count] : stats.size_distribution) {
        if (size < 1024) {
            small_allocs += count;
        } else {
            large_allocs += count;
        }
    }

    if (small_allocs > large_allocs * 10) {
        MemoryLayoutSuggestion sugg;
        sugg.data_structure = "Small objects";
        sugg.current_layout = "Individual allocations";
        sugg.suggested_layout = "Memory pool";
        sugg.reason = "Many small allocations detected";
        sugg.expected_improvement = 30.0;
        suggestions.push_back(sugg);
    }

    return suggestions;
}

std::vector<AutoTuner::ParallelismSuggestion> AutoTuner::analyze_parallelism(
    const PerformanceReport& report) const {

    std::vector<ParallelismSuggestion> suggestions;

    // 分析热点函数
    for (const auto& hotspot : report.hotspots) {
        if (hotspot.cpu_percentage > 20.0) {
            ParallelismSuggestion sugg;
            sugg.function_name = hotspot.function_name;
            sugg.current_threads = 1;
            sugg.suggested_threads = 4; // 基于典型CPU核心数
            sugg.parallelization_strategy = "OpenMP parallel for";
            sugg.expected_speedup = 3.0;
            suggestions.push_back(sugg);
        }
    }

    return suggestions;
}

} // namespace profiler
} // namespace hala
