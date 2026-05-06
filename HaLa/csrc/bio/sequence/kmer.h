#ifndef HALA_BIO_KMER_H
#define HALA_BIO_KMER_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 创建k-mer索引
hala_kmer_index_t* hala_kmer_index_create(uint32_t k);

// 从序列构建k-mer索引
int hala_kmer_index_build(hala_kmer_index_t* index, const char* sequence, size_t length);

// k-mer统计
int hala_kmer_count(const char* sequence, size_t length, uint32_t k,
                    uint64_t** kmers, uint32_t** counts, size_t* n_kmers);

// k-mer查询
int hala_kmer_query(const hala_kmer_index_t* index, uint64_t kmer,
                    uint32_t** positions, size_t* n_positions);

// 编码k-mer (DNA序列转整数)
uint64_t hala_kmer_encode(const char* kmer, uint32_t k);

// 解码k-mer (整数转DNA序列)
void hala_kmer_decode(uint64_t encoded, uint32_t k, char* kmer);

// 反向互补k-mer
uint64_t hala_kmer_reverse_complement(uint64_t kmer, uint32_t k);

// 销毁索引
void hala_kmer_index_destroy(hala_kmer_index_t* index);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_KMER_H
