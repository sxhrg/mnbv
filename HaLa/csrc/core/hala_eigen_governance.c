/**
 * hala_eigen_governance.c - Eigenvalue Governance Implementation
 *
 * Document: HaLa-PLAN-04, Topic 03
 * Implements: spectral object, convergence trace, eigensubspace,
 *             residual audit, and high-level eigen analysis.
 */
#define HALA_BUILDING
#include "hala_eigen_governance.h"
#include "hala_linalg.h"
#include "hala_memory.h"

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <float.h>

/* ================================================================
 *  1. Spectral Object
 * ================================================================ */

HALA_EXPORT void hala_spectral_object_free(hala_spectral_object_t* obj) {
    if (!obj) return;
    if (obj->entries) hala_free(obj->entries);
    if (obj->eigenvectors.data && (obj->eigenvectors.flags & HALA_TFLAG_OWNS_DATA))
        hala_free(obj->eigenvectors.data);
    memset(obj, 0, sizeof(*obj));
}

HALA_EXPORT void hala_spectral_object_fprint(const hala_spectral_object_t* obj) {
    if (!obj) return;
    fprintf(stderr, "Spectral[%lld] status=%d sym=%d radius=%.4e gap=%.4e\n",
            (long long)obj->n, (int)obj->status,
            (int)obj->is_symmetric, obj->spectral_radius, obj->spectral_gap);
    for (int32_t i = 0; i < obj->n_eigenvalues && i < 10; i++) {
        const hala_spectral_entry_t* e = &obj->entries[i];
        fprintf(stderr, "  [%d] %.6e + %.6ei  |%.4e| cond=%.2e res=%.2e mult=%d\n",
                i, e->re, e->im, e->abs_value,
                e->cond_number, e->residual_norm, e->algebraic_mult);
    }
    if (obj->n_eigenvalues > 10)
        fprintf(stderr, "  ... (%d more)\n", obj->n_eigenvalues - 10);
}

/* ================================================================
 *  2. Convergence Trace
 * ================================================================ */

HALA_EXPORT hala_convergence_trace_t hala_convergence_trace_create(int32_t capacity) {
    hala_convergence_trace_t t;
    memset(&t, 0, sizeof(t));
    if (capacity > 0) {
        t.steps = (hala_convergence_step_t*)hala_calloc(
            (size_t)capacity, sizeof(hala_convergence_step_t));
        t.capacity = t.steps ? capacity : 0;
    }
    return t;
}

HALA_EXPORT void hala_convergence_trace_append(
    hala_convergence_trace_t* trace,
    const hala_convergence_step_t* step)
{
    if (!trace || !step) return;
    if (trace->n_steps_recorded >= trace->capacity) {
        /* Grow capacity */
        int32_t new_cap = trace->capacity > 0 ? trace->capacity * 2 : 64;
        hala_convergence_step_t* new_steps = (hala_convergence_step_t*)hala_calloc(
            (size_t)new_cap, sizeof(hala_convergence_step_t));
        if (!new_steps) return;
        if (trace->steps && trace->n_steps_recorded > 0) {
            memcpy(new_steps, trace->steps,
                   (size_t)trace->n_steps_recorded * sizeof(hala_convergence_step_t));
        }
        if (trace->steps) hala_free(trace->steps);
        trace->steps = new_steps;
        trace->capacity = new_cap;
    }
    trace->steps[trace->n_steps_recorded++] = *step;
    trace->total_iterations = step->iteration;
}

HALA_EXPORT void hala_convergence_trace_free(hala_convergence_trace_t* trace) {
    if (!trace) return;
    if (trace->steps) hala_free(trace->steps);
    memset(trace, 0, sizeof(*trace));
}

HALA_EXPORT void hala_convergence_trace_fprint(const hala_convergence_trace_t* trace) {
    if (!trace) return;
    fprintf(stderr, "Convergence: %d iters, converged=%d, final_res=%.4e, flops=%.2e\n",
            trace->total_iterations, (int)trace->converged,
            trace->final_residual, trace->elapsed_flops);
    int32_t show = trace->n_steps_recorded < 5 ? trace->n_steps_recorded : 5;
    for (int32_t i = 0; i < show; i++) {
        const hala_convergence_step_t* s = &trace->steps[i];
        fprintf(stderr, "  [%d] converged=%d offdiag=%.4e shift=%.4e res=%.4e\n",
                s->iteration, s->n_converged, s->max_offdiag,
                s->shift_value, s->residual_norm);
    }
    if (trace->n_steps_recorded > 5)
        fprintf(stderr, "  ... (%d more steps)\n", trace->n_steps_recorded - 5);
}

/* ================================================================
 *  3. Eigensubspace Descriptor
 * ================================================================ */

HALA_EXPORT void hala_eigensubspace_free(hala_eigensubspace_t* sub) {
    if (!sub) return;
    if (sub->basis.data && (sub->basis.flags & HALA_TFLAG_OWNS_DATA))
        hala_free(sub->basis.data);
    if (sub->eigenvalues_re) hala_free(sub->eigenvalues_re);
    if (sub->eigenvalues_im) hala_free(sub->eigenvalues_im);
    memset(sub, 0, sizeof(*sub));
}

/* ================================================================
 *  4. Residual Audit Package
 * ================================================================ */

HALA_EXPORT hala_residual_audit_t hala_residual_audit_compute(
    const hala_dense_desc_t* A,
    const double* eig_re,
    const double* eig_im,
    const hala_dense_desc_t* V,
    int32_t n_eig,
    double threshold)
{
    hala_residual_audit_t audit;
    memset(&audit, 0, sizeof(audit));

    if (!A || !A->data || !eig_re || !V || !V->data || n_eig <= 0) {
        return audit;
    }

    int64_t n = A->shape[0];
    audit.n = n;
    audit.n_eigenvalues = n_eig;

    /* Compute ||A||_F for normalization */
    double a_norm_sq = 0.0;
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            int64_t idx[2] = {i, j};
            double* p = (double*)hala_dense_desc_ptr_at(A, idx);
            if (p) a_norm_sq += (*p) * (*p);
        }
    }
    audit.matrix_norm = sqrt(a_norm_sq);

    /* Default threshold: n * eps * ||A||_F */
    if (threshold <= 0.0)
        threshold = (double)n * 2.2204460492503131e-16 * audit.matrix_norm;
    audit.threshold = threshold;

    /* Allocate residual arrays */
    audit.residuals = (double*)hala_calloc((size_t)n_eig, sizeof(double));
    audit.relative_residuals = (double*)hala_calloc((size_t)n_eig, sizeof(double));
    if (!audit.residuals || !audit.relative_residuals) {
        if (audit.residuals) hala_free(audit.residuals);
        if (audit.relative_residuals) hala_free(audit.relative_residuals);
        memset(&audit, 0, sizeof(audit));
        return audit;
    }

    audit.max_residual = 0.0;
    audit.max_relative = 0.0;
    audit.passed = true;

    /* For each eigenvalue, compute ||Av - lambda*v||_2 */
    double* Av = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!Av) {
        hala_residual_audit_free(&audit);
        return audit;
    }

    for (int32_t k = 0; k < n_eig; k++) {
        double lambda_re = eig_re[k];
        double lambda_im = eig_im ? eig_im[k] : 0.0;

        /* Get eigenvector column k from V */
        double v_norm_sq = 0.0;
        double res_sq = 0.0;

        /* Compute Av (real part only for now) */
        for (int64_t i = 0; i < n; i++) {
            double sum = 0.0;
            for (int64_t j = 0; j < n; j++) {
                int64_t idx_a[2] = {i, j};
                int64_t idx_v[2] = {j, k};
                double* pa = (double*)hala_dense_desc_ptr_at(A, idx_a);
                double* pv = (double*)hala_dense_desc_ptr_at(V, idx_v);
                if (pa && pv) sum += (*pa) * (*pv);
            }
            Av[i] = sum;
        }

        /* Compute ||Av - lambda*v||_2 and ||v||_2 */
        for (int64_t i = 0; i < n; i++) {
            int64_t idx_v[2] = {i, k};
            double* pv = (double*)hala_dense_desc_ptr_at(V, idx_v);
            double vi = pv ? *pv : 0.0;
            v_norm_sq += vi * vi;

            /* For real eigenvalues: residual = Av - lambda*v */
            /* For complex: approximate with real part */
            double diff = Av[i] - lambda_re * vi;
            res_sq += diff * diff;
        }

        double res_norm = sqrt(res_sq);
        double v_norm = sqrt(v_norm_sq);
        double rel_res = (audit.matrix_norm * v_norm > 1e-300) ?
                         res_norm / (audit.matrix_norm * v_norm) : res_norm;

        audit.residuals[k] = res_norm;
        audit.relative_residuals[k] = rel_res;

        if (res_norm > audit.max_residual) audit.max_residual = res_norm;
        if (rel_res > audit.max_relative) audit.max_relative = rel_res;
        if (res_norm > threshold) audit.passed = false;
    }

    hala_free(Av);
    return audit;
}

HALA_EXPORT void hala_residual_audit_free(hala_residual_audit_t* audit) {
    if (!audit) return;
    if (audit->residuals) hala_free(audit->residuals);
    if (audit->relative_residuals) hala_free(audit->relative_residuals);
    memset(audit, 0, sizeof(*audit));
}

HALA_EXPORT void hala_residual_audit_fprint(const hala_residual_audit_t* audit) {
    if (!audit) return;
    fprintf(stderr, "Residual Audit: n=%lld, n_eig=%d, ||A||=%.4e, threshold=%.4e\n",
            (long long)audit->n, audit->n_eigenvalues,
            audit->matrix_norm, audit->threshold);
    fprintf(stderr, "  max_abs=%.4e, max_rel=%.4e, passed=%s\n",
            audit->max_residual, audit->max_relative,
            audit->passed ? "YES" : "NO");
}

/* ================================================================
 *  5. High-Level Eigenvalue Analysis
 * ================================================================ */

/* Bridge helper (same as in hala_dense_linalg.c) */
static hala_array_t* eigen_desc_to_array(const hala_dense_desc_t* desc) {
    if (!desc || !desc->data || desc->ndim != 2) return NULL;
    int64_t m = desc->shape[0], n = desc->shape[1];
    hala_array_t* arr = hala_array_zeros(desc->ndim, desc->shape, HALA_F64);
    if (!arr) return NULL;
    if (desc->scalar_type == HALA_SCALAR_F64 &&
        desc->layout == HALA_LAYOUT_ROW_MAJOR &&
        (desc->flags & HALA_TFLAG_CONTIGUOUS)) {
        memcpy(arr->data, desc->data, (size_t)(m * n) * sizeof(double));
    } else {
        for (int64_t i = 0; i < m * n; i++) {
            int64_t indices[2] = {i / n, i % n};
            if (desc->scalar_type == HALA_SCALAR_F64) {
                double* p = (double*)hala_dense_desc_ptr_at(desc, indices);
                hala_array_set_f64(arr, i, p ? *p : 0.0);
            } else if (desc->scalar_type == HALA_SCALAR_F32) {
                float* p = (float*)hala_dense_desc_ptr_at(desc, indices);
                hala_array_set_f64(arr, i, p ? (double)*p : 0.0);
            }
        }
    }
    return arr;
}

static hala_dense_desc_t eigen_alloc_desc_f64(int32_t ndim, const int64_t* shape) {
    hala_dense_desc_t d;
    memset(&d, 0, sizeof(d));
    d.ndim = ndim;
    d.scalar_type = HALA_SCALAR_F64;
    d.elem_size = sizeof(double);
    d.layout = HALA_LAYOUT_ROW_MAJOR;
    d.device_kind = HALA_DEVICE_CPU;
    d.device_id = -1;
    d.flags = HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_WRITEABLE | HALA_TFLAG_OWNS_DATA;
    int64_t total = 1;
    for (int32_t i = 0; i < ndim; i++) {
        d.shape[i] = shape[i];
        total *= shape[i];
    }
    d.numel = total;
    for (int32_t i = ndim - 1; i >= 0; i--) {
        d.strides[i] = (i == ndim - 1) ? (int64_t)sizeof(double) :
                        d.strides[i + 1] * shape[i + 1];
    }
    d.data = hala_calloc((size_t)total, sizeof(double));
    return d;
}

HALA_EXPORT hala_spectral_object_t hala_eigen_analyze(
    const hala_dense_desc_t* A,
    const hala_workspace_t* ws)
{
    hala_spectral_object_t obj;
    memset(&obj, 0, sizeof(obj));
    (void)ws;

    if (!A || !A->data || A->ndim != 2 || A->shape[0] != A->shape[1]) {
        obj.status = HALA_ERR_INVALID_ARG;
        return obj;
    }

    int64_t n = A->shape[0];
    obj.n = n;
    obj.input_props = hala_mat_detect_props(A, 0.0);
    obj.is_symmetric = HALA_MAT_HAS(obj.input_props, HALA_MAT_SYMMETRIC);

    /* Perform eigendecomposition via governance bridge */
    hala_array_t* arr = eigen_desc_to_array(A);
    if (!arr) { obj.status = HALA_ERR_ALLOC; return obj; }

    hala_eig_result_t eig = hala_eig(arr);
    hala_array_decref(arr);

    if (!eig.values) {
        hala_eig_free(&eig);
        obj.status = HALA_ERR_CONVERGENCE;
        return obj;
    }

    /* Build spectral entries */
    obj.n_eigenvalues = (int32_t)n;
    obj.entries = (hala_spectral_entry_t*)hala_calloc(
        (size_t)n, sizeof(hala_spectral_entry_t));
    if (!obj.entries) {
        hala_eig_free(&eig);
        obj.status = HALA_ERR_ALLOC;
        return obj;
    }

    double max_abs = 0.0;
    for (int32_t i = 0; i < (int32_t)n; i++) {
        hala_spectral_entry_t* e = &obj.entries[i];
        e->re = hala_array_get_f64(eig.values, i);
        e->im = 0.0; /* symmetric path: all real */
        e->abs_value = fabs(e->re);
        e->algebraic_mult = 1;
        e->geometric_mult = 1;
        e->pair_index = -1;

        if (e->abs_value > max_abs) max_abs = e->abs_value;

        /* Classification */
        if (fabs(e->re) < 1e-14 * max_abs && fabs(e->im) < 1e-14)
            e->classification = HALA_EIG_ZERO;
        else if (fabs(e->im) > 1e-14)
            e->classification = HALA_EIG_COMPLEX_PAIR;
        else
            e->classification = HALA_EIG_REAL_SIMPLE;
    }

    obj.spectral_radius = max_abs;
    if (n >= 2) {
        /* Sort abs values to find gap */
        double first = 0.0, second = 0.0;
        for (int32_t i = 0; i < (int32_t)n; i++) {
            double a = obj.entries[i].abs_value;
            if (a > first) { second = first; first = a; }
            else if (a > second) { second = a; }
        }
        obj.spectral_gap = first - second;
    }

    /* Copy eigenvectors into governance desc */
    if (eig.vectors) {
        int64_t shape2[2] = {n, n};
        obj.eigenvectors = eigen_alloc_desc_f64(2, shape2);
        if (obj.eigenvectors.data) {
            memcpy(obj.eigenvectors.data, eig.vectors->data,
                   (size_t)(n * n) * sizeof(double));
        }
    }

    /* Compute per-eigenvalue residuals */
    if (obj.eigenvectors.data) {
        double* eig_re_arr = (double*)hala_alloc((size_t)n * sizeof(double));
        double* eig_im_arr = (double*)hala_calloc((size_t)n, sizeof(double));
        if (eig_re_arr && eig_im_arr) {
            for (int32_t i = 0; i < (int32_t)n; i++) {
                eig_re_arr[i] = obj.entries[i].re;
                eig_im_arr[i] = obj.entries[i].im;
            }

            hala_residual_audit_t audit = hala_residual_audit_compute(
                A, eig_re_arr, eig_im_arr, &obj.eigenvectors, (int32_t)n, 0.0);

            /* Copy residuals into spectral entries */
            if (audit.residuals) {
                for (int32_t i = 0; i < (int32_t)n; i++)
                    obj.entries[i].residual_norm = audit.residuals[i];
            }

            hala_residual_audit_free(&audit);
        }
        if (eig_re_arr) hala_free(eig_re_arr);
        if (eig_im_arr) hala_free(eig_im_arr);
    }

    hala_eig_free(&eig);
    obj.status = HALA_OK;
    return obj;
}
