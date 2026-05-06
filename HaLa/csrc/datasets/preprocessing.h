#ifndef HALA_DATASET_PREPROCESSING_H
#define HALA_DATASET_PREPROCESSING_H

#include <vector>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <limits>
#include <functional>

namespace hala {
namespace datasets {

// 数据预处理工具
class Preprocessor {
public:
    // 归一化（Min-Max缩放到[0,1]）
    static std::vector<double> normalize(const std::vector<double>& data) {
        if (data.empty()) return data;

        double min_val = *std::min_element(data.begin(), data.end());
        double max_val = *std::max_element(data.begin(), data.end());
        double range = max_val - min_val;

        if (range < 1e-10) {
            return std::vector<double>(data.size(), 0.5);
        }

        std::vector<double> result(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (data[i] - min_val) / range;
        }
        return result;
    }

    // 标准化（Z-score标准化）
    static std::vector<double> standardize(const std::vector<double>& data) {
        if (data.empty()) return data;

        double mean = std::accumulate(data.begin(), data.end(), 0.0) / data.size();

        double variance = 0.0;
        for (double val : data) {
            variance += (val - mean) * (val - mean);
        }
        variance /= data.size();
        double std_dev = std::sqrt(variance);

        if (std_dev < 1e-10) {
            return std::vector<double>(data.size(), 0.0);
        }

        std::vector<double> result(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (data[i] - mean) / std_dev;
        }
        return result;
    }

    // 鲁棒缩放（使用中位数和四分位距）
    static std::vector<double> robust_scale(const std::vector<double>& data) {
        if (data.empty()) return data;

        std::vector<double> sorted_data = data;
        std::sort(sorted_data.begin(), sorted_data.end());

        size_t n = sorted_data.size();
        double median = (n % 2 == 0)
            ? (sorted_data[n/2 - 1] + sorted_data[n/2]) / 2.0
            : sorted_data[n/2];

        double q1 = sorted_data[n / 4];
        double q3 = sorted_data[3 * n / 4];
        double iqr = q3 - q1;

        if (iqr < 1e-10) {
            return std::vector<double>(data.size(), 0.0);
        }

        std::vector<double> result(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (data[i] - median) / iqr;
        }
        return result;
    }

    // 缺失值处理
    enum class ImputeStrategy {
        MEAN,
        MEDIAN,
        MODE,
        CONSTANT,
        FORWARD_FILL,
        BACKWARD_FILL
    };

    static std::vector<double> impute_missing(
        const std::vector<double>& data,
        ImputeStrategy strategy = ImputeStrategy::MEAN,
        double fill_value = 0.0) {

        std::vector<double> result = data;
        std::vector<double> valid_values;

        // 收集有效值
        for (double val : data) {
            if (!std::isnan(val)) {
                valid_values.push_back(val);
            }
        }

        if (valid_values.empty()) {
            return result;
        }

        double impute_val = 0.0;

        switch (strategy) {
            case ImputeStrategy::MEAN:
                impute_val = std::accumulate(valid_values.begin(), valid_values.end(), 0.0)
                           / valid_values.size();
                break;

            case ImputeStrategy::MEDIAN: {
                std::sort(valid_values.begin(), valid_values.end());
                size_t n = valid_values.size();
                impute_val = (n % 2 == 0)
                    ? (valid_values[n/2 - 1] + valid_values[n/2]) / 2.0
                    : valid_values[n/2];
                break;
            }

            case ImputeStrategy::CONSTANT:
                impute_val = fill_value;
                break;

            case ImputeStrategy::FORWARD_FILL: {
                double last_valid = valid_values[0];
                for (size_t i = 0; i < result.size(); ++i) {
                    if (std::isnan(result[i])) {
                        result[i] = last_valid;
                    } else {
                        last_valid = result[i];
                    }
                }
                return result;
            }

            case ImputeStrategy::BACKWARD_FILL: {
                double next_valid = valid_values.back();
                for (int i = result.size() - 1; i >= 0; --i) {
                    if (std::isnan(result[i])) {
                        result[i] = next_valid;
                    } else {
                        next_valid = result[i];
                    }
                }
                return result;
            }

            default:
                impute_val = 0.0;
        }

        // 填充缺失值
        for (double& val : result) {
            if (std::isnan(val)) {
                val = impute_val;
            }
        }

        return result;
    }

    // 异常值检测（使用IQR方法）
    static std::vector<bool> detect_outliers(
        const std::vector<double>& data,
        double threshold = 1.5) {

        std::vector<bool> is_outlier(data.size(), false);

        std::vector<double> sorted_data = data;
        std::sort(sorted_data.begin(), sorted_data.end());

        size_t n = sorted_data.size();
        double q1 = sorted_data[n / 4];
        double q3 = sorted_data[3 * n / 4];
        double iqr = q3 - q1;

        double lower_bound = q1 - threshold * iqr;
        double upper_bound = q3 + threshold * iqr;

        for (size_t i = 0; i < data.size(); ++i) {
            if (data[i] < lower_bound || data[i] > upper_bound) {
                is_outlier[i] = true;
            }
        }

        return is_outlier;
    }

    // 异常值处理
    static std::vector<double> handle_outliers(
        const std::vector<double>& data,
        double threshold = 1.5,
        bool remove = false) {

        auto is_outlier = detect_outliers(data, threshold);
        std::vector<double> result;

        if (remove) {
            // 移除异常值
            for (size_t i = 0; i < data.size(); ++i) {
                if (!is_outlier[i]) {
                    result.push_back(data[i]);
                }
            }
        } else {
            // 用边界值替换异常值
            std::vector<double> sorted_data = data;
            std::sort(sorted_data.begin(), sorted_data.end());

            size_t n = sorted_data.size();
            double q1 = sorted_data[n / 4];
            double q3 = sorted_data[3 * n / 4];
            double iqr = q3 - q1;

            double lower_bound = q1 - threshold * iqr;
            double upper_bound = q3 + threshold * iqr;

            result = data;
            for (size_t i = 0; i < result.size(); ++i) {
                if (result[i] < lower_bound) {
                    result[i] = lower_bound;
                } else if (result[i] > upper_bound) {
                    result[i] = upper_bound;
                }
            }
        }

        return result;
    }

    // 对数变换
    static std::vector<double> log_transform(const std::vector<double>& data) {
        std::vector<double> result(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = std::log(data[i] + 1.0); // log1p
        }
        return result;
    }

    // Box-Cox变换
    static std::vector<double> box_cox_transform(
        const std::vector<double>& data,
        double lambda = 0.0) {

        std::vector<double> result(data.size());

        if (std::abs(lambda) < 1e-10) {
            // lambda = 0: 对数变换
            return log_transform(data);
        }

        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (std::pow(data[i], lambda) - 1.0) / lambda;
        }
        return result;
    }

    // 多项式特征生成
    static std::vector<std::vector<double>> polynomial_features(
        const std::vector<std::vector<double>>& data,
        int degree = 2) {

        if (data.empty() || data[0].empty()) {
            return data;
        }

        size_t n_samples = data.size();
        size_t n_features = data[0].size();

        std::vector<std::vector<double>> result;
        result.reserve(n_samples);

        for (size_t i = 0; i < n_samples; ++i) {
            std::vector<double> features;
            features.push_back(1.0); // 偏置项

            // 原始特征
            for (size_t j = 0; j < n_features; ++j) {
                features.push_back(data[i][j]);
            }

            // 高阶特征
            for (int d = 2; d <= degree; ++d) {
                for (size_t j = 0; j < n_features; ++j) {
                    features.push_back(std::pow(data[i][j], d));
                }
            }

            result.push_back(features);
        }

        return result;
    }
};

} // namespace datasets
} // namespace hala

#endif // HALA_DATASET_PREPROCESSING_H
