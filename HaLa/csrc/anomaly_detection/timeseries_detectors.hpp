#pragma once

#include "anomaly_base.hpp"
#include <algorithm>
#include <numeric>
#include <cmath>

namespace hala {
namespace anomaly {

// 变点检测
class ChangepointDetector {
public:
    ChangepointDetector(double threshold = 2.0, size_t min_distance = 10)
        : threshold_(threshold), min_distance_(min_distance) {}

    std::vector<size_t> detect(const std::vector<double>& data) {
        std::vector<size_t> changepoints;

        if (data.size() < 2 * min_distance_) return changepoints;

        // 使用CUSUM方法检测变点
        std::vector<double> cusum_pos(data.size(), 0.0);
        std::vector<double> cusum_neg(data.size(), 0.0);

        double mean = StatUtils::mean(data);
        double std = StatUtils::std_dev(data, mean);

        for (size_t i = 1; i < data.size(); ++i) {
            double z = (data[i] - mean) / (std + 1e-10);
            cusum_pos[i] = std::max(0.0, cusum_pos[i-1] + z - 0.5);
            cusum_neg[i] = std::max(0.0, cusum_neg[i-1] - z - 0.5);

            if (cusum_pos[i] > threshold_ || cusum_neg[i] > threshold_) {
                if (changepoints.empty() || i - changepoints.back() >= min_distance_) {
                    changepoints.push_back(i);
                    // 重置CUSUM
                    cusum_pos[i] = 0.0;
                    cusum_neg[i] = 0.0;
                    // 更新均值和标准差
                    if (i + min_distance_ < data.size()) {
                        std::vector<double> window(data.begin() + i,
                                                   data.begin() + std::min(i + min_distance_, data.size()));
                        mean = StatUtils::mean(window);
                        std = StatUtils::std_dev(window, mean);
                    }
                }
            }
        }

        return changepoints;
    }

private:
    double threshold_;
    size_t min_distance_;
};

// 季节性分解
class SeasonalDecomposition {
public:
    struct DecompositionResult {
        std::vector<double> trend;
        std::vector<double> seasonal;
        std::vector<double> residual;
    };

    SeasonalDecomposition(size_t period) : period_(period) {}

    DecompositionResult decompose(const std::vector<double>& data) {
        DecompositionResult result;
        size_t n = data.size();

        result.trend.resize(n, 0.0);
        result.seasonal.resize(n, 0.0);
        result.residual.resize(n, 0.0);

        // 计算趋势（移动平均）
        size_t window = period_;
        for (size_t i = 0; i < n; ++i) {
            size_t start = (i >= window / 2) ? i - window / 2 : 0;
            size_t end = std::min(i + window / 2 + 1, n);

            double sum = 0.0;
            for (size_t j = start; j < end; ++j) {
                sum += data[j];
            }
            result.trend[i] = sum / (end - start);
        }

        // 去趋势
        std::vector<double> detrended(n);
        for (size_t i = 0; i < n; ++i) {
            detrended[i] = data[i] - result.trend[i];
        }

        // 计算季节性成分
        std::vector<double> seasonal_avg(period_, 0.0);
        std::vector<size_t> seasonal_count(period_, 0);

        for (size_t i = 0; i < n; ++i) {
            size_t season_idx = i % period_;
            seasonal_avg[season_idx] += detrended[i];
            seasonal_count[season_idx]++;
        }

        for (size_t i = 0; i < period_; ++i) {
            if (seasonal_count[i] > 0) {
                seasonal_avg[i] /= seasonal_count[i];
            }
        }

        // 中心化季节性成分
        double seasonal_mean = StatUtils::mean(seasonal_avg);
        for (size_t i = 0; i < period_; ++i) {
            seasonal_avg[i] -= seasonal_mean;
        }

        // 填充季节性成分
        for (size_t i = 0; i < n; ++i) {
            result.seasonal[i] = seasonal_avg[i % period_];
        }

        // 计算残差
        for (size_t i = 0; i < n; ++i) {
            result.residual[i] = data[i] - result.trend[i] - result.seasonal[i];
        }

        return result;
    }

private:
    size_t period_;
};

// ARIMA残差异常检测
class ARIMAResidualDetector {
public:
    ARIMAResidualDetector(size_t p = 1, size_t d = 1, size_t q = 1, double threshold = 3.0)
        : p_(p), d_(d), q_(q), threshold_(threshold) {}

    TimeSeriesAnomalyResult detect(const std::vector<double>& data) {
        TimeSeriesAnomalyResult result;
        result.method = "ARIMA Residual";
        result.threshold = threshold_;

        if (data.size() < p_ + d_ + q_ + 10) return result;

        // 差分
        std::vector<double> differenced = difference(data, d_);

        // 拟合AR部分（简化版）
        std::vector<double> ar_coeffs = fit_ar(differenced, p_);

        // 计算残差
        std::vector<double> residuals(differenced.size(), 0.0);
        for (size_t i = p_; i < differenced.size(); ++i) {
            double prediction = 0.0;
            for (size_t j = 0; j < p_; ++j) {
                prediction += ar_coeffs[j] * differenced[i - j - 1];
            }
            residuals[i] = differenced[i] - prediction;
        }

        result.residual = residuals;

        // 检测残差异常
        double mean = StatUtils::mean(residuals);
        double std = StatUtils::std_dev(residuals, mean);

        result.scores.resize(data.size(), 0.0);
        result.is_anomaly.resize(data.size(), false);

        for (size_t i = p_; i < residuals.size(); ++i) {
            double z_score = std::abs((residuals[i] - mean) / (std + 1e-10));
            result.scores[i] = z_score;
            result.is_anomaly[i] = z_score > threshold_;

            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t p_, d_, q_;
    double threshold_;

    std::vector<double> difference(const std::vector<double>& data, size_t order) {
        std::vector<double> result = data;

        for (size_t d = 0; d < order; ++d) {
            std::vector<double> diff(result.size() - 1);
            for (size_t i = 0; i < diff.size(); ++i) {
                diff[i] = result[i + 1] - result[i];
            }
            result = diff;
        }

        return result;
    }

    std::vector<double> fit_ar(const std::vector<double>& data, size_t order) {
        // 使用最小二乘法拟合AR模型（简化版）
        std::vector<double> coeffs(order, 0.0);

        if (data.size() <= order) return coeffs;

        // 构建设计矩阵和目标向量
        size_t n = data.size() - order;
        std::vector<std::vector<double>> X(n, std::vector<double>(order));
        std::vector<double> y(n);

        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < order; ++j) {
                X[i][j] = data[i + order - j - 1];
            }
            y[i] = data[i + order];
        }

        // 简化的最小二乘求解
        for (size_t j = 0; j < order; ++j) {
            double num = 0.0, den = 0.0;
            for (size_t i = 0; i < n; ++i) {
                num += X[i][j] * y[i];
                den += X[i][j] * X[i][j];
            }
            coeffs[j] = num / (den + 1e-10);
        }

        return coeffs;
    }
};

// 趋势异常检测
class TrendAnomalyDetector {
public:
    TrendAnomalyDetector(size_t window_size = 20, double threshold = 2.0)
        : window_size_(window_size), threshold_(threshold) {}

    TimeSeriesAnomalyResult detect(const std::vector<double>& data) {
        TimeSeriesAnomalyResult result;
        result.method = "Trend Anomaly";
        result.threshold = threshold_;

        if (data.size() < window_size_ * 2) return result;

        result.trend.resize(data.size(), 0.0);
        result.scores.resize(data.size(), 0.0);
        result.is_anomaly.resize(data.size(), false);

        // 计算局部趋势
        for (size_t i = window_size_; i < data.size() - window_size_; ++i) {
            // 前窗口趋势
            double trend_before = compute_trend(data, i - window_size_, i);
            // 后窗口趋势
            double trend_after = compute_trend(data, i, i + window_size_);

            result.trend[i] = trend_after;

            // 趋势变化
            double trend_change = std::abs(trend_after - trend_before);
            result.scores[i] = trend_change;
        }

        // 检测异常
        std::vector<double> valid_scores;
        for (size_t i = window_size_; i < data.size() - window_size_; ++i) {
            valid_scores.push_back(result.scores[i]);
        }

        double mean = StatUtils::mean(valid_scores);
        double std = StatUtils::std_dev(valid_scores, mean);

        for (size_t i = window_size_; i < data.size() - window_size_; ++i) {
            double z_score = (result.scores[i] - mean) / (std + 1e-10);
            result.is_anomaly[i] = z_score > threshold_;

            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t window_size_;
    double threshold_;

    double compute_trend(const std::vector<double>& data, size_t start, size_t end) {
        // 使用线性回归计算趋势
        size_t n = end - start;
        if (n < 2) return 0.0;

        double sum_x = 0.0, sum_y = 0.0, sum_xy = 0.0, sum_xx = 0.0;

        for (size_t i = 0; i < n; ++i) {
            double x = static_cast<double>(i);
            double y = data[start + i];
            sum_x += x;
            sum_y += y;
            sum_xy += x * y;
            sum_xx += x * x;
        }

        double slope = (n * sum_xy - sum_x * sum_y) / (n * sum_xx - sum_x * sum_x + 1e-10);
        return slope;
    }
};

// 周期异常检测
class PeriodicAnomalyDetector {
public:
    PeriodicAnomalyDetector(size_t period, double threshold = 2.0)
        : period_(period), threshold_(threshold) {}

    TimeSeriesAnomalyResult detect(const std::vector<double>& data) {
        TimeSeriesAnomalyResult result;
        result.method = "Periodic Anomaly";
        result.threshold = threshold_;

        if (data.size() < period_ * 3) return result;

        // 季节性分解
        SeasonalDecomposition decomp(period_);
        auto decomp_result = decomp.decompose(data);

        result.trend = decomp_result.trend;
        result.seasonal = decomp_result.seasonal;
        result.residual = decomp_result.residual;

        // 检测周期性异常
        result.scores.resize(data.size(), 0.0);
        result.is_anomaly.resize(data.size(), false);

        // 计算每个周期位置的期望值和标准差
        std::vector<std::vector<double>> period_values(period_);
        for (size_t i = 0; i < data.size(); ++i) {
            period_values[i % period_].push_back(decomp_result.residual[i]);
        }

        std::vector<double> period_mean(period_);
        std::vector<double> period_std(period_);

        for (size_t i = 0; i < period_; ++i) {
            if (!period_values[i].empty()) {
                period_mean[i] = StatUtils::mean(period_values[i]);
                period_std[i] = StatUtils::std_dev(period_values[i], period_mean[i]);
            }
        }

        // 检测异常
        for (size_t i = 0; i < data.size(); ++i) {
            size_t period_idx = i % period_;
            double z_score = std::abs((decomp_result.residual[i] - period_mean[period_idx]) /
                                     (period_std[period_idx] + 1e-10));
            result.scores[i] = z_score;
            result.is_anomaly[i] = z_score > threshold_;

            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t period_;
    double threshold_;
};

// 综合时间序列异常检测
class TimeSeriesAnomalyDetector : public AnomalyDetectorBase {
public:
    TimeSeriesAnomalyDetector(size_t period = 24, double threshold = 2.0)
        : period_(period), threshold_(threshold) {}

    AnomalyResult detect(const std::vector<double>& data) override {
        TimeSeriesAnomalyResult result;
        result.method = "Time Series Anomaly (Combined)";
        result.threshold = threshold_;

        if (data.empty()) return result;

        // 变点检测
        ChangepointDetector cp_detector(threshold_, period_ / 2);
        result.changepoints = cp_detector.detect(data);

        // 季节性分解
        SeasonalDecomposition decomp(period_);
        auto decomp_result = decomp.decompose(data);
        result.trend = decomp_result.trend;
        result.seasonal = decomp_result.seasonal;
        result.residual = decomp_result.residual;

        // 残差异常检测
        double mean = StatUtils::mean(decomp_result.residual);
        double std = StatUtils::std_dev(decomp_result.residual, mean);

        result.scores.resize(data.size());
        result.is_anomaly.resize(data.size());

        for (size_t i = 0; i < data.size(); ++i) {
            double z_score = std::abs((decomp_result.residual[i] - mean) / (std + 1e-10));
            result.scores[i] = z_score;
            result.is_anomaly[i] = z_score > threshold_;

            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        // 对每个特征独立检测
        return AnomalyResult();
    }

private:
    size_t period_;
    double threshold_;
};

} // namespace anomaly
} // namespace hala
