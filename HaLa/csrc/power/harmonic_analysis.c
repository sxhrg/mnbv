/**
 * harmonic_analysis.c - Harmonic analysis for power systems
 *
 * Analyzes harmonic distortion in power systems.
 * Calculates THD, individual harmonic components, and frequency response.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <complex.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Harmonic spectrum */
typedef struct {
    int n_harmonics;        /* Number of harmonics */
    double* frequencies;    /* Harmonic frequencies [Hz] */
    double* magnitudes;     /* Harmonic magnitudes [p.u.] */
    double* phases;         /* Harmonic phases [radians] */
    double THD;             /* Total Harmonic Distortion */
    double fundamental;     /* Fundamental frequency magnitude */
} hala_harmonic_spectrum_t;

/* Harmonic source */
typedef struct {
    int bus;
    int harmonic_order;     /* Harmonic order (1=fundamental, 3=3rd, etc.) */
    double magnitude;       /* Current magnitude [p.u.] */
    double phase;           /* Phase angle [radians] */
} hala_harmonic_source_t;

/* Create harmonic spectrum */
hala_harmonic_spectrum_t* hala_harmonic_spectrum_create(int n_harmonics) {
    hala_harmonic_spectrum_t* spec = (hala_harmonic_spectrum_t*)malloc(sizeof(hala_harmonic_spectrum_t));
    if (!spec) return NULL;

    spec->n_harmonics = n_harmonics;
    spec->frequencies = (double*)malloc(n_harmonics * sizeof(double));
    spec->magnitudes = (double*)malloc(n_harmonics * sizeof(double));
    spec->phases = (double*)malloc(n_harmonics * sizeof(double));

    if (!spec->frequencies || !spec->magnitudes || !spec->phases) {
        free(spec->frequencies);
        free(spec->magnitudes);
        free(spec->phases);
        free(spec);
        return NULL;
    }

    spec->THD = 0.0;
    spec->fundamental = 0.0;

    return spec;
}

void hala_harmonic_spectrum_destroy(hala_harmonic_spectrum_t* spec) {
    if (!spec) return;
    free(spec->frequencies);
    free(spec->magnitudes);
    free(spec->phases);
    free(spec);
}

/* Calculate THD from harmonic spectrum */
double hala_calculate_thd(hala_harmonic_spectrum_t* spec) {
    if (!spec || spec->n_harmonics < 2) return 0.0;

    double fundamental = spec->magnitudes[0];
    if (fundamental < 1e-10) return 0.0;

    double sum_harmonics_sq = 0.0;
    for (int i = 1; i < spec->n_harmonics; i++) {
        sum_harmonics_sq += spec->magnitudes[i] * spec->magnitudes[i];
    }

    spec->fundamental = fundamental;
    spec->THD = sqrt(sum_harmonics_sq) / fundamental * 100.0;

    return spec->THD;
}

/* Harmonic power flow analysis */
typedef struct {
    hala_harmonic_spectrum_t** bus_voltages;  /* Voltage spectrum at each bus */
    hala_harmonic_spectrum_t** branch_currents; /* Current spectrum in each branch */
    int n_buses;
    int n_branches;
} hala_harmonic_analysis_result_t;

hala_harmonic_analysis_result_t* hala_harmonic_analysis_create(int n_buses, int n_branches, int n_harmonics) {
    hala_harmonic_analysis_result_t* result = (hala_harmonic_analysis_result_t*)malloc(sizeof(hala_harmonic_analysis_result_t));
    if (!result) return NULL;

    result->n_buses = n_buses;
    result->n_branches = n_branches;

    result->bus_voltages = (hala_harmonic_spectrum_t**)malloc(n_buses * sizeof(hala_harmonic_spectrum_t*));
    result->branch_currents = (hala_harmonic_spectrum_t**)malloc(n_branches * sizeof(hala_harmonic_spectrum_t*));

    if (!result->bus_voltages || !result->branch_currents) {
        free(result->bus_voltages);
        free(result->branch_currents);
        free(result);
        return NULL;
    }

    for (int i = 0; i < n_buses; i++) {
        result->bus_voltages[i] = hala_harmonic_spectrum_create(n_harmonics);
    }

    for (int i = 0; i < n_branches; i++) {
        result->branch_currents[i] = hala_harmonic_spectrum_create(n_harmonics);
    }

    return result;
}

void hala_harmonic_analysis_result_destroy(hala_harmonic_analysis_result_t* result) {
    if (!result) return;

    if (result->bus_voltages) {
        for (int i = 0; i < result->n_buses; i++) {
            hala_harmonic_spectrum_destroy(result->bus_voltages[i]);
        }
        free(result->bus_voltages);
    }

    if (result->branch_currents) {
        for (int i = 0; i < result->n_branches; i++) {
            hala_harmonic_spectrum_destroy(result->branch_currents[i]);
        }
        free(result->branch_currents);
    }

    free(result);
}

/* Solve harmonic power flow for single harmonic order */
int hala_solve_harmonic_order(double complex* Y_h, hala_harmonic_source_t* sources,
                               int n_sources, int n_buses, double complex* V_h) {
    /* Build current injection vector */
    double complex* I_h = (double complex*)calloc(n_buses, sizeof(double complex));
    if (!I_h) return -1;

    for (int i = 0; i < n_sources; i++) {
        int bus = sources[i].bus;
        if (bus >= 0 && bus < n_buses) {
            I_h[bus] += sources[i].magnitude * cexp(I * sources[i].phase);
        }
    }

    /* Solve Y_h * V_h = I_h (simplified - needs proper solver) */
    for (int i = 0; i < n_buses; i++) {
        if (cabs(Y_h[i * n_buses + i]) > 1e-10) {
            V_h[i] = I_h[i] / Y_h[i * n_buses + i];
        } else {
            V_h[i] = 0.0;
        }
    }

    free(I_h);
    return 0;
}

/* Full harmonic analysis */
hala_harmonic_analysis_result_t* hala_harmonic_analysis_solve(
    double complex* Y_fundamental,
    hala_harmonic_source_t* sources,
    int n_sources,
    int n_buses,
    int n_branches,
    int max_harmonic,
    double fundamental_freq) {

    hala_harmonic_analysis_result_t* result = hala_harmonic_analysis_create(n_buses, n_branches, max_harmonic);
    if (!result) return NULL;

    /* Solve for each harmonic order */
    for (int h = 1; h <= max_harmonic; h++) {
        double freq = h * fundamental_freq;

        /* Build admittance matrix at harmonic frequency */
        double complex* Y_h = (double complex*)malloc(n_buses * n_buses * sizeof(double complex));
        if (!Y_h) continue;

        /* Scale admittance by frequency (simplified) */
        for (int i = 0; i < n_buses * n_buses; i++) {
            Y_h[i] = Y_fundamental[i] * (double)h;
        }

        /* Filter sources for this harmonic */
        int n_h_sources = 0;
        for (int i = 0; i < n_sources; i++) {
            if (sources[i].harmonic_order == h) n_h_sources++;
        }

        hala_harmonic_source_t* h_sources = (hala_harmonic_source_t*)malloc(n_h_sources * sizeof(hala_harmonic_source_t));
        int idx = 0;
        for (int i = 0; i < n_sources; i++) {
            if (sources[i].harmonic_order == h) {
                h_sources[idx++] = sources[i];
            }
        }

        /* Solve for voltages at this harmonic */
        double complex* V_h = (double complex*)malloc(n_buses * sizeof(double complex));
        hala_solve_harmonic_order(Y_h, h_sources, n_h_sources, n_buses, V_h);

        /* Store results */
        for (int i = 0; i < n_buses; i++) {
            result->bus_voltages[i]->frequencies[h-1] = freq;
            result->bus_voltages[i]->magnitudes[h-1] = cabs(V_h[i]);
            result->bus_voltages[i]->phases[h-1] = carg(V_h[i]);
        }

        free(Y_h);
        free(h_sources);
        free(V_h);
    }

    /* Calculate THD for each bus */
    for (int i = 0; i < n_buses; i++) {
        hala_calculate_thd(result->bus_voltages[i]);
    }

    return result;
}

/* Calculate harmonic impedance at a bus */
double complex hala_harmonic_impedance(double complex* Y_bus, int bus, int n_buses, int harmonic_order) {
    if (bus < 0 || bus >= n_buses) return 0.0;

    /* Harmonic impedance = 1 / Y_hh */
    double complex Y_h = Y_bus[bus * n_buses + bus] * (double)harmonic_order;

    if (cabs(Y_h) > 1e-10) {
        return 1.0 / Y_h;
    }

    return 0.0;
}

/* Identify resonance frequencies */
typedef struct {
    double* frequencies;    /* Resonance frequencies [Hz] */
    double* impedances;     /* Impedance magnitudes at resonance */
    int n_resonances;
} hala_resonance_result_t;

hala_resonance_result_t* hala_find_resonances(double complex* Y_bus, int bus, int n_buses,
                                               double fundamental_freq, int max_harmonic) {
    hala_resonance_result_t* result = (hala_resonance_result_t*)malloc(sizeof(hala_resonance_result_t));
    if (!result) return NULL;

    /* Scan frequency range for peaks in impedance */
    int n_points = max_harmonic * 10;
    double* freqs = (double*)malloc(n_points * sizeof(double));
    double* Z_mags = (double*)malloc(n_points * sizeof(double));

    for (int i = 0; i < n_points; i++) {
        double h = (double)(i + 1) / 10.0;
        freqs[i] = h * fundamental_freq;

        double complex Z = hala_harmonic_impedance(Y_bus, bus, n_buses, (int)h);
        Z_mags[i] = cabs(Z);
    }

    /* Find local maxima */
    int n_res = 0;
    for (int i = 1; i < n_points - 1; i++) {
        if (Z_mags[i] > Z_mags[i-1] && Z_mags[i] > Z_mags[i+1] && Z_mags[i] > 1.0) {
            n_res++;
        }
    }

    result->n_resonances = n_res;
    result->frequencies = (double*)malloc(n_res * sizeof(double));
    result->impedances = (double*)malloc(n_res * sizeof(double));

    int idx = 0;
    for (int i = 1; i < n_points - 1; i++) {
        if (Z_mags[i] > Z_mags[i-1] && Z_mags[i] > Z_mags[i+1] && Z_mags[i] > 1.0) {
            result->frequencies[idx] = freqs[i];
            result->impedances[idx] = Z_mags[i];
            idx++;
        }
    }

    free(freqs);
    free(Z_mags);

    return result;
}

void hala_resonance_result_free(hala_resonance_result_t* result) {
    if (!result) return;
    free(result->frequencies);
    free(result->impedances);
    free(result);
}
