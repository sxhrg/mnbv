/**
 * hala_tutorial.h - Numeric tutorial catalog and teaching templates
 *
 * Frozen objects: tutorial entry catalog, category routing, difficulty bands.
 */
#pragma once
#ifndef HALA_TUTORIAL_H
#define HALA_TUTORIAL_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char* name;
    const char* category;
    const char* description;
    int32_t     difficulty;
    double      reference_value;
} hala_tutorial_entry_t;

HALA_EXPORT int32_t hala_tutorial_count(void);
HALA_EXPORT int32_t hala_tutorial_find(const char* name);
HALA_EXPORT const hala_tutorial_entry_t* hala_tutorial_entry(int32_t index);
HALA_EXPORT const char* hala_tutorial_name(int32_t index);
HALA_EXPORT const char* hala_tutorial_category(int32_t index);
HALA_EXPORT const char* hala_tutorial_description(int32_t index);
HALA_EXPORT double hala_tutorial_reference(int32_t index);
HALA_EXPORT int32_t hala_tutorial_difficulty(int32_t index);

#ifdef __cplusplus
}
#endif

#endif /* HALA_TUTORIAL_H */
