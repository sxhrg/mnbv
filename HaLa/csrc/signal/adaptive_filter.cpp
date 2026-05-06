/**
 * adaptive_filter.cpp - Adaptive filtering algorithms for HaLa
 *
 * Implements:
 *   - LMS (Least Mean Squares)
 *   - NLMS (Normalized LMS)
 *   - RLS (Recursive Least Squares)
 *   - Kalman filter
 *   - Particle filter
 *   - Adaptive noise cancellation
 */

#define HALA_BUILDING
#include "../include/hala_signal.h"
#include "../include/hala_array.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ═══════════════════════════════════════════════════════════════════
 * LMS (Least Mean Squares) Filter
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t order;           // Filter order
    double mu;               // Step size
    double* weights;         // Filter coefficients [order]
    double* buffer;          // Input buffer [order]
    int32_t buffer_idx;      // Circular buffer index
} hala_lms_state_t;

HALA_EXPORT hala_lms_state_t* hala_lms_create(int32_t order, double mu) {
    if (order <= 0 || mu <= 0.0) return NULL;

    hala_lms_state_t* state = (hala_lms_state_t*)hala_alloc(sizeof(hala_lms_state_t));
    if (!state) return NULL;

    state->order = order;
    state->mu = mu;
    state->buffer_idx = 0;

    state->weights = (double*)hala_alloc(order * sizeof(double));
    state->buffer = (double*)hala_alloc(order * sizeof(double));

    if (!state->weights || !state->buffer) {
        hala_free(state->weights);
        hala_free(state->buffer);
        hala_free(state);
        return NULL;
    }

    memset(state->weights, 0, order * sizeof(double));
    memset(state->buffer, 0, order * sizeof(double));

    return state;
}

HALA_EXPORT void hala_lms_destroy(hala_lms_state_t* state) {
    if (!state) return;
    hala_free(state->weights);
    hala_free(state->buffer);
    hala_free(state);
}

HALA_EXPORT double hala_lms_step(hala_lms_state_t* state, double input, double desired) {
    if (!state) return 0.0;

    // Update circular buffer
    state->buffer[state->buffer_idx] = input;
    state->buffer_idx = (state->buffer_idx + 1) % state->order;

    // Compute filter output
    double output = 0.0;
    int idx = state->buffer_idx;
    for (int32_t i = 0; i < state->order; i++) {
        idx = (idx - 1 + state->order) % state->order;
        output += state->weights[i] * state->buffer[idx];
    }

    // Compute error
    double error = desired - output;

    // Update weights: w(n+1) = w(n) + mu * e(n) * x(n)
    idx = state->buffer_idx;
    for (int32_t i = 0; i < state->order; i++) {
        idx = (idx - 1 + state->order) % state->order;
        state->weights[i] += state->mu * error * state->buffer[idx];
    }

    return output;
}

HALA_EXPORT hala_array_t* hala_lms_filter(
    const hala_array_t* input,
    const hala_array_t* desired,
    int32_t order,
    double mu)
{
    if (!input || !desired || input->size != desired->size) return NULL;

    hala_lms_state_t* state = hala_lms_create(order, mu);
    if (!state) return NULL;

    int64_t n = input->size;
    hala_array_t* output = hala_array_empty(input->ndim, input->shape, HALA_F64);
    if (!output) {
        hala_lms_destroy(state);
        return NULL;
    }

    double* out_data = (double*)output->data;

    for (int64_t i = 0; i < n; i++) {
        double x = hala_array_get_f64(input, i);
        double d = hala_array_get_f64(desired, i);
        out_data[i] = hala_lms_step(state, x, d);
    }

    hala_lms_destroy(state);
    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * NLMS (Normalized LMS) Filter
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t order;
    double mu;
    double epsilon;          // Regularization parameter
    double* weights;
    double* buffer;
    int32_t buffer_idx;
} hala_nlms_state_t;

HALA_EXPORT hala_nlms_state_t* hala_nlms_create(int32_t order, double mu, double epsilon) {
    if (order <= 0 || mu <= 0.0) return NULL;

    hala_nlms_state_t* state = (hala_nlms_state_t*)hala_alloc(sizeof(hala_nlms_state_t));
    if (!state) return NULL;

    state->order = order;
    state->mu = mu;
    state->epsilon = (epsilon > 0.0) ? epsilon : 1e-6;
    state->buffer_idx = 0;

    state->weights = (double*)hala_alloc(order * sizeof(double));
    state->buffer = (double*)hala_alloc(order * sizeof(double));

    if (!state->weights || !state->buffer) {
        hala_free(state->weights);
        hala_free(state->buffer);
        hala_free(state);
        return NULL;
    }

    memset(state->weights, 0, order * sizeof(double));
    memset(state->buffer, 0, order * sizeof(double));

    return state;
}

HALA_EXPORT void hala_nlms_destroy(hala_nlms_state_t* state) {
    if (!state) return;
    hala_free(state->weights);
    hala_free(state->buffer);
    hala_free(state);
}

HALA_EXPORT double hala_nlms_step(hala_nlms_state_t* state, double input, double desired) {
    if (!state) return 0.0;

    // Update buffer
    state->buffer[state->buffer_idx] = input;
    state->buffer_idx = (state->buffer_idx + 1) % state->order;

    // Compute output and input power
    double output = 0.0;
    double power = state->epsilon;
    int idx = state->buffer_idx;

    for (int32_t i = 0; i < state->order; i++) {
        idx = (idx - 1 + state->order) % state->order;
        double x = state->buffer[idx];
        output += state->weights[i] * x;
        power += x * x;
    }

    double error = desired - output;

    // Normalized update: w(n+1) = w(n) + (mu / ||x||²) * e(n) * x(n)
    double step = state->mu * error / power;
    idx = state->buffer_idx;

    for (int32_t i = 0; i < state->order; i++) {
        idx = (idx - 1 + state->order) % state->order;
        state->weights[i] += step * state->buffer[idx];
    }

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * RLS (Recursive Least Squares) Filter
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t order;
    double lambda;           // Forgetting factor (0 < lambda <= 1)
    double delta;            // Initialization parameter
    double* weights;         // Filter coefficients [order]
    double* P;               // Inverse correlation matrix [order x order]
    double* buffer;          // Input buffer [order]
    int32_t buffer_idx;
} hala_rls_state_t;

HALA_EXPORT hala_rls_state_t* hala_rls_create(int32_t order, double lambda, double delta) {
    if (order <= 0 || lambda <= 0.0 || lambda > 1.0) return NULL;

    hala_rls_state_t* state = (hala_rls_state_t*)hala_alloc(sizeof(hala_rls_state_t));
    if (!state) return NULL;

    state->order = order;
    state->lambda = lambda;
    state->delta = (delta > 0.0) ? delta : 1.0;
    state->buffer_idx = 0;

    state->weights = (double*)hala_alloc(order * sizeof(double));
    state->P = (double*)hala_alloc(order * order * sizeof(double));
    state->buffer = (double*)hala_alloc(order * sizeof(double));

    if (!state->weights || !state->P || !state->buffer) {
        hala_free(state->weights);
        hala_free(state->P);
        hala_free(state->buffer);
        hala_free(state);
        return NULL;
    }

    memset(state->weights, 0, order * sizeof(double));
    memset(state->buffer, 0, order * sizeof(double));

    // Initialize P = (1/delta) * I
    memset(state->P, 0, order * order * sizeof(double));
    for (int32_t i = 0; i < order; i++) {
        state->P[i * order + i] = 1.0 / state->delta;
    }

    return state;
}

HALA_EXPORT void hala_rls_destroy(hala_rls_state_t* state) {
    if (!state) return;
    hala_free(state->weights);
    hala_free(state->P);
    hala_free(state->buffer);
    hala_free(state);
}

HALA_EXPORT double hala_rls_step(hala_rls_state_t* state, double input, double desired) {
    if (!state) return 0.0;

    int32_t n = state->order;

    // Update buffer
    state->buffer[state->buffer_idx] = input;
    state->buffer_idx = (state->buffer_idx + 1) % n;

    // Get input vector x (in correct order)
    double* x = (double*)hala_alloc(n * sizeof(double));
    if (!x) return 0.0;

    int idx = state->buffer_idx;
    for (int32_t i = 0; i < n; i++) {
        idx = (idx - 1 + n) % n;
        x[i] = state->buffer[idx];
    }

    // Compute output: y = w^T * x
    double output = 0.0;
    for (int32_t i = 0; i < n; i++) {
        output += state->weights[i] * x[i];
    }

    double error = desired - output;

    // Compute k = P * x / (lambda + x^T * P * x)
    double* Px = (double*)hala_alloc(n * sizeof(double));
    if (!Px) {
        hala_free(x);
        return output;
    }

    for (int32_t i = 0; i < n; i++) {
        Px[i] = 0.0;
        for (int32_t j = 0; j < n; j++) {
            Px[i] += state->P[i * n + j] * x[j];
        }
    }

    double xTPx = 0.0;
    for (int32_t i = 0; i < n; i++) {
        xTPx += x[i] * Px[i];
    }

    double denom = state->lambda + xTPx;
    double* k = (double*)hala_alloc(n * sizeof(double));
    if (!k) {
        hala_free(x);
        hala_free(Px);
        return output;
    }

    for (int32_t i = 0; i < n; i++) {
        k[i] = Px[i] / denom;
    }

    // Update weights: w = w + k * error
    for (int32_t i = 0; i < n; i++) {
        state->weights[i] += k[i] * error;
    }

    // Update P: P = (P - k * x^T * P) / lambda
    for (int32_t i = 0; i < n; i++) {
        for (int32_t j = 0; j < n; j++) {
            state->P[i * n + j] = (state->P[i * n + j] - k[i] * Px[j]) / state->lambda;
        }
    }

    hala_free(x);
    hala_free(Px);
    hala_free(k);

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Kalman Filter (1D scalar case)
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    double x;                // State estimate
    double P;                // Error covariance
    double Q;                // Process noise covariance
    double R;                // Measurement noise covariance
    double A;                // State transition
    double H;                // Measurement matrix
} hala_kalman_state_t;

HALA_EXPORT hala_kalman_state_t* hala_kalman_create(
    double Q, double R, double A, double H, double x0, double P0)
{
    hala_kalman_state_t* state = (hala_kalman_state_t*)hala_alloc(sizeof(hala_kalman_state_t));
    if (!state) return NULL;

    state->x = x0;
    state->P = P0;
    state->Q = Q;
    state->R = R;
    state->A = A;
    state->H = H;

    return state;
}

HALA_EXPORT void hala_kalman_destroy(hala_kalman_state_t* state) {
    if (state) hala_free(state);
}

HALA_EXPORT double hala_kalman_step(hala_kalman_state_t* state, double measurement) {
    if (!state) return 0.0;

    // Predict
    double x_pred = state->A * state->x;
    double P_pred = state->A * state->P * state->A + state->Q;

    // Update
    double y = measurement - state->H * x_pred;  // Innovation
    double S = state->H * P_pred * state->H + state->R;  // Innovation covariance
    double K = P_pred * state->H / S;  // Kalman gain

    state->x = x_pred + K * y;
    state->P = (1.0 - K * state->H) * P_pred;

    return state->x;
}

HALA_EXPORT hala_array_t* hala_kalman_filter(
    const hala_array_t* measurements,
    double Q, double R, double A, double H, double x0, double P0)
{
    if (!measurements) return NULL;

    hala_kalman_state_t* state = hala_kalman_create(Q, R, A, H, x0, P0);
    if (!state) return NULL;

    int64_t n = measurements->size;
    hala_array_t* output = hala_array_empty(measurements->ndim, measurements->shape, HALA_F64);
    if (!output) {
        hala_kalman_destroy(state);
        return NULL;
    }

    double* out_data = (double*)output->data;

    for (int64_t i = 0; i < n; i++) {
        double z = hala_array_get_f64(measurements, i);
        out_data[i] = hala_kalman_step(state, z);
    }

    hala_kalman_destroy(state);
    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Adaptive Noise Cancellation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_adaptive_noise_cancel(
    const hala_array_t* primary,    // Signal + noise
    const hala_array_t* reference,  // Noise reference
    int32_t order,
    double mu)
{
    if (!primary || !reference || primary->size != reference->size) return NULL;

    hala_nlms_state_t* state = hala_nlms_create(order, mu, 1e-6);
    if (!state) return NULL;

    int64_t n = primary->size;
    hala_array_t* output = hala_array_empty(primary->ndim, primary->shape, HALA_F64);
    if (!output) {
        hala_nlms_destroy(state);
        return NULL;
    }

    double* out_data = (double*)output->data;

    for (int64_t i = 0; i < n; i++) {
        double d = hala_array_get_f64(primary, i);    // Desired = signal + noise
        double x = hala_array_get_f64(reference, i);  // Input = noise reference
        double y = hala_nlms_step(state, x, d);       // Output = estimated noise
        out_data[i] = d - y;                          // Clean signal
    }

    hala_nlms_destroy(state);
    return output;
}

} /* extern "C" */
