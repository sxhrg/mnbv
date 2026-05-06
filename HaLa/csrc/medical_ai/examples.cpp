// 医疗AI示例程序
#include "medical_ai/medical_applications.hpp"
#include <iostream>
#include <vector>

using namespace hala::medical;

// 示例1: 肺癌筛查
void example_lung_cancer_screening() {
    std::cout << "=== Lung Cancer Screening Example ===" << std::endl;

    // 初始化应用
    MedicalAIApplication app;
    app.initialize("config.json");

    // 患者数据
    PatientData patient;
    patient.patient_id = "P12345";
    patient.age = 65;
    patient.gender = "male";
    patient.medical_history = {"smoking_history", "copd"};

    // 加载CT影像
    MedicalDataPipeline pipeline;
    MedicalImage ct_image = pipeline.load_dicom("chest_ct.dcm");

    // 执行筛查
    auto result = app.screen_for_cancer(ct_image, patient, "lung");

    // 输出结果
    std::cout << "Diagnosis: " << result.diagnosis.disease << std::endl;
    std::cout << "Confidence: " << result.diagnosis.confidence << std::endl;
    std::cout << "Severity: " << result.diagnosis.severity << std::endl;
    std::cout << "Risk Level: " << result.risk.risk_level << std::endl;
    std::cout << "Number of lesions detected: " << result.lesions.size() << std::endl;

    if (!result.recommended_treatment.medications.empty()) {
        std::cout << "Recommended treatment: " << result.recommended_treatment.treatment_type << std::endl;
    }
}

// 示例2: 基因组分析
void example_genomic_analysis() {
    std::cout << "\n=== Genomic Analysis Example ===" << std::endl;

    // 序列比对
    SequenceAligner aligner;
    std::string seq1 = "ATCGATCGATCG";
    std::string seq2 = "ATCGTTCGATCG";

    auto alignment = aligner.local_alignment(seq1, seq2);
    std::cout << "Alignment score: " << alignment.score << std::endl;
    std::cout << "Aligned seq1: " << alignment.aligned_seq1 << std::endl;
    std::cout << "Aligned seq2: " << alignment.aligned_seq2 << std::endl;

    // 变异检测
    VariantCaller caller;
    caller.load_reference_genome("hg38.fa");

    std::vector<DNASequence> reads;
    DNASequence read;
    read.sequence = "ATCGATCGATCG";
    read.quality_scores = "IIIIIIIIIIII";
    reads.push_back(read);

    auto variants = caller.call_snps(reads);
    std::cout << "Number of variants detected: " << variants.size() << std::endl;

    // 基因表达分析
    GeneExpressionAnalyzer analyzer;
    GeneExpression condition1, condition2;
    condition1.gene_counts["GENE1"] = 100.0f;
    condition1.gene_counts["GENE2"] = 200.0f;
    condition2.gene_counts["GENE1"] = 150.0f;
    condition2.gene_counts["GENE2"] = 180.0f;

    auto de_genes = analyzer.differential_expression_analysis(condition1, condition2);
    std::cout << "Number of differentially expressed genes: " << de_genes.size() << std::endl;
}

// 示例3: 临床决策支持
void example_clinical_decision_support() {
    std::cout << "\n=== Clinical Decision Support Example ===" << std::endl;

    // 患者数据
    PatientData patient;
    patient.patient_id = "P67890";
    patient.age = 55;
    patient.gender = "female";
    patient.vital_signs["blood_pressure"] = 140.0f;
    patient.vital_signs["heart_rate"] = 80.0f;
    patient.lab_results["cholesterol"] = 220.0f;

    // 诊断结果
    DiagnosisResult diagnosis;
    diagnosis.disease = "hypertension";
    diagnosis.confidence = 0.9f;
    diagnosis.severity = "moderate";

    // 治疗方案推荐
    TreatmentRecommender recommender;
    recommender.load_model("treatment_model.pth");
    auto plans = recommender.recommend_treatment(diagnosis, patient);

    std::cout << "Number of treatment plans: " << plans.size() << std::endl;
    for (size_t i = 0; i < plans.size(); ++i) {
        std::cout << "Plan " << (i+1) << ": " << plans[i].treatment_type << std::endl;
        std::cout << "  Expected efficacy: " << plans[i].expected_efficacy << std::endl;
        std::cout << "  Medications: ";
        for (const auto& med : plans[i].medications) {
            std::cout << med << " ";
        }
        std::cout << std::endl;
    }

    // 药物剂量优化
    DosageOptimizer optimizer;
    auto optimal_dose = optimizer.optimize_dosage("lisinopril", patient);
    std::cout << "\nOptimal dosage for lisinopril:" << std::endl;
    std::cout << "  Dosage: " << optimal_dose.dosage << " " << optimal_dose.unit << std::endl;
    std::cout << "  Frequency: " << optimal_dose.frequency << std::endl;
    std::cout << "  Confidence: " << optimal_dose.confidence << std::endl;
}

// 示例4: 心血管疾病评估
void example_cardiovascular_assessment() {
    std::cout << "\n=== Cardiovascular Assessment Example ===" << std::endl;

    MedicalAIApplication app;
    app.initialize("config.json");

    // 患者数据
    PatientData patient;
    patient.patient_id = "P11111";
    patient.age = 60;
    patient.gender = "male";
    patient.vital_signs["blood_pressure"] = 150.0f;
    patient.lab_results["troponin"] = 0.5f;

    // 加载心脏影像
    MedicalDataPipeline pipeline;
    MedicalImage cardiac_mri = pipeline.load_dicom("cardiac_mri.dcm");

    // ECG信号
    std::vector<float> ecg_signal(1000, 0.0f);

    // 执行评估
    auto assessment = app.assess_cardiovascular_health(cardiac_mri, patient, ecg_signal);

    std::cout << "Diagnosis: " << assessment.diagnosis.disease << std::endl;
    std::cout << "Confidence: " << assessment.diagnosis.confidence << std::endl;
    std::cout << "Risk Level: " << assessment.cardiovascular_risk.risk_level << std::endl;

    std::cout << "\nCardiac Function Metrics:" << std::endl;
    for (const auto& metric : assessment.cardiac_function) {
        std::cout << "  " << metric.first << ": " << metric.second << std::endl;
    }
}

// 示例5: 个性化医疗
void example_personalized_medicine() {
    std::cout << "\n=== Personalized Medicine Example ===" << std::endl;

    MedicalAIApplication app;
    app.initialize("config.json");

    // 患者数据
    PatientData patient;
    patient.patient_id = "P22222";
    patient.age = 50;
    patient.gender = "female";

    // 影像数据
    MedicalDataPipeline pipeline;
    MedicalImage tumor_image = pipeline.load_dicom("tumor_mri.dcm");

    // 基因组特征
    std::map<std::string, float> genomic_features;
    genomic_features["BRCA1_mutation"] = 1.0f;
    genomic_features["HER2_amplification"] = 0.0f;
    genomic_features["ER_positive"] = 1.0f;

    // 基因表达数据
    GeneExpression gene_expression;
    gene_expression.gene_counts["GENE1"] = 100.0f;
    gene_expression.gene_counts["GENE2"] = 200.0f;

    // 生成个性化医疗方案
    auto report = app.generate_personalized_medicine_plan(
        tumor_image, patient, genomic_features, gene_expression);

    std::cout << "Diagnosis: " << report.diagnosis.disease << std::endl;
    std::cout << "Confidence: " << report.diagnosis.confidence << std::endl;

    std::cout << "\nGenomic Risk Factors:" << std::endl;
    for (const auto& factor : report.genomic_risk_factors) {
        std::cout << "  " << factor.first << ": " << factor.second << std::endl;
    }

    std::cout << "\nPersonalized Treatment:" << std::endl;
    std::cout << "  Type: " << report.personalized_treatment.treatment_type << std::endl;
    std::cout << "  Expected Efficacy: " << report.personalized_treatment.expected_efficacy << std::endl;

    std::cout << "\nDrug Recommendations:" << std::endl;
    for (const auto& drug : report.drug_recommendations) {
        std::cout << "  - " << drug << std::endl;
    }

    std::cout << "\nPrognosis:" << std::endl;
    std::cout << "  Survival Probability: " << report.prognosis.survival_probability << std::endl;
}

// 示例6: 医疗AI可解释性
void example_explainability() {
    std::cout << "\n=== Medical AI Explainability Example ===" << std::endl;

    MedicalAIExplainability explainer;

    // 诊断结果
    DiagnosisResult diagnosis;
    diagnosis.disease = "pneumonia";
    diagnosis.confidence = 0.88f;
    diagnosis.severity = "moderate";

    // 特征
    std::map<std::string, float> features;
    features["consolidation"] = 0.8f;
    features["fever"] = 0.9f;
    features["elevated_wbc"] = 0.7f;
    features["age"] = 0.6f;

    // 计算特征重要性
    auto importance = explainer.compute_feature_importance(features, diagnosis);

    std::cout << "Feature Importance:" << std::endl;
    for (const auto& pair : importance) {
        std::cout << "  " << pair.first << ": " << pair.second << std::endl;
    }

    // 生成解释
    auto explanation = explainer.generate_explanation(diagnosis, importance);
    std::cout << "\nExplanation:\n" << explanation << std::endl;

    // SHAP值
    auto shap_values = explainer.compute_shap_values(features);
    std::cout << "\nSHAP Values:" << std::endl;
    for (const auto& pair : shap_values) {
        std::cout << "  " << pair.first << ": " << pair.second << std::endl;
    }
}

// 示例7: 性能监控
void example_monitoring() {
    std::cout << "\n=== Medical AI Monitoring Example ===" << std::endl;

    MedicalAIMonitor monitor;

    // 模拟一些预测
    for (int i = 0; i < 10; ++i) {
        DiagnosisResult result;
        result.disease = "disease_" + std::to_string(i % 3);
        result.confidence = 0.7f + (i % 3) * 0.1f;

        monitor.log_prediction("model_1", result, 50.0f + i * 5.0f);
    }

    // 获取性能指标
    auto perf_metrics = monitor.get_performance_metrics();
    std::cout << "Performance Metrics:" << std::endl;
    std::cout << "  Total Predictions: " << perf_metrics.total_predictions << std::endl;
    std::cout << "  Successful Predictions: " << perf_metrics.successful_predictions << std::endl;
    std::cout << "  Average Inference Time: "
              << perf_metrics.inference_time_ms / perf_metrics.total_predictions << " ms" << std::endl;

    // 获取质量指标
    auto quality_metrics = monitor.get_quality_metrics();
    std::cout << "\nQuality Metrics:" << std::endl;
    std::cout << "  Low Confidence Predictions: " << quality_metrics.low_confidence_predictions << std::endl;

    // 检测异常
    auto anomalies = monitor.detect_anomalies();
    if (!anomalies.empty()) {
        std::cout << "\nAnomalies Detected:" << std::endl;
        for (const auto& anomaly : anomalies) {
            std::cout << "  - " << anomaly << std::endl;
        }
    }

    // 生成报告
    auto report = monitor.generate_monitoring_report();
    std::cout << "\n" << report << std::endl;
}

int main() {
    try {
        // 运行所有示例
        example_lung_cancer_screening();
        example_genomic_analysis();
        example_clinical_decision_support();
        example_cardiovascular_assessment();
        example_personalized_medicine();
        example_explainability();
        example_monitoring();

        std::cout << "\n=== All examples completed successfully ===" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
