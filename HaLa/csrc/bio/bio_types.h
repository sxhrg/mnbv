#ifndef HALA_BIO_TYPES_H
#define HALA_BIO_TYPES_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// 序列类型
typedef enum {
    HALA_SEQ_DNA,
    HALA_SEQ_RNA,
    HALA_SEQ_PROTEIN,
    HALA_SEQ_UNKNOWN
} hala_seq_type_t;

// 序列质量编码
typedef enum {
    HALA_QUAL_PHRED33,
    HALA_QUAL_PHRED64,
    HALA_QUAL_SOLEXA
} hala_qual_encoding_t;

// 序列对象
typedef struct {
    char* id;
    char* description;
    char* sequence;
    uint8_t* quality;
    size_t length;
    hala_seq_type_t type;
} hala_sequence_t;

// k-mer索引
typedef struct {
    uint32_t k;
    uint64_t* kmers;
    uint32_t* positions;
    size_t count;
    size_t capacity;
} hala_kmer_index_t;

// 比对结果
typedef struct {
    int32_t score;
    size_t query_start;
    size_t query_end;
    size_t target_start;
    size_t target_end;
    char* cigar;
} hala_alignment_t;

// 表达矩阵
typedef struct {
    double* data;
    char** gene_names;
    char** sample_names;
    size_t n_genes;
    size_t n_samples;
} hala_expression_matrix_t;

// 差异表达结果
typedef struct {
    char** gene_ids;
    double* log_fold_change;
    double* p_values;
    double* adj_p_values;
    size_t n_genes;
} hala_diff_expr_result_t;

// 降维结果
typedef struct {
    double* coordinates;
    size_t n_samples;
    size_t n_components;
    double* variance_explained;
} hala_dim_reduction_t;

// 网络节点
typedef struct {
    char* id;
    char* name;
    double* attributes;
    size_t n_attributes;
} hala_network_node_t;

// 网络边
typedef struct {
    size_t source;
    size_t target;
    double weight;
    char* interaction_type;
} hala_network_edge_t;

// 生物网络
typedef struct {
    hala_network_node_t* nodes;
    hala_network_edge_t* edges;
    size_t n_nodes;
    size_t n_edges;
} hala_bio_network_t;

// DICOM图像
typedef struct {
    void* pixel_data;
    size_t width;
    size_t height;
    size_t depth;
    uint16_t bits_allocated;
    uint16_t bits_stored;
    char* patient_id;
    char* study_id;
    char* series_id;
    double* pixel_spacing;
    double slice_thickness;
} hala_dicom_image_t;

// 分割掩码
typedef struct {
    uint8_t* mask;
    size_t width;
    size_t height;
    size_t depth;
    uint8_t n_labels;
    char** label_names;
} hala_segmentation_mask_t;

// 错误码
typedef enum {
    HALA_BIO_SUCCESS = 0,
    HALA_BIO_ERROR_INVALID_INPUT = -1,
    HALA_BIO_ERROR_MEMORY = -2,
    HALA_BIO_ERROR_IO = -3,
    HALA_BIO_ERROR_FORMAT = -4,
    HALA_BIO_ERROR_NOT_IMPLEMENTED = -5
} hala_bio_error_t;

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_TYPES_H
