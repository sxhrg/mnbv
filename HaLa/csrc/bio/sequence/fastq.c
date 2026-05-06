#include "fastq.h"
#include <stdlib.h>
#include <string.h>

#define INITIAL_BUFFER_SIZE 4096

hala_fastq_parser_t* hala_fastq_parser_create(const char* filename, hala_qual_encoding_t encoding) {
    hala_fastq_parser_t* parser = (hala_fastq_parser_t*)malloc(sizeof(hala_fastq_parser_t));
    if (!parser) return NULL;

    parser->file = fopen(filename, "r");
    if (!parser->file) {
        free(parser);
        return NULL;
    }

    parser->buffer_size = INITIAL_BUFFER_SIZE;
    parser->buffer = (char*)malloc(parser->buffer_size);
    if (!parser->buffer) {
        fclose(parser->file);
        free(parser);
        return NULL;
    }

    parser->encoding = encoding;
    parser->eof = 0;
    return parser;
}

int hala_fastq_read_next(hala_fastq_parser_t* parser, hala_sequence_t* seq) {
    if (!parser || !seq || parser->eof) return HALA_BIO_ERROR_INVALID_INPUT;

    char line[4096];

    // 读取ID行 (@开头)
    if (!fgets(line, sizeof(line), parser->file)) {
        parser->eof = 1;
        return HALA_BIO_ERROR_IO;
    }

    if (line[0] != '@') return HALA_BIO_ERROR_FORMAT;

    char* newline = strchr(line + 1, '\n');
    if (newline) *newline = '\0';
    seq->id = strdup(line + 1);

    // 读取序列行
    if (!fgets(line, sizeof(line), parser->file)) {
        free(seq->id);
        return HALA_BIO_ERROR_FORMAT;
    }

    newline = strchr(line, '\n');
    if (newline) *newline = '\0';
    seq->length = strlen(line);
    seq->sequence = strdup(line);

    // 读取分隔符行 (+开头)
    if (!fgets(line, sizeof(line), parser->file)) {
        free(seq->id);
        free(seq->sequence);
        return HALA_BIO_ERROR_FORMAT;
    }

    if (line[0] != '+') {
        free(seq->id);
        free(seq->sequence);
        return HALA_BIO_ERROR_FORMAT;
    }

    // 读取质量行
    if (!fgets(line, sizeof(line), parser->file)) {
        free(seq->id);
        free(seq->sequence);
        return HALA_BIO_ERROR_FORMAT;
    }

    newline = strchr(line, '\n');
    if (newline) *newline = '\0';

    if (strlen(line) != seq->length) {
        free(seq->id);
        free(seq->sequence);
        return HALA_BIO_ERROR_FORMAT;
    }

    seq->quality = (uint8_t*)malloc(seq->length);
    if (!seq->quality) {
        free(seq->id);
        free(seq->sequence);
        return HALA_BIO_ERROR_MEMORY;
    }

    // 转换质量值
    int offset = (parser->encoding == HALA_QUAL_PHRED33) ? 33 : 64;
    for (size_t i = 0; i < seq->length; i++) {
        seq->quality[i] = (uint8_t)(line[i] - offset);
    }

    seq->description = NULL;
    seq->type = HALA_SEQ_DNA;

    return HALA_BIO_SUCCESS;
}

int hala_fastq_write(const char* filename, const hala_sequence_t* sequences,
                     size_t n_sequences, hala_qual_encoding_t encoding) {
    FILE* file = fopen(filename, "w");
    if (!file) return HALA_BIO_ERROR_IO;

    int offset = (encoding == HALA_QUAL_PHRED33) ? 33 : 64;

    for (size_t i = 0; i < n_sequences; i++) {
        fprintf(file, "@%s\n", sequences[i].id);
        fprintf(file, "%s\n", sequences[i].sequence);
        fprintf(file, "+\n");

        for (size_t j = 0; j < sequences[i].length; j++) {
            fputc(sequences[i].quality[j] + offset, file);
        }
        fputc('\n', file);
    }

    fclose(file);
    return HALA_BIO_SUCCESS;
}

int hala_fastq_quality_filter(const hala_sequence_t* seq, double min_avg_quality) {
    if (!seq || !seq->quality) return 0;

    double sum = 0.0;
    for (size_t i = 0; i < seq->length; i++) {
        sum += seq->quality[i];
    }

    double avg = sum / seq->length;
    return (avg >= min_avg_quality) ? 1 : 0;
}

void hala_fastq_quality_stats(const hala_sequence_t* seq, double* mean_qual,
                              double* min_qual, double* max_qual) {
    if (!seq || !seq->quality) return;

    double sum = 0.0;
    double min_q = seq->quality[0];
    double max_q = seq->quality[0];

    for (size_t i = 0; i < seq->length; i++) {
        double q = seq->quality[i];
        sum += q;
        if (q < min_q) min_q = q;
        if (q > max_q) max_q = q;
    }

    if (mean_qual) *mean_qual = sum / seq->length;
    if (min_qual) *min_qual = min_q;
    if (max_qual) *max_qual = max_q;
}

void hala_fastq_parser_destroy(hala_fastq_parser_t* parser) {
    if (!parser) return;
    if (parser->file) fclose(parser->file);
    free(parser->buffer);
    free(parser);
}
