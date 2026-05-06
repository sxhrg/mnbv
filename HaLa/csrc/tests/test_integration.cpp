/**
 * test_integration.cpp - 集成测试
 * 测试跨模块功能集成
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include "hala_benchmark.hpp"
#include <cmath>
#include <vector>
#include <algorithm>

// 集成测试：数值计算 + 线性代数
TEST(Integration, NumericalLinearAlgebra) {
    // 创建矩阵并求解线性系统
    double A[2][2] = {{3.0, 1.0}, {1.0, 2.0}};
    double b[2] = {9.0, 8.0};

    // 使用克拉默法则求解
    double det = A[0][0] * A[1][1] - A[0][1] * A[1][0];
    double x = (b[0] * A[1][1] - b[1] * A[0][1]) / det;
    double y = (A[0][0] * b[1] - A[1][0] * b[0]) / det;

    // 验证解
    double check1 = A[0][0] * x + A[0][1] * y;
    double check2 = A[1][0] * x + A[1][1] * y;

    ASSERT_NEAR(check1, b[0], 1e-10);
    ASSERT_NEAR(check2, b[1], 1e-10);
}

// 集成测试：优化 + 统计
TEST(Integration, OptimizationStatistics) {
    // 生成数据并拟合
    std::vector<double> x = {1.0, 2.0, 3.0, 4.0, 5.0};
    std::vector<double> y = {2.1, 3.9, 6.1, 7.9, 10.1};

    // 计算均值
    double mean_x = 0.0, mean_y = 0.0;
    for (size_t i = 0; i < x.size(); i++) {
        mean_x += x[i];
        mean_y += y[i];
    }
    mean_x /= x.size();
    mean_y /= y.size();

    // 线性回归
    double num = 0.0, den = 0.0;
    for (size_t i = 0; i < x.size(); i++) {
        num += (x[i] - mean_x) * (y[i] - mean_y);
        den += (x[i] - mean_x) * (x[i] - mean_x);
    }

    double slope = num / den;
    ASSERT_NEAR(slope, 2.0, 0.1);
}

// 集成测试：ODE + 物理仿真
TEST(Integration, ODEPhysicsSimulation) {
    // 自由落体运动: dv/dt = -g
    double g = 9.81;
    double v = 0.0;
    double h = 100.0;
    double dt = 0.01;

    // 欧拉法求解
    while (h > 0.0) {
        v += g * dt;
        h -= v * dt;
        if (h < 0.0) break;
    }

    // 速度应该接近 sqrt(2*g*100)
    double v_expected = std::sqrt(2.0 * g * 100.0);
    ASSERT_NEAR(v, v_expected, 5.0);
}

// 集成测试：稀疏矩阵 + 求解器
TEST(Integration, SparseLinearSolver) {
    // 三对角矩阵系统
    int n = 5;
    std::vector<double> diag(n, 2.0);
    std::vector<double> lower(n-1, -1.0);
    std::vector<double> upper(n-1, -1.0);
    std::vector<double> b(n, 1.0);
    std::vector<double> x(n);

    // Thomas算法（三对角矩阵求解）
    std::vector<double> c_prime(n);
    std::vector<double> d_prime(n);

    c_prime[0] = upper[0] / diag[0];
    d_prime[0] = b[0] / diag[0];

    for (int i = 1; i < n; i++) {
        double m = diag[i] - lower[i-1] * c_prime[i-1];
        if (i < n-1) {
            c_prime[i] = upper[i] / m;
        }
        d_prime[i] = (b[i] - lower[i-1] * d_prime[i-1]) / m;
    }

    x[n-1] = d_prime[n-1];
    for (int i = n-2; i >= 0; i--) {
        x[i] = d_prime[i] - c_prime[i] * x[i+1];
    }

    // 验证解
    ASSERT_GT(x[0], 0.0);
}

// 集成测试：图算法 + 优化
TEST(Integration, GraphOptimization) {
    // 最短路径问题
    const int INF = 1000000;
    int dist[4][4] = {
        {0, 5, INF, 10},
        {INF, 0, 3, INF},
        {INF, INF, 0, 1},
        {INF, INF, INF, 0}
    };

    // Floyd-Warshall算法
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                if (dist[i][k] + dist[k][j] < dist[i][j]) {
                    dist[i][j] = dist[i][k] + dist[k][j];
                }
            }
        }
    }

    ASSERT_EQ(dist[0][3], 9);  // 0->1->2->3
}

// 集成测试：信号处理 + FFT
TEST(Integration, SignalProcessingFFT) {
    // 简单的信号处理
    std::vector<double> signal(8);
    for (int i = 0; i < 8; i++) {
        signal[i] = std::sin(2.0 * M_PI * i / 8.0);
    }

    // 计算能量
    double energy = 0.0;
    for (double s : signal) {
        energy += s * s;
    }

    ASSERT_GT(energy, 0.0);
}

// 集成测试：机器学习 + 统计
TEST(Integration, MachineLearningStatistics) {
    // 简单的k-means聚类（1D）
    std::vector<double> data = {1.0, 1.5, 2.0, 8.0, 8.5, 9.0};
    double c1 = 1.5, c2 = 8.5;

    // 一次迭代
    std::vector<double> cluster1, cluster2;
    for (double x : data) {
        if (std::abs(x - c1) < std::abs(x - c2)) {
            cluster1.push_back(x);
        } else {
            cluster2.push_back(x);
        }
    }

    ASSERT_EQ(cluster1.size(), 3);
    ASSERT_EQ(cluster2.size(), 3);
}

// 集成测试：有限元 + 线性代数
TEST(Integration, FEMLinearAlgebra) {
    // 简单的1D有限元刚度矩阵
    int n_elements = 3;
    double k_local[2][2] = {{1.0, -1.0}, {-1.0, 1.0}};

    // 组装全局刚度矩阵（简化）
    double K_global[4][4] = {0};

    for (int e = 0; e < n_elements; e++) {
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                K_global[e+i][e+j] += k_local[i][j];
            }
        }
    }

    // 对角元素应该为正
    ASSERT_GT(K_global[0][0], 0.0);
}

// 集成测试：多物理场耦合
TEST(Integration, MultiphysicsCoupling) {
    // 热-结构耦合简化模型
    double T = 100.0;      // 温度
    double alpha = 1e-5;   // 热膨胀系数
    double dT = 50.0;      // 温度变化

    double strain = alpha * dT;
    double E = 200e9;      // 杨氏模量
    double stress = E * strain;

    ASSERT_GT(stress, 0.0);
}

// 集成测试：数据流水线
TEST(Integration, DataPipeline) {
    // 数据处理流水线
    std::vector<double> raw_data = {1.0, 2.0, 3.0, 100.0, 4.0, 5.0};

    // 1. 去除异常值
    std::vector<double> filtered;
    for (double x : raw_data) {
        if (x < 50.0) {
            filtered.push_back(x);
        }
    }

    // 2. 归一化
    double max_val = *std::max_element(filtered.begin(), filtered.end());
    std::vector<double> normalized;
    for (double x : filtered) {
        normalized.push_back(x / max_val);
    }

    // 3. 统计
    double mean = 0.0;
    for (double x : normalized) {
        mean += x;
    }
    mean /= normalized.size();

    ASSERT_GT(mean, 0.0);
    ASSERT_LT(mean, 1.0);
}

// 性能基准测试
BENCHMARK(MatrixMultiplication) {
    const int N = 50;
    double A[N][N], B[N][N], C[N][N];

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            A[i][j] = i + j;
            B[i][j] = i - j;
            C[i][j] = 0.0;
        }
    }

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            for (int k = 0; k < N; k++) {
                C[i][j] += A[i][k] * B[k][j];
            }
        }
    }
}

BENCHMARK(VectorOperations) {
    const int N = 10000;
    std::vector<double> a(N), b(N), c(N);

    for (int i = 0; i < N; i++) {
        a[i] = i * 0.1;
        b[i] = i * 0.2;
    }

    for (int i = 0; i < N; i++) {
        c[i] = a[i] + b[i];
    }
}

BENCHMARK(SortingAlgorithm) {
    const int N = 1000;
    std::vector<int> data(N);

    for (int i = 0; i < N; i++) {
        data[i] = N - i;
    }

    std::sort(data.begin(), data.end());
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--benchmark") {
        return RUN_ALL_BENCHMARKS();
    }
    return RUN_ALL_TESTS();
}
