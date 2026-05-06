/**
 * hala_optim_io.h - Optimization problem format I/O
 *
 * Provides import/export for standard optimization file formats:
 * - MPS (Mathematical Programming System)
 * - LP (CPLEX LP format)
 * - JSON (custom format)
 * - AMPL .nl format
 */
#ifndef HALA_OPTIM_IO_H
#define HALA_OPTIM_IO_H

#include "hala_optim_base.h"
#include "hala_lp.h"
#include "hala_qp.h"
#include "hala_mip.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * MPS format I/O
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * Read LP/MIP model from MPS file
 */
HALA_EXPORT hala_lp_model_t* hala_read_mps(const char* filename, hala_status_t* status);

/**
 * Write LP/MIP model to MPS file
 */
HALA_EXPORT hala_status_t hala_write_mps(
    const hala_lp_model_t* model,
    const char*            filename
);

/**
 * Read MIP model from MPS file
 */
HALA_EXPORT hala_mip_model_t* hala_read_mps_mip(const char* filename, hala_status_t* status);

/**
 * Write MIP model to MPS file
 */
HALA_EXPORT hala_status_t hala_write_mps_mip(
    const hala_mip_model_t* model,
    const char*             filename
);

/* ═══════════════════════════════════════════════════════════════════════════
 * LP format I/O (CPLEX LP format)
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * Read LP model from LP file
 */
HALA_EXPORT hala_lp_model_t* hala_read_lp(const char* filename, hala_status_t* status);

/**
 * Write LP model to LP file
 */
HALA_EXPORT hala_status_t hala_write_lp(
    const hala_lp_model_t* model,
    const char*            filename
);

/* ═══════════════════════════════════════════════════════════════════════════
 * JSON format I/O
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * Read LP model from JSON file
 */
HALA_EXPORT hala_lp_model_t* hala_read_json_lp(const char* filename, hala_status_t* status);

/**
 * Write LP model to JSON file
 */
HALA_EXPORT hala_status_t hala_write_json_lp(
    const hala_lp_model_t* model,
    const char*            filename
);

/**
 * Read QP model from JSON file
 */
HALA_EXPORT hala_qp_model_t* hala_read_json_qp(const char* filename, hala_status_t* status);

/**
 * Write QP model to JSON file
 */
HALA_EXPORT hala_status_t hala_write_json_qp(
    const hala_qp_model_t* model,
    const char*            filename
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Solution I/O
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * Write LP solution to file
 */
HALA_EXPORT hala_status_t hala_write_lp_solution(
    const hala_lp_model_t*  model,
    const hala_solve_result_t* result,
    const char*             filename
);

/**
 * Write QP solution to file
 */
HALA_EXPORT hala_status_t hala_write_qp_solution(
    const hala_qp_model_t*  model,
    const hala_qp_result_t* result,
    const char*             filename
);

/**
 * Write MIP solution to file
 */
HALA_EXPORT hala_status_t hala_write_mip_solution(
    const hala_mip_model_t*  model,
    const hala_mip_result_t* result,
    const char*              filename
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Format conversion utilities
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * Convert LP model to sparse format
 */
HALA_EXPORT hala_status_t hala_lp_densify(hala_lp_model_t* model);
HALA_EXPORT hala_status_t hala_lp_sparsify(hala_lp_model_t* model, double tol);

/**
 * Convert QP model to sparse format
 */
HALA_EXPORT hala_status_t hala_qp_densify(hala_qp_model_t* model);
HALA_EXPORT hala_status_t hala_qp_sparsify(hala_qp_model_t* model, double tol);

/**
 * Extract LP relaxation from MIP model
 */
HALA_EXPORT hala_lp_model_t* hala_mip_get_lp_relaxation(const hala_mip_model_t* mip_model);

#ifdef __cplusplus
}
#endif

#endif /* HALA_OPTIM_IO_H */
