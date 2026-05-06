#pragma once

#include <vector>
#include <string>
#include <memory>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hala {
namespace anomaly {

// 异常检测结果
struct AnomalyResult {
    std::vector<bool> is_anomaly;      // 是否为异常点
    std::vector<double> scores;         // 异常分数
    std::vector<size_t> anomaly_indices; // 异常点索引
    double threshold;                    // 阈值
    std::string method;                  // 检测方法

    AnomalyResult() : threshold(0.0) {}
};

// 时间序列异常结果
struct TimeSeriesAnomalyResult : public AnomalyResult {
    std::vector<size_t> changepoints;   // 变点位置
    std::vector<double> trend;          // 趋势分量
    std::vector<double> seasonal;       // 季节性分量
    std::vector<double> residual;       // 残差分量
};

// 异常检测基类
class AnomalyDetectorBase {
public:
    virtual ~AnomalyDetectorBase() = default;

    virtual AnomalyResult detect(const std::vector<double>& data) = 0;
    virtual AnomalyResult detect(const std::vector<std::vector<double>>& data) = 0;

    virtual void fit(const std::vector<double>& data) {}
    virtual void fit(const std::vector<std::vector<double>>& data) {}

    void set_contamination(double contamination) {
        contamination_ = contamination;
    }

protected:
    double contamination_ = 0.1; // 异常比例
};

// 统计工具函数
class StatUtils {
public:
    static double mean(const std::vector<double>& data) {
        if (data.empty()) return 0.0;
        return std::accumulate(data.begin(), data.end(), 0.0) / data.size();
    }

    static double variance(const std::vector<double>& data, double mean_val) {
        if (data.size() <= 1) return 0.0;
        double sum_sq = 0.0;
        for (double x : data) {
            double diff = x - mean_val;
            sum_sq += diff * diff;
        }
        return sum_sq / (data.size() - 1);
    }

    static double std_dev(const std::vector<double>& data, double mean_val) {
        return std::sqrt(variance(data, mean_val));
    }

    static std::pair<double, double> quantile(const std::vector<double>& data,
                                               double q1, double q2) {
        std::vector<double> sorted = data;
        std::sort(sorted.begin(), sorted.end());

        size_t n = sorted.size();
        size_t idx1 = static_cast<size_t>(q1 * (n - 1));
        size_t idx2 = static_cast<size_t>(q2 * (n - 1));

        return {sorted[idx1], sorted[idx2]};
    }

    static std::vector<double> normalize(const std::vector<double>& data) {
        double mean_val = mean(data);
        double std_val = std_dev(data, mean_val);

        std::vector<double> normalized(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            normalized[i] = (data[i] - mean_val) / (std_val + 1e-10);
        }
        return normalized;
    }
};

} // namespace anomaly
} // namespace hala
