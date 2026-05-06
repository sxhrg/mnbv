#include "action_recognition.hpp"
#include <algorithm>
#include <numeric>
#include <cmath>

namespace hala {
namespace video {

// TwoStreamNetwork实现
TwoStreamNetwork::TwoStreamNetwork()
    : spatial_feature_dim_(2048),
      temporal_feature_dim_(1024),
      fused_feature_dim_(3072) {
    flow_computer_ = std::make_shared<OpticalFlowComputer>(OpticalFlowMethod::FARNEBACK);
}

TwoStreamNetwork::~TwoStreamNetwork() {}

std::vector<float> TwoStreamNetwork::extract_spatial_features(const cv::Mat& frame) {
    std::vector<float> features;
    features.reserve(spatial_feature_dim_);

    // 预处理
    cv::Mat resized;
    cv::resize(frame, resized, cv::Size(224, 224));
    resized.convertTo(resized, CV_32F, 1.0 / 255.0);

    // 简化的特征提取（实际应使用CNN）
    cv::Mat flattened = resized.reshape(1, 1);
    features.assign(flattened.begin<float>(), flattened.end<float>());

    // 降维到目标维度
    if (features.size() > static_cast<size_t>(spatial_feature_dim_)) {
        features.resize(spatial_feature_dim_);
    } else {
        features.resize(spatial_feature_dim_, 0.0f);
    }

    return features;
}

std::vector<float> TwoStreamNetwork::extract_temporal_features(
    const std::vector<OpticalFlowResult>& flows) {

    std::vector<float> features;
    features.reserve(temporal_feature_dim_);

    OpticalFlowFeatureExtractor extractor;

    // 从每个光流提取特征
    for (const auto& flow : flows) {
        auto hof = extractor.extract_hof(flow, 9);
        auto mbh = extractor.extract_mbh(flow, 8);
        auto stats = extractor.extract_statistics(flow);

        features.insert(features.end(), hof.begin(), hof.end());
        features.insert(features.end(), mbh.begin(), mbh.end());
        features.push_back(stats.mean_magnitude);
        features.push_back(stats.std_magnitude);
    }

    // 调整到目标维度
    if (features.size() > static_cast<size_t>(temporal_feature_dim_)) {
        features.resize(temporal_feature_dim_);
    } else {
        features.resize(temporal_feature_dim_, 0.0f);
    }

    return features;
}

std::vector<float> TwoStreamNetwork::fuse_features(
    const std::vector<float>& spatial_features,
    const std::vector<float>& temporal_features,
    float spatial_weight) {

    std::vector<float> fused;
    fused.reserve(spatial_features.size() + temporal_features.size());

    // 加权融合
    for (float f : spatial_features) {
        fused.push_back(f * spatial_weight);
    }

    float temporal_weight = 1.0f - spatial_weight;
    for (float f : temporal_features) {
        fused.push_back(f * temporal_weight);
    }

    return fused;
}

TwoStreamFeatures TwoStreamNetwork::extract_features(
    const std::vector<cv::Mat>& frames,
    const std::vector<OpticalFlowResult>& flows) {

    TwoStreamFeatures features;

    // 提取空间特征（使用中间帧）
    if (!frames.empty()) {
        size_t mid_idx = frames.size() / 2;
        features.spatial_features = extract_spatial_features(frames[mid_idx]);
    }

    // 提取时间特征
    features.temporal_features = extract_temporal_features(flows);

    // 融合特征
    features.fused_features = fuse_features(
        features.spatial_features,
        features.temporal_features
    );

    return features;
}

ActionRecognitionResult TwoStreamNetwork::recognize_action(const TwoStreamFeatures& features) {
    ActionRecognitionResult result;

    // 简化的分类（实际应使用全连接层+softmax）
    int num_classes = 101;  // 假设101个动作类别
    result.class_probabilities.resize(num_classes, 0.0f);

    // 计算特征的简单统计作为伪概率
    float sum = 0.0f;
    for (size_t i = 0; i < std::min(features.fused_features.size(),
                                     static_cast<size_t>(num_classes)); ++i) {
        float val = std::abs(features.fused_features[i]);
        result.class_probabilities[i] = val;
        sum += val;
    }

    // 归一化
    if (sum > 0) {
        for (float& prob : result.class_probabilities) {
            prob /= sum;
        }
    }

    // 找到最大概率
    auto max_it = std::max_element(result.class_probabilities.begin(),
                                    result.class_probabilities.end());
    result.predicted_class = std::distance(result.class_probabilities.begin(), max_it);
    result.confidence = *max_it;

    return result;
}

// C3DFeatureExtractor实现
C3DFeatureExtractor::C3DFeatureExtractor()
    : input_width_(112),
      input_height_(112),
      input_depth_(16),
      feature_dim_(4096) {}

C3DFeatureExtractor::~C3DFeatureExtractor() {}

std::vector<cv::Mat> C3DFeatureExtractor::preprocess_clip(const std::vector<cv::Mat>& frames) {
    std::vector<cv::Mat> processed;
    processed.reserve(input_depth_);

    // 采样到固定帧数
    int step = std::max(1, static_cast<int>(frames.size()) / input_depth_);

    for (int i = 0; i < input_depth_ && i * step < static_cast<int>(frames.size()); ++i) {
        cv::Mat frame = frames[i * step];
        cv::Mat resized;
        cv::resize(frame, resized, cv::Size(input_width_, input_height_));
        resized.convertTo(resized, CV_32F, 1.0 / 255.0);
        processed.push_back(resized);
    }

    // 填充到固定长度
    while (processed.size() < static_cast<size_t>(input_depth_)) {
        processed.push_back(processed.back().clone());
    }

    return processed;
}

std::vector<float> C3DFeatureExtractor::extract_features(const std::vector<cv::Mat>& video_clip) {
    auto processed = preprocess_clip(video_clip);

    std::vector<float> features;
    features.reserve(feature_dim_);

    // 简化的3D特征提取
    for (const auto& frame : processed) {
        cv::Scalar mean_val = cv::mean(frame);
        for (int i = 0; i < 4; ++i) {
            features.push_back(mean_val[i % frame.channels()]);
        }
    }

    // 调整到目标维度
    features.resize(feature_dim_, 0.0f);

    return features;
}

cv::Mat C3DFeatureExtractor::conv3d(
    const std::vector<cv::Mat>& input,
    const Conv3DParams& params,
    const std::vector<float>& weights) {

    // 简化的3D卷积实现
    int out_depth = (input.size() + 2 * params.padding[0] - params.kernel_size[0]) /
                    params.stride[0] + 1;
    int out_height = (input[0].rows + 2 * params.padding[1] - params.kernel_size[1]) /
                     params.stride[1] + 1;
    int out_width = (input[0].cols + 2 * params.padding[2] - params.kernel_size[2]) /
                    params.stride[2] + 1;

    cv::Mat output = cv::Mat::zeros(out_height, out_width, CV_32FC(params.out_channels));

    return output;
}

// I3DNetwork实现
I3DNetwork::I3DNetwork() : feature_dim_(1024) {
    flow_computer_ = std::make_shared<OpticalFlowComputer>(OpticalFlowMethod::FARNEBACK);
}

I3DNetwork::~I3DNetwork() {}

std::vector<float> I3DNetwork::extract_rgb_features(const std::vector<cv::Mat>& frames) {
    std::vector<float> features;
    features.reserve(feature_dim_);

    // 简化的RGB特征提取
    for (const auto& frame : frames) {
        cv::Mat resized;
        cv::resize(frame, resized, cv::Size(224, 224));
        cv::Scalar mean_val = cv::mean(resized);

        for (int i = 0; i < 3; ++i) {
            features.push_back(mean_val[i]);
        }
    }

    features.resize(feature_dim_, 0.0f);
    return features;
}

std::vector<float> I3DNetwork::extract_flow_features(const std::vector<OpticalFlowResult>& flows) {
    std::vector<float> features;
    features.reserve(feature_dim_);

    OpticalFlowFeatureExtractor extractor;

    for (const auto& flow : flows) {
        auto hof = extractor.extract_hof(flow, 9);
        features.insert(features.end(), hof.begin(), hof.end());
    }

    features.resize(feature_dim_, 0.0f);
    return features;
}

std::vector<float> I3DNetwork::fuse_streams(
    const std::vector<float>& rgb_features,
    const std::vector<float>& flow_features) {

    std::vector<float> fused;
    fused.reserve(rgb_features.size() + flow_features.size());

    fused.insert(fused.end(), rgb_features.begin(), rgb_features.end());
    fused.insert(fused.end(), flow_features.begin(), flow_features.end());

    return fused;
}

std::vector<float> I3DNetwork::extract_features(const std::vector<cv::Mat>& video_clip) {
    auto rgb_features = extract_rgb_features(video_clip);

    // 计算光流
    std::vector<OpticalFlowResult> flows;
    for (size_t i = 1; i < video_clip.size(); ++i) {
        flows.push_back(flow_computer_->compute(video_clip[i-1], video_clip[i]));
    }

    auto flow_features = extract_flow_features(flows);

    return fuse_streams(rgb_features, flow_features);
}

ActionRecognitionResult I3DNetwork::recognize_action(const std::vector<cv::Mat>& video_clip) {
    auto features = extract_features(video_clip);

    ActionRecognitionResult result;
    int num_classes = 400;  // Kinetics-400
    result.class_probabilities.resize(num_classes, 0.0f);

    // 简化的分类
    float sum = 0.0f;
    for (size_t i = 0; i < std::min(features.size(), static_cast<size_t>(num_classes)); ++i) {
        float val = std::abs(features[i]);
        result.class_probabilities[i] = val;
        sum += val;
    }

    if (sum > 0) {
        for (float& prob : result.class_probabilities) {
            prob /= sum;
        }
    }

    auto max_it = std::max_element(result.class_probabilities.begin(),
                                    result.class_probabilities.end());
    result.predicted_class = std::distance(result.class_probabilities.begin(), max_it);
    result.confidence = *max_it;

    return result;
}

// SlowFastNetwork实现
SlowFastNetwork::SlowFastNetwork()
    : slow_feature_dim_(2048),
      fast_feature_dim_(256),
      alpha_(8),
      beta_(8) {}

SlowFastNetwork::~SlowFastNetwork() {}

std::vector<float> SlowFastNetwork::extract_slow_pathway(const std::vector<cv::Mat>& frames) {
    std::vector<float> features;
    features.reserve(slow_feature_dim_);

    // 慢路径：每alpha帧采样一次
    for (size_t i = 0; i < frames.size(); i += alpha_) {
        cv::Mat resized;
        cv::resize(frames[i], resized, cv::Size(224, 224));
        cv::Scalar mean_val = cv::mean(resized);

        for (int j = 0; j < 3; ++j) {
            features.push_back(mean_val[j]);
        }
    }

    features.resize(slow_feature_dim_, 0.0f);
    return features;
}

std::vector<float> SlowFastNetwork::extract_fast_pathway(const std::vector<cv::Mat>& frames) {
    std::vector<float> features;
    features.reserve(fast_feature_dim_);

    // 快路径：处理所有帧
    for (const auto& frame : frames) {
        cv::Mat resized;
        cv::resize(frame, resized, cv::Size(224, 224));
        cv::Scalar mean_val = cv::mean(resized);

        features.push_back(mean_val[0]);  // 使用更少的通道
    }

    features.resize(fast_feature_dim_, 0.0f);
    return features;
}

std::vector<float> SlowFastNetwork::lateral_connection(
    const std::vector<float>& fast_features,
    int alpha) {

    std::vector<float> connected;
    connected.reserve(fast_features.size() / alpha);

    // 时间池化
    for (size_t i = 0; i < fast_features.size(); i += alpha) {
        float sum = 0.0f;
        for (int j = 0; j < alpha && i + j < fast_features.size(); ++j) {
            sum += fast_features[i + j];
        }
        connected.push_back(sum / alpha);
    }

    return connected;
}

SlowFastNetwork::SlowFastFeatures SlowFastNetwork::extract_features(
    const std::vector<cv::Mat>& frames) {

    SlowFastFeatures features;

    features.slow_features = extract_slow_pathway(frames);
    features.fast_features = extract_fast_pathway(frames);

    // 横向连接
    auto lateral = lateral_connection(features.fast_features, alpha_);

    // 融合
    features.fused_features = features.slow_features;
    features.fused_features.insert(features.fused_features.end(),
                                   lateral.begin(), lateral.end());

    return features;
}

ActionRecognitionResult SlowFastNetwork::recognize_action(const std::vector<cv::Mat>& frames) {
    auto features = extract_features(frames);

    ActionRecognitionResult result;
    int num_classes = 400;
    result.class_probabilities.resize(num_classes, 0.0f);

    // 简化的分类
    float sum = 0.0f;
    for (size_t i = 0; i < std::min(features.fused_features.size(),
                                     static_cast<size_t>(num_classes)); ++i) {
        float val = std::abs(features.fused_features[i]);
        result.class_probabilities[i] = val;
        sum += val;
    }

    if (sum > 0) {
        for (float& prob : result.class_probabilities) {
            prob /= sum;
        }
    }

    auto max_it = std::max_element(result.class_probabilities.begin(),
                                    result.class_probabilities.end());
    result.predicted_class = std::distance(result.class_probabilities.begin(), max_it);
    result.confidence = *max_it;

    return result;
}

// TimeSformer实现
TimeSformer::TimeSformer()
    : patch_size_(16),
      embed_dim_(768),
      num_heads_(12),
      num_layers_(12),
      num_frames_(8) {}

TimeSformer::~TimeSformer() {}

TimeSformer::PatchEmbedding TimeSformer::create_patch_embedding(
    const std::vector<cv::Mat>& frames) {

    PatchEmbedding embedding;

    int num_patches_per_frame = (224 / patch_size_) * (224 / patch_size_);
    int total_patches = num_patches_per_frame * num_frames_;

    embedding.patches.resize(total_patches);
    for (auto& patch : embedding.patches) {
        patch.resize(embed_dim_, 0.0f);
    }

    // CLS token
    embedding.cls_token.resize(embed_dim_, 0.0f);

    // 位置编码
    embedding.pos_embedding.resize((total_patches + 1) * embed_dim_, 0.0f);

    return embedding;
}

TimeSformer::AttentionOutput TimeSformer::divided_space_time_attention(
    const std::vector<std::vector<float>>& input_features,
    int num_heads) {

    AttentionOutput output;
    output.attended_features = input_features;
    output.attention_weights.resize(input_features.size());

    // 简化的注意力实现
    for (size_t i = 0; i < input_features.size(); ++i) {
        output.attention_weights[i].resize(input_features.size(), 1.0f / input_features.size());
    }

    return output;
}

std::vector<float> TimeSformer::extract_features(const std::vector<cv::Mat>& frames) {
    auto embedding = create_patch_embedding(frames);

    // 简化的Transformer处理
    auto attention_output = divided_space_time_attention(embedding.patches, num_heads_);

    // 返回CLS token作为特征
    return embedding.cls_token;
}

ActionRecognitionResult TimeSformer::recognize_action(const std::vector<cv::Mat>& frames) {
    auto features = extract_features(frames);

    ActionRecognitionResult result;
    int num_classes = 400;
    result.class_probabilities.resize(num_classes, 0.0f);

    // 简化的分类
    float sum = 0.0f;
    for (size_t i = 0; i < std::min(features.size(), static_cast<size_t>(num_classes)); ++i) {
        float val = std::abs(features[i]);
        result.class_probabilities[i] = val;
        sum += val;
    }

    if (sum > 0) {
        for (float& prob : result.class_probabilities) {
            prob /= sum;
        }
    }

    auto max_it = std::max_element(result.class_probabilities.begin(),
                                    result.class_probabilities.end());
    result.predicted_class = std::distance(result.class_probabilities.begin(), max_it);
    result.confidence = *max_it;

    return result;
}

// VideoSwinTransformer实现
VideoSwinTransformer::VideoSwinTransformer()
    : embed_dim_(96),
      num_heads_(3),
      num_layers_(2) {
    window_size_.temporal_size = 8;
    window_size_.spatial_height = 7;
    window_size_.spatial_width = 7;
}

VideoSwinTransformer::~VideoSwinTransformer() {}

std::vector<std::vector<float>> VideoSwinTransformer::window_attention_3d(
    const std::vector<std::vector<float>>& input_features,
    const Window3D& window_size) {

    // 简化的3D窗口注意力
    std::vector<std::vector<float>> output = input_features;

    // 实际实现需要窗口分割和注意力计算
    return output;
}

std::vector<std::vector<float>> VideoSwinTransformer::shifted_window_attention_3d(
    const std::vector<std::vector<float>>& input_features,
    const Window3D& window_size,
    const std::vector<int>& shift_size) {

    // 简化的Shifted Window注意力
    std::vector<std::vector<float>> output = input_features;

    // 实际实现需要窗口移位和注意力计算
    return output;
}

std::vector<float> VideoSwinTransformer::extract_features(const std::vector<cv::Mat>& frames) {
    std::vector<float> features;
    features.reserve(embed_dim_ * 8);

    // 简化的特征提取
    for (const auto& frame : frames) {
        cv::Mat resized;
        cv::resize(frame, resized, cv::Size(224, 224));
        cv::Scalar mean_val = cv::mean(resized);

        for (int i = 0; i < 3; ++i) {
            features.push_back(mean_val[i]);
        }
    }

    features.resize(embed_dim_ * 8, 0.0f);
    return features;
}

ActionRecognitionResult VideoSwinTransformer::recognize_action(const std::vector<cv::Mat>& frames) {
    auto features = extract_features(frames);

    ActionRecognitionResult result;
    int num_classes = 400;
    result.class_probabilities.resize(num_classes, 0.0f);

    // 简化的分类
    float sum = 0.0f;
    for (size_t i = 0; i < std::min(features.size(), static_cast<size_t>(num_classes)); ++i) {
        float val = std::abs(features[i]);
        result.class_probabilities[i] = val;
        sum += val;
    }

    if (sum > 0) {
        for (float& prob : result.class_probabilities) {
            prob /= sum;
        }
    }

    auto max_it = std::max_element(result.class_probabilities.begin(),
                                    result.class_probabilities.end());
    result.predicted_class = std::distance(result.class_probabilities.begin(), max_it);
    result.confidence = *max_it;

    return result;
}

// ActionRecognitionManager实现
ActionRecognitionManager::ActionRecognitionManager(ModelType model_type)
    : model_type_(model_type), top_k_(5) {
    initialize_model();
}

ActionRecognitionManager::~ActionRecognitionManager() {}

void ActionRecognitionManager::initialize_model() {
    switch (model_type_) {
        case ModelType::TWO_STREAM:
            two_stream_ = std::make_unique<TwoStreamNetwork>();
            break;
        case ModelType::C3D:
            c3d_ = std::make_unique<C3DFeatureExtractor>();
            break;
        case ModelType::I3D:
            i3d_ = std::make_unique<I3DNetwork>();
            break;
        case ModelType::SLOWFAST:
            slowfast_ = std::make_unique<SlowFastNetwork>();
            break;
        case ModelType::TIMESFORMER:
            timesformer_ = std::make_unique<TimeSformer>();
            break;
        case ModelType::VIDEO_SWIN:
            video_swin_ = std::make_unique<VideoSwinTransformer>();
            break;
    }
}

void ActionRecognitionManager::set_model(ModelType model_type) {
    model_type_ = model_type;
    initialize_model();
}

void ActionRecognitionManager::load_class_names(const std::vector<std::string>& class_names) {
    class_names_ = class_names;
}

ActionRecognitionResult ActionRecognitionManager::recognize(const std::vector<cv::Mat>& frames) {
    ActionRecognitionResult result;

    switch (model_type_) {
        case ModelType::TWO_STREAM: {
            if (two_stream_) {
                OpticalFlowComputer flow_computer;
                auto flows = flow_computer.compute_video(frames);
                auto features = two_stream_->extract_features(frames, flows);
                result = two_stream_->recognize_action(features);
            }
            break;
        }
        case ModelType::C3D: {
            if (c3d_) {
                auto features = c3d_->extract_features(frames);
                // 简化的分类
                result.class_probabilities.resize(101, 0.0f);
                result.predicted_class = 0;
                result.confidence = 0.5f;
            }
            break;
        }
        case ModelType::I3D:
            if (i3d_) {
                result = i3d_->recognize_action(frames);
            }
            break;
        case ModelType::SLOWFAST:
            if (slowfast_) {
                result = slowfast_->recognize_action(frames);
            }
            break;
        case ModelType::TIMESFORMER:
            if (timesformer_) {
                result = timesformer_->recognize_action(frames);
            }
            break;
        case ModelType::VIDEO_SWIN:
            if (video_swin_) {
                result = video_swin_->recognize_action(frames);
            }
            break;
    }

    // 添加类别名称
    if (!class_names_.empty() && result.predicted_class < static_cast<int>(class_names_.size())) {
        result.class_name = class_names_[result.predicted_class];
    }

    // 提取Top-K结果
    std::vector<std::pair<int, float>> class_scores;
    for (size_t i = 0; i < result.class_probabilities.size(); ++i) {
        class_scores.emplace_back(i, result.class_probabilities[i]);
    }

    std::partial_sort(class_scores.begin(),
                     class_scores.begin() + std::min(top_k_, static_cast<int>(class_scores.size())),
                     class_scores.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });

    result.top_k_classes.clear();
    for (int i = 0; i < std::min(top_k_, static_cast<int>(class_scores.size())); ++i) {
        ActionClass ac;
        ac.id = class_scores[i].first;
        ac.confidence = class_scores[i].second;
        if (ac.id < static_cast<int>(class_names_.size())) {
            ac.name = class_names_[ac.id];
        }
        result.top_k_classes.push_back(ac);
    }

    return result;
}

std::vector<ActionRecognitionResult> ActionRecognitionManager::recognize_batch(
    const std::vector<std::vector<cv::Mat>>& video_clips) {

    std::vector<ActionRecognitionResult> results;
    results.reserve(video_clips.size());

    for (const auto& clip : video_clips) {
        results.push_back(recognize(clip));
    }

    return results;
}

} // namespace video
} // namespace hala
