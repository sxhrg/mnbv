#pragma once

#include "medical_imaging.hpp"
#include "disease_diagnosis.hpp"
#include "genomics.hpp"
#include "clinical_decision_support.hpp"

namespace hala {
namespace medical {

// 医疗AI应用集成
class MedicalAIApplication {
public:
    MedicalAIApplication();
    ~MedicalAIApplication();

    // 初始化
    void initialize(const std::string& config_path);

    // 癌症检测应用
    struct CancerScreeningResult {
        DiagnosisResult diagnosis;
        std::vector<LesionDetection> lesions;
        RiskAssessment risk;
        TreatmentPlan recommended_treatment;
    };

    CancerScreeningResult screen_for_cancer(
        const MedicalImage& image,
        const PatientData& patient,
        const std::string& cancer_type
    );

    // 心血管疾病诊断应用
    struct CardiovascularAssessment {
        DiagnosisResult diagnosis;
        RiskAssessment cardiovascular_risk;
        std::map<std::string, float> cardiac_function;
        TreatmentPlan treatment_plan;
    };

    CardiovascularAssessment assess_cardiovascular_health(
        const MedicalImage& cardiac_image,
        const PatientData& patient,
        const std::vector<float>& ecg_signal
    );

    // 神经系统疾病诊断应用
    struct NeurologicalAssessment {
        DiagnosisResult diagnosis;
        PrognosisResult prognosis;
        std::map<std::string, float> brain_metrics;
        TreatmentPlan treatment_plan;
    };

    NeurologicalAssessment assess_neurological_condition(
        const MedicalImage& brain_image,
        const PatientData& patient,
        const std::map<std::string, float>& cognitive_scores
    );

    // 传染病监测应用
    struct InfectiousDiseaseReport {
        DiagnosisResult diagnosis;
        float transmission_risk;
        std::vector<std::string> contact_tracing;
        TreatmentPlan treatment_plan;
    };

    InfectiousDiseaseReport monitor_infectious_disease(
        const MedicalImage& chest_image,
        const PatientData& patient,
        const std::map<std::string, float>& lab_results
    );

    // 个性化医疗应用
    struct PersonalizedMedicineReport {
        DiagnosisResult diagnosis;
        std::map<std::string, float> genomic_risk_factors;
        TreatmentPlan personalized_treatment;
        std::vector<std::string> drug_recommendations;
        PrognosisResult prognosis;
    };

    PersonalizedMedicineReport generate_personalized_medicine_plan(
        const MedicalImage& image,
        const PatientData& patient,
        const std::map<std::string, float>& genomic_features,
        const GeneExpression& gene_expression
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 医疗数据管道
class MedicalDataPipeline {
public:
    MedicalDataPipeline();
    ~MedicalDataPipeline();

    // DICOM数据加载
    MedicalImage load_dicom(const std::string& dicom_path);
    std::vector<MedicalImage> load_dicom_series(const std::string& series_path);

    // NIfTI数据加载
    MedicalImage load_nifti(const std::string& nifti_path);

    // 基因组数据加载
    std::vector<DNASequence> load_fastq(const std::string& fastq_path);
    std::vector<GeneticVariant> load_vcf(const std::string& vcf_path);
    GeneExpression load_gene_expression(const std::string& expression_path);

    // 数据预处理
    MedicalImage preprocess_image(const MedicalImage& image);
    std::vector<DNASequence> preprocess_sequences(const std::vector<DNASequence>& sequences);

    // 数据增强
    std::vector<MedicalImage> augment_images(const MedicalImage& image, int num_augmentations);

    // 数据导出
    void save_dicom(const MedicalImage& image, const std::string& output_path);
    void save_results(const DiagnosisResult& result, const std::string& output_path);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 医疗AI模型管理
class MedicalModelManager {
public:
    MedicalModelManager();
    ~MedicalModelManager();

    // 模型加载
    void load_imaging_models(const std::string& model_dir);
    void load_genomics_models(const std::string& model_dir);
    void load_clinical_models(const std::string& model_dir);

    // 模型推理
    DiagnosisResult run_diagnosis_model(const MedicalImage& image);
    std::vector<LesionDetection> run_detection_model(const MedicalImage& image);
    SegmentationMask run_segmentation_model(const MedicalImage& image);

    // 模型评估
    struct ModelMetrics {
        float accuracy;
        float sensitivity;
        float specificity;
        float auc;
        float f1_score;
    };

    ModelMetrics evaluate_model(
        const std::vector<MedicalImage>& test_images,
        const std::vector<std::string>& ground_truth
    );

    // 模型更新
    void update_model(const std::string& model_name, const std::string& new_model_path);

    // 模型版本管理
    std::string get_model_version(const std::string& model_name);
    std::vector<std::string> list_available_models();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 医疗AI性能监控
class MedicalAIMonitor {
public:
    MedicalAIMonitor();
    ~MedicalAIMonitor();

    // 性能指标
    struct PerformanceMetrics {
        float inference_time_ms;
        float memory_usage_mb;
        float throughput_images_per_sec;
        int total_predictions;
        int successful_predictions;
    };

    PerformanceMetrics get_performance_metrics();

    // 质量监控
    struct QualityMetrics {
        float prediction_confidence_avg;
        float prediction_confidence_std;
        int low_confidence_predictions;
        std::map<std::string, int> prediction_distribution;
    };

    QualityMetrics get_quality_metrics();

    // 记录预测
    void log_prediction(
        const std::string& model_name,
        const DiagnosisResult& result,
        float inference_time
    );

    // 异常检测
    std::vector<std::string> detect_anomalies();

    // 生成报告
    std::string generate_monitoring_report();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 医疗AI安全与隐私
class MedicalAISecurity {
public:
    MedicalAISecurity();
    ~MedicalAISecurity();

    // 数据脱敏
    PatientData anonymize_patient_data(const PatientData& patient);
    MedicalImage anonymize_image(const MedicalImage& image);

    // 差分隐私
    GeneExpression add_differential_privacy(
        const GeneExpression& expression,
        float epsilon
    );

    // 联邦学习支持
    std::vector<float> compute_local_gradients(
        const std::vector<MedicalImage>& local_data
    );

    std::vector<float> aggregate_gradients(
        const std::vector<std::vector<float>>& client_gradients
    );

    // 访问控制
    bool check_access_permission(
        const std::string& user_id,
        const std::string& resource_id
    );

    // 审计日志
    void log_access(
        const std::string& user_id,
        const std::string& action,
        const std::string& resource_id
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 医疗AI可解释性
class MedicalAIExplainability {
public:
    MedicalAIExplainability();
    ~MedicalAIExplainability();

    // 显著性图
    MedicalImage generate_saliency_map(
        const MedicalImage& image,
        const DiagnosisResult& diagnosis
    );

    // Grad-CAM
    MedicalImage generate_grad_cam(
        const MedicalImage& image,
        const std::string& target_class
    );

    // 特征重要性
    std::map<std::string, float> compute_feature_importance(
        const std::map<std::string, float>& features,
        const DiagnosisResult& diagnosis
    );

    // SHAP值
    std::map<std::string, float> compute_shap_values(
        const std::map<std::string, float>& features
    );

    // 生成解释文本
    std::string generate_explanation(
        const DiagnosisResult& diagnosis,
        const std::map<std::string, float>& feature_importance
    );

    // 反事实解释
    std::map<std::string, float> generate_counterfactual(
        const std::map<std::string, float>& original_features,
        const std::string& desired_outcome
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace medical
} // namespace hala
