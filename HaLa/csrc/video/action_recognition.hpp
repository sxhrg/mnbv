#pragma once

#include <vector>
#include <memory>
#include <string>
#include <opencv2/opencv.hpp>
#include "optical_flow.hpp"

namespace hala {
namespace video {

// 动作类别
struct ActionClass {
    int id;
    std::string name;
    float confidence;
};

// 动作识别结果
struct ActionRecognitionResult {
    std::vector<ActionClass> top_k_classes;
    std::vector<float> class_probabilities;
    int predicted_class;
    float confidence;
    std::string class_name;
};

// Two-Stream网络特征
struct TwoStreamFeatures {
    std::vector<float> spatial_features;    // 空间流特征（RGB）
    std::vector<float> temporal_features;   // 时间流特征（光流）
    std::vector<float> fused_features;      // 融合特征
};

// Two-Stream网络
class TwoStreamNetwork {
public:
    TwoStreamNetwork();
    ~TwoStreamNetwork();

    // 提取空间流特征（从RGB帧）
    std::vector<float> extract_spatial_features(const cv::Mat& frame);

    // 提取时间流特征（从光流）
    std::vector<float> extract_temporal_features(const std::vector<OpticalFlowResult>& flows);

    // 融合特征
    std::vector<float> fuse_features(
        const std::vector<float>& spatial_features,
        const std::vector<float>& temporal_features,
        float spatial_weight = 0.5
    );

    // 完整的Two-Stream特征提取
    TwoStreamFeatures extract_features(
        const std::vector<cv::Mat>& frames,
        const std::vector<OpticalFlowResult>& flows
    );

    // 动作识别
    ActionRecognitionResult recognize_action(const TwoStreamFeatures& features);

private:
    std::shared_ptr<OpticalFlowComputer> flow_computer_;

    // 特征维度
    int spatial_feature_dim_;
    int temporal_feature_dim_;
    int fused_feature_dim_;
};

// C3D（3D卷积网络）特征提取器
class C3DFeatureExtractor {
public:
    C3DFeatureExtractor();
    ~C3DFeatureExtractor();

    // 提取C3D特征
    std::vector<float> extract_features(const std::vector<cv::Mat>& video_clip);

    // 设置输入尺寸
    void set_input_size(int width, int height, int depth) {
        input_width_ = width;
        input_height_ = height;
        input_depth_ = depth;
    }

    // 预处理视频片段
    std::vector<cv::Mat> preprocess_clip(const std::vector<cv::Mat>& frames);

    // 3D卷积操作
    struct Conv3DParams {
        int kernel_size[3];  // [depth, height, width]
        int stride[3];
        int padding[3];
        int in_channels;
        int out_channels;
    };

    cv::Mat conv3d(
        const std::vector<cv::Mat>& input,
        const Conv3DParams& params,
        const std::vector<float>& weights
    );

private:
    int input_width_;
    int input_height_;
    int input_depth_;  // 时间维度
    int feature_dim_;
};

// I3D（Inflated 3D）网络
class I3DNetwork {
public:
    I3DNetwork();
    ~I3DNetwork();

    // 提取I3D特征
    std::vector<float> extract_features(const std::vector<cv::Mat>& video_clip);

    // RGB流
    std::vector<float> extract_rgb_features(const std::vector<cv::Mat>& frames);

    // 光流流
    std::vector<float> extract_flow_features(const std::vector<OpticalFlowResult>& flows);

    // 双流融合
    std::vector<float> fuse_streams(
        const std::vector<float>& rgb_features,
        const std::vector<float>& flow_features
    );

    // 动作识别
    ActionRecognitionResult recognize_action(const std::vector<cv::Mat>& video_clip);

private:
    std::shared_ptr<OpticalFlowComputer> flow_computer_;
    int feature_dim_;
};

// SlowFast网络
class SlowFastNetwork {
public:
    SlowFastNetwork();
    ~SlowFastNetwork();

    // 提取SlowFast特征
    struct SlowFastFeatures {
        std::vector<float> slow_features;   // 慢路径特征（低帧率，高通道）
        std::vector<float> fast_features;   // 快路径特征（高帧率，低通道）
        std::vector<float> fused_features;  // 融合特征
    };

    SlowFastFeatures extract_features(const std::vector<cv::Mat>& frames);

    // 慢路径（每4帧采样1帧）
    std::vector<float> extract_slow_pathway(const std::vector<cv::Mat>& frames);

    // 快路径（每帧都处理）
    std::vector<float> extract_fast_pathway(const std::vector<cv::Mat>& frames);

    // 横向连接
    std::vector<float> lateral_connection(
        const std::vector<float>& fast_features,
        int alpha = 8  // 快慢路径的帧率比
    );

    // 动作识别
    ActionRecognitionResult recognize_action(const std::vector<cv::Mat>& frames);

private:
    int slow_feature_dim_;
    int fast_feature_dim_;
    int alpha_;  // 帧率比
    int beta_;   // 通道比
};

// TimeSformer（时空Transformer）
class TimeSformer {
public:
    TimeSformer();
    ~TimeSformer();

    // 提取TimeSformer特征
    std::vector<float> extract_features(const std::vector<cv::Mat>& frames);

    // Patch嵌入
    struct PatchEmbedding {
        std::vector<std::vector<float>> patches;  // [num_patches, embed_dim]
        std::vector<float> cls_token;
        std::vector<float> pos_embedding;
    };

    PatchEmbedding create_patch_embedding(const std::vector<cv::Mat>& frames);

    // 时空注意力
    struct AttentionOutput {
        std::vector<std::vector<float>> attended_features;
        std::vector<std::vector<float>> attention_weights;
    };

    AttentionOutput divided_space_time_attention(
        const std::vector<std::vector<float>>& input_features,
        int num_heads = 8
    );

    // 动作识别
    ActionRecognitionResult recognize_action(const std::vector<cv::Mat>& frames);

private:
    int patch_size_;
    int embed_dim_;
    int num_heads_;
    int num_layers_;
    int num_frames_;
};

// Video Swin Transformer
class VideoSwinTransformer {
public:
    VideoSwinTransformer();
    ~VideoSwinTransformer();

    // 提取Video Swin特征
    std::vector<float> extract_features(const std::vector<cv::Mat>& frames);

    // 3D窗口注意力
    struct Window3D {
        int temporal_size;
        int spatial_height;
        int spatial_width;
    };

    std::vector<std::vector<float>> window_attention_3d(
        const std::vector<std::vector<float>>& input_features,
        const Window3D& window_size
    );

    // 3D Shifted Window注意力
    std::vector<std::vector<float>> shifted_window_attention_3d(
        const std::vector<std::vector<float>>& input_features,
        const Window3D& window_size,
        const std::vector<int>& shift_size
    );

    // 动作识别
    ActionRecognitionResult recognize_action(const std::vector<cv::Mat>& frames);

private:
    Window3D window_size_;
    int embed_dim_;
    int num_heads_;
    int num_layers_;
};

// 动作识别管理器
class ActionRecognitionManager {
public:
    enum class ModelType {
        TWO_STREAM,
        C3D,
        I3D,
        SLOWFAST,
        TIMESFORMER,
        VIDEO_SWIN
    };

    ActionRecognitionManager(ModelType model_type = ModelType::I3D);
    ~ActionRecognitionManager();

    // 识别动作
    ActionRecognitionResult recognize(const std::vector<cv::Mat>& frames);

    // 批量识别
    std::vector<ActionRecognitionResult> recognize_batch(
        const std::vector<std::vector<cv::Mat>>& video_clips
    );

    // 设置模型
    void set_model(ModelType model_type);

    // 加载类别名称
    void load_class_names(const std::vector<std::string>& class_names);

    // 设置Top-K
    void set_top_k(int k) { top_k_ = k; }

private:
    ModelType model_type_;
    std::vector<std::string> class_names_;
    int top_k_;

    // 模型实例
    std::unique_ptr<TwoStreamNetwork> two_stream_;
    std::unique_ptr<C3DFeatureExtractor> c3d_;
    std::unique_ptr<I3DNetwork> i3d_;
    std::unique_ptr<SlowFastNetwork> slowfast_;
    std::unique_ptr<TimeSformer> timesformer_;
    std::unique_ptr<VideoSwinTransformer> video_swin_;

    void initialize_model();
};

} // namespace video
} // namespace hala
