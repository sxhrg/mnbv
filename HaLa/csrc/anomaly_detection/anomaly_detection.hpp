#pragma once

#include "anomaly_base.hpp"
#include "statistical_detectors.hpp"
#include "ml_detectors.hpp"
#include "deep_learning_detectors.hpp"
#include "timeseries_detectors.hpp"
#include "advanced_detectors.hpp"
#include "applications.hpp"

namespace hala {
namespace anomaly {

// 异常检测器工厂
class AnomalyDetectorFactory {
public:
    enum class DetectorType {
        // 统计方法
        Z_SCORE,
        IQR,
        GRUBBS,
        DIXON,
        MAHALANOBIS,
        // 机器学习方法
        ISOLATION_FOREST,
        ONE_CLASS_SVM,
        LOF,
        DBSCAN,
        KMEANS,
        // 深度学习方法
        AUTOENCODER,
        VAE,
        GAN,
        LSTM,
        TRANSFORMER,
        // 时间序列方法
        TIMESERIES,
        CHANGEPOINT,
        ARIMA_RESIDUAL,
        TREND_ANOMALY,
        PERIODIC_ANOMALY
    };

    static std::unique_ptr<AnomalyDetectorBase> create(DetectorType type) {
        switch (type) {
            // 统计方法
            case DetectorType::Z_SCORE:
                return std::make_unique<ZScoreDetector>();
            case DetectorType::IQR:
                return std::make_unique<IQRDetector>();
            case DetectorType::GRUBBS:
                return std::make_unique<GrubbsDetector>();
            case DetectorType::DIXON:
                return std::make_unique<DixonDetector>();
            case DetectorType::MAHALANOBIS:
                return std::make_unique<MahalanobisDetector>();
            // 机器学习方法
            case DetectorType::ISOLATION_FOREST:
                return std::make_unique<IsolationForest>();
            case DetectorType::ONE_CLASS_SVM:
                return std::make_unique<OneClassSVM>();
            case DetectorType::LOF:
                return std::make_unique<LOFDetector>();
            case DetectorType::DBSCAN:
                return std::make_unique<DBSCANDetector>();
            case DetectorType::KMEANS:
                return std::make_unique<KMeansAnomalyDetector>();
            // 深度学习方法
            case DetectorType::AUTOENCODER:
                return std::make_unique<AutoencoderDetector>();
            case DetectorType::VAE:
                return std::make_unique<VAEDetector>();
            case DetectorType::GAN:
                return std::make_unique<GANDetector>();
            case DetectorType::LSTM:
                return std::make_unique<LSTMDetector>();
            case DetectorType::TRANSFORMER:
                return std::make_unique<TransformerDetector>();
            // 时间序列方法
            case DetectorType::TIMESERIES:
                return std::make_unique<TimeSeriesAnomalyDetector>();
            default:
                return nullptr;
        }
    }

    static std::string get_detector_name(DetectorType type) {
        switch (type) {
            // 统计方法
            case DetectorType::Z_SCORE: return "Z-Score";
            case DetectorType::IQR: return "IQR";
            case DetectorType::GRUBBS: return "Grubbs Test";
            case DetectorType::DIXON: return "Dixon Test";
            case DetectorType::MAHALANOBIS: return "Mahalanobis Distance";
            // 机器学习方法
            case DetectorType::ISOLATION_FOREST: return "Isolation Forest";
            case DetectorType::ONE_CLASS_SVM: return "One-Class SVM";
            case DetectorType::LOF: return "Local Outlier Factor";
            case DetectorType::DBSCAN: return "DBSCAN";
            case DetectorType::KMEANS: return "K-Means";
            // 深度学习方法
            case DetectorType::AUTOENCODER: return "Autoencoder";
            case DetectorType::VAE: return "VAE";
            case DetectorType::GAN: return "GAN";
            case DetectorType::LSTM: return "LSTM";
            case DetectorType::TRANSFORMER: return "Transformer";
            // 时间序列方法
            case DetectorType::TIMESERIES: return "Time Series";
            case DetectorType::CHANGEPOINT: return "Changepoint Detection";
            case DetectorType::ARIMA_RESIDUAL: return "ARIMA Residual";
            case DetectorType::TREND_ANOMALY: return "Trend Anomaly";
            case DetectorType::PERIODIC_ANOMALY: return "Periodic Anomaly";
            default: return "Unknown";
        }
    }
};

// 集成异常检测器
class EnsembleAnomalyDetector : public AnomalyDetectorBase {
public:
    EnsembleAnomalyDetector() = default;

    void add_detector(std::unique_ptr<AnomalyDetectorBase> detector, double weight = 1.0) {
        detectors_.push_back(std::move(detector));
        weights_.push_back(weight);
    }

    void fit(const std::vector<double>& data) override {
        for (auto& detector : detectors_) {
            detector->fit(data);
        }
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        for (auto& detector : detectors_) {
            detector->fit(data);
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        if (detectors_.empty()) return AnomalyResult();

        AnomalyResult ensemble_result;
        ensemble_result.method = "Ensemble";

        std::vector<AnomalyResult> results;
        for (auto& detector : detectors_) {
            results.push_back(detector->detect(data));
        }

        return combine_results(results, data.size());
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        if (detectors_.empty()) return AnomalyResult();

        AnomalyResult ensemble_result;
        ensemble_result.method = "Ensemble";

        std::vector<AnomalyResult> results;
        for (auto& detector : detectors_) {
            results.push_back(detector->detect(data));
        }

        return combine_results(results, data.size());
    }

    void set_voting_strategy(const std::string& strategy) {
        voting_strategy_ = strategy;
    }

private:
    std::vector<std::unique_ptr<AnomalyDetectorBase>> detectors_;
    std::vector<double> weights_;
    std::string voting_strategy_ = "weighted_average"; // "majority", "weighted_average", "max"

    AnomalyResult combine_results(const std::vector<AnomalyResult>& results, size_t n_samples) {
        AnomalyResult combined;
        combined.scores.resize(n_samples, 0.0);
        combined.is_anomaly.resize(n_samples, false);

        if (voting_strategy_ == "majority") {
            // 多数投票
            std::vector<size_t> votes(n_samples, 0);
            for (const auto& result : results) {
                for (size_t i = 0; i < n_samples; ++i) {
                    if (result.is_anomaly[i]) votes[i]++;
                }
            }

            for (size_t i = 0; i < n_samples; ++i) {
                combined.is_anomaly[i] = votes[i] > detectors_.size() / 2;
                combined.scores[i] = static_cast<double>(votes[i]) / detectors_.size();
            }

        } else if (voting_strategy_ == "weighted_average") {
            // 加权平均
            double total_weight = 0.0;
            for (double w : weights_) total_weight += w;

            for (size_t i = 0; i < results.size(); ++i) {
                double weight = weights_[i] / total_weight;
                for (size_t j = 0; j < n_samples; ++j) {
                    combined.scores[j] += results[i].scores[j] * weight;
                }
            }

            // 归一化分数并确定阈值
            std::vector<double> sorted_scores = combined.scores;
            std::sort(sorted_scores.begin(), sorted_scores.end(), std::greater<double>());
            size_t threshold_idx = static_cast<size_t>(contamination_ * n_samples);
            combined.threshold = sorted_scores[threshold_idx];

            for (size_t i = 0; i < n_samples; ++i) {
                combined.is_anomaly[i] = combined.scores[i] > combined.threshold;
            }

        } else if (voting_strategy_ == "max") {
            // 取最大分数
            for (const auto& result : results) {
                for (size_t i = 0; i < n_samples; ++i) {
                    combined.scores[i] = std::max(combined.scores[i], result.scores[i]);
                    combined.is_anomaly[i] = combined.is_anomaly[i] || result.is_anomaly[i];
                }
            }
        }

        for (size_t i = 0; i < n_samples; ++i) {
            if (combined.is_anomaly[i]) {
                combined.anomaly_indices.push_back(i);
            }
        }

        return combined;
    }
};

// 异常检测管道
class AnomalyDetectionPipeline {
public:
    struct PipelineConfig {
        bool normalize = true;
        bool remove_outliers_before_training = false;
        double outlier_threshold = 3.0;
        bool use_ensemble = false;
        std::vector<AnomalyDetectorFactory::DetectorType> detector_types;
    };

    explicit AnomalyDetectionPipeline(const PipelineConfig& config) : config_(config) {
        if (config_.use_ensemble) {
            ensemble_detector_ = std::make_unique<EnsembleAnomalyDetector>();
            for (auto type : config_.detector_types) {
                auto detector = AnomalyDetectorFactory::create(type);
                if (detector) {
                    ensemble_detector_->add_detector(std::move(detector));
                }
            }
        } else if (!config_.detector_types.empty()) {
            detector_ = AnomalyDetectorFactory::create(config_.detector_types[0]);
        }
    }

    void train(const std::vector<std::vector<double>>& data) {
        auto processed_data = preprocess(data);

        if (config_.remove_outliers_before_training) {
            processed_data = remove_outliers(processed_data);
        }

        if (ensemble_detector_) {
            ensemble_detector_->fit(processed_data);
        } else if (detector_) {
            detector_->fit(processed_data);
        }
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) {
        auto processed_data = preprocess(data);

        if (ensemble_detector_) {
            return ensemble_detector_->detect(processed_data);
        } else if (detector_) {
            return detector_->detect(processed_data);
        }

        return AnomalyResult();
    }

    void save_model(const std::string& filepath) {
        // 保存模型参数（简化版）
    }

    void load_model(const std::string& filepath) {
        // 加载模型参数（简化版）
    }

private:
    PipelineConfig config_;
    std::unique_ptr<AnomalyDetectorBase> detector_;
    std::unique_ptr<EnsembleAnomalyDetector> ensemble_detector_;
    std::vector<double> feature_means_;
    std::vector<double> feature_stds_;

    std::vector<std::vector<double>> preprocess(const std::vector<std::vector<double>>& data) {
        if (!config_.normalize) return data;

        if (feature_means_.empty()) {
            // 计算均值和标准差
            size_t n_features = data[0].size();
            feature_means_.resize(n_features, 0.0);
            feature_stds_.resize(n_features, 0.0);

            for (size_t j = 0; j < n_features; ++j) {
                std::vector<double> feature_values;
                for (const auto& sample : data) {
                    feature_values.push_back(sample[j]);
                }
                feature_means_[j] = StatUtils::mean(feature_values);
                feature_stds_[j] = StatUtils::std_dev(feature_values, feature_means_[j]);
            }
        }

        // 标准化
        std::vector<std::vector<double>> normalized_data = data;
        for (auto& sample : normalized_data) {
            for (size_t j = 0; j < sample.size(); ++j) {
                sample[j] = (sample[j] - feature_means_[j]) / (feature_stds_[j] + 1e-10);
            }
        }

        return normalized_data;
    }

    std::vector<std::vector<double>> remove_outliers(const std::vector<std::vector<double>>& data) {
        ZScoreDetector outlier_detector(config_.outlier_threshold);
        auto result = outlier_detector.detect(data);

        std::vector<std::vector<double>> cleaned_data;
        for (size_t i = 0; i < data.size(); ++i) {
            if (!result.is_anomaly[i]) {
                cleaned_data.push_back(data[i]);
            }
        }

        return cleaned_data;
    }
};

// 异常检测评估器
class AnomalyDetectionEvaluator {
public:
    struct EvaluationMetrics {
        double precision;
        double recall;
        double f1_score;
        double accuracy;
        size_t true_positives;
        size_t false_positives;
        size_t true_negatives;
        size_t false_negatives;
    };

    static EvaluationMetrics evaluate(const AnomalyResult& result,
                                      const std::vector<bool>& ground_truth) {
        EvaluationMetrics metrics;

        metrics.true_positives = 0;
        metrics.false_positives = 0;
        metrics.true_negatives = 0;
        metrics.false_negatives = 0;

        for (size_t i = 0; i < result.is_anomaly.size(); ++i) {
            if (result.is_anomaly[i] && ground_truth[i]) {
                metrics.true_positives++;
            } else if (result.is_anomaly[i] && !ground_truth[i]) {
                metrics.false_positives++;
            } else if (!result.is_anomaly[i] && !ground_truth[i]) {
                metrics.true_negatives++;
            } else {
                metrics.false_negatives++;
            }
        }

        metrics.precision = static_cast<double>(metrics.true_positives) /
                           (metrics.true_positives + metrics.false_positives + 1e-10);

        metrics.recall = static_cast<double>(metrics.true_positives) /
                        (metrics.true_positives + metrics.false_negatives + 1e-10);

        metrics.f1_score = 2.0 * metrics.precision * metrics.recall /
                          (metrics.precision + metrics.recall + 1e-10);

        metrics.accuracy = static_cast<double>(metrics.true_positives + metrics.true_negatives) /
                          result.is_anomaly.size();

        return metrics;
    }

    static void print_metrics(const EvaluationMetrics& metrics) {
        std::cout << "Anomaly Detection Evaluation Metrics:\n";
        std::cout << "  Precision: " << metrics.precision << "\n";
        std::cout << "  Recall: " << metrics.recall << "\n";
        std::cout << "  F1-Score: " << metrics.f1_score << "\n";
        std::cout << "  Accuracy: " << metrics.accuracy << "\n";
        std::cout << "  True Positives: " << metrics.true_positives << "\n";
        std::cout << "  False Positives: " << metrics.false_positives << "\n";
        std::cout << "  True Negatives: " << metrics.true_negatives << "\n";
        std::cout << "  False Negatives: " << metrics.false_negatives << "\n";
    }
};

} // namespace anomaly
} // namespace hala
