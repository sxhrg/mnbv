/**
 * env_base.h - RL Environment Base Classes
 *
 * OpenAI Gym compatible interface for RL environments
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_ENV_BASE_H
#define HALA_RL_ENV_BASE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Space types */
typedef enum {
    HALA_SPACE_DISCRETE,
    HALA_SPACE_BOX,
    HALA_SPACE_MULTI_DISCRETE,
    HALA_SPACE_MULTI_BINARY,
    HALA_SPACE_TUPLE,
    HALA_SPACE_DICT
} hala_space_type_t;

/* Space definition */
typedef struct {
    hala_space_type_t type;
    int32_t* shape;
    int32_t ndim;
    double* low;
    double* high;
    int32_t n;  /* For discrete spaces */
    void* data; /* Additional space-specific data */
} hala_space_t;

/* Array structure for observations/actions */
typedef struct {
    double* data;
    int32_t* shape;
    int32_t ndim;
    int32_t size;
} hala_array_t;

/* Step result */
typedef struct {
    hala_array_t* observation;
    double reward;
    bool done;
    bool truncated;
    void* info;
} hala_step_result_t;

/* Environment interface */
typedef struct hala_env {
    void* state;
    hala_space_t* observation_space;
    hala_space_t* action_space;

    /* Virtual functions */
    hala_array_t* (*reset)(struct hala_env* env, uint64_t seed);
    hala_step_result_t* (*step)(struct hala_env* env, hala_array_t* action);
    void (*render)(struct hala_env* env);
    void (*close)(struct hala_env* env);
    hala_array_t* (*sample_action)(struct hala_env* env);
    void (*seed)(struct hala_env* env, uint64_t seed);
} hala_env_t;

/* Space creation */
hala_space_t* hala_space_discrete_create(int32_t n);
hala_space_t* hala_space_box_create(double* low, double* high, int32_t* shape, int32_t ndim);
hala_space_t* hala_space_multi_discrete_create(int32_t* nvec, int32_t n);
void hala_space_destroy(hala_space_t* space);

/* Array operations */
hala_array_t* hala_array_create(int32_t* shape, int32_t ndim);
hala_array_t* hala_array_zeros(int32_t* shape, int32_t ndim);
hala_array_t* hala_array_ones(int32_t* shape, int32_t ndim);
hala_array_t* hala_array_copy(const hala_array_t* src);
void hala_array_destroy(hala_array_t* array);

/* Space sampling */
hala_array_t* hala_space_sample(hala_space_t* space, uint64_t* seed);
bool hala_space_contains(hala_space_t* space, hala_array_t* x);

/* Step result */
hala_step_result_t* hala_step_result_create(void);
void hala_step_result_destroy(hala_step_result_t* result);

/* Random number generation */
double hala_random_uniform(uint64_t* seed);
double hala_random_normal(uint64_t* seed, double mean, double std);
int32_t hala_random_int(uint64_t* seed, int32_t low, int32_t high);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_ENV_BASE_H */
