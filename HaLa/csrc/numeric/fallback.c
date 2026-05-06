/**
 * fallback.c - Precision fallback and degradation strategy
 * Topic 18. Pure C11.
 */
#define HALA_BUILDING
#include "../include/hala_fallback.h"
#include <string.h>
#include <stdint.h>

hala_status_t hala_fb_chain_init(hala_fb_chain_t* chain) {
    if (!chain) return HALA_ERR_NULL_PTR;
    memset(chain, 0, sizeof(*chain));
    return HALA_OK;
}

hala_status_t hala_fb_chain_add(hala_fb_chain_t* chain, const char* name,
                                 hala_fb_impl_t impl, int32_t priority) {
    if (!chain || !impl) return HALA_ERR_NULL_PTR;
    if (chain->count >= HALA_FB_MAX_IMPLS) return HALA_ERR_INVALID_ARG;
    hala_fb_entry_t* e = &chain->entries[chain->count++];
    e->name = name;
    e->impl = impl;
    e->priority = priority;
    e->enabled = 1;
    return HALA_OK;
}

hala_status_t hala_fb_try(hala_fb_chain_t* chain, const double* input, int32_t n,
                            double* output, hala_fb_result_t* result) {
    if (!chain || !input || !output || !result) return HALA_ERR_NULL_PTR;
    memset(result, 0, sizeof(*result));

    for (uint32_t i = 0; i < chain->count; i++) {
        if (!chain->entries[i].enabled) continue;
        hala_status_t st = chain->entries[i].impl(input, n, output);
        if (st == HALA_OK) {
            result->impl_used = chain->entries[i].name;
            result->impl_index = (int32_t)i;
            result->degraded = (i > 0) ? 1 : 0;
            result->success = 1;
            return HALA_OK;
        }
    }
    result->success = 0;
    return HALA_ERR_CONVERGENCE;
}

/* Sort chain by priority (lower = higher priority) */
hala_status_t hala_fb_chain_sort(hala_fb_chain_t* chain) {
    if (!chain) return HALA_ERR_NULL_PTR;
    for (uint32_t i = 0; i < chain->count; i++)
        for (uint32_t j = i + 1; j < chain->count; j++)
            if (chain->entries[j].priority < chain->entries[i].priority) {
                hala_fb_entry_t tmp = chain->entries[i];
                chain->entries[i] = chain->entries[j];
                chain->entries[j] = tmp;
            }
    return HALA_OK;
}

/* Disable an implementation by name */
hala_status_t hala_fb_chain_disable(hala_fb_chain_t* chain, const char* name) {
    if (!chain || !name) return HALA_ERR_NULL_PTR;
    for (uint32_t i = 0; i < chain->count; i++) {
        const char* a = chain->entries[i].name;
        const char* b = name;
        int match = 1;
        while (*a && *b) { if (*a++ != *b++) { match = 0; break; } }
        if (match && *a == 0 && *b == 0) {
            chain->entries[i].enabled = 0;
            return HALA_OK;
        }
    }
    return HALA_ERR_INVALID_ARG;
}

/* Enable an implementation by name */
hala_status_t hala_fb_chain_enable(hala_fb_chain_t* chain, const char* name) {
    if (!chain || !name) return HALA_ERR_NULL_PTR;
    for (uint32_t i = 0; i < chain->count; i++) {
        const char* a = chain->entries[i].name;
        const char* b = name;
        int match = 1;
        while (*a && *b) { if (*a++ != *b++) { match = 0; break; } }
        if (match && *a == 0 && *b == 0) {
            chain->entries[i].enabled = 1;
            return HALA_OK;
        }
    }
    return HALA_ERR_INVALID_ARG;
}

/* Try with validation: run primary, if result looks bad try fallback */
hala_status_t hala_fb_try_validated(hala_fb_chain_t* chain,
                                      const double* input, int32_t n,
                                      double* output,
                                      int32_t (*validator)(const double*, int32_t),
                                      hala_fb_result_t* result) {
    if (!chain || !input || !output || !result) return HALA_ERR_NULL_PTR;
    memset(result, 0, sizeof(*result));

    for (uint32_t i = 0; i < chain->count; i++) {
        if (!chain->entries[i].enabled) continue;
        hala_status_t st = chain->entries[i].impl(input, n, output);
        if (st != HALA_OK) continue;

        /* Validate output if validator provided */
        int valid = 1;
        if (validator) valid = validator(output, n);

        if (valid) {
            result->impl_used = chain->entries[i].name;
            result->impl_index = (int32_t)i;
            result->degraded = (i > 0) ? 1 : 0;
            result->success = 1;
            return HALA_OK;
        }
        /* Output invalid, try next implementation */
    }
    result->success = 0;
    return HALA_ERR_CONVERGENCE;
}
