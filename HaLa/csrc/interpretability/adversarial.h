#ifndef HALA_INTERPRETABILITY_ADVERSARIAL_H
#define HALA_INTERPRETABILITY_ADVERSARIAL_H

#include <vector>
#include <string>
#include <functional>
#include <map>

namespace hala {
namespace interpretability {

// 对抗样本生成器
class AdversarialGenerator {
public:
    enum class AttackType {
        FGSM,           // Fast Gradient Sign Method
        PGD,            // Projected Gradient Descent
        CW,             // Carlini-Wagner
        DEEPFOOL,       // DeepFool
        JSMA,           // Jacobian-based Saliency Map Attack
        ONE_PIXEL       // One Pixel Attack
    };

    AdversarialGenerator(AttackType type = AttackType::FGSM);

    // 生成对抗样本
    struct AdversarialSample {
        std::vector<double> original;
        std::vector<double> adversarial;
        std::vector<double> perturbation;
        int original_class;
        int adversarial_class;
        double perturbation_norm;
        bool successful;
    };

    AdversarialSample generate(
        const std::vector<double>& x,
        int true_class,
        std::function<int(const std::vector<double>&)> model_predict,
        std::function<std::vector<double>(const std::vector<double>&)> gradient_func,
        double epsilon = 0.1
    );

    // 批量生成
    std::vector<AdversarialSample> generate_batch(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func,
        double epsilon = 0.1
    );

    // 目标攻击
    AdversarialSample targeted_attack(
        const std::vector<double>& x,
        int target_class,
        std::function<int(const std::vector<double>&)> model_predict,
        std::function<std::vector<double>(const std::vector<double>&)> gradient_func,
        double epsilon = 0.1
    );

    void set_attack_type(AttackType type) { attack_type_ = type; }
    void set_max_iterations(int n) { max_iterations_ = n; }
    void set_step_size(double s) { step_size_ = s; }

private:
    AttackType attack_type_;
    int max_iterations_;
    double step_size_;

    // FGSM攻击
    std::vector<double> fgsm_attack(
        const std::vector<double>& x,
        const std::vector<double>& gradient,
        double epsilon
    );

    // PGD攻击
    std::vector<double> pgd_attack(
        const std::vector<double>& x,
        int true_class,
        std::function<int(const std::vector<double>&)> model_predict,
        std::function<std::vector<double>(const std::vector<double>&)> gradient_func,
        double epsilon
    );

    // C&W攻击
    std::vector<double> cw_attack(
        const std::vector<double>& x,
        int true_class,
        std::function<int(const std::vector<double>&)> model_predict,
        double epsilon
    );
};

// 鲁棒性测试器
class RobustnessTest {
public:
    RobustnessTest();

    // 测试对抗鲁棒性
    struct RobustnessReport {
        double accuracy_clean;
        double accuracy_adversarial;
        double avg_perturbation_norm;
        double success_rate;
        std::map<std::string, double> metrics;
    };

    RobustnessReport test_adversarial_robustness(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func,
        const std::vector<double>& epsilons = {0.01, 0.05, 0.1}
    );

    // 测试噪声鲁棒性
    struct NoiseRobustness {
        std::map<std::string, double> noise_type_accuracy;  // gaussian, uniform, salt_pepper
        double avg_accuracy;
    };

    NoiseRobustness test_noise_robustness(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        double noise_level = 0.1
    );

    // 测试输入变换鲁棒性
    struct TransformRobustness {
        double rotation_robustness;
        double scaling_robustness;
        double translation_robustness;
    };

    TransformRobustness test_transform_robustness(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict
    );

    // 计算鲁棒性分数
    double compute_robustness_score(const RobustnessReport& report);

private:
    // 添加噪声
    std::vector<std::vector<double>> add_noise(
        const std::vector<std::vector<double>>& X,
        const std::string& noise_type,
        double noise_level
    );
};

// 模型攻击器
class ModelAttacker {
public:
    ModelAttacker();

    // 黑盒攻击
    struct BlackBoxAttack {
        std::vector<std::vector<double>> adversarial_samples;
        std::vector<int> original_predictions;
        std::vector<int> adversarial_predictions;
        int num_queries;
        double success_rate;
    };

    BlackBoxAttack black_box_attack(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        int max_queries = 1000
    );

    // 白盒攻击
    struct WhiteBoxAttack {
        std::vector<std::vector<double>> adversarial_samples;
        std::vector<double> perturbation_norms;
        double success_rate;
        double avg_perturbation;
    };

    WhiteBoxAttack white_box_attack(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func
    );

    // 迁移攻击
    struct TransferAttack {
        std::vector<std::vector<double>> adversarial_samples;
        double transfer_rate;
        std::map<std::string, double> model_success_rates;
    };

    TransferAttack transfer_attack(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> source_model,
        const std::vector<std::function<std::vector<int>(const std::vector<std::vector<double>>&)>>& target_models
    );

    // 后门攻击
    struct BackdoorAttack {
        std::vector<std::vector<double>> poisoned_samples;
        std::vector<double> trigger_pattern;
        double attack_success_rate;
    };

    BackdoorAttack backdoor_attack(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        int target_class,
        double poison_rate = 0.1
    );

private:
    int max_queries_;
    double epsilon_;
};

// 防御机制
class DefenseMechanism {
public:
    enum class DefenseType {
        ADVERSARIAL_TRAINING,
        GRADIENT_MASKING,
        INPUT_TRANSFORMATION,
        DETECTION,
        ENSEMBLE
    };

    DefenseMechanism(DefenseType type = DefenseType::ADVERSARIAL_TRAINING);

    // 应用防御
    std::vector<std::vector<double>> apply_defense(
        const std::vector<std::vector<double>>& X
    );

    // 对抗训练
    struct AdversarialTrainingConfig {
        double epsilon;
        int num_steps;
        double step_size;
        double mix_ratio;  // 对抗样本混合比例
    };

    void configure_adversarial_training(const AdversarialTrainingConfig& config);

    // 输入变换防御
    std::vector<std::vector<double>> input_transformation(
        const std::vector<std::vector<double>>& X,
        const std::string& transform_type  // jpeg_compression, bit_depth_reduction, etc.
    );

    // 检测对抗样本
    struct DetectionResult {
        std::vector<bool> is_adversarial;
        std::vector<double> confidence_scores;
        double detection_accuracy;
    };

    DetectionResult detect_adversarial(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict
    );

    // 集成防御
    std::vector<int> ensemble_defense(
        const std::vector<std::vector<double>>& X,
        const std::vector<std::function<std::vector<int>(const std::vector<std::vector<double>>&)>>& models
    );

    void set_defense_type(DefenseType type) { defense_type_ = type; }

private:
    DefenseType defense_type_;
    AdversarialTrainingConfig adv_training_config_;

    // 梯度掩码
    std::vector<std::vector<double>> gradient_masking(
        const std::vector<std::vector<double>>& X
    );
};

// 对抗性分析器
class AdversarialAnalyzer {
public:
    AdversarialAnalyzer();

    // 分析对抗样本
    struct AdversarialAnalysis {
        std::vector<int> vulnerable_features;
        std::map<int, double> feature_sensitivity;
        std::vector<std::string> vulnerability_patterns;
        double overall_vulnerability_score;
    };

    AdversarialAnalysis analyze_adversarial_samples(
        const std::vector<std::vector<double>>& original_samples,
        const std::vector<std::vector<double>>& adversarial_samples
    );

    // 分析决策边界
    struct BoundaryAnalysis {
        double boundary_thickness;
        std::vector<double> boundary_curvature;
        std::vector<int> unstable_regions;
    };

    BoundaryAnalysis analyze_decision_boundary(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict
    );

    // 计算对抗性风险
    struct RiskAssessment {
        double risk_score;
        std::vector<std::string> high_risk_scenarios;
        std::vector<std::string> recommendations;
    };

    RiskAssessment assess_adversarial_risk(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict
    );

    // 生成对抗性报告
    std::string generate_adversarial_report(
        const AdversarialAnalysis& analysis,
        const RiskAssessment& risk
    );
};

// 认证防御
class CertifiedDefense {
public:
    CertifiedDefense();

    // 随机平滑
    struct RandomizedSmoothing {
        std::vector<int> certified_predictions;
        std::vector<double> certified_radii;
        double certification_rate;
    };

    RandomizedSmoothing randomized_smoothing(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        double noise_std = 0.1,
        int num_samples = 100
    );

    // 区间边界传播
    struct IntervalBoundPropagation {
        std::vector<std::pair<double, double>> output_bounds;
        bool certified_robust;
    };

    IntervalBoundPropagation interval_bound_propagation(
        const std::vector<double>& x,
        double epsilon,
        std::function<std::vector<double>(const std::vector<double>&)> model_forward
    );

    // 计算认证准确率
    double compute_certified_accuracy(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        double epsilon
    );
};

} // namespace interpretability
} // namespace hala

#endif // HALA_INTERPRETABILITY_ADVERSARIAL_H
