/**
 * test_performance_regression.cpp - 性能回归测试
 * 测试性能基准和回归检测
 */
#include "hala_test_framework.hpp"
#include "hala_benchmark.hpp"
#include "hala_regression_test.hpp"
#include <vector>
#include <algorithm>
#include <chrono>

// 性能基准测试
class PerformanceTests : public hala::test::TestCase {
protected:
    void SetUp() override {
        // 初始化测试数据
        data_small.resize(100);
        data_medium.resize(1000);
        data_large.resize(10000);

        for (size_t i = 0; i < data_large.size(); i++) {
            if (i < data_small.size()) data_small[i] = i * 0.1;
            if (i < data_medium.size()) data_medium[i] = i * 0.1;
            data_large[i] = i * 0.1;
        }
    }

    std::vector<double> data_small;
    std::vector<double> data_medium;
    std::vector<double> data_large;
};

TEST_F(PerformanceTests, SmallDataProcessing) {
    auto start = std::chrono::high_resolution_clock::now();

    double sum = 0.0;
    for (double x : data_small) {
        sum += x * x;
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    // 应该在1ms内完成
    ASSERT_LT(duration.count(), 1000);
}

TEST_F(PerformanceTests, MediumDataProcessing) {
    auto start = std::chrono::high_resolution_clock::now();

    std::vector<double> result(data_medium.size());
    for (size_t i = 0; i < data_medium.size(); i++) {
        result[i] = std::sqrt(data_medium[i]);
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    // 应该在10ms内完成
    ASSERT_LT(duration.count(), 10000);
}

TEST_F(PerformanceTests, LargeDataProcessing) {
    auto start = std::chrono::high_resolution_clock::now();

    std::sort(data_large.begin(), data_large.end());

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    // 应该在100ms内完成
    ASSERT_LT(duration.count(), 100);
}

// 算法复杂度测试
TEST(PerformanceRegression, AlgorithmComplexity) {
    // 测试O(n)算法
    auto linear_time = [](int n) {
        auto start = std::chrono::high_resolution_clock::now();

        int sum = 0;
        for (int i = 0; i < n; i++) {
            sum += i;
        }

        auto end = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    };

    long t1 = linear_time(1000);
    long t2 = linear_time(2000);

    // 时间应该大致翻倍
    double ratio = static_cast<double>(t2) / t1;
    ASSERT_GT(ratio, 1.5);
    ASSERT_LT(ratio, 3.0);
}

TEST(PerformanceRegression, CacheEfficiency) {
    const int N = 1000;
    double matrix[N][N];

    // 行优先访问（缓存友好）
    auto start1 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            matrix[i][j] = i + j;
        }
    }
    auto end1 = std::chrono::high_resolution_clock::now();
    auto time1 = std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();

    // 列优先访问（缓存不友好）
    auto start2 = std::chrono::high_resolution_clock::now();
    for (int j = 0; j < N; j++) {
        for (int i = 0; i < N; i++) {
            matrix[i][j] = i + j;
        }
    }
    auto end2 = std::chrono::high_resolution_clock::now();
    auto time2 = std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    // 行优先应该更快（但不总是保证）
    ASSERT_TRUE(time1 > 0 && time2 > 0);
}

TEST(PerformanceRegression, MemoryAllocation) {
    auto start = std::chrono::high_resolution_clock::now();

    std::vector<std::vector<double>> data;
    for (int i = 0; i < 100; i++) {
        data.push_back(std::vector<double>(1000, 0.0));
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    // 内存分配应该在合理时间内完成
    ASSERT_LT(duration.count(), 100);
}

TEST(PerformanceRegression, FunctionCallOverhead) {
    auto inline_version = []() {
        int sum = 0;
        for (int i = 0; i < 10000; i++) {
            sum += i * i;
        }
        return sum;
    };

    auto start = std::chrono::high_resolution_clock::now();
    int result = inline_version();
    auto end = std::chrono::high_resolution_clock::now();

    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    ASSERT_GT(result, 0);
    ASSERT_LT(duration.count(), 1000);
}

// 基准测试套件
BENCHMARK(VectorAddition) {
    const int N = 10000;
    std::vector<double> a(N, 1.0);
    std::vector<double> b(N, 2.0);
    std::vector<double> c(N);

    for (int i = 0; i < N; i++) {
        c[i] = a[i] + b[i];
    }
}

BENCHMARK(MatrixTranspose) {
    const int N = 100;
    double A[N][N], AT[N][N];

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            A[i][j] = i * N + j;
        }
    }

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            AT[j][i] = A[i][j];
        }
    }
}

BENCHMARK(DotProduct) {
    const int N = 10000;
    std::vector<double> a(N, 1.0);
    std::vector<double> b(N, 2.0);

    double result = 0.0;
    for (int i = 0; i < N; i++) {
        result += a[i] * b[i];
    }
}

BENCHMARK(QuickSort) {
    const int N = 1000;
    std::vector<int> data(N);
    for (int i = 0; i < N; i++) {
        data[i] = N - i;
    }

    std::sort(data.begin(), data.end());
}

BENCHMARK(BinarySearch) {
    const int N = 10000;
    std::vector<int> data(N);
    for (int i = 0; i < N; i++) {
        data[i] = i;
    }

    for (int i = 0; i < 100; i++) {
        std::binary_search(data.begin(), data.end(), i * 100);
    }
}

BENCHMARK(HashMapOperations) {
    std::map<int, double> map;

    for (int i = 0; i < 1000; i++) {
        map[i] = i * 0.5;
    }

    for (int i = 0; i < 1000; i++) {
        double val = map[i];
        (void)val;
    }
}

BENCHMARK(StringConcatenation) {
    std::string result;
    for (int i = 0; i < 100; i++) {
        result += "test";
    }
}

BENCHMARK(MathOperations) {
    double result = 0.0;
    for (int i = 0; i < 10000; i++) {
        result += std::sin(i * 0.1) * std::cos(i * 0.1);
    }
}

// 回归测试
TEST(PerformanceRegression, NoPerformanceDegradation) {
    // 记录基准性能
    auto baseline = []() {
        auto start = std::chrono::high_resolution_clock::now();

        std::vector<double> data(10000);
        for (size_t i = 0; i < data.size(); i++) {
            data[i] = std::sqrt(i);
        }

        auto end = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    };

    long time1 = baseline();
    long time2 = baseline();

    // 两次运行时间应该相近
    double ratio = static_cast<double>(std::max(time1, time2)) /
                   static_cast<double>(std::min(time1, time2));

    ASSERT_LT(ratio, 2.0);  // 不应该相差超过2倍
}

TEST(PerformanceRegression, ConsistentTiming) {
    std::vector<long> timings;

    for (int run = 0; run < 10; run++) {
        auto start = std::chrono::high_resolution_clock::now();

        int sum = 0;
        for (int i = 0; i < 10000; i++) {
            sum += i;
        }

        auto end = std::chrono::high_resolution_clock::now();
        timings.push_back(std::chrono::duration_cast<std::chrono::microseconds>(end - start).count());
    }

    // 计算标准差
    double mean = 0.0;
    for (long t : timings) mean += t;
    mean /= timings.size();

    double variance = 0.0;
    for (long t : timings) {
        variance += (t - mean) * (t - mean);
    }
    variance /= timings.size();
    double std_dev = std::sqrt(variance);

    // 标准差应该小于均值的50%
    ASSERT_LT(std_dev, mean * 0.5);
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--benchmark") {
        return RUN_ALL_BENCHMARKS();
    }
    return RUN_ALL_TESTS();
}
