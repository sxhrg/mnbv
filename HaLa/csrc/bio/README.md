# HaLa 生物信息学分析模块

## 概述

HaLa生物信息学模块为序列分析、组学数据处理、系统生物学和医学影像提供高性能C语言实现。

## 模块结构

```
bio/
├── bio_types.h              # 核心数据类型定义
├── sequence/                # 序列分析
│   ├── fasta.h/c           # FASTA格式解析
│   ├── fastq.h/c           # FASTQ格式解析与质控
│   ├── kmer.h/c            # k-mer统计与索引
│   └── alignment.h/c       # 序列比对算法
├── omics/                   # 组学分析
│   ├── expression.h/c      # 表达矩阵处理
│   ├── diff_expr.h/c       # 差异表达分析
│   └── clustering.h/c      # 聚类与降维
├── systems/                 # 系统生物学
│   └── network.h/c         # 生物网络分析
└── medical/                 # 医学影像
    ├── dicom.h/c           # DICOM格式解析
    ├── segmentation.h/c    # 图像分割
    ├── registration.h/c    # 图像配准
    └── reconstruction.h/c  # 三维重建
```

## 功能特性

### 序列分析
- **格式解析**: FASTA/FASTQ读写
- **k-mer分析**: 编码、统计、索引
- **序列比对**: Smith-Waterman、Needleman-Wunsch
- **质量控制**: 质量值统计与过滤

### 组学分析
- **归一化**: TPM、CPM、RPKM、Quantile
- **差异表达**: t-test、Wilcoxon、FDR校正
- **降维**: PCA、t-SNE、UMAP
- **聚类**: K-means、层次聚类
- **批次校正**: 批次效应去除

### 系统生物学
- **网络构建**: 基因调控网络推断
- **中心性分析**: 度、介数、接近中心性
- **社区检测**: 网络模块识别
- **通路富集**: 富集分析与p值计算
- **代谢分析**: 代谢通量分析

### 医学影像
- **DICOM解析**: 元数据与像素数据读取
- **图像分割**: 阈值、区域生长、分水岭
- **形态学**: 腐蚀、膨胀、开闭运算
- **图像配准**: 刚性、仿射、可变形配准
- **三维重建**: Marching Cubes、体绘制、MIP

## 编译

```bash
mkdir build && cd build
cmake ..
make
```

## 使用示例

### FASTA解析
```c
#include "bio/sequence/fasta.h"

hala_fasta_parser_t* parser = hala_fasta_parser_create("input.fasta");
hala_sequence_t seq;

while (hala_fasta_read_next(parser, &seq) == HALA_BIO_SUCCESS) {
    printf("ID: %s, Length: %zu\n", seq.id, seq.length);
    hala_sequence_destroy(&seq);
}

hala_fasta_parser_destroy(parser);
```

### k-mer统计
```c
#include "bio/sequence/kmer.h"

const char* sequence = "ATCGATCGATCG";
uint64_t* kmers;
uint32_t* counts;
size_t n_kmers;

hala_kmer_count(sequence, strlen(sequence), 3, &kmers, &counts, &n_kmers);

for (size_t i = 0; i < n_kmers; i++) {
    char kmer_str[4];
    hala_kmer_decode(kmers[i], 3, kmer_str);
    printf("%s: %u\n", kmer_str, counts[i]);
}
```

### 序列比对
```c
#include "bio/sequence/alignment.h"

const char* query = "ATCGATCG";
const char* target = "ATCGATCGATCG";

hala_scoring_matrix_t scoring = hala_scoring_default();
hala_alignment_t result;

hala_align_smith_waterman(query, strlen(query), 
                          target, strlen(target),
                          &scoring, &result);

printf("Score: %d\n", result.score);
hala_alignment_destroy(&result);
```

### 表达矩阵归一化
```c
#include "bio/omics/expression.h"

hala_expression_matrix_t* matrix = hala_expression_matrix_create(1000, 50);

// 填充数据...

hala_expression_normalize(matrix, HALA_NORM_CPM);
hala_expression_log_transform(matrix, 1.0);

hala_expression_matrix_destroy(matrix);
```

### 差异表达分析
```c
#include "bio/omics/diff_expr.h"

int group_labels[50];  // 0或1
hala_diff_expr_result_t result;

hala_diff_expr_analyze(matrix, group_labels, 2, 
                       HALA_DE_TTEST, &result);
hala_diff_expr_fdr_correction(&result);

// 筛选显著基因
char** sig_genes;
size_t n_sig;
hala_diff_expr_filter_significant(&result, 0.05, 1.0, 
                                  &sig_genes, &n_sig);

hala_diff_expr_result_destroy(&result);
```

### DICOM读取
```c
#include "bio/medical/dicom.h"

hala_dicom_parser_t* parser = hala_dicom_parser_create("image.dcm");
hala_dicom_image_t image;

hala_dicom_read_image(parser, &image);

printf("Size: %zux%zux%zu\n", image.width, image.height, image.depth);

hala_dicom_image_destroy(&image);
hala_dicom_parser_destroy(parser);
```

### 图像分割
```c
#include "bio/medical/segmentation.h"

hala_segmentation_mask_t* mask = 
    hala_segmentation_mask_create(image.width, image.height, image.depth);

// 阈值分割
hala_segment_threshold(&image, 100.0, mask);

// 形态学处理
hala_segment_morphology_close(mask, 3);

hala_segmentation_mask_destroy(mask);
```

## 性能优化

- **SIMD加速**: 支持AVX2/AVX-512序列扫描
- **多线程**: 并行处理大规模数据
- **内存优化**: 高效内存分配与缓存
- **GPU加速**: CUDA支持（计划中）

## 依赖

- C11标准编译器
- CMake 3.15+
- 数学库 (libm)

## 集成

本模块与HaLa其他模块集成：
- **linalg**: 矩阵运算
- **stats**: 统计分析
- **sparse**: 稀疏矩阵
- **optim**: 优化算法
- **image**: 图像处理

## 开发计划

参考文档：`Kimi_Agent_HaLa核心计划/25_HaLa_Bioinformatics_Medical_and_Scientific_Imaging_Plan.md`

### 近期目标
- [ ] BWT/FM-index快速比对
- [ ] DESeq2/edgeR差异表达
- [ ] 完整DICOM标签解析
- [ ] GPU加速图像处理

### 长期目标
- [ ] 变异检测流程
- [ ] 单细胞分析
- [ ] 深度学习分割
- [ ] 实时体绘制

## 许可

遵循HaLa项目统一许可协议。
