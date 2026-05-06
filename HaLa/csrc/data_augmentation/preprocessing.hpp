#pragma once

#include "augmentation_base.hpp"
#include <vector>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hala {
namespace data_augmentation {

// ============================================================================
// Normalization and Standardization
// ============================================================================

// Z-score normalization
template<typename T>
class ZScoreNormalization {
public:
    ZScoreNormalization() : mean_(0.0f), std_(1.0f), fitted_(false) {}

    void fit(const std::vector<T>& data) {
        mean_ = std::accumulate(data.begin(), data.end(), 0.0f) / data.size();

        float variance = 0.0f;
        for (const auto& val : data) {
            variance += (val - mean_) * (val - mean_);
        }
        variance /= data.size();
        std_ = std::sqrt(variance);

        if (std_ < 1e-8f) {
            std_ = 1.0f;
        }

        fitted_ = true;
    }

    std::vector<T> transform(const std::vector<T>& data) const {
        if (!fitted_) {
            return data;
        }

        std::vector<T> result(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (data[i] - mean_) / std_;
        }
        return result;
    }

    std::vector<T> inverse_transform(const std::vector<T>& data) const {
        if (!fitted_) {
            return data;
        }

        std::vector<T> result(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = data[i] * std_ + mean_;
        }
        return result;
    }

    float mean() const { return mean_; }
    float std() const { return std_; }

private:
    float mean_;
    float std_;
    bool fitted_;
};

// Min-Max normalization
template<typename T>
class MinMaxNormalization {
public:
    MinMaxNormalization(float min_val = 0.0f, float max_val = 1.0f)
        : target_min_(min_val), target_max_(max_val),
          data_min_(0.0f), data_max_(1.0f), fitted_(false) {}

    void fit(const std::vector<T>& data) {
        data_min_ = *std::min_element(data.begin(), data.end());
        data_max_ = *std::max_element(data.begin(), data.end());

        if (std::abs(data_max_ - data_min_) < 1e-8f) {
            data_max_ = data_min_ + 1.0f;
        }

        fitted_ = true;
    }

    std::vector<T> transform(const std::vector<T>& data) const {
        if (!fitted_) {
            return data;
        }

        std::vector<T> result(data.size());
        float scale = (target_max_ - target_min_) / (data_max_ - data_min_);

        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (data[i] - data_min_) * scale + target_min_;
        }
        return result;
    }

    std::vector<T> inverse_transform(const std::vector<T>& data) const {
        if (!fitted_) {
            return data;
        }

        std::vector<T> result(data.size());
        float scale = (data_max_ - data_min_) / (target_max_ - target_min_);

        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (data[i] - target_min_) * scale + data_min_;
        }
        return result;
    }

private:
    float target_min_, target_max_;
    float data_min_, data_max_;
    bool fitted_;
};

// Robust scaler (using median and IQR)
template<typename T>
class RobustScaler {
public:
    RobustScaler() : median_(0.0f), iqr_(1.0f), fitted_(false) {}

    void fit(const std::vector<T>& data) {
        std::vector<T> sorted_data = data;
        std::sort(sorted_data.begin(), sorted_data.end());

        size_t n = sorted_data.size();
        median_ = sorted_data[n / 2];

        size_t q1_idx = n / 4;
        size_t q3_idx = 3 * n / 4;
        float q1 = sorted_data[q1_idx];
        float q3 = sorted_data[q3_idx];

        iqr_ = q3 - q1;
        if (iqr_ < 1e-8f) {
            iqr_ = 1.0f;
        }

        fitted_ = true;
    }

    std::vector<T> transform(const std::vector<T>& data) const {
        if (!fitted_) {
            return data;
        }

        std::vector<T> result(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = (data[i] - median_) / iqr_;
        }
        return result;
    }

private:
    float median_;
    float iqr_;
    bool fitted_;
};

// ============================================================================
// Data Cleaning
// ============================================================================

// Outlier removal using IQR method
template<typename T>
class OutlierRemoval {
public:
    OutlierRemoval(float iqr_multiplier = 1.5f)
        : iqr_multiplier_(iqr_multiplier) {}

    std::vector<T> remove_outliers(const std::vector<T>& data) {
        std::vector<T> sorted_data = data;
        std::sort(sorted_data.begin(), sorted_data.end());

        size_t n = sorted_data.size();
        size_t q1_idx = n / 4;
        size_t q3_idx = 3 * n / 4;
        float q1 = sorted_data[q1_idx];
        float q3 = sorted_data[q3_idx];
        float iqr = q3 - q1;

        float lower_bound = q1 - iqr_multiplier_ * iqr;
        float upper_bound = q3 + iqr_multiplier_ * iqr;

        std::vector<T> result;
        for (const auto& val : data) {
            if (val >= lower_bound && val <= upper_bound) {
                result.push_back(val);
            }
        }

        return result;
    }

    std::vector<bool> get_outlier_mask(const std::vector<T>& data) {
        std::vector<T> sorted_data = data;
        std::sort(sorted_data.begin(), sorted_data.end());

        size_t n = sorted_data.size();
        size_t q1_idx = n / 4;
        size_t q3_idx = 3 * n / 4;
        float q1 = sorted_data[q1_idx];
        float q3 = sorted_data[q3_idx];
        float iqr = q3 - q1;

        float lower_bound = q1 - iqr_multiplier_ * iqr;
        float upper_bound = q3 + iqr_multiplier_ * iqr;

        std::vector<bool> mask(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            mask[i] = (data[i] >= lower_bound && data[i] <= upper_bound);
        }

        return mask;
    }

private:
    float iqr_multiplier_;
};

// Missing value imputation
template<typename T>
class MissingValueImputer {
public:
    enum class Strategy {
        MEAN,
        MEDIAN,
        MODE,
        CONSTANT
    };

    MissingValueImputer(Strategy strategy, T fill_value = T{})
        : strategy_(strategy), fill_value_(fill_value) {}

    std::vector<T> impute(const std::vector<T>& data, T missing_indicator) {
        std::vector<T> result = data;
        T impute_value = compute_impute_value(data, missing_indicator);

        for (auto& val : result) {
            if (val == missing_indicator) {
                val = impute_value;
            }
        }

        return result;
    }

private:
    Strategy strategy_;
    T fill_value_;

    T compute_impute_value(const std::vector<T>& data, T missing_indicator) {
        if (strategy_ == Strategy::CONSTANT) {
            return fill_value_;
        }

        std::vector<T> valid_data;
        for (const auto& val : data) {
            if (val != missing_indicator) {
                valid_data.push_back(val);
            }
        }

        if (valid_data.empty()) {
            return T{};
        }

        if (strategy_ == Strategy::MEAN) {
            return std::accumulate(valid_data.begin(), valid_data.end(), T{}) / valid_data.size();
        } else if (strategy_ == Strategy::MEDIAN) {
            std::sort(valid_data.begin(), valid_data.end());
            return valid_data[valid_data.size() / 2];
        } else if (strategy_ == Strategy::MODE) {
            // Find most frequent value
            std::map<T, int> freq;
            for (const auto& val : valid_data) {
                freq[val]++;
            }
            return std::max_element(freq.begin(), freq.end(),
                [](const auto& a, const auto& b) { return a.second < b.second; })->first;
        }

        return T{};
    }
};

// ============================================================================
// Feature Engineering
// ============================================================================

// Polynomial features
class PolynomialFeatures {
public:
    PolynomialFeatures(int degree) : degree_(degree) {}

    std::vector<float> transform(const std::vector<float>& features) {
        std::vector<float> result;
        result.push_back(1.0f);  // Bias term

        // Original features
        for (const auto& f : features) {
            result.push_back(f);
        }

        // Higher degree terms
        for (int d = 2; d <= degree_; ++d) {
            generate_degree_terms(features, d, result);
        }

        return result;
    }

private:
    int degree_;

    void generate_degree_terms(const std::vector<float>& features, int degree,
                               std::vector<float>& result) {
        // Generate all combinations of features with given degree
        std::function<void(int, int, float)> generate;
        generate = [&](int start, int current_degree, float product) {
            if (current_degree == 0) {
                result.push_back(product);
                return;
            }

            for (size_t i = start; i < features.size(); ++i) {
                generate(i, current_degree - 1, product * features[i]);
            }
        };

        generate(0, degree, 1.0f);
    }
};

// Binning/Discretization
class Binning {
public:
    enum class Strategy {
        UNIFORM,
        QUANTILE,
        KMEANS
    };

    Binning(int n_bins, Strategy strategy = Strategy::UNIFORM)
        : n_bins_(n_bins), strategy_(strategy) {}

    void fit(const std::vector<float>& data) {
        if (strategy_ == Strategy::UNIFORM) {
            fit_uniform(data);
        } else if (strategy_ == Strategy::QUANTILE) {
            fit_quantile(data);
        }
    }

    std::vector<int> transform(const std::vector<float>& data) const {
        std::vector<int> result(data.size());

        for (size_t i = 0; i < data.size(); ++i) {
            result[i] = find_bin(data[i]);
        }

        return result;
    }

private:
    int n_bins_;
    Strategy strategy_;
    std::vector<float> bin_edges_;

    void fit_uniform(const std::vector<float>& data) {
        float min_val = *std::min_element(data.begin(), data.end());
        float max_val = *std::max_element(data.begin(), data.end());

        bin_edges_.resize(n_bins_ + 1);
        float step = (max_val - min_val) / n_bins_;

        for (int i = 0; i <= n_bins_; ++i) {
            bin_edges_[i] = min_val + i * step;
        }
    }

    void fit_quantile(const std::vector<float>& data) {
        std::vector<float> sorted_data = data;
        std::sort(sorted_data.begin(), sorted_data.end());

        bin_edges_.resize(n_bins_ + 1);
        for (int i = 0; i <= n_bins_; ++i) {
            size_t idx = (sorted_data.size() - 1) * i / n_bins_;
            bin_edges_[i] = sorted_data[idx];
        }
    }

    int find_bin(float value) const {
        for (int i = 0; i < n_bins_; ++i) {
            if (value >= bin_edges_[i] && value < bin_edges_[i + 1]) {
                return i;
            }
        }
        return n_bins_ - 1;
    }
};

} // namespace data_augmentation
} // namespace hala
