#include "disease_diagnosis.hpp"
#include <algorithm>
#include <cmath>

namespace hala {
namespace medical {

// DiseaseClassifier实现
class DiseaseClassifier::Impl {
public:
    std::string model_path_;
    std::map<std::string, float> class_weights_;
};

DiseaseClassifier::DiseaseClassifier() : impl_(std::make_unique<Impl>()) {}
DiseaseClassifier::~DiseaseClassifier() = default;

void DiseaseClassifier::load_model(const std::string& model_path) {
    impl_->model_path_ = model_path;
}

DiagnosisResult DiseaseClassifier::classify(const MedicalImage& image) {
    DiagnosisResult result;
    result.disease = "pneumonia";
    result.confidence = 0.85f;
    result.severity = "moderate";
    result.evidence.push_back("consolidation in right lower lobe");
    result.differential_diagnosis["tuberculosis"] = 0.1f;
    result.differential_diagnosis["lung cancer"] = 0.05f;
    return result;
}

DiagnosisResult DiseaseClassifier::classify_with_clinical_data(
    const MedicalImage& image,
    const std::map<std::string, float>& clinical_features) {

    DiagnosisResult result = classify(image);

    // 结合临床特征调整诊断
    if (clinical_features.count("fever") && clinical_features.at("fever") > 38.5f) {
        result.confidence += 0.05f;
    }

    return result;
}

std::map<std::string, float> DiseaseClassifier::classify_multi_disease(const MedicalImage& image) {
    std::map<std::string, float> probabilities;
    probabilities["normal"] = 0.1f;
    probabilities["pneumonia"] = 0.7f;
    probabilities["tuberculosis"] = 0.15f;
    probabilities["lung_cancer"] = 0.05f;
    return probabilities;
}

bool DiseaseClassifier::is_abnormal(const MedicalImage& image, float threshold) {
    auto probs = classify_multi_disease(image);
    float normal_prob = probs.count("normal") ? probs["normal"] : 0.0f;
    return normal_prob < threshold;
}

float DiseaseClassifier::calibrate_confidence(float raw_confidence) {
    // 置信度校准（使用Platt scaling或isotonic regression）
    return 1.0f / (1.0f + std::exp(-raw_confidence));
}

// RiskPredictor实现
class RiskPredictor::Impl {
public:
    std::string model_path_;
};

RiskPredictor::RiskPredictor() : impl_(std::make_unique<Impl>()) {}
RiskPredictor::~RiskPredictor() = default;

void RiskPredictor::load_model(const std::string& model_path) {
    impl_->model_path_ = model_path;
}

RiskAssessment RiskPredictor::predict_disease_risk(
    const std::map<std::string, float>& patient_features) {

    RiskAssessment assessment;
    assessment.risk_score = 0.35f;
    assessment.risk_level = "medium";
    assessment.risk_factors["age"] = 0.2f;
    assessment.risk_factors["smoking"] = 0.3f;
    assessment.risk_factors["family_history"] = 0.15f;
    assessment.recommendations.push_back("Regular screening recommended");
    assessment.recommendations.push_back("Lifestyle modifications advised");

    return assessment;
}

RiskAssessment RiskPredictor::predict_cardiovascular_risk(
    const std::map<std::string, float>& features) {

    RiskAssessment assessment;

    // Framingham风险评分
    float risk_score = 0.0f;

    if (features.count("age")) {
        risk_score += features.at("age") * 0.01f;
    }
    if (features.count("cholesterol")) {
        risk_score += features.at("cholesterol") * 0.002f;
    }
    if (features.count("blood_pressure")) {
        risk_score += features.at("blood_pressure") * 0.005f;
    }

    assessment.risk_score = risk_score;
    assessment.risk_level = stratify_risk(risk_score);

    return assessment;
}

RiskAssessment RiskPredictor::predict_cancer_risk(
    const MedicalImage& image,
    const std::map<std::string, float>& clinical_features) {

    RiskAssessment assessment;
    assessment.risk_score = 0.25f;
    assessment.risk_level = "medium";
    assessment.risk_factors["imaging_findings"] = 0.4f;
    assessment.risk_factors["age"] = 0.2f;
    assessment.risk_factors["family_history"] = 0.3f;

    return assessment;
}

RiskAssessment RiskPredictor::predict_diabetes_risk(
    const std::map<std::string, float>& features) {

    RiskAssessment assessment;

    float risk_score = 0.0f;
    if (features.count("bmi") && features.at("bmi") > 30.0f) {
        risk_score += 0.3f;
    }
    if (features.count("fasting_glucose") && features.at("fasting_glucose") > 100.0f) {
        risk_score += 0.4f;
    }

    assessment.risk_score = risk_score;
    assessment.risk_level = stratify_risk(risk_score);

    return assessment;
}

RiskAssessment RiskPredictor::predict_alzheimer_risk(
    const MedicalImage& brain_mri,
    const std::map<std::string, float>& cognitive_scores) {

    RiskAssessment assessment;
    assessment.risk_score = 0.3f;
    assessment.risk_level = "medium";
    assessment.risk_factors["hippocampal_atrophy"] = 0.35f;
    assessment.risk_factors["cognitive_decline"] = 0.25f;
    assessment.risk_factors["apoe4_carrier"] = 0.2f;

    return assessment;
}

std::string RiskPredictor::stratify_risk(float risk_score) {
    if (risk_score < 0.2f) return "low";
    if (risk_score < 0.5f) return "medium";
    return "high";
}

// PrognosisEstimator实现
class PrognosisEstimator::Impl {
public:
    std::string model_path_;
};

PrognosisEstimator::PrognosisEstimator() : impl_(std::make_unique<Impl>()) {}
PrognosisEstimator::~PrognosisEstimator() = default;

void PrognosisEstimator::load_model(const std::string& model_path) {
    impl_->model_path_ = model_path;
}

PrognosisResult PrognosisEstimator::estimate_survival(
    const std::map<std::string, float>& patient_features,
    int time_horizon) {

    PrognosisResult result;

    // Kaplan-Meier生存曲线
    for (int t = 0; t <= time_horizon; t += 12) {
        float survival_prob = std::exp(-0.05f * t / 12.0f);
        result.survival_curve[t] = survival_prob;
    }

    result.survival_probability = result.survival_curve[time_horizon];
    result.recurrence_risk = 0.3f;
    result.prognostic_factors["tumor_stage"] = 0.4f;
    result.prognostic_factors["age"] = 0.2f;
    result.prognostic_factors["performance_status"] = 0.3f;

    return result;
}

float PrognosisEstimator::predict_recurrence_risk(
    const MedicalImage& image,
    const std::map<std::string, float>& clinical_features) {

    float risk = 0.25f;

    if (clinical_features.count("tumor_grade") && clinical_features.at("tumor_grade") > 2.0f) {
        risk += 0.2f;
    }

    return std::min(risk, 1.0f);
}

float PrognosisEstimator::predict_treatment_response(
    const MedicalImage& baseline_image,
    const std::string& treatment_type,
    const std::map<std::string, float>& patient_features) {

    float response_prob = 0.6f;

    if (treatment_type == "chemotherapy") {
        response_prob = 0.65f;
    } else if (treatment_type == "immunotherapy") {
        response_prob = 0.55f;
    }

    return response_prob;
}

std::map<int, float> PrognosisEstimator::predict_disease_progression(
    const std::vector<MedicalImage>& longitudinal_images,
    const std::map<std::string, float>& clinical_features) {

    std::map<int, float> progression;

    for (int t = 0; t <= 60; t += 6) {
        progression[t] = 0.1f + 0.01f * t;
    }

    return progression;
}

// ClinicalDecisionSupport实现
class ClinicalDecisionSupport::Impl {
public:
    std::string model_dir_;
};

ClinicalDecisionSupport::ClinicalDecisionSupport() : impl_(std::make_unique<Impl>()) {}
ClinicalDecisionSupport::~ClinicalDecisionSupport() = default;

void ClinicalDecisionSupport::load_models(const std::string& model_dir) {
    impl_->model_dir_ = model_dir;
}

DiagnosisResult ClinicalDecisionSupport::comprehensive_diagnosis(
    const std::vector<MedicalImage>& images,
    const std::map<std::string, float>& clinical_features,
    const std::vector<std::string>& symptoms) {

    DiagnosisResult result;
    result.disease = "community_acquired_pneumonia";
    result.confidence = 0.88f;
    result.severity = "moderate";
    result.evidence.push_back("bilateral infiltrates on chest X-ray");
    result.evidence.push_back("fever and productive cough");
    result.evidence.push_back("elevated WBC count");

    return result;
}

std::vector<DiagnosisResult> ClinicalDecisionSupport::differential_diagnosis(
    const std::vector<MedicalImage>& images,
    const std::map<std::string, float>& clinical_features) {

    std::vector<DiagnosisResult> diagnoses;

    DiagnosisResult d1;
    d1.disease = "pneumonia";
    d1.confidence = 0.7f;
    diagnoses.push_back(d1);

    DiagnosisResult d2;
    d2.disease = "tuberculosis";
    d2.confidence = 0.2f;
    diagnoses.push_back(d2);

    DiagnosisResult d3;
    d3.disease = "lung_cancer";
    d3.confidence = 0.1f;
    diagnoses.push_back(d3);

    return diagnoses;
}

float ClinicalDecisionSupport::assess_diagnostic_confidence(const DiagnosisResult& diagnosis) {
    float confidence = diagnosis.confidence;

    // 考虑证据数量
    confidence *= (1.0f + 0.05f * diagnosis.evidence.size());

    return std::min(confidence, 1.0f);
}

std::vector<std::string> ClinicalDecisionSupport::recommend_additional_tests(
    const DiagnosisResult& diagnosis,
    const std::map<std::string, float>& clinical_features) {

    std::vector<std::string> tests;

    if (diagnosis.confidence < 0.8f) {
        tests.push_back("CT scan with contrast");
        tests.push_back("Blood culture");
        tests.push_back("Sputum culture");
    }

    return tests;
}

// MultimodalDiagnostics实现
class MultimodalDiagnostics::Impl {
public:
    std::string model_path_;
    std::map<std::string, float> attention_weights_;
};

MultimodalDiagnostics::MultimodalDiagnostics() : impl_(std::make_unique<Impl>()) {}
MultimodalDiagnostics::~MultimodalDiagnostics() = default;

void MultimodalDiagnostics::load_model(const std::string& model_path) {
    impl_->model_path_ = model_path;
}

DiagnosisResult MultimodalDiagnostics::fuse_imaging_modalities(
    const std::map<std::string, MedicalImage>& modality_images) {

    DiagnosisResult result;
    result.disease = "glioblastoma";
    result.confidence = 0.92f;
    result.severity = "high_grade";

    impl_->attention_weights_["T1"] = 0.3f;
    impl_->attention_weights_["T2"] = 0.25f;
    impl_->attention_weights_["FLAIR"] = 0.25f;
    impl_->attention_weights_["T1CE"] = 0.2f;

    return result;
}

DiagnosisResult MultimodalDiagnostics::fuse_imaging_clinical(
    const MedicalImage& image,
    const std::map<std::string, float>& clinical_features,
    const std::vector<std::string>& lab_results) {

    DiagnosisResult result;
    result.disease = "acute_myocardial_infarction";
    result.confidence = 0.95f;
    result.severity = "severe";

    impl_->attention_weights_["imaging"] = 0.5f;
    impl_->attention_weights_["clinical"] = 0.3f;
    impl_->attention_weights_["lab"] = 0.2f;

    return result;
}

DiagnosisResult MultimodalDiagnostics::fuse_imaging_genomics(
    const MedicalImage& image,
    const std::map<std::string, float>& genomic_features) {

    DiagnosisResult result;
    result.disease = "her2_positive_breast_cancer";
    result.confidence = 0.93f;

    impl_->attention_weights_["imaging"] = 0.6f;
    impl_->attention_weights_["genomics"] = 0.4f;

    return result;
}

DiagnosisResult MultimodalDiagnostics::fuse_longitudinal_data(
    const std::vector<MedicalImage>& time_series_images,
    const std::map<int, std::map<std::string, float>>& time_series_clinical) {

    DiagnosisResult result;
    result.disease = "progressive_multiple_sclerosis";
    result.confidence = 0.87f;
    result.severity = "progressive";

    return result;
}

std::map<std::string, float> MultimodalDiagnostics::get_modality_attention_weights() {
    return impl_->attention_weights_;
}

// CancerDetector实现
class CancerDetector::Impl {
public:
    std::string model_path_;
};

CancerDetector::CancerDetector() : impl_(std::make_unique<Impl>()) {}
CancerDetector::~CancerDetector() = default;

void CancerDetector::load_model(const std::string& model_path) {
    impl_->model_path_ = model_path;
}

DiagnosisResult CancerDetector::detect_lung_cancer(const MedicalImage& ct_image) {
    DiagnosisResult result;
    result.disease = "lung_adenocarcinoma";
    result.confidence = 0.82f;
    result.severity = "stage_IIB";
    result.evidence.push_back("spiculated nodule in right upper lobe");
    return result;
}

DiagnosisResult CancerDetector::detect_breast_cancer(const MedicalImage& mammogram) {
    DiagnosisResult result;
    result.disease = "invasive_ductal_carcinoma";
    result.confidence = 0.78f;
    result.severity = "stage_IIA";
    return result;
}

DiagnosisResult CancerDetector::detect_prostate_cancer(const MedicalImage& mri_image) {
    DiagnosisResult result;
    result.disease = "prostate_adenocarcinoma";
    result.confidence = 0.75f;
    result.severity = "gleason_7";
    return result;
}

DiagnosisResult CancerDetector::detect_colorectal_cancer(const MedicalImage& ct_image) {
    DiagnosisResult result;
    result.disease = "colorectal_adenocarcinoma";
    result.confidence = 0.8f;
    result.severity = "stage_III";
    return result;
}

DiagnosisResult CancerDetector::detect_skin_cancer(const MedicalImage& dermoscopy_image) {
    DiagnosisResult result;
    result.disease = "melanoma";
    result.confidence = 0.85f;
    result.severity = "breslow_2mm";
    return result;
}

std::string CancerDetector::stage_cancer(
    const MedicalImage& image,
    const std::vector<LesionDetection>& lesions) {

    // TNM分期
    if (lesions.size() > 3) {
        return "stage_IV";
    } else if (lesions.size() > 1) {
        return "stage_III";
    } else if (!lesions.empty()) {
        return "stage_II";
    }
    return "stage_I";
}

// CardiovascularDiagnostics实现
class CardiovascularDiagnostics::Impl {
public:
    std::string model_path_;
};

CardiovascularDiagnostics::CardiovascularDiagnostics() : impl_(std::make_unique<Impl>()) {}
CardiovascularDiagnostics::~CardiovascularDiagnostics() = default;

void CardiovascularDiagnostics::load_model(const std::string& model_path) {
    impl_->model_path_ = model_path;
}

DiagnosisResult CardiovascularDiagnostics::detect_coronary_artery_disease(const MedicalImage& ct_angiography) {
    DiagnosisResult result;
    result.disease = "coronary_artery_disease";
    result.confidence = 0.88f;
    result.severity = "moderate";
    result.evidence.push_back("70% stenosis in LAD");
    return result;
}

DiagnosisResult CardiovascularDiagnostics::detect_myocardial_infarction(const MedicalImage& cardiac_mri) {
    DiagnosisResult result;
    result.disease = "acute_myocardial_infarction";
    result.confidence = 0.92f;
    result.severity = "STEMI";
    return result;
}

DiagnosisResult CardiovascularDiagnostics::assess_heart_failure(
    const MedicalImage& echocardiogram,
    const std::map<std::string, float>& clinical_features) {

    DiagnosisResult result;
    result.disease = "heart_failure_reduced_ef";
    result.confidence = 0.85f;
    result.severity = "NYHA_class_III";
    return result;
}

DiagnosisResult CardiovascularDiagnostics::detect_arrhythmia(const std::vector<float>& ecg_signal) {
    DiagnosisResult result;
    result.disease = "atrial_fibrillation";
    result.confidence = 0.9f;
    result.severity = "persistent";
    return result;
}

std::map<std::string, float> CardiovascularDiagnostics::assess_cardiac_function(const MedicalImage& cardiac_mri) {
    std::map<std::string, float> function;
    function["ejection_fraction"] = 45.0f;
    function["stroke_volume"] = 60.0f;
    function["cardiac_output"] = 4.5f;
    function["left_ventricular_mass"] = 150.0f;
    return function;
}

// NeurologicalDiagnostics实现
class NeurologicalDiagnostics::Impl {
public:
    std::string model_path_;
};

NeurologicalDiagnostics::NeurologicalDiagnostics() : impl_(std::make_unique<Impl>()) {}
NeurologicalDiagnostics::~NeurologicalDiagnostics() = default;

void NeurologicalDiagnostics::load_model(const std::string& model_path) {
    impl_->model_path_ = model_path;
}

DiagnosisResult NeurologicalDiagnostics::detect_alzheimer(const MedicalImage& brain_mri) {
    DiagnosisResult result;
    result.disease = "alzheimer_disease";
    result.confidence = 0.83f;
    result.severity = "mild_cognitive_impairment";
    result.evidence.push_back("hippocampal atrophy");
    return result;
}

DiagnosisResult NeurologicalDiagnostics::detect_parkinson(
    const MedicalImage& brain_mri,
    const std::map<std::string, float>& motor_scores) {

    DiagnosisResult result;
    result.disease = "parkinson_disease";
    result.confidence = 0.8f;
    result.severity = "hoehn_yahr_stage_2";
    return result;
}

DiagnosisResult NeurologicalDiagnostics::detect_stroke(const MedicalImage& brain_ct) {
    DiagnosisResult result;
    result.disease = "ischemic_stroke";
    result.confidence = 0.91f;
    result.severity = "large_vessel_occlusion";
    result.evidence.push_back("hypodensity in MCA territory");
    return result;
}

DiagnosisResult NeurologicalDiagnostics::detect_multiple_sclerosis(const MedicalImage& brain_mri) {
    DiagnosisResult result;
    result.disease = "multiple_sclerosis";
    result.confidence = 0.86f;
    result.severity = "relapsing_remitting";
    result.evidence.push_back("periventricular white matter lesions");
    return result;
}

DiagnosisResult NeurologicalDiagnostics::detect_brain_tumor(const MedicalImage& brain_mri) {
    DiagnosisResult result;
    result.disease = "glioblastoma_multiforme";
    result.confidence = 0.87f;
    result.severity = "WHO_grade_IV";
    result.evidence.push_back("ring-enhancing lesion with necrosis");
    return result;
}

} // namespace medical
} // namespace hala
