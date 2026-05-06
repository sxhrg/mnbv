#ifndef HALA_BIO_FASTQ_H
#define HALA_BIO_FASTQ_H

#include "../bio_types.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// FASTQ解析器
typedef struct {
    FILE* file;
    char* buffer;
    size_t buffer_size;
    hala_qual_encoding_t encoding;
    int eof;
} hala_fastq_parser_t;

// 创建FASTQ解析器
hala_fastq_parser_t* hala_fastq_parser_create(const char* filename, hala_qual_encoding_t encoding);

// 读取下一条序列
int hala_fastq_read_next(hala_fastq_parser_t* parser, hala_sequence_t* seq);

// 写入FASTQ文件
int hala_fastq_write(const char* filename, const hala_sequence_t* sequences,
                     size_t n_sequences, hala_qual_encoding_t encoding);

// 质量控制
int hala_fastq_quality_filter(const hala_sequence_t* seq, double min_avg_quality);

// 质量统计
void hala_fastq_quality_stats(const hala_sequence_t* seq, double* mean_qual,
                              double* min_qual, double* max_qual);

// 销毁解析器
void hala_fastq_parser_destroy(hala_fastq_parser_t* parser);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_FASTQ_H
