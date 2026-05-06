#ifndef HALA_AUTOSELECT_H
#define HALA_AUTOSELECT_H

#include <stddef.h>
#include <stdint.h>

#include "hala_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HALA_API
#define HALA_API HALA_EXPORT
#endif

typedef enum HalaProblemType {
    HALA_PROB_ROOT_FINDING = 0,
    HALA_PROB_INTEGRATION = 1,
    HALA_PROB_ODE = 2,
    HALA_PROB_INTERPOLATION = 3,
    HALA_PROB_OPTIMIZATION = 4
} HalaProblemType;

typedef enum HalaSmoothnessClass {
    HALA_SMOOTH_ANALYTIC = 0,
    HALA_SMOOTH_C_INF = 1,
    HALA_SMOOTH_C_K = 2,
    HALA_SMOOTH_LIPSCHITZ = 3,
    HALA_SMOOTH_DISCONTINUOUS = 4
} HalaSmoothnessClass;

typedef struct HalaProblemParams {
    HalaProblemType type;
    int dimension;
    double domain_lo;
    double domain_hi;
    double tol;
    int is_stiff;
    HalaSmoothnessClass smoothness;
    int has_singularities;
    int is_periodic;
    double budget_ms;
} HalaProblemParams;

typedef struct HalaAlgorithmCandidate {
    const char* name;
    const char* family;
    double expected_cost;
    double expected_accuracy;
    double score;
    int rank;
    const char* constraints;
    const char* notes;
} HalaAlgorithmCandidate;

typedef struct HalaAutoSelectReport {
    HalaAlgorithmCandidate* candidates;
    size_t n_candidates;
    int best_index;
    const char* reasoning;
    HalaProblemParams problem;
} HalaAutoSelectReport;

HALA_API HalaProblemParams hala_problem_params_default(HalaProblemType type);

HALA_API HalaAutoSelectReport* hala_autoselect_report_new(size_t capacity);
HALA_API void hala_autoselect_report_free(HalaAutoSelectReport* report);

HALA_API int hala_auto_select(const HalaProblemParams* params,
                              HalaAutoSelectReport* out);

HALA_API const char* hala_best_algorithm(const HalaProblemParams* params);

HALA_API double hala_score_candidate(const char* algo_name,
                                     const HalaProblemParams* params);

HALA_API int hala_autoselect_report_str(const HalaAutoSelectReport* report,
                                        char* buf,
                                        int buf_size);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUTOSELECT_H */
