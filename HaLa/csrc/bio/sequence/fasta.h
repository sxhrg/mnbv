#ifndef HALA_BIO_FASTA_H
#define HALA_BIO_FASTA_H

#include "../bio_types.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// FASTA解析器
typedef struct {
    FILE* file;
    char* buffer;
    size_t buffer_size;
    int eof;
} hala_fasta_parser_t;

// 创建FASTA解析器
hala_fasta_parser_t* hala_fasta_parser_create(const char* filename);

// 读取下一条序列
int hala_fasta_read_next(hala_fasta_parser_t* parser, hala_sequence_t* seq);

// 写入FASTA文件
int hala_fasta_write(const char* filename, const hala_sequence_t* sequences, size_t n_sequences);

// 销毁解析器
void hala_fasta_parser_destroy(hala_fasta_parser_t* parser);

// 序列内存管理
hala_sequence_t* hala_sequence_create(size_t length);
void hala_sequence_destroy(hala_sequence_t* seq);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_FASTA_H
