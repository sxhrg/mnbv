#pragma once

#include "medical_imaging.hpp"
#include "disease_diagnosis.hpp"
#include "genomics.hpp"
#include <vector>
#include <memory>
#include <string>
#include <map>

namespace hala {
namespace medical {

// 患者数据
struct PatientData {
    std::string patient_id;
    int age;
    std::string gender;
    std::map<std::string, float> vital_signs;
    std::map<std::string, float> lab_results;
    std::vector<std::string> medical_history;
    std::vector<std::string> medications;
    std::vector<std::string> allergies;
};

// 治疗方案
struct TreatmentPlan {
    std::string treatment_type;
    std::vector<std::string> medications;
    std::map<std::string, float> dosages;
    std::string schedule;
    float expected_efficacy;
    std::vector<std::string> side_effects;
    std::map<std::string, float> contraindications;
};

// 临床路径
struct ClinicalPathway {
    std::string pathway_name;
    std::vector<std::string> steps;
    std::map<std::string, int> timeline;
    std::vector<std::string> decision_points;
    std::map<std::string, float> expected_outcomes;
};

// 治疗方案推荐系统
class TreatmentRecommender {
public:
    TreatmentRecommender();
    ~TreatmentRecommender();

    // 加载模型
    void load_model(const std::string& model_path);

    // 推荐治疗方案
    std::vector<TreatmentPlan> recommend_treatment(
        const DiagnosisResult& diagnosis,
        const PatientData& patient
    );

    // 个性化治疗方案
    TreatmentPlan personalized_treatment(
        const DiagnosisResult& diagnosis,
        const PatientData& patient,
        const std::map<std::string, float>& genomic_features
    );

    // 治疗方案比较
    std::map<std::string, float> compare_treatments(
        const std::vector<TreatmentPlan>& plans,
        const PatientData& patient
    );

    // 治疗效果预测
    float predict_treatment_efficacy(
        const TreatmentPlan& plan,
        const PatientData& patient
    );

    // 副作用风险评估
    std::map<std::string, float> assess_side_effect_risks(
        const TreatmentPlan& plan,
        const PatientData& patient
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 药物剂量优化器
class DosageOptimizer {
public:
    DosageOptimizer();
    ~DosageOptimizer();

    // 加载模型
    void load_model(const std::string& model_path);

    // 优化药物剂量
    struct OptimalDosage {
        std::string medication;
        float dosage;
        std::string unit;
        std::string frequency;
        float confidence;
    };

    OptimalDosage optimize_dosage(
        const std::string& medication,
        const PatientData& patient
    );

    // 基于药代动力学的剂量优化
    OptimalDosage pk_based_dosage(
        const std::string& medication,
        const PatientData& patient,
        const std::map<std::string, float>& pk_parameters
    );

    // 基于基因型的剂量调整
    OptimalDosage genotype_guided_dosage(
        const std::string& medication,
        const PatientData& patient,
        const std::map<std::string, std::string>& genotypes
    );

    // 药物相互作用检查
    std::vector<std::string> check_drug_interactions(
        const std::vector<std::string>& medications
    );

    // 肾功能调整
    float adjust_for_renal_function(
        float base_dosage,
        float creatinine_clearance
    );

    // 肝功能调整
    float adjust_for_hepatic_function(
        float base_dosage,
        const std::map<std::string, float>& liver_function_tests
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 患者分层系统
class PatientStratification {
public:
    PatientStratification();
    ~PatientStratification();

    // 加载模型
    void load_model(const std::string& model_path);

    // 患者分层
    struct StratificationResult {
        std::string stratum;
        float confidence;
        std::map<std::string, float> features;
        std::vector<std::string> characteristics;
    };

    StratificationResult stratify_patient(
        const PatientData& patient,
        const DiagnosisResult& diagnosis
    );

    // 风险分层
    std::string risk_stratification(
        const PatientData& patient,
        const std::string& disease
    );

    // 治疗响应分层
    std::string treatment_response_stratification(
        const PatientData& patient,
        const TreatmentPlan& treatment
    );

    // 预后分层
    std::string prognostic_stratification(
        const PatientData& patient,
        const DiagnosisResult& diagnosis
    );

    // 相似患者匹配
    std::vector<std::string> find_similar_patients(
        const PatientData& patient,
        int top_k = 10
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 临床路径优化器
class ClinicalPathwayOptimizer {
public:
    ClinicalPathwayOptimizer();
    ~ClinicalPathwayOptimizer();

    // 加载模型
    void load_model(const std::string& model_path);

    // 生成临床路径
    ClinicalPathway generate_pathway(
        const DiagnosisResult& diagnosis,
        const PatientData& patient
    );

    // 优化临床路径
    ClinicalPathway optimize_pathway(
        const ClinicalPathway& pathway,
        const PatientData& patient
    );

    // 路径偏离检测
    std::vector<std::string> detect_pathway_deviations(
        const ClinicalPathway& expected_pathway,
        const std::vector<std::string>& actual_steps
    );

    // 路径效果评估
    std::map<std::string, float> evaluate_pathway_outcomes(
        const ClinicalPathway& pathway,
        const std::vector<PatientData>& patients
    );

    // 路径成本分析
    float estimate_pathway_cost(const ClinicalPathway& pathway);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 电子病历分析器
class EHRAnalyzer {
public:
    EHRAnalyzer();
    ~EHRAnalyzer();

    // 加载模型
    void load_model(const std::string& model_path);

    // 病历信息提取
    struct ExtractedInfo {
        std::vector<std::string> diagnoses;
        std::vector<std::string> medications;
        std::vector<std::string> procedures;
        std::map<std::string, float> lab_values;
        std::vector<std::string> symptoms;
    };

    ExtractedInfo extract_information(const std::string& clinical_note);

    // 命名实体识别
    std::map<std::string, std::vector<std::string>> named_entity_recognition(
        const std::string& text
    );

    // 关系抽取
    std::vector<std::pair<std::string, std::string>> extract_relations(
        const std::string& text
    );

    // 病历摘要生成
    std::string generate_summary(const std::vector<std::string>& clinical_notes);

    // 病历质量评估
    float assess_documentation_quality(const std::string& clinical_note);

    // 编码建议（ICD-10）
    std::vector<std::string> suggest_icd_codes(const std::string& clinical_note);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 临床试验匹配
class ClinicalTrialMatcher {
public:
    ClinicalTrialMatcher();
    ~ClinicalTrialMatcher();

    // 加载试验数据库
    void load_trial_database(const std::string& database_path);

    // 匹配临床试验
    struct TrialMatch {
        std::string trial_id;
        std::string title;
        float match_score;
        std::vector<std::string> matched_criteria;
        std::vector<std::string> unmatched_criteria;
    };

    std::vector<TrialMatch> match_trials(
        const PatientData& patient,
        const DiagnosisResult& diagnosis
    );

    // 入组标准检查
    bool check_eligibility(
        const std::string& trial_id,
        const PatientData& patient
    );

    // 排除标准检查
    std::vector<std::string> check_exclusion_criteria(
        const std::string& trial_id,
        const PatientData& patient
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 医疗资源优化
class HealthcareResourceOptimizer {
public:
    HealthcareResourceOptimizer();
    ~HealthcareResourceOptimizer();

    // 床位分配优化
    std::map<std::string, std::string> optimize_bed_allocation(
        const std::vector<PatientData>& patients,
        const std::map<std::string, int>& available_beds
    );

    // 手术室调度
    std::vector<std::pair<std::string, int>> schedule_surgeries(
        const std::vector<std::string>& surgeries,
        const std::map<int, bool>& room_availability
    );

    // 医护人员排班
    std::map<std::string, std::vector<int>> optimize_staff_scheduling(
        const std::vector<std::string>& staff,
        const std::vector<int>& demand_forecast
    );

    // 急诊分诊优化
    std::vector<int> optimize_triage(
        const std::vector<PatientData>& emergency_patients
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 远程医疗支持
class TelemedicineSupport {
public:
    TelemedicineSupport();
    ~TelemedicineSupport();

    // 加载模型
    void load_model(const std::string& model_path);

    // 症状评估
    struct SymptomAssessment {
        std::vector<std::string> possible_conditions;
        std::string urgency_level;
        std::vector<std::string> recommendations;
        bool requires_immediate_care;
    };

    SymptomAssessment assess_symptoms(
        const std::vector<std::string>& symptoms,
        const PatientData& patient
    );

    // 远程监测数据分析
    std::vector<std::string> analyze_remote_monitoring_data(
        const std::map<int, std::map<std::string, float>>& time_series_data
    );

    // 预警生成
    struct Alert {
        std::string alert_type;
        std::string severity;
        std::string message;
        std::vector<std::string> recommended_actions;
    };

    std::vector<Alert> generate_alerts(
        const PatientData& patient,
        const std::map<std::string, float>& current_vitals
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 医疗知识图谱
class MedicalKnowledgeGraph {
public:
    MedicalKnowledgeGraph();
    ~MedicalKnowledgeGraph();

    // 加载知识图谱
    void load_knowledge_graph(const std::string& graph_path);

    // 疾病-症状关联
    std::vector<std::string> get_disease_symptoms(const std::string& disease);

    // 疾病-治疗关联
    std::vector<std::string> get_disease_treatments(const std::string& disease);

    // 药物-靶点关联
    std::vector<std::string> get_drug_targets(const std::string& drug);

    // 基因-疾病关联
    std::vector<std::string> get_gene_disease_associations(const std::string& gene);

    // 知识推理
    std::vector<std::string> reasoning_query(
        const std::string& query_type,
        const std::map<std::string, std::string>& parameters
    );

    // 路径查询
    std::vector<std::vector<std::string>> find_paths(
        const std::string& start_entity,
        const std::string& end_entity,
        int max_length = 5
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace medical
} // namespace hala
