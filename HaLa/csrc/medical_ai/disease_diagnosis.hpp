#pragma once

#include "medical_imaging.hpp"
#include <vector>
#include <memory>
#include <string>
#include <map>

namespace hala {
namespace medical {

// 诊断结果
struct DiagnosisResult {
    std::string disease;
    float confidence;
    std::vector<std::string> evidence;
    std::map<std::string, float> differential_diagnosis;
    std::string severity;
};

// 风险评估结果
struct RiskAssessment {
    float risk_score;
    std::string risk_level;  // low, medium, high
    std::map<std::string, float> risk_factors;
    std::vector<std::string> recommendations;
};

// 预后评估结果
struct PrognosisResult {
    float survival_probability;
    std::map<int, float> survival_curve;  // time -> probability
    float recurrence_risk;
    std::map<std::string, float> prognostic_factors;
};

// 疾病分类器
class DiseaseClassifier {
public:
    DiseaseClassifier();
    ~DiseaseClassifier();

    // 加载模型
    void load_model(const std::string& model_path);

    // 疾病分类
    DiagnosisResult classify(const MedicalImage& image);
    DiagnosisResult classify_with_clinical_data(
        const MedicalImage& image,
        const std::map<std::string, float>& clinical_features
    );

    // 多类别分类
    std::map<std::string, float> classify_multi_disease(const MedicalImage& image);

    // 二分类（正常/异常）
    bool is_abnormal(const MedicalImage& image, float threshold = 0.5f);

    // 置信度校准
    float calibrate_confidence(float raw_confidence);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 风险预测器
class RiskPredictor {
public:
    RiskPredictor();
    ~RiskPredictor();

    // 加载模型
    void load_model(const std::string& model_path);

    // 疾病风险预测
    RiskAssessment predict_disease_risk(
        const std::map<std::string, float>& patient_features
    );

    // 心血管疾病风险
    RiskAssessment predict_cardiovascular_risk(
        const std::map<std::string, float>& features
    );

    // 癌症风险
    RiskAssessment predict_cancer_risk(
        const MedicalImage& image,
        const std::map<std::string, float>& clinical_features
    );

    // 糖尿病风险
    RiskAssessment predict_diabetes_risk(
        const std::map<std::string, float>& features
    );

    // 阿尔茨海默病风险
    RiskAssessment predict_alzheimer_risk(
        const MedicalImage& brain_mri,
        const std::map<std::string, float>& cognitive_scores
    );

    // 风险分层
    std::string stratify_risk(float risk_score);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 预后评估器
class PrognosisEstimator {
public:
    PrognosisEstimator();
    ~PrognosisEstimator();

    // 加载模型
    void load_model(const std::string& model_path);

    // 生存分析
    PrognosisResult estimate_survival(
        const std::map<std::string, float>& patient_features,
        int time_horizon
    );

    // 复发风险预测
    float predict_recurrence_risk(
        const MedicalImage& image,
        const std::map<std::string, float>& clinical_features
    );

    // 治疗响应预测
    float predict_treatment_response(
        const MedicalImage& baseline_image,
        const std::string& treatment_type,
        const std::map<std::string, float>& patient_features
    );

    // 疾病进展预测
    std::map<int, float> predict_disease_progression(
        const std::vector<MedicalImage>& longitudinal_images,
        const std::map<std::string, float>& clinical_features
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 辅助诊断系统
class ClinicalDecisionSupport {
public:
    ClinicalDecisionSupport();
    ~ClinicalDecisionSupport();

    // 加载模型
    void load_models(const std::string& model_dir);

    // 综合诊断
    DiagnosisResult comprehensive_diagnosis(
        const std::vector<MedicalImage>& images,
        const std::map<std::string, float>& clinical_features,
        const std::vector<std::string>& symptoms
    );

    // 鉴别诊断
    std::vector<DiagnosisResult> differential_diagnosis(
        const std::vector<MedicalImage>& images,
        const std::map<std::string, float>& clinical_features
    );

    // 诊断置信度评估
    float assess_diagnostic_confidence(const DiagnosisResult& diagnosis);

    // 推荐进一步检查
    std::vector<std::string> recommend_additional_tests(
        const DiagnosisResult& diagnosis,
        const std::map<std::string, float>& clinical_features
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 多模态融合诊断
class MultimodalDiagnostics {
public:
    MultimodalDiagnostics();
    ~MultimodalDiagnostics();

    // 加载模型
    void load_model(const std::string& model_path);

    // 融合多模态影像
    DiagnosisResult fuse_imaging_modalities(
        const std::map<std::string, MedicalImage>& modality_images
    );

    // 影像与临床数据融合
    DiagnosisResult fuse_imaging_clinical(
        const MedicalImage& image,
        const std::map<std::string, float>& clinical_features,
        const std::vector<std::string>& lab_results
    );

    // 影像与基因组数据融合
    DiagnosisResult fuse_imaging_genomics(
        const MedicalImage& image,
        const std::map<std::string, float>& genomic_features
    );

    // 时序数据融合
    DiagnosisResult fuse_longitudinal_data(
        const std::vector<MedicalImage>& time_series_images,
        const std::map<int, std::map<std::string, float>>& time_series_clinical
    );

    // 注意力权重可视化
    std::map<std::string, float> get_modality_attention_weights();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 癌症检测专用
class CancerDetector {
public:
    CancerDetector();
    ~CancerDetector();

    // 加载模型
    void load_model(const std::string& model_path);

    // 肺癌检测
    DiagnosisResult detect_lung_cancer(const MedicalImage& ct_image);

    // 乳腺癌检测
    DiagnosisResult detect_breast_cancer(const MedicalImage& mammogram);

    // 前列腺癌检测
    DiagnosisResult detect_prostate_cancer(const MedicalImage& mri_image);

    // 结直肠癌检测
    DiagnosisResult detect_colorectal_cancer(const MedicalImage& ct_image);

    // 皮肤癌检测
    DiagnosisResult detect_skin_cancer(const MedicalImage& dermoscopy_image);

    // 肿瘤分期
    std::string stage_cancer(
        const MedicalImage& image,
        const std::vector<LesionDetection>& lesions
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 心血管疾病诊断
class CardiovascularDiagnostics {
public:
    CardiovascularDiagnostics();
    ~CardiovascularDiagnostics();

    // 加载模型
    void load_model(const std::string& model_path);

    // 冠心病检测
    DiagnosisResult detect_coronary_artery_disease(const MedicalImage& ct_angiography);

    // 心肌梗死检测
    DiagnosisResult detect_myocardial_infarction(const MedicalImage& cardiac_mri);

    // 心力衰竭评估
    DiagnosisResult assess_heart_failure(
        const MedicalImage& echocardiogram,
        const std::map<std::string, float>& clinical_features
    );

    // 心律失常检测
    DiagnosisResult detect_arrhythmia(const std::vector<float>& ecg_signal);

    // 心脏功能评估
    std::map<std::string, float> assess_cardiac_function(const MedicalImage& cardiac_mri);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 神经系统疾病诊断
class NeurologicalDiagnostics {
public:
    NeurologicalDiagnostics();
    ~NeurologicalDiagnostics();

    // 加载模型
    void load_model(const std::string& model_path);

    // 阿尔茨海默病检测
    DiagnosisResult detect_alzheimer(const MedicalImage& brain_mri);

    // 帕金森病检测
    DiagnosisResult detect_parkinson(
        const MedicalImage& brain_mri,
        const std::map<std::string, float>& motor_scores
    );

    // 脑卒中检测
    DiagnosisResult detect_stroke(const MedicalImage& brain_ct);

    // 多发性硬化检测
    DiagnosisResult detect_multiple_sclerosis(const MedicalImage& brain_mri);

    // 脑肿瘤检测与分类
    DiagnosisResult detect_brain_tumor(const MedicalImage& brain_mri);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace medical
} // namespace hala
