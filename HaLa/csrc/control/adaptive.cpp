#include "../include/hala_runtime.h"
#include <cmath>
#include <cstring>

extern "C" {

typedef struct {
    int n_states;
    int n_inputs;
    double* theta;
    double* P;
    double gamma;
    double lambda;
} hala_adaptive_controller_t;

int hala_control_adaptive_init(
    hala_adaptive_controller_t* ctrl,
    int n_states,
    int n_inputs,
    double gamma,
    double lambda
) {
    if (!ctrl || n_states <= 0 || n_inputs <= 0 || gamma <= 0) {
        return -1;
    }

    ctrl->n_states = n_states;
    ctrl->n_inputs = n_inputs;
    ctrl->gamma = gamma;
    ctrl->lambda = lambda;

    ctrl->theta = (double*)calloc(n_inputs * n_states, sizeof(double));
    ctrl->P = (double*)calloc(n_states * n_states, sizeof(double));

    if (!ctrl->theta || !ctrl->P) {
        free(ctrl->theta);
        free(ctrl->P);
        return -2;
    }

    for (int i = 0; i < n_states; i++) {
        ctrl->P[i * n_states + i] = 1000.0;
    }

    return 0;
}

int hala_control_adaptive_free(hala_adaptive_controller_t* ctrl) {
    if (!ctrl) return -1;

    free(ctrl->theta);
    free(ctrl->P);

    memset(ctrl, 0, sizeof(hala_adaptive_controller_t));

    return 0;
}

int hala_control_adaptive_update(
    hala_adaptive_controller_t* ctrl,
    const double* x,
    const double* y,
    double y_ref,
    double dt
) {
    if (!ctrl || !x || !y || dt <= 0) {
        return -1;
    }

    double error = y_ref - y[0];

    double* Px = (double*)malloc(ctrl->n_states * sizeof(double));
    if (!Px) return -2;

    for (int i = 0; i < ctrl->n_states; i++) {
        Px[i] = 0.0;
        for (int j = 0; j < ctrl->n_states; j++) {
            Px[i] += ctrl->P[i * ctrl->n_states + j] * x[j];
        }
    }

    double xTPx = 0.0;
    for (int i = 0; i < ctrl->n_states; i++) {
        xTPx += x[i] * Px[i];
    }

    double denom = ctrl->lambda + xTPx;

    for (int i = 0; i < ctrl->n_inputs; i++) {
        for (int j = 0; j < ctrl->n_states; j++) {
            ctrl->theta[i * ctrl->n_states + j] +=
                (ctrl->gamma * Px[j] * error) / denom * dt;
        }
    }

    double* PxxTP = (double*)malloc(ctrl->n_states * ctrl->n_states * sizeof(double));
    if (!PxxTP) {
        free(Px);
        return -2;
    }

    for (int i = 0; i < ctrl->n_states; i++) {
        for (int j = 0; j < ctrl->n_states; j++) {
            PxxTP[i * ctrl->n_states + j] = Px[i] * Px[j];
        }
    }

    for (int i = 0; i < ctrl->n_states; i++) {
        for (int j = 0; j < ctrl->n_states; j++) {
            ctrl->P[i * ctrl->n_states + j] =
                (ctrl->P[i * ctrl->n_states + j] -
                 PxxTP[i * ctrl->n_states + j] / denom) / ctrl->lambda;
        }
    }

    free(Px);
    free(PxxTP);

    return 0;
}

int hala_control_adaptive_compute(
    const hala_adaptive_controller_t* ctrl,
    const double* x,
    double* u
) {
    if (!ctrl || !x || !u) {
        return -1;
    }

    for (int i = 0; i < ctrl->n_inputs; i++) {
        u[i] = 0.0;
        for (int j = 0; j < ctrl->n_states; j++) {
            u[i] += ctrl->theta[i * ctrl->n_states + j] * x[j];
        }
    }

    return 0;
}

int hala_control_lyapunov_stability_check(
    const double* A,
    int n,
    double* eigenvalues_real,
    double* eigenvalues_imag
) {
    if (!A || n <= 0) {
        return -1;
    }

    for (int i = 0; i < n; i++) {
        if (eigenvalues_real) eigenvalues_real[i] = A[i * n + i];
        if (eigenvalues_imag) eigenvalues_imag[i] = 0.0;
    }

    int stable = 1;
    for (int i = 0; i < n; i++) {
        if (eigenvalues_real && eigenvalues_real[i] >= 0) {
            stable = 0;
            break;
        }
    }

    return stable;
}

int hala_control_system_identification_arx(
    const double* u,
    const double* y,
    int n_samples,
    int na,
    int nb,
    int nk,
    double* a_coeffs,
    double* b_coeffs
) {
    if (!u || !y || !a_coeffs || !b_coeffs || n_samples <= 0 || na <= 0 || nb <= 0) {
        return -1;
    }

    int n_params = na + nb;
    int n_data = n_samples - (na > nb + nk ? na : nb + nk);

    if (n_data <= 0) return -2;

    double* phi = (double*)calloc(n_data * n_params, sizeof(double));
    double* Y = (double*)malloc(n_data * sizeof(double));

    if (!phi || !Y) {
        free(phi);
        free(Y);
        return -3;
    }

    for (int i = 0; i < n_data; i++) {
        int idx = i + (na > nb + nk ? na : nb + nk);
        Y[i] = y[idx];

        for (int j = 0; j < na; j++) {
            phi[i * n_params + j] = -y[idx - j - 1];
        }

        for (int j = 0; j < nb; j++) {
            phi[i * n_params + na + j] = u[idx - nk - j - 1];
        }
    }

    double* phiT_phi = (double*)calloc(n_params * n_params, sizeof(double));
    double* phiT_Y = (double*)calloc(n_params, sizeof(double));

    if (!phiT_phi || !phiT_Y) {
        free(phi); free(Y); free(phiT_phi); free(phiT_Y);
        return -3;
    }

    for (int i = 0; i < n_params; i++) {
        for (int j = 0; j < n_params; j++) {
            for (int k = 0; k < n_data; k++) {
                phiT_phi[i * n_params + j] += phi[k * n_params + i] * phi[k * n_params + j];
            }
        }
    }

    for (int i = 0; i < n_params; i++) {
        for (int k = 0; k < n_data; k++) {
            phiT_Y[i] += phi[k * n_params + i] * Y[k];
        }
    }

    for (int i = 0; i < n_params; i++) {
        double sum = phiT_Y[i];
        for (int j = 0; j < i; j++) {
            sum -= phiT_phi[i * n_params + j] *
                   (j < na ? a_coeffs[j] : b_coeffs[j - na]);
        }
        double diag = phiT_phi[i * n_params + i];
        if (fabs(diag) < 1e-10) diag = 1e-10;

        if (i < na) {
            a_coeffs[i] = sum / diag;
        } else {
            b_coeffs[i - na] = sum / diag;
        }
    }

    free(phi);
    free(Y);
    free(phiT_phi);
    free(phiT_Y);

    return 0;
}

}
