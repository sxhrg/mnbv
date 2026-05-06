#include "../include/hala_runtime.h"
#include "../include/hala_linalg.h"
#include <cmath>
#include <cstring>

extern "C" {

int hala_control_lqr_solve(
    const double* A,
    const double* B,
    const double* Q,
    const double* R,
    int n_states,
    int n_inputs,
    int max_iter,
    double tolerance,
    double* K
) {
    if (!A || !B || !Q || !R || !K || n_states <= 0 || n_inputs <= 0) {
        return -1;
    }

    double* P = (double*)malloc(n_states * n_states * sizeof(double));
    double* P_next = (double*)malloc(n_states * n_states * sizeof(double));
    double* temp1 = (double*)malloc(n_states * n_states * sizeof(double));
    double* temp2 = (double*)malloc(n_inputs * n_states * sizeof(double));
    double* BtP = (double*)malloc(n_inputs * n_states * sizeof(double));
    double* R_BtPB = (double*)malloc(n_inputs * n_inputs * sizeof(double));

    if (!P || !P_next || !temp1 || !temp2 || !BtP || !R_BtPB) {
        free(P); free(P_next); free(temp1); free(temp2); free(BtP); free(R_BtPB);
        return -2;
    }

    memcpy(P, Q, n_states * n_states * sizeof(double));

    for (int iter = 0; iter < max_iter; iter++) {
        for (int i = 0; i < n_inputs; i++) {
            for (int j = 0; j < n_states; j++) {
                BtP[i * n_states + j] = 0.0;
                for (int k = 0; k < n_states; k++) {
                    BtP[i * n_states + j] += B[k * n_inputs + i] * P[k * n_states + j];
                }
            }
        }

        for (int i = 0; i < n_inputs; i++) {
            for (int j = 0; j < n_inputs; j++) {
                R_BtPB[i * n_inputs + j] = R[i * n_inputs + j];
                for (int k = 0; k < n_states; k++) {
                    R_BtPB[i * n_inputs + j] += BtP[i * n_states + k] * B[k * n_inputs + j];
                }
            }
        }

        for (int i = 0; i < n_inputs; i++) {
            for (int j = 0; j < n_states; j++) {
                K[i * n_states + j] = 0.0;
                for (int k = 0; k < n_inputs; k++) {
                    double inv_elem = (k == i) ? 1.0 / R_BtPB[k * n_inputs + k] : 0.0;
                    K[i * n_states + j] += inv_elem * BtP[k * n_states + j];
                }
            }
        }

        for (int i = 0; i < n_states; i++) {
            for (int j = 0; j < n_states; j++) {
                temp1[i * n_states + j] = 0.0;
                for (int k = 0; k < n_states; k++) {
                    temp1[i * n_states + j] += A[k * n_states + i] * P[k * n_states + j];
                }
            }
        }

        for (int i = 0; i < n_states; i++) {
            for (int j = 0; j < n_states; j++) {
                P_next[i * n_states + j] = Q[i * n_states + j];
                for (int k = 0; k < n_states; k++) {
                    P_next[i * n_states + j] += temp1[i * n_states + k] * A[j * n_states + k];
                }
            }
        }

        for (int i = 0; i < n_states; i++) {
            for (int j = 0; j < n_states; j++) {
                for (int k = 0; k < n_inputs; k++) {
                    for (int l = 0; l < n_states; l++) {
                        P_next[i * n_states + j] -= temp1[i * n_states + l] *
                                                     B[l * n_inputs + k] * K[k * n_states + j];
                    }
                }
            }
        }

        double diff = 0.0;
        for (int i = 0; i < n_states * n_states; i++) {
            double d = P_next[i] - P[i];
            diff += d * d;
        }
        diff = sqrt(diff);

        memcpy(P, P_next, n_states * n_states * sizeof(double));

        if (diff < tolerance) {
            free(P); free(P_next); free(temp1); free(temp2); free(BtP); free(R_BtPB);
            return iter;
        }
    }

    free(P); free(P_next); free(temp1); free(temp2); free(BtP); free(R_BtPB);
    return max_iter;
}

int hala_control_lqr_compute(
    const double* K,
    const double* x,
    const double* x_ref,
    int n_states,
    int n_inputs,
    double* u
) {
    if (!K || !x || !u || n_states <= 0 || n_inputs <= 0) {
        return -1;
    }

    double* x_error = (double*)malloc(n_states * sizeof(double));
    if (!x_error) return -2;

    for (int i = 0; i < n_states; i++) {
        x_error[i] = x[i] - (x_ref ? x_ref[i] : 0.0);
    }

    for (int i = 0; i < n_inputs; i++) {
        u[i] = 0.0;
        for (int j = 0; j < n_states; j++) {
            u[i] -= K[i * n_states + j] * x_error[j];
        }
    }

    free(x_error);
    return 0;
}

typedef struct {
    int n_states;
    int n_inputs;
    int n_outputs;
    int horizon;
    double* Q;
    double* R;
    double* P;
    double* x_ref;
    double* u_ref;
} hala_mpc_controller_t;

int hala_control_mpc_init(
    hala_mpc_controller_t* mpc,
    int n_states,
    int n_inputs,
    int n_outputs,
    int horizon
) {
    if (!mpc || n_states <= 0 || n_inputs <= 0 || n_outputs <= 0 || horizon <= 0) {
        return -1;
    }

    mpc->n_states = n_states;
    mpc->n_inputs = n_inputs;
    mpc->n_outputs = n_outputs;
    mpc->horizon = horizon;

    mpc->Q = (double*)calloc(n_states * n_states, sizeof(double));
    mpc->R = (double*)calloc(n_inputs * n_inputs, sizeof(double));
    mpc->P = (double*)calloc(n_states * n_states, sizeof(double));
    mpc->x_ref = (double*)calloc(n_states, sizeof(double));
    mpc->u_ref = (double*)calloc(n_inputs, sizeof(double));

    if (!mpc->Q || !mpc->R || !mpc->P || !mpc->x_ref || !mpc->u_ref) {
        free(mpc->Q); free(mpc->R); free(mpc->P); free(mpc->x_ref); free(mpc->u_ref);
        return -2;
    }

    for (int i = 0; i < n_states; i++) {
        mpc->Q[i * n_states + i] = 1.0;
        mpc->P[i * n_states + i] = 1.0;
    }
    for (int i = 0; i < n_inputs; i++) {
        mpc->R[i * n_inputs + i] = 0.1;
    }

    return 0;
}

int hala_control_mpc_free(hala_mpc_controller_t* mpc) {
    if (!mpc) return -1;

    free(mpc->Q);
    free(mpc->R);
    free(mpc->P);
    free(mpc->x_ref);
    free(mpc->u_ref);

    memset(mpc, 0, sizeof(hala_mpc_controller_t));

    return 0;
}

int hala_control_mpc_solve(
    hala_mpc_controller_t* mpc,
    const double* A,
    const double* B,
    const double* x0,
    double* u_opt
) {
    if (!mpc || !A || !B || !x0 || !u_opt) {
        return -1;
    }

    double* x = (double*)malloc(mpc->n_states * sizeof(double));
    if (!x) return -2;

    memcpy(x, x0, mpc->n_states * sizeof(double));

    for (int i = 0; i < mpc->n_inputs; i++) {
        u_opt[i] = 0.0;
    }

    for (int k = 0; k < mpc->horizon; k++) {
        double* x_error = (double*)malloc(mpc->n_states * sizeof(double));
        if (!x_error) {
            free(x);
            return -2;
        }

        for (int i = 0; i < mpc->n_states; i++) {
            x_error[i] = x[i] - mpc->x_ref[i];
        }

        for (int i = 0; i < mpc->n_inputs; i++) {
            double u_i = 0.0;
            for (int j = 0; j < mpc->n_states; j++) {
                u_i -= 0.1 * x_error[j];
            }
            if (k == 0) u_opt[i] = u_i;
        }

        double* x_next = (double*)malloc(mpc->n_states * sizeof(double));
        if (!x_next) {
            free(x);
            free(x_error);
            return -2;
        }

        for (int i = 0; i < mpc->n_states; i++) {
            x_next[i] = 0.0;
            for (int j = 0; j < mpc->n_states; j++) {
                x_next[i] += A[i * mpc->n_states + j] * x[j];
            }
            for (int j = 0; j < mpc->n_inputs; j++) {
                x_next[i] += B[i * mpc->n_inputs + j] * u_opt[j];
            }
        }

        memcpy(x, x_next, mpc->n_states * sizeof(double));

        free(x_error);
        free(x_next);
    }

    free(x);
    return 0;
}

}
