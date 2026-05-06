/******************************************************************************
 * hala_domains.c - Multi-Domain Scientific Computing Library
 *
 * Domains: Communications, Control Systems, Robotics, Physics, Geometry
 * Dependencies: math.h, stdlib.h, string.h (no external libraries)
 *
 * Naming conventions:
 *   hala_comm_*    - Communications
 *   hala_control_* - Control Systems
 *   hala_robot_*   - Robotics
 *   hala_phys_*    - Physics
 *   hala_geom_*    - Geometry
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_MAX_POLY     64
#define HALA_MAX_STATES   16
#define HALA_MAX_LINKS    10
#define HALA_MAX_BODIES   256
#define HALA_MAX_POINTS   4096
#define HALA_MAX_TRIS     8192
#define HALA_MAX_GRID     2048
#define HALA_QAM_MAX      256

/* ============================================================
 *  UTILITY: simple PRNG (xorshift64) for reproducibility
 * ============================================================ */
static unsigned long long hala_rng_state = 0x123456789ABCDEF0ULL;

static void hala_srand(unsigned long long seed) {
    hala_rng_state = seed ? seed : 0x123456789ABCDEF0ULL;
}

static unsigned long long hala_xorshift64(void) {
    unsigned long long x = hala_rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    hala_rng_state = x;
    return x;
}

/* Uniform [0,1) */
static double hala_rand_uniform(void) {
    return (hala_xorshift64() >> 11) * (1.0 / 9007199254740992.0);
}

/* Box-Muller for Gaussian N(0,1) */
static double hala_rand_gauss(void) {
    double u1 = hala_rand_uniform();
    double u2 = hala_rand_uniform();
    if (u1 < 1e-15) u1 = 1e-15;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* ============================================================
 *  DOMAIN 1: COMMUNICATIONS (hala_comm_*)
 * ============================================================ */

/* --- 1. BPSK Modulation / Demodulation --- */
void hala_comm_bpsk_modulate(const int *bits, double *symbols, int n) {
    for (int i = 0; i < n; i++)
        symbols[i] = bits[i] ? 1.0 : -1.0;
}

void hala_comm_bpsk_demodulate(const double *symbols, int *bits, int n) {
    for (int i = 0; i < n; i++)
        bits[i] = symbols[i] >= 0.0 ? 1 : 0;
}

/* --- QPSK Modulation / Demodulation --- */
void hala_comm_qpsk_modulate(const int *bits, double *I, double *Q, int nbits) {
    int nsym = nbits / 2;
    double s = 1.0 / sqrt(2.0);
    for (int i = 0; i < nsym; i++) {
        I[i] = bits[2 * i]     ? s : -s;
        Q[i] = bits[2 * i + 1] ? s : -s;
    }
}

void hala_comm_qpsk_demodulate(const double *I, const double *Q, int *bits, int nsym) {
    for (int i = 0; i < nsym; i++) {
        bits[2 * i]     = I[i] >= 0.0 ? 1 : 0;
        bits[2 * i + 1] = Q[i] >= 0.0 ? 1 : 0;
    }
}

/* --- QAM Modulation / Demodulation (square QAM: 4,16,64,256) --- */
static int hala_comm_qam_order_valid(int M) {
    return (M == 4 || M == 16 || M == 64 || M == 256);
}

static int hala_comm_bits_per_symbol(int M) {
    int k = 0, m = M;
    while (m > 1) { m >>= 1; k++; }
    return k;
}

static int hala_gray_encode(int n) { return n ^ (n >> 1); }

static int hala_gray_decode(int g) {
    int n = 0;
    for (; g; g >>= 1) n ^= g;
    return n;
}

void hala_comm_qam_modulate(const int *bits, double *I, double *Q,
                            int nbits, int M) {
    if (!hala_comm_qam_order_valid(M)) return;
    int k = hala_comm_bits_per_symbol(M);
    int sqrtM = (int)round(sqrt((double)M));
    int half = k / 2;
    int nsym = nbits / k;
    double norm = sqrt(2.0 * (M - 1) / 3.0);
    for (int i = 0; i < nsym; i++) {
        int val = 0;
        for (int b = 0; b < k; b++)
            val |= (bits[i * k + b] << (k - 1 - b));
        int gi = hala_gray_decode(val >> half);
        int gq = hala_gray_decode(val & ((1 << half) - 1));
        I[i] = (2.0 * gi - (sqrtM - 1)) / norm;
        Q[i] = (2.0 * gq - (sqrtM - 1)) / norm;
    }
}

void hala_comm_qam_demodulate(const double *I, const double *Q,
                              int *bits, int nsym, int M) {
    if (!hala_comm_qam_order_valid(M)) return;
    int k = hala_comm_bits_per_symbol(M);
    int sqrtM = (int)round(sqrt((double)M));
    int half = k / 2;
    double norm = sqrt(2.0 * (M - 1) / 3.0);
    for (int i = 0; i < nsym; i++) {
        double ri = I[i] * norm;
        double rq = Q[i] * norm;
        int gi = (int)round((ri + (sqrtM - 1)) / 2.0);
        int gq = (int)round((rq + (sqrtM - 1)) / 2.0);
        if (gi < 0) gi = 0; if (gi >= sqrtM) gi = sqrtM - 1;
        if (gq < 0) gq = 0; if (gq >= sqrtM) gq = sqrtM - 1;
        int val = (hala_gray_encode(gi) << half) | hala_gray_encode(gq);
        for (int b = 0; b < k; b++)
            bits[i * k + b] = (val >> (k - 1 - b)) & 1;
    }
}

/* --- 2. Convolutional Encoder (rate 1/2, K=3) --- */
void hala_comm_conv_encode(const int *input, int *output, int n) {
    int sr = 0;
    for (int i = 0; i < n; i++) {
        sr = ((sr << 1) | input[i]) & 0x7;
        int b0 = ((sr >> 2) ^ (sr >> 1) ^ sr) & 1;
        int b1 = ((sr >> 2) ^ sr) & 1;
        output[2 * i]     = b0;
        output[2 * i + 1] = b1;
    }
}

/* --- Viterbi Decoder (rate 1/2, K=3) --- */
void hala_comm_viterbi_decode(const int *received, int *decoded, int n) {
    int nstates = 4;
    int *pm     = (int *)calloc(nstates, sizeof(int));
    int *pm_new = (int *)calloc(nstates, sizeof(int));
    int *path   = (int *)calloc(nstates * n, sizeof(int));
    for (int s = 1; s < nstates; s++) pm[s] = 999999;

    for (int i = 0; i < n; i++) {
        int r0 = received[2 * i], r1 = received[2 * i + 1];
        for (int s = 0; s < nstates; s++) pm_new[s] = 999999;
        for (int s = 0; s < nstates; s++) {
            for (int bit = 0; bit <= 1; bit++) {
                int ns = ((s << 1) | bit) & 0x3;
                int sr = ((s << 1) | bit) & 0x7;
                int e0 = ((sr >> 2) ^ (sr >> 1) ^ sr) & 1;
                int e1 = ((sr >> 2) ^ sr) & 1;
                int bm = (e0 != r0) + (e1 != r1);
                int metric = pm[s] + bm;
                if (metric < pm_new[ns]) {
                    pm_new[ns] = metric;
                    if (i > 0)
                        for (int j = 0; j < i; j++)
                            path[ns * n + j] = path[s * n + j];
                    path[ns * n + i] = bit;
                }
            }
        }
        int *tmp = pm; pm = pm_new; pm_new = tmp;
    }
    int best = 0;
    for (int s = 1; s < nstates; s++)
        if (pm[s] < pm[best]) best = s;
    for (int i = 0; i < n; i++)
        decoded[i] = path[best * n + i];
    free(pm); free(pm_new); free(path);
}

/* --- 3. CRC Computation --- */
unsigned char hala_comm_crc8(const unsigned char *data, int len) {
    unsigned char crc = 0xFF;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x80) ? ((crc << 1) ^ 0x07) : (crc << 1);
    }
    return crc;
}

unsigned short hala_comm_crc16(const unsigned char *data, int len) {
    unsigned short crc = 0xFFFF;
    for (int i = 0; i < len; i++) {
        crc ^= (unsigned short)data[i] << 8;
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1);
    }
    return crc;
}

unsigned int hala_comm_crc32(const unsigned char *data, int len) {
    unsigned int crc = 0xFFFFFFFF;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320) : (crc >> 1);
    }
    return ~crc;
}

/* --- 4. AWGN Channel Simulation --- */
void hala_comm_awgn_channel(const double *input, double *output,
                            int n, double snr_db) {
    double snr_lin = pow(10.0, snr_db / 10.0);
    double noise_std = 1.0 / sqrt(2.0 * snr_lin);
    for (int i = 0; i < n; i++)
        output[i] = input[i] + noise_std * hala_rand_gauss();
}

void hala_comm_awgn_channel_iq(const double *Ii, const double *Qi,
                               double *Io, double *Qo,
                               int n, double snr_db) {
    double snr_lin = pow(10.0, snr_db / 10.0);
    double noise_std = 1.0 / sqrt(2.0 * snr_lin);
    for (int i = 0; i < n; i++) {
        Io[i] = Ii[i] + noise_std * hala_rand_gauss();
        Qo[i] = Qi[i] + noise_std * hala_rand_gauss();
    }
}

/* --- 5. BER Computation --- */
double hala_comm_ber(const int *tx, const int *rx, int n) {
    int errors = 0;
    for (int i = 0; i < n; i++)
        if (tx[i] != rx[i]) errors++;
    return (double)errors / (double)n;
}

/* ============================================================
 *  DOMAIN 2: CONTROL SYSTEMS (hala_control_*)
 * ============================================================ */

/* --- Transfer Function Representation --- */
typedef struct {
    double num[HALA_MAX_POLY];  /* numerator coefficients (highest power first) */
    double den[HALA_MAX_POLY];  /* denominator coefficients */
    int num_order;              /* degree of numerator */
    int den_order;              /* degree of denominator */
} HalaTransferFunc;

void hala_control_tf_init(HalaTransferFunc *tf,
                          const double *num, int num_order,
                          const double *den, int den_order) {
    tf->num_order = num_order;
    tf->den_order = den_order;
    memset(tf->num, 0, sizeof(tf->num));
    memset(tf->den, 0, sizeof(tf->den));
    for (int i = 0; i <= num_order; i++) tf->num[i] = num[i];
    for (int i = 0; i <= den_order; i++) tf->den[i] = den[i];
}

/* Evaluate transfer function at s = jw (returns magnitude and phase) */
void hala_control_tf_eval(const HalaTransferFunc *tf, double omega,
                          double *mag, double *phase) {
    double nr = 0.0, ni = 0.0, dr = 0.0, di = 0.0;
    /* Evaluate numerator polynomial at s = j*omega */
    for (int i = 0; i <= tf->num_order; i++) {
        int power = tf->num_order - i;
        double coeff = tf->num[i];
        /* (j*omega)^power */
        double w_pow = pow(omega, power);
        switch (power % 4) {
            case 0: nr += coeff * w_pow; break;
            case 1: ni += coeff * w_pow; break;
            case 2: nr -= coeff * w_pow; break;
            case 3: ni -= coeff * w_pow; break;
        }
    }
    /* Evaluate denominator polynomial at s = j*omega */
    for (int i = 0; i <= tf->den_order; i++) {
        int power = tf->den_order - i;
        double coeff = tf->den[i];
        double w_pow = pow(omega, power);
        switch (power % 4) {
            case 0: dr += coeff * w_pow; break;
            case 1: di += coeff * w_pow; break;
            case 2: dr -= coeff * w_pow; break;
            case 3: di -= coeff * w_pow; break;
        }
    }
    double d_mag2 = dr * dr + di * di;
    if (d_mag2 < 1e-30) d_mag2 = 1e-30;
    double rr = (nr * dr + ni * di) / d_mag2;
    double ri = (ni * dr - nr * di) / d_mag2;
    *mag = sqrt(rr * rr + ri * ri);
    *phase = atan2(ri, rr);
}

/* --- State Space Representation --- */
typedef struct {
    int n;  /* number of states */
    int m;  /* number of inputs */
    int p;  /* number of outputs */
    double A[HALA_MAX_STATES * HALA_MAX_STATES];
    double B[HALA_MAX_STATES * HALA_MAX_STATES];
    double C[HALA_MAX_STATES * HALA_MAX_STATES];
    double D[HALA_MAX_STATES * HALA_MAX_STATES];
} HalaStateSpace;

void hala_control_ss_init(HalaStateSpace *ss, int n, int m, int p,
                          const double *A, const double *B,
                          const double *C, const double *D) {
    ss->n = n; ss->m = m; ss->p = p;
    memset(ss->A, 0, sizeof(ss->A));
    memset(ss->B, 0, sizeof(ss->B));
    memset(ss->C, 0, sizeof(ss->C));
    memset(ss->D, 0, sizeof(ss->D));
    for (int i = 0; i < n * n; i++) ss->A[i] = A[i];
    for (int i = 0; i < n * m; i++) ss->B[i] = B[i];
    for (int i = 0; i < p * n; i++) ss->C[i] = C[i];
    for (int i = 0; i < p * m; i++) ss->D[i] = D[i];
}

/* Simulate state space: x_dot = Ax + Bu, y = Cx + Du (Euler integration) */
void hala_control_ss_simulate(const HalaStateSpace *ss,
                              const double *u_seq, double *y_seq,
                              double *x, int nsteps, double dt) {
    int n = ss->n, m = ss->m, p = ss->p;
    double xdot[HALA_MAX_STATES];

    for (int k = 0; k < nsteps; k++) {
        const double *u = &u_seq[k * m];
        double *y = &y_seq[k * p];

        /* y = Cx + Du */
        for (int i = 0; i < p; i++) {
            y[i] = 0.0;
            for (int j = 0; j < n; j++) y[i] += ss->C[i * n + j] * x[j];
            for (int j = 0; j < m; j++) y[i] += ss->D[i * m + j] * u[j];
        }

        /* xdot = Ax + Bu */
        for (int i = 0; i < n; i++) {
            xdot[i] = 0.0;
            for (int j = 0; j < n; j++) xdot[i] += ss->A[i * n + j] * x[j];
            for (int j = 0; j < m; j++) xdot[i] += ss->B[i * m + j] * u[j];
        }

        /* Euler step */
        for (int i = 0; i < n; i++) x[i] += xdot[i] * dt;
    }
}

/* --- PID Controller (with anti-windup) --- */
typedef struct {
    double Kp, Ki, Kd;
    double integral;
    double prev_error;
    double output_min, output_max;
    int first_call;
} HalaPID;

void hala_control_pid_init(HalaPID *pid, double Kp, double Ki, double Kd,
                           double out_min, double out_max) {
    pid->Kp = Kp;
    pid->Ki = Ki;
    pid->Kd = Kd;
    pid->integral = 0.0;
    pid->prev_error = 0.0;
    pid->output_min = out_min;
    pid->output_max = out_max;
    pid->first_call = 1;
}

double hala_control_pid_update(HalaPID *pid, double setpoint,
                               double measurement, double dt) {
    double error = setpoint - measurement;
    pid->integral += error * dt;

    double derivative = 0.0;
    if (!pid->first_call && dt > 0.0)
        derivative = (error - pid->prev_error) / dt;
    pid->first_call = 0;
    pid->prev_error = error;

    double output = pid->Kp * error + pid->Ki * pid->integral + pid->Kd * derivative;

    /* Anti-windup: clamp output and back-calculate integral */
    if (output > pid->output_max) {
        pid->integral -= (output - pid->output_max) / (pid->Ki + 1e-15);
        output = pid->output_max;
    } else if (output < pid->output_min) {
        pid->integral -= (output - pid->output_min) / (pid->Ki + 1e-15);
        output = pid->output_min;
    }
    return output;
}

void hala_control_pid_reset(HalaPID *pid) {
    pid->integral = 0.0;
    pid->prev_error = 0.0;
    pid->first_call = 1;
}

/* --- Step Response Computation --- */
void hala_control_step_response(const HalaTransferFunc *tf,
                                double *t_out, double *y_out,
                                int nsteps, double dt) {
    /* Convert TF to direct-form II simulation */
    int order = tf->den_order;
    double *state = (double *)calloc(order + 1, sizeof(double));
    double a0 = tf->den[0];

    for (int k = 0; k < nsteps; k++) {
        double t = k * dt;
        double u = 1.0; /* unit step */
        t_out[k] = t;

        /* Direct form II transposed */
        double y = 0.0;
        if (order > 0) {
            y = state[0] / a0;
            if (tf->num_order >= 0) y += tf->num[0] / a0 * u;

            /* Shift states */
            for (int i = 0; i < order - 1; i++) {
                state[i] = state[i + 1];
                if (i + 1 <= tf->num_order)
                    state[i] += tf->num[i + 1] * u;
                state[i] -= tf->den[i + 1] * y;
            }
            state[order - 1] = 0.0;
            if (order <= tf->num_order)
                state[order - 1] += tf->num[order] * u;
            state[order - 1] -= tf->den[order] * y;
        } else {
            y = (tf->num[0] / a0) * u;
        }
        y_out[k] = y;
    }
    free(state);
}

/* Alternative step response via state-space simulation */
void hala_control_step_response_ss(const HalaStateSpace *ss,
                                   double *t_out, double *y_out,
                                   int nsteps, double dt) {
    double x[HALA_MAX_STATES] = {0};
    double u[HALA_MAX_STATES];
    for (int i = 0; i < ss->m; i++) u[i] = 1.0;

    for (int k = 0; k < nsteps; k++) {
        t_out[k] = k * dt;
        double y[HALA_MAX_STATES];
        /* y = Cx + Du */
        for (int i = 0; i < ss->p; i++) {
            y[i] = 0.0;
            for (int j = 0; j < ss->n; j++) y[i] += ss->C[i * ss->n + j] * x[j];
            for (int j = 0; j < ss->m; j++) y[i] += ss->D[i * ss->m + j] * u[j];
        }
        y_out[k] = y[0];

        /* xdot = Ax + Bu, Euler step */
        double xdot[HALA_MAX_STATES];
        for (int i = 0; i < ss->n; i++) {
            xdot[i] = 0.0;
            for (int j = 0; j < ss->n; j++) xdot[i] += ss->A[i * ss->n + j] * x[j];
            for (int j = 0; j < ss->m; j++) xdot[i] += ss->B[i * ss->m + j] * u[j];
        }
        for (int i = 0; i < ss->n; i++) x[i] += xdot[i] * dt;
    }
}

/* --- Bode Plot Data --- */
void hala_control_bode(const HalaTransferFunc *tf,
                       double omega_start, double omega_end,
                       double *omega_out, double *mag_db, double *phase_deg,
                       int npoints) {
    double log_start = log10(omega_start);
    double log_end = log10(omega_end);
    for (int i = 0; i < npoints; i++) {
        double log_w = log_start + (log_end - log_start) * i / (npoints - 1);
        double w = pow(10.0, log_w);
        omega_out[i] = w;
        double mag, phase;
        hala_control_tf_eval(tf, w, &mag, &phase);
        mag_db[i] = 20.0 * log10(mag + 1e-30);
        phase_deg[i] = phase * 180.0 / M_PI;
    }
}

/* --- Root Locus Computation --- */
/* Find roots of polynomial using Durand-Kerner method */
static void hala_poly_roots(const double *coeffs, int degree,
                            double *roots_re, double *roots_im) {
    if (degree <= 0) return;
    if (degree == 1) {
        roots_re[0] = -coeffs[1] / coeffs[0];
        roots_im[0] = 0.0;
        return;
    }
    if (degree == 2) {
        double a = coeffs[0], b = coeffs[1], c = coeffs[2];
        double disc = b * b - 4.0 * a * c;
        if (disc >= 0) {
            roots_re[0] = (-b + sqrt(disc)) / (2.0 * a);
            roots_im[0] = 0.0;
            roots_re[1] = (-b - sqrt(disc)) / (2.0 * a);
            roots_im[1] = 0.0;
        } else {
            roots_re[0] = -b / (2.0 * a);
            roots_im[0] = sqrt(-disc) / (2.0 * a);
            roots_re[1] = roots_re[0];
            roots_im[1] = -roots_im[0];
        }
        return;
    }

    /* Durand-Kerner iteration */
    double *zr = roots_re, *zi = roots_im;
    double a0 = coeffs[0];
    /* Initial guesses on a circle */
    for (int i = 0; i < degree; i++) {
        double angle = 2.0 * M_PI * i / degree + 0.3;
        double radius = pow(fabs(coeffs[degree] / a0), 1.0 / degree) + 1.0;
        zr[i] = radius * cos(angle);
        zi[i] = radius * sin(angle);
    }

    for (int iter = 0; iter < 1000; iter++) {
        double max_delta = 0.0;
        for (int i = 0; i < degree; i++) {
            /* Evaluate polynomial at z[i] */
            double pr = 0.0, pi_val = 0.0;
            for (int k = 0; k <= degree; k++) {
                double c = coeffs[k] / a0;
                int power = degree - k;
                /* Multiply by z^power using repeated complex mult */
                double tr = c, ti = 0.0;
                for (int p = 0; p < power; p++) {
                    double nr = tr * zr[i] - ti * zi[i];
                    double ni = tr * zi[i] + ti * zr[i];
                    tr = nr; ti = ni;
                }
                pr += tr; pi_val += ti;
            }
            /* Compute product of (z[i] - z[j]) for j != i */
            double dr = 1.0, di_val = 0.0;
            for (int j = 0; j < degree; j++) {
                if (j == i) continue;
                double diffr = zr[i] - zr[j];
                double diffi = zi[i] - zi[j];
                double nr = dr * diffr - di_val * diffi;
                double ni = dr * diffi + di_val * diffr;
                dr = nr; di_val = ni;
            }
            /* delta = p(z[i]) / product */
            double denom = dr * dr + di_val * di_val;
            if (denom < 1e-30) denom = 1e-30;
            double deltar = (pr * dr + pi_val * di_val) / denom;
            double deltai = (pi_val * dr - pr * di_val) / denom;
            zr[i] -= deltar;
            zi[i] -= deltai;
            double d = sqrt(deltar * deltar + deltai * deltai);
            if (d > max_delta) max_delta = d;
        }
        if (max_delta < 1e-12) break;
    }
}

void hala_control_root_locus(const HalaTransferFunc *tf,
                             double k_start, double k_end, int npoints,
                             double *k_out,
                             double *roots_re, double *roots_im) {
    int cl_order = tf->den_order;
    double cl_poly[HALA_MAX_POLY];

    for (int ki = 0; ki < npoints; ki++) {
        double K = k_start + (k_end - k_start) * ki / (npoints - 1);
        k_out[ki] = K;

        /* Closed-loop characteristic polynomial: den(s) + K * num(s) */
        memset(cl_poly, 0, sizeof(cl_poly));
        for (int i = 0; i <= tf->den_order; i++)
            cl_poly[i] = tf->den[i];

        int num_offset = tf->den_order - tf->num_order;
        for (int i = 0; i <= tf->num_order; i++)
            cl_poly[i + num_offset] += K * tf->num[i];

        hala_poly_roots(cl_poly, cl_order,
                        &roots_re[ki * cl_order],
                        &roots_im[ki * cl_order]);
    }
}

/* --- Stability Check (Routh-Hurwitz Criterion) --- */
int hala_control_is_stable_rh(const double *den, int order) {
    if (order <= 0) return 1;

    /* Check all coefficients have same sign */
    double sign = den[0] > 0 ? 1.0 : -1.0;
    for (int i = 0; i <= order; i++) {
        if (den[i] * sign <= 0.0) return 0;
    }

    if (order <= 2) return 1;

    /* Build Routh array */
    int rows = order + 1;
    int cols = (order + 2) / 2;
    double *routh = (double *)calloc(rows * cols, sizeof(double));

    /* Fill first two rows */
    for (int j = 0; j < cols; j++) {
        int idx0 = 2 * j;
        int idx1 = 2 * j + 1;
        routh[0 * cols + j] = (idx0 <= order) ? den[idx0] : 0.0;
        routh[1 * cols + j] = (idx1 <= order) ? den[idx1] : 0.0;
    }

    /* Fill remaining rows */
    for (int i = 2; i < rows; i++) {
        double pivot = routh[(i - 1) * cols + 0];
        if (fabs(pivot) < 1e-15) pivot = 1e-15;
        for (int j = 0; j < cols - 1; j++) {
            routh[i * cols + j] = (pivot * routh[(i - 2) * cols + j + 1]
                                   - routh[(i - 2) * cols + 0] * routh[(i - 1) * cols + j + 1])
                                  / (-pivot);
        }
        routh[i * cols + cols - 1] = 0.0;
    }

    /* Check first column for sign changes */
    int stable = 1;
    double prev_sign = routh[0] > 0 ? 1.0 : -1.0;
    for (int i = 1; i < rows; i++) {
        double val = routh[i * cols + 0];
        double cur_sign = val > 0 ? 1.0 : -1.0;
        if (fabs(val) < 1e-15 || cur_sign != prev_sign) {
            stable = 0;
            break;
        }
        prev_sign = cur_sign;
    }

    free(routh);
    return stable;
}

/* ============================================================
 *  DOMAIN 3: ROBOTICS (hala_robot_*)
 * ============================================================ */

/* --- Homogeneous Transformation (4x4) --- */
typedef struct {
    double m[16]; /* column-major 4x4 */
} HalaMat4;

static void hala_mat4_identity(HalaMat4 *m) {
    memset(m->m, 0, sizeof(m->m));
    m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0;
}

static void hala_mat4_mul(const HalaMat4 *a, const HalaMat4 *b, HalaMat4 *out) {
    HalaMat4 tmp;
    for (int c = 0; c < 4; c++) {
        for (int r = 0; r < 4; r++) {
            double sum = 0.0;
            for (int k = 0; k < 4; k++)
                sum += a->m[k * 4 + r] * b->m[c * 4 + k];
            tmp.m[c * 4 + r] = sum;
        }
    }
    *out = tmp;
}

/* DH parameter to transformation matrix */
void hala_robot_dh_to_mat4(double theta, double d, double a, double alpha,
                           HalaMat4 *T) {
    double ct = cos(theta), st = sin(theta);
    double ca = cos(alpha), sa = sin(alpha);
    T->m[0]  = ct;       T->m[4]  = -st * ca;  T->m[8]  = st * sa;   T->m[12] = a * ct;
    T->m[1]  = st;       T->m[5]  = ct * ca;    T->m[9]  = -ct * sa;  T->m[13] = a * st;
    T->m[2]  = 0.0;      T->m[6]  = sa;         T->m[10] = ca;        T->m[14] = d;
    T->m[3]  = 0.0;      T->m[7]  = 0.0;        T->m[11] = 0.0;       T->m[15] = 1.0;
}

/* --- Robot Arm (serial chain) --- */
typedef struct {
    int nlinks;
    double theta[HALA_MAX_LINKS];  /* joint angles (revolute) */
    double d[HALA_MAX_LINKS];      /* link offsets */
    double a[HALA_MAX_LINKS];      /* link lengths */
    double alpha[HALA_MAX_LINKS];  /* link twists */
} HalaRobotArm;

void hala_robot_arm_init(HalaRobotArm *arm, int nlinks,
                         const double *d, const double *a,
                         const double *alpha) {
    arm->nlinks = nlinks;
    memset(arm->theta, 0, sizeof(arm->theta));
    for (int i = 0; i < nlinks; i++) {
        arm->d[i] = d[i];
        arm->a[i] = a[i];
        arm->alpha[i] = alpha[i];
    }
}

/* Forward Kinematics: compute end-effector pose */
void hala_robot_fk(const HalaRobotArm *arm, const double *joint_angles,
                   HalaMat4 *T_end) {
    hala_mat4_identity(T_end);
    for (int i = 0; i < arm->nlinks; i++) {
        HalaMat4 Ti;
        hala_robot_dh_to_mat4(joint_angles[i], arm->d[i], arm->a[i],
                              arm->alpha[i], &Ti);
        HalaMat4 tmp;
        hala_mat4_mul(T_end, &Ti, &tmp);
        *T_end = tmp;
    }
}

/* Jacobian (geometric, 6 x nlinks) */
void hala_robot_jacobian(const HalaRobotArm *arm, const double *q,
                         double *J) {
    int n = arm->nlinks;
    HalaMat4 T[HALA_MAX_LINKS + 1];
    hala_mat4_identity(&T[0]);

    for (int i = 0; i < n; i++) {
        HalaMat4 Ti;
        hala_robot_dh_to_mat4(q[i], arm->d[i], arm->a[i], arm->alpha[i], &Ti);
        hala_mat4_mul(&T[i], &Ti, &T[i + 1]);
    }

    /* End-effector position */
    double pe[3] = { T[n].m[12], T[n].m[13], T[n].m[14] };

    for (int i = 0; i < n; i++) {
        /* z-axis of frame i */
        double zi[3] = { T[i].m[8], T[i].m[9], T[i].m[10] };
        /* origin of frame i */
        double oi[3] = { T[i].m[12], T[i].m[13], T[i].m[14] };
        /* p_e - o_i */
        double d[3] = { pe[0] - oi[0], pe[1] - oi[1], pe[2] - oi[2] };
        /* Linear velocity: z_i x (p_e - o_i) */
        J[0 * n + i] = zi[1] * d[2] - zi[2] * d[1];
        J[1 * n + i] = zi[2] * d[0] - zi[0] * d[2];
        J[2 * n + i] = zi[0] * d[1] - zi[1] * d[0];
        /* Angular velocity: z_i */
        J[3 * n + i] = zi[0];
        J[4 * n + i] = zi[1];
        J[5 * n + i] = zi[2];
    }
}

/* Inverse Kinematics (Jacobian pseudo-inverse, iterative) */
int hala_robot_ik(const HalaRobotArm *arm, const double *target_pos,
                  double *q, int max_iter, double tol) {
    int n = arm->nlinks;
    double *J = (double *)calloc(6 * n, sizeof(double));
    double *JtJ = (double *)calloc(n * n, sizeof(double));
    double *Jt = (double *)calloc(n * 6, sizeof(double));
    double *dq = (double *)calloc(n, sizeof(double));

    for (int iter = 0; iter < max_iter; iter++) {
        HalaMat4 T_end;
        hala_robot_fk(arm, q, &T_end);

        double err[3] = {
            target_pos[0] - T_end.m[12],
            target_pos[1] - T_end.m[13],
            target_pos[2] - T_end.m[14]
        };
        double err_norm = sqrt(err[0]*err[0] + err[1]*err[1] + err[2]*err[2]);
        if (err_norm < tol) {
            free(J); free(JtJ); free(Jt); free(dq);
            return iter;
        }

        hala_robot_jacobian(arm, q, J);

        /* Use only position rows (3 x n) */
        /* J_pos^T (n x 3) */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < 3; j++)
                Jt[i * 3 + j] = J[j * n + i];

        /* JtJ = J_pos^T * J_pos (n x n) + damping */
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                JtJ[i * n + j] = 0.0;
                for (int k = 0; k < 3; k++)
                    JtJ[i * n + j] += Jt[i * 3 + k] * J[k * n + j];
                if (i == j) JtJ[i * n + j] += 1e-6; /* damping */
            }
        }

        /* Solve JtJ * dq = Jt * err using Gauss elimination */
        double *rhs = dq;
        for (int i = 0; i < n; i++) {
            rhs[i] = 0.0;
            for (int k = 0; k < 3; k++)
                rhs[i] += Jt[i * 3 + k] * err[k];
        }

        /* Simple Gauss elimination (small n) */
        double aug[HALA_MAX_LINKS][HALA_MAX_LINKS + 1];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++)
                aug[i][j] = JtJ[i * n + j];
            aug[i][n] = rhs[i];
        }
        for (int col = 0; col < n; col++) {
            /* Partial pivoting */
            int piv = col;
            for (int row = col + 1; row < n; row++)
                if (fabs(aug[row][col]) > fabs(aug[piv][col])) piv = row;
            if (piv != col)
                for (int j = 0; j <= n; j++) {
                    double tmp = aug[col][j]; aug[col][j] = aug[piv][j]; aug[piv][j] = tmp;
                }
            if (fabs(aug[col][col]) < 1e-15) continue;
            for (int row = col + 1; row < n; row++) {
                double f = aug[row][col] / aug[col][col];
                for (int j = col; j <= n; j++)
                    aug[row][j] -= f * aug[col][j];
            }
        }
        for (int i = n - 1; i >= 0; i--) {
            dq[i] = aug[i][n];
            for (int j = i + 1; j < n; j++)
                dq[i] -= aug[i][j] * dq[j];
            dq[i] /= (fabs(aug[i][i]) > 1e-15) ? aug[i][i] : 1e-15;
        }

        for (int i = 0; i < n; i++) q[i] += dq[i];
    }

    free(J); free(JtJ); free(Jt); free(dq);
    return -1; /* did not converge */
}

/* --- Quaternion Operations --- */
typedef struct {
    double w, x, y, z;
} HalaQuat;

HalaQuat hala_robot_quat_mul(HalaQuat a, HalaQuat b) {
    HalaQuat r;
    r.w = a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z;
    r.x = a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y;
    r.y = a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x;
    r.z = a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w;
    return r;
}

HalaQuat hala_robot_quat_conj(HalaQuat q) {
    HalaQuat r = { q.w, -q.x, -q.y, -q.z };
    return r;
}

double hala_robot_quat_norm(HalaQuat q) {
    return sqrt(q.w*q.w + q.x*q.x + q.y*q.y + q.z*q.z);
}

HalaQuat hala_robot_quat_normalize(HalaQuat q) {
    double n = hala_robot_quat_norm(q);
    if (n < 1e-15) n = 1e-15;
    HalaQuat r = { q.w/n, q.x/n, q.y/n, q.z/n };
    return r;
}

/* Quaternion from axis-angle */
HalaQuat hala_robot_quat_from_axis_angle(double ax, double ay, double az,
                                         double angle) {
    double ha = angle * 0.5;
    double s = sin(ha);
    double n = sqrt(ax*ax + ay*ay + az*az);
    if (n < 1e-15) { HalaQuat r = {1,0,0,0}; return r; }
    HalaQuat r = { cos(ha), s*ax/n, s*ay/n, s*az/n };
    return r;
}

/* Quaternion to rotation matrix (3x3, row-major) */
void hala_robot_quat_to_rotmat(HalaQuat q, double *R) {
    q = hala_robot_quat_normalize(q);
    double xx = q.x*q.x, yy = q.y*q.y, zz = q.z*q.z;
    double xy = q.x*q.y, xz = q.x*q.z, yz = q.y*q.z;
    double wx = q.w*q.x, wy = q.w*q.y, wz = q.w*q.z;
    R[0] = 1-2*(yy+zz); R[1] = 2*(xy-wz);   R[2] = 2*(xz+wy);
    R[3] = 2*(xy+wz);   R[4] = 1-2*(xx+zz);  R[5] = 2*(yz-wx);
    R[6] = 2*(xz-wy);   R[7] = 2*(yz+wx);    R[8] = 1-2*(xx+yy);
}

/* SLERP interpolation */
HalaQuat hala_robot_quat_slerp(HalaQuat a, HalaQuat b, double t) {
    double dot = a.w*b.w + a.x*b.x + a.y*b.y + a.z*b.z;
    if (dot < 0.0) { b.w = -b.w; b.x = -b.x; b.y = -b.y; b.z = -b.z; dot = -dot; }
    if (dot > 0.9995) {
        HalaQuat r = { a.w + t*(b.w-a.w), a.x + t*(b.x-a.x),
                       a.y + t*(b.y-a.y), a.z + t*(b.z-a.z) };
        return hala_robot_quat_normalize(r);
    }
    double theta = acos(dot);
    double st = sin(theta);
    double sa = sin((1.0 - t) * theta) / st;
    double sb = sin(t * theta) / st;
    HalaQuat r = { sa*a.w + sb*b.w, sa*a.x + sb*b.x,
                   sa*a.y + sb*b.y, sa*a.z + sb*b.z };
    return r;
}

/* --- Trajectory Planning (cubic polynomial) --- */
void hala_robot_traj_cubic(double q0, double qf, double t0, double tf,
                           double *coeffs) {
    /* q(t) = a0 + a1*t + a2*t^2 + a3*t^3 */
    /* Boundary: q(t0)=q0, q(tf)=qf, qdot(t0)=0, qdot(tf)=0 */
    double T = tf - t0;
    if (fabs(T) < 1e-15) T = 1e-15;
    coeffs[0] = q0;
    coeffs[1] = 0.0;
    coeffs[2] = 3.0 * (qf - q0) / (T * T);
    coeffs[3] = -2.0 * (qf - q0) / (T * T * T);
}

double hala_robot_traj_cubic_eval(const double *coeffs, double t0, double t) {
    double dt = t - t0;
    return coeffs[0] + coeffs[1]*dt + coeffs[2]*dt*dt + coeffs[3]*dt*dt*dt;
}

/* --- Trajectory Planning (quintic polynomial) --- */
void hala_robot_traj_quintic(double q0, double qf, double v0, double vf,
                             double a0, double af, double T,
                             double *coeffs) {
    /* q(t) = c0 + c1*t + c2*t^2 + c3*t^3 + c4*t^4 + c5*t^5 */
    if (fabs(T) < 1e-15) T = 1e-15;
    double T2 = T*T, T3 = T2*T, T4 = T3*T, T5 = T4*T;
    coeffs[0] = q0;
    coeffs[1] = v0;
    coeffs[2] = a0 / 2.0;
    coeffs[3] = (20*(qf-q0) - (8*vf+12*v0)*T - (3*a0-af)*T2) / (2*T3);
    coeffs[4] = (-30*(qf-q0) + (14*vf+16*v0)*T + (3*a0-2*af)*T2) / (2*T4);
    coeffs[5] = (12*(qf-q0) - 6*(vf+v0)*T + (af-a0)*T2) / (2*T5);
}

double hala_robot_traj_quintic_eval(const double *coeffs, double t) {
    return coeffs[0] + coeffs[1]*t + coeffs[2]*t*t + coeffs[3]*t*t*t
           + coeffs[4]*t*t*t*t + coeffs[5]*t*t*t*t*t;
}

/* ============================================================
 *  DOMAIN 4: PHYSICS (hala_phys_*)
 * ============================================================ */

/* --- Particle / Rigid Body --- */
typedef struct {
    double pos[3];
    double vel[3];
    double acc[3];
    double mass;
    double radius;
    int active;
} HalaParticle;

typedef struct {
    HalaParticle particles[HALA_MAX_BODIES];
    int count;
    double gravity[3];
    double damping;
} HalaPhysWorld;

void hala_phys_world_init(HalaPhysWorld *w, double gx, double gy, double gz,
                          double damping) {
    w->count = 0;
    w->gravity[0] = gx; w->gravity[1] = gy; w->gravity[2] = gz;
    w->damping = damping;
}

int hala_phys_add_particle(HalaPhysWorld *w, double x, double y, double z,
                           double mass, double radius) {
    if (w->count >= HALA_MAX_BODIES) return -1;
    int id = w->count++;
    HalaParticle *p = &w->particles[id];
    p->pos[0] = x; p->pos[1] = y; p->pos[2] = z;
    p->vel[0] = p->vel[1] = p->vel[2] = 0.0;
    p->acc[0] = p->acc[1] = p->acc[2] = 0.0;
    p->mass = mass;
    p->radius = radius;
    p->active = 1;
    return id;
}

void hala_phys_set_velocity(HalaPhysWorld *w, int id,
                            double vx, double vy, double vz) {
    if (id < 0 || id >= w->count) return;
    w->particles[id].vel[0] = vx;
    w->particles[id].vel[1] = vy;
    w->particles[id].vel[2] = vz;
}

/* --- N-body gravitational force --- */
static void hala_phys_compute_gravity_forces(HalaPhysWorld *w) {
    double G = 6.674e-11;
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        w->particles[i].acc[0] = w->gravity[0];
        w->particles[i].acc[1] = w->gravity[1];
        w->particles[i].acc[2] = w->gravity[2];
    }
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        for (int j = i + 1; j < w->count; j++) {
            if (!w->particles[j].active) continue;
            double dx = w->particles[j].pos[0] - w->particles[i].pos[0];
            double dy = w->particles[j].pos[1] - w->particles[i].pos[1];
            double dz = w->particles[j].pos[2] - w->particles[i].pos[2];
            double r2 = dx*dx + dy*dy + dz*dz;
            double softening = 1e-10;
            r2 += softening;
            double r = sqrt(r2);
            double F = G * w->particles[i].mass * w->particles[j].mass / r2;
            double fx = F * dx / r, fy = F * dy / r, fz = F * dz / r;
            w->particles[i].acc[0] += fx / w->particles[i].mass;
            w->particles[i].acc[1] += fy / w->particles[i].mass;
            w->particles[i].acc[2] += fz / w->particles[i].mass;
            w->particles[j].acc[0] -= fx / w->particles[j].mass;
            w->particles[j].acc[1] -= fy / w->particles[j].mass;
            w->particles[j].acc[2] -= fz / w->particles[j].mass;
        }
    }
}

/* --- Collision Detection (sphere-sphere) --- */
static void hala_phys_resolve_collisions(HalaPhysWorld *w, double restitution) {
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        for (int j = i + 1; j < w->count; j++) {
            if (!w->particles[j].active) continue;
            double dx = w->particles[j].pos[0] - w->particles[i].pos[0];
            double dy = w->particles[j].pos[1] - w->particles[i].pos[1];
            double dz = w->particles[j].pos[2] - w->particles[i].pos[2];
            double dist = sqrt(dx*dx + dy*dy + dz*dz);
            double min_dist = w->particles[i].radius + w->particles[j].radius;
            if (dist < min_dist && dist > 1e-15) {
                /* Normal */
                double nx = dx/dist, ny = dy/dist, nz = dz/dist;
                /* Relative velocity */
                double dvx = w->particles[j].vel[0] - w->particles[i].vel[0];
                double dvy = w->particles[j].vel[1] - w->particles[i].vel[1];
                double dvz = w->particles[j].vel[2] - w->particles[i].vel[2];
                double vn = dvx*nx + dvy*ny + dvz*nz;
                if (vn > 0) continue; /* separating */
                double mi = w->particles[i].mass;
                double mj = w->particles[j].mass;
                double impulse = -(1.0 + restitution) * vn / (1.0/mi + 1.0/mj);
                w->particles[i].vel[0] -= impulse * nx / mi;
                w->particles[i].vel[1] -= impulse * ny / mi;
                w->particles[i].vel[2] -= impulse * nz / mi;
                w->particles[j].vel[0] += impulse * nx / mj;
                w->particles[j].vel[1] += impulse * ny / mj;
                w->particles[j].vel[2] += impulse * nz / mj;
                /* Separate overlapping particles */
                double overlap = min_dist - dist;
                double total_m = mi + mj;
                w->particles[i].pos[0] -= overlap * (mj/total_m) * nx;
                w->particles[i].pos[1] -= overlap * (mj/total_m) * ny;
                w->particles[i].pos[2] -= overlap * (mj/total_m) * nz;
                w->particles[j].pos[0] += overlap * (mi/total_m) * nx;
                w->particles[j].pos[1] += overlap * (mi/total_m) * ny;
                w->particles[j].pos[2] += overlap * (mi/total_m) * nz;
            }
        }
    }
}

/* --- Verlet Integration Step --- */
void hala_phys_step_verlet(HalaPhysWorld *w, double dt, double restitution) {
    /* Half-step velocity */
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        for (int d = 0; d < 3; d++)
            w->particles[i].vel[d] += 0.5 * w->particles[i].acc[d] * dt;
    }
    /* Update positions */
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        for (int d = 0; d < 3; d++)
            w->particles[i].pos[d] += w->particles[i].vel[d] * dt;
    }
    /* Compute new accelerations */
    hala_phys_compute_gravity_forces(w);
    /* Second half-step velocity */
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        for (int d = 0; d < 3; d++) {
            w->particles[i].vel[d] += 0.5 * w->particles[i].acc[d] * dt;
            w->particles[i].vel[d] *= (1.0 - w->damping * dt);
        }
    }
    hala_phys_resolve_collisions(w, restitution);
}

/* --- RK4 Integration Step --- */
void hala_phys_step_rk4(HalaPhysWorld *w, double dt) {
    int n = w->count;
    double (*k1)[6] = (double(*)[6])calloc(n, sizeof(double[6]));
    double (*k2)[6] = (double(*)[6])calloc(n, sizeof(double[6]));
    double (*k3)[6] = (double(*)[6])calloc(n, sizeof(double[6]));
    double (*k4)[6] = (double(*)[6])calloc(n, sizeof(double[6]));
    double (*save_pos)[3] = (double(*)[3])calloc(n, sizeof(double[3]));
    double (*save_vel)[3] = (double(*)[3])calloc(n, sizeof(double[3]));

    /* Save state */
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            save_pos[i][d] = w->particles[i].pos[d];
            save_vel[i][d] = w->particles[i].vel[d];
        }
    }

    /* k1 */
    hala_phys_compute_gravity_forces(w);
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            k1[i][d]   = w->particles[i].vel[d];
            k1[i][3+d] = w->particles[i].acc[d];
        }
    }

    /* k2 */
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            w->particles[i].pos[d] = save_pos[i][d] + 0.5*dt*k1[i][d];
            w->particles[i].vel[d] = save_vel[i][d] + 0.5*dt*k1[i][3+d];
        }
    }
    hala_phys_compute_gravity_forces(w);
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            k2[i][d]   = w->particles[i].vel[d];
            k2[i][3+d] = w->particles[i].acc[d];
        }
    }

    /* k3 */
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            w->particles[i].pos[d] = save_pos[i][d] + 0.5*dt*k2[i][d];
            w->particles[i].vel[d] = save_vel[i][d] + 0.5*dt*k2[i][3+d];
        }
    }
    hala_phys_compute_gravity_forces(w);
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            k3[i][d]   = w->particles[i].vel[d];
            k3[i][3+d] = w->particles[i].acc[d];
        }
    }

    /* k4 */
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            w->particles[i].pos[d] = save_pos[i][d] + dt*k3[i][d];
            w->particles[i].vel[d] = save_vel[i][d] + dt*k3[i][3+d];
        }
    }
    hala_phys_compute_gravity_forces(w);
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            k4[i][d]   = w->particles[i].vel[d];
            k4[i][3+d] = w->particles[i].acc[d];
        }
    }

    /* Combine */
    for (int i = 0; i < n; i++) {
        for (int d = 0; d < 3; d++) {
            w->particles[i].pos[d] = save_pos[i][d]
                + dt/6.0 * (k1[i][d] + 2*k2[i][d] + 2*k3[i][d] + k4[i][d]);
            w->particles[i].vel[d] = save_vel[i][d]
                + dt/6.0 * (k1[i][3+d] + 2*k2[i][3+d] + 2*k3[i][3+d] + k4[i][3+d]);
            w->particles[i].vel[d] *= (1.0 - w->damping * dt);
        }
    }

    free(k1); free(k2); free(k3); free(k4);
    free(save_pos); free(save_vel);
}

/* --- Kinetic / Potential Energy --- */
double hala_phys_kinetic_energy(const HalaPhysWorld *w) {
    double ke = 0.0;
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        double v2 = w->particles[i].vel[0]*w->particles[i].vel[0]
                   + w->particles[i].vel[1]*w->particles[i].vel[1]
                   + w->particles[i].vel[2]*w->particles[i].vel[2];
        ke += 0.5 * w->particles[i].mass * v2;
    }
    return ke;
}

double hala_phys_gravitational_pe(const HalaPhysWorld *w) {
    double pe = 0.0;
    /* Uniform gravity PE */
    for (int i = 0; i < w->count; i++) {
        if (!w->particles[i].active) continue;
        pe += w->particles[i].mass * (
            w->gravity[0] * w->particles[i].pos[0] +
            w->gravity[1] * w->particles[i].pos[1] +
            w->gravity[2] * w->particles[i].pos[2]);
    }
    return -pe;
}

/* --- Spring-Damper System --- */
typedef struct {
    int p1, p2;       /* particle indices */
    double rest_len;
    double stiffness;
    double damping;
} HalaSpring;

void hala_phys_apply_spring(HalaPhysWorld *w, const HalaSpring *spring) {
    HalaParticle *a = &w->particles[spring->p1];
    HalaParticle *b = &w->particles[spring->p2];
    double dx = b->pos[0] - a->pos[0];
    double dy = b->pos[1] - a->pos[1];
    double dz = b->pos[2] - a->pos[2];
    double dist = sqrt(dx*dx + dy*dy + dz*dz);
    if (dist < 1e-15) return;
    double stretch = dist - spring->rest_len;
    double nx = dx/dist, ny = dy/dist, nz = dz/dist;
    /* Relative velocity along spring */
    double dvx = b->vel[0] - a->vel[0];
    double dvy = b->vel[1] - a->vel[1];
    double dvz = b->vel[2] - a->vel[2];
    double vrel = dvx*nx + dvy*ny + dvz*nz;
    double force = spring->stiffness * stretch + spring->damping * vrel;
    double fx = force * nx, fy = force * ny, fz = force * nz;
    a->acc[0] += fx / a->mass;
    a->acc[1] += fy / a->mass;
    a->acc[2] += fz / a->mass;
    b->acc[0] -= fx / b->mass;
    b->acc[1] -= fy / b->mass;
    b->acc[2] -= fz / b->mass;
}

/* --- Projectile Motion (analytical) --- */
void hala_phys_projectile(double v0, double angle_deg, double g,
                          double *range, double *max_height, double *flight_time) {
    double angle = angle_deg * M_PI / 180.0;
    double vx = v0 * cos(angle);
    double vy = v0 * sin(angle);
    *flight_time = 2.0 * vy / g;
    *range = vx * (*flight_time);
    *max_height = vy * vy / (2.0 * g);
}

/* --- Simple Pendulum (numerical) --- */
void hala_phys_pendulum_sim(double theta0, double omega0, double length,
                            double g, double dt, int nsteps,
                            double *theta_out, double *omega_out) {
    double theta = theta0, omega = omega0;
    for (int i = 0; i < nsteps; i++) {
        theta_out[i] = theta;
        omega_out[i] = omega;
        /* RK4 for theta'' = -(g/L)*sin(theta) */
        double k1t = omega;
        double k1o = -(g/length)*sin(theta);
        double k2t = omega + 0.5*dt*k1o;
        double k2o = -(g/length)*sin(theta + 0.5*dt*k1t);
        double k3t = omega + 0.5*dt*k2o;
        double k3o = -(g/length)*sin(theta + 0.5*dt*k2t);
        double k4t = omega + dt*k3o;
        double k4o = -(g/length)*sin(theta + dt*k3t);
        theta += dt/6.0 * (k1t + 2*k2t + 2*k3t + k4t);
        omega += dt/6.0 * (k1o + 2*k2o + 2*k3o + k4o);
    }
}

/* --- Wave Equation 1D (finite difference) --- */
void hala_phys_wave1d_step(double *u, double *u_prev, double *u_next,
                           int nx, double c, double dx, double dt) {
    double r = c * dt / dx;
    double r2 = r * r;
    for (int i = 1; i < nx - 1; i++) {
        u_next[i] = 2.0*u[i] - u_prev[i] + r2*(u[i+1] - 2.0*u[i] + u[i-1]);
    }
    u_next[0] = 0.0;
    u_next[nx-1] = 0.0;
}

/* --- Heat Equation 1D (finite difference, explicit) --- */
void hala_phys_heat1d_step(double *u, double *u_next, int nx,
                           double alpha, double dx, double dt) {
    double r = alpha * dt / (dx * dx);
    for (int i = 1; i < nx - 1; i++) {
        u_next[i] = u[i] + r * (u[i+1] - 2.0*u[i] + u[i-1]);
    }
    u_next[0] = u[0];
    u_next[nx-1] = u[nx-1];
}

/* ============================================================
 *  DOMAIN 5: GEOMETRY (hala_geom_*)
 * ============================================================ */

typedef struct { double x, y; } HalaVec2;
typedef struct { double x, y, z; } HalaVec3;
typedef struct { int v[3]; } HalaTri;

/* --- 2D Vector Operations --- */
HalaVec2 hala_geom_vec2_add(HalaVec2 a, HalaVec2 b) {
    HalaVec2 r = { a.x+b.x, a.y+b.y }; return r;
}
HalaVec2 hala_geom_vec2_sub(HalaVec2 a, HalaVec2 b) {
    HalaVec2 r = { a.x-b.x, a.y-b.y }; return r;
}
HalaVec2 hala_geom_vec2_scale(HalaVec2 a, double s) {
    HalaVec2 r = { a.x*s, a.y*s }; return r;
}
double hala_geom_vec2_dot(HalaVec2 a, HalaVec2 b) {
    return a.x*b.x + a.y*b.y;
}
double hala_geom_vec2_cross(HalaVec2 a, HalaVec2 b) {
    return a.x*b.y - a.y*b.x;
}
double hala_geom_vec2_len(HalaVec2 a) {
    return sqrt(a.x*a.x + a.y*a.y);
}
HalaVec2 hala_geom_vec2_normalize(HalaVec2 a) {
    double l = hala_geom_vec2_len(a);
    if (l < 1e-15) l = 1e-15;
    HalaVec2 r = { a.x/l, a.y/l }; return r;
}

/* --- 3D Vector Operations --- */
HalaVec3 hala_geom_vec3_add(HalaVec3 a, HalaVec3 b) {
    HalaVec3 r = { a.x+b.x, a.y+b.y, a.z+b.z }; return r;
}
HalaVec3 hala_geom_vec3_sub(HalaVec3 a, HalaVec3 b) {
    HalaVec3 r = { a.x-b.x, a.y-b.y, a.z-b.z }; return r;
}
HalaVec3 hala_geom_vec3_scale(HalaVec3 a, double s) {
    HalaVec3 r = { a.x*s, a.y*s, a.z*s }; return r;
}
double hala_geom_vec3_dot(HalaVec3 a, HalaVec3 b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}
HalaVec3 hala_geom_vec3_cross(HalaVec3 a, HalaVec3 b) {
    HalaVec3 r = { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x };
    return r;
}
double hala_geom_vec3_len(HalaVec3 a) {
    return sqrt(a.x*a.x + a.y*a.y + a.z*a.z);
}
HalaVec3 hala_geom_vec3_normalize(HalaVec3 a) {
    double l = hala_geom_vec3_len(a);
    if (l < 1e-15) l = 1e-15;
    HalaVec3 r = { a.x/l, a.y/l, a.z/l }; return r;
}

/* --- Convex Hull 2D (Andrew's monotone chain) --- */
static int hala_geom_cmp_vec2(const void *a, const void *b) {
    const HalaVec2 *pa = (const HalaVec2 *)a;
    const HalaVec2 *pb = (const HalaVec2 *)b;
    if (pa->x != pb->x) return pa->x < pb->x ? -1 : 1;
    return pa->y < pb->y ? -1 : (pa->y > pb->y ? 1 : 0);
}

int hala_geom_convex_hull_2d(HalaVec2 *pts, int n, HalaVec2 *hull) {
    if (n < 3) {
        for (int i = 0; i < n; i++) hull[i] = pts[i];
        return n;
    }
    qsort(pts, n, sizeof(HalaVec2), hala_geom_cmp_vec2);
    int k = 0;
    /* Lower hull */
    for (int i = 0; i < n; i++) {
        while (k >= 2) {
            HalaVec2 ab = hala_geom_vec2_sub(hull[k-1], hull[k-2]);
            HalaVec2 ac = hala_geom_vec2_sub(pts[i], hull[k-2]);
            if (hala_geom_vec2_cross(ab, ac) > 0) break;
            k--;
        }
        hull[k++] = pts[i];
    }
    /* Upper hull */
    int lower_size = k + 1;
    for (int i = n - 2; i >= 0; i--) {
        while (k >= lower_size) {
            HalaVec2 ab = hala_geom_vec2_sub(hull[k-1], hull[k-2]);
            HalaVec2 ac = hala_geom_vec2_sub(pts[i], hull[k-2]);
            if (hala_geom_vec2_cross(ab, ac) > 0) break;
            k--;
        }
        hull[k++] = pts[i];
    }
    return k - 1; /* last point == first point */
}

/* --- Polygon Area (2D, signed) --- */
double hala_geom_polygon_area(const HalaVec2 *pts, int n) {
    double area = 0.0;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area += pts[i].x * pts[j].y - pts[j].x * pts[i].y;
    }
    return area * 0.5;
}

/* --- Point in Polygon (ray casting) --- */
int hala_geom_point_in_polygon(HalaVec2 p, const HalaVec2 *poly, int n) {
    int inside = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        if (((poly[i].y > p.y) != (poly[j].y > p.y)) &&
            (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y)
                    / (poly[j].y - poly[i].y) + poly[i].x))
            inside = !inside;
    }
    return inside;
}

/* --- Line Segment Intersection --- */
int hala_geom_segment_intersect(HalaVec2 a1, HalaVec2 a2,
                                HalaVec2 b1, HalaVec2 b2,
                                HalaVec2 *intersection) {
    HalaVec2 d1 = hala_geom_vec2_sub(a2, a1);
    HalaVec2 d2 = hala_geom_vec2_sub(b2, b1);
    double cross = hala_geom_vec2_cross(d1, d2);
    if (fabs(cross) < 1e-15) return 0; /* parallel */
    HalaVec2 d = hala_geom_vec2_sub(b1, a1);
    double t = hala_geom_vec2_cross(d, d2) / cross;
    double u = hala_geom_vec2_cross(d, d1) / cross;
    if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0) {
        intersection->x = a1.x + t * d1.x;
        intersection->y = a1.y + t * d1.y;
        return 1;
    }
    return 0;
}

/* --- Triangle Area (3D) --- */
double hala_geom_triangle_area_3d(HalaVec3 a, HalaVec3 b, HalaVec3 c) {
    HalaVec3 ab = hala_geom_vec3_sub(b, a);
    HalaVec3 ac = hala_geom_vec3_sub(c, a);
    HalaVec3 cross = hala_geom_vec3_cross(ab, ac);
    return 0.5 * hala_geom_vec3_len(cross);
}

/* --- Ray-Triangle Intersection (Moller-Trumbore) --- */
int hala_geom_ray_triangle(HalaVec3 origin, HalaVec3 dir,
                           HalaVec3 v0, HalaVec3 v1, HalaVec3 v2,
                           double *t, double *u, double *v) {
    HalaVec3 e1 = hala_geom_vec3_sub(v1, v0);
    HalaVec3 e2 = hala_geom_vec3_sub(v2, v0);
    HalaVec3 h = hala_geom_vec3_cross(dir, e2);
    double a = hala_geom_vec3_dot(e1, h);
    if (fabs(a) < 1e-15) return 0;
    double f = 1.0 / a;
    HalaVec3 s = hala_geom_vec3_sub(origin, v0);
    *u = f * hala_geom_vec3_dot(s, h);
    if (*u < 0.0 || *u > 1.0) return 0;
    HalaVec3 q = hala_geom_vec3_cross(s, e1);
    *v = f * hala_geom_vec3_dot(dir, q);
    if (*v < 0.0 || *u + *v > 1.0) return 0;
    *t = f * hala_geom_vec3_dot(e2, q);
    return *t > 1e-15;
}

/* --- Ray-Sphere Intersection --- */
int hala_geom_ray_sphere(HalaVec3 origin, HalaVec3 dir,
                         HalaVec3 center, double radius,
                         double *t1, double *t2) {
    HalaVec3 oc = hala_geom_vec3_sub(origin, center);
    double a = hala_geom_vec3_dot(dir, dir);
    double b = 2.0 * hala_geom_vec3_dot(oc, dir);
    double c = hala_geom_vec3_dot(oc, oc) - radius * radius;
    double disc = b*b - 4*a*c;
    if (disc < 0) return 0;
    double sq = sqrt(disc);
    *t1 = (-b - sq) / (2*a);
    *t2 = (-b + sq) / (2*a);
    return 1;
}

/* --- Ray-AABB Intersection --- */
int hala_geom_ray_aabb(HalaVec3 origin, HalaVec3 dir,
                       HalaVec3 bmin, HalaVec3 bmax,
                       double *tmin, double *tmax) {
    double t0 = 0.0, t1 = 1e30;
    double *o = &origin.x, *d = &dir.x;
    double *mn = &bmin.x, *mx = &bmax.x;
    for (int i = 0; i < 3; i++) {
        if (fabs(d[i]) < 1e-15) {
            if (o[i] < mn[i] || o[i] > mx[i]) return 0;
        } else {
            double inv = 1.0 / d[i];
            double tn = (mn[i] - o[i]) * inv;
            double tf = (mx[i] - o[i]) * inv;
            if (tn > tf) { double tmp = tn; tn = tf; tf = tmp; }
            if (tn > t0) t0 = tn;
            if (tf < t1) t1 = tf;
            if (t0 > t1) return 0;
        }
    }
    *tmin = t0; *tmax = t1;
    return 1;
}

/* --- Closest Point on Line Segment --- */
HalaVec3 hala_geom_closest_point_segment(HalaVec3 p, HalaVec3 a, HalaVec3 b) {
    HalaVec3 ab = hala_geom_vec3_sub(b, a);
    HalaVec3 ap = hala_geom_vec3_sub(p, a);
    double t = hala_geom_vec3_dot(ap, ab) / (hala_geom_vec3_dot(ab, ab) + 1e-30);
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    HalaVec3 r = hala_geom_vec3_add(a, hala_geom_vec3_scale(ab, t));
    return r;
}

/* --- Mesh Surface Area --- */
double hala_geom_mesh_surface_area(const HalaVec3 *verts, const HalaTri *tris,
                                   int ntris) {
    double area = 0.0;
    for (int i = 0; i < ntris; i++) {
        area += hala_geom_triangle_area_3d(
            verts[tris[i].v[0]], verts[tris[i].v[1]], verts[tris[i].v[2]]);
    }
    return area;
}

/* --- Mesh Volume (closed mesh, signed) --- */
double hala_geom_mesh_volume(const HalaVec3 *verts, const HalaTri *tris,
                             int ntris) {
    double vol = 0.0;
    for (int i = 0; i < ntris; i++) {
        HalaVec3 a = verts[tris[i].v[0]];
        HalaVec3 b = verts[tris[i].v[1]];
        HalaVec3 c = verts[tris[i].v[2]];
        vol += hala_geom_vec3_dot(a, hala_geom_vec3_cross(b, c));
    }
    return vol / 6.0;
}

/* --- Bounding Box --- */
void hala_geom_aabb(const HalaVec3 *pts, int n, HalaVec3 *bmin, HalaVec3 *bmax) {
    if (n <= 0) return;
    *bmin = *bmax = pts[0];
    for (int i = 1; i < n; i++) {
        if (pts[i].x < bmin->x) bmin->x = pts[i].x;
        if (pts[i].y < bmin->y) bmin->y = pts[i].y;
        if (pts[i].z < bmin->z) bmin->z = pts[i].z;
        if (pts[i].x > bmax->x) bmax->x = pts[i].x;
        if (pts[i].y > bmax->y) bmax->y = pts[i].y;
        if (pts[i].z > bmax->z) bmax->z = pts[i].z;
    }
}

/* --- Barycentric Coordinates --- */
void hala_geom_barycentric(HalaVec3 p, HalaVec3 a, HalaVec3 b, HalaVec3 c,
                           double *u, double *v, double *w) {
    HalaVec3 v0 = hala_geom_vec3_sub(b, a);
    HalaVec3 v1 = hala_geom_vec3_sub(c, a);
    HalaVec3 v2 = hala_geom_vec3_sub(p, a);
    double d00 = hala_geom_vec3_dot(v0, v0);
    double d01 = hala_geom_vec3_dot(v0, v1);
    double d11 = hala_geom_vec3_dot(v1, v1);
    double d20 = hala_geom_vec3_dot(v2, v0);
    double d21 = hala_geom_vec3_dot(v2, v1);
    double denom = d00 * d11 - d01 * d01;
    if (fabs(denom) < 1e-15) denom = 1e-15;
    *v = (d11 * d20 - d01 * d21) / denom;
    *w = (d00 * d21 - d01 * d20) / denom;
    *u = 1.0 - *v - *w;
}

/* ============================================================
 *  TEST SUITE
 * ============================================================ */

#define HALA_TEST_ASSERT(cond, msg) do { \
    if (!(cond)) { \
        printf("  FAIL: %s\n", msg); \
        fails++; \
    } else { \
        passes++; \
    } \
} while(0)

static int test_comm(void) {
    int passes = 0, fails = 0;
    printf("[COMM] Running communications tests...\n");

    /* BPSK round-trip */
    {
        int bits[8] = {1,0,1,1,0,0,1,0};
        double sym[8];
        int rx[8];
        hala_comm_bpsk_modulate(bits, sym, 8);
        hala_comm_bpsk_demodulate(sym, rx, 8);
        int ok = 1;
        for (int i = 0; i < 8; i++) if (bits[i] != rx[i]) ok = 0;
        HALA_TEST_ASSERT(ok, "BPSK round-trip");
    }

    /* QPSK round-trip */
    {
        int bits[8] = {1,0,1,1,0,0,1,0};
        double I[4], Q[4];
        int rx[8];
        hala_comm_qpsk_modulate(bits, I, Q, 8);
        hala_comm_qpsk_demodulate(I, Q, rx, 4);
        int ok = 1;
        for (int i = 0; i < 8; i++) if (bits[i] != rx[i]) ok = 0;
        HALA_TEST_ASSERT(ok, "QPSK round-trip");
    }

    /* 16-QAM round-trip */
    {
        int bits[16] = {1,0,1,1,0,0,1,0,1,1,0,1,0,0,1,1};
        double I[4], Q[4];
        int rx[16];
        hala_comm_qam_modulate(bits, I, Q, 16, 16);
        hala_comm_qam_demodulate(I, Q, rx, 4, 16);
        int ok = 1;
        for (int i = 0; i < 16; i++) if (bits[i] != rx[i]) ok = 0;
        HALA_TEST_ASSERT(ok, "16-QAM round-trip");
    }

    /* Convolutional encode + Viterbi decode */
    {
        int input[8] = {1,0,1,1,0,0,1,0};
        int encoded[16], decoded[8];
        hala_comm_conv_encode(input, encoded, 8);
        hala_comm_viterbi_decode(encoded, decoded, 8);
        int ok = 1;
        for (int i = 0; i < 8; i++) if (input[i] != decoded[i]) ok = 0;
        HALA_TEST_ASSERT(ok, "Conv encode + Viterbi decode");
    }

    /* CRC consistency */
    {
        unsigned char data[] = {0x01, 0x02, 0x03, 0x04};
        unsigned char c8a = hala_comm_crc8(data, 4);
        unsigned char c8b = hala_comm_crc8(data, 4);
        HALA_TEST_ASSERT(c8a == c8b, "CRC8 consistency");
        unsigned short c16 = hala_comm_crc16(data, 4);
        HALA_TEST_ASSERT(c16 != 0, "CRC16 non-zero");
        unsigned int c32 = hala_comm_crc32(data, 4);
        HALA_TEST_ASSERT(c32 != 0, "CRC32 non-zero");
    }

    /* BER = 0 for identical sequences */
    {
        int a[8] = {1,0,1,1,0,0,1,0};
        double ber = hala_comm_ber(a, a, 8);
        HALA_TEST_ASSERT(ber == 0.0, "BER zero for identical");
    }

    printf("[COMM] %d passed, %d failed\n", passes, fails);
    return fails;
}

static int test_control(void) {
    int passes = 0, fails = 0;
    printf("[CTRL] Running control systems tests...\n");

    /* TF evaluation: H(s) = 1/(s+1) at w=0 should give mag=1 */
    {
        HalaTransferFunc tf;
        double num[] = {1.0};
        double den[] = {1.0, 1.0};
        hala_control_tf_init(&tf, num, 0, den, 1);
        double mag, phase;
        hala_control_tf_eval(&tf, 0.0, &mag, &phase);
        HALA_TEST_ASSERT(fabs(mag - 1.0) < 1e-10, "TF eval at w=0");
    }

    /* PID basic test */
    {
        HalaPID pid;
        hala_control_pid_init(&pid, 1.0, 0.1, 0.01, -10.0, 10.0);
        double out = hala_control_pid_update(&pid, 1.0, 0.0, 0.01);
        HALA_TEST_ASSERT(out > 0.0, "PID positive output for positive error");
        hala_control_pid_reset(&pid);
        HALA_TEST_ASSERT(pid.integral == 0.0, "PID reset");
    }

    /* State space simulation: integrator x_dot = u, y = x */
    {
        HalaStateSpace ss;
        double A[] = {0.0}, B[] = {1.0}, C[] = {1.0}, D[] = {0.0};
        hala_control_ss_init(&ss, 1, 1, 1, A, B, C, D);
        double x[1] = {0.0};
        double u[100], y[100];
        for (int i = 0; i < 100; i++) u[i] = 1.0; /* constant input */
        hala_control_ss_simulate(&ss, u, y, x, 100, 0.01);
        /* After 100 steps of dt=0.01 with u=1, x should be ~1.0 */
        HALA_TEST_ASSERT(fabs(x[0] - 1.0) < 0.02, "SS integrator simulation");
    }

    /* Stability check: s+1 is stable, s^2+s-1 is not */
    {
        double stable_den[] = {1.0, 1.0};
        HALA_TEST_ASSERT(hala_control_is_stable_rh(stable_den, 1), "Stable poly");
        double unstable_den[] = {1.0, 1.0, -1.0};
        HALA_TEST_ASSERT(!hala_control_is_stable_rh(unstable_den, 2), "Unstable poly");
    }

    /* Bode plot: check array is filled */
    {
        HalaTransferFunc tf;
        double num[] = {1.0};
        double den[] = {1.0, 1.0};
        hala_control_tf_init(&tf, num, 0, den, 1);
        double w[10], mag[10], ph[10];
        hala_control_bode(&tf, 0.01, 100.0, w, mag, ph, 10);
        HALA_TEST_ASSERT(w[0] > 0.0 && w[9] > w[0], "Bode frequency range");
    }

    printf("[CTRL] %d passed, %d failed\n", passes, fails);
    return fails;
}

static int test_robot(void) {
    int passes = 0, fails = 0;
    printf("[ROBO] Running robotics tests...\n");

    /* DH identity: zero params -> identity */
    {
        HalaMat4 T;
        hala_robot_dh_to_mat4(0, 0, 0, 0, &T);
        HALA_TEST_ASSERT(fabs(T.m[0] - 1.0) < 1e-10 && fabs(T.m[15] - 1.0) < 1e-10,
                         "DH zero params -> identity");
    }

    /* FK: 2-link planar arm */
    {
        HalaRobotArm arm;
        double d[] = {0, 0}, a[] = {1.0, 1.0}, alpha[] = {0, 0};
        hala_robot_arm_init(&arm, 2, d, a, alpha);
        double q[] = {0.0, 0.0};
        HalaMat4 T;
        hala_robot_fk(&arm, q, &T);
        /* End effector at (2, 0, 0) */
        HALA_TEST_ASSERT(fabs(T.m[12] - 2.0) < 1e-10, "FK 2-link x=2");
        HALA_TEST_ASSERT(fabs(T.m[13]) < 1e-10, "FK 2-link y=0");
    }

    /* Quaternion operations */
    {
        HalaQuat q = {1, 0, 0, 0};
        double n = hala_robot_quat_norm(q);
        HALA_TEST_ASSERT(fabs(n - 1.0) < 1e-10, "Quat identity norm");

        HalaQuat a = hala_robot_quat_from_axis_angle(0, 0, 1, M_PI/2);
        HalaQuat b = hala_robot_quat_conj(a);
        HalaQuat ab = hala_robot_quat_mul(a, b);
        HALA_TEST_ASSERT(fabs(ab.w - 1.0) < 1e-10, "Quat * conj = identity");
    }

    /* SLERP endpoints */
    {
        HalaQuat a = {1, 0, 0, 0};
        HalaQuat b = hala_robot_quat_from_axis_angle(0, 0, 1, M_PI/2);
        HalaQuat s0 = hala_robot_quat_slerp(a, b, 0.0);
        HalaQuat s1 = hala_robot_quat_slerp(a, b, 1.0);
        HALA_TEST_ASSERT(fabs(s0.w - a.w) < 1e-10, "SLERP t=0");
        HALA_TEST_ASSERT(fabs(s1.w - b.w) < 1e-6, "SLERP t=1");
    }

    /* Cubic trajectory */
    {
        double c[4];
        hala_robot_traj_cubic(0.0, 1.0, 0.0, 1.0, c);
        double q0 = hala_robot_traj_cubic_eval(c, 0.0, 0.0);
        double q1 = hala_robot_traj_cubic_eval(c, 0.0, 1.0);
        HALA_TEST_ASSERT(fabs(q0) < 1e-10, "Cubic traj q(0)=0");
        HALA_TEST_ASSERT(fabs(q1 - 1.0) < 1e-10, "Cubic traj q(1)=1");
    }

    printf("[ROBO] %d passed, %d failed\n", passes, fails);
    return fails;
}

static int test_physics(void) {
    int passes = 0, fails = 0;
    printf("[PHYS] Running physics tests...\n");

    /* Free fall: particle under gravity */
    {
        HalaPhysWorld w;
        hala_phys_world_init(&w, 0, -9.81, 0, 0.0);
        hala_phys_add_particle(&w, 0, 100, 0, 1.0, 0.1);
        for (int i = 0; i < 100; i++)
            hala_phys_step_verlet(&w, 0.01, 0.9);
        /* After 1s, y should be ~100 - 0.5*9.81*1 = ~95.1 */
        HALA_TEST_ASSERT(w.particles[0].pos[1] < 100.0, "Free fall: y decreased");
        HALA_TEST_ASSERT(w.particles[0].pos[1] > 90.0, "Free fall: y reasonable");
    }

    /* Energy conservation (no damping, no gravity) */
    {
        HalaPhysWorld w;
        hala_phys_world_init(&w, 0, 0, 0, 0.0);
        hala_phys_add_particle(&w, 0, 0, 0, 1.0, 0.5);
        hala_phys_set_velocity(&w, 0, 1.0, 0, 0);
        double ke0 = hala_phys_kinetic_energy(&w);
        for (int i = 0; i < 100; i++)
            hala_phys_step_verlet(&w, 0.01, 1.0);
        double ke1 = hala_phys_kinetic_energy(&w);
        HALA_TEST_ASSERT(fabs(ke0 - ke1) < 1e-6, "KE conservation (no forces)");
    }

    /* Projectile motion */
    {
        double range, height, time;
        hala_phys_projectile(10.0, 45.0, 9.81, &range, &height, &time);
        HALA_TEST_ASSERT(fabs(range - 10.19368) < 0.01, "Projectile range");
        HALA_TEST_ASSERT(height > 0.0, "Projectile max height > 0");
        HALA_TEST_ASSERT(time > 0.0, "Projectile flight time > 0");
    }

    /* Pendulum: small angle should oscillate */
    {
        double theta[200], omega[200];
        hala_phys_pendulum_sim(0.1, 0.0, 1.0, 9.81, 0.01, 200, theta, omega);
        /* Should return near initial angle after one period (~2*pi*sqrt(L/g) ~ 2.0s) */
        HALA_TEST_ASSERT(fabs(theta[0] - 0.1) < 1e-10, "Pendulum initial angle");
        /* Energy should be roughly conserved: check it oscillates */
        int sign_changes = 0;
        for (int i = 1; i < 200; i++)
            if ((theta[i] > 0) != (theta[i-1] > 0)) sign_changes++;
        HALA_TEST_ASSERT(sign_changes >= 2, "Pendulum oscillates");
    }

    /* Wave equation: initial pulse should propagate */
    {
        int nx = 50;
        double u[50] = {0}, u_prev[50] = {0}, u_next[50] = {0};
        /* Initial pulse in center */
        u[25] = 1.0; u_prev[25] = 1.0;
        for (int step = 0; step < 10; step++) {
            hala_phys_wave1d_step(u, u_prev, u_next, nx, 1.0, 0.1, 0.05);
            memcpy(u_prev, u, nx * sizeof(double));
            memcpy(u, u_next, nx * sizeof(double));
        }
        /* Energy should have spread from center */
        double center_energy = u[25] * u[25];
        double total_energy = 0;
        for (int i = 0; i < nx; i++) total_energy += u[i] * u[i];
        HALA_TEST_ASSERT(total_energy > 0.0, "Wave: energy exists");
        HALA_TEST_ASSERT(center_energy < total_energy, "Wave: energy spread");
    }

    printf("[PHYS] %d passed, %d failed\n", passes, fails);
    return fails;
}

static int test_geometry(void) {
    int passes = 0, fails = 0;
    printf("[GEOM] Running geometry tests...\n");

    /* Vec2 operations */
    {
        HalaVec2 a = {1, 0}, b = {0, 1};
        HalaVec2 c = hala_geom_vec2_add(a, b);
        HALA_TEST_ASSERT(fabs(c.x - 1.0) < 1e-10 && fabs(c.y - 1.0) < 1e-10,
                         "Vec2 add");
        double d = hala_geom_vec2_dot(a, b);
        HALA_TEST_ASSERT(fabs(d) < 1e-10, "Vec2 dot orthogonal");
        double cr = hala_geom_vec2_cross(a, b);
        HALA_TEST_ASSERT(fabs(cr - 1.0) < 1e-10, "Vec2 cross");
    }

    /* Vec3 operations */
    {
        HalaVec3 a = {1, 0, 0}, b = {0, 1, 0};
        HalaVec3 c = hala_geom_vec3_cross(a, b);
        HALA_TEST_ASSERT(fabs(c.z - 1.0) < 1e-10, "Vec3 cross z");
        double l = hala_geom_vec3_len(a);
        HALA_TEST_ASSERT(fabs(l - 1.0) < 1e-10, "Vec3 len unit");
    }

    /* Convex hull */
    {
        HalaVec2 pts[] = {{0,0},{1,0},{0.5,0.5},{1,1},{0,1}};
        HalaVec2 hull[10];
        int nh = hala_geom_convex_hull_2d(pts, 5, hull);
        HALA_TEST_ASSERT(nh == 4, "Convex hull 4 vertices");
    }

    /* Polygon area: unit square */
    {
        HalaVec2 sq[] = {{0,0},{1,0},{1,1},{0,1}};
        double area = hala_geom_polygon_area(sq, 4);
        HALA_TEST_ASSERT(fabs(fabs(area) - 1.0) < 1e-10, "Polygon area unit square");
    }

    /* Point in polygon */
    {
        HalaVec2 sq[] = {{0,0},{1,0},{1,1},{0,1}};
        HalaVec2 inside = {0.5, 0.5};
        HalaVec2 outside = {2.0, 2.0};
        HALA_TEST_ASSERT(hala_geom_point_in_polygon(inside, sq, 4), "Point inside");
        HALA_TEST_ASSERT(!hala_geom_point_in_polygon(outside, sq, 4), "Point outside");
    }

    /* Segment intersection */
    {
        HalaVec2 a1 = {0,0}, a2 = {1,1}, b1 = {0,1}, b2 = {1,0};
        HalaVec2 isect;
        int hit = hala_geom_segment_intersect(a1, a2, b1, b2, &isect);
        HALA_TEST_ASSERT(hit, "Segments intersect");
        HALA_TEST_ASSERT(fabs(isect.x - 0.5) < 1e-10, "Intersection at (0.5, 0.5)");
    }

    /* Triangle area 3D */
    {
        HalaVec3 a = {0,0,0}, b = {1,0,0}, c = {0,1,0};
        double area = hala_geom_triangle_area_3d(a, b, c);
        HALA_TEST_ASSERT(fabs(area - 0.5) < 1e-10, "Triangle area 0.5");
    }

    /* Ray-triangle intersection */
    {
        HalaVec3 origin = {0.25, 0.25, -1};
        HalaVec3 dir = {0, 0, 1};
        HalaVec3 v0 = {0,0,0}, v1 = {1,0,0}, v2 = {0,1,0};
        double t, u, v;
        int hit = hala_geom_ray_triangle(origin, dir, v0, v1, v2, &t, &u, &v);
        HALA_TEST_ASSERT(hit, "Ray-triangle hit");
        HALA_TEST_ASSERT(fabs(t - 1.0) < 1e-10, "Ray-triangle t=1");
    }

    /* Ray-sphere intersection */
    {
        HalaVec3 origin = {0, 0, -5};
        HalaVec3 dir = {0, 0, 1};
        HalaVec3 center = {0, 0, 0};
        double t1, t2;
        int hit = hala_geom_ray_sphere(origin, dir, center, 1.0, &t1, &t2);
        HALA_TEST_ASSERT(hit, "Ray-sphere hit");
        HALA_TEST_ASSERT(fabs(t1 - 4.0) < 1e-10, "Ray-sphere t1=4");
        HALA_TEST_ASSERT(fabs(t2 - 6.0) < 1e-10, "Ray-sphere t2=6");
    }

    /* AABB */
    {
        HalaVec3 pts[] = {{-1,-2,-3},{4,5,6},{0,0,0}};
        HalaVec3 bmin, bmax;
        hala_geom_aabb(pts, 3, &bmin, &bmax);
        HALA_TEST_ASSERT(fabs(bmin.x - (-1)) < 1e-10, "AABB min x");
        HALA_TEST_ASSERT(fabs(bmax.z - 6.0) < 1e-10, "AABB max z");
    }

    /* Barycentric coordinates */
    {
        HalaVec3 a = {0,0,0}, b = {1,0,0}, c = {0,1,0};
        HalaVec3 p = {0.25, 0.25, 0};
        double u, v, w;
        hala_geom_barycentric(p, a, b, c, &u, &v, &w);
        HALA_TEST_ASSERT(fabs(u + v + w - 1.0) < 1e-10, "Barycentric sum=1");
        HALA_TEST_ASSERT(u > 0 && v > 0 && w > 0, "Barycentric all positive");
    }

    printf("[GEOM] %d passed, %d failed\n", passes, fails);
    return fails;
}

/* --- Main Test Runner --- */
void hala_domains_run_tests(void) {
    printf("========================================\n");
    printf("  HaLa Domains Test Suite\n");
    printf("========================================\n");

    hala_srand(42);

    int total_fails = 0;
    total_fails += test_comm();
    total_fails += test_control();
    total_fails += test_robot();
    total_fails += test_physics();
    total_fails += test_geometry();

    printf("========================================\n");
    if (total_fails == 0)
        printf("  ALL TESTS PASSED\n");
    else
        printf("  %d TEST(S) FAILED\n", total_fails);
    printf("========================================\n");
}

/* ============================================================
 *  PUBLIC API WRAPPERS
 *  Thin wrappers matching the header-declared signatures.
 *  These adapt the internal implementations above.
 * ============================================================ */

#include <stdint.h>

/* --- Communications wrappers --- */

void hala_comm_bpsk_mod(const uint8_t *bits, double *symbols, int n) {
    for (int i = 0; i < n; i++) {
        int b = bits[i];
        hala_comm_bpsk_modulate(&b, &symbols[i], 1);
    }
}

void hala_comm_bpsk_demod(const double *symbols, uint8_t *bits, int n) {
    for (int i = 0; i < n; i++) {
        int b;
        hala_comm_bpsk_demodulate(&symbols[i], &b, 1);
        bits[i] = (uint8_t)b;
    }
}

void hala_comm_qpsk_mod(const uint8_t *bits, double *I, double *Q, int n_bits) {
    int *tmp_bits = (int *)malloc(n_bits * sizeof(int));
    if (!tmp_bits) return;
    for (int i = 0; i < n_bits; i++) tmp_bits[i] = bits[i];
    hala_comm_qpsk_modulate(tmp_bits, I, Q, n_bits);
    free(tmp_bits);
}

void hala_comm_awgn(double *signal, int n, double snr_db) {
    /* In-place AWGN: use the existing channel function with input == output */
    double snr_lin = pow(10.0, snr_db / 10.0);
    double noise_std = 1.0 / sqrt(2.0 * snr_lin);
    for (int i = 0; i < n; i++)
        signal[i] += noise_std * hala_rand_gauss();
}

/* --- Control wrapper --- */

void hala_control_pid(const double *error, double *output, int n,
                      double kp, double ki, double kd, double dt) {
    HalaPID pid;
    hala_control_pid_init(&pid, kp, ki, kd, -1e30, 1e30);
    for (int i = 0; i < n; i++) {
        /* PID update expects (setpoint, measurement, dt).
           With error = setpoint - measurement, use setpoint=error, measurement=0 */
        output[i] = hala_control_pid_update(&pid, error[i], 0.0, dt);
    }
}

/* --- Robotics wrappers --- */

void hala_robot_fk_2link(double l1, double l2, double q1, double q2,
                         double *x, double *y) {
    /* Analytical 2-link planar forward kinematics */
    *x = l1 * cos(q1) + l2 * cos(q1 + q2);
    *y = l1 * sin(q1) + l2 * sin(q1 + q2);
}

void hala_robot_ik_2link(double l1, double l2, double x, double y,
                         double *q1, double *q2) {
    /* Analytical 2-link planar inverse kinematics (elbow-up solution) */
    double r2 = x * x + y * y;
    double cos_q2 = (r2 - l1 * l1 - l2 * l2) / (2.0 * l1 * l2);
    if (cos_q2 > 1.0) cos_q2 = 1.0;
    if (cos_q2 < -1.0) cos_q2 = -1.0;
    *q2 = acos(cos_q2);
    double k1 = l1 + l2 * cos(*q2);
    double k2 = l2 * sin(*q2);
    *q1 = atan2(y, x) - atan2(k2, k1);
}

void hala_robot_jacobian_2link(double l1, double l2, double q1, double q2,
                               double J[4]) {
    /* 2x2 Jacobian for planar 2-link arm:
       J = [ dx/dq1  dx/dq2 ]   = [ -l1*s1 - l2*s12   -l2*s12 ]
           [ dy/dq1  dy/dq2 ]     [  l1*c1 + l2*c12    l2*c12  ]
       Stored row-major: J[0]=dx/dq1, J[1]=dx/dq2, J[2]=dy/dq1, J[3]=dy/dq2 */
    double s1 = sin(q1), c1 = cos(q1);
    double s12 = sin(q1 + q2), c12 = cos(q1 + q2);
    J[0] = -l1 * s1 - l2 * s12;
    J[1] = -l2 * s12;
    J[2] =  l1 * c1 + l2 * c12;
    J[3] =  l2 * c12;
}

/* --- Physics wrappers --- */

void hala_phys_spring_mass(double *x, double *v, int n_steps,
                           double dt, double k, double m, double b) {
    /* 1D spring-mass-damper: m*x'' = -k*x - b*x'
       Euler integration, x[0]/v[0] are initial conditions on entry */
    double pos = x[0], vel = v[0];
    for (int i = 0; i < n_steps; i++) {
        x[i] = pos;
        v[i] = vel;
        double acc = (-k * pos - b * vel) / m;
        vel += acc * dt;
        pos += vel * dt;
    }
}

void hala_phys_nbody(double *pos, double *vel, const double *mass,
                     int n, int steps, double dt, double G) {
    /* Flat-array N-body simulation.
       pos: n*3 (x,y,z per body), vel: n*3, mass: n.
       Uses velocity-Verlet integration with the given G constant. */
    double *acc = (double *)calloc(n * 3, sizeof(double));
    if (!acc) return;

    /* Compute initial accelerations */
    for (int i = 0; i < n * 3; i++) acc[i] = 0.0;
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            double dx = pos[j*3+0] - pos[i*3+0];
            double dy = pos[j*3+1] - pos[i*3+1];
            double dz = pos[j*3+2] - pos[i*3+2];
            double r2 = dx*dx + dy*dy + dz*dz + 1e-10;
            double r = sqrt(r2);
            double F = G * mass[i] * mass[j] / r2;
            double fx = F * dx / r, fy = F * dy / r, fz = F * dz / r;
            acc[i*3+0] += fx / mass[i]; acc[i*3+1] += fy / mass[i]; acc[i*3+2] += fz / mass[i];
            acc[j*3+0] -= fx / mass[j]; acc[j*3+1] -= fy / mass[j]; acc[j*3+2] -= fz / mass[j];
        }
    }

    for (int s = 0; s < steps; s++) {
        /* Half-step velocity + full-step position */
        for (int i = 0; i < n * 3; i++) {
            vel[i] += 0.5 * acc[i] * dt;
            pos[i] += vel[i] * dt;
        }
        /* Recompute accelerations */
        for (int i = 0; i < n * 3; i++) acc[i] = 0.0;
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                double dx = pos[j*3+0] - pos[i*3+0];
                double dy = pos[j*3+1] - pos[i*3+1];
                double dz = pos[j*3+2] - pos[i*3+2];
                double r2 = dx*dx + dy*dy + dz*dz + 1e-10;
                double r = sqrt(r2);
                double F = G * mass[i] * mass[j] / r2;
                double fx = F * dx / r, fy = F * dy / r, fz = F * dz / r;
                acc[i*3+0] += fx / mass[i]; acc[i*3+1] += fy / mass[i]; acc[i*3+2] += fz / mass[i];
                acc[j*3+0] -= fx / mass[j]; acc[j*3+1] -= fy / mass[j]; acc[j*3+2] -= fz / mass[j];
            }
        }
        /* Second half-step velocity */
        for (int i = 0; i < n * 3; i++)
            vel[i] += 0.5 * acc[i] * dt;
    }
    free(acc);
}

/* --- Geometry wrappers --- */

void hala_geom_convex_hull(const double *px, const double *py, int n,
                           int *hull, int *hull_size) {
    /* Adapt flat coordinate arrays to HalaVec2 and call the internal algorithm */
    HalaVec2 *pts  = (HalaVec2 *)malloc(n * sizeof(HalaVec2));
    HalaVec2 *hpts = (HalaVec2 *)malloc((2 * n + 1) * sizeof(HalaVec2));
    if (!pts || !hpts) { free(pts); free(hpts); *hull_size = 0; return; }

    /* Build a lookup so we can recover original indices after sorting.
       Store original index in a parallel array. */
    int *orig_idx = (int *)malloc(n * sizeof(int));
    double *orig_x = (double *)malloc(n * sizeof(double));
    double *orig_y = (double *)malloc(n * sizeof(double));
    if (!orig_idx || !orig_x || !orig_y) {
        free(pts); free(hpts); free(orig_idx); free(orig_x); free(orig_y);
        *hull_size = 0; return;
    }
    for (int i = 0; i < n; i++) {
        pts[i].x = px[i]; pts[i].y = py[i];
        orig_x[i] = px[i]; orig_y[i] = py[i];
        orig_idx[i] = i;
    }

    int nh = hala_geom_convex_hull_2d(pts, n, hpts);

    /* Map hull points back to original indices */
    for (int i = 0; i < nh; i++) {
        hull[i] = 0;
        for (int j = 0; j < n; j++) {
            if (fabs(hpts[i].x - orig_x[j]) < 1e-15 &&
                fabs(hpts[i].y - orig_y[j]) < 1e-15) {
                hull[i] = j;
                break;
            }
        }
    }
    *hull_size = nh;

    free(pts); free(hpts); free(orig_idx); free(orig_x); free(orig_y);
}

int hala_geom_line_intersect(double x1, double y1, double x2, double y2,
                             double x3, double y3, double x4, double y4,
                             double *ix, double *iy) {
    HalaVec2 a1 = {x1, y1}, a2 = {x2, y2};
    HalaVec2 b1 = {x3, y3}, b2 = {x4, y4};
    HalaVec2 isect;
    int hit = hala_geom_segment_intersect(a1, a2, b1, b2, &isect);
    if (hit) { *ix = isect.x; *iy = isect.y; }
    return hit;
}

#ifdef HALA_DOMAINS_MAIN
int main(void) {
    hala_domains_run_tests();
    return 0;
}
#endif
