# HaLa Profiler - 性能分析和调优工具

高性能的C++性能分析和自动调优库，支持CPU、GPU、内存和I/O分析。

## 功能特性

### 1. CPU性能分析
- **采样模式**：时间采样、事件采样、插桩
- **性能计数器**：CPU周期、指令数、缓存命中率、分支预测
- **调用树分析**：完整的函数调用关系和时间分布
- **热点检测**：自动识别性能瓶颈
- **低开销**：最小化对程序性能的影响

### 2. GPU性能分析
- **设备监控**：GPU利用率、内存使用、温度、功耗
- **内核分析**：内核执行时间、内存传输时间
- **多GPU支持**：同时监控多个GPU设备
- **NVML集成**：支持NVIDIA GPU的详细指标

### 3. 内存分析
- **分配跟踪**：记录所有内存分配和释放
- **泄漏检测**：自动检测内存泄漏
- **栈跟踪**：捕获分配点的调用栈
- **统计分析**：大小分布、分配器统计
- **采样支持**：可配置采样率降低开销

### 4. 可视化
- **火焰图**：SVG格式的交互式火焰图
- **时间线视图**：HTML时间线展示
- **热点报告**：详细的热点分析报告
- **性能报告**：完整的HTML性能报告
- **导出格式**：JSON、Chrome Trace格式

### 5. 自动调优
- **参数搜索**：网格搜索、随机搜索、贝叶斯优化
- **遗传算法**：基于遗传算法的参数优化
- **模拟退火**：全局优化算法
- **优化建议**：自动生成优化建议
- **向量化分析**：识别向量化机会
- **并行度分析**：建议最佳线程数

## 快速开始

### 基本使用

```cpp
#include <hala/profiler/profiler.hpp>

int main() {
    using namespace hala::profiler;
    
    // 获取全局分析器实例
    auto& prof = profiler();
    
    // 启动所有分析器
    prof.start_all();
    
    // 你的代码
    {
        PROFILE_FUNCTION(prof.cpu());
        
        // 计算密集型代码
        for (int i = 0; i < 1000000; i++) {
            // ...
        }
    }
    
    // 停止分析
    prof.stop_all();
    
    // 生成报告
    prof.save_report("performance_report.html", "html");
    
    return 0;
}
```

### CPU性能分析

```cpp
#include <hala/profiler/cpu_profiler.hpp>

void example_cpu_profiling() {
    hala::profiler::CPUProfiler profiler;
    
    // 启动性能分析（时间采样，1ms间隔）
    profiler.start(hala::profiler::SamplingMode::TIME_BASED, 1000);
    
    // 添加性能计数器
    profiler.add_counter(hala::profiler::EventType::CACHE_MISSES);
    profiler.add_counter(hala::profiler::EventType::BRANCH_MISSES);
    
    // 使用RAII进行函数分析
    {
        PROFILE_FUNCTION(profiler);
        
        // 你的代码
        compute_intensive_function();
    }
    
    // 停止分析
    profiler.stop();
    
    // 获取热点
    auto hotspots = profiler.get_hotspots(10);
    for (const auto& hotspot : hotspots) {
        std::cout << hotspot.function_name << ": " 
                  << hotspot.cpu_percentage << "%" << std::endl;
    }
    
    // 生成报告
    auto report = profiler.generate_report();
}
```

### GPU性能分析

```cpp
#include <hala/profiler/gpu_profiler.hpp>

void example_gpu_profiling() {
    hala::profiler::GPUProfiler profiler;
    
    // 初始化
    if (!profiler.initialize()) {
        std::cerr << "Failed to initialize GPU profiler" << std::endl;
        return;
    }
    
    // 启动分析
    profiler.start();
    
    // GPU计算
    {
        PROFILE_GPU_RANGE(profiler, "matrix_multiply");
        
        // CUDA/OpenCL代码
        launch_kernel();
    }
    
    // 同步
    profiler.synchronize();
    
    // 获取指标
    auto metrics = profiler.get_metrics();
    for (const auto& metric : metrics) {
        std::cout << "GPU: " << metric.device_name << std::endl;
        std::cout << "Utilization: " << metric.utilization << "%" << std::endl;
        std::cout << "Memory: " << metric.memory_used / (1024*1024) << " MB" << std::endl;
    }
    
    profiler.stop();
}
```

### 内存分析

```cpp
#include <hala/profiler/memory_profiler.hpp>

void example_memory_profiling() {
    hala::profiler::MemoryProfiler profiler;
    
    // 启用栈跟踪
    profiler.enable_stack_trace(true);
    
    // 设置采样率（10%采样以降低开销）
    profiler.set_sampling_rate(0.1);
    
    // 启动分析
    profiler.start();
    
    // 你的代码
    {
        void* ptr = malloc(1024);
        profiler.record_allocation(ptr, 1024, "malloc");
        
        // 使用内存
        
        profiler.record_deallocation(ptr);
        free(ptr);
    }
    
    // 停止分析
    profiler.stop();
    
    // 获取统计
    auto stats = profiler.get_stats();
    std::cout << "Peak memory: " << stats.peak_usage / (1024*1024) << " MB" << std::endl;
    
    // 检测泄漏
    auto leaks = profiler.detect_leaks();
    if (!leaks.empty()) {
        std::cout << "Memory leaks detected: " << leaks.size() << std::endl;
    }
}
```

### 可视化

```cpp
#include <hala/profiler/visualizer.hpp>

void example_visualization() {
    hala::profiler::Visualizer viz;
    
    // 生成火焰图
    auto report = /* ... 获取性能报告 ... */;
    std::string svg = viz.generate_flame_graph(report, "svg");
    viz.save_to_file(svg, "flamegraph.svg");
    
    // 生成热点报告
    std::string hotspot_html = viz.generate_hotspot_report(
        report.hotspots, "html");
    viz.save_to_file(hotspot_html, "hotspots.html");
    
    // 导出为Chrome Trace格式
    std::vector<hala::profiler::TimelineEvent> events;
    // ... 填充事件 ...
    std::string trace = viz.export_to_chrome_trace(events);
    viz.save_to_file(trace, "trace.json");
    // 在Chrome中打开 chrome://tracing 加载trace.json
}
```

### 自动调优

```cpp
#include <hala/profiler/auto_tuner.hpp>

void example_auto_tuning() {
    hala::profiler::AutoTuner tuner;
    
    // 设置调优目标
    tuner.set_objective(hala::profiler::TuningObjective::MINIMIZE_TIME);
    
    // 设置搜索策略
    tuner.set_search_strategy(hala::profiler::SearchStrategy::GENETIC_ALGORITHM);
    
    // 添加参数范围
    tuner.add_parameter("thread_count", 1, 16, 1);
    tuner.add_parameter("vector_width", 4, 16, 4);
    tuner.add_parameter("memory_layout", {"AoS", "SoA", "AoSoA"});
    
    // 设置评估函数
    tuner.set_evaluation_function([](const hala::profiler::TuningParameters& params) {
        // 运行你的代码并测量性能
        auto start = std::chrono::high_resolution_clock::now();
        
        run_with_parameters(params);
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
        
        return static_cast<double>(duration.count());
    });
    
    // 运行调优
    auto result = tuner.run(100);
    
    // 获取最佳参数
    auto best = tuner.get_best_parameters();
    std::cout << "Best thread count: " << best.thread_count << std::endl;
    std::cout << "Best vector width: " << best.vector_width << std::endl;
    std::cout << "Best memory layout: " << best.memory_layout << std::endl;
}
```

### 优化建议

```cpp
void example_optimization_suggestions() {
    hala::profiler::AutoTuner tuner;
    
    auto report = /* ... 获取性能报告 ... */;
    
    // 生成优化建议
    auto suggestions = tuner.generate_suggestions(report);
    
    std::cout << "Optimization Suggestions:" << std::endl;
    for (const auto& sugg : suggestions) {
        std::cout << "[" << sugg.category << "] " 
                  << sugg.description << std::endl;
        std::cout << "Expected improvement: " 
                  << sugg.expected_improvement << "%" << std::endl;
    }
    
    // 分析向量化机会
    auto call_tree = /* ... 获取调用树 ... */;
    auto vec_opps = tuner.analyze_vectorization(call_tree);
    
    for (const auto& opp : vec_opps) {
        std::cout << "Vectorization opportunity in " 
                  << opp.function_name << std::endl;
        std::cout << "Expected speedup: " << opp.expected_speedup << "x" << std::endl;
    }
    
    // 分析并行度
    auto par_suggs = tuner.analyze_parallelism(report);
    
    for (const auto& sugg : par_suggs) {
        std::cout << "Parallelize " << sugg.function_name << std::endl;
        std::cout << "Suggested threads: " << sugg.suggested_threads << std::endl;
    }
}
```

## 编译

### CMake

```cmake
# 在你的CMakeLists.txt中
add_subdirectory(csrc/profiler)

target_link_libraries(your_target PRIVATE hala_profiler)
```

### 手动编译

```bash
# Windows (MSVC)
cl /std:c++17 /O2 /I. profiler.cpp cpu_profiler.cpp gpu_profiler.cpp memory_profiler.cpp visualizer.cpp auto_tuner.cpp /link pdh.lib psapi.lib dbghelp.lib

# Linux (GCC)
g++ -std=c++17 -O3 -march=native -I. profiler.cpp cpu_profiler.cpp gpu_profiler.cpp memory_profiler.cpp visualizer.cpp auto_tuner.cpp -o libhala_profiler.a
```

## 性能开销

- **CPU采样**：< 1% 开销（1ms采样间隔）
- **GPU分析**：< 0.5% 开销
- **内存分析**：1-5% 开销（取决于采样率）
- **插桩模式**：5-10% 开销

## 平台支持

- **Windows**：完整支持（Windows 7+）
- **Linux**：完整支持
- **macOS**：基本支持

## 依赖

- C++17编译器
- Windows：PDH、PSAPI、DbgHelp
- NVIDIA GPU：NVML（可选）
- AMD GPU：ADL（可选）

## 许可证

MIT License

## 贡献

欢迎提交问题和拉取请求。
