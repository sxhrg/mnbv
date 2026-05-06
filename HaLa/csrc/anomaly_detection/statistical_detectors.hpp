#pragma once

#include "anomaly_base.hpp"
#include <cmath>
#include <algorithm>

namespace hala {
namespace anomaly {

// Z-Score异常检测
class ZScoreDetector : public AnomalyDetectorBase {
public:
    explicit ZScoreDetector(double threshold = 3.0) : threshold_(threshold) {}

    AnomalyResult detect(const std::vector<double>& data) override {
        AnomalyResult result;
        result.method = "Z-Score";
        result.threshold = threshold_;

        if (data.size() < 2) return result;

        double mean = StatUtils::mean(data);
        double std = StatUtils::std_dev(data, mean);

        result.scores.resize(data.size());
        result.is_anomaly.resize(data.size());

        for (size_t i = 0; i < data.size(); ++i) {
            double z_score = std::abs((data[i] - mean) / (std + 1e-10));
            result.scores[i] = z_score;
            result.is_anomaly[i] = z_score > threshold_;

            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "Z-Score (Multivariate)";
        result.threshold = threshold_;

        if (data.empty()) return result;

        size_t n_samples = data.size();
        size_t n_features = data[0].size();

        result.scores.resize(n_samples, 0.0);
        result.is_anomaly.resize(n_samples, false);

        // 对每个特征计算Z-Score，取最大值
        for (size_t j = 0; j < n_features; ++j) {
            std::vector<double> feature_data(n_samples);
            for (size_t i = 0; i < n_samples; ++i) {
                feature_data[i] = data[i][j];
            }

            double mean = StatUtils::mean(feature_data);
            double std = StatUtils::std_dev(feature_data, mean);

            for (size_t i = 0; i < n_samples; ++i) {
                double z_score = std::abs((feature_data[i] - mean) / (std + 1e-10));
                result.scores[i] = std::max(result.scores[i], z_score);
            }
        }

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > threshold_;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    double threshold_;
};

// IQR (四分位距) 异常检测
class IQRDetector : public AnomalyDetectorBase {
public:
    explicit IQRDetector(double multiplier = 1.5) : multiplier_(multiplier) {}

    AnomalyResult detect(const std::vector<double>& data) override {
        AnomalyResult result;
        result.method = "IQR";

        if (data.size() < 4) return result;

        auto [q1, q3] = StatUtils::quantile(data, 0.25, 0.75);
        double iqr = q3 - q1;
        double lower_bound = q1 - multiplier_ * iqr;
        double upper_bound = q3 + multiplier_ * iqr;

        result.threshold = multiplier_;
        result.scores.resize(data.size());
        result.is_anomaly.resize(data.size());

        for (size_t i = 0; i < data.size(); ++i) {
            // 计算距离边界的距离作为分数
            if (data[i] < lower_bound) {
                result.scores[i] = (lower_bound - data[i]) / (iqr + 1e-10);
            } else if (data[i] > upper_bound) {
                result.scores[i] = (data[i] - upper_bound) / (iqr + 1e-10);
            } else {
                result.scores[i] = 0.0;
            }

            result.is_anomaly[i] = (data[i] < lower_bound || data[i] > upper_bound);
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "IQR (Multivariate)";

        if (data.empty() || data.size() < 4) return result;

        size_t n_samples = data.size();
        size_t n_features = data[0].size();

        result.scores.resize(n_samples, 0.0);
        result.is_anomaly.resize(n_samples, false);

        for (size_t j = 0; j < n_features; ++j) {
            std::vector<double> feature_data(n_samples);
            for (size_t i = 0; i < n_samples; ++i) {
                feature_data[i] = data[i][j];
            }

            auto [q1, q3] = StatUtils::quantile(feature_data, 0.25, 0.75);
            double iqr = q3 - q1;
            double lower_bound = q1 - multiplier_ * iqr;
            double upper_bound = q3 + multiplier_ * iqr;

            for (size_t i = 0; i < n_samples; ++i) {
                double score = 0.0;
                if (feature_data[i] < lower_bound) {
                    score = (lower_bound - feature_data[i]) / (iqr + 1e-10);
                } else if (feature_data[i] > upper_bound) {
                    score = (feature_data[i] - upper_bound) / (iqr + 1e-10);
                }
                result.scores[i] = std::max(result.scores[i], score);
            }
        }

        result.threshold = multiplier_;
        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > 0.0;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    double multiplier_;
};

// Grubbs检验
class GrubbsDetector : public AnomalyDetectorBase {
public:
    explicit GrubbsDetector(double alpha = 0.05) : alpha_(alpha) {}

    AnomalyResult detect(const std::vector<double>& data) override {
        AnomalyResult result;
        result.method = "Grubbs Test";

        if (data.size() < 3) return result;

        std::vector<double> working_data = data;
        result.is_anomaly.resize(data.size(), false);
        result.scores.resize(data.size(), 0.0);

        // 迭代检测异常值
        while (working_data.size() >= 3) {
            double mean = StatUtils::mean(working_data);
            double std = StatUtils::std_dev(working_data, mean);

            // 找到最大偏差点
            double max_deviation = 0.0;
            size_t max_idx = 0;
            for (size_t i = 0; i < working_data.size(); ++i) {
                double deviation = std::abs(working_data[i] - mean) / (std + 1e-10);
                if (deviation > max_deviation) {
                    max_deviation = deviation;
                    max_idx = i;
                }
            }

            // 计算临界值
            size_t n = working_data.size();
            double t_dist = 1.96; // 简化，实际应查表
            double critical = ((n - 1) / std::sqrt(n)) *
                            std::sqrt(t_dist * t_dist / (n - 2 + t_dist * t_dist));

            if (max_deviation > critical) {
                // 找到原始索引
                for (size_t i = 0; i < data.size(); ++i) {
                    if (std::abs(data[i] - working_data[max_idx]) < 1e-10) {
                        result.is_anomaly[i] = true;
                        result.scores[i] = max_deviation;
                        result.anomaly_indices.push_back(i);
                        break;
                    }
                }
                working_data.erase(working_data.begin() + max_idx);
            } else {
                break;
            }
        }

        result.threshold = 1.96;
        return result;
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        // 对每个特征独立应用Grubbs检验
        AnomalyResult result;
        result.method = "Grubbs Test (Multivariate)";

        if (data.empty()) return result;

        size_t n_samples = data.size();
        size_t n_features = data[0].size();

        result.is_anomaly.resize(n_samples, false);
        result.scores.resize(n_samples, 0.0);

        for (size_t j = 0; j < n_features; ++j) {
            std::vector<double> feature_data(n_samples);
            for (size_t i = 0; i < n_samples; ++i) {
                feature_data[i] = data[i][j];
            }

            auto feature_result = detect(feature_data);
            for (size_t i = 0; i < n_samples; ++i) {
                if (feature_result.is_anomaly[i]) {
                    result.is_anomaly[i] = true;
                    result.scores[i] = std::max(result.scores[i], feature_result.scores[i]);
                }
            }
        }

        for (size_t i = 0; i < n_samples; ++i) {
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    double alpha_;
};

// 马氏距离异常检测
class MahalanobisDetector : public AnomalyDetectorBase {
public:
    explicit MahalanobisDetector(double threshold = 3.0) : threshold_(threshold) {}

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        size_t n_samples = data.size();
        size_t n_features = data[0].size();

        // 计算均值
        mean_.resize(n_features, 0.0);
        for (size_t j = 0; j < n_features; ++j) {
            for (size_t i = 0; i < n_samples; ++i) {
                mean_[j] += data[i][j];
            }
            mean_[j] /= n_samples;
        }

        // 计算协方差矩阵
        cov_matrix_.resize(n_features, std::vector<double>(n_features, 0.0));
        for (size_t i = 0; i < n_samples; ++i) {
            for (size_t j = 0; j < n_features; ++j) {
                for (size_t k = 0; k < n_features; ++k) {
                    cov_matrix_[j][k] += (data[i][j] - mean_[j]) * (data[i][k] - mean_[k]);
                }
            }
        }

        for (size_t j = 0; j < n_features; ++j) {
            for (size_t k = 0; k < n_features; ++k) {
                cov_matrix_[j][k] /= (n_samples - 1);
            }
        }

        // 计算协方差矩阵的逆（简化版，实际应使用更稳健的方法）
        inv_cov_matrix_ = inverse_matrix(cov_matrix_);
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        AnomalyResult result;
        result.method = "Mahalanobis Distance";
        return result;
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "Mahalanobis Distance";
        result.threshold = threshold_;

        if (data.empty() || mean_.empty()) return result;

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        for (size_t i = 0; i < n_samples; ++i) {
            double distance = compute_mahalanobis_distance(data[i]);
            result.scores[i] = distance;
            result.is_anomaly[i] = distance > threshold_;

            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    double threshold_;
    std::vector<double> mean_;
    std::vector<std::vector<double>> cov_matrix_;
    std::vector<std::vector<double>> inv_cov_matrix_;

    double compute_mahalanobis_distance(const std::vector<double>& x) {
        size_t n = x.size();
        std::vector<double> diff(n);
        for (size_t i = 0; i < n; ++i) {
            diff[i] = x[i] - mean_[i];
        }

        // (x - mean)^T * inv_cov * (x - mean)
        double distance = 0.0;
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                distance += diff[i] * inv_cov_matrix_[i][j] * diff[j];
            }
        }

        return std::sqrt(std::abs(distance));
    }

    std::vector<std::vector<double>> inverse_matrix(
        const std::vector<std::vector<double>>& matrix) {
        size_t n = matrix.size();
        std::vector<std::vector<double>> result(n, std::vector<double>(n, 0.0));

        // 简化版：对角矩阵的逆
        for (size_t i = 0; i < n; ++i) {
            result[i][i] = 1.0 / (matrix[i][i] + 1e-10);
        }

        return result;
    }
};

} // namespace anomaly
} // namespace hala
