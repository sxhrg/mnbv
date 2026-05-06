#include "kmer.h"
#include <stdlib.h>
#include <string.h>

// 核苷酸编码: A=0, C=1, G=2, T=3
static inline uint8_t encode_base(char base) {
    switch (base) {
        case 'A': case 'a': return 0;
        case 'C': case 'c': return 1;
        case 'G': case 'g': return 2;
        case 'T': case 't': return 3;
        default: return 0;
    }
}

static inline char decode_base(uint8_t code) {
    const char bases[] = "ACGT";
    return bases[code & 0x3];
}

hala_kmer_index_t* hala_kmer_index_create(uint32_t k) {
    if (k == 0 || k > 32) return NULL;

    hala_kmer_index_t* index = (hala_kmer_index_t*)malloc(sizeof(hala_kmer_index_t));
    if (!index) return NULL;

    index->k = k;
    index->capacity = 1024;
    index->count = 0;

    index->kmers = (uint64_t*)malloc(index->capacity * sizeof(uint64_t));
    index->positions = (uint32_t*)malloc(index->capacity * sizeof(uint32_t));

    if (!index->kmers || !index->positions) {
        free(index->kmers);
        free(index->positions);
        free(index);
        return NULL;
    }

    return index;
}

uint64_t hala_kmer_encode(const char* kmer, uint32_t k) {
    uint64_t encoded = 0;
    for (uint32_t i = 0; i < k; i++) {
        encoded = (encoded << 2) | encode_base(kmer[i]);
    }
    return encoded;
}

void hala_kmer_decode(uint64_t encoded, uint32_t k, char* kmer) {
    for (int i = k - 1; i >= 0; i--) {
        kmer[i] = decode_base(encoded & 0x3);
        encoded >>= 2;
    }
    kmer[k] = '\0';
}

uint64_t hala_kmer_reverse_complement(uint64_t kmer, uint32_t k) {
    uint64_t rc = 0;
    for (uint32_t i = 0; i < k; i++) {
        uint8_t base = kmer & 0x3;
        uint8_t comp = 3 - base;  // A<->T, C<->G
        rc = (rc << 2) | comp;
        kmer >>= 2;
    }
    return rc;
}

int hala_kmer_index_build(hala_kmer_index_t* index, const char* sequence, size_t length) {
    if (!index || !sequence || length < index->k) return HALA_BIO_ERROR_INVALID_INPUT;

    index->count = 0;

    for (size_t i = 0; i <= length - index->k; i++) {
        uint64_t kmer = hala_kmer_encode(sequence + i, index->k);

        if (index->count >= index->capacity) {
            index->capacity *= 2;
            uint64_t* new_kmers = (uint64_t*)realloc(index->kmers, index->capacity * sizeof(uint64_t));
            uint32_t* new_pos = (uint32_t*)realloc(index->positions, index->capacity * sizeof(uint32_t));

            if (!new_kmers || !new_pos) {
                free(new_kmers);
                free(new_pos);
                return HALA_BIO_ERROR_MEMORY;
            }

            index->kmers = new_kmers;
            index->positions = new_pos;
        }

        index->kmers[index->count] = kmer;
        index->positions[index->count] = (uint32_t)i;
        index->count++;
    }

    return HALA_BIO_SUCCESS;
}

int hala_kmer_count(const char* sequence, size_t length, uint32_t k,
                    uint64_t** kmers, uint32_t** counts, size_t* n_kmers) {
    if (!sequence || length < k || !kmers || !counts || !n_kmers) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    size_t capacity = 1024;
    size_t count = 0;

    uint64_t* kmer_list = (uint64_t*)malloc(capacity * sizeof(uint64_t));
    uint32_t* count_list = (uint32_t*)malloc(capacity * sizeof(uint32_t));

    if (!kmer_list || !count_list) {
        free(kmer_list);
        free(count_list);
        return HALA_BIO_ERROR_MEMORY;
    }

    for (size_t i = 0; i <= length - k; i++) {
        uint64_t kmer = hala_kmer_encode(sequence + i, k);

        // 查找是否已存在
        int found = 0;
        for (size_t j = 0; j < count; j++) {
            if (kmer_list[j] == kmer) {
                count_list[j]++;
                found = 1;
                break;
            }
        }

        if (!found) {
            if (count >= capacity) {
                capacity *= 2;
                uint64_t* new_kmers = (uint64_t*)realloc(kmer_list, capacity * sizeof(uint64_t));
                uint32_t* new_counts = (uint32_t*)realloc(count_list, capacity * sizeof(uint32_t));

                if (!new_kmers || !new_counts) {
                    free(kmer_list);
                    free(count_list);
                    return HALA_BIO_ERROR_MEMORY;
                }

                kmer_list = new_kmers;
                count_list = new_counts;
            }

            kmer_list[count] = kmer;
            count_list[count] = 1;
            count++;
        }
    }

    *kmers = kmer_list;
    *counts = count_list;
    *n_kmers = count;

    return HALA_BIO_SUCCESS;
}

int hala_kmer_query(const hala_kmer_index_t* index, uint64_t kmer,
                    uint32_t** positions, size_t* n_positions) {
    if (!index || !positions || !n_positions) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t capacity = 16;
    size_t count = 0;

    uint32_t* pos_list = (uint32_t*)malloc(capacity * sizeof(uint32_t));
    if (!pos_list) return HALA_BIO_ERROR_MEMORY;

    for (size_t i = 0; i < index->count; i++) {
        if (index->kmers[i] == kmer) {
            if (count >= capacity) {
                capacity *= 2;
                uint32_t* new_pos = (uint32_t*)realloc(pos_list, capacity * sizeof(uint32_t));
                if (!new_pos) {
                    free(pos_list);
                    return HALA_BIO_ERROR_MEMORY;
                }
                pos_list = new_pos;
            }

            pos_list[count++] = index->positions[i];
        }
    }

    *positions = pos_list;
    *n_positions = count;

    return HALA_BIO_SUCCESS;
}

void hala_kmer_index_destroy(hala_kmer_index_t* index) {
    if (!index) return;
    free(index->kmers);
    free(index->positions);
    free(index);
}
