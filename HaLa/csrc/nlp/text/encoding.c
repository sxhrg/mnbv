/**
 * encoding.c - Text Encoding Detection & Conversion
 *
 * Implements:
 * - Encoding detection (UTF-8/UTF-16/GBK/etc.)
 * - Encoding conversion between formats
 * - BOM detection and handling
 */

#include "hala_nlp.h"
#include "hala_memory.h"
#include <string.h>

/* UTF-8 BOM: EF BB BF */
static const uint8_t UTF8_BOM[] = {0xEF, 0xBB, 0xBF};

/* UTF-16 LE BOM: FF FE */
static const uint8_t UTF16_LE_BOM[] = {0xFF, 0xFE};

/* UTF-16 BE BOM: FE FF */
static const uint8_t UTF16_BE_BOM[] = {0xFE, 0xFF};

/* UTF-32 LE BOM: FF FE 00 00 */
static const uint8_t UTF32_LE_BOM[] = {0xFF, 0xFE, 0x00, 0x00};

/* UTF-32 BE BOM: 00 00 FE FF */
static const uint8_t UTF32_BE_BOM[] = {0x00, 0x00, 0xFE, 0xFF};

static int is_valid_utf8(const uint8_t* data, size_t len) {
    size_t i = 0;
    while (i < len) {
        uint8_t byte = data[i];

        if (byte <= 0x7F) {
            i++;
        } else if ((byte & 0xE0) == 0xC0) {
            if (i + 1 >= len || (data[i+1] & 0xC0) != 0x80) return 0;
            i += 2;
        } else if ((byte & 0xF0) == 0xE0) {
            if (i + 2 >= len || (data[i+1] & 0xC0) != 0x80 || (data[i+2] & 0xC0) != 0x80) return 0;
            i += 3;
        } else if ((byte & 0xF8) == 0xF0) {
            if (i + 3 >= len || (data[i+1] & 0xC0) != 0x80 ||
                (data[i+2] & 0xC0) != 0x80 || (data[i+3] & 0xC0) != 0x80) return 0;
            i += 4;
        } else {
            return 0;
        }
    }
    return 1;
}

static float calculate_utf8_confidence(const uint8_t* data, size_t len) {
    if (len == 0) return 0.0f;

    size_t valid_sequences = 0;
    size_t total_bytes = 0;
    size_t i = 0;

    while (i < len && i < 4096) {
        uint8_t byte = data[i];

        if (byte <= 0x7F) {
            valid_sequences++;
            i++;
        } else if ((byte & 0xE0) == 0xC0) {
            if (i + 1 < len && (data[i+1] & 0xC0) == 0x80) {
                valid_sequences++;
                i += 2;
            } else {
                i++;
            }
        } else if ((byte & 0xF0) == 0xE0) {
            if (i + 2 < len && (data[i+1] & 0xC0) == 0x80 && (data[i+2] & 0xC0) == 0x80) {
                valid_sequences++;
                i += 3;
            } else {
                i++;
            }
        } else if ((byte & 0xF8) == 0xF0) {
            if (i + 3 < len && (data[i+1] & 0xC0) == 0x80 &&
                (data[i+2] & 0xC0) == 0x80 && (data[i+3] & 0xC0) == 0x80) {
                valid_sequences++;
                i += 4;
            } else {
                i++;
            }
        } else {
            i++;
        }
        total_bytes = i;
    }

    return total_bytes > 0 ? (float)valid_sequences / (float)total_bytes : 0.0f;
}

hala_status_t hala_encoding_detect(
    const uint8_t* data, size_t len,
    hala_text_encoding_t* out_encoding,
    float* out_confidence)
{
    if (!data || !out_encoding || !out_confidence) {
        return HALA_ERR_NULL_PTR;
    }

    if (len == 0) {
        *out_encoding = HALA_ENCODING_UNKNOWN;
        *out_confidence = 0.0f;
        return HALA_OK;
    }

    /* Check BOM */
    if (len >= 3 && memcmp(data, UTF8_BOM, 3) == 0) {
        *out_encoding = HALA_ENCODING_UTF8;
        *out_confidence = 1.0f;
        return HALA_OK;
    }

    if (len >= 4 && memcmp(data, UTF32_LE_BOM, 4) == 0) {
        *out_encoding = HALA_ENCODING_UTF32_LE;
        *out_confidence = 1.0f;
        return HALA_OK;
    }

    if (len >= 4 && memcmp(data, UTF32_BE_BOM, 4) == 0) {
        *out_encoding = HALA_ENCODING_UTF32_BE;
        *out_confidence = 1.0f;
        return HALA_OK;
    }

    if (len >= 2) {
        if (memcmp(data, UTF16_LE_BOM, 2) == 0) {
            *out_encoding = HALA_ENCODING_UTF16_LE;
            *out_confidence = 1.0f;
            return HALA_OK;
        }
        if (memcmp(data, UTF16_BE_BOM, 2) == 0) {
            *out_encoding = HALA_ENCODING_UTF16_BE;
            *out_confidence = 1.0f;
            return HALA_OK;
        }
    }

    /* Check if pure ASCII */
    int is_ascii = 1;
    for (size_t i = 0; i < len && i < 4096; i++) {
        if (data[i] > 0x7F) {
            is_ascii = 0;
            break;
        }
    }

    if (is_ascii) {
        *out_encoding = HALA_ENCODING_ASCII;
        *out_confidence = 1.0f;
        return HALA_OK;
    }

    /* Try UTF-8 detection */
    float utf8_conf = calculate_utf8_confidence(data, len);
    if (utf8_conf > 0.8f) {
        *out_encoding = HALA_ENCODING_UTF8;
        *out_confidence = utf8_conf;
        return HALA_OK;
    }

    /* Default to unknown */
    *out_encoding = HALA_ENCODING_UNKNOWN;
    *out_confidence = 0.0f;

    return HALA_OK;
}

hala_status_t hala_encoding_convert(
    const uint8_t* src, size_t src_len,
    hala_text_encoding_t src_encoding,
    hala_text_encoding_t dst_encoding,
    uint8_t** out_data, size_t* out_len,
    hala_ctx_t* ctx)
{
    if (!src || !out_data || !out_len) {
        return HALA_ERR_NULL_PTR;
    }

    /* Same encoding - just copy */
    if (src_encoding == dst_encoding) {
        *out_data = (uint8_t*)hala_malloc(src_len);
        if (!*out_data) return HALA_ERR_ALLOC;
        memcpy(*out_data, src, src_len);
        *out_len = src_len;
        return HALA_OK;
    }

    /* For now, only support UTF-8 as intermediate format */
    if (src_encoding != HALA_ENCODING_UTF8 && dst_encoding != HALA_ENCODING_UTF8) {
        return HALA_ERR_NOT_IMPLEMENTED;
    }

    /* Simple pass-through for ASCII/UTF-8 */
    if ((src_encoding == HALA_ENCODING_ASCII || src_encoding == HALA_ENCODING_UTF8) &&
        dst_encoding == HALA_ENCODING_UTF8) {
        *out_data = (uint8_t*)hala_malloc(src_len);
        if (!*out_data) return HALA_ERR_ALLOC;
        memcpy(*out_data, src, src_len);
        *out_len = src_len;
        return HALA_OK;
    }

    return HALA_ERR_NOT_IMPLEMENTED;
}
