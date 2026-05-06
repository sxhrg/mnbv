#pragma once

#include <vector>
#include <memory>
#include <string>
#include <map>
#include <cstdint>

namespace hala {
namespace medical {

// DNA序列
struct DNASequence {
    std::string sequence;
    std::string quality_scores;
    std::map<std::string, std::string> metadata;
};

// 基因变异
struct GeneticVariant {
    std::string chromosome;
    int position;
    std::string reference;
    std::string alternate;
    float quality;
    std::string type;  // SNP, INDEL, CNV, SV
    std::map<std::string, float> annotations;
};

// 基因表达数据
struct GeneExpression {
    std::map<std::string, float> gene_counts;
    std::map<std::string, float> normalized_expression;
    std::vector<std::string> sample_ids;
};

// 蛋白质结构
struct ProteinStructure {
    std::string sequence;
    std::vector<float> coordinates;  // [N, 3] 原子坐标
    std::vector<std::string> atom_types;
    std::map<std::string, float> secondary_structure;
    float confidence;
};

// 序列比对器
class SequenceAligner {
public:
    SequenceAligner();
    ~SequenceAligner();

    // 双序列比对
    struct AlignmentResult {
        std::string aligned_seq1;
        std::string aligned_seq2;
        float score;
        int start1, end1;
        int start2, end2;
    };

    // Smith-Waterman局部比对
    AlignmentResult local_alignment(const std::string& seq1, const std::string& seq2);

    // Needleman-Wunsch全局比对
    AlignmentResult global_alignment(const std::string& seq1, const std::string& seq2);

    // 多序列比对
    std::vector<std::string> multiple_sequence_alignment(
        const std::vector<std::string>& sequences
    );

    // 序列比对到参考基因组
    std::vector<AlignmentResult> align_to_reference(
        const std::vector<DNASequence>& reads,
        const std::string& reference_genome
    );

    // 设置比对参数
    void set_match_score(float score);
    void set_mismatch_penalty(float penalty);
    void set_gap_penalty(float penalty);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 变异检测器
class VariantCaller {
public:
    VariantCaller();
    ~VariantCaller();

    // 加载参考基因组
    void load_reference_genome(const std::string& fasta_path);

    // SNP检测
    std::vector<GeneticVariant> call_snps(
        const std::vector<DNASequence>& aligned_reads,
        int min_coverage = 10,
        float min_allele_freq = 0.2f
    );

    // INDEL检测
    std::vector<GeneticVariant> call_indels(
        const std::vector<DNASequence>& aligned_reads
    );

    // 结构变异检测
    std::vector<GeneticVariant> call_structural_variants(
        const std::vector<DNASequence>& aligned_reads
    );

    // 拷贝数变异检测
    std::vector<GeneticVariant> call_copy_number_variants(
        const std::vector<float>& coverage_data
    );

    // 变异过滤
    std::vector<GeneticVariant> filter_variants(
        const std::vector<GeneticVariant>& variants,
        float min_quality = 30.0f
    );

    // 变异注释
    void annotate_variants(std::vector<GeneticVariant>& variants);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 基因表达分析器
class GeneExpressionAnalyzer {
public:
    GeneExpressionAnalyzer();
    ~GeneExpressionAnalyzer();

    // 差异表达分析
    struct DifferentialExpression {
        std::string gene_id;
        float log_fold_change;
        float p_value;
        float adjusted_p_value;
        float base_mean;
    };

    std::vector<DifferentialExpression> differential_expression_analysis(
        const GeneExpression& condition1,
        const GeneExpression& condition2
    );

    // 归一化
    GeneExpression normalize_counts(const GeneExpression& raw_counts);
    GeneExpression tpm_normalization(const GeneExpression& raw_counts);
    GeneExpression rpkm_normalization(const GeneExpression& raw_counts);

    // 聚类分析
    std::vector<std::vector<std::string>> cluster_genes(
        const GeneExpression& expression,
        int num_clusters
    );

    // 主成分分析
    std::vector<std::vector<float>> pca(
        const GeneExpression& expression,
        int num_components
    );

    // 基因富集分析
    struct EnrichmentResult {
        std::string pathway;
        float p_value;
        float adjusted_p_value;
        std::vector<std::string> genes;
    };

    std::vector<EnrichmentResult> pathway_enrichment_analysis(
        const std::vector<std::string>& gene_list
    );

    // 共表达网络构建
    std::map<std::string, std::vector<std::string>> build_coexpression_network(
        const GeneExpression& expression,
        float correlation_threshold = 0.8f
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 蛋白质结构预测器
class ProteinStructurePredictor {
public:
    ProteinStructurePredictor();
    ~ProteinStructurePredictor();

    // 加载模型
    void load_model(const std::string& model_path);

    // 3D结构预测
    ProteinStructure predict_structure(const std::string& sequence);

    // 二级结构预测
    std::map<std::string, std::vector<float>> predict_secondary_structure(
        const std::string& sequence
    );

    // 接触图预测
    std::vector<std::vector<float>> predict_contact_map(const std::string& sequence);

    // 结构质量评估
    float assess_structure_quality(const ProteinStructure& structure);

    // 蛋白质折叠能量
    float calculate_folding_energy(const ProteinStructure& structure);

    // 结构比对
    float align_structures(
        const ProteinStructure& structure1,
        const ProteinStructure& structure2
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 药物-靶点预测器
class DrugTargetPredictor {
public:
    DrugTargetPredictor();
    ~DrugTargetPredictor();

    // 加载模型
    void load_model(const std::string& model_path);

    // 药物-靶点相互作用预测
    struct DrugTargetInteraction {
        std::string drug_id;
        std::string target_id;
        float binding_affinity;
        float confidence;
        std::map<std::string, float> features;
    };

    std::vector<DrugTargetInteraction> predict_interactions(
        const std::vector<std::string>& drug_smiles,
        const std::vector<std::string>& target_sequences
    );

    // 结合亲和力预测
    float predict_binding_affinity(
        const std::string& drug_smiles,
        const std::string& target_sequence
    );

    // 药物重定位
    std::vector<std::string> drug_repurposing(
        const std::string& disease,
        const std::vector<std::string>& known_drugs
    );

    // 虚拟筛选
    std::vector<std::string> virtual_screening(
        const std::string& target_sequence,
        const std::vector<std::string>& compound_library
    );

    // 药物相似性
    float calculate_drug_similarity(
        const std::string& drug1_smiles,
        const std::string& drug2_smiles
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 基因组质量控制
class GenomicQualityControl {
public:
    GenomicQualityControl();
    ~GenomicQualityControl();

    // 测序质量评估
    struct QualityMetrics {
        float mean_quality;
        float gc_content;
        int total_reads;
        int duplicate_rate;
        std::map<std::string, float> per_base_quality;
    };

    QualityMetrics assess_sequencing_quality(const std::vector<DNASequence>& reads);

    // 去除低质量reads
    std::vector<DNASequence> filter_low_quality_reads(
        const std::vector<DNASequence>& reads,
        float min_quality = 20.0f
    );

    // 去除接头序列
    std::vector<DNASequence> trim_adapters(
        const std::vector<DNASequence>& reads,
        const std::vector<std::string>& adapter_sequences
    );

    // 去重
    std::vector<DNASequence> remove_duplicates(const std::vector<DNASequence>& reads);

    // 覆盖度分析
    std::vector<float> calculate_coverage(
        const std::vector<DNASequence>& aligned_reads,
        int genome_length
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 单细胞基因组学
class SingleCellGenomics {
public:
    SingleCellGenomics();
    ~SingleCellGenomics();

    // 细胞类型识别
    std::vector<std::string> identify_cell_types(
        const std::vector<GeneExpression>& single_cell_data
    );

    // 细胞轨迹推断
    std::vector<std::vector<int>> infer_cell_trajectory(
        const std::vector<GeneExpression>& single_cell_data
    );

    // 差异表达基因识别
    std::map<std::string, std::vector<std::string>> find_marker_genes(
        const std::vector<GeneExpression>& single_cell_data,
        const std::vector<std::string>& cell_types
    );

    // 细胞聚类
    std::vector<int> cluster_cells(
        const std::vector<GeneExpression>& single_cell_data,
        int num_clusters
    );

    // 降维可视化
    std::vector<std::vector<float>> umap_embedding(
        const std::vector<GeneExpression>& single_cell_data
    );

    std::vector<std::vector<float>> tsne_embedding(
        const std::vector<GeneExpression>& single_cell_data
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// 表观基因组学
class Epigenomics {
public:
    Epigenomics();
    ~Epigenomics();

    // DNA甲基化分析
    std::map<int, float> analyze_methylation(
        const std::vector<DNASequence>& bisulfite_seq_data
    );

    // 染色质可及性分析
    std::vector<std::pair<int, int>> identify_open_chromatin_regions(
        const std::vector<DNASequence>& atac_seq_data
    );

    // 组蛋白修饰分析
    std::map<std::string, std::vector<std::pair<int, int>>> analyze_histone_modifications(
        const std::map<std::string, std::vector<DNASequence>>& chip_seq_data
    );

    // 转录因子结合位点预测
    std::vector<std::pair<int, int>> predict_tfbs(
        const std::string& sequence,
        const std::string& transcription_factor
    );

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace medical
} // namespace hala
