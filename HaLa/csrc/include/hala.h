/**
 * hala.h - Umbrella header for the HaLa C library
 */
#ifndef HALA_H
#define HALA_H

/* 默认只暴露 Phase 1 稳定 ABI。存在符号冲突的历史 full-surface 头文件需要按需直接 include。 */

#include "hala_platform.h"
#include "hala_runtime.h"
#include "hala_abi.h"
#include "hala_error_macros.h"
#include "hala_dtype.h"
#include "hala_memory.h"
#include "hala_mempool.h"
#include "hala_container.h"
#include "hala_simd.h"
#include "hala_winsimd.h"
#include "hala_array.h"
#include "hala_ops.h"
#include "hala_dense_linalg.h"
#include "hala_linalg.h"
#include "hala_linalg_foundation.h"
#include "hala_lstsq_governance.h"
#include "hala_eigen_governance.h"
#include "hala_fft.h"
#include "hala_ode.h"
#include "hala_ode_system.h"
#include "hala_bvp.h"
#include "hala_optim.h"
#include "hala_signal.h"
#include "hala_image.h"
#include "hala_sparse.h"
#include "hala_special.h"
#include "hala_special_ext.h"
#include "hala_stats.h"
#include "hala_fem.h"
#include "hala_em.h"
#include "hala_control.h"
#include "hala_circuit.h"
#include "hala_quantum.h"
#include "hala_physics.h"
#include "hala_robotics.h"
#include "hala_parallel.h"
#include "hala_text.h"
#include "hala_bio.h"
#include "hala_simulate.h"
#include "hala_audio.h"
#include "hala_dl_full.h"
#include "hala_graph.h"
#include "hala_visualization.h"
#include "hala_gis.h"
#include "hala_robotics.h"
#include "hala_finance.h"
#include "hala_algorithms.h"
#include "hala_constants.h"
#include "hala_error_propagation.h"
#include "hala_formatbridge.h"
#include "hala_multiprecision.h"
#include "hala_quality.h"
#include "hala_series.h"
#include "hala_tutorial.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize the HaLa library.
 * Must be called before any other hala_* function.
 * Detects CPU features, sets up SIMD dispatch, initializes memory tracking.
 * Thread-safe, idempotent.
 */
HALA_EXPORT void hala_init(void);

/**
 * Shutdown the HaLa library.
 * Frees internal resources. Optional but recommended.
 */
HALA_EXPORT void hala_shutdown(void);

/**
 * Get library version string.
 */
HALA_EXPORT const char* hala_version(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_H */
