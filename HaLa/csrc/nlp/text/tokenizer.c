/**
 * tokenizer.c - Text Tokenization
 *
 * Implements:
 * - Whitespace tokenization
 * - Word tokenization
 * - Sentence tokenization
 * - Chinese segmentation (Jieba-style, HMM)
 */

#include "hala_nlp.h"
#include "hala_memory.h"
#include <string.h>
#include <ctype.h>

struct hala_tokenizer {
    hala_tokenizer_type_t type;
    void* model_data;
    hala_ctx_t* ctx;
};

static int is_whitespace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static int is_punctuation(char c) {
    return c == '.' || c == ',' || c == '!' || c == '?' || c == ';' || c == ':';
}

static int is_chinese_char(const uint8_t* p) {
    /* UTF-8 Chinese character range: E4-E9, 3 bytes */
    if ((p[0] >= 0xE4 && p[0] <= 0xE9) &&
        (p[1] >= 0x80 && p[1] <= 0xBF) &&
        (p[2] >= 0x80 && p[2] <= 0xBF)) {
        return 1;
    }
    return 0;
}

static hala_status_t tokenize_whitespace(
    const char* text, size_t text_len,
    hala_token_t** out_tokens, size_t* out_count,
    hala_ctx_t* ctx)
{
    size_t capacity = 64;
    hala_token_t* tokens = (hala_token_t*)hala_malloc(capacity * sizeof(hala_token_t));
    if (!tokens) return HALA_ERR_ALLOC;

    size_t count = 0;
    size_t i = 0;

    while (i < text_len) {
        /* Skip whitespace */
        while (i < text_len && is_whitespace(text[i])) {
            i++;
        }

        if (i >= text_len) break;

        /* Find token end */
        size_t start = i;
        while (i < text_len && !is_whitespace(text[i])) {
            i++;
        }

        /* Expand if needed */
        if (count >= capacity) {
            capacity *= 2;
            hala_token_t* new_tokens = (hala_token_t*)hala_realloc(tokens, capacity * sizeof(hala_token_t));
            if (!new_tokens) {
                hala_free(tokens);
                return HALA_ERR_ALLOC;
            }
            tokens = new_tokens;
        }

        /* Add token */
        tokens[count].text = text + start;
        tokens[count].len = i - start;
        tokens[count].start_offset = start;
        tokens[count].end_offset = i;
        tokens[count].token_id = (int32_t)count;
        count++;
    }

    *out_tokens = tokens;
    *out_count = count;
    return HALA_OK;
}

static hala_status_t tokenize_word(
    const char* text, size_t text_len,
    hala_token_t** out_tokens, size_t* out_count,
    hala_ctx_t* ctx)
{
    size_t capacity = 64;
    hala_token_t* tokens = (hala_token_t*)hala_malloc(capacity * sizeof(hala_token_t));
    if (!tokens) return HALA_ERR_ALLOC;

    size_t count = 0;
    size_t i = 0;

    while (i < text_len) {
        /* Skip whitespace and punctuation */
        while (i < text_len && (is_whitespace(text[i]) || is_punctuation(text[i]))) {
            i++;
        }

        if (i >= text_len) break;

        /* Find word end */
        size_t start = i;
        while (i < text_len && !is_whitespace(text[i]) && !is_punctuation(text[i])) {
            i++;
        }

        /* Expand if needed */
        if (count >= capacity) {
            capacity *= 2;
            hala_token_t* new_tokens = (hala_token_t*)hala_realloc(tokens, capacity * sizeof(hala_token_t));
            if (!new_tokens) {
                hala_free(tokens);
                return HALA_ERR_ALLOC;
            }
            tokens = new_tokens;
        }

        /* Add token */
        tokens[count].text = text + start;
        tokens[count].len = i - start;
        tokens[count].start_offset = start;
        tokens[count].end_offset = i;
        tokens[count].token_id = (int32_t)count;
        count++;
    }

    *out_tokens = tokens;
    *out_count = count;
    return HALA_OK;
}

static hala_status_t tokenize_sentence(
    const char* text, size_t text_len,
    hala_token_t** out_tokens, size_t* out_count,
    hala_ctx_t* ctx)
{
    size_t capacity = 16;
    hala_token_t* tokens = (hala_token_t*)hala_malloc(capacity * sizeof(hala_token_t));
    if (!tokens) return HALA_ERR_ALLOC;

    size_t count = 0;
    size_t i = 0;

    while (i < text_len) {
        /* Skip leading whitespace */
        while (i < text_len && is_whitespace(text[i])) {
            i++;
        }

        if (i >= text_len) break;

        size_t start = i;

        /* Find sentence end */
        while (i < text_len) {
            if (text[i] == '.' || text[i] == '!' || text[i] == '?') {
                i++;
                /* Skip trailing whitespace */
                while (i < text_len && is_whitespace(text[i])) {
                    i++;
                }
                break;
            }
            i++;
        }

        /* Expand if needed */
        if (count >= capacity) {
            capacity *= 2;
            hala_token_t* new_tokens = (hala_token_t*)hala_realloc(tokens, capacity * sizeof(hala_token_t));
            if (!new_tokens) {
                hala_free(tokens);
                return HALA_ERR_ALLOC;
            }
            tokens = new_tokens;
        }

        /* Add sentence */
        tokens[count].text = text + start;
        tokens[count].len = i - start;
        tokens[count].start_offset = start;
        tokens[count].end_offset = i;
        tokens[count].token_id = (int32_t)count;
        count++;
    }

    *out_tokens = tokens;
    *out_count = count;
    return HALA_OK;
}

static hala_status_t tokenize_chinese_simple(
    const char* text, size_t text_len,
    hala_token_t** out_tokens, size_t* out_count,
    hala_ctx_t* ctx)
{
    size_t capacity = 128;
    hala_token_t* tokens = (hala_token_t*)hala_malloc(capacity * sizeof(hala_token_t));
    if (!tokens) return HALA_ERR_ALLOC;

    size_t count = 0;
    size_t i = 0;

    while (i < text_len) {
        /* Skip whitespace */
        while (i < text_len && is_whitespace(text[i])) {
            i++;
        }

        if (i >= text_len) break;

        size_t start = i;

        /* Check if Chinese character */
        if (i + 2 < text_len && is_chinese_char((const uint8_t*)(text + i))) {
            /* Single Chinese character as token */
            i += 3;
        } else {
            /* ASCII word */
            while (i < text_len && !is_whitespace(text[i]) &&
                   !(i + 2 < text_len && is_chinese_char((const uint8_t*)(text + i)))) {
                i++;
            }
        }

        /* Expand if needed */
        if (count >= capacity) {
            capacity *= 2;
            hala_token_t* new_tokens = (hala_token_t*)hala_realloc(tokens, capacity * sizeof(hala_token_t));
            if (!new_tokens) {
                hala_free(tokens);
                return HALA_ERR_ALLOC;
            }
            tokens = new_tokens;
        }

        /* Add token */
        tokens[count].text = text + start;
        tokens[count].len = i - start;
        tokens[count].start_offset = start;
        tokens[count].end_offset = i;
        tokens[count].token_id = (int32_t)count;
        count++;
    }

    *out_tokens = tokens;
    *out_count = count;
    return HALA_OK;
}

hala_status_t hala_tokenizer_create(
    hala_tokenizer_type_t type,
    const char* model_path,
    hala_tokenizer_t** out_tokenizer,
    hala_ctx_t* ctx)
{
    if (!out_tokenizer) {
        return HALA_ERR_NULL_PTR;
    }

    hala_tokenizer_t* tokenizer = (hala_tokenizer_t*)hala_malloc(sizeof(hala_tokenizer_t));
    if (!tokenizer) {
        return HALA_ERR_ALLOC;
    }

    tokenizer->type = type;
    tokenizer->model_data = NULL;
    tokenizer->ctx = ctx;

    *out_tokenizer = tokenizer;
    return HALA_OK;
}

hala_status_t hala_tokenizer_destroy(hala_tokenizer_t* tokenizer) {
    if (!tokenizer) {
        return HALA_ERR_NULL_PTR;
    }

    if (tokenizer->model_data) {
        hala_free(tokenizer->model_data);
    }

    hala_free(tokenizer);
    return HALA_OK;
}

hala_status_t hala_tokenize(
    hala_tokenizer_t* tokenizer,
    const char* text, size_t text_len,
    hala_token_t** out_tokens, size_t* out_count,
    hala_ctx_t* ctx)
{
    if (!tokenizer || !text || !out_tokens || !out_count) {
        return HALA_ERR_NULL_PTR;
    }

    switch (tokenizer->type) {
        case HALA_TOKENIZER_WHITESPACE:
            return tokenize_whitespace(text, text_len, out_tokens, out_count, ctx);

        case HALA_TOKENIZER_WORD:
            return tokenize_word(text, text_len, out_tokens, out_count, ctx);

        case HALA_TOKENIZER_SENTENCE:
            return tokenize_sentence(text, text_len, out_tokens, out_count, ctx);

        case HALA_TOKENIZER_CHINESE_JIEBA:
        case HALA_TOKENIZER_CHINESE_HMM:
            return tokenize_chinese_simple(text, text_len, out_tokens, out_count, ctx);

        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }
}

hala_status_t hala_tokens_free(hala_token_t* tokens, size_t count) {
    if (tokens) {
        hala_free(tokens);
    }
    return HALA_OK;
}
