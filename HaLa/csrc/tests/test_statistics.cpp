/**
 * test_statistics.cpp - 统计分析测试
 * 测试分布、假设检验、描述统计
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>
#include <algorithm>
#include <numeric>

// 计算均值
double mean(const std::vector<double>& data) {
    return std::accumulate(data.begin(), data.end(), 0.0) / data.size();
}

// 计算方差
double variance(const std::vector<double>& data) {
    double m = mean(data);
    double sum = 0.0;
    for (double x : data) {
        sum += (x - m) * (x - m);
    }
    return sum / (data.size() - 1);
}

// 计算标准差
double std_dev(const std::vector<double>& data) {
    return std::sqrt(variance(data));
}

TEST(Statistics, Mean) {
    std::vector<double> data = {1.0, 2.0, 3.0, 4.0, 5.0};
    double m = mean(data);
    ASSERT_DOUBLE_EQ(m, 3.0);
}

TEST(Statistics, Variance) {
    std::vector<double> data = {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0};
    double var = variance(data);
    ASSERT_NEAR(var, 4.571, 0.01);
}

TEST(Statistics, StandardDeviation) {
    std::vector<double> data = {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0};
    double sd = std_dev(data);
    ASSERT_NEAR(sd, 2.138, 0.01);
}

TEST(Statistics, Median) {
    std::vector<double> data = {1.0, 3.0, 3.0, 6.0, 7.0, 8.0, 9.0};
    std::sort(data.begin(), data.end());
    double median = data[data.size() / 2];
    ASSERT_DOUBLE_EQ(median, 6.0);
}

TEST(Statistics, MedianEven) {
    std::vector<double> data = {1.0, 2.0, 3.0, 4.0};
    std::sort(data.begin(), data.end());
    double median = (data[1] + data[2]) / 2.0;
    ASSERT_DOUBLE_EQ(median, 2.5);
}

TEST(Statistics, Mode) {
    std::vector<int> data = {1, 2, 2, 3, 3, 3, 4};
    std::map<int, int> freq;
    for (int x : data) freq[x]++;

    int mode = 0, max_freq = 0;
    for (auto& p : freq) {
        if (p.second > max_freq) {
            max_freq = p.second;
            mode = p.first;
        }
    }

    ASSERT_EQ(mode, 3);
}

TEST(Statistics, Range) {
    std::vector<double> data = {1.0, 5.0, 3.0, 9.0, 2.0};
    double min = *std::min_element(data.begin(), data.end());
    double max = *std::max_element(data.begin(), data.end());
    double range = max - min;

    ASSERT_DOUBLE_EQ(range, 8.0);
}

TEST(Statistics, Percentile) {
    std::vector<double> data = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0};
    std::sort(data.begin(), data.end());

    // 25th percentile
    size_t idx = data.size() * 0.25;
    double p25 = data[idx];

    ASSERT_DOUBLE_EQ(p25, 3.0);
}

TEST(Statistics, Correlation) {
    std::vector<double> x = {1.0, 2.0, 3.0, 4.0, 5.0};
    std::vector<double> y = {2.0, 4.0, 6.0, 8.0, 10.0};

    double mean_x = mean(x);
    double mean_y = mean(y);

    double cov = 0.0;
    double var_x = 0.0;
    double var_y = 0.0;

    for (size_t i = 0; i < x.size(); i++) {
        cov += (x[i] - mean_x) * (y[i] - mean_y);
        var_x += (x[i] - mean_x) * (x[i] - mean_x);
        var_y += (y[i] - mean_y) * (y[i] - mean_y);
    }

    double corr = cov / std::sqrt(var_x * var_y);
    ASSERT_NEAR(corr, 1.0, 1e-10);  // 完全正相关
}

TEST(Statistics, ZScore) {
    std::vector<double> data = {1.0, 2.0, 3.0, 4.0, 5.0};
    double m = mean(data);
    double sd = std_dev(data);

    double z = (5.0 - m) / sd;
    ASSERT_NEAR(z, 1.414, 0.01);
}

TEST(Statistics, NormalDistributionPDF) {
    // 标准正态分布PDF
    auto normal_pdf = [](double x, double mu, double sigma) {
        double z = (x - mu) / sigma;
        return (1.0 / (sigma * std::sqrt(2.0 * M_PI))) *
               std::exp(-0.5 * z * z);
    };

    double pdf_0 = normal_pdf(0.0, 0.0, 1.0);
    ASSERT_NEAR(pdf_0, 0.3989, 0.001);
}

TEST(Statistics, BinomialProbability) {
    // 二项分布: P(X=k) = C(n,k) * p^k * (1-p)^(n-k)
    auto binomial = [](int n, int k, double p) {
        // 计算组合数 C(n,k)
        double comb = 1.0;
        for (int i = 0; i < k; i++) {
            comb *= (n - i);
            comb /= (i + 1);
        }
        return comb * std::pow(p, k) * std::pow(1 - p, n - k);
    };

    double prob = binomial(10, 5, 0.5);
    ASSERT_NEAR(prob, 0.246, 0.01);
}

TEST(Statistics, PoissonDistribution) {
    // 泊松分布: P(X=k) = (λ^k * e^(-λ)) / k!
    auto poisson = [](int k, double lambda) {
        double factorial = 1.0;
        for (int i = 2; i <= k; i++) factorial *= i;
        return std::pow(lambda, k) * std::exp(-lambda) / factorial;
    };

    double prob = poisson(3, 2.0);
    ASSERT_NEAR(prob, 0.180, 0.01);
}

TEST(Statistics, ExponentialDistribution) {
    // 指数分布PDF: f(x) = λ * e^(-λx)
    auto exp_pdf = [](double x, double lambda) {
        return lambda * std::exp(-lambda * x);
    };

    double pdf = exp_pdf(1.0, 1.0);
    ASSERT_NEAR(pdf, 0.368, 0.01);
}

TEST(Statistics, ChiSquareTest) {
    // 简单的卡方检验
    std::vector<double> observed = {10.0, 20.0, 30.0};
    std::vector<double> expected = {15.0, 15.0, 30.0};

    double chi_square = 0.0;
    for (size_t i = 0; i < observed.size(); i++) {
        double diff = observed[i] - expected[i];
        chi_square += (diff * diff) / expected[i];
    }

    ASSERT_NEAR(chi_square, 3.333, 0.01);
}

TEST(Statistics, TTest) {
    // 单样本t检验
    std::vector<double> sample = {5.0, 6.0, 7.0, 8.0, 9.0};
    double mu0 = 5.0;  // 假设均值

    double m = mean(sample);
    double sd = std_dev(sample);
    double n = sample.size();

    double t = (m - mu0) / (sd / std::sqrt(n));
    ASSERT_NEAR(t, 2.236, 0.01);
}

TEST(Statistics, LinearRegression) {
    // 简单线性回归
    std::vector<double> x = {1.0, 2.0, 3.0, 4.0, 5.0};
    std::vector<double> y = {2.0, 4.0, 5.0, 4.0, 5.0};

    double mean_x = mean(x);
    double mean_y = mean(y);

    double num = 0.0, den = 0.0;
    for (size_t i = 0; i < x.size(); i++) {
        num += (x[i] - mean_x) * (y[i] - mean_y);
        den += (x[i] - mean_x) * (x[i] - mean_x);
    }

    double slope = num / den;
    double intercept = mean_y - slope * mean_x;

    ASSERT_NEAR(slope, 0.6, 0.1);
    ASSERT_NEAR(intercept, 2.2, 0.5);
}

TEST(Statistics, RSquared) {
    // 决定系数 R²
    std::vector<double> y_true = {3.0, 5.0, 7.0, 9.0};
    std::vector<double> y_pred = {2.5, 5.5, 7.0, 9.5};

    double mean_y = mean(y_true);

    double ss_tot = 0.0, ss_res = 0.0;
    for (size_t i = 0; i < y_true.size(); i++) {
        ss_tot += (y_true[i] - mean_y) * (y_true[i] - mean_y);
        ss_res += (y_true[i] - y_pred[i]) * (y_true[i] - y_pred[i]);
    }

    double r_squared = 1.0 - ss_res / ss_tot;
    ASSERT_GT(r_squared, 0.9);
}

TEST(Statistics, ConfidenceInterval) {
    // 95%置信区间
    std::vector<double> data = {10.0, 12.0, 14.0, 16.0, 18.0};
    double m = mean(data);
    double sd = std_dev(data);
    double n = data.size();

    double z = 1.96;  // 95% CI
    double margin = z * sd / std::sqrt(n);

    double ci_lower = m - margin;
    double ci_upper = m + margin;

    ASSERT_LT(ci_lower, m);
    ASSERT_GT(ci_upper, m);
}

int main() {
    return RUN_ALL_TESTS();
}
