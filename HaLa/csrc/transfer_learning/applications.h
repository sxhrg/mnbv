#ifndef HALA_TRANSFER_APPLICATIONS_H
#define HALA_TRANSFER_APPLICATIONS_H

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>

namespace hala {
namespace transfer_learning {

class Tensor;
class Module;
class TransferLearner;
class DomainAdapter;

// 跨域图像分类
class CrossDomainImageClassifier {
public:
    struct Config {
        int num_classes = 10;
        int image_size = 224;
        int num_channels = 3;
        std::string pretrained_model = "resnet50";
        std::string adaptation_method = "DANN";  // DANN, CORAL, MMD, ADDA
        double learning_rate = 0.001;
        int num_epochs = 100;
    };

    CrossDomainImageClassifier(const Config& config);

    void train(const std::vector<Tensor>& source_images,
              const std::vector<Tensor>& source_labels,
              const std::vector<Tensor>& target_images);

    Tensor predict(const Tensor& image);
    std::vector<Tensor> predict_batch(const std::vector<Tensor>& images);

    double evaluate(const std::vector<Tensor>& images,
                   const std::vector<Tensor>& labels);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    std::shared_ptr<Module> backbone_;
    std::shared_ptr<DomainAdapter> adapter_;
    Config config_;
};

// 跨语言NLP
class CrossLingualNLP {
public:
    enum class TaskType {
        CLASSIFICATION,
        NER,
        TRANSLATION,
        QA
    };

    struct Config {
        TaskType task = TaskType::CLASSIFICATION;
        std::string source_language = "en";
        std::string target_language = "zh";
        int embedding_dim = 768;
        int num_classes = 2;
        std::string pretrained_model = "mbert";
        double learning_rate = 0.00002;
        int num_epochs = 10;
    };

    CrossLingualNLP(const Config& config);

    void train(const std::vector<std::string>& source_texts,
              const std::vector<Tensor>& source_labels,
              const std::vector<std::string>& target_texts);

    Tensor predict(const std::string& text);
    std::vector<Tensor> predict_batch(const std::vector<std::string>& texts);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    Tensor encode_text(const std::string& text);
    std::vector<Tensor> align_embeddings(const std::vector<Tensor>& source_emb,
                                        const std::vector<Tensor>& target_emb);

    std::shared_ptr<Module> encoder_;
    std::shared_ptr<Module> task_head_;
    std::shared_ptr<DomainAdapter> adapter_;
    Config config_;
};

// 医疗影像迁移
class MedicalImageTransfer {
public:
    enum class Modality {
        CT,
        MRI,
        XRAY,
        ULTRASOUND,
        PET
    };

    struct Config {
        Modality source_modality = Modality::CT;
        Modality target_modality = Modality::MRI;
        int num_classes = 2;  // 例如：正常/异常
        int image_size = 256;
        std::string pretrained_model = "resnet50";
        bool use_domain_adaptation = true;
        double learning_rate = 0.0001;
        int num_epochs = 50;
    };

    MedicalImageTransfer(const Config& config);

    void train(const std::vector<Tensor>& source_images,
              const std::vector<Tensor>& source_labels,
              const std::vector<Tensor>& target_images,
              const std::vector<Tensor>& target_labels = {});

    Tensor predict(const Tensor& image);
    Tensor segment(const Tensor& image);  // 分割任务

    struct DiagnosisResult {
        int class_id;
        double confidence;
        std::vector<std::string> findings;
        Tensor attention_map;
    };

    DiagnosisResult diagnose(const Tensor& image);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    Tensor preprocess_medical_image(const Tensor& image, Modality modality);
    Tensor generate_attention_map(const Tensor& features);

    std::shared_ptr<Module> feature_extractor_;
    std::shared_ptr<Module> classifier_;
    std::shared_ptr<Module> segmentation_head_;
    std::shared_ptr<DomainAdapter> adapter_;
    Config config_;
};

// 工业缺陷检测
class IndustrialDefectDetection {
public:
    enum class ProductType {
        PCB,
        FABRIC,
        METAL,
        PLASTIC,
        WOOD
    };

    struct Config {
        ProductType source_product = ProductType::PCB;
        ProductType target_product = ProductType::FABRIC;
        int image_size = 512;
        double detection_threshold = 0.5;
        bool use_few_shot = true;
        int few_shot_samples = 5;
        double learning_rate = 0.0001;
        int num_epochs = 100;
    };

    IndustrialDefectDetection(const Config& config);

    void train(const std::vector<Tensor>& source_images,
              const std::vector<Tensor>& source_labels,
              const std::vector<Tensor>& target_images,
              const std::vector<Tensor>& target_labels = {});

    struct DefectResult {
        bool has_defect;
        std::vector<std::pair<int, int>> defect_locations;  // (x, y)
        std::vector<std::pair<int, int>> defect_sizes;      // (width, height)
        std::vector<std::string> defect_types;
        std::vector<double> confidences;
        Tensor heatmap;
    };

    DefectResult detect(const Tensor& image);
    std::vector<DefectResult> detect_batch(const std::vector<Tensor>& images);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    Tensor extract_defect_features(const Tensor& image);
    std::vector<std::pair<int, int>> localize_defects(const Tensor& heatmap);

    std::shared_ptr<Module> backbone_;
    std::shared_ptr<Module> detection_head_;
    std::shared_ptr<Module> localization_head_;
    std::shared_ptr<DomainAdapter> adapter_;
    Config config_;
};

// 语音识别跨域适应
class CrossDomainSpeechRecognition {
public:
    struct Config {
        std::string source_domain = "clean";  // clean, noisy, accented
        std::string target_domain = "noisy";
        int sample_rate = 16000;
        int num_mels = 80;
        std::string pretrained_model = "wav2vec2";
        double learning_rate = 0.00001;
        int num_epochs = 20;
    };

    CrossDomainSpeechRecognition(const Config& config);

    void train(const std::vector<Tensor>& source_audio,
              const std::vector<std::string>& source_transcripts,
              const std::vector<Tensor>& target_audio,
              const std::vector<std::string>& target_transcripts = {});

    std::string recognize(const Tensor& audio);
    std::vector<std::string> recognize_batch(const std::vector<Tensor>& audio_batch);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    Tensor extract_acoustic_features(const Tensor& audio);

    std::shared_ptr<Module> acoustic_model_;
    std::shared_ptr<Module> language_model_;
    std::shared_ptr<DomainAdapter> adapter_;
    Config config_;
};

// 视频动作识别迁移
class VideoActionTransfer {
public:
    struct Config {
        std::string source_dataset = "kinetics";
        std::string target_dataset = "ucf101";
        int num_classes = 101;
        int num_frames = 16;
        int frame_size = 224;
        std::string backbone = "i3d";
        double learning_rate = 0.001;
        int num_epochs = 50;
    };

    VideoActionTransfer(const Config& config);

    void train(const std::vector<Tensor>& source_videos,
              const std::vector<Tensor>& source_labels,
              const std::vector<Tensor>& target_videos,
              const std::vector<Tensor>& target_labels = {});

    Tensor predict(const Tensor& video);

    struct ActionResult {
        int action_id;
        std::string action_name;
        double confidence;
        std::vector<double> temporal_scores;  // 每帧的得分
    };

    ActionResult recognize_action(const Tensor& video);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    Tensor extract_spatiotemporal_features(const Tensor& video);

    std::shared_ptr<Module> spatial_stream_;
    std::shared_ptr<Module> temporal_stream_;
    std::shared_ptr<Module> fusion_module_;
    std::shared_ptr<TransferLearner> transfer_learner_;
    Config config_;
};

// 情感分析跨域
class CrossDomainSentimentAnalysis {
public:
    struct Config {
        std::string source_domain = "movie_reviews";
        std::string target_domain = "product_reviews";
        int num_classes = 3;  // negative, neutral, positive
        int max_length = 512;
        std::string pretrained_model = "bert";
        double learning_rate = 0.00002;
        int num_epochs = 10;
    };

    CrossDomainSentimentAnalysis(const Config& config);

    void train(const std::vector<std::string>& source_texts,
              const std::vector<Tensor>& source_labels,
              const std::vector<std::string>& target_texts,
              const std::vector<Tensor>& target_labels = {});

    int predict_sentiment(const std::string& text);

    struct SentimentResult {
        int sentiment;  // 0: negative, 1: neutral, 2: positive
        double confidence;
        std::vector<double> class_probabilities;
        std::vector<std::pair<std::string, double>> important_words;
    };

    SentimentResult analyze(const std::string& text);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    Tensor encode_text(const std::string& text);
    std::vector<std::pair<std::string, double>> extract_important_words(
        const std::string& text, const Tensor& attention_weights);

    std::shared_ptr<Module> text_encoder_;
    std::shared_ptr<Module> sentiment_classifier_;
    std::shared_ptr<DomainAdapter> adapter_;
    Config config_;
};

// 迁移学习工具类
class TransferLearningUtils {
public:
    // 模型选择
    static std::shared_ptr<Module> load_pretrained_model(
        const std::string& model_name,
        const std::string& weights_path = "");

    // 特征提取
    static std::vector<Tensor> extract_features(
        std::shared_ptr<Module> model,
        const std::vector<Tensor>& data,
        int layer_idx = -1);

    // 域相似度计算
    static double compute_domain_similarity(
        const std::vector<Tensor>& source_features,
        const std::vector<Tensor>& target_features);

    // A-distance (域差异度量)
    static double compute_a_distance(
        const std::vector<Tensor>& source_data,
        const std::vector<Tensor>& target_data);

    // 最优层选择
    static int select_best_layer_for_transfer(
        std::shared_ptr<Module> model,
        const std::vector<Tensor>& source_data,
        const std::vector<Tensor>& target_data);

    // 学习率调度
    static double compute_adaptive_learning_rate(
        double base_lr,
        int current_epoch,
        int total_epochs,
        const std::string& schedule = "cosine");

    // 数据增强
    static std::vector<Tensor> augment_target_data(
        const std::vector<Tensor>& target_data,
        int augmentation_factor = 5);
};

} // namespace transfer_learning
} // namespace hala

#endif // HALA_TRANSFER_APPLICATIONS_H
