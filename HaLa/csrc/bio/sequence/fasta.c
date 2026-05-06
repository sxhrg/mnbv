#include "fasta.h"
#include <stdlib.h>
#include <string.h>

#define INITIAL_BUFFER_SIZE 4096

hala_fasta_parser_t* hala_fasta_parser_create(const char* filename) {
    hala_fasta_parser_t* parser = (hala_fasta_parser_t*)malloc(sizeof(hala_fasta_parser_t));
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

    parser->eof = 0;
    return parser;
}

int hala_fasta_read_next(hala_fasta_parser_t* parser, hala_sequence_t* seq) {
    if (!parser || !seq || parser->eof) return HALA_BIO_ERROR_INVALID_INPUT;

    char line[4096];
    size_t seq_capacity = 1024;
    size_t seq_len = 0;

    seq->sequence = (char*)malloc(seq_capacity);
    if (!seq->sequence) return HALA_BIO_ERROR_MEMORY;

    // 读取ID行
    if (!fgets(line, sizeof(line), parser->file)) {
        parser->eof = 1;
        free(seq->sequence);
        return HALA_BIO_ERROR_IO;
    }

    if (line[0] != '>') {
        free(seq->sequence);
        return HALA_BIO_ERROR_FORMAT;
    }

    // 解析ID和描述
    char* space = strchr(line + 1, ' ');
    if (space) {
        *space = '\0';
        seq->id = strdup(line + 1);
        seq->description = strdup(space + 1);
        // 移除换行符
        char* newline = strchr(seq->description, '\n');
        if (newline) *newline = '\0';
    } else {
        char* newline = strchr(line + 1, '\n');
        if (newline) *newline = '\0';
        seq->id = strdup(line + 1);
        seq->description = NULL;
    }

    // 读取序列
    while (fgets(line, sizeof(line), parser->file)) {
        if (line[0] == '>') {
            fseek(parser->file, -(long)strlen(line), SEEK_CUR);
            break;
        }

        size_t line_len = strlen(line);
        if (line[line_len - 1] == '\n') line_len--;

        if (seq_len + line_len >= seq_capacity) {
            seq_capacity *= 2;
            char* new_seq = (char*)realloc(seq->sequence, seq_capacity);
            if (!new_seq) {
                free(seq->sequence);
                free(seq->id);
                free(seq->description);
                return HALA_BIO_ERROR_MEMORY;
            }
            seq->sequence = new_seq;
        }

        memcpy(seq->sequence + seq_len, line, line_len);
        seq_len += line_len;
    }

    seq->sequence[seq_len] = '\0';
    seq->length = seq_len;
    seq->quality = NULL;
    seq->type = HALA_SEQ_DNA;

    return HALA_BIO_SUCCESS;
}

int hala_fasta_write(const char* filename, const hala_sequence_t* sequences, size_t n_sequences) {
    FILE* file = fopen(filename, "w");
    if (!file) return HALA_BIO_ERROR_IO;

    for (size_t i = 0; i < n_sequences; i++) {
        fprintf(file, ">%s", sequences[i].id);
        if (sequences[i].description) {
            fprintf(file, " %s", sequences[i].description);
        }
        fprintf(file, "\n");

        // 每行80个字符
        const char* seq = sequences[i].sequence;
        size_t len = sequences[i].length;
        for (size_t j = 0; j < len; j += 80) {
            size_t chunk = (len - j > 80) ? 80 : (len - j);
            fwrite(seq + j, 1, chunk, file);
            fputc('\n', file);
        }
    }

    fclose(file);
    return HALA_BIO_SUCCESS;
}

void hala_fasta_parser_destroy(hala_fasta_parser_t* parser) {
    if (!parser) return;
    if (parser->file) fclose(parser->file);
    free(parser->buffer);
    free(parser);
}

hala_sequence_t* hala_sequence_create(size_t length) {
    hala_sequence_t* seq = (hala_sequence_t*)calloc(1, sizeof(hala_sequence_t));
    if (!seq) return NULL;

    seq->sequence = (char*)malloc(length + 1);
    if (!seq->sequence) {
        free(seq);
        return NULL;
    }

    seq->length = length;
    return seq;
}

void hala_sequence_destroy(hala_sequence_t* seq) {
    if (!seq) return;
    free(seq->id);
    free(seq->description);
    free(seq->sequence);
    free(seq->quality);
    free(seq);
}
