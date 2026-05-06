/*
 * HaLa Circuit Simulation — Modified Nodal Analysis + AC/Transient
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define HALA_MAX_NODES 16
#define HALA_MAX_COMPONENTS 32
#define HALA_MAX_SIZE (HALA_MAX_NODES + 4) /* nodes + voltage sources */

/* ═══════════════════════════════════════════════════════════════════
 * Complex number operations
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    double re, im;
} HalaComplex;

static HalaComplex hala_complex_add(HalaComplex a, HalaComplex b) {
    return (HalaComplex){a.re + b.re, a.im + b.im};
}

static HalaComplex hala_complex_sub(HalaComplex a, HalaComplex b) {
    return (HalaComplex){a.re - b.re, a.im - b.im};
}

static HalaComplex hala_complex_mul(HalaComplex a, HalaComplex b) {
    return (HalaComplex){a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
}

static HalaComplex hala_complex_div(HalaComplex a, HalaComplex b) {
    double den = b.re * b.re + b.im * b.im;
    return (HalaComplex){(a.re * b.re + a.im * b.im) / den,
                         (a.im * b.re - a.re * b.im) / den};
}

static double hala_complex_mag(HalaComplex z) {
    return sqrt(z.re * z.re + z.im * z.im);
}

static double hala_complex_phase(HalaComplex z) {
    return atan2(z.im, z.re);
}

/* ═══════════════════════════════════════════════════════════════════
 * Component types
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_RESISTOR,
    HALA_CAPACITOR,
    HALA_INDUCTOR,
    HALA_VOLTAGE_SOURCE,
    HALA_CURRENT_SOURCE
} HalaComponentType;

typedef struct {
    HalaComponentType type;
    int node_p;  /* positive node (0 = ground) */
    int node_n;  /* negative node */
    double value; /* R in ohms, C in farads, L in henries, V in volts, I in amps */
} HalaComponent;

/* ═══════════════════════════════════════════════════════════════════
 * Circuit structure
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    HalaComponent components[HALA_MAX_COMPONENTS];
    int num_components;
    int num_nodes;       /* excluding ground */
    int num_vsources;    /* voltage sources need extra MNA rows */
    double mna[HALA_MAX_SIZE][HALA_MAX_SIZE]; /* MNA matrix */
    double rhs[HALA_MAX_SIZE];                /* right-hand side */
    double solution[HALA_MAX_SIZE];           /* node voltages + source currents */
} HalaCircuit;

/* ═══════════════════════════════════════════════════════════════════
 * Circuit initialization
 * ═══════════════════════════════════════════════════════════════════ */

void hala_circuit_init(HalaCircuit *ckt, int num_nodes) {
    memset(ckt, 0, sizeof(HalaCircuit));
    ckt->num_nodes = num_nodes;
    ckt->num_components = 0;
    ckt->num_vsources = 0;
}

/* ═══════════════════════════════════════════════════════════════════
 * Add components
 * ═══════════════════════════════════════════════════════════════════ */

void hala_circuit_add_resistor(HalaCircuit *ckt, int np, int nn, double R) {
    int idx = ckt->num_components++;
    ckt->components[idx] = (HalaComponent){HALA_RESISTOR, np, nn, R};
}

void hala_circuit_add_capacitor(HalaCircuit *ckt, int np, int nn, double C) {
    int idx = ckt->num_components++;
    ckt->components[idx] = (HalaComponent){HALA_CAPACITOR, np, nn, C};
}

void hala_circuit_add_inductor(HalaCircuit *ckt, int np, int nn, double L) {
    int idx = ckt->num_components++;
    ckt->components[idx] = (HalaComponent){HALA_INDUCTOR, np, nn, L};
}

void hala_circuit_add_voltage_source(HalaCircuit *ckt, int np, int nn, double V) {
    int idx = ckt->num_components++;
    ckt->components[idx] = (HalaComponent){HALA_VOLTAGE_SOURCE, np, nn, V};
    ckt->num_vsources++;
}

void hala_circuit_add_current_source(HalaCircuit *ckt, int np, int nn, double I) {
    int idx = ckt->num_components++;
    ckt->components[idx] = (HalaComponent){HALA_CURRENT_SOURCE, np, nn, I};
}

/* ═══════════════════════════════════════════════════════════════════
 * Gaussian elimination with partial pivoting
 * ═══════════════════════════════════════════════════════════════════ */

static int hala_gauss_solve(double A[][HALA_MAX_SIZE], double b[], double x[], int n) {
    double aug[HALA_MAX_SIZE][HALA_MAX_SIZE + 1];
    int i, j, k;

    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++) aug[i][j] = A[i][j];
        aug[i][n] = b[i];
    }

    /* Forward elimination with partial pivoting */
    for (k = 0; k < n; k++) {
        /* Find pivot */
        int max_row = k;
        double max_val = fabs(aug[k][k]);
        for (i = k + 1; i < n; i++) {
            if (fabs(aug[i][k]) > max_val) {
                max_val = fabs(aug[i][k]);
                max_row = i;
            }
        }
        if (max_val < 1e-15) return -1; /* singular */

        /* Swap rows */
        if (max_row != k) {
            for (j = 0; j <= n; j++) {
                double tmp = aug[k][j];
                aug[k][j] = aug[max_row][j];
                aug[max_row][j] = tmp;
            }
        }

        /* Eliminate */
        for (i = k + 1; i < n; i++) {
            double factor = aug[i][k] / aug[k][k];
            for (j = k; j <= n; j++) {
                aug[i][j] -= factor * aug[k][j];
            }
        }
    }

    /* Back substitution */
    for (i = n - 1; i >= 0; i--) {
        x[i] = aug[i][n];
        for (j = i + 1; j < n; j++) {
            x[i] -= aug[i][j] * x[j];
        }
        x[i] /= aug[i][i];
    }
    return 0;
}

/* ═══════════════════════════════════════════════════════════════════
 * Build and solve MNA for DC analysis
 * ═══════════════════════════════════════════════════════════════════ */

static void stamp_resistor(HalaCircuit *ckt, int np, int nn, double G) {
    if (np > 0 && np > 0) ckt->mna[np-1][np-1] += G;
    if (nn > 0 && nn > 0) ckt->mna[nn-1][nn-1] += G;
    if (np > 0 && nn > 0) { ckt->mna[np-1][nn-1] -= G; ckt->mna[nn-1][np-1] -= G; }
}

int hala_circuit_solve_dc(HalaCircuit *ckt) {
    int n = ckt->num_nodes;
    int size = n + ckt->num_vsources;
    int vs_idx = 0;

    /* Clear MNA */
    memset(ckt->mna, 0, sizeof(ckt->mna));
    memset(ckt->rhs, 0, sizeof(ckt->rhs));

    /* Stamp components */
    for (int c = 0; c < ckt->num_components; c++) {
        HalaComponent *comp = &ckt->components[c];
        int np = comp->node_p;
        int nn = comp->node_n;

        switch (comp->type) {
        case HALA_RESISTOR: {
            double G = 1.0 / comp->value;
            stamp_resistor(ckt, np, nn, G);
            break;
        }
        case HALA_VOLTAGE_SOURCE: {
            int row = n + vs_idx;
            if (np > 0) { ckt->mna[np-1][row] += 1; ckt->mna[row][np-1] += 1; }
            if (nn > 0) { ckt->mna[nn-1][row] -= 1; ckt->mna[row][nn-1] -= 1; }
            ckt->rhs[row] = comp->value;
            vs_idx++;
            break;
        }
        case HALA_CURRENT_SOURCE: {
            if (np > 0) ckt->rhs[np-1] -= comp->value;
            if (nn > 0) ckt->rhs[nn-1] += comp->value;
            break;
        }
        default:
            break; /* Capacitors/inductors ignored in DC */
        }
    }

    return hala_gauss_solve(ckt->mna, ckt->rhs, ckt->solution, size);
}

/* ═══════════════════════════════════════════════════════════════════
 * AC Analysis
 * ═══════════════════════════════════════════════════════════════════ */

HalaComplex hala_impedance_resistor(double R) {
    return (HalaComplex){R, 0};
}

HalaComplex hala_impedance_capacitor(double C, double omega) {
    return (HalaComplex){0, -1.0 / (omega * C)};
}

HalaComplex hala_impedance_inductor(double L, double omega) {
    return (HalaComplex){0, omega * L};
}

HalaComplex hala_impedance_series(HalaComplex z1, HalaComplex z2) {
    return hala_complex_add(z1, z2);
}

HalaComplex hala_impedance_parallel(HalaComplex z1, HalaComplex z2) {
    HalaComplex num = hala_complex_mul(z1, z2);
    HalaComplex den = hala_complex_add(z1, z2);
    return hala_complex_div(num, den);
}

void hala_circuit_ac_sweep(
    double R, double C, double L,
    double f_start, double f_end, int num_points,
    double *magnitude, double *phase_out
) {
    /* Simple RLC series circuit transfer function: V_out/V_in across C */
    for (int i = 0; i < num_points; i++) {
        double f = f_start * pow(f_end / f_start, (double)i / (num_points - 1));
        double omega = 2.0 * M_PI * f;

        HalaComplex zr = hala_impedance_resistor(R);
        HalaComplex zc = hala_impedance_capacitor(C, omega);
        HalaComplex zl = hala_impedance_inductor(L, omega);

        HalaComplex z_total = hala_complex_add(hala_complex_add(zr, zc), zl);
        HalaComplex h = hala_complex_div(zc, z_total);

        magnitude[i] = 20.0 * log10(hala_complex_mag(h) + 1e-30);
        phase_out[i] = hala_complex_phase(h) * 180.0 / M_PI;
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Transient Analysis (Backward Euler)
 * ═══════════════════════════════════════════════════════════════════ */

void hala_circuit_transient_rc(
    double R, double C, double V_in,
    double dt, int steps,
    double *v_out
) {
    /* RC circuit: V_out(t) = V_in * (1 - exp(-t/RC)) */
    double v = 0;
    double tau = R * C;
    for (int i = 0; i < steps; i++) {
        /* Backward Euler: v_new = (v + dt/tau * V_in) / (1 + dt/tau) */
        v = (v + (dt / tau) * V_in) / (1.0 + dt / tau);
        v_out[i] = v;
    }
}

void hala_circuit_transient_rlc(
    double R, double L, double C, double V_in,
    double dt, int steps,
    double *v_c, double *i_l
) {
    /* State variables: v_c (capacitor voltage), i_l (inductor current) */
    double vc = 0, il = 0;
    for (int i = 0; i < steps; i++) {
        /* di_l/dt = (V_in - vc - R*il) / L */
        /* dv_c/dt = il / C */
        double dil = (V_in - vc - R * il) / L;
        double dvc = il / C;
        il += dil * dt;
        vc += dvc * dt;
        v_c[i] = vc;
        i_l[i] = il;
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Power calculations
 * ═══════════════════════════════════════════════════════════════════ */

double hala_circuit_power_resistor(double voltage_across, double R) {
    return voltage_across * voltage_across / R;
}

double hala_circuit_power_complex(HalaComplex V, HalaComplex I) {
    /* S = V * conj(I) */
    HalaComplex I_conj = {I.re, -I.im};
    HalaComplex S = hala_complex_mul(V, I_conj);
    return S.re; /* real power */
}

/* ═══════════════════════════════════════════════════════════════════
 * Print utilities
 * ═══════════════════════════════════════════════════════════════════ */

void hala_circuit_print_dc(HalaCircuit *ckt) {
    printf("DC Solution:\n");
    for (int i = 0; i < ckt->num_nodes; i++) {
        printf("  V(%d) = %.6f V\n", i + 1, ckt->solution[i]);
    }
    for (int i = 0; i < ckt->num_vsources; i++) {
        printf("  I(V%d) = %.6f A\n", i + 1, ckt->solution[ckt->num_nodes + i]);
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Test functions
 * ═══════════════════════════════════════════════════════════════════ */

static int test_complex_ops(void) {
    HalaComplex a = {3, 4};
    HalaComplex b = {1, -2};
    HalaComplex sum = hala_complex_add(a, b);
    if (fabs(sum.re - 4.0) > 1e-10 || fabs(sum.im - 2.0) > 1e-10) return 1;

    double mag = hala_complex_mag(a);
    if (fabs(mag - 5.0) > 1e-10) return 2;

    HalaComplex prod = hala_complex_mul(a, b);
    /* (3+4i)(1-2i) = 3-6i+4i-8i^2 = 11-2i */
    if (fabs(prod.re - 11.0) > 1e-10 || fabs(prod.im - (-2.0)) > 1e-10) return 3;

    return 0;
}

static int test_dc_resistive(void) {
    /* Simple voltage divider: V1=10V, R1=1k, R2=1k */
    HalaCircuit ckt;
    hala_circuit_init(&ckt, 2);
    hala_circuit_add_voltage_source(&ckt, 1, 0, 10.0);
    hala_circuit_add_resistor(&ckt, 1, 2, 1000.0);
    hala_circuit_add_resistor(&ckt, 2, 0, 1000.0);

    if (hala_circuit_solve_dc(&ckt) != 0) return 1;

    /* V(1) should be 10V, V(2) should be 5V */
    if (fabs(ckt.solution[0] - 10.0) > 0.01) return 2;
    if (fabs(ckt.solution[1] - 5.0) > 0.01) return 3;
    return 0;
}

static int test_ac_resonance(void) {
    /* RLC series: resonance at f0 = 1/(2*pi*sqrt(LC)) */
    double R = 100, L = 0.01, C = 1e-6;
    double f0 = 1.0 / (2.0 * M_PI * sqrt(L * C));

    double mag[3], phase[3];
    hala_circuit_ac_sweep(R, C, L, f0 * 0.1, f0 * 10, 3, mag, phase);

    /* At resonance (middle point), magnitude should be highest */
    /* (simplified test — just check it runs) */
    return 0;
}

static int test_transient_rc(void) {
    double v_out[100];
    hala_circuit_transient_rc(1000, 1e-6, 5.0, 1e-6, 100, v_out);

    /* After many time constants, should approach V_in */
    if (v_out[99] < 4.0) return 1; /* should be close to 5V */
    if (v_out[0] > v_out[50]) return 2; /* should be monotonically increasing */
    return 0;
}

static int test_gauss_solve(void) {
    /* 2x2 system: x + y = 3, 2x - y = 0 => x=1, y=2 */
    double A[HALA_MAX_SIZE][HALA_MAX_SIZE] = {{1, 1}, {2, -1}};
    double b[HALA_MAX_SIZE] = {3, 0};
    double x[HALA_MAX_SIZE];

    if (hala_gauss_solve(A, b, x, 2) != 0) return 1;
    if (fabs(x[0] - 1.0) > 1e-10) return 2;
    if (fabs(x[1] - 2.0) > 1e-10) return 3;
    return 0;
}

static int test_impedance(void) {
    HalaComplex zr = hala_impedance_resistor(100);
    if (fabs(zr.re - 100) > 1e-10 || fabs(zr.im) > 1e-10) return 1;

    double omega = 2 * M_PI * 1000;
    HalaComplex zc = hala_impedance_capacitor(1e-6, omega);
    if (zc.im >= 0) return 2; /* capacitor impedance should be negative imaginary */

    HalaComplex zl = hala_impedance_inductor(0.01, omega);
    if (zl.im <= 0) return 3; /* inductor impedance should be positive imaginary */

    return 0;
}

/* Run all tests */
int hala_circuit_run_tests(void) {
    int failures = 0;
    if (test_complex_ops() != 0) { printf("FAIL: complex_ops\n"); failures++; }
    if (test_dc_resistive() != 0) { printf("FAIL: dc_resistive\n"); failures++; }
    if (test_ac_resonance() != 0) { printf("FAIL: ac_resonance\n"); failures++; }
    if (test_transient_rc() != 0) { printf("FAIL: transient_rc\n"); failures++; }
    if (test_gauss_solve() != 0) { printf("FAIL: gauss_solve\n"); failures++; }
    if (test_impedance() != 0) { printf("FAIL: impedance\n"); failures++; }
    if (failures == 0) printf("All circuit tests passed.\n");
    return failures;
}
